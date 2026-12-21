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

## Testing In Game (automated launch)

Local, untracked scripts in `perf/` (ignored by `.gitignore`, never commit them to a `features/*` branch) start the game and load the owner's last save without touching the headset or controllers:

```powershell
# Launch Uncharted 4 and load the last save (menus are navigated with Enter x5)
& .\perf\Start-Game.ps1
# Same, with test settings layered on top of the owner's settings
& .\perf\Start-Game.ps1 -Override @{render_scale=0.8; enable_logging=$true}
# Launch only, no menu navigation; then run the menu step separately
& .\perf\Start-Game.ps1 -NoMenu ; & .\perf\Load-Save.ps1
```

- `Start-Game.ps1` copies `%LOCALAPPDATA%\KHARVOX THIEF\settings-community-1.5.json` to `perf\settings-auto.json` (forces `disable_cracktro` and `skip_logos`, applies `-Override`), then runs the installed `ThiefLauncher.exe --run --title u4 --settings ...` hidden. The owner's own settings file is never modified.
- `Load-Save.ps1` waits ~20 s for the main menu, presses **Enter 5 times** (2 s apart: title screen → Continue → confirm), waits for loading and saves `perf\last-loaded.png`.
- `GameInput.ps1` holds the helpers: `Focus-Game`, `Send-GameKey <Enter|Esc|Up|Down|W|A|S|D|...>` (scan codes via `SendInput`, the game window must be focused) and `Save-GameShot <png>`.
- **The desktop mirror shows only the left-eye 3D render.** Menus and HUD are composited in the headset only, so menu navigation is blind; check the result with a screenshot once in gameplay (first-person hands visible = save loaded).
- The mirror shows a **performance overlay** in the top-left corner (FPS, frame times, CPU, GPU %), readable from screenshots. Use it to compare FPS.
- To stop the game: `Stop-Process -Name u4`. The headless launcher then restores `dxgi.dll`; `Start-Game.ps1` waits for any `ThiefLauncher` process to exit before relaunching (the launcher holds a session mutex).
- Virtual Desktop (OpenXR runtime) must be running with the headset connected, otherwise the launcher aborts.

### FPS testing method

1. Baseline: launch with the owner's settings, load the save, wait ~15 s for the scene to settle, take 2–3 screenshots a few seconds apart and read FPS / CPU / GPU from the overlay.
2. Change **one** thing (a setting via `-Override`, or a rebuilt `dxgi.dll` from a `features/*` branch), relaunch, same save, same measurement.
3. Report a before/after table. Reference point (2026-12-13, Uncharted 4 Panama prison save, default settings): ~45 FPS, GPU ~66 %, so likely CPU/sync-bound rather than GPU-bound.
4. A static screenshot does not show comfort or stutter: ask the owner to confirm promising changes in the headset.

### Testing a locally built `dxgi.dll`

The launcher verifies its package hashes, so a rebuilt DLL cannot replace the cached one. The untracked `perf/` scripts run it directly instead:

- `Capture-Env.ps1`: with a game started by the launcher (`Start-Game.ps1 -NoMenu`), saves the environment the launcher gave `u4.exe` to `perf\game-env.json`. Re-run after changing launcher settings.
- `Start-Custom.ps1 -Dll <path> -Tag <name> [-Env @{THIEF_FG_COMMUNITY='0';THIEF_FRAME_GENERATION='0'}] [-NoMenu] [-God]`: copies the DLL into the game folder, starts `u4.exe` with that environment, logs to `perf\logs\<tag>-*.log` and loads the save. **God mode is on only with the OpenXR simulator or `-God`**: the owner plays headset tests without invincibility, so pass `-God` (also on `Compare-Dll.ps1`) only when they ask for it.
- `Stop-Custom.ps1`: stops the game and puts the package `dxgi.dll` back.
- `Compare-Dll.ps1 -Dll <path> -Tag <name> [-Env ...]`: one full run, then `Measure-Log.ps1` prints the averages of the last 6 five-second log windows (render-thread stages, pairs/s, XR output intervals, fresh/discarded XR frames, GPU ms per eye).
- `perf\sampler\` is a small sampling profiler (`sampler.exe <pid> <seconds> [threads] [intervalUs]`) giving CPU per thread/module and exact `u4.exe` RVA hotspots (`u4-rva.txt`, and one `u4-rva-<tid>.txt` per thread). Map RVAs to functions with the `.pdata` table of `u4.exe` (or `zword` `function_at`).
- `perf\hotprobe\` (`hotprobe.exe <pid> <rvaHex> <offHex> <seconds>`) samples the job workers, keeps the samples whose RIP is `u4.exe+rva`, and reports `VirtualQueryEx` protection of `rax+off` plus which surrounding bytes change. It found the write-combined upload-heap reads.
- Keep A/B DLLs as `perf\dxgi-<tag>.dll`. The battle save varies by ±2 pairs/s between runs: repeat a run before trusting a small difference.

Building needs `third_party/circle` from the modder's `circle.zip` (repo root, ignored; the public KHARVOX-CIRCLE lacks `input/velocity_punch.hpp` and `features/menu/reticle_image.hpp`). The same files are tracked on the fork's `main` only, in `vendor/circle/` (original modder's code, added 2026-12-19 at the owner's request); restore with `git archive origin/main vendor/circle | tar -x --strip-components=1 -C third_party` and the recent amalgamated SafetyHook (v0.7.0; older copies fail on `StartDisabled`).

## Tools Available to Agents

Think of these whenever a task needs analysis, profiling or debugging, and prefer them to writing a new ad-hoc tool. The MCP servers are registered for every project in T3 Code (environment level); they load in new conversations.

| Need | Tool | How to use it here |
| --- | --- | --- |
| Decompile or search `u4.exe` / `tll.exe` | **`zword` MCP** (use first: much faster than Ghidra) | Opens only files under `C:\Users\axel0\zword\samples` (a copy of `u4.exe` is there; image base `0x140000000`, so `u4.exe+0xNNN` = `0x140000000+0xNNN`). No PDB, but strings carry C++ names: render job names (`RenderSpecularIbl`…), assert paths and `Class::Method` signatures. Its debugger tools are off (server started without `--enable-debugger`). |
| Same, fallback | **`ghidra` MCP** | `u4.exe` pre-analyzed; slower. |
| Live debugging of the game | **`windbg` MCP** (Microsoft's official one, WinDbg 1.2612, Store app) | The MCP attaches to an open WinDbg session: start `WinDbgX.exe -pn u4.exe` first, then `list_sessions` / `connect_session`, `show_output` to run commands, `request_break` / `wait_for_break`. Command-line debugger alias: `cdbX64.exe`. Pausing the game drops the VR frame loop and can end the Virtual Desktop session: use one-shot or conditional breakpoints, never a plain breakpoint in per-draw code. |
| GPU cost per render pass | **PIX on Windows 2612.15** + **`pix` MCP** | `C:\Program Files\Microsoft PIX\2612.15\`. Take timing captures with `pixtool.exe` or the PIX UI; the `pix` MCP (`PixTimingCapturesMcp.exe`) analyzes `.wpix` files. Procedure: `skills\pix-timing-capture-analysis\SKILL.md` in the PIX folder. The game ships `WinPixEventRuntime.dll`, so its passes should be named. The MCP path contains the PIX version: re-point it after a PIX update. Not yet tried on the game with the proxy `dxgi.dll`. |
| CPU hardware counters (cache misses, uncached loads, contention, call stacks) | **AMD uProf 6.0** CLI | `C:\Program Files\AMD\AMDuProf\bin\AMDuProfCLI.exe`. On this Ryzen 7 9700X: core PMCs yes (6 per core), time- and event-based sampling yes; IBS and L3/DF/UMC uncore counters no. Its `AMDProfilerLoadService` (loads the AMDPcore, AMDCpuProfiler, AMDPowerProfiler drivers) is set to **Manual** because the owner wants no idle cost: start it elevated before profiling (`Start-Process powershell -Verb RunAs` → `Start-Service AMDProfilerLoadService`) and stop it afterwards. |
| Waits, thread wake-ups, critical path | **`etw` MCP** + `wpr.exe` | Record a trace with `wpr.exe`, analyze it with the MCP (`do_critical_path_analysis_by_thread_and_time`). Suited to the job system, which is latency-bound (~6 of 16 cores busy). |
| XR without the headset | **`openxr-simulator` MCP** + runtime | Per process only: `-Env @{XR_RUNTIME_JSON='C:\Users\axel0\AppData\Local\Programs\OpenXR-Simulator\openxr_simulator.json'}` with `Start-Custom.ps1` / `Compare-Dll.ps1` (Virtual Desktop stays the active runtime). Resolution and preview rate live in `%LOCALAPPDATA%\OpenXR-Simulator\settings.json` (owner's values: 2064×2208, `preview_fps` 90): back it up and restore it, write it without BOM. Its loop runs at 90 Hz and it has no `XR_KHR_visibility_mask`. |
| Lens visibility mask | `thief-xr-visibility-mask` (`tools/xr-visibility-mask.cpp`) | `thief-xr-visibility-mask.exe <openxr_loader.dll> <out.json>` with the headset connected. Quest 3 on Virtual Desktop: hidden area 10.9 % per eye (`perf\visibility-mask-vd.json`). |
| A/B runs, logs, sampling | `perf\` scripts, `perf\sampler`, `perf\hotprobe` | See *Testing a locally built `dxgi.dll`* above. |

## Performance Work Log

Check this before starting performance work. Hardware: RTX 5070 Ti, Ryzen 7 9700X, Virtual Desktop at 90 Hz. With FG, the producer is capped at refresh/2 (45 real pairs/s).

**Where the time goes (2026-12-13):**
- The bottleneck is the **render-thread CPU**: the native renderer runs fully per eye (draw0/draw1 ≈ 7 ms each in the prison yard, ≈ 8.7 ms in the battle). GPU sits around 60–78 %: ~4.5–5.4 ms per eye plus FG ~3.6 ms per pair.
- Mod hooks cost < 1 % of CPU (sampling profiler). The 10 `NdJobWorkerThread`s look busy, but much of it is spin-waiting (`ntdll` plus the job scheduler at `u4.exe+0x14fc010`).
- Stereo-vs-mono profile: the top engine functions (`u4.exe+0x19143d0`, `+0x1911db0`, `+0x19b91d0`, `+0x1912140`) cost ~4× per stereo pair. That is per-view draw recording (2 eyes × wider VR FOV), so it is view-dependent.
- On the GPU, eye 2 already skips one ~0.6 ms batch.

**Measured gain** — deferred eye retire (commits `ef708ad`, `38472bf`, now in `features/native-stereo-pacing`):
- The render thread no longer waits on the CPU for the 2nd eye's GPU completion. The pair publishes only after both complete fences; the XR thread polls publication, only after an async retire (never in Lost Legacy).
- FG on: render work per pair 18.0 → 13.6 ms, discarded XR frames 2.8 → 0.2 per 5 s, output p99 19.5 → 14.6 ms. FG off: 53.4 → 58.1 pairs/s. 2026-12-19, FG off, cliff-path save: 65.4 → 70.5 pairs/s (eye-2 GPU wait 7.1 → 1.9 ms).

**Pair overlap** — commit `030282b` (2026-12-19, on top of the deferred eye retire, now in `features/native-stereo-pacing`): a verified pair whose only running GPU work is its last eye is moved to `State::parked`; the next pair records its first eye at once and calls `retireParkedNativeStereoPair()` (GPU wait + publication) just before its second eye, so the same eye is never in flight twice. Cross-queue native submissions `Wait` on the parked eye. FG off, cliff-path save, 2 runs each: 70.5/70.8 → 79.3/79.2 pairs/s, XR spacing p95 18.3 → 16.3 ms, GPU now ~100 % (GPU-bound: ~5.7 ms per eye at DLSS Quality, 2496×2688). FG on: unchanged (45 real, 90 output, 0 discards). Not yet confirmed in the headset.

**Rejected by the owner (2026-12-19): half-rate "even cadence"** — locking to one pair every 2nd refresh without FG (45 Hz at 90) measured perfectly regular (22.2 ms), but the owner does not want that behavior. Branch deleted; do not reintroduce it.

**Display-paced producer** — commit `1d95b3b` (2026-12-19, now in `features/native-stereo-pacing`): owner's video at 72 Hz, FG off, showed the NPC juddering while the game made 102 pairs/s for 72 shown; surplus pairs were dropped at irregular points, so motion advanced in uneven steps. Without FG the XR thread now ticks `stereoProducerTick()` right after each frame's pose; the render thread (`paceStereoProducer()`) starts at most one pair per tick, and `completedStereoPair(renderedBefore)` shows a pair only on a frame after the one it was rendered for (`previous` serves the current frame). A producer slower than the refresh never waits; the wait is bounded (2 periods, 100 ms heartbeat). Not the rejected half-rate lock: it runs at the full refresh when the GPU can. Measured at 72 Hz FG off: 71.9 pairs/s (13.9 ms interval), 0 discards, XR spacing p50/p95 13.9/16.2 ms. Owner confirmed in the headset that the NPC judder is gone.

**Combined branch** — `features/native-stereo-pacing` (2026-12-19, in `all-features`): the deferred eye retire, pair overlap and display-paced producer above, with the `transport.cpp` conflict resolved as in `all-features`. Use it for an upstream PR: the display-paced producer was only measured on top of the other two. The three original branches (`deferred-eye-retire`, `pair-overlap`, `display-paced-producer`) were deleted on 2026-12-19 at the owner's request; do not recreate them.

**Benchmark main vs `features/native-stereo-pacing`** (2026-12-19, VD at **120 Hz**, battle save, 2 runs each, DLLs `perf\dxgi-bench-main.dll` / `perf\dxgi-bench-pacing.dll`): FG off 64.9 → 75.9 pairs/s, render work per pair 14.2 → 11.9 ms, eye-2 retire 7.3 → 2.8 ms, XR spacing p50 15.4 → 13.5 ms but p95 16.4 → 17.4 ms, discards 0.3 → 0. FG on (cap 60 real): 56.1 → 56.9 real pairs/s, retire1 7.9 → 2.2 ms but render work per pair unchanged (16.5 → 16.3 ms), output p95/p99 11.8/14.3 → 11.1/12.0 ms, discards 0.5 → 0.2. One pacing+FG run stayed on the mono-cinema route (no stereo) and was discarded.

**CPU frame-time work** (2026-12-20, commits `256bf20`..`e6636cb` in `features/native-stereo-pacing`, merged in `all-features`; simulator, grass-field save, 2496×2688, CPU-bound):
- *Shared eye shadows* (`256bf20`): a mid hook on `KickOffRenderJob` (`u4.exe+0x15670d0`) runs the sun cascade, main-view-into-sun, local prepass, spot and omni shadow jobs as no-ops on the second eye (light cameras are per frame, maps identical). 59.2 → 61.5 pairs/s, eye-2 GPU about −1.3 ms. `THIEF_SHARED_EYE_SHADOWS=0` disables it. Right-eye images identical. Not yet checked indoors with spot/omni lights.
- *Direct native reads* (`40507cd`, fixture seam `e6636cb`): `thief::readMemory` was a `ReadProcessMemory` syscall per field (~13 % of busy worker CPU); now an SEH-guarded copy. → 66.8 pairs/s.
- *Lock-free draw filters* (`5e5b584`): bitsets before the contended `atomic<shared_ptr>` loads in body visibility and reload part hooks. Within noise.
- *Cached upload heaps* (`66bfa56`, `src/cached_upload_heaps.cpp`): the hot spot `u4.exe+0x19b9aae` (27 % of u4 worker CPU) was not view work but **reads from write-combined D3D12 upload memory** (`PAGE_WRITECOMBINE`): the port writes per-draw instance records there and reads flags back. Upload heaps ≥ 32 MiB (the game makes three via `CreateHeap1`, 1.1 GiB) are now created as custom write-back/L0 heaps. → **85.9 pairs/s** (draw0 7.6 → 5.8 ms, draw1 5.4 → 3.3 ms), now GPU-bound in the simulator; GPU-bound A/B at 3328×3584 shows no GPU cost (54.5 vs 54.6). `THIEF_CACHED_UPLOAD_HEAPS=0` disables it.
- Checked and not worth it: `RenderSpecularIbl` is screen-space (not shareable); world-influence / material-mod particle passes and rain occluders cost < 0.2 ms together. Remaining CPU hot spots are atomic contention inside the engine (`lock xadd` at `u4.exe+0x19eb023`, `lock cmpxchg` at `+0x1787d1a`, spinlock at `+0x15a1199`).
- Headset run (VD 120 Hz, all-features `77b064e`, ~25 s): 75–78 pairs/s, CPU 6.8 + 3.0 ms per pair, GPU 6.1 + 6.1 ms per pair → **GPU-bound** (VD's encoder shares the GPU).

**Tried and rejected (no measurable gain, do not redo without a new idea):**
- Independent high-priority D3D12 queue for the XR eye copies and FrameGen (instead of the game queue outside the 3D Room).
- `THREAD_PRIORITY_HIGHEST` on the XR thread: lower timer-wake peaks, but discarded frames unchanged.
- In-game `AdvDisplayShadows=1` or `AdvDisplayModelQuality=0` (`Uncharted4_data\screeninfo.cfg`): no CPU or GPU change.
- Sharing CPU work between the eyes (culling/draw recording): judged unrealistic, it would mean rewriting the engine's visibility path. (The big per-draw cost turned out to be the write-combined reads above, not the recording itself.)
- Lens visibility mask (2026-12-20): after the native scene depth-stencil clear, the hidden area of `XR_KHR_visibility_mask` was re-cleared to near depth with `ClearDepthStencilView` rectangles. It worked, but the gain was only GPU 11.61 → 11.51 ms per pair (~1 %, simulator, 3 runs each): post-processing (49 % of GPU) runs full-screen at output size and is untouched. Masking the depth-only copies and the output-size overlay depth added +0.25–0.5 ms CPU per pair. The NVIDIA driver fast-fails (0xc0000409 in `nvwgf2umx.dll`) with 176 rectangles in one clear. The owner dropped it as useless; the branch was deleted.

**Open ideas:**
- Now GPU-bound without FG: reaching 90 needs ~11.1 ms of GPU per pair (now ~12.6). Lower GPU cost per eye (DLSS Balanced instead of Quality, render scale) is the remaining lever; not measured yet.
- Next GPU step (2026-12-20): take a PIX timing capture to get the cost of each pass. Candidates without quality loss: post-processing (49 % of GPU, e.g. the 0.83 ms per eye `ResampleDepthBuffer`, see the PIX capture), and the game's original DLSS 2.4.12, which cost ~0.6 ms per eye less than the installed 310.9.16 (owner's visual verdict needed).
- In the battle save the game makes only 42–44 real pairs/s, below the 45 FG cap, so FG misses (10–18 discards per 5 s). Suggested to the owner: 80 Hz in Virtual Desktop (cap 40); result not yet measured.

## Code Style

- **Keep code simple and optimized.** Prefer the smallest, clearest change that works. No speculative abstractions, no dead code, no unnecessary allocations or work in per-frame paths (render, hooks, input polling).
- C++20, Windows-only. Follow the existing file pattern: `snake_case.cpp/.hpp` in `src/`, pure logic in header-only `*_policy.hpp` files so tools can test it without the game.
- Match the surrounding code's naming, formatting and include style; do not reformat unrelated code (it makes upstream PRs noisy).
- Launcher code is C# in `src/launcher/`; keep launcher text and settings consistent with `README.md`.

## Repository Gotchas

- `.gitignore` ignores **everything** and whitelists public files (`src/*.cpp|hpp|def`, `src/launcher/*.cs`, `tools/*.cpp|hpp`, selected assets). A new file of another type or in a new folder is silently ignored: either `git add -f` it or, in a feature branch, extend the whitelist.
- `AGENTS.md` on `main` is tracked with `git add -f` for the same reason; do not add it to `.gitignore` in feature branches.
- Do not commit `third_party/`, build outputs, game files or private runtime assets.
- `vendor/circle/` exists **only** on the fork's `main`, like `AGENTS.md` (`git add -f`); never bring it into a `features/*` branch, `all-features` or an upstream PR. It is kept outside `third_party/` on purpose: a tracked `third_party/circle` would be deleted from the working tree on every switch from `main` to a feature branch.

## Pull Request Guidelines

- One feature per branch and per PR; title describes the user-visible change.
- The diff against `upstream/main` must contain only that feature (no `AGENTS.md`, no unrelated formatting).
- Build `dxgi` and run the relevant checks before pushing; mention in the PR what was tested offline and what was tested in VR.
- Update `README.md` when a user-facing setting or control changes.
