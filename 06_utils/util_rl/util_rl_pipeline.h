#ifndef UTIL_RL_PIPELINE_H
#define UTIL_RL_PIPELINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @brief A model owns its tensor metadata and runtime. Serialize calls per model. */
typedef enum
{
    UTIL_MODEL_OK = 0,
    UTIL_MODEL_NOT_INITIALIZED,
    UTIL_MODEL_INVALID_BUFFERS,
    UTIL_MODEL_INIT_FAILED,
    UTIL_MODEL_RUNTIME_ERROR
} UTIL_ModelStatus_e;

typedef struct
{
    const char*   name;
    size_t        input_count;
    size_t        output_count;
    const size_t* input_bytes;
    const size_t* output_bytes;
    size_t        external_buffer_alignment;
} UTIL_ModelInfo_s;

typedef struct
{
    const void* data;
    size_t      bytes;
} UTIL_ModelInput_s;

typedef struct
{
    void*  data;
    size_t bytes;
} UTIL_ModelOutput_s;

typedef struct
{
    UTIL_ModelStatus_e (*init)(void);
    UTIL_ModelStatus_e (*run)(const UTIL_ModelInput_s*, size_t, const UTIL_ModelOutput_s*, size_t);
    const UTIL_ModelInfo_s* info;
    UTIL_ModelStatus_e (*deinit)(void); /* Optional. Call only when unused. */
} UTIL_Model_s;

typedef enum
{
    UTIL_RL_INIT,
    UTIL_RL_STOP,
    UTIL_RL_RUNNING,
    UTIL_RL_EMERGENCY
} UTIL_RL_State_e;

/* Tensor buffers belong to one synchronous inference owner. The codec can be
 * shared by policies with identical input, output and action conventions. */
typedef struct
{
    const UTIL_ModelInput_s*  inputs;
    size_t                    input_count;
    const UTIL_ModelOutput_s* outputs;
    size_t                    output_count;
    size_t                    action_bytes;
    bool (*encode)(const void* observation, const void* previous_action);
    bool (*decode)(void* action);
    void (*reset_history)(void* previous_action); /* Optional; defaults to zero. */
} UTIL_RL_Codec_s;

typedef struct
{
    const UTIL_Model_s*    model;
    const UTIL_RL_Codec_s* codec;
} UTIL_RL_Policy_s;

/** @brief Zero-initialize the pipeline before configuring it.
 * Keep descriptors and buffers alive for the lifetime of this pipeline.
 * Initialize active to the default policy. requested is the pending switch.
 * history and scratch are disjoint, aligned buffers of action_bytes.
 * One inference owner calls Init/Step. Supply paired locks for concurrent
 * control calls. publish runs under that lock; NULL action revokes output. */
typedef struct
{
    const UTIL_RL_Policy_s *active, *requested;
    void *                  history, *scratch;
    size_t                  action_bytes;
    void (*lock)(void);
    void (*unlock)(void);
    void (*publish)(const void* action);
    UTIL_RL_State_e state;
    uint32_t        generation;
    bool            has_history;
} UTIL_RL_Pipeline_s;

/** @brief Initialize the selected model. Success enters STOP, failure enters EMERGENCY. */
void UTIL_RL_Init(UTIL_RL_Pipeline_s* p);
void UTIL_RL_SetRunning(UTIL_RL_Pipeline_s* p, bool running);
/** @brief Queue a compatible policy for the next initialization or running step. */
bool UTIL_RL_RequestPolicy(UTIL_RL_Pipeline_s* p, const UTIL_RL_Policy_s* policy);
/** @brief Consume one observation synchronously. True only if a new action was committed. */
bool                    UTIL_RL_Step(UTIL_RL_Pipeline_s* p, const void* observation);
const UTIL_RL_Policy_s* UTIL_RL_ActivePolicy(UTIL_RL_Pipeline_s* p);
/** @brief Revoke actions and reject observations until reset. A synchronous run may
 * finish, but its result cannot be published after cancellation. */
void            UTIL_RL_EmergencyStop(UTIL_RL_Pipeline_s* p);
bool            UTIL_RL_ResetEmergency(UTIL_RL_Pipeline_s* p);
UTIL_RL_State_e UTIL_RL_State(UTIL_RL_Pipeline_s* p);
uint32_t        UTIL_RL_Generation(UTIL_RL_Pipeline_s* p);
#endif
