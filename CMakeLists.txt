# exponentialcms-client-cppwinrt - a header-only C++/WinRT library: the CMake target exponential::cppwinrt (C++20,
# WindowsApp.lib), the example expcat and the decoder test.
#
#   cmake -B build -A x64 && cmake --build build --config Release && ctest --test-dir build -C Release
#   cmake --install build --prefix <dir>      headers and a CMake package: find_package(exponentialcms-client-cppwinrt)
#
# The C++/WinRT headers come from the Windows SDK (10.0.17134 and later carry them) or from vcpkg's cppwinrt port.
#
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later

cmake_minimum_required(VERSION 3.20)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" EXP_VERSION LIMIT_COUNT 1)
project(exponentialcms-client-cppwinrt VERSION ${EXP_VERSION} LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "exponentialcms-client-cppwinrt is for Windows (C++/WinRT)")
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

string(COMPARE EQUAL "${CMAKE_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}" EXP_TOP_LEVEL)
option(EXP_BUILD_EXAMPLES "the example expcat" ${EXP_TOP_LEVEL})
option(EXP_BUILD_TESTS "the decoder test" ${EXP_TOP_LEVEL})

add_library(exponentialcms-client-cppwinrt INTERFACE)
add_library(exponential::cppwinrt ALIAS exponentialcms-client-cppwinrt)
target_include_directories(exponentialcms-client-cppwinrt INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(exponentialcms-client-cppwinrt INTERFACE cxx_std_20)
target_link_libraries(exponentialcms-client-cppwinrt INTERFACE WindowsApp)
if(MSVC)
  # C++/WinRT's projection headers are large; the sources are UTF-8
  target_compile_options(exponentialcms-client-cppwinrt INTERFACE /bigobj /utf-8)
endif()
set_target_properties(exponentialcms-client-cppwinrt PROPERTIES EXPORT_NAME cppwinrt)

if(EXP_BUILD_EXAMPLES OR EXP_BUILD_TESTS)
  if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  endif()
endif()

if(EXP_BUILD_EXAMPLES)
  add_executable(expcat examples/expcat/main.cpp)
  target_link_libraries(expcat PRIVATE exponential::cppwinrt)
  target_compile_definitions(expcat PRIVATE _CRT_SECURE_NO_WARNINGS)
  install(TARGETS expcat RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

if(EXP_BUILD_TESTS)
  enable_testing()
  add_executable(test_decode tests/decode.cpp)
  target_link_libraries(test_decode PRIVATE exponential::cppwinrt)
  add_test(NAME decode COMMAND test_decode WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
endif()

install(TARGETS exponentialcms-client-cppwinrt EXPORT exponentialcms-client-cppwinrt-targets)
install(DIRECTORY include/exponential DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT exponentialcms-client-cppwinrt-targets NAMESPACE exponential::
        DESTINATION ${CMAKE_INSTALL_DATADIR}/exponentialcms-client-cppwinrt)
configure_package_config_file(cmake/config.cmake.in
  "${CMAKE_CURRENT_BINARY_DIR}/exponentialcms-client-cppwinrt-config.cmake"
  INSTALL_DESTINATION ${CMAKE_INSTALL_DATADIR}/exponentialcms-client-cppwinrt)
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/exponentialcms-client-cppwinrt-config-version.cmake"
  COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/exponentialcms-client-cppwinrt-config.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/exponentialcms-client-cppwinrt-config-version.cmake"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/exponentialcms-client-cppwinrt)
