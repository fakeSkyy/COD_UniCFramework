# Upstream sources remain separate from project-owned configuration.
# ARM_CM4F is the upstream port for this Cortex-M7 r1p2.
set(KERNEL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/05_vender/freertos")
set(RTOS_IMPL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/04_impl/rtos/freertos")
set(SEGGER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/05_vender/segger_rtt")
set(SEGGER_CONF_DIR "${CMAKE_CURRENT_SOURCE_DIR}/04_impl/bsp/segger_rtt")

target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # --- FreeRTOS kernel
    ${KERNEL_DIR}/tasks.c
    ${KERNEL_DIR}/queue.c
    ${KERNEL_DIR}/list.c
    ${KERNEL_DIR}/portable/GCC/ARM_CM4F/port.c
    ${KERNEL_DIR}/portable/MemMang/heap_4.c

    # --- SEGGER RTT
    ${SEGGER_DIR}/RTT/SEGGER_RTT.c
    ${SEGGER_DIR}/RTT/SEGGER_RTT_printf.c
    ${SEGGER_DIR}/RTT/SEGGER_RTT_ASM_ARMv7M.S
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # --- FreeRTOS: config first, then kernel. Both are needed and the order is
    #     not significant here (no duplicate header names), unlike SEGGER below.
    ${RTOS_IMPL_DIR}
    ${KERNEL_DIR}/include
    ${KERNEL_DIR}/portable/GCC/ARM_CM4F

    # --- SEGGER: ours before upstream's, so ConfDefaults.h finds our Conf.h.
    ${SEGGER_CONF_DIR}
    ${SEGGER_DIR}/RTT
)

# Called after Framework.cmake to preserve source and include search order.
# config.h is the sole DSP switch; CubeMX omits the upstream DSP CMake helpers.
function(cod_configure_dsp)
    set(COD_CONFIG_HEADER ${CMAKE_CURRENT_SOURCE_DIR}/00_config/config.h)

    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${COD_CONFIG_HEADER})

    file(STRINGS ${COD_CONFIG_HEADER} _dsp_line
         REGEX "^#define[ \t]+UTIL_MATH_USE_CMSIS_DSP[ \t]+[01]")

    if(NOT _dsp_line)
        message(FATAL_ERROR
            "00_config/config.h must define UTIL_MATH_USE_CMSIS_DSP as 0 or 1. "
            "Parsing it rather than taking a -D keeps the switch in one place; a "
            "silently unparsed header would fall back to a default and mislead.")
    endif()

    string(REGEX REPLACE ".*UTIL_MATH_USE_CMSIS_DSP[ \t]+([01]).*" "\\1"
           UTIL_MATH_USE_CMSIS_DSP "${_dsp_line}")

    set(DSP_DIR 05_vender/stm32cubemx/Drivers/CMSIS/DSP)

    if(UTIL_MATH_USE_CMSIS_DSP)
        target_sources(${CMAKE_PROJECT_NAME} PRIVATE
            ${DSP_DIR}/Source/MatrixFunctions/arm_mat_mult_f32.c
            ${DSP_DIR}/Source/MatrixFunctions/arm_mat_add_f32.c
            ${DSP_DIR}/Source/FastMathFunctions/arm_atan2_f32.c
        )

        target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
            ${DSP_DIR}/Include
            ${DSP_DIR}/PrivateInclude
        )

        # ARM_MATH_CM7 selects the core's code paths; LOOPUNROLL is the only reason
        # arm_mat_mult_f32 beats the plain triple loop it replaces, since a Cortex-M7
        # has no Helium and every vectorised path in DSP is gated on MVE.
        #
        # UTIL_MATH_USE_CMSIS_DSP is deliberately NOT defined here: config.h already
        # defines it, and a -D of the same name would shadow the header while leaving
        # it looking authoritative. The value was read FROM that header above.
        target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
            ARM_MATH_CM7
            ARM_MATH_LOOPUNROLL
        )

        message(STATUS "Solver math: CMSIS-DSP (matrix + atan2)")
    else()
        message(STATUS "Solver math: standard library + util_fast_math (default)")
    endif()
endfunction()
