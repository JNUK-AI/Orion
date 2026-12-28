#include <gtest/gtest.h>
#include <orion/Scene.h>

namespace orion {
/// @brief Check selection through two changes of view.
/// @details An isolated identifier remains addressable without edges.
TEST(SceneNavigation, Return)
{
    Scene scene;
    ASSERT_TRUE(scene.add(5, 1));
    ASSERT_TRUE(scene.add(99, 2));
    ASSERT_TRUE(scene.add(7, 4));
    ASSERT_TRUE(scene.camera({ 20, 30, 2 }));
    ASSERT_TRUE(scene.enter(2));
    ASSERT_TRUE(scene.apply(SceneAction::Select, 99, 1));
    ASSERT_TRUE(scene.enter(4));
    EXPECT_TRUE(scene.visible(7));
    ASSERT_TRUE(scene.back());
    ASSERT_TRUE(scene.back());
    EXPECT_FALSE(scene.back());
    EXPECT_EQ(scene.selection(), 99U);
    EXPECT_TRUE(scene.visible(5));
    EXPECT_EQ(scene.camera(), (SceneCamera { 20, 30, 2 }));
}
/// @brief Refuse operations without the matching grant.
/// @details Inspect each observable field after rejection.
TEST(SceneGrants, Denied)
{
    Scene scene;
    ASSERT_TRUE(scene.add(2, 1));
    EXPECT_FALSE(scene.apply(SceneAction::Select, 2, 6));
    EXPECT_FALSE(scene.apply(SceneAction::Filter, 2, 5));
    EXPECT_FALSE(scene.apply(SceneAction::Highlight, 2, 3));
    EXPECT_FALSE(scene.apply(SceneAction::Select, 3, 7));
    EXPECT_TRUE(scene.visible(2));
    EXPECT_EQ(scene.selection(), 0U);
    EXPECT_EQ(scene.highlight(), 0U);
    EXPECT_TRUE(scene.apply(SceneAction::Highlight, 2, 4));
    EXPECT_TRUE(scene.apply(SceneAction::Filter, 2, 2));
    EXPECT_FALSE(scene.visible(2));
    EXPECT_EQ(scene.highlight(), 2U);
}
/// @brief Check picking coordinates after translation and zoom.
/// @details Reject invalid camera settings before projection.
TEST(ScenePicking, Transform)
{
    Scene scene;
    ASSERT_TRUE(scene.camera({ -8, 12, 3 }));
    EXPECT_EQ(scene.project(12, 0), 28);
    EXPECT_EQ(scene.project(12, 1), 48);
    EXPECT_FALSE(scene.camera({ 0, 0, 0 }));
    EXPECT_EQ(scene.project(12, 0), 28);
}
}
