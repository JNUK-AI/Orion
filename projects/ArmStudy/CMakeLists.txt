add_library(arm_study STATIC Geometry.cpp Anatomy.cpp Forearm.cpp Dissection.cpp Panel.cpp)
target_link_libraries(arm_study PUBLIC Orion::Core PRIVATE orion_options)
if(extension_source STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/Study.cpp")
    target_link_libraries(project_module PRIVATE arm_study)
else()
    target_sources(arm_study PRIVATE Study.cpp)
endif()

# Ship the fitted atlas subset with the opt-in extension and its player tests.
foreach(asset IN ITEMS Humerus.obj Radius.obj Ulna.obj Hand.obj ATTRIBUTION.md)
    configure_file("atlas/${asset}" "${CMAKE_BINARY_DIR}/ArmStudy/${asset}" COPYONLY)
endforeach()
