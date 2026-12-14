#include "unity.h"
#include "util_rl_io.h"

void setUp(void) {}
void tearDown(void) {}
#include <math.h>

static const UTIL_RL_Field_s fields[] = {
    {.source = 0, .count = 1, .scale = 2},
    {.source = UTIL_RL_PREVIOUS_ACTION, .count = 2, .scale = 1},
};
static const UTIL_RL_ActionChannel_s channels[] = {{1, -1, 2}, {0, 1, 0}};
static _Alignas(32) float observation[3];
static _Alignas(32) float raw_action[2];
static const UTIL_ModelInput_s  input  = {observation, sizeof observation};
static const UTIL_ModelOutput_s output = {raw_action, sizeof raw_action};

static bool encode(const void* sample, const void* previous)
{
    return UTIL_RL_BuildObservation(observation, 3, sample, (UTIL_RL_Signal_s) {previous, 2},
                                    fields, sizeof fields / sizeof fields[0]);
}

static bool decode(void* action)
{
    return UTIL_RL_DecodeActions(action, 2, (UTIL_RL_Signal_s) {raw_action, 2}, channels);
}

static const UTIL_RL_Codec_s io = {
    .inputs       = &input,
    .input_count  = 1,
    .outputs      = &output,
    .output_count = 1,
    .action_bytes = 2 * sizeof(float),
    .encode       = encode,
    .decode       = decode,
};

static UTIL_ModelStatus_e init(void) { return UTIL_MODEL_OK; }
static UTIL_ModelStatus_e run(const UTIL_ModelInput_s* inputs, size_t ni,
                              const UTIL_ModelOutput_s* outputs, size_t no)
{
    TEST_ASSERT_TRUE(ni == 1 && no == 1);
    const float* obs = inputs[0].data;
    float*       raw = outputs[0].data;
    raw[0]           = obs[0] + obs[1];
    raw[1]           = obs[2];
    return UTIL_MODEL_OK;
}

static void test_io(void)
{
    const size_t input_bytes[] = {3 * sizeof(float)}, output_bytes[] = {2 * sizeof(float)};
    const UTIL_ModelInfo_s info   = {.input_count  = 1,
                                     .output_count = 1,
                                     .input_bytes  = input_bytes,
                                     .output_bytes = output_bytes};
    const UTIL_Model_s     model  = {.init = init, .run = run, .info = &info};
    const UTIL_RL_Policy_s def    = {&model, &io};
    float                  sample = 3, history[2], scratch[2];
    UTIL_RL_Signal_s       signal = {&sample, 1};
    UTIL_RL_Observation_s  obs    = {&signal, 1};
    UTIL_RL_Pipeline_s     p      = {
                 .active = &def, .history = history, .scratch = scratch, .action_bytes = sizeof history};
    UTIL_RL_Init(&p);
    UTIL_RL_SetRunning(&p, true);
    TEST_ASSERT_TRUE(UTIL_RL_Step(&p, &obs) && history[0] == 2 && history[1] == 6);
    TEST_ASSERT_TRUE(UTIL_RL_Step(&p, &obs) && history[0] == -4 && history[1] == 8);
    signal.count = 0;
    TEST_ASSERT_TRUE(!UTIL_RL_Step(&p, &obs) && UTIL_RL_State(&p) == UTIL_RL_EMERGENCY);
    TEST_ASSERT_TRUE(history[0] == 0 && history[1] == 0);
    float invalid[] = {1, NAN};
    TEST_ASSERT_TRUE(!UTIL_RL_DecodeActions(scratch, 2, (UTIL_RL_Signal_s) {invalid, 2}, NULL));
}

static void test_field_mapping_and_bounds(void)
{
    float                       dst[3];
    const float                 values[]     = {6.0f, -5.0f};
    const float                 offsets[]    = {5.0f, 0.0f};
    const float                 directions[] = {-1.0f, 1.0f};
    const UTIL_RL_Signal_s      signal       = {values, 2};
    const UTIL_RL_Observation_s obs          = {&signal, 1};
    UTIL_RL_Field_s             map[]        = {
        {.source    = 0,
                            .count     = 2,
                            .scale     = 3.0f,
                            .clip      = true,
                            .minimum   = -2.0f,
                            .maximum   = 2.0f,
                            .offset    = offsets,
                            .direction = directions},
        {.source = UTIL_RL_ZEROS, .count = 1, .scale = 1.0f},
    };
    TEST_ASSERT_TRUE(UTIL_RL_BuildObservation(dst, 3, &obs, signal, map, 2));
    TEST_ASSERT_EQUAL_FLOAT(-3.0f, dst[0]);
    TEST_ASSERT_EQUAL_FLOAT(-6.0f, dst[1]);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, dst[2]);
    TEST_ASSERT_FALSE(UTIL_RL_BuildObservation(NULL, 3, &obs, signal, map, 2));
    TEST_ASSERT_FALSE(UTIL_RL_BuildObservation(dst, 1, &obs, signal, map, 2));
    map[0].minimum = 3.0f;
    TEST_ASSERT_FALSE(UTIL_RL_BuildObservation(dst, 3, &obs, signal, map, 2));
    map[0].source = 1;
    TEST_ASSERT_FALSE(UTIL_RL_BuildObservation(dst, 3, &obs, signal, map, 2));
    const UTIL_RL_ActionChannel_s invalid = {.source = 2, .scale = 1.0f};
    TEST_ASSERT_FALSE(UTIL_RL_DecodeActions(dst, 1, signal, &invalid));
    TEST_ASSERT_FALSE(UTIL_RL_DecodeActions(dst, 1, signal, NULL));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_io);
    RUN_TEST(test_field_mapping_and_bounds);
    return UNITY_END();
}
