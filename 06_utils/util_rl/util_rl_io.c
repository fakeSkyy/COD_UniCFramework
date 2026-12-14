#include "util_rl_io.h"
#include <math.h>

bool UTIL_RL_BuildObservation(float* dst, size_t size, const UTIL_RL_Observation_s* sample,
                              UTIL_RL_Signal_s previous, const UTIL_RL_Field_s* fields,
                              size_t count)
{
    if (!dst || !size || !sample || !fields)
    {
        return false;
    }
    size_t pos = 0;
    for (size_t i = 0; i < count; ++i)
    {
        const UTIL_RL_Field_s* field  = &fields[i];
        UTIL_RL_Signal_s       signal = {0};
        if (field->source == UTIL_RL_PREVIOUS_ACTION)
        {
            signal = previous;
        }
        else if (field->source != UTIL_RL_ZEROS)
        {
            if (field->source < 0 || (size_t) field->source >= sample->count || !sample->signals)
            {
                return false;
            }
            signal = sample->signals[field->source];
        }
        if (!field->count || field->count > size - pos ||
            (field->source != UTIL_RL_ZEROS && (!signal.values || signal.count < field->count)) ||
            (field->clip && !(field->minimum <= field->maximum)))
        {
            return false;
        }
        for (size_t j = 0; j < field->count; ++j)
        {
            float v = signal.values ? signal.values[j] : 0.0f;
            if (field->offset)
            {
                v -= field->offset[j];
            }
            if (field->direction)
            {
                v *= field->direction[j];
            }
            if (field->clip)
            {
                v = fminf(field->maximum, fmaxf(field->minimum, v));
            }
            dst[pos++] = v * field->scale;
        }
    }
    return pos == size;
}

bool UTIL_RL_DecodeActions(float* dst, size_t size, UTIL_RL_Signal_s output,
                           const UTIL_RL_ActionChannel_s* channels)
{
    if (!dst || !size || !output.values || (!channels && size != output.count))
    {
        return false;
    }
    for (size_t i = 0; i < size; ++i)
    {
        size_t source = channels ? channels[i].source : i;
        if (source >= output.count)
        {
            return false;
        }
        float v = output.values[source];
        if (channels)
        {
            v = v * channels[i].scale + channels[i].offset;
        }
        if (!isfinite(v))
        {
            return false;
        }
        dst[i] = v;
    }
    return true;
}
