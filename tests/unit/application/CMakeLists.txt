# Application translation units use target-local aggregate mocks; cases run in
# separate processes to isolate production file-static state.
set(APPLICATION_TEST ${CMAKE_CURRENT_SOURCE_DIR})
file(GLOB APPLICATION_DIRS ${APPLICATION}/*)

add_library(application_test_support STATIC)
cod_add_cmock_runtime(
    TARGET application_test_support
    SOURCES application_cmock_order.c
    INCLUDES
        ${APPLICATION_TEST}
        ${APPLICATION_TEST}/contracts
        ${APPLICATION_TEST}/mocks
        ${APPLICATION_DIRS}
        ${DEVICE_ALL_DIRS}
        ${UTIL_DIRS}
        ${IMPL_COMMON}
        ${IMPL_COMMON}/../bsp/stm32h7/adc
        ${IMPL_COMMON}/../bsp/stm32h7/gpio
        ${IMPL_COMMON}/../bsp/stm32h7/iic
        ${PLATFORM}/rtos/task
        ${PLATFORM}/bsp/adc
        ${PLATFORM}/bsp/gpio
        ${PLATFORM}/bsp/iic
        ${PLATFORM}/bsp/can
        ${PLATFORM}/bsp/dma_buf
        ${PLATFORM}/bsp/dwt
        ${PLATFORM}/bsp/flash
        ${PLATFORM}/bsp/pwm
        ${PLATFORM}/bsp/spi
        ${PLATFORM}/bsp/uart
    DEFINITIONS
    OPTIONS "-iquote${APPLICATION_TEST}/contracts")

function(add_application_test target production_source mock_source)
    add_executable(${target}
        suites/${target}.c
        ${production_source}
        mocks/${mock_source}
    )
    target_link_libraries(${target} PRIVATE application_test_support m)

    cod_add_test(TARGET ${target} CASES ${ARGN} LABELS application unit cmock)
endfunction()

add_application_test(test_app_tasks
    ${APPLICATION}/tasks/app_tasks.c
    mock_tasks_deps.c
    indicator_failure_short_circuits
    health_failure_short_circuits
    imu_failure_short_circuits
    scheduler_failure_after_ordered_creation
    scheduler_true_defensive_return
    chassis_failure_is_not_fatal)

add_application_test(test_app_telemetry
    ${APPLICATION}/telemetry/app_telemetry.c
    mock_telemetry_deps.c
    step_before_init_is_noop
    init_rejects_missing_uart
    fifth_call_emits_golden_justfloat_frame
    null_rates_encode_zero
    nonfinite_channels_are_replaced
    in_flight_skips_until_completion
    inline_completion_does_not_stick
    send_failure_self_clears_and_retries
    reinit_resets_busy_divider_and_skipped)

add_application_test(test_app_indicator
    ${APPLICATION}/indicator/app_indicator.c
    mock_indicator_deps.c
    start_task_forwards_parameters_and_result
    invalid_heartbeat_idempotent_and_priority
    fault_zero_clears
    heartbeat_init_watchdog_frames_tick_and_show
    led_init_failure_is_nonfatal_and_dark
    device_condition_builds_blue_five_flash_pattern
    fault_code_clamps_to_nine_red_flashes
    steady_condition_does_not_restart_sequence
    output_is_narrowed_to_pixel_bytes
    buzzer_ticked_once_per_loop_iteration
    null_buzzer_leaves_led_working
    setfault_sounds_alert_once_with_divisible_frames)

add_application_test(test_app_health
    ${APPLICATION}/health/app_health.c
    mock_health_deps.c
    start_task_forwards_parameters_and_result
    start_task_propagates_failure
    report_counts_and_logs_each_node
    report_states_timing_and_calibration
    healthy_level_and_twenty_ms_period
    failure_persistence_logs_only_first_edge
    recovery_logs_edge_and_clears_level
    null_failed_name_uses_safe_failure_path)

add_application_test(test_app_chassis
    ${APPLICATION}/chassis/app_chassis.c
    mock_chassis_deps.c
    start_task_creates_two_nodes_and_the_task
    transmit_node_starts_last
    missing_timebase_creates_no_nodes
    refused_transmit_node_does_not_attach_motors
    refused_receive_node_stops_bring_up
    a_node_that_cannot_start_fails_bring_up
    feedback_routes_to_the_motor_owning_the_identifier
    unknown_identifier_is_dropped
    non_consecutive_feedback_ids_are_refused
    online_is_false_before_bring_up
    start_task_propagates_task_creation_failure)

add_application_test(test_app_imu
    ${APPLICATION}/imu/app_imu.c
    mock_imu_deps.c
    stationary_learning_requires_explicit_confirmation
    stationary_learning_stops_and_preserves_slow_rotation
    stationary_learning_rejects_motion_and_recovers
    stationary_learning_rejects_temperature_and_time_gaps
    stationary_learning_requires_calibration_and_finite_samples
    start_task_forwards_parameters
    calibration_waits_for_stability_and_keeps_heater_running
    unstable_calibration_does_not_persist_bias
    temperature_interruption_retries_before_saving
    warmup_timeout_does_not_calibrate_or_save
    failed_reads_cannot_satisfy_temperature_stability
    accessors_before_ready_are_safe
    all_bmi_failure_statuses_do_not_create_task_and_raise_fault
    ahrs_failure_does_not_create_task_and_raises_fault
    accessors_safe_after_failed_start_task
    success_config_warnings_sample_overrun_and_accessors
    initial_read_failure_skips_alignment_but_runs
    ninety_nine_failures_do_not_raise_fault
    hundred_failures_report_once_and_recovery_clears
    persistent_failure_after_threshold_faults_only_once
    null_heater_pwm_leaves_attitude_running_and_commands_nothing
    accel_vibration_is_attenuated_before_the_filter
    heater_duty_rises_below_setpoint_and_is_floored_above_it
    heater_output_never_exceeds_configured_cap
    heater_out_of_range_temp_commands_nothing
    heater_steps_at_refresh_rate_not_every_loop_iteration)
# UTIL_PID_Init/Step run for real here (app_imu.c includes util_pid.h directly,
# not through imu_deps.h), so the tests exercise actual PID math on the duty
# output rather than a mocked stand-in. util_lpf and util_fast_math are pulled
# in because util_pid.c calls into both for its derivative/output filters.
target_sources(test_app_imu PRIVATE
    ${UTILS}/util_pid/util_pid.c
    ${UTILS}/util_lpf/util_lpf.c
    ${UTILS}/util_fast_math/util_fast_math.c)

add_application_test(test_board_stm32h7
    ${APPLICATION}/board/board_stm32h7.c
    mock_board_deps.c
    accessors_are_null_before_first_init
    eight_devices_initialize_in_strict_table_order
    context_failure_0
    platform_failure_0
    context_failure_1
    platform_failure_1
    context_failure_2
    platform_failure_2
    context_failure_3
    platform_failure_3
    context_failure_4
    platform_failure_4
    context_failure_5
    platform_failure_5
    context_failure_6
    platform_failure_6
    context_failure_7
    platform_failure_7
    can_rejects_invalid_config_without_backend_calls
    can_range_forwarding_boundaries_and_failure
    can1_and_can2_forward_handle_and_ids
    can_null_context_short_circuits_before_ops_and_create
    can_create_failure_is_returned)
target_sources(test_board_stm32h7 PRIVATE host/host_vendor.c)
target_include_directories(test_board_stm32h7 BEFORE PRIVATE ${APPLICATION_TEST}/host)

# Compile the same board with one appended declaration to exercise the extension workflow.
add_executable(test_board_extension
    suites/test_board_stm32h7.c
    ${APPLICATION}/board/board_stm32h7.c
    mocks/mock_board_deps.c
    host/host_vendor.c)
target_link_libraries(test_board_extension PRIVATE application_test_support m)
target_include_directories(test_board_extension BEFORE PRIVATE ${APPLICATION_TEST}/host)
target_compile_definitions(test_board_extension PRIVATE
    BOARD_TEST_EXTENSION
    BOARD_PERIPHERALS_FILE="board_peripherals_extra.def")
cod_add_test(TARGET test_board_extension CASES
    extra_declaration_creates_accessor_and_initializes
    extra_declaration_reports_failure
    LABELS application unit cmock)

add_executable(test_board_all_peripherals
    suites/test_board_all_peripherals.c
    ${APPLICATION}/board/board_stm32h7.c
    mocks/mock_board_deps.c
    host/host_vendor.c)
target_link_libraries(test_board_all_peripherals PRIVATE application_test_support m)
target_include_directories(test_board_all_peripherals BEFORE PRIVATE ${APPLICATION_TEST}/host)
target_compile_definitions(test_board_all_peripherals PRIVATE
    BOARD_PERIPHERALS_FILE="board_peripherals_all.def")
cod_add_test(TARGET test_board_all_peripherals CASES
    accessors_before_init
    ordered_binding_and_idempotence
    context_failure_0 platform_failure_0
    context_failure_1 platform_failure_1
    context_failure_2 platform_failure_2
    context_failure_3 platform_failure_3
    context_failure_4 platform_failure_4
    LABELS application unit cmock)

