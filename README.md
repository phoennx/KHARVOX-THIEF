![KHARVOX THIEF](assets/branding/kharvox-thief-banner.png)

# KHARVOX THIEF

An OpenXR VR mod for **UNCHARTED: Legacy of Thieves Collection** on Windows. Play **A Thief’s End** and **The Lost Legacy** with stereoscopic rendering, headset tracking and motion controllers, or use **3D Cinema Game** to play on a virtual 3D screen.

## What’s new in 1.5

Version 1.5 integrates [Shaak4’s community VR controls](https://github.com/Shaak4/KHARVOX-THIEF) for both campaigns. Choose **Full VR → Movement → Free Climb (experimental)** to try hand traversal, jumping, bar swings, rope climbing, swimming, driving and tall-grass handling. This is off by default. Ledges, collisions and animation still come from the game.

[Climbing guide](assets/guides/climbing-en.png) · [Driving and controls](assets/guides/driving-combat-en.png) · [Escalada](assets/guides/climbing-es.png) · [Conducción y controles](assets/guides/driving-combat-es.png) · [Integration notes](docs/community-vr-1.5.md)

For a rollback, finish the game session and open the original 1.4 launcher. The 1.5 launcher reads the previous settings on first use and saves its own changes in `settings-community-1.5.json`. Both versions share session recovery.

## Contributors

- [CactusVRStudios](https://github.com/CactusVRStudios) created and maintains KHARVOX THIEF.
- [Shaak4](https://github.com/Shaak4) contributed the community VR controls and illustrated guides. [Watch Shaak4 on YouTube](https://youtube.com/@shaak4).

## Features

- Fully playable first-person VR mode
- Manual reloads
- Physical melee interactions
- Stereoscopic cutscenes
- Room-scale VR with six degrees of freedom (6DoF)
- Left Hand Mode

## Requirements

You need a legally obtained copy of **UNCHARTED: Legacy of Thieves Collection**. The mod had been developed for the Steam version. Compatibility with the Epic Games Store version and other versions is unknown.

[Installation](#installation) · [Controller bindings](#controller-bindings) · [Building from source](#building-from-source)

## Installation

1. Install the PC game and connect your headset.
2. Extract the release ZIP to a writable folder, open `KHARVOX-THIEF`, and run `ThiefLauncher.exe`.
3. Choose your VR settings and click **Start Uncharted 4** or **Start The Lost Legacy**.

**Do not start the game in Steam first!** The launcher will load it for you.

**3D Cinema Game** requires either a gamepad, such as an Xbox or PlayStation controller, or a Steam Frame Controller.

## Controller bindings

With the default layout, move with the **left stick** and turn with the **right stick**. Pull the weapon-hand trigger to fire. Grip at your weapon-side hip for a sidearm (or across your torso with **Sidearm on weapon-side hip** off) or behind your weapon-side shoulder for a long gun. **Hold grip to keep weapon** is on by default: the weapon stays in your hand while you keep squeezing either grip and returns to its holster when you release both. The trigger only fires a weapon already in your hand. **B** then reloads the weapon in your hand and jumps when you hold none or are swimming or climbing, **right stick up** also jumps, **right stick down** crouches and **A** focuses. On-screen button prompts show these controls. With an empty hand, hold it over a gun lying nearby, or point at it, and squeeze the grip to bring the gun to your hand (**Distance weapon grab**). A gold dot and a thin curve from your hand show which gun you will get. A gun you pick up is loaded. Let go of a gun away from its holster and it falls, or flies if you throw it, then returns to its holster after three seconds (**Throw released weapons**). The first two-handed aim with each weapon model teaches the mod its grip, which is kept in `%LOCALAPPDATA%\KHARVOX THIEF\weapon-grips.bin`; delete that file to learn the grips again. With **Hold grip to keep weapon** off, repeat the draw gesture to holster, **B** jumps and **A** crouches. With **Manual reload** enabled, take ammo from the opposite shoulder and bring it to the weapon.

Squeeze the left grip to throw the rope. Keep squeezing it to stay on the rope and swing with the left stick. Hold the left trigger as well to climb up or down with the stick. On a hanging rope, release the grip while you swing to jump forward. On a rope, squeeze the right grip to aim your pistol and pull the right trigger to fire. With a weapon in hand, a left grip on the weapon holds the weapon, not the rope. Once you have the climbing pick, plant it with the right grip while your hands are empty, in the air or on a wall. Turn off **Movement → Grip rope** to throw the rope with the left trigger and plant the pick with the left grip, as before.

The attic toy pistol in *A Thief’s End* uses the game’s own reload. Release the trigger, then squeeze and release the grip on your weapon hand away from your shoulder.

| Left controller | Right controller |
| --- | --- |
| ![Default left controller bindings](assets/controller-panels/left-controller.png) | ![Default right controller bindings](assets/controller-panels/right-controller.png) |

**Left Hand Mode** uses the left hand, the right hip for a sidearm and the left shoulder for a long gun. **Keep standard sticks** keeps movement on the left stick and turning on the right, with standard face buttons. **Stick swap only** moves with the right stick and turns with the left. **Full Button Swap** also swaps the face buttons. Vehicles, mounted guns and lockpicking keep their usual controls. Open **Help** in the launcher for the controls.

## Launcher settings

| Launcher tab | Settings |
| --- | --- |
| **Rendering** | Choose first-person **Full VR** or play on a virtual screen in **3D Cinema Game**. **Stereoscopic Cinema** adds depth to rendered cutscenes in Full VR. Raise **Render target scale** for a sharper image or lower it for better performance. **DLSS Frame Generation (2×)** generates an extra frame between rendered frames. **Disable Cracktro** skips the startup intro. |
| **Movement** | **Grip rope** throws and holds ropes with the left grip (see Controller bindings). Choose crouch behavior (**Physical crouch** is off by default, so you can bend down without crouching; turn it on to crouch by lowering your head), movement direction, and snap or smooth turning. Select your **Left Hand Mode** layout here. Increase **Stick deadzone** if you move or turn with the sticks at rest. Adjust **Index grip pressure** to set how firmly you must squeeze an Index controller to activate its grip. |
| **VR Options** | **Body Visibility** in Full VR defaults to **Body IK**, which shows your tracked arms and hands. Choose **Hands Only** to hide sleeves and accessories and see just your hands. **Virtual gunstock** steadies a two-handed long gun near your shoulder. **Fast weapon switch** speeds up stick weapon changes and shoulder or hip draws in *A Thief’s End*. **Original Gun Accuracy** uses the game’s weapon spread. **Weapon recoil** kicks the gun in your hand with the game’s own recoil for each weapon (1, the default, is the original strength; higher values exaggerate it and 0 turns it off). Enable **Manual reload** for physical reloading. **Hold grip to keep weapon** holsters the weapon when you release its grip and moves jump and crouch to the right stick. **Distance weapon grab** (on by default, needs **Hold grip to keep weapon**) picks up guns within about 2 metres with the grip. **Throw released weapons** (on by default, needs both settings above) lets a gun you release fall or fly before it returns to its holster. **Gun Laser** defaults to on and shows the laser in Full VR with one hand, or only with a two-handed grip when **One-handed laser** is off. In 3D Cinema Game the laser is always enabled. **Gun angle** (15° by default) tilts the barrel of a pistol, or of a long gun held in one hand, down from the controller's pointing direction, so it aims level without tipping your wrist forward. A long gun held in both hands still aims along the line between your hands. Toggle **Game HUD** to show or hide in-game indicators. |
| **Cheats** | **God Mode** protects against damage. **Infinite Ammo** preserves reserve ammo. **No Reload** lets you keep firing. **Stealth Mode** makes enemies less likely to see you. They can still hear you. |

For troubleshooting, turn on **Enable Logging** under **Rendering**, reproduce the issue, then select **Help → Open logs**.

## Building from source

The native mod uses CMake 3.24 or newer, a Windows x64 C++20 toolchain and the Windows SDK. The CMake project expects these dependencies in the local source tree before configuration.

| Local directory | Upstream source |
| --- | --- |
| `third_party/openxr` | [Khronos OpenXR SDK](https://github.com/KhronosGroup/OpenXR-SDK) |
| `third_party/safetyhook` | [SafetyHook](https://github.com/cursey/safetyhook) with [Zydis](https://github.com/zyantific/zydis) |
| `third_party/ngx` | [NVIDIA DLSS SDK](https://github.com/NVIDIA/DLSS) |
| `third_party/renderdoc` | [RenderDoc application header](https://github.com/baldurk/renderdoc/blob/v1.x/renderdoc/api/app/renderdoc_app.h) |
| `third_party/circle` | Selected components from [KHARVOX CIRCLE](https://github.com/CactusVRStudios/KHARVOX-CIRCLE) arranged under the paths in `CMakeLists.txt` |

The public tree contains the mod and launcher source. Building the packaged launcher also requires the local runtime payload and assets. Use a release package to play.

## Support

[![Support Cactus VR Studios on Ko-fi](assets/branding/ko-fi-support.png)](https://ko-fi.com/cactusvrstudios)
