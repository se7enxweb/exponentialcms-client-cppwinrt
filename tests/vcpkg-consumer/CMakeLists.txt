# A program that takes the client from vcpkg (CI: the overlay port in ports/).
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
cmake_minimum_required(VERSION 3.20)
project(vcpkg-consumer LANGUAGES CXX)
find_package(exponentialcms-client-cppwinrt CONFIG REQUIRED)
add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE exponential::cppwinrt)
