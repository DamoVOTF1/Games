# Builds the rules without Unreal, for fast tests.
#   cmake -S Tests -B Tests/build && cmake --build Tests/build && ctest --test-dir Tests/build --output-on-failure
cmake_minimum_required(VERSION 3.16)
project(GateDropTests CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(GAME ${CMAKE_CURRENT_SOURCE_DIR}/../Source/GateDrop)
set(RULES
  ${GAME}/Rules/Basics.cpp
  ${GAME}/Rules/Tuning.cpp
  ${GAME}/Track/Track.cpp
  ${GAME}/Race/Race.cpp
  ${GAME}/Riders/Pose.cpp
  ${GAME}/Scenery/Land.cpp
  ${GAME}/Scenery/Layout.cpp
  ${GAME}/Scenery/Effects.cpp
  ${GAME}/Sound/Racket.cpp)
add_executable(gatedrop_tests RulesTests.cpp ${RULES})
add_executable(gatedrop_scene ${CMAKE_CURRENT_SOURCE_DIR}/../Tools/preview/scene.cpp ${RULES})
foreach(One gatedrop_tests gatedrop_scene)
  target_include_directories(${One} PRIVATE ${GAME})
  target_compile_definitions(${One} PRIVATE CONTENT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../Content")
endforeach()
enable_testing()
add_test(NAME rules COMMAND gatedrop_tests)
