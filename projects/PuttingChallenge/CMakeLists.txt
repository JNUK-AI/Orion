add_library(putting_scene STATIC Stage.cpp Course.cpp Golfer.cpp Action.cpp Sequence.cpp)
target_link_libraries(putting_scene PUBLIC Orion::Core PRIVATE orion_options)
add_executable(putting_challenge Take.cpp)
target_link_libraries(putting_challenge PRIVATE putting_scene orion_desktop OpenGL::GL orion_options)

if(extension_source STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/Live.cpp")
    target_link_libraries(project_module PRIVATE putting_scene)
    set(ORION_PUTTING_LIVE ON PARENT_SCOPE)
elseif(BUILD_TESTING)
    find_package(GTest CONFIG REQUIRED)
    # Give the default verification build compile commands for the optional module.
    add_library(putting_sources OBJECT Live.cpp PlaybackTests.cpp)
    target_link_libraries(putting_sources PRIVATE putting_scene GTest::gtest orion_options)
endif()
