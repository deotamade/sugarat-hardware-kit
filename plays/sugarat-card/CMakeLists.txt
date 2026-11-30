# Copyright (c) 2026 SDGOODS. SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.16)
include("${CMAKE_CURRENT_LIST_DIR}/kit-components.cmake" OPTIONAL)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(sugarat_card)

if(TARGET app)
    add_custom_command(TARGET app POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DIMAGE=${CMAKE_BINARY_DIR}/${PROJECT_NAME}.bin"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_size.cmake"
        VERBATIM
    )
endif()
