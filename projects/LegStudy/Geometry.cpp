#include "Geometry.h"
#include "Hip.h"
#include "Leg.h"
#include "orion/Deformation.h"
#include "orion/Skeleton.h"
#include "orion/World.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <glm/common.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/matrix.hpp>
#include <map>
#include <memory>
#include <orion/Project.h>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace LegStudy {
namespace {
/// @brief Select a binding from the anatomical role of a part.
/// @details Joint boundaries come from the neutral skeleton.
enum class Kind : std::uint8_t {
    Rigid, ///< Bone on a single joint frame.
    Surface, ///< Outer skin.
    Upper, ///< Hip and adductor muscles.
    Front, ///< Quadriceps with patella guidance.
    Back, ///< Hamstrings.
    Calf, ///< Gastrocnemius and soleus.
    Lower, ///< Other lower leg muscles.
    Fibrous, ///< Fibrous attachments without muscle expansion.
    Plantar ///< Foot muscles.
};

/// @brief Assign a rest mesh to a tissue group.
/// @details Each file contains a subset of the same right leg.
struct Part final {
    const char* file; ///< Relative name in the atlas folder.
    Kind kind; ///< Tissue role.
    Point tint; ///< Display colour.
    Root origin = Root::Free; ///< Attachment model.
    Joint frame = Pelvis; ///< Rigid parent when applicable.
};

constexpr Point ivory { .98F, .87F, .67F }; ///< Mineral surface colour.
constexpr std::array bones {
    Part { .file = "Pelvis", .kind = Kind::Rigid, .tint = ivory, .frame = Pelvis },
    Part { .file = "Femur", .kind = Kind::Rigid, .tint = ivory, .frame = Hip },
    Part { .file = "Shin", .kind = Kind::Rigid, .tint = ivory, .frame = Knee },
    Part { .file = "Patella", .kind = Kind::Rigid, .tint = { 1, .65F, .24F }, .frame = Patella },
    Part { .file = "Foot", .kind = Kind::Rigid, .tint = ivory, .frame = Ankle },
    Part { .file = "First", .kind = Kind::Rigid, .tint = ivory, .frame = Hallux },
    Part { .file = "Second", .kind = Kind::Rigid, .tint = ivory, .frame = Second },
    Part { .file = "Third", .kind = Kind::Rigid, .tint = ivory, .frame = Third },
    Part { .file = "Fourth", .kind = Kind::Rigid, .tint = ivory, .frame = Fourth },
    Part { .file = "Fifth", .kind = Kind::Rigid, .tint = ivory, .frame = Fifth },
    Part { .file = "SecondMiddle", .kind = Kind::Rigid, .tint = ivory, .frame = SecondMiddle },
    Part { .file = "ThirdMiddle", .kind = Kind::Rigid, .tint = ivory, .frame = ThirdMiddle },
    Part { .file = "FourthMiddle", .kind = Kind::Rigid, .tint = ivory, .frame = FourthMiddle },
    Part { .file = "FifthMiddle", .kind = Kind::Rigid, .tint = ivory, .frame = FifthMiddle },
    Part { .file = "FirstTip", .kind = Kind::Rigid, .tint = ivory, .frame = HalluxTip },
    Part { .file = "SecondTip", .kind = Kind::Rigid, .tint = ivory, .frame = SecondTip },
    Part { .file = "ThirdTip", .kind = Kind::Rigid, .tint = ivory, .frame = ThirdTip },
    Part { .file = "FourthTip", .kind = Kind::Rigid, .tint = ivory, .frame = FourthTip },
    Part { .file = "FifthTip", .kind = Kind::Rigid, .tint = ivory, .frame = FifthTip }
}; ///< The patella moves independently of the femur and tibia.
constexpr std::array muscles {
    Part { .file = "Hip", .kind = Kind::Upper, .tint = { .76F, .24F, .20F }, .origin = Root::Pelvic },
    Part { .file = "Adductors", .kind = Kind::Upper, .tint = { .69F, .19F, .18F }, .origin = Root::Pelvic },
    Part { .file = "Quadriceps", .kind = Kind::Front, .tint = { .96F, .34F, .23F }, .origin = Root::Pelvic },
    Part { .file = "Hamstrings", .kind = Kind::Back, .tint = { .80F, .21F, .20F }, .origin = Root::Pelvic },
    Part { .file = "Calf", .kind = Kind::Calf, .tint = { .93F, .32F, .22F } },
    Part { .file = "Flexors", .kind = Kind::Lower, .tint = { .70F, .21F, .18F } },
    Part { .file = "Plantar", .kind = Kind::Plantar, .tint = { .81F, .32F, .25F } },
}; ///< Superficial muscle groups.
constexpr std::array deep {
    Part { .file = "Piriformis", .kind = Kind::Upper, .tint = { .86F, .33F, .24F }, .origin = Root::Rotator },
    Part { .file = "GemellusSuperior", .kind = Kind::Upper, .tint = { .97F, .47F, .32F }, .origin = Root::Rotator },
    Part { .file = "ObturatorInternus", .kind = Kind::Upper, .tint = { .83F, .19F, .32F }, .origin = Root::Wrapped },
    Part { .file = "GemellusInferior", .kind = Kind::Upper, .tint = { .94F, .39F, .30F }, .origin = Root::Rotator },
    Part { .file = "ObturatorExternus", .kind = Kind::Upper, .tint = { .71F, .21F, .33F }, .origin = Root::Rotator },
    Part { .file = "QuadratusFemoris", .kind = Kind::Upper, .tint = { .88F, .26F, .22F }, .origin = Root::Rotator },
    Part { .file = "InnerHip", .kind = Kind::Upper, .tint = { .78F, .22F, .20F }, .origin = Root::Pelvic },
    Part { .file = "InnerAdductors", .kind = Kind::Upper, .tint = { .70F, .19F, .24F }, .origin = Root::Pelvic },
    Part { .file = "Intermedius", .kind = Kind::Front, .tint = { .94F, .36F, .30F } },
    Part { .file = "Semimembranosus", .kind = Kind::Back, .tint = { .74F, .21F, .23F }, .origin = Root::Pelvic },
    Part { .file = "Soleus", .kind = Kind::Calf, .tint = { .87F, .30F, .25F } },
}; ///< Deep rotators and the underlying hip, thigh and calf muscles.
constexpr std::array tendons {
    Part { .file = "Tendon", .kind = Kind::Fibrous, .tint = { .98F, .72F, .32F } },
    Part { .file = "ObturatorTendon", .kind = Kind::Fibrous, .tint = { 1.F, .84F, .48F }, .origin = Root::Wrapped }
}; ///< Lower leg tendons and the reflected hip tendon.
constexpr std::array fascia { Part {
    .file = "Fascia", .kind = Kind::Fibrous, .tint = { .51F, .85F, .92F } } }; ///< Iliotibial tract.
constexpr std::array shell { Part {
    .file = "Skin", .kind = Kind::Surface, .tint = { .91F, .64F, .46F } } }; ///< Continuous outer layer.
constexpr std::size_t triangle = 3; ///< Corners per face.

/// @brief List the parts of a view.
/// @details Return a span over static descriptors.
/// @param view Requested layer.
/// @return Atlas sections for the layer.
std::span<const Part> parts(View view)
{
    switch (view) {
    case View::Bones:
        return bones;
    case View::Muscles:
        return muscles;
    case View::DeepMuscles:
        return deep;
    case View::Tendons:
        return tendons;
    case View::Fascia:
        return fascia;
    case View::Skin:
        return shell;
    default:
        throw std::invalid_argument("Unknown leg layer");
    }
}

/// @brief Blend two adjacent joints over a smooth attachment zone.
/// @details Input positions share the same axis in metres.
/// @param start First frame.
/// @param end Second frame.
/// @param offset Distance from the middle of the zone.
/// @param width Half length of the zone.
/// @return Normalised joint contributions.
orion::Weights blend(std::size_t start, std::size_t end, float offset, float width)
{
    const float fraction = glm::smoothstep(-width, width, offset);
    return { orion::Influence { .joint = start, .weight = 1 - fraction },
        orion::Influence { .joint = end, .weight = fraction } };
}

/// @brief Locate the centre line of a toe across a transverse section.
/// @details Follow the splay from the base to the distal joint. Keep the line inside the pad beyond that joint.
/// @param bind Atlas rig.
/// @param toe Digit to measure.
/// @param point Rest vertex in metres.
/// @return Lateral coordinate in metres.
float centreLine(const orion::Skeleton& bind, const Digit& toe, Point point)
{
    const Point base       = bind.position(toe.base);
    const Point ray        = bind.position(toe.tip) - base;
    constexpr float padEnd = 1.25F;
    const float distance   = glm::dot(point - base, posterior) / glm::dot(ray, posterior);
    return glm::dot(base + (glm::clamp(distance, 0.F, padEnd) * ray), lateral);
}

/// @brief Bind one pad along a chain of phalanges.
/// @details Use nested smooth transitions. Each hinge transfers only the weight received from its parent.
/// @param bind Atlas rig.
/// @param toe Digit to bind.
/// @param point Rest vertex in metres.
/// @return Weights for the foot and up to three phalanges.
orion::Weights padWeights(const orion::Skeleton& bind, const Digit& toe, Point point)
{
    constexpr float spread = 1.25F;
    const float width      = spread * toe.radius;
    const float baseWidth  = toe.base == Hallux ? .028F : .022F;

    const float base = glm::smoothstep(-baseWidth, baseWidth, glm::dot(bind.position(toe.base) - point, posterior));
    const float next = base * glm::smoothstep(-width, width, glm::dot(bind.position(toe.next) - point, posterior));
    const float tip  = toe.next == toe.tip
        ? 0.F
        : next * glm::smoothstep(-toe.radius, toe.radius, glm::dot(bind.position(toe.tip) - point, posterior));
    return { orion::Influence { .joint = Ankle, .weight = 1 - base },
        orion::Influence { .joint = toe.base, .weight = base - next },
        orion::Influence { .joint = toe.next, .weight = next - tip },
        orion::Influence { .joint = toe.tip, .weight = tip } };
}

/// @brief Blend the web between adjacent rays.
/// @details Merge the ankle contributions. Orion normalises the four strongest influences at bind time.
/// @param left Medial digit weights.
/// @param right Lateral digit weights.
/// @param fraction Lateral share of the web.
/// @return Normalised by the skin on construction.
orion::Weights webWeights(orion::Weights left, orion::Weights right, float fraction)
{
    for (orion::Influence& influence : left) {
        influence.weight *= 1 - fraction;
    }
    for (orion::Influence& influence : right) {
        influence.weight *= fraction;
    }
    left.front().weight += right.front().weight;
    for (std::size_t i = 1; i < right.size(); ++i) {
        orion::Influence* const least = std::ranges::min_element(left, { }, &orion::Influence::weight);
        if (right.at(i).weight > least->weight) {
            *least = right.at(i);
        }
    }
    return left;
}

/// @brief Follow adjacent toe rays along the forefoot.
/// @details Blend broadly over the metatarsals. Narrow the transition at the web so each free pad follows its own
/// bones.
/// @param bind Reference rig.
/// @param point Surface point.
/// @return Contributions from the foot and the adjacent digits.
orion::Weights toeWeights(const orion::Skeleton& bind, Point point)
{
    const float x     = glm::dot(point, lateral);
    std::size_t index = 1;
    while ((index + 1 < digits.size()) && (x > centreLine(bind, digits.at(index), point))) {
        ++index;
    }
    const Digit& left         = digits.at(index - 1);
    const Digit& right        = digits.at(index);
    const float medial        = centreLine(bind, left, point);
    const float outer         = centreLine(bind, right, point);
    const float boundary      = glm::mix(medial, outer, left.radius / (left.radius + right.radius));
    const float beyond        = glm::dot(bind.position(left.base) - point, posterior);
    constexpr float webLength = .043F;
    constexpr float half      = .5F;
    constexpr float edge      = .09F;
    const float blendWidth    = (outer - medial) * glm::mix(half, edge, glm::smoothstep(0.F, webLength, beyond));
    const float mix           = glm::smoothstep(-blendWidth, blendWidth, x - boundary);
    return webWeights(padWeights(bind, left, point), padWeights(bind, right, point), mix);
}

/// @brief Assign joint contributions through the knee fold.
/// @details The patella carries the front of the knee. A broader zone spreads posterior compression.
/// @param offset Position relative to the knee.
/// @param kind Compartment of the point.
/// @return Normalised weights.
orion::Weights kneeWeights(Point offset, Kind kind)
{
    constexpr float width      = .092F;
    constexpr float guideStart = -.025F;
    constexpr float guideEnd   = .012F;
    constexpr float capHeight  = .017F;
    const float front
        = kind == Kind::Front ? 1.F : 1.F - glm::smoothstep(guideStart, guideEnd, glm::dot(offset, posterior));
    const float centre     = 1.F - glm::smoothstep(capHeight, width, std::abs(glm::dot(offset, vertical)));
    const float guide      = centre * front;
    orion::Weights weights = blend(Knee, Hip, glm::dot(offset, vertical), width);
    weights.at(0).weight *= 1 - guide;
    weights.at(1).weight *= 1 - guide;
    weights.at(2) = { .joint = Patella, .weight = guide };
    return weights;
}

/// @brief Bind the limb from hip to toes.
/// @details Rigid frames keep constant bone lengths. The ankle blends diagonally towards the instep.
/// @param bind Neutral skeleton.
/// @param part Anatomical group.
/// @param point Rest vertex.
/// @return Skinning weights.
orion::Weights influences(const orion::Skeleton& bind, const Part& part, Point point)
{
    if (part.kind == Kind::Rigid) {
        return { orion::Influence { .joint = part.frame, .weight = 1 } };
    }
    constexpr float upperThigh = .16F;
    constexpr float hipWidth   = .14F;
    constexpr float calfTop    = -.14F;
    constexpr float forefoot   = -.030F;
    constexpr float ankleWidth = .065F;
    const Point knee           = point - bind.position(Knee);
    const Point ankle          = point - bind.position(Ankle);
    if (glm::dot(knee, vertical) > upperThigh) {
        return blend(Hip, Pelvis, glm::dot(point, vertical) - glm::dot(bind.position(Hip), vertical), hipWidth);
    }
    if (glm::dot(knee, vertical) > calfTop) {
        return kneeWeights(knee, part.kind);
    }
    if (glm::dot(point, posterior) < forefoot) {
        return toeWeights(bind, point);
    }
    constexpr float slope = .45F;
    const float instep    = std::max(0.F, -glm::dot(ankle, posterior)) * slope;
    return blend(Ankle, Knee, glm::dot(ankle, vertical) - instep, ankleWidth);
}

/// @brief Project a point across a muscle belly.
/// @details The transverse displacement falls to zero near the ends of the belly.
/// @param point Neutral point in metres.
/// @param path Muscle path index.
/// @return Radial vector in the rest frame.
Point radialVector(Point point, std::size_t path)
{
    constexpr std::array centres { Point(.102F, .649F, .004F), Point(.087F, .647F, .024F), Point(.083F, .292F, .039F),
        Point(.091F, .270F, .040F) };
    constexpr std::array widths { .192F, .184F, .152F, .152F };
    const Point radial = point - centres.at(path);
    const float weight = 1 - glm::smoothstep(0.F, widths.at(path), std::abs(glm::dot(radial, vertical)));
    return weight * Point(glm::dot(radial, lateral), 0, glm::dot(radial, posterior));
}

/// @brief Couple the muscle and skin response.
/// @details Blend the opposing muscle fields across the sides of each segment. Preserve the tendon anchors.
/// @param point Neutral point in metres.
/// @param kind Anatomical compartment.
/// @return Weighted rest vectors for the four paths.
Response response(Point point, Kind kind)
{
    constexpr Point zero(0);
    if ((kind == Kind::Rigid) || (kind == Kind::Fibrous) || (kind == Kind::Plantar)) {
        return { zero, zero, zero, zero };
    }
    constexpr float thighFront     = -.024F;
    constexpr float thighBack      = .044F;
    constexpr float shinFront      = .013F;
    constexpr float shinBack       = .070F;
    constexpr std::size_t anterior = 3;
    const float back               = glm::smoothstep(thighFront, thighBack, glm::dot(point, posterior));
    const float calf               = glm::smoothstep(shinFront, shinBack, glm::dot(point, posterior));
    return { radialVector(point, 0) * (1 - back), radialVector(point, 1) * back, radialVector(point, 2) * calf,
        radialVector(point, anterior) * (1 - calf) };
}

/// @brief Load one validated triangle group.
/// @details If the asset is unavailable, throw a runtime error.
/// @param part Group to read.
/// @return Rest mesh with flat face normals.
orion::Mesh load(const Part& part)
{
    const std::filesystem::path directory = std::filesystem::read_symlink("/proc/self/exe").parent_path() / "LegStudy";
    const std::filesystem::path path      = directory / (std::string(part.file) + ".obj");
    std::ifstream stream(path);
    if (!stream) {
        throw std::runtime_error("Missing Leg Study asset " + path.string());
    }
    return orion::readObj(stream);
}

/// @brief Sum area normals per shared position.
/// @details Recompute normals after deformation. Keep the transformed normal on a collapsed face.
/// @param mesh Deformed triangles.
/// @param indices Shared indices for the triangle corners.
/// @param size Number of shared vertices.
void smooth(Corners& mesh, const std::vector<std::size_t>& indices, std::size_t size)
{
    std::vector<Point> normals(size, Point(0));
    for (std::size_t i = 0; i < mesh.size(); i += triangle) {
        const Point start  = mesh.at(i).position;
        const Point normal = glm::cross(mesh.at(i + 1).position - start, mesh.at(i + 2).position - start);
        for (std::size_t j = 0; j < triangle; ++j) {
            normals.at(indices.at(i + j)) += normal;
        }
    }
    for (std::size_t i = 0; i < mesh.size(); ++i) {
        const Point normal          = normals.at(indices.at(i));
        constexpr float minimumArea = 1.e-12F;
        if (glm::length(normal) > minimumArea) {
            mesh.at(i).normal = glm::normalize(normal);
        }
    }
}
}

HipJoint::HipJoint()
    : m_socket(load(bones.front()))
    , m_femur(load(bones.at(1)))
{
}

Layer::Layer(const orion::Skeleton& bind, View view)
{
    auto mesh = std::make_shared<Corners>();
    std::vector<orion::Weights> weights;
    std::vector<Root> regions;
    std::vector<Point> originals;
    for (const Part& part : parts(view)) {
        const orion::Mesh asset = load(part);
        std::map<std::array<float, triangle>, std::size_t> indices;
        for (orion::Vertex vertex : *asset) {
            const Point point         = vertex.position;
            const auto [entry, fresh] = indices.try_emplace(
                { glm::dot(point, lateral), glm::dot(point, vertical), glm::dot(point, posterior) }, m_response.size());
            if (fresh) {
                regions.push_back(part.origin);
                originals.push_back(point);
                m_response.push_back(response(point, part.kind));
                weights.push_back(influences(bind, part, point));
            }
            m_indices.push_back(entry->second);
            vertex.tint             = part.tint;
            constexpr float ambient = .13F;
            vertex.unlit            = ambient;
            mesh->push_back(vertex);
        }
    }
    smooth(*mesh, m_indices, m_response.size());
    m_rest = mesh;
    bindSamples(bind, weights);
    storeSource(bind, std::move(originals), std::move(weights));
    if (std::ranges::any_of(regions, [](Root root) { return root != Root::Free; })) {
        m_dependencies.include(Hip);
        m_dependencies.include(Pelvis);
        const orion::Mesh pelvis = load(bones.front());
        const orion::Mesh femur  = load(bones.at(1));
        auto binding             = std::make_shared<HipBinding>(bind, pelvis, femur);
        for (std::size_t i = 0; i < regions.size(); ++i) {
            binding->add(regions.at(i), m_source->points.at(i), i);
        }
        m_binding = binding;
    }
}

void Layer::storeSource(const orion::Skeleton& bind, std::vector<Point> originals, std::vector<orion::Weights> weights)
{
    auto source      = std::make_shared<orion::PoseSource>();
    source->rest     = m_rest;
    source->points   = std::move(originals);
    source->weights  = std::move(weights);
    source->response = m_response;
    source->indices  = m_indices;
    for (std::size_t i = 0; i < Count; ++i) {
        source->inverse.push_back(glm::inverse(bind.matrix(i)));
    }
    m_source = source;
}

void Layer::dependencies(const std::vector<orion::Weights>& weights)
{
    for (const orion::Weights& group : weights) {
        for (const orion::Influence& value : group) {
            if (value.weight > 0) {
                m_dependencies.include(value.joint);
            }
        }
    }
    constexpr std::array frames { Hip, Hip, Knee, Knee };
    for (const Response& response : m_response) {
        for (std::size_t i = 0; i < frames.size(); ++i) {
            if (response.at(i) != Point(0)) {
                m_channels.at(i) = true;
                m_dependencies.include(frames.at(i));
            }
        }
    }
}

void Layer::bindSamples(const orion::Skeleton& bind, const std::vector<orion::Weights>& weights)
{
    dependencies(weights);
    auto samples = std::make_shared<Corners>();
    std::vector<orion::Weights> selected;
    const std::size_t unseen = m_indices.size();
    m_samples.assign(weights.size(), unseen);
    // Prefer faces with three new points. Every face sent to Skin is an original triangle.
    for (std::size_t wanted = triangle; wanted > 0; --wanted) {
        for (std::size_t i = 0; i < m_indices.size(); i += triangle) {
            std::size_t fresh = 0;
            for (std::size_t j = 0; j < triangle; ++j) {
                fresh += static_cast<std::size_t>(m_samples.at(m_indices.at(i + j)) == unseen);
            }
            if (fresh != wanted) {
                continue;
            }
            for (std::size_t j = 0; j < triangle; ++j) {
                const std::size_t point = m_indices.at(i + j);
                m_samples.at(point)     = samples->size();
                samples->push_back(m_rest->at(i + j));
                selected.push_back(weights.at(point));
            }
        }
    }
    m_skin = std::make_shared<orion::Skin>(bind, samples, std::move(selected));
}

orion::Mesh Layer::rest() const
{
    return m_rest;
}

bool Layer::changed(
    const orion::Skeleton& first, const orion::Skeleton& second, const Tissues& before, const Tissues& after) const
{
    for (std::size_t i = 0; i < m_channels.size(); ++i) {
        if (m_channels.at(i) && !orion::exactEqual(before.at(i).radialScale, after.at(i).radialScale)) {
            return true;
        }
    }
    return m_dependencies.changed(first, second);
}

orion::Mesh Layer::render(const orion::Skeleton& pose, const Tissues& tissues) const
{
    Work work;
    prepare(pose, tissues, work, nullptr);
    solve(pose, work);
    return expand(work);
}

void Layer::prepare(const orion::Skeleton& pose, const Tissues& tissues, Work& work, orion::PoseDevice* device) const
{
    constexpr std::array frames { Hip, Hip, Knee, Knee };
    orion::RadialMotion displacement { };
    for (std::size_t i = 0; i < frames.size(); ++i) {
        displacement.at(i) = glm::mat3_cast(pose.orientation(frames.at(i))) * (tissues.at(i).radialScale - 1);
    }
    work.normals.clear();
    if (device != nullptr) {
        work.points = device->deform(m_source, pose, displacement);
    } else {
        const orion::Mesh posed = m_skin->deformDualQuaternion(pose);
        work.points.resize(m_response.size());
        for (std::size_t sample = 0; sample < m_response.size(); ++sample) {
            Point lift(0);
            for (std::size_t i = 0; i < frames.size(); ++i) {
                lift += displacement.at(i) * m_response.at(sample).at(i);
            }
            work.points.at(sample) = posed->at(m_samples.at(sample)).position + lift;
        }
    }
    if (m_binding != nullptr) {
        if (!work.contact) {
            work.contact.emplace(*m_binding);
        }
        work.contact->prepare(pose, work.points, device);
    }
}

void Layer::solve(const orion::Skeleton& pose, Work& work) const
{
    work.accepted = !work.contact || work.contact->constrain(pose, work.points, m_indices);
}

void Layer::normals(Work& work, orion::PoseDevice& device) const
{
    work.normals = device.normals(m_source, work.points);
}

void Layer::associate(orion::PoseDevice& device, const orion::Mesh& snapshot) const
{
    device.associate(m_source, snapshot);
}

orion::Mesh Layer::expand(Work& work) const
{
    if (!work.accepted) {
        return { };
    }
    if (!work.normals.empty()) {
        return work.buffers.publish(*m_source, work.points, work.normals);
    }
    auto mesh = std::make_shared<Corners>(*m_rest);
    for (std::size_t i = 0; i < mesh->size(); ++i) {
        mesh->at(i).position = work.points.at(m_indices.at(i));
    }
    smooth(*mesh, m_indices, m_response.size());
    return mesh;
}
}
