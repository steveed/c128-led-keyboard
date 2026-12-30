cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# the project name is in every app image, and an update over Wi-Fi refuses any other
# (main/ota.c): the bench rig and the board can't be given each other's app
if(BOARD_REV3)
    project(c128-keyboard-rev3)
else()
    project(c128kb)
endif()
