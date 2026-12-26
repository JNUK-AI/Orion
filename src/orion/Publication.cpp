#include "Publication.h"
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fcntl.h>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <orion/Publication.h>
#include <stdexcept>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/xattr.h>
#include <system_error>
#include <unistd.h>
#include <utility>

namespace orion {
namespace {
namespace fs                 = std::filesystem;
constexpr mode_t accessBits  = 0x1FFU; ///< Ordinary access permissions.
constexpr mode_t privateFile = 0x180U; ///< Default for new files.

/// @brief Stop a failed operation.
/// @details The caller owns any temporary paths.
/// @param success True on success.
/// @param reason Operation description.
void check(bool success, const char* reason)
{
    if (!success) {
        throw std::runtime_error(reason);
    }
}

/// @brief Resolve equivalent parent paths.
/// @details Keep the leaf separate so that links cannot redirect a write.
/// @param path Local destination.
/// @return Absolute directory entry.
fs::path location(const fs::path& path)
{
    check(!path.native().contains('\0') && !path.empty() && !path.filename().empty() && (path.filename() != ".")
            && (path.filename() != ".."),
        "Invalid publication path");
    return fs::canonical(fs::absolute(path).parent_path()) / path.filename();
}

/// @brief Own a Linux descriptor.
/// @details Release the lock or stream on all exit paths.
class Descriptor final {
public:
    /// @brief Take an open descriptor.
    /// @details Reject an unsuccessful open.
    /// @param value Result of open or mkostemp.
    explicit Descriptor(int value)
        : m_value(value)
    {
        check(value >= 0, "Cannot open local publication");
    }
    /// @brief Release the descriptor.
    /// @details The object has sole ownership.
    ~Descriptor()
    {
        if (m_value >= 0) {
            ::close(m_value);
        }
    }
    /// @brief Prevent copying of ownership.
    /// @details The guard stays in the creating scope.
    /// @param other Unavailable source.
    Descriptor(const Descriptor& other) = delete;
    /// @brief Prevent copying of ownership.
    /// @details The guard stays in the creating scope.
    /// @param other Unavailable source.
    /// @return No result for a deleted operation.
    Descriptor& operator=(const Descriptor& other) = delete;
    /// @brief Prevent transfer of ownership.
    /// @details The guard stays in the creating scope.
    /// @param other Unavailable source.
    Descriptor(Descriptor&& other) = delete;
    /// @brief Prevent transfer of ownership.
    /// @details The guard stays in the creating scope.
    /// @param other Unavailable source.
    /// @return No result for a deleted operation.
    Descriptor& operator=(Descriptor&& other) = delete;

    /// @brief Borrow the descriptor.
    /// @details The caller must leave it open.
    /// @return Linux descriptor number.
    [[nodiscard]] int get() const
    {
        return m_value;
    }

    /// @brief Finish the output.
    /// @details Check delayed errors before installation.
    void finish()
    {
        const int result = ::close(m_value);
        m_value          = -1;
        check(result == 0, "Cannot close staged file");
    }

private:
    int m_value; ///< Owned descriptor.
};

/// @brief Remove a private staging path.
/// @details Release the guard after rename.
class Stage final {
public:
    /// @brief Borrow the staging path.
    /// @details The name stays valid until release.
    /// @return Private sibling name.
    [[nodiscard]] const fs::path& path() const
    {
        return m_path;
    }

    /// @brief Stop cleanup after installation.
    /// @details The directory entry has moved to its destination.
    void release()
    {
        m_path.clear();
    }

    /// @brief Discard incomplete contents.
    /// @details Preserve any original error.
    ~Stage()
    {
        std::error_code error;
        if (!m_path.empty()) {
            fs::remove_all(m_path, error);
        }
    }
    /// @brief Take the staging name.
    /// @details The caller must own the new path.
    /// @param name Temporary path.
    explicit Stage(fs::path name)
        : m_path(std::move(name))
    {
    }
    /// @brief Prevent copying of ownership.
    /// @details The guard stays in the creating scope.
    /// @param other Unavailable source.
    Stage(const Stage& other) = delete;
    /// @brief Prevent copying of ownership.
    /// @details The guard stays in the creating scope.
    /// @param other Unavailable source.
    /// @return No result for a deleted operation.
    Stage& operator=(const Stage& other) = delete;
    /// @brief Prevent transfer of ownership.
    /// @details The guard stays in the creating scope.
    /// @param other Unavailable source.
    Stage(Stage&& other) = delete;
    /// @brief Prevent transfer of ownership.
    /// @details The guard stays in the creating scope.
    /// @param other Unavailable source.
    /// @return No result for a deleted operation.
    Stage& operator=(Stage&& other) = delete;

private:
    fs::path m_path; ///< Owned temporary sibling.
};

/// @brief Check a pinned file.
/// @details Reject non-regular inputs.
/// @param file Open stream.
/// @return Stable identity and current access bits.
struct stat metadata(const FileParent& file)
{
    struct stat info { };
    check((fstat(fileno(file.handle.get()), &info) == 0) && S_ISREG(info.st_mode), "Expected a regular file");
    return info;
}

/// @brief Compare a live name with a retained revision.
/// @details Compare both inode and bytes to detect replacement and in-place edits.
/// @param expected Pinned revision.
/// @return True only for the same complete file.
bool matches(const FileParent& expected)
{
    try {
        const std::shared_ptr<const FileParent> current = readParent(expected.path);
        const struct stat before                        = metadata(expected);
        const struct stat after                         = metadata(*current);
        return (before.st_dev == after.st_dev) && (before.st_ino == after.st_ino) && (expected.bytes == current->bytes);
    } catch (const std::runtime_error&) {
        return false;
    }
}

/// @brief Check the selected parent under the directory lock.
/// @details Reject a changed entry before writing any data.
/// @param path Resolved destination.
/// @param parent Revision for replacement or null for creation.
void compareParent(const fs::path& path, const FileParent* parent)
{
    const bool valid
        = parent != nullptr ? matches(*parent) : fs::symlink_status(path).type() == fs::file_type::not_found;
    if (!valid) {
        throw PublicationConflict("Publication conflict. Keep the draft and inspect " + path.string());
    }
}

/// @brief Preserve ordinary permissions without widening access.
/// @details Fail closed for unsupported access lists and changes of owner.
/// @param output Temporary file.
/// @param parent Previous file or null for a new file.
void permissions(int output, const FileParent* parent)
{
    mode_t mode = privateFile;
    if (parent != nullptr) {
        constexpr mode_t specialBits = 0xE00U;
        const struct stat source     = metadata(*parent);
        check((source.st_uid == geteuid()) && ((source.st_mode & specialBits) == 0),
            "Unsupported file ownership or mode");
        check((fgetxattr(fileno(parent->handle.get()), "system.posix_acl_access", nullptr, 0) < 0)
                && ((errno == ENODATA) || (errno == ENOTSUP)),
            "Unsupported file access list");
        check(fchown(output, source.st_uid, source.st_gid) == 0, "Cannot preserve ownership");
        mode = source.st_mode & accessBits;
    }
    check(fchmod(output, mode) == 0, "Cannot preserve permissions");
    check((fgetxattr(output, "system.posix_acl_access", nullptr, 0) < 0) && ((errno == ENODATA) || (errno == ENOTSUP)),
        "Unsupported inherited access list");
}

/// @brief Write all staged bytes.
/// @details Handle short transfers before the file barrier.
/// @param output Private file.
/// @param data Candidate bytes.
/// @param operations System calls for this attempt.
void transfer(int output, const std::string& data, const FileOperations& operations)
{
    size_t position = 0;
    while (position < data.size()) {
        const ssize_t count = operations.transfer(output, &data.at(position), data.size() - position);
        check(count > 0, "Cannot write staged file");
        position += static_cast<size_t>(count);
    }
}

/// @brief Install the prepared sibling.
/// @details Use atomic exclusion for the first publication.
/// @param stage Owned temporary path.
/// @param path Destination name.
/// @param replace Whether a checked parent exists.
/// @param operations System calls for this attempt.
void install(Stage& stage, const fs::path& path, bool replace, const FileOperations& operations)
{
    if (operations.install(AT_FDCWD, stage.path().c_str(), AT_FDCWD, path.c_str(), replace ? 0U : RENAME_NOREPLACE)
        != 0) {
        if (errno == EEXIST) {
            throw PublicationConflict("Publication conflict at " + path.string());
        }
        throw std::runtime_error("Cannot install " + path.string());
    }
    stage.release();
}
}

std::shared_ptr<const FileParent> readParent(const std::filesystem::path& path)
{
    auto parent     = std::make_shared<FileParent>();
    parent->path    = location(path);
    const int input = open(parent->path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW);
    check(input >= 0, "Cannot open publication parent");
    std::FILE* stream = fdopen(input, "rb");
    if (stream == nullptr) {
        close(input);
        throw std::runtime_error("Cannot read publication parent");
    }
    parent->handle = std::shared_ptr<std::FILE>(stream, std::fclose);
    metadata(*parent);
    constexpr size_t bufferSize = 8192;
    std::array<char, bufferSize> buffer { };
    for (;;) {
        const size_t count = std::fread(buffer.data(), 1, buffer.size(), stream);
        if (count == 0) {
            break;
        }
        parent->bytes.append(buffer.data(), count);
    }
    check((std::feof(stream) != 0) && (std::ferror(stream) == 0), "Incomplete publication parent");
    return parent;
}

std::shared_ptr<const FileParent> publishFile(const std::filesystem::path& path, const std::string& data,
    const std::shared_ptr<const FileParent>& parent, const FileOperations& operations)
{
    const fs::path target = location(path);
    const Descriptor directory(open(target.parent_path().c_str(), O_DIRECTORY | O_CLOEXEC));
    check(flock(directory.get(), LOCK_EX) == 0, "Cannot lock local directory");
    const FileParent* expected = (parent != nullptr) && (parent->path == target) ? parent.get() : nullptr;
    compareParent(target, expected);
    std::string name = target.string() + ".XXXXXX";
    Descriptor output(mkostemp(name.data(), O_CLOEXEC));
    Stage stage(name);
    transfer(output.get(), data, operations);
    permissions(output.get(), expected);
    check(operations.sync(output.get()) == 0, "Cannot synchronise staged file");
    output.finish();
    auto next = std::make_shared<FileParent>(*readParent(stage.path()));
    check(next->bytes == data, "Invalid staged bytes");
    next->path = target;
    compareParent(target, expected);
    install(stage, target, expected != nullptr, operations);
    if (operations.sync(directory.get()) != 0) {
        const std::string state = matches(*next) ? "New file visible. " : "Unconfirmed file. ";
        throw DurabilityUnknown("Durability uncertain. " + state + "Inspect " + target.string() + " before retry.");
    }
    return next;
}

void publishDirectory(const std::filesystem::path& path, const std::map<std::string, std::string>& members,
    const std::function<void(const std::filesystem::path&)>& validate)
{
    const fs::path target = location(path);
    const Descriptor directory(open(target.parent_path().c_str(), O_DIRECTORY | O_CLOEXEC));
    check(flock(directory.get(), LOCK_EX) == 0, "Cannot lock package directory");
    compareParent(target, nullptr);
    std::string name = target.string() + ".XXXXXX";
    check(mkdtemp(name.data()) != nullptr, "Cannot stage package");
    Stage stage(name);
    check(!members.empty(), "Empty package");
    for (const auto& [key, bytes] : members) {
        check(!key.empty() && (fs::path(key).filename() == key) && (key != ".") && (key != ".."),
            "Invalid package member");
        try {
            publishFile(stage.path() / key, bytes, nullptr);
        } catch (const DurabilityUnknown&) {
            throw std::runtime_error("Cannot synchronise staged package");
        }
    }
    validate(stage.path());
    install(stage, target, false, { });
    if (fsync(directory.get()) != 0) {
        try {
            validate(target);
        } catch (const std::exception&) {
            throw DurabilityUnknown("Durability uncertain. Cannot verify installed package.");
        }
        throw DurabilityUnknown("Durability uncertain. New package visible. Inspect before retry.");
    }
}
}
