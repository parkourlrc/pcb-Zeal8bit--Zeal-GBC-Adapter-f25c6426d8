cmake_minimum_required(VERSION 3.16)

# Build with the Zeal 8-bit OS CMake helpers, either through `zde cmake` or
# manually:
#   ZOS_PATH=/path/to/Zeal-8-bit-OS cmake -B build
#   ZOS_PATH=/path/to/Zeal-8-bit-OS cmake --build build
set(ZOS_TOOLCHAIN sdcc)
include($ENV{ZOS_PATH}/cmake/zos_init.cmake)

project(gbdump C)

# The program is loaded by the kernel at 0x4000, so it must stay within 16KB
# to leave the 0x8000 page free for the cartridge mapping.
add_executable(gbdump
    src/main.c
    src/args.c
    src/gbcart.c
    src/gbstream.c
    src/gbdump.c
    src/gbrestore.c
)

zos_add_outputs(gbdump)
