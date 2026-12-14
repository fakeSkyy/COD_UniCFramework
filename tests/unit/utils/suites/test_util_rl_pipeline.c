#include "unity.h"
#include "util_rl_pipeline.h"

void setUp(void) {}
void tearDown(void) {}

static uint8_t             x, y, sum;
static UTIL_ModelInput_s   inputs[]  = {{&x, 1}, {&y, 1}};
static UTIL_ModelOutput_s  outputs[] = {{&sum, 1}};
static UTIL_RL_Pipeline_s* stop_during_encode;
static unsigned            runs;
static UTIL_ModelStatus_e  init(void) { return UTIL_MODEL_OK; }
static UTIL_ModelStatus_e add(const UTIL_ModelInput_s* in, size_t ni, const UTIL_ModelOutput_s* out,
                              size_t no)
{
    TEST_ASSERT_TRUE(ni == 2 && no == 1);
    ++runs;
    *(uint8_t*) out->data = *(const uint8_t*) in[0].data + *(const uint8_t*) in[1].data;
    return UTIL_MODEL_OK;
}
static bool encode(const void* sample, const void* history)
{
    x = *(const uint8_t*) sample;
    y = *(const uint8_t*) history;
    if (stop_during_encode)
    {
        UTIL_RL_EmergencyStop(stop_during_encode);
    }
    return true;
}
static bool decode(void* action)
{
    *(uint8_t*) action = sum;
    return true;
}
static bool twice(void* action)
{
    *(uint8_t*) action = 2 * sum;
    return true;
}
static void start_at_three(void* history) { *(uint8_t*) history = 3; }

static void test_pipeline(void)
{
    const size_t           sizes[] = {1, 1};
    const UTIL_ModelInfo_s info    = {
           .input_count = 2, .output_count = 1, .input_bytes = sizes, .output_bytes = sizes};
    const UTIL_Model_s    model           = {.init = init, .run = add, .info = &info};
    const UTIL_RL_Codec_s codec           = {inputs, 2, outputs, 1, 1, encode, decode, NULL};
    UTIL_RL_Codec_s       alternate_codec = codec;
    alternate_codec.decode                = twice;
    alternate_codec.reset_history         = start_at_three;
    const UTIL_RL_Policy_s first = {&model, &codec}, second = {&model, &alternate_codec};
    uint8_t                history = 99, scratch, sample = 2;
    UTIL_RL_Pipeline_s     p = {
            .active = &first, .history = &history, .scratch = &scratch, .action_bytes = sizeof history};
    UTIL_RL_Init(&p);
    UTIL_RL_SetRunning(&p, true);
    TEST_ASSERT_TRUE(UTIL_RL_Step(&p, &sample) && history == 2);
    TEST_ASSERT_TRUE(UTIL_RL_Step(&p, &sample) && history == 4);
    UTIL_RL_Codec_s mismatch            = codec;
    mismatch.input_count                = 1;
    const UTIL_RL_Policy_s incompatible = {&model, &mismatch};
    TEST_ASSERT_TRUE(!UTIL_RL_RequestPolicy(&p, &incompatible) &&
                     UTIL_RL_ActivePolicy(&p) == &first);
    TEST_ASSERT_FALSE(UTIL_RL_RequestPolicy(&p, NULL));
    mismatch.input_count                 = 2;
    const UTIL_ModelInput_s bad_inputs[] = {{&x, 1}, {&y, 2}};
    mismatch.inputs                      = bad_inputs;
    TEST_ASSERT_FALSE(UTIL_RL_RequestPolicy(&p, &incompatible));
    mismatch.inputs                     = inputs;
    const UTIL_ModelOutput_s bad_output = {&sum, 2};
    mismatch.outputs                    = &bad_output;
    TEST_ASSERT_FALSE(UTIL_RL_RequestPolicy(&p, &incompatible));
    TEST_ASSERT_EQUAL_PTR(&first, UTIL_RL_ActivePolicy(&p));
    TEST_ASSERT_TRUE(UTIL_RL_RequestPolicy(&p, &second) && UTIL_RL_ActivePolicy(&p) == &first);
    TEST_ASSERT_TRUE(UTIL_RL_Step(&p, &sample) && history == 10 &&
                     UTIL_RL_ActivePolicy(&p) == &second);
    TEST_ASSERT_TRUE(UTIL_RL_Step(&p, &sample) && history == 24);
    TEST_ASSERT_TRUE(UTIL_RL_RequestPolicy(&p, &first));
    stop_during_encode = &p;
    TEST_ASSERT_TRUE(!UTIL_RL_Step(&p, &sample) && history == 0 && runs == 4);
    TEST_ASSERT_TRUE(UTIL_RL_ActivePolicy(&p) == &second && !UTIL_RL_RequestPolicy(&p, &first));
    TEST_ASSERT_TRUE(!UTIL_RL_Step(&p, &sample) && UTIL_RL_ResetEmergency(&p));
    stop_during_encode = NULL;
    UTIL_RL_Init(&p);
    UTIL_RL_SetRunning(&p, true);
    TEST_ASSERT_TRUE(UTIL_RL_Step(&p, &sample) && history == 10);
    UTIL_RL_SetRunning(&p, false);
    TEST_ASSERT_TRUE(history == 0 && !UTIL_RL_Step(&p, &sample));
}

static UTIL_RL_Pipeline_s* running;
static unsigned            publications;
static unsigned            revocations;
static unsigned            initializations;
static bool                locked;

static void enter(void)
{
    TEST_ASSERT_FALSE(locked);
    locked = true;
}

static void leave(void)
{
    TEST_ASSERT_TRUE(locked);
    locked = false;
}

static void publish(const void* action)
{
    TEST_ASSERT_TRUE(locked);
    if (action == NULL)
    {
        ++revocations;
    }
    else
    {
        ++publications;
    }
}

static UTIL_ModelStatus_e init_next(void)
{
    ++initializations;
    return UTIL_MODEL_OK;
}

static UTIL_ModelStatus_e init_error(void) { return UTIL_MODEL_INIT_FAILED; }

static UTIL_ModelStatus_e stop_in_run(const UTIL_ModelInput_s* in, size_t ni,
                                      const UTIL_ModelOutput_s* out, size_t no)
{
    TEST_ASSERT_FALSE(locked);
    UTIL_RL_EmergencyStop(running);
    return add(in, ni, out, no);
}

static void test_model_switch_and_emergency_during_inference(void)
{
    const size_t           sizes[] = {1, 1};
    const UTIL_ModelInfo_s info    = {
           .input_count = 2, .output_count = 1, .input_bytes = sizes, .output_bytes = sizes};
    const UTIL_Model_s     first_model = {.init = init, .run = add, .info = &info};
    const UTIL_Model_s     next_model  = {.init = init_next, .run = add, .info = &info};
    const UTIL_Model_s     late_model  = {.init = init, .run = stop_in_run, .info = &info};
    const UTIL_Model_s     bad_model   = {.init = init_error, .run = add, .info = &info};
    const UTIL_RL_Codec_s  codec       = {inputs, 2, outputs, 1, 1, encode, decode, NULL};
    const UTIL_RL_Policy_s first       = {&first_model, &codec};
    const UTIL_RL_Policy_s next        = {&next_model, &codec};
    const UTIL_RL_Policy_s late        = {&late_model, &codec};
    const UTIL_RL_Policy_s bad         = {&bad_model, &codec};
    uint8_t                history, scratch, sample = 3;
    UTIL_RL_Pipeline_s     p = {
            .active       = &first,
            .history      = &history,
            .scratch      = &scratch,
            .action_bytes = 1,
            .lock         = enter,
            .unlock       = leave,
            .publish      = publish,
    };
    running = &p;
    UTIL_RL_Init(&p);
    UTIL_RL_SetRunning(&p, true);
    TEST_ASSERT_TRUE(UTIL_RL_Step(&p, &sample));
    TEST_ASSERT_TRUE(UTIL_RL_RequestPolicy(&p, &next));
    TEST_ASSERT_TRUE(UTIL_RL_Step(&p, &sample));
    TEST_ASSERT_EQUAL_UINT(1, initializations);
    TEST_ASSERT_EQUAL_UINT(3, history);
    TEST_ASSERT_EQUAL_PTR(&next, UTIL_RL_ActivePolicy(&p));

    TEST_ASSERT_TRUE(UTIL_RL_RequestPolicy(&p, &late));
    TEST_ASSERT_FALSE(UTIL_RL_Step(&p, &sample));
    TEST_ASSERT_EQUAL_UINT(0, history);
    TEST_ASSERT_EQUAL_UINT(2, publications);
    TEST_ASSERT_EQUAL_UINT(1, revocations);
    TEST_ASSERT_EQUAL_PTR(&next, UTIL_RL_ActivePolicy(&p));
    TEST_ASSERT_EQUAL(UTIL_RL_EMERGENCY, UTIL_RL_State(&p));
    UTIL_RL_EmergencyStop(&p);
    TEST_ASSERT_EQUAL_UINT(1, UTIL_RL_Generation(&p));
    TEST_ASSERT_FALSE(UTIL_RL_Step(&p, &sample));
    TEST_ASSERT_TRUE(UTIL_RL_ResetEmergency(&p));
    TEST_ASSERT_TRUE(UTIL_RL_RequestPolicy(&p, &bad));
    UTIL_RL_Init(&p);
    TEST_ASSERT_EQUAL(UTIL_RL_EMERGENCY, UTIL_RL_State(&p));
    TEST_ASSERT_EQUAL_UINT(2, revocations);
    TEST_ASSERT_FALSE(locked);
    running = NULL;
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_pipeline);
    RUN_TEST(test_model_switch_and_emergency_during_inference);
    return UNITY_END();
}
