#include "Rig.h"
#include "Stage.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <glm/geometric.hpp>
#include <initializer_list>
#include <orion/MeshBuilder.h>
#include <orion/Skeleton.h>
#include <orion/World.h>

namespace PuttingChallenge {
namespace {
constexpr Colour skin  = 0xffdf19U; ///< Sunlit complexion.
constexpr Colour green = 0x9dbeadU; ///< Sage cotton.
constexpr Colour hair  = 0x191526U; ///< Hair and eyebrows.
constexpr Colour red   = 0xe95066U; ///< Cap crown.
constexpr Colour trim  = 0x25453fU; ///< Seams on the shirt.
constexpr Colour blue  = 0x376baeU; ///< Blue trousers.

constexpr Point vertical { 0, 1, 0 }; ///< Height direction in the bind pose.
constexpr int clothSides     = 32; ///< Around a closed body section.
constexpr int headSides      = 36; ///< Around the face and cap.
constexpr int limbSides      = 24; ///< Around each arm.
constexpr float stitchRadius = .003F; ///< Width from the seam centre in metres.

// Local sections run from the bottom up. Radii and offsets are in metres.
// The leg profile uses its own tailoring height before binding.
/// Jaw, cheeks and forehead above the chin.
constexpr std::initializer_list<orion::LoftSection> faceProfile {
    { .y = -.178F, .width = .061F, .depth = .063F, .z = .068F },
    { .y = -.16F, .width = .104F, .depth = .099F, .z = .048F },
    { .y = -.095F, .width = .122F, .depth = .134F, .z = .024F },
    { .y = -.057F, .width = .13F, .depth = .137F, .z = .014F }, { .y = .017F, .width = .143F, .depth = .143F },
    { .y = .112F, .width = .132F, .depth = .129F }, { .y = .158F, .width = .115F, .depth = .126F }
};
/// Forward offsets from the tip of the nose to the bridge.
constexpr std::initializer_list<orion::LoftSection> noseProfile {
    { .y = -.066F, .width = .016F, .depth = .02F, .z = .192F },
    { .y = -.061F, .width = .03F, .depth = .042F, .z = .184F },
    { .y = -.044F, .width = .033F, .depth = .047F, .z = .18F },
    { .y = -.024F, .width = .024F, .depth = .044F, .z = .155F },
    { .y = .015F, .width = .011F, .depth = .019F, .z = .137F }
};
/// Taper of the cap above the peak.
constexpr std::initializer_list<orion::LoftSection> crownProfile { { .y = .07F, .width = .151F, .depth = .164F },
    { .y = .167F, .width = .143F, .depth = .151F }, { .y = .197F, .width = .127F, .depth = .129F },
    { .y = .217F, .width = .096F, .depth = .101F }, { .y = .225F, .width = .05F, .depth = .06F },
    { .y = .227F, .width = .016F, .depth = .018F } };
/// Polo shirt from the belt to the collar.
constexpr std::initializer_list<orion::LoftSection> torsoProfile { { .y = -.008F, .width = .199F, .depth = .14F },
    { .y = .046F, .width = .231F, .depth = .165F }, { .y = .13F, .width = .225F, .depth = .174F },
    { .y = .325F, .width = .248F, .depth = .17F }, { .y = .415F, .width = .246F, .depth = .145F },
    { .y = .46F, .width = .188F, .depth = .124F }, { .y = .496F, .width = .088F, .depth = .099F } };
/// Neck from the opening of the shirt to the jaw.
constexpr std::initializer_list<orion::LoftSection> neckProfile {
    { .y = .457F, .width = .079F, .depth = .112F, .z = .023F },
    { .y = .509F, .width = .087F, .depth = .1F, .z = .007F }, { .y = .655F, .width = .088F, .depth = .094F }
};
/// Band around the waist.
constexpr std::initializer_list<orion::LoftSection> beltProfile { { .y = -.033F, .width = .226F, .depth = .171F },
    { .y = .008F, .width = .224F, .depth = .171F } };
/// @brief Cross-section of one trouser panel.
/// @details Sections above the fork cover half of the pelvis. All dimensions are in metres.
struct Section final {
    float level; ///< Height relative to the belt.
    float width; ///< Lateral radius.
    float depth; ///< Front radius.
    bool shared = false; ///< Both legs meet at the front and back centre lines.
};

/// Sections from the shoe to the upper edge of the belt.
constexpr std::array<Section, 11> trouserRows { Section { .level = -.824F, .width = .113F, .depth = .12F },
    Section { .level = -.788F, .width = .114F, .depth = .121F },
    Section { .level = -.598F, .width = .107F, .depth = .114F },
    Section { .level = -.474F, .width = .105F, .depth = .115F },
    Section { .level = -.43F, .width = .106F, .depth = .117F },
    Section { .level = -.38F, .width = .104F, .depth = .116F },
    Section { .level = -.226F, .width = .11F, .depth = .124F },
    Section { .level = -.158F, .width = .112F, .depth = .136F },
    Section { .level = -.128F, .width = .222F, .depth = .148F, .shared = true },
    Section { .level = -.07F, .width = .221F, .depth = .156F, .shared = true },
    Section { .level = .003F, .width = .213F, .depth = .157F, .shared = true } };
/// Sole and upper with the toe towards positive Z.
constexpr std::initializer_list<orion::LoftSection> shoeProfile {
    { .y = .005F, .width = .093F, .depth = .166F, .z = .071F },
    { .y = .023F, .width = .097F, .depth = .176F, .z = .074F },
    { .y = .046F, .width = .091F, .depth = .169F, .z = .07F },
    { .y = .081F, .width = .098F, .depth = .131F, .z = .023F }, { .y = .123F, .width = .085F, .depth = .103F }
};
/// A single rounded sleeve avoids an internal rim through the shoulder.
constexpr std::initializer_list<orion::LoftSection> sleeve { { .y = -.25F, .width = .018F, .depth = .018F },
    { .y = -.2F, .width = .061F, .depth = .06F }, { .y = -.115F, .width = .087F, .depth = .086F },
    { .y = .04F, .width = .1F, .depth = .1F }, { .y = .28F, .width = .099F, .depth = .099F },
    { .y = .695F, .width = .092F, .depth = .092F }, { .y = .702F, .width = .092F, .depth = .092F } };
/// Rounded ends extend beyond each joint centre.
constexpr std::initializer_list<orion::LoftSection> fingerProfile { { .y = -.25F, .width = .004F, .depth = .004F },
    { .y = -.16F, .width = .016F, .depth = .016F }, { .y = 0, .width = .021F, .depth = .021F },
    { .y = .9F, .width = .019F, .depth = .019F }, { .y = 1.1F, .width = .017F, .depth = .017F },
    { .y = 1.24F, .width = .011F, .depth = .011F }, { .y = 1.28F, .width = .003F, .depth = .003F } };

/// @brief Trace the curved upper or lower boundary of the smile.
/// @details The ends follow the cheeks and lift towards the corners.
/// @param offset Horizontal position from minus one to one.
/// @param lower True for the lower edge.
/// @return Local position in metres.
Point lip(float offset, bool lower)
{
    const float rise    = offset * offset;
    const float height  = lower ? -.024F + (.022F * rise) : .016F + (.006F * rise);
    const float lateral = .094F * offset;
    const float depth   = .026F - (.042F * rise);
    return { lateral, height, depth };
}

/// @brief Build a curved row of teeth with narrow separators.
/// @details The lip lines remain attached to the dental arch during speech.
/// @param stage Model library.
void smile(Stage& stage)
{
    constexpr float lipRadius       = .0037F;
    constexpr float separatorRadius = .0021F;
    constexpr float cornerRadius    = .0035F;
    constexpr Colour cavity         = 0x381628U;
    constexpr Colour tongue         = 0xf27572U;
    constexpr float mouthOutline    = .85F;
    Model model;
    constexpr int halfSteps  = 6;
    constexpr int toothSteps = 3;
    for (int i = -halfSteps; i < halfSteps; ++i) {
        const float offset = static_cast<float>(i) / halfSteps;
        const float end    = static_cast<float>(i + 1) / halfSteps;
        const Point top    = lip(offset, false);
        const Point bottom = lip(offset, true);
        model.quad(rgb(white), top, bottom, lip(end, true), lip(end, false));
        model.tube(rgb(ink), top, lip(end, false), lipRadius);
        model.tube(rgb(ink), bottom, lip(end, true), lipRadius);
        if ((i % toothSteps) == 0) {
            model.tube(rgb(ink), top, bottom, separatorRadius);
        }
    }
    model.tube(rgb(ink), lip(1, false), lip(1, true), cornerRadius);
    stage.add("grin", model, 0, 0);
    constexpr Point cavitySize(.087F, .038F, .023F);
    oval(model, cavity, { 0, 0, 0 }, cavitySize);
    constexpr Point tongueCentre(0, -.017F, .012F);
    constexpr Point tongueSize(.05F, .012F, .012F);
    oval(model, tongue, tongueCentre, tongueSize);
    stage.add("mouth", model, 0, mouthOutline);
}

/// @brief Assemble the eyelids, eyebrows and pupils.
/// @details The eyelids compress around the eyes during each blink.
/// @param stage Model library.
void eyes(Stage& stage)
{
    constexpr float browInner  = .008F;
    constexpr int browSides    = 10;
    constexpr float browWidth  = .011F;
    constexpr float foldWidth  = .0028F;
    constexpr int foldSides    = 8;
    constexpr float foldTip    = .0015F;
    constexpr float lidRadius  = .0038F;
    constexpr float eyeOutline = .64F;
    Model model;
    for (float side : { -1.F, 1.F }) {
        const float centre = .061F * side;
        const Point browStart(.021F * side, .042F, .146F);
        const Point browPeak(.064F * side, .046F, .135F);
        model.tube(rgb(hair), browStart, browPeak, browInner, browSides, browWidth);
        const Point browEnd(.105F * side, .033F, .108F);
        model.tube(rgb(hair), browPeak, browEnd, browWidth, browSides, stitchRadius);
        const Point foldStart(centre - (.039F * side), .019F, .151F);
        const Point foldPeak(centre, .025F, .144F);
        model.tube(rgb(ink), foldStart, foldPeak, foldWidth);
        const Point foldEnd(centre + (.032F * side), .018F, .122F);
        model.tube(rgb(ink), foldPeak, foldEnd, foldWidth, foldSides, foldTip);
    }
    stage.add("brows", model, 0, 0);
    for (float side : { -1.F, 1.F }) {
        const float centre = .06F * side;
        const Point eyeCentre(centre, 0, .134F);
        constexpr Point eyeRadii(.039F, .014F, .018F);
        oval(model, white, eyeCentre, eyeRadii);
        const Point pupilCentre(centre + .004F, -.001F, .151F);
        constexpr Point pupilRadii(.008F, .010F, .003F);
        oval(model, ink, pupilCentre, pupilRadii);
        const Point lidStart(centre - .037F, .006F, .149F);
        const Point lidEnd(centre + .037F, .004F, .149F);
        model.tube(rgb(ink), lidStart, lidEnd, lidRadius);
    }
    stage.add("eyes", model, 0, eyeOutline);
}

/// @brief Shape the jaw, cheeks, hair, ears and nose.
/// @details Offset the chin forwards and taper the bridge of the nose into the brow.
/// @param stage Model library.
void portrait(Stage& stage)
{
    constexpr float creaseWidth = .003F;
    constexpr int creaseSides   = 8;
    constexpr float creaseTip   = .0016F;
    constexpr int noseSides     = 24;
    constexpr float skinShade   = .14F;
    Model model;
    model.loft(rgb(skin), faceProfile, headSides);
    constexpr Point hairCentre(0, .036F, -.055F);
    constexpr Point hairRadii(.151F, .15F, .135F);
    oval(model, hair, hairCentre, hairRadii);
    for (float side : { -1.F, 1.F }) {
        const Point lockCentre(side * .127F, .044F, .028F);
        constexpr Point lockRadii(.021F, .082F, .056F);
        oval(model, hair, lockCentre, lockRadii);
        const Point earCentre(side * .139F, -.047F, .009F);
        constexpr Point earRadii(.036F, .044F, .03F);
        oval(model, skin, earCentre, earRadii);
        const Point innerEar(side * .144F, -.053F, .039F);
        const Point earBend(side * .152F, -.035F, .038F);
        model.tube(rgb(ink), innerEar, earBend, stitchRadius);
        const Point earTip(side * .161F, -.041F, .035F);
        model.tube(rgb(ink), earBend, earTip, stitchRadius);
        const Point cheekTop(side * .085F, -.056F, .126F);
        const Point cheekBase(side * .105F, -.083F, .102F);
        model.tube(rgb(ink), cheekTop, cheekBase, creaseWidth, creaseSides, creaseTip);
    }
    model.loft(rgb(skin), noseProfile, noseSides);
    constexpr Point nostrilStart(.04F, -.061F, .16F);
    constexpr Point nostrilEnd(.049F, -.054F, .154F);
    model.tube(rgb(ink), nostrilStart, nostrilEnd, stitchRadius);
    stage.add("portrait", model, skinShade);
    eyes(stage);
    smile(stage);
}

/// @brief Build a rounded red crown with a thin curved peak.
/// @details A dark edge and two panel seams follow the cap.
/// @param stage Model library.
void cap(Stage& stage)
{
    constexpr Colour rim     = 0x8e1f37U;
    constexpr Colour seam    = 0x99203cU;
    constexpr float capShade = .23F;
    Model model;
    model.loft(rgb(red), crownProfile, headSides);
    constexpr Point rimCentre(0, .068F, .157F);
    constexpr Point rimRadii(.157F, .012F, .141F);
    oval(model, rim, rimCentre, rimRadii);
    constexpr Point peakCentre(0, .076F, .155F);
    constexpr Point peakRadii(.159F, .012F, .143F);
    oval(model, red, peakCentre, peakRadii);
    for (float side : { -1.F, 1.F }) {
        const Point lower(side * .097F, .077F, .131F);
        const Point middle(side * .092F, .17F, .115F);
        model.tube(rgb(seam), lower, middle, stitchRadius);
        const Point upper(side * .061F, .214F, .079F);
        model.tube(rgb(seam), middle, upper, stitchRadius);
    }
    stage.add("cap", model, capShade);
}

/// @brief Fit a folded collar and a curved pocket.
/// @details Put narrow stitches just above the surface of the cotton.
/// @param model Garment geometry.
void tailoring(Model& model)
{
    constexpr Colour collar      = 0xa8c7b6U;
    constexpr float rimRadius    = .012F;
    constexpr float buttonRadius = .008F;
    constexpr Point buttonTop(0, .382F, .177F);
    const Point opening(0, .383F, .174F);
    const Point left(-.086F, .484F, .135F);
    const Point right(.086F, .484F, .135F);
    model.triangle(rgb(skin), left, opening, right);
    constexpr Point neckRight(.073F, .53F, .045F);
    constexpr Point neckLeft(-.073F, .53F, .045F);
    model.quad(rgb(skin), left, right, neckRight, neckLeft);
    for (float side : { -1.F, 1.F }) {
        const Point tip(side * .14F, .383F, .153F);
        const Point neck(side * .092F, .502F, .115F);
        const Point seam(side * .066F, .41F, .166F);
        model.triangle(rgb(collar), neck, seam, tip);
        model.tube(rgb(trim), neck, tip, stitchRadius);
        model.tube(rgb(trim), seam, tip, stitchRadius);
        model.tube(rgb(trim), seam, buttonTop, stitchRadius);
    }
    constexpr Point placket(-.012F, .238F, .181F);
    model.tube(rgb(trim), placket, buttonTop, stitchRadius);
    for (float height : { .276F, .338F }) {
        const Point rimCentre(.006F, height, .183F);
        oval(model, trim, rimCentre, Point(rimRadius));
        const Point buttonCentre(.006F, height, .189F);
        oval(model, green, buttonCentre, Point(buttonRadius));
    }
    const Point inner(.071F, .321F, .176F);
    const Point outer(.186F, .321F, .124F);
    model.tube(rgb(trim), inner, outer, stitchRadius);
    Point previous         = inner;
    constexpr int segments = 12;
    for (int i = 0; i <= segments; ++i) {
        const float angle = glm::pi<float>() * static_cast<float>(i) / segments;
        const Point point = glm::mix(inner, outer, .5F - (.5F * std::cos(angle)))
            + Point(0, -.064F - (.06F * std::sin(angle)), .014F * std::sin(angle));
        model.tube(rgb(trim), previous, point, stitchRadius);
        previous = point;
    }
    model.tube(rgb(trim), previous, outer, stitchRadius);
}

/// @brief Assemble the polo shirt and belt.
/// @details Pivot about the waist. The sleeves move with the upper arms.
/// @param stage Destination.
void shirt(Stage& stage)
{
    constexpr float shirtShade = .18F;
    constexpr Colour leather   = 0x373137U;
    constexpr Colour buckle    = 0x969591U;
    constexpr Colour inset     = 0x353037U;
    constexpr Colour pin       = 0xb7b6afU;
    constexpr float beltShade  = .2F;
    Model model;
    model.loft(rgb(green), torsoProfile, clothSides);
    model.loft(rgb(skin), neckProfile, clothSides);
    tailoring(model);
    stage.add("polo", model, shirtShade);
    stage.bind("polo", [](Point point) {
        const float weight = glm::smoothstep(.01F, .18F, glm::dot(point, vertical));
        return orion::Weights { orion::Influence { .joint = pelvis, .weight = 1 - weight },
            orion::Influence { .joint = torso, .weight = weight } };
    });
    model.loft(rgb(leather), beltProfile, clothSides);
    for (float side : { -1.F, 1.F }) {
        const Point loopCentre(.16F * side, -.012F, .128F);
        constexpr Point loopSize(.021F, .066F, .02F);
        model.box(rgb(blue), loopCentre, loopSize);
    }
    constexpr Point buckleCentre(0, -.012F, .175F);
    constexpr Point buckleSize(.086F, .059F, .018F);
    model.box(rgb(buckle), buckleCentre, buckleSize);
    constexpr Point insetCentre(0, -.012F, .186F);
    constexpr Point insetSize(.057F, .032F, .009F);
    model.box(rgb(inset), insetCentre, insetSize);
    constexpr Point pinCentre(.028F, -.012F, .193F);
    constexpr Point pinSize(.038F, .009F, .008F);
    model.box(rgb(pin), pinCentre, pinSize);
    stage.add("belt", model, beltShade);
}

/// @brief Place a corner of a trouser panel.
/// @details The two inner thigh seams meet at the fork. Above it each panel
/// opens into a half ellipse. Both halves share position and normal on the seam.
/// @param row Section in the rest pose.
/// @param side Left or right leg.
/// @param angle Signed angle from the lateral edge in radians.
/// @return Painted corner with a unit surface normal.
orion::Vertex stitch(Section row, const Side& side, float angle)
{
    const float turn    = row.shared ? .5F * angle : angle;
    const float lateral = side.sign * std::cos(turn);
    const float forward = std::sin(turn);
    const float offset  = row.shared ? 0.F : side.sign * hipOffset;
    const Point position(offset + (row.width * lateral), row.level, row.depth * forward);
    const Point normal = glm::normalize(Point(lateral / row.width, 0, forward / row.depth));
    return { .position = position, .normal = normal, .tint = rgb(blue) };
}

/// @brief Join two circular leg profiles into a common waist.
/// @details Both panels have the same number of intervals. Preserve outward winding.
/// @param model Triangle builder.
/// @param side Joint group for the panel.
void panel(Model& model, const Side& side)
{
    constexpr int steps       = 14;
    constexpr float increment = glm::pi<float>() / steps;
    for (std::size_t index = 1; index < trouserRows.size(); ++index) {
        const Section low  = trouserRows.at(index - 1);
        const Section high = trouserRows.at(index);
        for (int sample = -steps; sample < steps; ++sample) {
            const float first = side.sign * increment * static_cast<float>(sample);
            const float last  = side.sign * increment * static_cast<float>(sample + 1);
            model.patch({ stitch(low, side, first), stitch(high, side, first), stitch(high, side, last),
                stitch(low, side, last) });
        }
    }
}

/// @brief Tailor long trouser legs and low shoes.
/// @details The shoe origin lies below the ankle.
/// @param stage Destination.
void trousers(Stage& stage)
{
    constexpr float trouserShade = .21F;
    constexpr float shoeShade    = .12F;
    constexpr Colour penumbra    = 0x77af58U;
    constexpr Colour shadow      = 0x609551U;
    Model model;
    for (const Side& side : sides) {
        panel(model, side);
        stage.add(side.trouser, model, trouserShade);
        const float knee = glm::dot(stage.rig.position(side.knee()), vertical);
        stage.bind(side.trouser, [knee, side](Point point) {
            const float weight = glm::smoothstep(knee - .14F, knee + .14F, glm::dot(point, vertical));
            const float seat   = glm::smoothstep(-.28F, -.158F, glm::dot(point, vertical));
            return orion::Weights { orion::Influence { .joint = pelvis, .weight = seat },
                orion::Influence { .joint = side.hip(), .weight = weight * (1 - seat) },
                orion::Influence { .joint = side.knee(), .weight = 1 - weight } };
        });
    }
    model.loft(rgb(white), shoeProfile, clothSides);
    stage.add("shoe", model, shoeShade);
    constexpr Point outerCentre(.06F, .003F, 0);
    constexpr Point outerRadii(.53F, .002F, .253F);
    oval(model, penumbra, outerCentre, outerRadii);
    constexpr Point innerCentre(.08F, .005F, 0);
    constexpr Point innerRadii(.27F, .002F, .19F);
    oval(model, shadow, innerCentre, innerRadii);
    stage.add("shade", model, 0, 0);
}

/// @brief Build a palm and a reusable finger segment.
/// @details The joint centres turn with the hand as the fingers close around the club.
/// @param stage Model library.
void handParts(Stage& stage)
{
    constexpr float creaseRadius = .0025F;
    constexpr float palmShade    = .14F;
    constexpr int fingerSides    = 14;
    constexpr float fingerShade  = .15F;
    Model model;
    constexpr Point palmCentre(0, .012F, 0);
    constexpr Point palmRadii(.068F, .071F, .04F);
    oval(model, skin, palmCentre, palmRadii);
    constexpr Point creaseStart(-.03F, .017F, .039F);
    constexpr Point creaseBend(-.008F, .038F, .039F);
    model.tube(rgb(ink), creaseStart, creaseBend, creaseRadius);
    constexpr Point creaseEnd(.037F, .043F, .032F);
    model.tube(rgb(ink), creaseBend, creaseEnd, creaseRadius);
    stage.add("palm", model, palmShade);
    model.loft(rgb(skin), fingerProfile, fingerSides);
    stage.add("finger", model, fingerShade);
}

/// @brief Build the arm segments and grip.
/// @details Sleeve and elbow use a unit shoulder to joint axis.
/// @param stage Model library.
void arms(Stage& stage)
{
    constexpr float shoulderRadius = .068F;
    constexpr float upperRadius    = .06F;
    constexpr float armShade       = .16F;
    constexpr float elbowRadius    = .066F;
    constexpr float wristRadius    = .051F;
    Model model;
    model.tube(rgb(skin), { 0, 0, 0 }, { 0, 1, 0 }, shoulderRadius, limbSides, upperRadius);
    model.loft(rgb(green), sleeve, limbSides);
    stage.add("sleeve", model, armShade);
    model.tube(rgb(skin), { 0, 0, 0 }, { 0, 1, 0 }, elbowRadius, limbSides, wristRadius);
    constexpr Point elbowRadii(.066F, .167F, .066F);
    oval(model, skin, { 0, 0, 0 }, elbowRadii);
    stage.add("arm", model, armShade);
    handParts(stage);
}

/// @brief Finish the club with a dark grip and a polished metal head.
/// @details The shaft runs along the local negative Y axis.
/// @param stage Model library.
void equipment(Stage& stage)
{
    constexpr float shaftRadius  = .011F;
    constexpr int shaftSides     = 18;
    constexpr float shaftTip     = .008F;
    constexpr Colour leather     = 0x523826U;
    constexpr float gripRadius   = .023F;
    constexpr int gripSides      = 16;
    constexpr float gripTip      = .017F;
    constexpr Colour chrome      = 0xe5e4ebU;
    constexpr float chromeRadius = .014F;
    constexpr float shaftShade   = .21F;
    constexpr float shaftOutline = .72F;
    constexpr Colour steel       = 0xbfc1c4U;
    constexpr Colour shine       = 0xf6f4edU;
    constexpr float grooveWidth  = .0033F;
    constexpr float headShade    = .32F;
    Model model;
    constexpr Point shaftTop(0, .124F, 0);
    constexpr Point shaftBase(0, -.926F, 0);
    model.tube(rgb(ink), shaftTop, shaftBase, shaftRadius, shaftSides, shaftTip);
    constexpr Point gripTop(0, .115F, 0);
    constexpr Point gripBase(0, -.1F, 0);
    model.tube(rgb(leather), gripTop, gripBase, gripRadius, gripSides, gripTip);
    constexpr Point chromeTop(0, -.103F, 0);
    constexpr Point chromeBase(0, -.887F, 0);
    model.tube(rgb(chrome), chromeTop, chromeBase, chromeRadius, shaftSides, shaftRadius);
    stage.add("shaft", model, shaftShade, shaftOutline);
    constexpr Point headCentre(.042F, 0, 0);
    constexpr Point headRadii(.096F, .053F, .062F);
    oval(model, steel, headCentre, headRadii);
    constexpr Point shineCentre(.054F, .019F, .026F);
    constexpr Point shineRadii(.082F, .031F, .037F);
    oval(model, shine, shineCentre, shineRadii);
    constexpr Point grooveStart(-.018F, .021F, .054F);
    constexpr Point grooveBend(.044F, .006F, .068F);
    model.tube(rgb(ink), grooveStart, grooveBend, grooveWidth);
    constexpr Point grooveEnd(.108F, -.028F, .046F);
    model.tube(rgb(ink), grooveBend, grooveEnd, grooveWidth);
    stage.add("wood", model, headShade);
}
}

void costume(Stage& stage)
{
    portrait(stage);
    cap(stage);
    shirt(stage);
    trousers(stage);
    arms(stage);
    equipment(stage);
}
}
