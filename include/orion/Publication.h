#pragma once
#include <filesystem>
#include <functional>
#include <map>
#include <orion/Namespace.h>
#include <stdexcept>
#include <string>

namespace orion {
/// @brief Reject a stale parent or occupied creation path.
/// @details The draft and installed file remain separate.
class PublicationConflict final : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/// @brief Report an uncertain result after rename.
/// @details Read the installed root before any further edit.
class DurabilityUnknown final : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/// @brief Install a complete local directory once.
/// @details Stage private members and check them before atomic creation. Throw on failure.
/// @param path New root within an existing directory.
/// @param members Names and bytes of regular files.
/// @param validate Read the staged directory and reject incomplete data.
void publishDirectory(const std::filesystem::path& path, const std::map<std::string, std::string>& members,
    const std::function<void(const std::filesystem::path&)>& validate);
}
