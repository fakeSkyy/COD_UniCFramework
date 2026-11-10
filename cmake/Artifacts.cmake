# Each artifact has its own file dependency so deleting one does not force a
# firmware relink or leave it missing on an otherwise up-to-date build.
foreach(_format IN ITEMS hex bin)
    set(_output "${CMAKE_CURRENT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.${_format}")
    if(_format STREQUAL "hex")
        set(_objcopy_args -O ihex)
    else()
        set(_objcopy_args -O binary -S)
    endif()
    add_custom_command(
        OUTPUT "${_output}"
        COMMAND "${CMAKE_OBJCOPY}" ${_objcopy_args}
                "$<TARGET_FILE:${CMAKE_PROJECT_NAME}>" "${_output}"
        DEPENDS ${CMAKE_PROJECT_NAME}
        COMMENT "Generating .${_format}"
        VERBATIM
    )
    list(APPEND _firmware_artifacts "${_output}")
endforeach()
add_custom_target(firmware-artifacts ALL DEPENDS ${_firmware_artifacts})

add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND "${CMAKE_SIZE}" "$<TARGET_FILE:${CMAKE_PROJECT_NAME}>"
    COMMENT "Reporting firmware size"
    VERBATIM
)
