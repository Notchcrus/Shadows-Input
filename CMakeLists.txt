cmake_minimum_required(VERSION 3.28)
project(shadows-input VERSION 1.6.0 LANGUAGES C CXX)
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR CMAKE_GENERATOR_PLATFORM MATCHES "ARM")
  message(FATAL_ERROR "This package targets Windows x64.")
endif()
# In-tree builds reuse the exact libobs target from OBS 33.0.3.
# Standalone builds may use installed libobs and Qt packages of that version.
if(NOT TARGET OBS::libobs)
  find_package(libobs REQUIRED)
endif()
find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Widgets)
include(FetchContent)
set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(shadows_sdl
  GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG release-3.2.20
  GIT_SHALLOW TRUE
  EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(shadows_sdl)
add_library(shadows-input MODULE src/plugin.cpp)
target_compile_features(shadows-input PRIVATE cxx_std_17)
if(MSVC)
  target_compile_options(shadows-input PRIVATE /utf-8)
endif()
target_link_libraries(shadows-input PRIVATE OBS::libobs Qt6::Core Qt6::Gui Qt6::Widgets SDL3::SDL3-static user32)
set_target_properties(shadows-input PROPERTIES PREFIX "" OUTPUT_NAME "shadows-input")
add_executable(shadows-input-editor-live src/editor_live.cpp)
target_compile_features(shadows-input-editor-live PRIVATE cxx_std_17)
if(MSVC)
  target_compile_options(shadows-input-editor-live PRIVATE /utf-8)
endif()
target_link_libraries(shadows-input-editor-live PRIVATE SDL3::SDL3-static ws2_32 shell32)
set_target_properties(shadows-input-editor-live PROPERTIES OUTPUT_NAME "Shadows-Input-Editor-Live")
# A separate packaging target copies ONLY this plugin, not the entire OBS build.
set(SHADOWS_INPUT_PACKAGE_DIR "${CMAKE_CURRENT_BINARY_DIR}/package" CACHE PATH "Shadows Input package directory")
add_custom_target(shadows-input-package
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${SHADOWS_INPUT_PACKAGE_DIR}/shadows-input/data"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:shadows-input>" "${SHADOWS_INPUT_PACKAGE_DIR}/shadows-input/shadows-input.dll"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/data" "${SHADOWS_INPUT_PACKAGE_DIR}/shadows-input/data"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${shadows_sdl_SOURCE_DIR}/LICENSE.txt" "${SHADOWS_INPUT_PACKAGE_DIR}/shadows-input/data/SDL-LICENSE.txt"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE" "${SHADOWS_INPUT_PACKAGE_DIR}/shadows-input/data/LICENSE"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:shadows-input-editor-live>" "${SHADOWS_INPUT_PACKAGE_DIR}/Shadows-Input-Editor-Live.exe"
  DEPENDS shadows-input shadows-input-editor-live VERBATIM)

