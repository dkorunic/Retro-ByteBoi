# The PC build of the port (tools/smoke_test.sh): the same sources as the firmware, on tools/pc/pc_platform.c,
# 32-bit like the ESP32. -DSANITIZE=ON adds ASan and UBSan; -DUNSIGNED_CHAR=ON the ESP32's unsigned char.
cmake_minimum_required(VERSION 3.16)
project(wolf3d_pc C CXX)
if(NOT WL_SRC OR NOT WL_OPL_DIR)
    message(FATAL_ERROR "-DWL_SRC=<the patched Wolf4SDL tree, tools/patch_wolf3d.sh> -DWL_OPL_DIR=<prboom-go's dbopl.c>")
endif()
include(${CMAKE_CURRENT_LIST_DIR}/../../port/port.cmake)
option(SANITIZE "ASan and UBSan" OFF)
option(UNSIGNED_CHAR "char unsigned, as on the ESP32" OFF)
add_executable(wolf3d-pc ${WL_SOURCES} ${WL_PORT_SOURCES} ${CMAKE_CURRENT_LIST_DIR}/pc_platform.c)
target_include_directories(wolf3d-pc PRIVATE ${WL_INCLUDE_DIRS})
target_compile_definitions(wolf3d-pc PRIVATE ${WL_DEFINITIONS})
target_compile_options(wolf3d-pc PRIVATE -m32 -g -O1 $<$<COMPILE_LANGUAGE:C>:-std=gnu17>
    $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++2b>) # C++ as ESP-IDF 5.4 builds it
# Each function's stack frame (<object>.su): tools/smoke_test.sh checks them against the ByteBoi's main task
target_compile_options(wolf3d-pc PRIVATE -fstack-usage)
target_link_options(wolf3d-pc PRIVATE -m32 -Wl,--wrap=time)
if(UNSIGNED_CHAR)
    target_compile_options(wolf3d-pc PRIVATE -funsigned-char)
endif()
if(SANITIZE)
    target_compile_options(wolf3d-pc PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(wolf3d-pc PRIVATE -fsanitize=address,undefined)
    # DOSBox's OPL emulator computes member offsets through a null Chip pointer (an offsetof idiom; Doom's and Duke's
    # smoke tests too), relies on signed arithmetic wrapping (its rate tables' guesses; -fwrapv, as Doom's test) and
    # shifts into the sign bit (0xff << 24 masks)
    set_property(SOURCE ${WL_OPL_DIR}/dbopl.c APPEND PROPERTY COMPILE_OPTIONS -fno-sanitize=null,signed-integer-overflow,shift -fwrapv)
endif()
target_link_libraries(wolf3d-pc PRIVATE m)
