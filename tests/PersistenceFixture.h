#pragma once
#include <filesystem>
#include <gtest/gtest.h>
#include <orion/Simulation.h>
#include <string>
#include <unistd.h>

namespace orion::Tests {
/// @brief Isolate filesystem persistence checks.
/// @details Each test owns a temporary project directory and an independent registry.
class Persistence : public testing::Test {
protected:
    std::filesystem::path root = std::filesystem::temp_directory_path()
        / ("orion-tests-" + std::to_string(getpid())); ///< Isolated test directory.
    std::filesystem::path file = root / "test.world"; ///< Default project destination.
    Registry registry; ///< Definitions used during reload.

    /// @brief Create the fixture directory.
    /// @details Fails the test if a new isolated directory cannot be created.
    void SetUp() override
    {
        acquired = std::filesystem::create_directory(root);
        ASSERT_TRUE(acquired);
    }

    /// @brief Clean up fixture files.
    /// @details Removes the temporary directory and the projects and linked assets created inside it.
    void TearDown() override
    {
        if (acquired) {
            std::filesystem::remove_all(root);
        }
    }

private:
    bool acquired = false; ///< Scratch directory ownership.
};

}
