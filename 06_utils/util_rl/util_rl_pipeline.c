#include "util_rl_pipeline.h"
#include <string.h>

static void lock(UTIL_RL_Pipeline_s* p)
{
    if (p->lock && p->unlock)
    {
        p->lock();
    }
}
static void unlock(UTIL_RL_Pipeline_s* p)
{
    if (p->lock && p->unlock)
    {
        p->unlock();
    }
}

static bool compatible(const UTIL_RL_Pipeline_s* p, const UTIL_RL_Policy_s* policy)
{
    if ((p->lock == NULL) != (p->unlock == NULL) || !policy || !policy->model ||
        !policy->model->init || !policy->model->run || !p->history || !p->scratch ||
        p->scratch == p->history || !p->action_bytes)
    {
        return false;
    }
    const UTIL_ModelInfo_s* info = policy->model->info;
    const UTIL_RL_Codec_s*  io   = policy->codec;
    if (!io || !info || !io->input_count || !io->output_count || !io->encode || !io->decode ||
        io->action_bytes != p->action_bytes || io->input_count != info->input_count ||
        io->output_count != info->output_count || !io->inputs || !io->outputs ||
        !info->input_bytes || !info->output_bytes)
    {
        return false;
    }
    for (size_t i = 0; i < io->input_count; ++i)
    {
        if (!io->inputs[i].data || io->inputs[i].bytes != info->input_bytes[i])
        {
            return false;
        }
    }
    for (size_t i = 0; i < io->output_count; ++i)
    {
        if (!io->outputs[i].data || io->outputs[i].bytes != info->output_bytes[i])
        {
            return false;
        }
    }
    return true;
}

static void invalidate_locked(UTIL_RL_Pipeline_s* p)
{
    ++p->generation;
    p->has_history = false;
    if (p->history)
    {
        memset(p->history, 0, p->action_bytes);
    }
    if (p->publish)
    {
        p->publish(NULL);
    }
}

static void emergency_locked(UTIL_RL_Pipeline_s* p)
{
    if (p->state == UTIL_RL_EMERGENCY)
    {
        return;
    }
    p->state     = UTIL_RL_EMERGENCY;
    p->requested = NULL;
    invalidate_locked(p);
}

void UTIL_RL_EmergencyStop(UTIL_RL_Pipeline_s* p)
{
    lock(p);
    emergency_locked(p);
    unlock(p);
}

bool UTIL_RL_ResetEmergency(UTIL_RL_Pipeline_s* p)
{
    lock(p);
    bool accepted = p->state == UTIL_RL_EMERGENCY;
    if (accepted)
    {
        p->state = UTIL_RL_INIT;
    }
    unlock(p);
    return accepted;
}

void UTIL_RL_Init(UTIL_RL_Pipeline_s* p)
{
    lock(p);
    const UTIL_RL_Policy_s* policy     = p->requested ? p->requested : p->active;
    uint32_t                generation = p->generation;
    bool                    initialize = p->state == UTIL_RL_INIT;
    unlock(p);
    if (!initialize)
    {
        return;
    }
    bool ok = compatible(p, policy) && policy->model->init() == UTIL_MODEL_OK;
    lock(p);
    if (p->state == UTIL_RL_INIT && p->generation == generation &&
        (!p->requested || p->requested == policy))
    {
        if (ok)
        {
            p->active    = policy;
            p->requested = NULL;
            p->state     = UTIL_RL_STOP;
        }
        else
        {
            emergency_locked(p);
        }
    }
    unlock(p);
}

void UTIL_RL_SetRunning(UTIL_RL_Pipeline_s* p, bool running)
{
    lock(p);
    if (running && p->state == UTIL_RL_STOP)
    {
        p->state = UTIL_RL_RUNNING;
    }
    if (!running && p->state == UTIL_RL_RUNNING)
    {
        p->state = UTIL_RL_STOP;
        invalidate_locked(p);
    }
    unlock(p);
}

bool UTIL_RL_RequestPolicy(UTIL_RL_Pipeline_s* p, const UTIL_RL_Policy_s* policy)
{
    if (!compatible(p, policy))
    {
        return false;
    }
    lock(p);
    bool accepted = p->state != UTIL_RL_EMERGENCY;
    if (accepted)
    {
        p->requested = policy;
    }
    unlock(p);
    return accepted;
}

static bool live(UTIL_RL_Pipeline_s* p, uint32_t generation)
{
    lock(p);
    bool result = p->state == UTIL_RL_RUNNING && p->generation == generation;
    unlock(p);
    return result;
}

bool UTIL_RL_Step(UTIL_RL_Pipeline_s* p, const void* observation)
{
    lock(p);
    if (p->state != UTIL_RL_RUNNING || !observation)
    {
        unlock(p);
        return false;
    }
    const UTIL_RL_Policy_s* policy       = p->requested ? p->requested : p->active;
    const UTIL_RL_Codec_s*  io           = policy->codec;
    const uint32_t          generation   = p->generation;
    bool                    entering     = !p->has_history || p->active != policy;
    bool                    change_model = p->active->model != policy->model;
    if (!entering)
    {
        memcpy(p->scratch, p->history, p->action_bytes);
    }
    unlock(p);

    if (entering)
    {
        memset(p->scratch, 0, p->action_bytes);
        if (io->reset_history)
        {
            io->reset_history(p->scratch);
        }
    }
    bool ok = !change_model || (live(p, generation) && policy->model->init() == UTIL_MODEL_OK);
    if (ok && live(p, generation))
    {
        ok = io->encode(observation, p->scratch);
    }
    if (ok && live(p, generation))
    {
        ok = policy->model->run(io->inputs, io->input_count, io->outputs, io->output_count) ==
             UTIL_MODEL_OK;
    }
    if (ok && live(p, generation))
    {
        ok = io->decode(p->scratch);
    }
    lock(p);
    bool current = p->state == UTIL_RL_RUNNING && p->generation == generation;
    if (current && ok)
    {
        p->active = policy;
        if (p->requested == policy)
        {
            p->requested = NULL;
        }
        p->has_history = true;
        memcpy(p->history, p->scratch, p->action_bytes);
        if (p->publish)
        {
            p->publish(p->history);
        }
    }
    else if (current)
    {
        emergency_locked(p);
    }
    unlock(p);
    return current && ok;
}

const UTIL_RL_Policy_s* UTIL_RL_ActivePolicy(UTIL_RL_Pipeline_s* p)
{
    lock(p);
    const UTIL_RL_Policy_s* active = p->active;
    unlock(p);
    return active;
}

UTIL_RL_State_e UTIL_RL_State(UTIL_RL_Pipeline_s* p)
{
    lock(p);
    UTIL_RL_State_e state = p->state;
    unlock(p);
    return state;
}

uint32_t UTIL_RL_Generation(UTIL_RL_Pipeline_s* p)
{
    lock(p);
    uint32_t generation = p->generation;
    unlock(p);
    return generation;
}
