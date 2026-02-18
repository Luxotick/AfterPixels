cmake_minimum_required(VERSION 3.14)

#
# pspdev CMake build for LuxotSurvivors
#
# Usage (in WSL with pspdev installed):
#
#   Option A - Using pspdev cmake modules (modern pspdev):
#     mkdir build && cd build
#     psp-cmake ..
#
#   Option B - Manual toolchain path:
#     mkdir build && cd build
#     cmake .. -DCMAKE_TOOLCHAIN_FILE=$(psp-config --pspdev-path)/cmake/psp-toolchain.cmake
#
#   Option C - Use the Makefile instead (most compatible):
#     make
#
# psp-cmake is a wrapper script provided by pspdev that sets up the
# toolchain automatically. It is the recommended way to build PSP homebrew.
#

project(luxotsurvivors C)

set(CMAKE_C_STANDARD 99)

# Source files
set(SOURCES
    src/main.c
    src/player.c
    src/enemy.c
    src/weapon.c
    src/projectile.c
    src/xp.c
    src/render.c
    src/input.c
    src/utils.c
)

# Create the PSP executable
add_executable(${PROJECT_NAME} ${SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE src)

# Link PSP system libraries
target_link_libraries(${PROJECT_NAME}
    pspgu        # GU graphics
    pspge        # GE (graphics engine)
    pspdisplay   # Display control
    pspctrl      # Controller input
    psprtc       # Real-time clock
    pspdebug     # Debug utilities
    m            # Math library (sqrtf, cosf, etc.)
)

# Generate EBOOT.PBP using pspdev cmake helper
create_pbp_file(
    TARGET          ${PROJECT_NAME}
    ICON_PATH       NULL
    BACKGROUND_PATH NULL
    PREVIEW_PATH    NULL
    TITLE           "LuxotSurvivors"
    VERSION         01.00
    BUILD_PRX
    ENC_PRX
)
