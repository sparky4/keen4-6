cmake_minimum_required(VERSION 3.10)
project(keen4-6 C)

set(CMAKE_C_STANDARD 99)

# Find SDL2
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)

# Game selection (default: KEEN4)
if(NOT DEFINED KEEN_EPISODE)
    set(KEEN_EPISODE 4)
endif()

# Graphics mode (default: EGA)
if(NOT DEFINED GRMODE)
    set(GRMODE "EGAGR")
endif()

message(STATUS "Building Commander Keen ${KEEN_EPISODE} (${GRMODE})")

set(KEEN_SRC_DIR "${CMAKE_SOURCE_DIR}/../KEEN4-6")

# All engine and game sources are our Linux replacements
set(ALL_SOURCES
    src/id_platform.h
    src/id_heads_linux.h
    src/id_mm.c
    src/id_vw.c
    src/id_vw_a.c
    src/id_rf.c
    src/id_rf_a.c
    src/id_in.c
    src/id_sd.c
    src/id_ca.c
    src/id_us_1.c
    src/id_us_2.c
    src/id_us_a.c
    src/ck_main.c
)

# Episode-specific settings
if(KEEN_EPISODE EQUAL 4)
    set(EPISODE_INCLUDE_DIR ${KEEN_SRC_DIR}/KEEN4)
    set(KEEN_DEFINE "KEEN4")
elseif(KEEN_EPISODE EQUAL 5)
    set(EPISODE_INCLUDE_DIR ${KEEN_SRC_DIR}/KEEN5)
    set(KEEN_DEFINE "KEEN5")
elseif(KEEN_EPISODE EQUAL 6)
    set(EPISODE_INCLUDE_DIR ${KEEN_SRC_DIR}/KEEN6)
    set(KEEN_DEFINE "KEEN6")
endif()

add_executable(keen${KEEN_EPISODE} ${ALL_SOURCES})

target_compile_definitions(keen${KEEN_EPISODE} PRIVATE
    KEEN
    ${KEEN_DEFINE}
    GRMODE=${GRMODE}
    _LINUX
    CGAGR=1
    EGAGR=2
    VGAGR=3
    TEXTGR=0
)

target_include_directories(keen${KEEN_EPISODE} PRIVATE
    src
    ${KEEN_SRC_DIR}
    ${EPISODE_INCLUDE_DIR}
    ${SDL2_INCLUDE_DIRS}
)

target_link_libraries(keen${KEEN_EPISODE} PRIVATE
    ${SDL2_LIBRARIES}
    m
)

target_compile_options(keen${KEEN_EPISODE} PRIVATE
    ${SDL2_CFLAGS_OTHER}
    -Wno-pointer-to-int-cast
    -Wno-int-to-pointer-cast
    -Wno-incompatible-pointer-types
    -Wno-implicit-function-declaration
    -Wno-unused-result
    -Wno-format
    -Wno-parentheses
    -Wno-missing-braces
    -Wno-unused-variable
    -Wno-unused-function
)

# Installation
install(TARGETS keen${KEEN_EPISODE} DESTINATION bin)
