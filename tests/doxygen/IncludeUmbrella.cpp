/// @file IncludeUmbrella.cpp
/// @brief Umbrella translation unit covering every public Orion header for Doxygen AST verification.
/// @details Includes all public headers under include/ so Clang dumps declarations with full doc comments.
#include <istream>
#include <orion/Acceptance.h>
#include <orion/Anatomy.h>
#include <orion/Assembly.h>
#include <orion/Assurance.h>
#include <orion/Attachment.h>
#include <orion/Boundary.h>
#include <orion/Cadence.h>
#include <orion/Character.h>
#include <orion/Collection.h>
#include <orion/Collision.h>
#include <orion/Commissioning.h>
#include <orion/Continuity.h>
#include <orion/Control.h>
#include <orion/Deformation.h>
#include <orion/Demand.h>
#include <orion/Desktop.h>
#include <orion/Distribution.h>
#include <orion/Document.h>
#include <orion/Drainage.h>
#include <orion/Environment.h>
#include <orion/Evidence.h>
#include <orion/Exchange.h>
#include <orion/FieldProvider.h>
#include <orion/Foul.h>
#include <orion/Frame.h>
#include <orion/Generation.h>
#include <orion/Hydraulics.h>
#include <orion/Identity.h>
#include <orion/Materials.h>
#include <orion/Measure.h>
#include <orion/MeshBuilder.h>
#include <orion/Motion.h>
#include <orion/Muscle.h>
#include <orion/Navigation.h>
#include <orion/OperatingBundle.h>
#include <orion/Operation.h>
#include <orion/PhysicalProfile.h>
#include <orion/PhysicsEvidence.h>
#include <orion/Potable.h>
#include <orion/Project.h>
#include <orion/Publication.h>
#include <orion/Quantity.h>
#include <orion/Renderer.h>
#include <orion/Replay.h>
#include <orion/Residency.h>
#include <orion/Routing.h>
#include <orion/Scene.h>
#include <orion/Schedule.h>
#include <orion/Sewer.h>
#include <orion/Simulation.h>
#include <orion/Skeleton.h>
#include <orion/Spatial.h>
#include <orion/Storm.h>
#include <orion/Supply.h>
#include <orion/Surface.h>
#include <orion/Terrain.h>
#include <orion/Tissue.h>
#include <orion/Transfer.h>
#include <orion/Treatment.h>
#include <orion/Underpass.h>
#include <orion/Utility.h>
#include <orion/UtilityView.h>
#include <orion/Validation.h>
#include <orion/Vehicle.h>
#include <orion/World.h>
#include <orion/control/Control.h>
#include <orion/desktop/Desktop.h>
#include <orion/graphics/Renderer.h>
#include <orion/lettering/Glyph.h>
#include <orion/texture/Sample.h>
#include <type_traits>

/// @brief Exercise the public interfaces that enter the documentation compiler.
/// @details Verify that representative types are complete and legacy names refer to the same definitions.
namespace doxygen {
/// @brief Require a definition of each supplied type.
/// @details A forward declaration cannot expose the fields for the documentation check.
/// @tparam Types Public types from the interfaces under test.
template <class... Types> constexpr bool complete = (std::is_destructible_v<Types> && ...);

namespace legacy  = Orion;
namespace letters = orion::Lettering;
static_assert(std::is_same_v<legacy::ControlTarget, orion::control::ControlTarget>);
static_assert(std::is_same_v<orion::Desktop, orion::desktop::Desktop>);
static_assert(std::is_same_v<orion::Renderer, orion::graphics::Renderer>);
static_assert(std::is_same_v<letters::Glyph, orion::lettering::Glyph>);
static_assert(std::is_same_v<decltype(&orion::readObj), orion::Mesh (*)(std::istream&)>);
static_assert(
    std::is_same_v<decltype(&orion::agreesAcross), bool (*)(const orion::ObjectLink&, const orion::ObjectLink&)>);

static_assert(complete<orion::BoneSurface, orion::BoneContact, orion::TendonGuide>);
static_assert(complete<orion::AnatomicalLayers, orion::AnatomicalLayer, orion::LayerAppearance>);
static_assert(complete<orion::ReplayEvent, orion::StudyRule, orion::Account, orion::StairFlight, orion::CollectorArc,
    orion::Capsule, orion::IncidentKind, orion::RebuildPin, orion::DemandBand, orion::MainShare>);
static_assert(
    complete<orion::Document, orion::DrainTarget, orion::SiteHeight, orion::EvidenceReference, orion::ExchangeKind,
        orion::FieldQuery, orion::FoulAlternative, orion::View, orion::EvidenceClass, orion::OperationPlan>);
static_assert(complete<orion::ObjectHandle, orion::LightBake, orion::Energy, orion::CoverProfile, orion::Sequence,
    orion::MuscleSection, orion::DoorLeaf, orion::OperatingSettings, orion::ReturnRoute, orion::PhysicalConstant>);
static_assert(complete<orion::ProofBinding, orion::PotableFeed, orion::PublicationConflict, orion::Dimensions,
    orion::ExecutionProfile, orion::RegionScope, orion::ConsumerLoad, orion::SceneCamera, orion::ScenarioTime,
    orion::InvertSample>);
static_assert(
    complete<orion::EnvironmentField, orion::Skeleton, orion::SpatialPoint, orion::StormPatch, orion::StorageDesign,
        orion::SurfaceGrid, orion::Terrain, orion::TissueSolution, orion::TransferEvidence, orion::ProcessKind>);
static_assert(complete<orion::Underpass, orion::Microlitres, orion::PipeView, orion::BalanceProfile, orion::LaneNetwork,
    orion::Transform, orion::texture::Sample>);
}
