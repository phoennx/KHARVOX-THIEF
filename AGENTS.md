# AGENTS.md

Guidance for AI coding agents (Claude Code, Codex, etc.) working in this repository.

## Project overview

KHARVOX THIEF is an OpenXR VR mod for **UNCHARTED: Legacy of Thieves Collection** on Windows (Steam version). It provides a first-person VR mode (stereo rendering, 6DoF headset tracking, motion controllers, manual reloads, physical melee, Left Hand Mode) and a **3D Cinema Game** mode that shows the game on a virtual 3D screen. See `README.md` for the user-facing description.

It has three parts:

- **`dxgi.dll` (native mod)**: a DXGI proxy DLL (`src/proxy.cpp`, exports in `src/dxgi.def`) that the launcher copies into the game directory. It hooks the game's D3D12 renderer and engine with SafetyHook, and drives OpenXR.
- **`thief-xr-size.exe` (native helper)**: the OpenXR "room" or cracktro process the launcher starts before the game (`tools/xr-render-size.cpp`, `tools/room-bootstrap.cpp`, `src/cinema_room.cpp`, `src/cracktro*.cpp`).
- **`ThiefLauncher.exe` (C# / WPF launcher)**: `src/launcher/*.cs`. It handles settings, installs and restores `dxgi.dll`, launches the game and reports crashes. The repo contains no project file for it.

## Repository layout

| Path | Contents |
| --- | --- |
| `src/*.cpp`, `src/*.hpp` | Native mod sources, all in `namespace thief`. Most game logic lives in small header-only "policy" units (`*_policy.hpp` and similar) so it can be tested outside the game. |
| `src/launcher/` | C# WPF launcher. |
| `tools/*-check.cpp` | Standalone test executables (see [Checks](#checks)). |
| `tools/*-observer.cpp` | Diagnostic or debug tools. Several are retired stubs that just print a message and exit. |
| `assets/` | Images used by `README.md`. |
| `third_party/` | **Not in the repo.** Local dependencies listed in `README.md` (OpenXR SDK, SafetyHook + Zydis, NVIDIA NGX/DLSS SDK, RenderDoc header, KHARVOX CIRCLE). It is git-ignored. |
| `CMakeLists.txt` | Single flat CMake file that defines every target. |

## Building

Requirements: Windows x64, CMake ≥ 3.24, MSVC with C++20, Windows SDK, and the `third_party/` tree populated. CMake fails on any platform other than Windows x64.

```sh
cmake -S . -B build -A x64
cmake --build build --config Release
```

- The default targets are `dxgi`, `thief-xr-size` and `thief-framegen-probe`. Release binaries for `dxgi` and `thief-xr-size` go to `bin/` (`THIEF_RUNTIME_OUTPUT_DIRECTORY`).
- The MSVC runtime is linked statically (`MultiThreaded`).
- A playable package also needs the private runtime payload and assets, which are not in this repo. Testing in-game is done by the repo owner from a release package, not by agents.
- If `third_party/` is missing, you cannot build. Say so instead of guessing, and still keep changes small and easy to review.

## Checks

Tests are standalone executables named `thief-<name>-check`, built from `tools/<name>-check.cpp`. They are declared `EXCLUDE_FROM_ALL`, so you must build them one by one:

```sh
cmake --build build --config Release --target thief-manual-cocking-check
build/Release/thief-manual-cocking-check.exe
```

Conventions:
- Each check counts assertions with a local `check(bool ok, const char* why)` that throws on failure. `main` prints a one-line summary and returns `0`, or prints `FAIL: <why>` to stderr and returns `1`.
- Some checks are compiled with `/UNDEBUG` so that `assert` stays active in Release.
- `*-gpu-check` targets need a D3D12 device. `*-native-check` targets exercise real hooks with SafetyHook.

When you change policy or logic code, build and run the matching check(s), and add assertions for new behavior. A new check needs a new `add_executable(... EXCLUDE_FROM_ALL ...)` entry in `CMakeLists.txt`, following the existing ones.

## Code style

Match the existing code, even where it is unusual:

- **C++20**, very compact style: 1-space indentation, few spaces around operators and after commas, several statements per line, brace initialization (`unsigned checks{};`).
- Prefer header-only, side-effect-free policy functions and structs that can be tested from `tools/`. Keep hook code (`*.cpp` that touches the game, D3D12 or OpenXR) thin.
- Comments explain *why* (constraints, past crashes, ownership rules), not what.
- Every target compiles with `WIN32_LEAN_AND_MEAN` and `NOMINMAX`. OpenXR targets add `XR_NO_PROTOTYPES XR_USE_PLATFORM_WIN32 XR_USE_GRAPHICS_API_D3D12`.
- C#: `namespace Kharvox.Thief`, compact style as well, .NET Framework WPF APIs.
- Don't reformat code you are not changing.

## Fork workflow (mandatory)

This repository is a **fork** of [CactusVRStudios/KHARVOX-THIEF](https://github.com/CactusVRStudios/KHARVOX-THIEF). The owner plans to add and change features in this fork and may propose some of them upstream as pull requests. Every change must therefore stay **isolated, clean and submittable on its own**.

Remotes:
- `origin`: the fork, `https://github.com/phoennx/KHARVOX-THIEF`
- `upstream`: the original project, `https://github.com/CactusVRStudios/KHARVOX-THIEF`

If `upstream` is not configured yet:

```sh
git remote add upstream https://github.com/CactusVRStudios/KHARVOX-THIEF.git
```

### Branches

| Branch | Role |
| --- | --- |
| `main` | Upstream `main` plus a few fork-only commits (standard `.gitignore`, this `AGENTS.md`). Never develop features directly on it. |
| `features/<name>` | One branch per change, created from `main`. |
| `all-features` | Merges every `features/*` branch. This is the branch the owner builds and tests on their PC. |

### Rules

1. **One change = one `features/<name>` branch**, kebab-case and descriptive (e.g. `features/snap-turn-option`, `features/fix-holster-offset`).
2. Always branch from **`main`**, never from `all-features` or from another feature. That way each feature can become an independent upstream PR.
3. When a feature is ready, **merge it into `all-features`** with `--no-ff`. Merge, don't rebase, so `all-features` history is never rewritten.
4. Never merge `all-features` into a feature branch or into `main`.
5. If a feature depends on another one, say so explicitly in the commit message or description instead of mixing both into one branch.
6. Upstream PRs go from a branch based on `upstream/main` to `CactusVRStudios/KHARVOX-THIEF:main`. **Never open an upstream PR unless the owner explicitly asks.**
7. Fork-only content (this `AGENTS.md`, the standard `.gitignore`, any other fork-only commit on `main`) must never end up in an upstream PR. See [Preparing an upstream PR](#preparing-an-upstream-pr).
8. Don't push unless asked.

### Typical workflow

```sh
# Update main from upstream
git fetch upstream
git switch main
git merge upstream/main          # main has fork-only commits, so no fast-forward
git push origin main

# Start a feature
git switch -c features/<name> main
# ... edit + commit ...
git push -u origin features/<name>

# Integrate it into all-features
git switch all-features
git merge --no-ff features/<name>
git push origin all-features
```

### After upstream changes

```sh
git switch features/<name>
git rebase main            # or merge, if the branch is already shared / has an open PR
git switch all-features
git merge main
git merge --no-ff features/<name>
```

Resolve conflicts in `all-features` itself. If a conflict reveals a real problem in a feature, fix the feature branch and merge it again.

### Preparing an upstream PR

`main` contains fork-only commits. Drop them so that only the feature's commits remain:

```sh
git fetch upstream
git switch -c pr/<name> features/<name>
git rebase --onto upstream/main main pr/<name>
git push -u origin pr/<name>
# PR: phoennx:pr/<name> -> CactusVRStudios/KHARVOX-THIEF:main
```

Upstream uses a **whitelist `.gitignore`** (`*`, then `!/path` entries). Check that every new file in the PR is allowed by it. If one isn't, add the matching `!/path` rule to the PR.

### Commits

- Clear English commit messages in the imperative, matching upstream history (e.g. `Add snap turn option to launcher`).
- No sweeping reformatting or unrelated changes in a feature branch: they make upstream PRs hard to review.
- Never commit binaries, build output, `third_party/` or game files.
