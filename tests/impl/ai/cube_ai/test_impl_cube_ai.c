#include "model_binding.h"
#include "unity.h"

#include <string.h>

static ai_buffer inputs[2], outputs[2];
static unsigned  creates;
static bool      fail_init, fail_run, wrong_count;

ai_handle model_destroy(ai_handle handle)
{
    TEST_ASSERT_EQUAL_PTR(inputs, handle);
    return NULL;
}

ai_error model_create_and_init(ai_handle* handle, const ai_handle* pools, const ai_handle* weights)
{
    ++creates;
    TEST_ASSERT_NULL(weights);
    TEST_ASSERT_EQUAL_UINT(0, (uintptr_t) pools[0] % 16u);
    TEST_ASSERT_EQUAL_UINT(16, (uintptr_t) pools[1] - (uintptr_t) pools[0]);
    inputs[0].data  = pools[0];
    outputs[0].data = pools[1];
    *handle         = inputs;
    return (ai_error) {.type = fail_init};
}

ai_buffer* model_inputs_get(ai_handle handle, ai_u16* count)
{
    TEST_ASSERT_EQUAL_PTR(inputs, handle);
    *count = wrong_count ? 1u : 2u;
    return inputs;
}

ai_buffer* model_outputs_get(ai_handle handle, ai_u16* count)
{
    TEST_ASSERT_EQUAL_PTR(inputs, handle);
    *count = 2u;
    return outputs;
}

int model_run(ai_handle handle, ai_buffer* in, ai_buffer* out)
{
    TEST_ASSERT_EQUAL_PTR(inputs, handle);
    TEST_ASSERT_EQUAL_PTR(inputs[0].data, in[0].data);
    TEST_ASSERT_EQUAL_PTR(outputs[0].data, out[0].data);
    memcpy(out[0].data, in[1].data, 4);
    memcpy(out[1].data, in[0].data, 4);
    return fail_run ? 0 : 1;
}

void setUp(void)
{
    creates   = 0;
    fail_init = fail_run = wrong_count = false;
}
void tearDown(void) { TEST_ASSERT_EQUAL(UTIL_MODEL_OK, test_model.deinit()); }

static void test_init_retry(void)
{
    TEST_ASSERT_EQUAL_STRING("test_model", test_model.info->name);
    fail_init = true;
    TEST_ASSERT_EQUAL(UTIL_MODEL_INIT_FAILED, test_model.init());
    fail_init   = false;
    wrong_count = true;
    TEST_ASSERT_EQUAL(UTIL_MODEL_INIT_FAILED, test_model.init());
    wrong_count = false;
    TEST_ASSERT_EQUAL(UTIL_MODEL_OK, test_model.init());
    TEST_ASSERT_EQUAL(UTIL_MODEL_OK, test_model.init());
    TEST_ASSERT_EQUAL_UINT(3u, creates);
}

static void test_mixed_buffers(void)
{
    _Alignas(16) uint8_t a[8]  = {1};
    _Alignas(16) uint8_t b[8]  = {2};
    _Alignas(16) uint8_t x[8]  = {0};
    _Alignas(16) uint8_t y[8]  = {0};
    UTIL_ModelInput_s    in[]  = {{a, 4}, {b, 4}};
    UTIL_ModelOutput_s   out[] = {{x, 4}, {y, 4}};
    TEST_ASSERT_EQUAL(UTIL_MODEL_NOT_INITIALIZED, test_model.run(in, 2, out, 2));
    TEST_ASSERT_EQUAL(UTIL_MODEL_OK, test_model.init());
    TEST_ASSERT_EQUAL(UTIL_MODEL_INVALID_BUFFERS, test_model.run(in, 1, out, 2));
    in[1].data = b + 1;
    TEST_ASSERT_EQUAL(UTIL_MODEL_INVALID_BUFFERS, test_model.run(in, 2, out, 2));
    in[1].data   = b;
    out[0].bytes = 3;
    TEST_ASSERT_EQUAL(UTIL_MODEL_INVALID_BUFFERS, test_model.run(in, 2, out, 2));
    out[0].bytes = 4;
    fail_run     = true;
    TEST_ASSERT_EQUAL(UTIL_MODEL_RUNTIME_ERROR, test_model.run(in, 2, out, 2));
    fail_run = false;
    TEST_ASSERT_EQUAL(UTIL_MODEL_OK, test_model.run(in, 2, out, 2));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(b, x, 4);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(a, y, 4);
    TEST_ASSERT_EQUAL(UTIL_MODEL_OK, test_model.deinit());
    TEST_ASSERT_EQUAL(UTIL_MODEL_NOT_INITIALIZED, test_model.run(in, 2, out, 2));
}
int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_init_retry);
    RUN_TEST(test_mixed_buffers);
    return UNITY_END();
}
