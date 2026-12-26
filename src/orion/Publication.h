#pragma once
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <unistd.h>

namespace orion {
/// @brief Pin one complete local revision.
/// @details The open file prevents inode reuse while a draft refers to this parent.
struct FileParent final {
    std::filesystem::path path; ///< Canonical directory and original leaf.
    std::shared_ptr<std::FILE> handle; ///< Read handle for identity checks.
    std::string bytes; ///< Exact input to the decoder.
};

/// @brief Supply the Linux operations for a single publication.
/// @details Tests can fail one operation without changing other writers.
struct FileOperations final {
    decltype(&::write) transfer    = ::write; ///< Write staged bytes.
    decltype(&::renameat2) install = ::renameat2; ///< Replace the root.
    decltype(&::fsync) sync        = ::fsync; ///< Apply a durability barrier.
};

/// @brief Read one regular file without following a final link.
/// @details Throw on missing or incomplete input.
/// @param path Local file.
/// @return Pinned revision and its bytes.
std::shared_ptr<const FileParent> readParent(const std::filesystem::path& path);

/// @brief Publish under an exclusive directory lock.
/// @details Reject stale parents. Report a failed final barrier after inspection.
/// @param path Local destination.
/// @param data Complete new bytes.
/// @param parent Last accepted revision or null for creation.
/// @param operations System operations for this attempt.
/// @return New pinned revision only on durable success.
std::shared_ptr<const FileParent> publishFile(const std::filesystem::path& path, const std::string& data,
    const std::shared_ptr<const FileParent>& parent, const FileOperations& operations = { });
}
