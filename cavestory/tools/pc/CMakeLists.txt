# The PC build of the port (tools/smoke_test.sh): the same sources as the firmware, on tools/pc/pc_platform.c,
# 32-bit like the ESP32. -DSANITIZE=ON adds ASan and UBSan; -DUNSIGNED_CHAR=ON the ESP32's unsigned char.
cmake_minimum_required(VERSION 3.16)
project(cavestory_pc C CXX)
if(NOT CS_SRC)
    message(FATAL_ERROR "-DCS_SRC=<the patched NXEngine tree, tools/patch_cavestory.sh>")
endif()
include(${CMAKE_CURRENT_LIST_DIR}/../../port/port.cmake)
option(SANITIZE "ASan and UBSan" OFF)
option(UNSIGNED_CHAR "char unsigned, as on the ESP32" OFF)
add_executable(cavestory-pc ${CS_SOURCES} ${CS_PORT_SOURCES} ${CMAKE_CURRENT_LIST_DIR}/pc_platform.c)
target_include_directories(cavestory-pc PRIVATE ${CS_INCLUDE_DIRS})
target_compile_options(cavestory-pc PRIVATE -m32 -g -O1 $<$<COMPILE_LANGUAGE:C>:-std=gnu17>
    $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++2b>) # C++ as ESP-IDF 5.4 builds it
# Each function's stack frame (<object>.su): tools/smoke_test.sh checks them against the ByteBoi's main task
target_compile_options(cavestory-pc PRIVATE -fstack-usage)
target_link_options(cavestory-pc PRIVATE -m32 -Wl,--wrap=time -Wl,--wrap=fopen)
if(UNSIGNED_CHAR)
    target_compile_options(cavestory-pc PRIVATE -funsigned-char)
endif()
if(SANITIZE)
    target_compile_options(cavestory-pc PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(cavestory-pc PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(cavestory-pc PRIVATE m)
