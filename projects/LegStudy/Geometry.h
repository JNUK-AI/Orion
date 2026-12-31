#pragma once
#include "Hip.h"
#include "Leg.h"
#include <orion/Deformation.h>

namespace LegStudy {
/// @brief Isolate transient positions and cached contacts for one session.
/// @details One worker owns each active surface during contact and expansion.
struct Work final {
    orion::MeshPool buffers; ///< Snapshot storage for this surface.
    std::optional<HipBinding> contact; ///< Session-local probes for both bones.
    std::vector<Point> points; ///< Shared candidate positions.
    std::vector<Point> normals; ///< Normals after contact.
    bool accepted = true; ///< False for unresolved crossings.
};
/// @brief Couple a shared surface point to an underlying muscle.
/// @details The displacement vanishes near the tendon. Rigid bones have zero displacement.
using Response = std::array<Point, 4>;
/// @brief Hold the binding of one continuous or dissected surface.
/// @details The index map permits normal reconstruction after skinning. Copies share immutable geometry.
class Layer final {
public:
    /// @brief Prepare the rest triangles and influences for a display layer.
    /// @details Read the atlas beside the executable. A missing or invalid file throws a runtime error.
    /// @param bind Reference hierarchy.
    /// @param view Anatomy layer.
    Layer(const orion::Skeleton& bind, View view);

    /// @brief Apply joint motion and radial muscle displacement.
    /// @details Return a fresh mesh without changing any previous frame.
    /// @param pose Current skeleton.
    /// @param tissues Measured attachment paths on that skeleton.
    /// @return Smooth surface in the model frame or an empty handle for unresolved bone contact.
    [[nodiscard]] orion::Mesh render(const orion::Skeleton& pose, const Tissues& tissues) const;

    /// @brief Check the complete set of inputs to this layer.
    /// @details Include response scales and both collision transforms.
    /// @param first Previous pose.
    /// @param second Candidate pose.
    /// @param before Previous measured paths.
    /// @param after Candidate paths.
    /// @return True if the layer needs a new snapshot.
    [[nodiscard]] bool changed(
        const orion::Skeleton& first, const orion::Skeleton& second, const Tissues& before, const Tissues& after) const;

    /// @brief Compute the skin and initial attachment positions.
    /// @details Use only the context thread when a device is present.
    /// @param pose Candidate transforms.
    /// @param tissues Current measured paths.
    /// @param work Storage owned by this session.
    /// @param device Optional current graphics backend.
    void prepare(const orion::Skeleton& pose, const Tissues& tissues, Work& work, orion::PoseDevice* device) const;

    /// @brief Solve pending bone contacts.
    /// @details This worker task has no graphics dependency.
    /// @param pose Current joint frames.
    /// @param work Disjoint surface storage.
    void solve(const orion::Skeleton& pose, Work& work) const;

    /// @brief Compute incident normals after correction.
    /// @details The software path computes normals during expansion.
    /// @param work Validated contact surface.
    /// @param device Current graphics device.
    void normals(Work& work, orion::PoseDevice& device) const;

    /// @brief Link the completed material pass with its render snapshot.
    /// @details Leave other renders and prior frames unchanged.
    /// @param device Active compute device.
    /// @param snapshot Equivalent expanded triangles.
    void associate(orion::PoseDevice& device, const orion::Mesh& snapshot) const;

    /// @brief Expand corrected samples to immutable render triangles.
    /// @details A failed contact solve returns an empty handle.
    /// @param work Contact and normal results.
    /// @return Full surface with material attributes.
    [[nodiscard]] orion::Mesh expand(Work& work) const;

    /// @brief Get the neutral surface for the registry.
    /// @details The mesh can outlive the instance.
    /// @return Rest triangles.
    [[nodiscard]] orion::Mesh rest() const;

private:
    /// @brief Retain one device binding for this atlas surface.
    /// @details Store the inverse joint matrices for the palette.
    /// @param bind Neutral frames.
    /// @param originals Material samples.
    /// @param weights Influences in sample order.
    void storeSource(const orion::Skeleton& bind, std::vector<Point> originals, std::vector<orion::Weights> weights);

    /// @brief Find every joint and response used by this surface.
    /// @details Include a muscle frame when at least one material sample responds to it.
    /// @param weights Influences for each shared point.
    void dependencies(const std::vector<orion::Weights>& weights);

    /// @brief Bind one set of representative triangles.
    /// @details Each shared point needs one rigid blend. Keep a map back to the full triangle surface.
    /// @param bind Neutral skeleton.
    /// @param weights Influences for each shared point.
    void bindSamples(const orion::Skeleton& bind, const std::vector<orion::Weights>& weights);

    orion::PoseDependencies m_dependencies; ///< All contributing joint frames.
    std::array<bool, 4> m_channels { }; ///< Radial channels with a non-zero response.
    std::shared_ptr<const orion::PoseSource> m_source; ///< Immutable device input.
    std::vector<std::size_t> m_samples; ///< Representative corner of each shared point.
    std::shared_ptr<const orion::Skin> m_skin; ///< Joint binding.
    orion::Mesh m_rest; ///< Neutral geometry.
    std::vector<std::size_t> m_indices; ///< Shared point for each corner.
    std::shared_ptr<const HipBinding> m_binding; ///< Muscle attachments and bone contacts.
    std::vector<Response> m_response; ///< Muscle influence at each shared point.
};

/// @brief Create a radial background field.
/// @details The camera plane uses a thousand units per screen height.
/// @return Unlit triangles.
orion::Mesh backdrop();

/// @brief Create the fixed instrument labels.
/// @details Assemble the labels and rules once per session.
/// @return Unlit lettering for the camera plane.
orion::Mesh captions();

/// @brief Display the controls and current muscle measurements.
/// @details Mesh coordinates follow the camera plane.
/// @param state Live controls and view.
/// @param tissues Posed paths in metres.
/// @return Unlit panel.
orion::Mesh panel(const Settings& state, const Tissues& tissues);
}
