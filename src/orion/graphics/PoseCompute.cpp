#include "PoseShaders.h"
#include "Program.h"
#include "orion/Deformation.h"
#include "orion/Skeleton.h"
#include "orion/World.h"
#include "orion/graphics/Renderer.h"
#include <GL/glcorearb.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/fwd.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <initializer_list>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace orion::graphics {
namespace {
constexpr std::size_t width       = 64; ///< Invocations per work group.
constexpr std::size_t maximum     = width * 65535; ///< Portable single dispatch bound.
constexpr std::size_t corners     = 3; ///< Vertices in a triangle.
constexpr GLuint auxiliary        = 3; ///< Additional read-only shader slot.
constexpr GLuint outputSlot       = 4; ///< Expanded vertex shader slot.
constexpr std::size_t stackLimit  = 24; ///< Entries in the distance shader stack.
constexpr std::size_t recordWords = 16; ///< Storage words per vertex.
constexpr int computeMajor        = 4; ///< First core version with compute shaders.
constexpr int computeMinor        = 3; ///< Minor version for core compute shaders.
/// @brief Keep storage on the current context.
/// @details A buffer grows to the largest request in this session.
class Buffer final {
public:
    /// @brief Reserve an OpenGL buffer name.
    /// @details Allocate storage on first use.
    Buffer()
    {
        glGenBuffers(1, &m_name);
    }
    /// @brief Release storage on the current context.
    /// @details The owning renderer outlives this resource.
    ~Buffer()
    {
        glDeleteBuffers(1, &m_name);
    }
    /// @brief Prevent handle copies.
    /// @details The cache owns one buffer per entry.
    /// @param other Unused source.
    Buffer(const Buffer& other) = delete;
    /// @brief Prevent handle assignment.
    /// @details A buffer retains one name.
    /// @param other Unused source.
    /// @return No assignment.
    Buffer& operator=(const Buffer& other) = delete;
    /// @brief Prevent handle transfer.
    /// @details Cache entries stay in place.
    /// @param other Unused source.
    Buffer(Buffer&& other) = delete;
    /// @brief Prevent move assignment.
    /// @details Cache entries stay in place.
    /// @param other Unused source.
    /// @return No assignment.
    Buffer& operator=(Buffer&& other) = delete;

    /// @brief Identify a storage buffer for vertex input.
    /// @details The buffer retains ownership.
    /// @return OpenGL object name.
    [[nodiscard]] GLuint name() const
    {
        return m_name;
    }

    /// @brief Set the shader storage binding.
    /// @details Reserve sufficient bytes for the next dispatch.
    /// @param slot Shader interface binding.
    /// @param bytes Minimum storage in bytes.
    void bind(GLuint slot, std::size_t bytes)
    {
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, slot, m_name);
        if (bytes > m_size) {
            GLint64 limit = 0;
            glGetInteger64v(GL_MAX_SHADER_STORAGE_BLOCK_SIZE, &limit);
            if (std::cmp_greater(bytes, limit)) {
                throw std::length_error("Pose exceeds shader storage limit");
            }
            glBufferData(GL_SHADER_STORAGE_BUFFER, static_cast<GLsizeiptr>(bytes), nullptr, GL_DYNAMIC_COPY);
            m_size = bytes;
        }
    }

    /// @brief Transfer a contiguous range to a shader.
    /// @details The caller can release the source after upload.
    /// @tparam T Storage type with the shader array stride.
    /// @param slot Device slot.
    /// @param data Unpacked input elements.
    template <typename T> void send(GLuint slot, std::span<const T> data)
    {
        bind(slot, data.size_bytes());
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, static_cast<GLsizeiptr>(data.size_bytes()), data.data());
    }

private:
    GLuint m_name      = 0; ///< Device name.
    std::size_t m_size = 0; ///< Reserved bytes.
};

/// @brief Validate one material point for the device.
/// @details Ignore zero weights and use the strongest joint to align quaternion signs.
/// @param source Surface binding.
/// @param index Shared point.
/// @param data Packed shader records for all samples.
void append(const PoseSource& source, std::size_t index, std::vector<glm::vec4>& data)
{
    const Weights& weights     = source.weights.at(index);
    const Influence& reference = *std::ranges::max_element(weights, { }, &Influence::weight);
    std::array<float, Weights { }.size()> joints { };
    std::array<float, Weights { }.size()> blend { };
    for (std::size_t i = 0; i < weights.size(); ++i) {
        const Influence& value = weights.at(i);
        if (!std::isfinite(value.weight) || (value.weight < 0)
            || ((value.weight > 0) && (value.joint >= source.inverse.size()))) {
            throw std::invalid_argument("Invalid pose influence");
        }
        joints.at(i) = value.weight > 0 ? static_cast<float>(value.joint) : 0;
        blend.at(i)  = value.weight;
    }
    if (reference.weight <= 0) {
        throw std::invalid_argument("Missing pose weight");
    }
    data.emplace_back(source.points.at(index), static_cast<float>(reference.joint));
    data.push_back(std::bit_cast<glm::vec4>(joints));
    data.push_back(std::bit_cast<glm::vec4>(blend));
    for (const glm::vec3 vector : source.response.at(index)) {
        data.emplace_back(vector, 0);
    }
}

/// @brief Encode incident faces in winding order.
/// @details Every point has an offset and a sequence of ordered neighbour pairs.
/// @param source Valid indexed triangle surface.
/// @return Offset table followed by the neighbour lists.
std::vector<GLuint> fans(const PoseSource& source)
{
    const std::size_t size = source.points.size();
    if ((source.indices.size() % corners != 0) || (source.indices.size() > maximum * corners * 2)) {
        throw std::invalid_argument("Invalid normal topology");
    }
    std::vector<GLuint> counts(size);
    for (const std::size_t index : source.indices) {
        counts.at(index) += corners;
    }
    std::vector<GLuint> result(size + 1 + (corners * source.indices.size()));
    GLuint begin = static_cast<GLuint>(size + 1);
    for (std::size_t i = 0; i < size; ++i) {
        result.at(i) = begin;
        begin += counts.at(i);
        counts.at(i) = result.at(i);
    }
    result.at(size) = begin;
    for (std::size_t i = 0; i < source.indices.size(); i += corners) {
        for (std::size_t j = 0; j < corners; ++j) {
            GLuint& offset      = counts.at(source.indices.at(i + j));
            result.at(offset++) = static_cast<GLuint>(source.indices.at(i + ((j + 1) % corners)));
            result.at(offset++) = static_cast<GLuint>(source.indices.at(i + ((j + 2) % corners)));
            result.at(offset++) = static_cast<GLuint>(i + j);
        }
    }
    return result;
}

/// @brief Store two buffers per immutable resource.
/// @details Discard an upload when the weak owner expires.
using Uploads = std::map<std::weak_ptr<const void>, std::array<Buffer, 2>, std::owner_less<>>;

/// @brief Own one reusable graphics stream.
/// @details Never overwrite storage referenced by a published mesh or a pending dispatch.
struct Stream final {
    Buffer vertices; ///< Expanded device triangles.
    std::weak_ptr<const PoseSource> pending; ///< Binding during the current pass.
    std::weak_ptr<const std::vector<Vertex>> snapshot; ///< Mesh associated after publication.
};

/// @brief Execute pose shaders on an OpenGL 4.3 context.
/// @details Keep input topology and bone trees resident for the lifetime of their owners.
class Compute final : public PoseDevice {
public:
    /// @brief Connect this backend to its renderer.
    /// @details The context owns both tables.
    /// @param streams Weak snapshot table.
    explicit Compute(PoseStreams& streams)
        : m_streams(streams)
    {
    }

    /// @brief Bind the stream from the last completed pass.
    /// @details Reclaim only buffers with expired mesh keys.
    /// @param source Material binding.
    /// @param snapshot Complete CPU copy.
    void associate(const std::shared_ptr<const PoseSource>& source, const Mesh& snapshot) override
    {
        if (!source || !snapshot || (snapshot->size() != source->indices.size())) {
            throw std::invalid_argument("Invalid pose publication");
        }
        for (Stream& stream : m_buffers) {
            if (stream.pending.lock() == source) {
                stream.snapshot = snapshot;
                stream.pending.reset();
                m_streams.emplace(snapshot, stream.vertices.name());
                return;
            }
        }
    }

    /// @brief Deform one set of unique material points.
    /// @details Upload a compact palette of dual quaternions for this pose.
    /// @param source Immutable binding.
    /// @param pose Joint frames.
    /// @param motion Muscle transforms.
    /// @return Positions in model metres.
    std::vector<glm::vec3> deform(
        const std::shared_ptr<const PoseSource>& source, const Skeleton& pose, const RadialMotion& motion) override
    {
        if (!source || source->points.empty() || (source->points.size() > maximum)
            || (source->inverse.size() > maximum)) {
            throw std::invalid_argument("Invalid pose source");
        }
        bindSource(source, 0);
        std::vector<glm::vec4> palette;
        for (std::size_t i = 0; i < source->inverse.size(); ++i) {
            const glm::mat4 change      = pose.matrix(i) * source->inverse.at(i);
            const glm::quat rotation    = glm::normalize(glm::quat_cast(change));
            const glm::quat translation = .5F * glm::quat(0, glm::vec3(change * glm::vec4(0, 0, 0, 1))) * rotation;
            palette.emplace_back(rotation.x, rotation.y, rotation.z, rotation.w);
            palette.emplace_back(translation.x, translation.y, translation.z, translation.w);
        }
        m_input.send<glm::vec4>(1, palette);
        Program& shader = activate(m_skin, skinKernel);
        glUniformMatrix3fv(
            shader.location("motion"), static_cast<GLsizei>(motion.size()), GL_FALSE, glm::value_ptr(motion.front()));
        return dispatch<glm::vec3>(shader, source->points.size());
    }

    /// @brief Gather the area normals of adjacent faces.
    /// @details The same fan supplies the normal for all copies of a point.
    /// @param source Immutable binding.
    /// @param points Posed positions.
    /// @return Unit or zero normals.
    std::vector<glm::vec3> normals(
        const std::shared_ptr<const PoseSource>& source, std::span<const glm::vec3> points) override
    {
        if (!source || (points.size() != source->points.size()) || points.empty() || (points.size() > maximum)) {
            throw std::invalid_argument("Invalid pose positions");
        }
        bindSource(source, 1);
        m_input.send(1, points);
        Program& shader = activate(m_normals, normalKernel);
        const bool emit = (source->rest != nullptr) && (source->indices.size() == source->rest->size());
        glUniform1i(shader.location("emitVertices"), emit ? 1 : 0);
        if (emit) {
            prepareStream(source);
        }
        return dispatch<glm::vec3>(shader, points.size());
    }

private:
    /// @brief Search a batch of bone queries.
    /// @details Keep stack depth and indices within shader limits.
    /// @param tree Packed spatial hierarchy.
    /// @param points Queries in bone coordinates.
    /// @return Closest positions and signed distances.
    std::vector<glm::vec4> distances(
        const std::shared_ptr<const DistanceTree>& tree, std::span<const glm::vec3> points) override
    {
        if (!tree || tree->nodes.empty() || (tree->depth > stackLimit) || points.empty() || (points.size() > maximum)) {
            throw std::invalid_argument("Invalid distance dispatch");
        }
        expire(m_trees);
        const auto [entry, fresh]      = m_trees.try_emplace(tree);
        std::array<Buffer, 2>& buffers = entry->second;
        if (fresh) {
            buffers.front().send<glm::vec4>(0, tree->nodes);
            buffers.back().send<glm::vec4>(auxiliary, tree->faces);
        }
        buffers.front().bind(0, 0);
        buffers.back().bind(auxiliary, 0);
        m_input.send(1, points);
        return dispatch<glm::vec4>(activate(m_distance, distanceKernel), points.size());
    }

    /// @brief Prepare the vertex stream for the draw following this normal pass.
    /// @details The shader retains every attribute outside the position and normal fields.
    /// @param source Immutable topology and material data.
    void prepareStream(const std::shared_ptr<const PoseSource>& source)
    {
        static_assert(sizeof(Vertex) == recordWords * sizeof(GLuint));
        static_assert(offsetof(Vertex, position) == 0);
        static_assert(offsetof(Vertex, normal) == static_cast<std::size_t>(glm::vec3::length()) * sizeof(GLuint));
        std::erase_if(m_streams, [](const PoseStreams::value_type& pair) { return pair.first.expired(); });
        std::erase_if(m_templates, [](const Templates::value_type& pair) { return pair.first.expired(); });
        const auto [entry, fresh] = m_templates.try_emplace(source);
        if (fresh) {
            entry->second.send<Vertex>(auxiliary, *source->rest);
        }
        entry->second.bind(auxiliary, 0);
        const auto available = [&](const Stream& stream) {
            return stream.snapshot.expired() && (stream.pending.expired() || (stream.pending.lock() == source));
        };
        const std::list<Stream>::iterator found = std::ranges::find_if(m_buffers, available);
        Stream& stream                          = found == m_buffers.end() ? m_buffers.emplace_back() : *found;
        stream.pending                          = source;
        stream.vertices.bind(outputSlot, source->rest->size() * sizeof(Vertex));
    }

    /// @brief Evict expired device data.
    /// @details Erasing an entry deletes its OpenGL buffers.
    /// @param cache Weak upload table.
    static void expire(Uploads& cache)
    {
        std::erase_if(cache, [](const Uploads::value_type& pair) { return pair.first.expired(); });
    }

    /// @brief Select immutable material or topology records.
    /// @details Prepare both records on first use. Publish only a complete entry.
    /// @param source Valid material binding.
    /// @param index Record selector.
    void bindSource(const std::shared_ptr<const PoseSource>& source, std::size_t index)
    {
        expire(m_sources);
        if (!m_sources.contains(source)) {
            std::vector<glm::vec4> data;
            for (std::size_t i = 0; i < source->points.size(); ++i) {
                append(*source, i, data);
            }
            const std::vector<GLuint> fan  = fans(*source);
            std::array<Buffer, 2>& buffers = m_sources[source];
            buffers.front().send<glm::vec4>(0, data);
            buffers.back().send<GLuint>(0, fan);
        }
        m_sources.at(source).at(index).bind(0, 0);
    }

    /// @brief Activate a compute stage on first use.
    /// @details Defer compilation until a project requests this operation.
    /// @param program Owned shader.
    /// @param text Shader source.
    /// @return Linked active shader.
    static Program& activate(std::optional<Program>& program, const char* text)
    {
        if (!program) {
            program.emplace(std::initializer_list<std::pair<GLenum, const char*>> { { GL_COMPUTE_SHADER, text } });
        }
        program->use();
        return *program;
    }

    /// @brief Complete a bounded compute pass.
    /// @details The output stays immutable for subsequent CPU contact checks.
    /// @tparam T Shader output element.
    /// @param program Active program.
    /// @param count Invocation count.
    /// @return Synchronous output array.
    template <typename T> std::vector<T> dispatch(Program& program, std::size_t count)
    {
        static_assert(sizeof(glm::vec3) == static_cast<std::size_t>(glm::vec3::length()) * sizeof(float));
        m_output.bind(2, count * sizeof(T));
        glUniform1ui(program.location("count"), static_cast<GLuint>(count));
        glDispatchCompute(static_cast<GLuint>((count / width) + static_cast<std::size_t>((count % width) != 0)), 1, 1);
        glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT | GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT);
        std::vector<T> result(count);
        glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, static_cast<GLsizeiptr>(count * sizeof(T)), result.data());
        glUseProgram(0);
        return result;
    }
    /// @brief Keep one immutable material record per binding.
    /// @details Expired keys release their buffers on the next dispatch.
    using Templates = std::map<std::weak_ptr<const PoseSource>, Buffer, std::owner_less<>>;
    Templates m_templates; ///< Rest vertices.
    std::list<Stream> m_buffers; ///< Recycled device buffers.
    PoseStreams& m_streams; ///< Renderer table.
    Buffer m_input; ///< Dynamic source storage.
    Buffer m_output; ///< Synchronous result storage.
    Uploads m_sources; ///< Shared material and normal records.
    Uploads m_trees; ///< Bound spatial indices.
    std::optional<Program> m_skin; ///< Skin and muscle blend.
    std::optional<Program> m_normals; ///< Surface normal pass.
    std::optional<Program> m_distance; ///< Signed distance pass.
};
}

std::unique_ptr<PoseDevice> makeCompute(PoseStreams& streams)
{
    GLint major = 0;
    GLint minor = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    if ((major > computeMajor) || ((major == computeMajor) && (minor >= computeMinor))) {
        return std::make_unique<Compute>(streams);
    }
    return { };
}
}
