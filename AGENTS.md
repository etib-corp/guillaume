# AGENTS.md

## Repository purpose

GUILLAUME is a C++ UI framework designed for modern desktop and extended reality (XR) applications. The repository contains a modular C++ codebase with an ECS, scene management, event handling, storage, and a UI theme system. Agents should focus on maintaining modularity, following existing patterns, and respecting the library's dependency strategy.

## Tech stack

- **Main language**: C++20 (`CMAKE_CXX_STANDARD 20`)
- **Build system**: CMake 3.10+ (no presets)
- **Dependency strategy**: vendored under `third_party/` and consumed through FetchContent with a local `SOURCE_DIR` (sqlite3, GoogleTest, Google Benchmark, doxygen-awesome-css); `utility` (and `evan`, for the example) are fetched from Git
- **Test framework**: GoogleTest via `gtest_discover_tests()`
- **Formatter**: clang-format 21 (pinned in `scripts/clang-format-version.sh`; LLVM-based, 80-column, tabs, 4-space indent), applied to `*.cpp`, `*.hpp` and `*.tpp`
- **CI**: GitHub Actions (Linux/macOS/Windows runners)
- **Documentation**: Doxygen with doxygen-awesome-css theme

## Project layout

- `CMakeLists.txt` — root build configuration
- `cmake/` — `Docs.cmake`, `Sources.cmake` (explicit source list) and the package config template
- `templates/` — `.tpp` template implementations, mirroring `headers/`
- `third_party/` — vendored dependencies (do not edit)
- `benchmarks/` — benchmark harness (`BUILD_BENCHMARKS`)
- `headers/` — GUILLAUME public headers under `guillaume/`
- `sources/` — GUILLAUME implementation sources
- `tests/` — GUILLAUME unit tests
- `examples/` — example applications
- `docs/` — architecture docs, build guide, code/contribution conventions
- `scripts/` — helper scripts (`run-clang-format.sh`)
- `fonts/` — bundled font families, installed next to the package
- `build/` — CMake build output (auto-generated; do not edit)

### Bundled assets

- Fonts come from [fonts.google.com](https://fonts.google.com/) downloads only,
  never from a CDN or a third-party mirror.
- One directory per family: `fonts/<Family>/<Family>-<Weight>.ttf`; icon fonts
  use `fonts/Material_Symbols_<Style>/`, as in
  `examples/evan/assets/fonts/Material_Symbols_Outlined/`.
- Keep the `LICENSE.txt` and `README.txt` shipped in the download next to the
  font files. Roboto and Material Symbols are Apache-2.0; most other Google
  Fonts are OFL.
- The library installs `fonts/` through the root `CMakeLists.txt`. A new family
  also needs its resolution in `guillaume::theme::fontPath`.

## Build and test

### Preferred workflow

```bash
# Configure
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug

# Build
cmake --build build -j

# Test (if BUILD_TESTING=ON)
ctest --test-dir build --output-on-failure
```

### Other useful commands

```bash
# Format all C++ files (*.cpp, *.hpp, *.tpp; requires clang-format 21)
./scripts/run-clang-format.sh

# Build with tests enabled
cmake -S . -B build -DBUILD_TESTING=ON

# Build documentation
cmake -S . -B build -DBUILD_DOCS=ON
```

## C++ conventions for agents

- **Header/source placement**:
  - Public headers: `headers/guillaume/` (e.g., `headers/guillaume/application.hpp`)
  - Implementation: `sources/`
  - Tests: `tests/sources/`
- **File extensions**: Use `.hpp` for headers, `.cpp` for sources
- **Naming**:
  - Classes/structs: `PascalCase`
  - Functions/variables: `camelCase`
  - Member fields: prefix with `_` (e.g., `_value`, `_sharedValue`)
  - Namespaces: nested by module (e.g., `guillaume`, `guillaume::ecs`)
- **Class layout** (in headers):
  1. `public` section (types, constructors, methods, fields)
  2. `protected` section (same order)
  3. `private` section (same order)
- **Error handling**: Use exceptions for errors; validate inputs explicitly; avoid raw pointers for ownership
- **Memory**: Prefer RAII and smart pointers (`std::unique_ptr`, `std::shared_ptr`); apply `const` correctness
- **Enums**: Use `enum class` over unscoped enums
- **Test placement**: Tests live under `tests/sources/`; use `TEST_F` fixtures; link with `gtest_main`
- **Formatting**: Run `./scripts/run-clang-format.sh` before committing; 80-column limit, tabs for indentation

## CMake conventions for agents

- **Target-scoped commands only**:
  - Use `target_include_directories()`, `target_link_libraries()`, `target_compile_definitions()`, `target_compile_features()`
  - Avoid global `include_directories()`, `add_definitions()`, `add_compile_definitions()` (except in very limited cases like global GLM flags)
- **Adding new targets**:

  ```cmake
  add_library(${PROJECT_NAME} ${SOURCES})
  target_include_directories(${PROJECT_NAME}
      PUBLIC
          $<BUILD_INTERFACE:${HEADERS_DIR}>
          $<INSTALL_INTERFACE:include>
  )
  target_link_libraries(${PROJECT_NAME}
      PUBLIC
          dependency1
          dependency2
  )
  ```

- **Dependency management**:
  - Use `FetchContent_Declare()` + `FetchContent_MakeAvailable()` for external deps; vendor the sources under `third_party/` and point `SOURCE_DIR` at them
  - Link dependencies per-target with `PUBLIC`/`PRIVATE` visibility
  - Set dependency options before `FetchContent_MakeAvailable()` (e.g., `set(GLM_BUILD_TESTS OFF)`)
- **Tests**: GoogleTest comes from `third_party/googletest`; add every new test file to the explicit list in `tests/CMakeLists.txt`; `gtest_discover_tests()` registers the cases
- **Options**: Use `option()` for user-configurable flags

## Editing boundaries

- **Do not edit**:
  - `build/` — auto-generated CMake output
  - Third-party code: `third_party/` and anything fetched into `build/_deps/`
  - `.github/workflows/` — CI configuration (requires approval)
- **Edit with care**:
  - Public headers in `headers/guillaume/` — update docs/tests if API changes
  - `CMakeLists.txt` files — ensure target-scoped commands
  - `tests/` — keep tests in sync with module changes
- **Require human approval before**:
  - Changing C++ standard, CMake minimum version, or compiler flags
  - Adding new external dependencies or changing dependency versions
  - Changing public API that affects ABI (virtual methods, class layouts)

Approved exceptions, recorded here so they are not asked again:

- the SQLite thread-safety build option for #142;
- the release and CI workflow changes of #27 and #136;
- editing this file to record asset and tooling decisions.

## Change checklist

- [ ] Configure and build succeeds
- [ ] Relevant tests pass (`ctest --output-on-failure`)
- [ ] Formatting applied via `./scripts/run-clang-format.sh`
- [ ] CMake updated consistently (target-scoped commands, new sources added to `cmake/Sources.cmake`, new tests to `tests/CMakeLists.txt`)
- [ ] Docs/tests updated when behavior or API changes
- [ ] Namespace and naming conventions followed
- [ ] No global `include_directories()` or `add_definitions()` introduced

## Safe example tasks

1. **Add a unit test for an existing function**: Create a new `.cpp` file in `tests/sources/`, write `TEST_F` cases using existing fixtures, add the file to `TEST_SOURCES` in `tests/CMakeLists.txt`, run `ctest`.

2. **Add a source/header pair to an existing module**: Place `.hpp` in `headers/guillaume/` and `.cpp` in `sources/`, follow naming conventions (`PascalCase` class, `camelCase` methods, `_` prefix for members), update namespace nesting, add the `.cpp` to `cmake/Sources.cmake`, verify build.

3. **Refactor a component to match existing error handling patterns**: Replace raw pointers with `std::unique_ptr` or `std::shared_ptr`, add `const` correctness, use `enum class` for state machines, follow class layout order (public → protected → private).

## Agent tooling

`AGENTS.md` is the single source of instructions. Skills and subagents live
under `.agents/`; Claude Code reads them through symlinks, so there is one
copy of everything:

```text
AGENTS.md
CLAUDE.md        -> AGENTS.md
.agents/skills/  one directory per skill, each with a SKILL.md
.agents/agents/  one Markdown file per subagent
.claude/skills   -> ../.agents/skills
.claude/agents   -> ../.agents/agents
```

Edit the files under `.agents/`, never through `.claude/`. On Windows, clone
with `git config core.symlinks true` so the links are created.

| Skill | Use it to |
| --- | --- |
| `build-and-test` | Configure, build, test, format. |
| `add-widget` | Add a component, entity and system and register them everywhere. |
| `run-gallery` | Build and run the widget gallery to look at a widget. |

| Subagent | Use it to |
| --- | --- |
| `build-verifier` | Build and test, and get a short report. |
| `convention-reviewer` | Check a change against this file. |
