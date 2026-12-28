# Builds the game rules without Unreal, for fast tests and balance runs.
#   cmake -S Tests -B Tests/build && cmake --build Tests/build && ctest --test-dir Tests/build --output-on-failure
cmake_minimum_required(VERSION 3.16)
project(TheCollapseTests CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(GAME ${CMAKE_CURRENT_SOURCE_DIR}/../Source/TheCollapse)
add_executable(collapse_tests
  RulesTests.cpp
  ${GAME}/Rules/Tuning.cpp
  ${GAME}/MapDesign/FloorMap.cpp
  ${GAME}/Economy/Economy.cpp
  ${GAME}/Characters/Gear.cpp
  ${GAME}/Characters/Skills.cpp
  ${GAME}/Characters/HeroSheet.cpp
  ${GAME}/Characters/Roster.cpp
  ${GAME}/Gameplay/Simulation.cpp
  ${GAME}/Sound/Clip.cpp
  ${GAME}/Sound/Mixer.cpp
  ${GAME}/Sound/Soundscape.cpp
  ${GAME}/Gameplay/Combat.cpp
  ${GAME}/Gameplay/Behaviour.cpp
  ${GAME}/Gameplay/Bosses.cpp
  ${GAME}/Gameplay/Rooms.cpp
  ${GAME}/Gameplay/Rest.cpp
  ${GAME}/Gameplay/Together.cpp
  ${GAME}/Gameplay/Dungeon.cpp
  ${GAME}/Gameplay/Trade.cpp
  ${GAME}/Effects/Effects.cpp
  ${GAME}/Gameplay/Packing.cpp
  ${GAME}/Net/Bytes.cpp
  ${GAME}/Net/Session.cpp
  ${GAME}/Gameplay/Oddities.cpp
  ${GAME}/Gameplay/Stage.cpp
  ${GAME}/Gameplay/Lesson.cpp
  ${GAME}/Gameplay/Scores.cpp)
target_include_directories(collapse_tests PRIVATE ${GAME})
target_compile_definitions(collapse_tests PRIVATE TUNING_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../Content/Tuning")
enable_testing()
add_test(NAME rules COMMAND collapse_tests)
