# AGENTS.md

## Project Overview

KHARVOX THIEF is an OpenXR VR mod for **UNCHARTED: Legacy of Thieves Collection** on Windows (Steam version). It renders both campaigns stereoscopically with head tracking and motion controllers, or shows the game on a virtual 3D screen ("3D Cinema Game").

- **Native mod (C++20, CMake)**: `src/*.cpp|hpp` build a proxy `dxgi.dll` (`src/dxgi.def`, `src/proxy.cpp`) that hooks the game with SafetyHook and drives OpenXR on D3D12.
- **Launcher (C#)**: `src/launcher/*.cs` builds `ThiefLauncher.exe`, which configures settings and starts the game. Settings for 1.5 live in `settings-community-1.5.json`.
- **Offline checks**: `tools/*-check.cpp` and `tools/*-observer.cpp` are small standalone executables (CMake targets `thief-*-check`, `EXCLUDE_FROM_ALL`) that test policies and hooks without a headset.
- **Docs**: `README.md` (user-facing), `docs/community-vr-1.5.md` (community VR controls integration notes).

## Fork Context (read first)

This repository is a **personal fork** of [`CactusVRStudios/KHARVOX-THIEF`](https://github.com/CactusVRStudios/KHARVOX-THIEF).

- `origin` = the fork (`phoennx/KHARVOX-THIEF`), `upstream` = the original project.
- The owner of this fork adds and changes features locally and may open pull requests to the upstream project.
- Every change must therefore stay small, focused and easy to submit upstream as a clean PR.
- `AGENTS.md` exists **only** on the fork's `main`. It must never appear in a `features/*` branch or in an upstream PR.

## Branching Workflow

| Branch | Based on | Purpose |
| --- | --- | --- |
| `main` | `upstream/main` + `AGENTS.md` | Fork home; kept in sync with upstream |
| `features/<short-name>` | **`upstream/main`** | One branch per change; can become an upstream PR |
| `all-features` | `upstream/main` | Integration branch merging every `features/*`; this is what the owner builds and tests on their PC |

### Starting a change

Create a new `features/*` branch for **every** modification. Always start from `upstream/main`, never from the fork's `main`, so the branch never contains `AGENTS.md`:

```bash
git fetch upstream
git switch -c features/<short-name> upstream/main
# ... edit, build, run relevant checks ...
git commit -m "<clear description>"
git push -u origin features/<short-name>
```

### Integrating into `all-features`

After a feature is committed, merge it into `all-features`:

```bash
git fetch upstream origin
# First time only: git switch -c all-features upstream/main
git switch all-features
git merge --no-ff features/<short-name>
git push origin all-features
```

`all-features` must only contain upstream code plus merged `features/*` branches (never `AGENTS.md` or the fork's `main`).

### Opening an upstream PR (only when the owner asks)

```bash
gh pr create --repo CactusVRStudios/KHARVOX-THIEF --base main --head phoennx:features/<short-name>
```

Verify first that `git diff upstream/main...features/<short-name>` contains only that feature.

## Syncing With Upstream

When upstream has new commits (`git fetch upstream` then `git log --oneline HEAD..upstream/main`):

1. **Before merging**, read the new upstream commits and diffs (`git log -p ..upstream/main`) and compare them with every `features/*` branch. If the upstream author added a feature that is the same as, or overlaps with, a feature already in this fork, **tell the owner explicitly** (which upstream commit, which local branch, and whether the local branch is now redundant or conflicting).
2. Update `main`: `git switch main && git merge upstream/main && git push origin main`.
3. Update each still-relevant `features/*` branch: `git switch features/<name> && git merge upstream/main` (rebase only if the branch was never pushed or shared in a PR), then push.
4. Rebuild `all-features`: `git switch all-features && git merge upstream/main`, then make sure every feature branch is merged, and push.
5. Resolve conflicts carefully; if a resolution changes behavior, ask the owner.

## Needing the Owner's Attention

Whenever you need the owner (a question, a decision, a conflict, an overlap with an upstream feature, a manual test in VR), **bring the T3 Code window to the foreground** before asking:

```powershell
$p = Get-Process | Where-Object { $_.ProcessName -like 'T3 Code*' -and $_.MainWindowHandle -ne 0 } | Select-Object -First 1
if ($p) { (New-Object -ComObject WScript.Shell).AppActivate($p.Id) | Out-Null }
```

## Local Paths (owner's PC)

- Installed launcher (release package, `ThiefLauncher.exe`): `C:\Users\axel0\Desktop\Raccourcis\Jeux\VR\Mods\KHARVOX-THIEF`
- Game install: `D:\Steam\steamapps\common\Uncharted Legacy of Thieves Collection`

## Setup Commands

Requirements: Windows x64, CMake 3.24+, a C++20 MSVC toolchain (Visual Studio 2022), the Windows SDK.

The build expects third-party code that is **not** in the repository (see `README.md` → *Building from source*):

| Directory | Source |
| --- | --- |
| `third_party/openxr` | Khronos OpenXR SDK |
| `third_party/safetyhook` | SafetyHook + Zydis (amalgamated `safetyhook.cpp`, `Zydis.c`) |
| `third_party/ngx` | NVIDIA DLSS SDK |
| `third_party/renderdoc` | `renderdoc_app.h` |
| `third_party/circle` | Selected KHARVOX CIRCLE components, at the paths used in `CMakeLists.txt` |

Packaging the full launcher also needs the author's private runtime payload and assets, which are not public.

## Build

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target dxgi thief-xr-size
```

- `dxgi` is the mod DLL; `thief-xr-size` is the room/cracktro bootstrap executable.
- `THIEF_RUNTIME_OUTPUT_DIRECTORY` controls where Release outputs are written.
- Add new source files to the existing `target_sources(dxgi PRIVATE ...)` pattern in `CMakeLists.txt`.

## Testing

There is no CTest suite. Tests are standalone executables built on demand:

```powershell
cmake --build build --config Release --target thief-<name>-check
.\build\Release\thief-<name>-check.exe
```

- Build and run the checks related to the code you touched (e.g. `thief-manual-reload-check`, `thief-community-motion-check`, `thief-alpha-rig-check --community-climb`, `thief-alpha-input-check`).
- Known issue: `thief-alpha-rig-check` with no arguments fails its eye anchor assertion in the unmodified upstream source too.
- A new testable policy should get a small `tools/<name>-check.cpp` and an `EXCLUDE_FROM_ALL` target in `CMakeLists.txt`.
- Headset behavior (alignment, comfort, hooks in game) cannot be verified offline: ask the owner to test `all-features` in VR.

## Code Style

- **Keep code simple and optimized.** Prefer the smallest, clearest change that works. No speculative abstractions, no dead code, no unnecessary allocations or work in per-frame paths (render, hooks, input polling).
- C++20, Windows-only. Follow the existing file pattern: `snake_case.cpp/.hpp` in `src/`, pure logic in header-only `*_policy.hpp` files so tools can test it without the game.
- Match the surrounding code's naming, formatting and include style; do not reformat unrelated code (it makes upstream PRs noisy).
- Launcher code is C# in `src/launcher/`; keep launcher text and settings consistent with `README.md`.

## Repository Gotchas

- `.gitignore` ignores **everything** and whitelists public files (`src/*.cpp|hpp|def`, `src/launcher/*.cs`, `tools/*.cpp|hpp`, selected assets). A new file of another type or in a new folder is silently ignored: either `git add -f` it or, in a feature branch, extend the whitelist.
- `AGENTS.md` on `main` is tracked with `git add -f` for the same reason; do not add it to `.gitignore` in feature branches.
- Do not commit `third_party/`, build outputs, game files or private runtime assets.

## Pull Request Guidelines

- One feature per branch and per PR; title describes the user-visible change.
- The diff against `upstream/main` must contain only that feature (no `AGENTS.md`, no unrelated formatting).
- Build `dxgi` and run the relevant checks before pushing; mention in the PR what was tested offline and what was tested in VR.
- Update `README.md` when a user-facing setting or control changes.
