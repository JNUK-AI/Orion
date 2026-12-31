#include "orion/Deformation.h"
#include "orion/Skeleton.h"
#include "orion/World.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <functional>
#include <future>
#include <glm/fwd.hpp>
#include <memory>
#include <mutex>
#include <span>
#include <stdexcept>
#include <stop_token>
#include <thread>
#include <utility>
#include <vector>
namespace orion {
void PoseDependencies::include(std::size_t joint)
{
    if (!std::ranges::contains(m_joints, joint)) {
        m_joints.push_back(joint);
    }
}

bool PoseDependencies::changed(const Skeleton& before, const Skeleton& after) const
{
    return std::ranges::any_of(
        m_joints, [&](std::size_t joint) { return before.matrix(joint) != after.matrix(joint); });
}

Mesh MeshPool::publish(const PoseSource& source, std::span<const glm::vec3> points, std::span<const glm::vec3> normals)
{
    if (!source.rest || (source.indices.size() != source.rest->size()) || (normals.size() != points.size())) {
        throw std::invalid_argument("Invalid pose snapshot");
    }
    if (source.rest != m_rest) {
        m_rest  = source.rest;
        m_slots = { };
    }
    decltype(m_slots)::iterator slot = std::ranges::find_if(
        m_slots, [](const std::shared_ptr<std::vector<Vertex>>& entry) { return entry.use_count() < 2; });
    std::shared_ptr<std::vector<Vertex>> buffer;
    if (slot == m_slots.end()) {
        buffer = std::make_shared<std::vector<Vertex>>(*m_rest);
    } else {
        if (!*slot) {
            *slot = std::make_shared<std::vector<Vertex>>(*m_rest);
        }
        buffer = *slot;
    }
    for (std::size_t i = 0; i < buffer->size(); ++i) {
        const std::size_t index = source.indices.at(i);
        if (index >= points.size()) {
            throw std::out_of_range("Invalid material index");
        }
        Vertex& vertex  = buffer->at(i);
        vertex.position = points.subspan(index).front();
        vertex.normal
            = normals.subspan(index).front() != glm::vec3(0) ? normals.subspan(index).front() : m_rest->at(i).normal;
    }
    // Keep the storage alive through a fresh control block. Old weak graphics keys stay expired.
    auto lease = std::make_shared<std::shared_ptr<std::vector<Vertex>>>(buffer);
    return { lease, buffer.get() };
}

namespace {
/// @brief Share a bounded set of workers across successive poses.
/// @details The last member joins the workers before destruction of the queue and lock.
class PoseWorkers final {
public:
    /// @brief Start one worker per available processor up to the parallelism limit.
    /// @details Retain capacity for the renderer and for independent engine systems.
    PoseWorkers()
    {
        const unsigned count = capacity();
        for (unsigned i = 0; i < count; ++i) {
            m_workers.emplace_back([this](const std::stop_token& stop) { run(stop); });
        }
    }

    /// @brief Limit concurrent jobs and their associated storage.
    /// @details Provide at least one worker when the hardware count is unknown.
    /// @return Maximum number of simultaneous worker jobs.
    static unsigned capacity()
    {
        constexpr unsigned limit = 6;
        return std::clamp(std::thread::hardware_concurrency(), 1U, limit);
    }

    /// @brief Enqueue a task with an existing result handle.
    /// @details Run nested submissions inline to prevent a wait on the same worker group.
    /// @param task Independent operation with its own exception storage.
    void enqueue(std::packaged_task<void()> task)
    {
        if (s_worker) {
            task();
            return;
        }
        {
            const std::scoped_lock<std::mutex> lock(m_mutex);
            m_jobs.push_back(std::move(task));
        }
        m_signal.notify_one();
    }

private:
    /// @brief Execute queued work outside the queue lock.
    /// @details Complete pending work before shutdown. The task records exceptions in its future.
    /// @param stop Request to stop when the queue is empty.
    void run(const std::stop_token& stop)
    {
        s_worker = true;
        std::unique_lock<std::mutex> lock(m_mutex);
        while (m_signal.wait(lock, stop, [this] { return !m_jobs.empty(); })) {
            std::packaged_task<void()> job = std::move(m_jobs.front());
            m_jobs.pop_front();
            lock.unlock();
            job();
            lock.lock();
        }
    }

    static inline thread_local bool s_worker = false; ///< True only on a pose worker.
    std::mutex m_mutex; ///< Protect the job queue.
    std::condition_variable_any m_signal; ///< Job or shutdown notification.
    std::deque<std::packaged_task<void()>> m_jobs; ///< Ready operations.
    std::vector<std::jthread> m_workers; ///< Join before the other members expire.
};
}

PoseBatch::~PoseBatch()
{
    wait();
}

void PoseBatch::wait() const
{
    for (const std::future<void>& task : m_tasks) {
        task.wait();
    }
}

void PoseBatch::submit(std::function<void()> task)
{
    static PoseWorkers workers;
    std::packaged_task<void()> job(std::move(task));
    m_tasks.push_back(job.get_future());
    workers.enqueue(std::move(job));
}

bool PoseBatch::ready() const
{
    return std::ranges::all_of(m_tasks, [](const std::future<void>& task) {
        return task.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
    });
}

void PoseBatch::join()
{
    wait();
    std::vector<std::future<void>> tasks;
    tasks.swap(m_tasks);
    for (std::future<void>& task : tasks) {
        task.get();
    }
}

void parallelPose(std::size_t count, const std::function<void(std::size_t)>& job)
{
    const std::size_t workers = std::min<std::size_t>(count, PoseWorkers::capacity());
    const auto run            = [&](std::size_t index) {
        while (index < count) {
            job(index);
            if (count - index <= workers) {
                return;
            }
            index += workers;
        }
    };
    PoseBatch group;
    for (std::size_t i = 1; i < workers; ++i) {
        group.submit([&, i] { run(i); });
    }
    run(0);
    group.join();
}
}
