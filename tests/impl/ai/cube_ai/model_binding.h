#pragma once

#include "util_rl_pipeline.h"

#define MODEL_DESCRIPTOR test_model
#define MODEL_MODEL_NAME "test_model"
#define MODEL_IN_NUM 2
#define MODEL_OUT_NUM 2
#define MODEL_IN_SIZE_BYTES {4, 4}
#define MODEL_OUT_SIZE_BYTES {4, 4}
#define MODEL_ACTIVATIONS_ALIGNMENT 16
#define MODEL_DATA_ACTIVATIONS_COUNT 2
#define MODEL_DATA_ACTIVATIONS_SIZES {4, 4}
#define MODEL_DATA_ACTIVATIONS_SIZE 8
#define AI_ERROR_NONE 0
#define AI_HANDLE_NULL NULL
#define AI_HANDLE_PTR(ptr) ((void*) (ptr))

typedef uint16_t ai_u16;
typedef void*    ai_handle;
typedef struct
{
    int type;
} ai_error;
typedef struct
{
    ai_handle data;
} ai_buffer;

extern const UTIL_Model_s test_model;
ai_handle                 model_destroy(ai_handle handle);
ai_error model_create_and_init(ai_handle* handle, const ai_handle* pools, const ai_handle* weights);
ai_buffer* model_inputs_get(ai_handle handle, ai_u16* count);
ai_buffer* model_outputs_get(ai_handle handle, ai_u16* count);
int        model_run(ai_handle handle, ai_buffer* inputs, ai_buffer* outputs);
