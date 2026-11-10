# Repository Guidelines

## Project Structure & Module Organization

This C11/FreeRTOS robotics firmware targets STM32H723. Read `docs/rules/structure.md` before changing architectural boundaries.

- `00_config/`: build-wide switches; keep module-specific settings with their owners.
- `01_application/`: robot behavior and tasks; `board/board_stm32h7.c` binds hardware to neutral interfaces.
- `02_device/`: device drivers; `03_platform/`: vendor-neutral BSP and RTOS APIs.
- `04_impl/`: concrete backends and shared ops contracts in `common/`. The STM32F4 backend is reference code, not the active firmware target.
- `05_vender/`: CubeMX output and upstream dependencies; avoid hand-editing upstream packages.
- `06_utils/`: algorithms and services. Preserve ops/context boundaries and the explicitly reviewed dependency exceptions.
- `tests/`: independent host project; `docs/`: design rules and hardware notes.

## Build, Test, and Development Commands

Use ARM GCC on `PATH`, CMake, and Make. From the repository root:

```sh
mkdir -p ../codex_area/COD_UniCFramework
task_area=$(mktemp -d ../codex_area/COD_UniCFramework/check-XXXXXX)
./build.sh
./build.sh clean
./tests/run_tests.sh "$task_area/host"
./tests/run_quality.sh
./tests/run_coverage.sh "$task_area/coverage"
./tests/run_sanitizers.sh "$task_area/sanitizer"
```

`build.sh` configures and builds firmware, rejecting warnings. `clean` removes `build/` first; incremental success does not prove every source is warning-free. Host runners use external build directories. Quality checks cover architecture, vendor integrity, formatting, clang-tidy, and cppcheck.

Keep one-off verification scripts, temporary files, logs, and backups in a unique task directory under the workspace's `codex_area/`, following `../AGENTS.md`. Do not reuse another agent's scratch directory.

Configure before using clangd: it reads `build/compile_commands.json`; set `ARM_TOOLCHAIN_BIN` for compiler discovery. Do not use vendor-subtree presets to build the whole framework. `./build.sh flash` programs hardware; run it only when explicitly requested.

## Coding Style & Naming Conventions

Follow `.clang-format`: four spaces, Allman braces, 100 columns. Use `lower_snake_case` variables and private functions, uppercase macros, and `_s`/`_e` type suffixes. Public APIs use `DEV_`, `PLAT_`, `IMPL_`, or `UTIL_` prefixes. Use `float`, `f`-suffixed literals, and float math functions. Document public contracts in headers, including ownership and concurrency assumptions. Prefer focused changes over new abstraction layers.

## Testing Guidelines

Use Unity/CMock and CTest. Add `test_<module>.c` suites in the matching test domain and register targets in its local `CMakeLists.txt`. Cover failure paths and cross-layer behavior. Production coverage minima are 89% lines, 92% functions, and 76% branches. Distinguish host evidence from ARM builds and hardware timing checks.

## Commit & Pull Request Guidelines

Prefer the history's `feat:`, `refactor(scope):`, `build:`, and `docs:` prefixes. Keep commits focused. PR descriptions should explain behavior changes, affected layers, related issues when applicable, verification commands/results, and untested hardware assumptions. Do not commit generated build artifacts or unrelated edits.
