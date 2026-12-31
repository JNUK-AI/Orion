#pragma once
#include <array>
#include <cstddef>
#include <functional>
#include <future>
#include <memory>
#include <orion/Skeleton.h>
#include <span>
#include <vector>

namespace orion {
/// @brief Track contributors to an immutable posed surface.
/// @details Use model transforms to include changes from all ancestors.
class PoseDependencies final {
public:
    /// @brief Record a contributing joint.
    /// @details Repeated indices have no effect.
    /// @param joint Index in the shared skeleton.
    void include(std::size_t joint);

    /// @brief Detect a changed contributor.
    /// @details Both arguments must use the same joint numbering. Bad indices throw.
    /// @param before Last accepted pose.
    /// @param after Candidate pose.
    /// @return True when at least one model transform changed.
    [[nodiscard]] bool changed(const Skeleton& before, const Skeleton& after) const;

private:
    std::vector<std::size_t> m_joints; ///< Unique model frames.
};

/// @brief Keep one candidate pose in flight while drawing the last accepted snapshot.
/// @details The owner submits independent tasks, then joins before publication. Destruction
/// also waits for unfinished tasks. Each operation owns its inputs until completion.
class PoseBatch final {
public:
    /// @brief Start an empty batch.
    /// @details The first submission starts the shared worker group.
    PoseBatch() = default;
    /// @brief Wait for outstanding jobs on scope exit.
    /// @details Call join before destruction to receive worker errors.
    ~PoseBatch();
    /// @brief Prevent duplication of pending work.
    /// @details A single owner must join each group.
    /// @param other Unused source.
    PoseBatch(const PoseBatch& other) = delete;
    /// @brief Prevent assignment over a running group.
    /// @details Operations hold references until completion.
    /// @param other Unused source.
    /// @return No assignment.
    PoseBatch& operator=(const PoseBatch& other) = delete;
    /// @brief Keep the group with its owner.
    /// @details Operations hold references until completion.
    /// @param other Unused source.
    PoseBatch(PoseBatch&& other) = delete;
    /// @brief Prevent replacement of a running group.
    /// @details Operations hold references until completion.
    /// @param other Unused source.
    /// @return No assignment.
    PoseBatch& operator=(PoseBatch&& other) = delete;

    /// @brief Start one independent task.
    /// @details Run on a worker without access to the graphics context.
    /// @param task Operation on storage owned by the pending frame.
    void submit(std::function<void()> task);

    /// @brief Check the completion of all workers without waiting.
    /// @details Query from the submitting thread only.
    /// @return True after all submitted operations have returned or thrown.
    [[nodiscard]] bool ready() const;

    /// @brief Complete all outstanding work.
    /// @details Join all workers before reporting a failure to the owner.
    void join();

private:
    /// @brief Complete all jobs without inspecting their results.
    /// @details Even a failed task must release every borrowed input.
    void wait() const;
    std::vector<std::future<void>> m_tasks; ///< Results in submission order.
};

/// @brief Complete independent pose work on a bounded number of threads.
/// @details The caller retains all inputs. Join every worker before propagating an exception.
/// @param count Number of disjoint output slots.
/// @param job Compute one slot without accessing any other output slot.
void parallelPose(std::size_t count, const std::function<void(std::size_t)>& job);

/// @brief Describe four radial influences per material point.
/// @details Multiply each vector by its current muscle transform.
using RadialResponse = std::array<glm::vec3, 4>;
/// @brief Supply one transform per radial channel.
/// @details Each matrix includes the signed change in radius.
using RadialMotion = std::array<glm::mat3, 4>;

/// @brief Share immutable material coordinates with a compute device.
/// @details The source mesh has one triangle corner per index. Each index selects a unique sample.
struct PoseSource final {
    Mesh rest; ///< Reference triangles.
    std::vector<std::size_t> indices; ///< Triangle topology.
    std::vector<glm::vec3> points; ///< Material points in metres.
    std::vector<Weights> weights; ///< Blend weights per point.
    std::vector<RadialResponse> response; ///< Rest displacements per point.
    std::vector<glm::mat4> inverse; ///< Inverse bind transform per joint.
};

/// @brief Recycle the storage of expired mesh snapshots.
/// @details Each new publication has a distinct owner for renderer caches. A retained snapshot
/// prevents reuse across poses with the same topology.
class MeshPool final {
public:
    /// @brief Publish corrected material points with the original surface attributes.
    /// @details The caller provides matching points, normals and topology. Invalid indices throw.
    /// @param source Immutable rest surface.
    /// @param points Current shared positions.
    /// @param normals Unit normals or zero at collapsed samples.
    /// @return Immutable snapshot in model coordinates.
    [[nodiscard]] Mesh publish(
        const PoseSource& source, std::span<const glm::vec3> points, std::span<const glm::vec3> normals);

private:
    Mesh m_rest; ///< Current immutable template.
    std::array<std::shared_ptr<std::vector<Vertex>>, 3> m_slots { }; ///< Storage for in-flight frames.
};

/// @brief Supply a read-only spatial index to parallel distance queries.
/// @details Each branch contains two children or a contiguous range of triangles.
struct DistanceTree final {
    std::vector<glm::vec4> nodes; ///< Two bounds and one range per node.
    std::vector<glm::vec4> faces; ///< Three corners and a unit normal per triangle.
    std::size_t depth = 0; ///< Stack bound in nodes.
};

/// @brief Execute dense pose operations on the current graphics device.
/// @details The renderer owns the device. Use it only within the current update on the context thread.
class PoseDevice {
public:
    /// @brief Construct a backend for one context.
    /// @details The derived type owns all device resources.
    PoseDevice() = default;
    /// @brief Prevent copying an active device.
    /// @details Context state has a single owner.
    /// @param other Source device.
    PoseDevice(const PoseDevice& other) = delete;
    /// @brief Prevent copying a context.
    /// @details Device names belong to one context.
    /// @param other Source device.
    /// @return No assignment.
    PoseDevice& operator=(const PoseDevice& other) = delete;
    /// @brief Retain the device address during use.
    /// @details A tick borrows the original device.
    /// @param other Source device.
    PoseDevice(PoseDevice&& other) = delete;
    /// @brief Prevent moving a context.
    /// @details The renderer owns all device buffers.
    /// @param other Source device.
    /// @return No assignment.
    PoseDevice& operator=(PoseDevice&& other) = delete;
    /// @brief Destroy the compute interface.
    /// @details The caller must keep the device context current.
    virtual ~PoseDevice() = default;

    /// @brief Blend joints and apply radial muscle displacements.
    /// @details The source and pose must have matching joint indices.
    /// @param source Immutable surface binding.
    /// @param pose Current model transforms.
    /// @param motion Signed radial transforms.
    /// @return Posed shared points in metres.
    virtual std::vector<glm::vec3> deform(
        const std::shared_ptr<const PoseSource>& source, const Skeleton& pose, const RadialMotion& motion) = 0;

    /// @brief Sum incident area normals at corrected vertices.
    /// @details Use zero for a degenerate fan.
    /// @param source Immutable triangle topology.
    /// @param points Corrected material positions.
    /// @return One unit normal or zero per point.
    virtual std::vector<glm::vec3> normals(
        const std::shared_ptr<const PoseSource>& source, std::span<const glm::vec3> points) = 0;

    /// @brief Associate a completed snapshot with the most recent normal pass for this source.
    /// @details Only supply unchanged material attributes and the exact expanded positions and normals.
    /// The backend retains no strong reference to the snapshot.
    /// @param source Immutable topology used for the normal pass.
    /// @param snapshot Expanded mesh from the corresponding material points.
    virtual void associate(const std::shared_ptr<const PoseSource>& source, const Mesh& snapshot) = 0;

private:
    friend class BoneSurface;
    /// @brief Query nearest bone points.
    /// @details The index comes from BoneSurface. Both arguments use bone coordinates.
    /// @param tree Immutable spatial index.
    /// @param points Sample positions in metres.
    /// @return Nearest points with signed clearance in the last component.
    virtual std::vector<glm::vec4> distances(
        const std::shared_ptr<const DistanceTree>& tree, std::span<const glm::vec3> points) = 0;
};
}
