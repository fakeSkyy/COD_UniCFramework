cmake_minimum_required(VERSION 3.22)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Keep optimized code and debug symbols. Existing build caches retain their type.
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Firmware build type" FORCE)
endif()

# CubeMX appends sources to the executable named by CMAKE_PROJECT_NAME.
project(COD_UniFramework_H7 LANGUAGES C ASM)
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
add_executable(${CMAKE_PROJECT_NAME})

# Include generated sources instead of maintaining a second CubeMX source list.
set(VENDOR_DIR "${CMAKE_CURRENT_SOURCE_DIR}/05_vender/stm32cubemx")
add_subdirectory("${VENDOR_DIR}/cmake/stm32cubemx")

# CubeMX assumes its linker script is at the source root. Preserve the vendor
# toolchain and fail explicitly if its flag format changes.
set(COD_LINKER_SCRIPT "${VENDOR_DIR}/STM32H723xG_flash.ld")
if(CMAKE_EXE_LINKER_FLAGS STREQUAL "")
    message(FATAL_ERROR
        "Configure a fresh build directory with "
        "-DCMAKE_TOOLCHAIN_FILE=05_vender/stm32cubemx/cmake/gcc-arm-none-eabi.cmake.")
endif()
string(REPLACE
    "-T \"${CMAKE_SOURCE_DIR}/STM32H723xG_flash.ld\""
    "-T \"${COD_LINKER_SCRIPT}\""
    CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS}")
string(FIND "${CMAKE_EXE_LINKER_FLAGS}" "-T \"${COD_LINKER_SCRIPT}\"" _linker_script_pos)
if(_linker_script_pos EQUAL -1)
    message(FATAL_ERROR "Vendor linker flag changed; update the linker script redirection.")
endif()
if(NOT EXISTS "${COD_LINKER_SCRIPT}")
    message(FATAL_ERROR "Linker script missing: ${COD_LINKER_SCRIPT}")
endif()
set_property(TARGET ${CMAKE_PROJECT_NAME} APPEND PROPERTY LINK_DEPENDS "${COD_LINKER_SCRIPT}")

include(cmake/Dependencies.cmake)
include(cmake/Framework.cmake)
include(cmake/CubeAI.cmake)
cod_configure_dsp()

list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)
target_link_libraries(${CMAKE_PROJECT_NAME} stm32cubemx)

include(cmake/Artifacts.cmake)
include(cmake/DebugTools.cmake)

