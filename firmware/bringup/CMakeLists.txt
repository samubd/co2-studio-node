cmake_minimum_required(VERSION 3.22)

set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../components")

# La versione del firmware viene da version.txt (letto da IDF come PROJECT_VER),
# senza dipendere da `git describe`.
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(bringup)
