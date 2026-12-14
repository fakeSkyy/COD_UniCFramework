# RL inference backend

[`util_rl_pipeline.h`](util_rl_pipeline.h) defines the pipeline and model contracts.
[`util_rl_io.h`](util_rl_io.h) provides observation packing and action decoding.
Use `UTIL_RL_ActivePolicy()` to read the committed policy after a switch.

The C11 pipeline and observation/action helpers use caller-owned buffers.
They have no task, board, HAL or ST dependencies. The optional
[Cube.AI adapter](../../04_impl/ai/cube_ai/impl_cube_ai.c) implements
`UTIL_Model_s` for generated legacy C networks.

## Build

The default firmware compiles the helpers without requiring a model or SDK.
To build a model from the adjacent wheelleg checkout, run these commands
from the UniC root. Use a fresh build directory.

```sh
out=$(mktemp -d ../codex_area/COD_UniCFramework/policy-XXXXXX)
cmake -S . -B "$out" \
  -DCMAKE_TOOLCHAIN_FILE=05_vender/stm32cubemx/cmake/gcc-arm-none-eabi.cmake \
  -DCUBE_AI_MODEL=rl_policy \
  -DCUBE_AI_MODEL_DIR="$PWD/../wheelleg/X-CUBE-AI/App" \
  -DCUBE_AI_RUNTIME_DIR="$PWD/../wheelleg/Middlewares/ST/AI"
./build.sh "$out"
```

The model directory supplies the generated C and data files. The runtime
directory supplies `Inc/` and `Lib/`. Select a matching archive with
`CUBE_AI_RUNTIME_LIBRARY` (default `NetworkRuntime1020_CM7_GCC.a`).
For several networks use a quoted semicolon-separated list of model names.
Each model gets its own static handle, activation buffers and generated
`<name>_model.h` exposing `extern const UTIL_Model_s <name>_model`.
Unused models are discarded by the linker. For a link-only check without
an application reference, add
`-DCMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO=-Wl,-u,rl_policy_model` on configuration.

## Contracts

- Pair a model and a codec in `UTIL_RL_Policy_s`. Tensor sizes and
  `action_bytes` are bytes. Signal and channel counts are float elements.
  Provide aligned buffers per the model metadata.
- Configure `active`, `history`, `scratch` and `action_bytes` on a zeroed
  `UTIL_RL_Pipeline_s`. Use disjoint buffers. Keep all referenced objects alive.
- Serialize initialization and steps per pipeline and per model. Concurrent
  control calls require paired locks. The publish callback runs under that
  lock and must copy the action before returning. Avoid reentry.
- `UTIL_RL_Init` enters STOP on success. `UTIL_RL_SetRunning` enables
  steps. `UTIL_RL_RequestPolicy` queues a compatible definition. A successful
  step commits the switch and starts a new action history.
- `UTIL_RL_EmergencyStop` clears history, drops pending switches, rejects
  observations and publishes NULL to revoke any queued actions. A synchronous
  backend call already in progress can finish. Its result is discarded.
  Reset, initialize and enable explicitly to resume.
- The pipeline leaves initialized models resident across switches. Call the
  optional model `deinit` only after every user has stopped.
