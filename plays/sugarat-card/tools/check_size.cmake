# Copyright (c) 2026 Deotaland. SPDX-License-Identifier: Apache-2.0
set(LIMIT 2621440)
file(SIZE "${IMAGE}" SIZE)
if(SIZE GREATER LIMIT)
    message(FATAL_ERROR "Social Card app image is ${SIZE} bytes. The 2.5 MiB limit is ${LIMIT} bytes.")
endif()
message(STATUS "Social Card app image: ${SIZE} of ${LIMIT} bytes")
