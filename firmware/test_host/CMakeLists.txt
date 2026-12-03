cmake_minimum_required(VERSION 3.22)

# Test unitari sul PC (target linux): solo `main`, i componenti nostri e quello che richiedono.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../components")
set(COMPONENTS main)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(test_host)
