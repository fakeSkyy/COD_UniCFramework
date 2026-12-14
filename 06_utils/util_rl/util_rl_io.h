#ifndef UTIL_RL_IO_H
#define UTIL_RL_IO_H

#include "util_rl_pipeline.h"

typedef struct
{
    const float* values;
    size_t       count;
} UTIL_RL_Signal_s;
typedef struct
{
    const UTIL_RL_Signal_s* signals;
    size_t                  count;
} UTIL_RL_Observation_s;

enum
{
    UTIL_RL_PREVIOUS_ACTION = -1,
    UTIL_RL_ZEROS           = -2
};

/* Fields are concatenated in order. Offset and direction are optional arrays
 * of field.count elements. Apply (value-offset)*direction, clip, then scale. */
typedef struct
{
    int          source;
    size_t       count;
    float        scale;
    bool         clip;
    float        minimum, maximum;
    const float *offset, *direction;
} UTIL_RL_Field_s;

typedef struct
{
    size_t source;
    float  scale, offset;
} UTIL_RL_ActionChannel_s;

bool UTIL_RL_BuildObservation(float* dst, size_t size, const UTIL_RL_Observation_s* sample,
                              UTIL_RL_Signal_s previous, const UTIL_RL_Field_s* fields,
                              size_t count);
bool UTIL_RL_DecodeActions(float* dst, size_t size, UTIL_RL_Signal_s output,
                           const UTIL_RL_ActionChannel_s* channels);

#endif
