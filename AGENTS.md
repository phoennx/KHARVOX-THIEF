# AGENTS.md

Instructions for AI coding agents (Claude Code, Codex, Copilot, etc.) working in this repository. `README.md` is for players; this file is for agents.

## Project overview

KHARVOX THIEF is an OpenXR VR mod for **UNCHARTED: Legacy of Thieves Collection** (Steam, Windows x64). It adds a first-person VR mode (stereo rendering, 6DoF tracking, motion controllers, manual reloads, physical melee, Left Hand Mode, body/hands visibility) and a **3D Cinema Game** mode that shows the game on a virtual 3D screen.

It ships as three binaries:

| Binary | Sources | Role |
| --- | --- | --- |
| `dxgi.dll` | `src/proxy.cpp` (exports in `src/dxgi.def`), most of `src/*.cpp` | DXGI proxy DLL copied into the game folder. Hooks the D3D12 renderer and engine with SafetyHook and drives OpenXR. |
| `thief-xr-size.exe` | `tools/xr-render-size.cpp`, `tools/room-bootstrap.cpp`, `src/cinema_room.cpp`, `src/cracktro*.cpp`, `src/pause_bindings_image.cpp` | OpenXR "room" / cracktro process started by the launcher before the game. |
| `ThiefLauncher.exe` | `src/launcher/*.cs` | C# / WPF (.NET Framework) launcher: settings, install/restore of `dxgi.dll`, game launch, crash reports. **No project file in the repo.** |

Key technologies: C++20 (MSVC), D3D12, OpenXR, SafetyHook + Zydis, NVIDIA NGX (DLSS / DLSS-G frame generation), C# WPF.

### Repository layout

| Path | Contents |
| --- | --- |
| `src/*.cpp`, `src/*.hpp` | Native mod, all in `namespace thief` (sub-namespaces such as `thief::cheats`). Game logic lives mostly in small header-only policy units (`*_policy.hpp` and similar) that can be tested outside the game. |
| `src/launcher/` | C# WPF launcher, `namespace Kharvox.Thief`. |
| `tools/<name>-check.cpp` | Standalone test executables (see [Testing](#testing-instructions)). `*-fixture.hpp` files are shared test helpers. |
| `tools/*-observer.cpp` | Diagnostic tools. Several are retired stubs that print a message and exit. |
| `assets/` | Images used by `README.md`. |
| `third_party/` | **Git-ignored local dependencies**, not in the repo (see [Setup](#setup-commands)). |
| `CMakeLists.txt` | Single flat CMake file defining every target. No presets, no CI. |

## Setup commands

Requirements: Windows x64, CMake ≥ 3.24, Visual Studio 2022 / Build Tools (MSVC, C++20), Windows SDK. CMake stops with `Windows x64 required` on anything else.

`third_party/` must be populated by hand before configuring:

| Directory | Source | Used for |
| --- | --- | --- |
| `third_party/openxr/include` | [Khronos OpenXR SDK](https://github.com/KhronosGroup/OpenXR-SDK) headers | everything XR |
| `third_party/safetyhook` | [SafetyHook](https://github.com/cursey/safetyhook) amalgamated `safetyhook.cpp/.hpp` + `Zydis.c/.h` | `thief_safetyhook` static lib |
| `third_party/ngx` | [NVIDIA DLSS SDK](https://github.com/NVIDIA/DLSS) `include/` + `lib/nvsdk_ngx_s.lib` | `thief_framegen` |
| `third_party/renderdoc/renderdoc_app.h` | [RenderDoc](https://github.com/baldurk/renderdoc) app header | capture hooks |
| `third_party/circle` | Components of [KHARVOX CIRCLE](https://github.com/CactusVRStudios/KHARVOX-CIRCLE), rearranged under `common/`, `cinema/`, `features/`, `framegen/`, `hud/`, `input/`, `locomotion/`, `performance/`, `stereo_seq/`, `xr_math/` | shared math, input, framegen, stereo code |

The paths under `third_party/circle` are the ones used in `CMakeLists.txt` and in `#include` lines, not the layout of the CIRCLE repo. If any of these directories is missing, **you cannot build**: say so instead of guessing, and keep your change small and easy to review. Never commit `third_party/`.

## Development workflow

```sh
# Configure once (Visual Studio generator, x64)
cmake -S . -B build -A x64

# Build the default targets: dxgi, thief-xr-size, thief-framegen-probe
cmake --build build --config Release -- -m
```

- Release `dxgi.dll` and `thief-xr-size.exe` go to `bin/` (`THIEF_RUNTIME_OUTPUT_DIRECTORY`); `thief-framegen-probe.exe` goes to `build/fg-probe/`; everything else to `build/Release/`.
- A full `dxgi` build takes several minutes. When iterating on one area, build only the target you need with `--target`.
- The MSVC runtime is linked statically (`CMAKE_MSVC_RUNTIME_LIBRARY` = `MultiThreaded`).
- There is no hot reload. In-game testing needs a release package (private runtime payload and assets that are not in this repo) and is done **by the repo owner, not by agents**.
- The launcher has no `.csproj` and embeds a private payload (`Thief.Package.Manifest`, `Thief.Package.Payload`), so it cannot be rebuilt identically from this repo. If you change `src/launcher/*.cs`, keep the code C# 6–compatible .NET Framework WPF and say that it was not compiled.

### CMake gotchas

- The `dxgi` **target name** shadows the system `dxgi.lib`. In `target_link_libraries`, write `dxgi.lib` for the Windows library; a bare `dxgi` links the mod's own proxy DLL.
- New source files for the mod are added with a `target_sources(dxgi PRIVATE ...)` line. New `third_party/circle/*.cpp` files must be listed explicitly as well.
- Every target defines `WIN32_LEAN_AND_MEAN NOMINMAX`. OpenXR targets also define `XR_NO_PROTOTYPES XR_USE_PLATFORM_WIN32 XR_USE_GRAPHICS_API_D3D12`.

## Testing instructions

There is no test framework, no CTest and no CI. Tests are standalone executables `thief-<name>-check` built from `tools/<name>-check.cpp`, declared `EXCLUDE_FROM_ALL`, so each one must be built and run explicitly:

```sh
cmake --build build --config Release --target thief-manual-cocking-check
build/Release/thief-manual-cocking-check.exe
# -> "Manual cocking: 1289 stroke/proximity-routing/handoff checks passed."

# Several at once
cmake --build build --config Release --target thief-alpha-input-check thief-cheats-check -- -m
```

List all checks: `grep -o 'thief-[a-z0-9-]*-check' CMakeLists.txt | sort -u`

Conventions:

- Each check defines a local `void check(bool ok,const char* why)` that throws `std::runtime_error`. `main` wraps everything in `try`, prints a one-line summary on success and returns `0`, or prints `FAIL: <why>` to stderr and returns `1`.
- Some checks are compiled with `/UNDEBUG` so `assert` stays active in Release.
- `*-gpu-check` targets need a real D3D12 device. `*-native-check` targets (and some others) install real SafetyHook hooks on code copied into private memory.
- Checks that read `research/...` fixtures (`cheats`, `grenade-arc`, `gun-accuracy-native`, `ledge-clearance`, `manual-cocking-native`, `native-instant-reload`, `native-reload-part`, `reload-audio`, `sniper-scope-native`, `turret-motor-native`, `weapon-grip`) need private game-code dumps that are **not in this repo**. They fail with a fixture message such as `FAIL: verified native fixtures`; report that as "fixtures missing", not as a regression.

When you change policy or logic code:

1. Build and run the matching check(s) (search `tools/` for the header you changed).
2. Add assertions for new behavior in the existing check.
3. For a new check, add `tools/<name>-check.cpp` and a matching `add_executable(thief-<name>-check EXCLUDE_FROM_ALL ...)` block in `CMakeLists.txt`, copying the include dirs, definitions and libraries of a similar existing check.
4. Make sure `dxgi` still builds if you touched anything it compiles.

## Code style

Match the existing code, even where it is unusual. There is no formatter or linter config; do not run clang-format.

C++:

- C++20, very compact: 1-space indentation, few spaces around operators and after commas, several statements per line, brace initialization (`unsigned checks{};`).
- Prefer header-only, side-effect-free policy functions and structs testable from `tools/`. Keep hook code (anything that touches the game, D3D12 or OpenXR) thin and push decisions into policy headers.
- Comments explain *why* (constraints, past crashes, ownership/threading rules), not *what*.
- Hard-coded game RVAs and byte patterns are normal here; keep them next to a comment saying what they were verified against.

C# (launcher):

- `namespace Kharvox.Thief`, 4-space indentation, compact members (`public string Key {get;private set;}`), .NET Framework WPF APIs, `JavaScriptSerializer` for JSON.

General:

- Don't reformat code you are not changing. No unrelated cleanups in a feature branch.
- Keep license notices that reference KHARVOX CIRCLE (`licenses/CIRCLE-MIT.txt`) intact.

## Build and deployment

- Output to ship: `bin/dxgi.dll` and `bin/thief-xr-size.exe`. The launcher installs them from its payload into `%LOCALAPPDATA%\KHARVOX THIEF` and copies `dxgi.dll` into the game folder.
- Release packaging (launcher payload, OpenXR loader, DLSS runtimes, cinema room / cracktro / controller-panel assets, `project.json`) is private and done by the owner. Agents never package, publish or tag releases.
- Never commit binaries, build output (`build/`, `bin/`), `third_party/`, game files or `research/` dumps. The fork's `.gitignore` already covers them.

## Debugging and troubleshooting

- Runtime logging is opt-in: launcher **Rendering → Enable Logging**, then **Help → Open logs**. Launcher errors land in `launcher-error.txt` / `launcher-startup-error.txt`.
- `tools/*-observer.cpp` targets are one-off diagnostics; prefer adding a check over reviving an observer.
- `FAIL: <why>` messages from checks are the assertion text: grep for it in the check source to find the failing line.

## Fork workflow (mandatory)

This repo is a **fork** of [CactusVRStudios/KHARVOX-THIEF](https://github.com/CactusVRStudios/KHARVOX-THIEF). The owner adds features here and may propose some upstream, so every change must stay **isolated, clean and submittable on its own**.

Remotes:

- `origin`: the fork, `https://github.com/phoennx/KHARVOX-THIEF`
- `upstream`: the original, `https://github.com/CactusVRStudios/KHARVOX-THIEF` (add it with `git remote add upstream https://github.com/CactusVRStudios/KHARVOX-THIEF.git` if missing)

| Branch | Role |
| --- | --- |
| `main` | Upstream `main` plus a few fork-only commits (standard `.gitignore`, this `AGENTS.md`). Never develop features on it. |
| `features/<name>` | One branch per change, created from `main`. |
| `all-features` | Merges every `features/*` branch. The owner builds and tests this one. |

Rules:

1. **One change = one `features/<name>` branch**, kebab-case (e.g. `features/snap-turn-option`, `features/fix-holster-offset`).
2. Always branch from **`main`**, never from `all-features` or another feature.
3. When a feature is ready, merge it into `all-features` with `git merge --no-ff`. Never rebase or rewrite `all-features`.
4. Never merge `all-features` into a feature branch or into `main`.
5. If a feature depends on another, say so in the commit message instead of mixing both in one branch.
6. **Never open an upstream PR unless the owner explicitly asks.**
7. Fork-only content (this file, the standard `.gitignore`) must never reach an upstream PR.
8. **Don't push unless asked.**

```sh
# Update main from upstream (main has fork-only commits: merge, no fast-forward)
git fetch upstream
git switch main
git merge upstream/main

# Start a feature
git switch -c features/<name> main

# Integrate it
git switch all-features
git merge --no-ff features/<name>

# After upstream changes
git switch features/<name>
git rebase main            # or merge, if the branch is shared / has an open PR
git switch all-features
git merge main
git merge --no-ff features/<name>
```

Resolve conflicts in `all-features` itself. If a conflict reveals a real problem in a feature, fix the feature branch and merge it again.

## Pull request guidelines

Upstream PRs go from a branch based on `upstream/main` to `CactusVRStudios/KHARVOX-THIEF:main`. Drop the fork-only commits first:

```sh
git fetch upstream
git switch -c pr/<name> features/<name>
git rebase --onto upstream/main main pr/<name>
git push -u origin pr/<name>
# PR: phoennx:pr/<name> -> CactusVRStudios/KHARVOX-THIEF:main
```

- Upstream uses a **whitelist `.gitignore`** (`*`, then `!/path` entries). Check with `git show upstream/main:.gitignore` (in Git Bash, prefix it with `MSYS_NO_PATHCONV=1`) that every new file in the PR is allowed; if not, add the matching `!/path` rule in the PR.
- Commit messages: clear English, imperative mood, matching upstream history (e.g. `Add snap turn option to launcher`, `Increase two-handed support grip release distance by 30 percent`).
- In the PR description, list which checks you built and ran, and state that in-game testing was not done by the agent.
- No sweeping reformatting or unrelated changes: they make upstream review hard.
