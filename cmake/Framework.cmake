# Explicit project source and header paths. Add new framework modules here.
# Exactly one board composition root and MCU backend belong in this build.
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # --- 06_utils
    06_utils/util_registry/util_registry.c
    06_utils/util_ringbuf/util_ringbuf.c
    06_utils/util_fast_math/util_fast_math.c
    06_utils/util_lpf/util_lpf.c
    06_utils/util_td/util_td.c
    06_utils/util_traj_limit/util_traj_limit.c
    06_utils/util_maf/util_maf.c
    06_utils/util_pid/util_pid.c
    06_utils/util_rl/util_rl_pipeline.c
    06_utils/util_rl/util_rl_io.c
    06_utils/util_crc/util_crc.c
    06_utils/util_rls/util_rls.c
    06_utils/util_seq/util_seq.c
    06_utils/util_kf/util_kf.c
    06_utils/util_ahrs/util_ahrs.c
    06_utils/util_msgbus/util_msgbus.c
    06_utils/util_log/util_log.c

    # --- 04_impl: RTOS backend
    ${RTOS_IMPL_DIR}/rtos_hooks.c
    ${RTOS_IMPL_DIR}/rtos_fault.c
    ${RTOS_IMPL_DIR}/rtos_fault_entry.S
    ${RTOS_IMPL_DIR}/task/impl_task.c
    ${RTOS_IMPL_DIR}/mutex/impl_mutex.c
    ${RTOS_IMPL_DIR}/sem/impl_sem.c
    ${RTOS_IMPL_DIR}/memory/impl_memory.c

    # --- 04_impl: MCU backend
    04_impl/bsp/stm32h7/gpio/impl_stm32_gpio.c
    04_impl/bsp/stm32h7/uart/impl_stm32_uart.c
    04_impl/bsp/stm32h7/pwm/impl_stm32_pwm.c
    04_impl/bsp/stm32h7/dwt/impl_stm32_dwt.c
    04_impl/bsp/stm32h7/spi/impl_stm32_spi.c
    04_impl/bsp/stm32h7/flash/impl_stm32_flash.c
    04_impl/bsp/stm32h7/can/impl_stm32_can.c
    04_impl/bsp/stm32h7/adc/impl_stm32_adc.c
    04_impl/bsp/stm32h7/iic/impl_stm32_iic.c

    # --- 03_platform
    03_platform/rtos/task/plat_task.c
    03_platform/rtos/mutex/plat_mutex.c
    03_platform/rtos/sem/plat_sem.c
    03_platform/rtos/memory/plat_memory.c
    03_platform/bsp/gpio/plat_gpio.c
    03_platform/bsp/uart/plat_uart.c
    03_platform/bsp/adc/plat_adc.c
    03_platform/bsp/iic/plat_iic.c
    03_platform/bsp/pwm/plat_pwm.c
    03_platform/bsp/dwt/plat_dwt.c
    03_platform/bsp/spi/plat_spi.c
    03_platform/bsp/flash/plat_flash.c
    03_platform/bsp/can/plat_can.c

    # --- 02_device
    02_device/dev_remote/dev_remote.c
    02_device/dev_buzzer/dev_buzzer.c
    02_device/dev_steer_chassis/dev_steer_chassis.c
    02_device/dev_power_limit/dev_power_limit.c
    02_device/dev_dji_motor/dev_dji_motor.c
    02_device/dev_dm_motor/dev_dm_motor.c
    02_device/dev_motor_pid/dev_motor_pid.c
    02_device/dev_bmi088/dev_bmi088.c
    02_device/dev_bmi088/dev_bmi088_store.c
    02_device/dev_ws2812/dev_ws2812.c
    02_device/dev_watchdog/dev_watchdog.c

    # --- 01_application
    # The composition root, named for the chip it composes. Retargeting is a matter
    # of building board_stm32f4.c instead: everything above stays on the Board_*
    # names in board.h and never learns which was chosen. Exactly one of these may
    # be in the build -- they define the same symbols.
    01_application/board/board_stm32h7.c
    01_application/board/board_fault_stm32h7.c
    01_application/tasks/app_tasks.c
    01_application/indicator/app_indicator.c
    01_application/imu/app_imu.c
    01_application/telemetry/app_telemetry.c
    01_application/health/app_health.c
    01_application/chassis/app_chassis.c
)

# Fault handling must not trigger a lazy FP save onto an already damaged stack.
set_source_files_properties(
    ${RTOS_IMPL_DIR}/rtos_fault.c
    ${RTOS_IMPL_DIR}/rtos_hooks.c
    01_application/board/board_fault_stm32h7.c
    PROPERTIES COMPILE_OPTIONS "-mgeneral-regs-only;-fstack-usage")

set(COD_FAULT_LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/cmake/fault_record.ld")
# Keep vendor sources intact and place retained RAM before the allocator's _end.
# Fail closed if CubeMX changes the insertion point; GNU ld INSERT with two -T
# scripts gives misleading memory accounting on the current toolchain.
file(READ "${COD_LINKER_SCRIPT}" _fault_base_script)
file(READ "${COD_FAULT_LINKER_SCRIPT}" _fault_section)
set(_fault_anchor "  /* DMA-reachable RAM.")
string(FIND "${_fault_base_script}" "${_fault_anchor}" _fault_anchor_pos)
if(_fault_anchor_pos EQUAL -1)
    message(FATAL_ERROR "CubeMX linker layout changed; review fault record placement")
endif()
string(REPLACE "${_fault_anchor}" "${_fault_section}\n${_fault_anchor}"
    _fault_full_script "${_fault_base_script}")
set(_fault_generated_script "${CMAKE_CURRENT_BINARY_DIR}/stm32h723_fault.ld")
file(GENERATE OUTPUT "${_fault_generated_script}" CONTENT "${_fault_full_script}")
string(REPLACE "-T \"${COD_LINKER_SCRIPT}\"" "-T \"${_fault_generated_script}\""
    CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${COD_LINKER_SCRIPT}" "${COD_FAULT_LINKER_SCRIPT}")
set_property(TARGET ${CMAKE_PROJECT_NAME} APPEND PROPERTY LINK_DEPENDS
    "${_fault_generated_script}" "${COD_FAULT_LINKER_SCRIPT}")
target_link_options(${CMAKE_PROJECT_NAME} PRIVATE "LINKER:-z,noexecstack")

# The IIC backend is available, but a board declaration still requires an I2C
# controller and pins generated by CubeMX (the current board has none enabled).

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # --- 00_config: build-wide switches, includable from any layer.
    00_config

    06_utils/util_assert
    06_utils/util_registry
    06_utils/util_ringbuf
    06_utils/util_fast_math
    06_utils/util_lpf
    06_utils/util_td
    06_utils/util_traj_limit
    06_utils/util_maf
    06_utils/util_pid
    06_utils/util_rl
    06_utils/util_crc
    06_utils/util_rls
    06_utils/util_seq
    06_utils/util_kf
    06_utils/util_ahrs
    06_utils/util_msgbus
    06_utils/util_log

    04_impl/common
    04_impl/bsp/stm32h7
    04_impl/bsp/stm32h7/adc
    04_impl/bsp/stm32h7/can
    04_impl/bsp/stm32h7/dwt
    04_impl/bsp/stm32h7/gpio
    04_impl/bsp/stm32h7/iic
    04_impl/bsp/stm32h7/pwm
    04_impl/bsp/stm32h7/spi
    04_impl/bsp/stm32h7/flash
    04_impl/bsp/stm32h7/uart

    03_platform/rtos/task
    03_platform/rtos/mutex
    03_platform/rtos/sem
    03_platform/rtos/memory
    03_platform/bsp/adc
    03_platform/bsp/gpio
    03_platform/bsp/iic
    03_platform/bsp/uart
    03_platform/bsp/pwm
    03_platform/bsp/dwt
    03_platform/bsp/spi
    03_platform/bsp/dma_buf
    03_platform/bsp/flash
    03_platform/bsp/can

    02_device
    02_device/dev_remote
    02_device/dev_watchdog
    02_device/dev_buzzer
    02_device/dev_steer_chassis
    02_device/dev_power_limit
    02_device/dev_dji_motor
    02_device/dev_dm_motor
    02_device/dev_motor_pid
    02_device/dev_bmi088
    02_device/dev_ws2812

    01_application/board
    01_application/tasks
    01_application/indicator
    01_application/health
    01_application/chassis
    01_application/imu
    01_application/telemetry
)
