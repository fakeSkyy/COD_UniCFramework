# Optional Cube.AI legacy C backend. Keep generated code and the runtime outside UniC.
set(CUBE_AI_MODEL "" CACHE STRING "Generated model name(s), separated by semicolons")
set(CUBE_AI_MODEL_DIR "" CACHE PATH "Directory containing the generated legacy C model files")
set(CUBE_AI_RUNTIME_DIR "" CACHE PATH "ST AI runtime directory containing Inc and Lib")
set(CUBE_AI_RUNTIME_LIBRARY "NetworkRuntime1020_CM7_GCC.a" CACHE STRING "Archive under Lib")

function(cube_ai_add_model name directory)
    if(NOT name MATCHES "^[A-Za-z_][A-Za-z0-9_]*$")
        message(FATAL_ERROR "Invalid Cube.AI model name: ${name}")
    endif()
    set(runtime "${CUBE_AI_RUNTIME_DIR}/Lib/${CUBE_AI_RUNTIME_LIBRARY}")
    set(model "${directory}/${name}")
    foreach(path IN ITEMS "${runtime}" "${CUBE_AI_RUNTIME_DIR}/Inc/ai_platform.h"
            "${model}.h" "${model}.c" "${model}_data.h" "${model}_data.c")
        if(NOT EXISTS "${path}")
            message(FATAL_ERROR "Missing Cube.AI file: ${path}")
        endif()
    endforeach()

    set(backend "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../04_impl/ai/cube_ai")
    set(binding "${CMAKE_CURRENT_BINARY_DIR}/cube_ai/${name}")
    string(TOUPPER "${name}" model_upper)
    configure_file("${backend}/model_binding.h.in" "${binding}/model_binding.h" @ONLY)
    file(CONFIGURE OUTPUT "${binding}/include/${name}_model.h" CONTENT
"#pragma once
#include \"util_rl_pipeline.h\"
extern const UTIL_Model_s @name@_model;
" @ONLY)

    set(target "cube_ai_${name}")
    add_library(${target} STATIC "${backend}/impl_cube_ai.c" "${model}.c" "${model}_data.c")
    if(EXISTS "${model}_data_params.c")
        target_sources(${target} PRIVATE "${model}_data_params.c")
    endif()
    target_include_directories(${target}
        PRIVATE "${binding}" "${directory}" "${CUBE_AI_RUNTIME_DIR}/Inc"
        PUBLIC "${binding}/include" "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../06_utils/util_rl")
    target_link_libraries(${target} PRIVATE "${runtime}" m)
    target_link_libraries(${CMAKE_PROJECT_NAME} ${target})
endfunction()

foreach(model_name IN LISTS CUBE_AI_MODEL)
    cube_ai_add_model("${model_name}" "${CUBE_AI_MODEL_DIR}")
endforeach()
