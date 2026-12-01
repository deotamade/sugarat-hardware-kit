cmake_minimum_required(VERSION 3.16)
project(threejs_badge_tests C CXX)
enable_testing()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
if(APPLE AND EXISTS "/opt/homebrew/opt/openssl@3")
    set(OPENSSL_ROOT_DIR "/opt/homebrew/opt/openssl@3" CACHE PATH "OpenSSL prefix")
endif()
find_package(OpenSSL 3 REQUIRED)

set(PORT "${CMAKE_CURRENT_SOURCE_DIR}/../main")
file(GLOB EPET_SOURCES "${PORT}/../components/epet_core/*.c")
add_library(family STATIC ${EPET_SOURCES}
    "${PORT}/companion/pet_character.c"
    "${PORT}/companion/pet_model.c"
    "${PORT}/companion/pet_family.c"
    "${PORT}/companion/pet_family_record.c"
    "${PORT}/companion/pet_family_store.c"
    "${PORT}/companion/pet_crypto.c"
    "${PORT}/companion/pet_social.c")
target_include_directories(family PUBLIC "${PORT}/companion" "${PORT}/../components/epet_core")
target_link_libraries(family PUBLIC OpenSSL::Crypto m)
target_compile_options(family PRIVATE -fsanitize=address,undefined)
foreach(case family social nvs_family)
    add_executable(test_${case} "${case}_test.c")
    target_link_libraries(test_${case} PRIVATE family)
    target_compile_options(test_${case} PRIVATE -UNDEBUG -fsanitize=address,undefined)
    target_link_options(test_${case} PRIVATE -fsanitize=address,undefined)
    add_test(NAME ${case} COMMAND test_${case})
endforeach()
target_sources(test_nvs_family PRIVATE "${PORT}/companion/pet_family_nvs.c")
target_include_directories(test_nvs_family PRIVATE .)

add_executable(port_screens screens.cpp "${PORT}/upstream/src/qrcodegen.c")
target_include_directories(port_screens PRIVATE "${PORT}/upstream/src")
target_compile_options(port_screens PRIVATE -UNDEBUG)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/port")
add_test(NAME port_screens COMMAND port_screens "${CMAKE_CURRENT_BINARY_DIR}/port")

add_executable(touch_test touch_test.cpp "${PORT}/upstream/src/qrcodegen.c")
target_include_directories(touch_test PRIVATE "${PORT}/upstream/src")
target_compile_options(touch_test PRIVATE -UNDEBUG -fsanitize=address,undefined)
target_link_options(touch_test PRIVATE -fsanitize=address,undefined)
add_test(NAME touch COMMAND touch_test)

if(BADGE_UPSTREAM_DIR)
    add_executable(original_screens screens.cpp "${BADGE_UPSTREAM_DIR}/src/qrcodegen.c")
    target_include_directories(original_screens PRIVATE . "${BADGE_UPSTREAM_DIR}/src")
    target_compile_definitions(original_screens PRIVATE BADGE_COMPARE_UPSTREAM="${BADGE_UPSTREAM_DIR}/tools/emulator/emu.cpp")
    target_compile_options(original_screens PRIVATE -UNDEBUG)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/original")
    add_test(NAME original_screens COMMAND original_screens "${CMAKE_CURRENT_BINARY_DIR}/original")
    foreach(screen boot buddy encounter home play snake pong sphere-run roundtris)
        add_test(NAME "match_${screen}" COMMAND "${CMAKE_COMMAND}" -E compare_files
            "${CMAKE_CURRENT_BINARY_DIR}/port/${screen}.ppm"
            "${CMAKE_CURRENT_BINARY_DIR}/original/${screen}.ppm")
        set_tests_properties("match_${screen}" PROPERTIES DEPENDS "port_screens;original_screens")
    endforeach()
endif()
