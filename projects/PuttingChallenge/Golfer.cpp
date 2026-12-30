#include "Stage.h"

namespace PuttingChallenge {
namespace {
constexpr Colour skin  = 0xffda38U; ///< Complexion in sunlight.
constexpr Colour green = 0x91e2d0U; ///< Shirt colour.
constexpr Colour hair  = 0x302132U; ///< Hair and eyebrows.
constexpr Colour red   = 0xe53750U; ///< Cap colour.
constexpr Colour trim  = 0x226166U; ///< Collar and cuffs.

/// @brief Assemble the face and hair.
/// @details The eyes look along the local positive Z axis before the head turns.
/// @param stage Model library.
void portrait(Stage& stage)
{
    Model m;
    m.loft(rgb(skin),
        { { -.191F, .061F, .057F, .066F }, { -.173F, .098F, .089F, .05F }, { -.105F, .123F, .127F, .021F },
            { -.021F, .136F, .141F, .005F }, { .107F, .14F, .133F }, { .159F, .104F, .111F } });
    oval(m, hair, { 0, .017F, -.058F }, { .154F, .16F, .128F });
    oval(m, 0xb96826U, { 0, -.064F, .151F }, { .034F, .012F, .035F });
    oval(m, skin, { 0, -.048F, .146F }, { .029F, .021F, .068F });
    oval(m, skin, { 0, -.055F, .198F }, { .039F, .019F, .023F });
    for (float s : { -1.F, 1.F }) {
        oval(m, hair, { .123F * s, .042F, .031F }, { .025F, .086F, .05F });
        oval(m, skin, { .139F * s, -.039F, .008F }, { .038F, .05F, .031F });
        oval(m, 0xd38b26U, { .152F * s, -.042F, .032F }, { .009F, .022F, .007F });
        m.tube(rgb(hair), { .017F * s, .039F, .144F }, { .084F * s, .046F, .115F }, .011F, 9, .008F);
        m.tube(rgb(hair), { .084F * s, .046F, .115F }, { .106F * s, .038F, .096F }, .008F, 9, .003F);
        m.tube(rgb(0x9c5522U), { .056F * s, -.058F, .137F }, { .077F * s, -.079F, .122F }, .003F);
        m.tube(rgb(ink), { .051F * s, -.101F, .14F }, { .078F * s, -.089F, .122F }, .0045F, 8, .003F);
    }
    stage.add("portrait", m, .77F);
    for (float s : { -1.F, 1.F }) {
        oval(m, white, { s * .046F, 0, .136F }, { .037F, .031F, .023F });
        oval(m, ink, { s * .046F - .009F, .002F, .157F }, { .0095F, .014F, .008F });
    }
    stage.add("eyes", m, 0);
    oval(m, 0x421525U, { 0, 0, 0 }, { .064F, .035F, .016F });
    oval(m, white, { 0, .017F, .007F }, { .055F, .011F, .011F });
    oval(m, 0xf97472U, { 0, -.019F, .009F }, { .036F, .011F, .01F });
    stage.add("mouth", m, 0);
}

/// @brief Build the baseball cap.
/// @details The peak projects over the eyes. A stitched star marks the crown.
/// @param stage Model library.
void cap(Stage& stage)
{
    Model m;
    m.loft(rgb(red),
        { { .075F, .166F, .177F }, { .161F, .166F, .171F }, { .206F, .136F, .139F }, { .228F, .06F, .081F },
            { .231F, .016F, .02F } });
    oval(m, 0x9a1737U, { 0, .075F, .116F }, { .18F, .015F, .154F });
    oval(m, red, { 0, .084F, .116F }, { .18F, .014F, .154F });
    oval(m, 0xa9203eU, { 0, .235F, 0 }, { .022F, .012F, .022F });
    for (float side : { -1.F, 1.F }) {
        m.tube(rgb(0xb52341U), { .105F * side, .086F, .14F }, { .097F * side, .163F, .14F }, .003F);
        m.tube(rgb(0xb52341U), { .097F * side, .163F, .14F }, { .041F * side, .22F, .076F }, .003F);
    }
    for (int i = 0; i < 5; ++i) {
        const float a = static_cast<float>(i) * glm::two_pi<float>() / 5;
        const Point p(.037F * std::sin(a), .146F + .037F * std::cos(a), .179F);
        const Point d(.015F * std::cos(a), -.015F * std::sin(a), 0);
        m.triangle(rgb(white), Point(0, .146F, .179F) + d, Point(0, .146F, .179F) - d, p);
    }
    stage.add("cap", m, .88F);
}

/// @brief Assemble the polo shirt.
/// @details Pivot about the waist. The two sleeves move with the upper arms.
/// @param stage Destination.
void shirt(Stage& stage)
{
    Model m;
    m.loft(rgb(green),
        { { -.016F, .197F, .145F }, { .046F, .224F, .16F }, { .15F, .217F, .166F, .016F }, { .34F, .244F, .154F },
            { .427F, .216F, .125F }, { .472F, .138F, .105F }, { .481F, .09F, .09F } });
    m.tube(rgb(skin), { 0, .423F, 0 }, { 0, .641F, 0 }, .085F, 20, .08F);
    m.tube(rgb(trim), { 0, .451F, 0 }, { 0, .487F, 0 }, .121F, 24, .119F);
    m.tube(rgb(trim), { 0, .312F, .167F }, { 0, .45F, .125F }, .011F, 10);
    for (float side : { -1.F, 1.F }) {
        m.triangle(rgb(trim), { 0, .429F, .147F }, { .081F * side, .367F, .158F }, { .134F * side, .464F, .073F });
        m.triangle(rgb(0xf6f8dcU), { 0, .441F, .15F }, { .077F * side, .382F, .159F }, { .123F * side, .484F, .076F });
    }
    for (float y : { .332F, .374F, .413F }) {
        oval(m, white, { 0, y, .176F - (y - .33F) * .29F }, Point(.007F));
    }
    m.tube(rgb(trim), { .077F, .292F, .156F }, { .153F, .292F, .126F }, .006F);
    m.tube(rgb(trim), { .077F, .292F, .156F }, { .077F, .222F, .164F }, .003F);
    m.tube(rgb(trim), { .153F, .292F, .126F }, { .153F, .222F, .133F }, .003F);
    m.tube(rgb(trim), { .077F, .222F, .164F }, { .153F, .222F, .133F }, .003F);
    stage.add("polo", m, .85F);
    m.loft(rgb(ink), { { -.2F, .157F, .125F }, { -.106F, .21F, .166F }, { .002F, .202F, .149F } });
    m.loft(rgb(0x553233U), { { -.044F, .216F, .166F }, { -.004F, .211F, .162F } });
    m.box(rgb(gold), { 0, -.026F, .164F }, { .082F, .041F, .011F });
    stage.add("belt", m);
}

/// @brief Tailor trousers and shoes.
/// @details The shoe origin lies below the ankle.
/// @param stage Destination.
void trousers(Stage& stage)
{
    Model m;
    m.loft(rgb(0x212138U),
        { { .095F, .105F, .119F }, { .121F, .111F, .127F }, { .18F, .092F, .102F }, { .415F, .099F, .108F, .016F },
            { .61F, .116F, .128F }, { .768F, .124F, .146F }, { .833F, .103F, .115F } });
    stage.add("leg", m);
    m.loft(rgb(ink), { { .004F, .103F, .162F, .064F }, { .024F, .109F, .174F, .064F }, { .035F, .105F, .17F, .064F } });
    m.loft(rgb(white),
        { { .034F, .105F, .17F, .064F }, { .071F, .103F, .169F, .064F }, { .083F, .094F, .154F, .054F },
            { .135F, .084F, .088F, -.006F } });
    for (float z : { .085F, .116F }) {
        m.tube(rgb(ink), { -.055F, .104F - (z - .085F) * .8F, z }, { .055F, .104F - (z - .085F) * .8F, z }, .005F);
    }
    stage.add("shoe", m, .65F);
    oval(m, 0x77af58U, { 0, .003F, 0 }, { .48F, .002F, .253F });
    oval(m, 0x609551U, { 0, .005F, 0 }, { .215F, .002F, .19F });
    stage.add("shade", m, 0);
}

/// @brief Build arm segments, hands and club.
/// @details The shaft runs along the local negative Y axis from the grip.
/// @param stage Destination.
void equipment(Stage& stage)
{
    Model m;
    m.tube(rgb(skin), { 0, 0, 0 }, { 0, 1, 0 }, .072F, 16, .063F);
    oval(m, green, { 0, 0, 0 }, { .096F, .256F, .096F });
    m.tube(rgb(green), { 0, 0, 0 }, { 0, .643F, 0 }, .096F, 16, .103F);
    m.tube(rgb(trim), { 0, .628F, 0 }, { 0, .68F, 0 }, .104F, 16);
    stage.add("sleeve", m, .65F);
    m.tube(rgb(skin), { 0, 0, 0 }, { 0, 1, 0 }, .068F, 16, .043F);
    oval(m, skin, { 0, 0, 0 }, { .068F, .146F, .068F });
    stage.add("arm", m, .74F);
    oval(m, skin, { 0, 0, 0 }, { .062F, .076F, .064F });
    oval(m, skin, { .019F, .019F, .042F }, { .047F, .028F, .036F });
    stage.add("glove", m, .6F);
    m.tube(rgb(ink), { 0, .13F, 0 }, { 0, -.93F, 0 }, .012F, 12, .008F);
    m.tube(rgb(0x4a2942U), { 0, .102F, 0 }, { 0, -.102F, 0 }, .022F, 12, .017F);
    m.tube(rgb(white), { 0, .086F, 0 }, { 0, .095F, 0 }, .023F, 12);
    m.tube(rgb(0xa4b9c5U), { 0, -.107F, 0 }, { 0, -.88F, 0 }, .0115F, 12, .0085F);
    stage.add("shaft", m);
    oval(m, 0x231d30U, { .039F, 0, 0 }, { .082F, .044F, .062F });
    oval(m, 0x75647aU, { .039F, .028F, .011F }, { .049F, .017F, .036F });
    stage.add("wood", m);
}
}
void costume(Stage& stage)
{
    portrait(stage);
    cap(stage);
    shirt(stage);
    trousers(stage);
    equipment(stage);
}
}
