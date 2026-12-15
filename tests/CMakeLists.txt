# /////////////////////////////////////////////////////////////////////////////
# Name:        tests/CMakeLists.txt
# Purpose:     Dobar automated unit test suite
# Author:      Wanjare S<samuelwanjare@protonmail.com>
# Created:     2026-12-15
# Copyright:   (c) 2026 Magpiny. All rights reserved.
# Licence:     GPL-3.0-or-later
# /////////////////////////////////////////////////////////////////////////////

add_executable(test_dobar test_dobar.cpp)
target_link_libraries(test_dobar PRIVATE dobar_core Qt6::Test)
add_test(NAME test_dobar COMMAND test_dobar)
