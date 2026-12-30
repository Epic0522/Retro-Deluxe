<p align="center">
  <img src="tools/release/artwork/logo.png" alt="Mario Kart Retro Deluxe" width="460">
</p>

# Retro Deluxe

Retro Deluxe is an offline course launcher built on [Mario Kart Wii 3DS Redux](https://github.com/Epic0522/MarioKartWii-3DS-Redux). You choose the Wii-format courses, assign them to slots and build your own local pack. Leave any positions you don't want blank.

**Hardware target** · New Nintendo 3DS family. A small selection reduces downloads and storage. Performance on older systems depends on the individual course and remains unverified.

[Map your courses](docs/COURSES.md) | [Platform features](#platform-features) | [Controls](#controls) | [Build guide](#building)

## Features

- **Course slots.** 52 cups with 208 race positions, additional variant slots and 40 battle positions. Start with one race or one arena. Grand Prix needs four filled positions in the same cup.
- **Modes.** Grand Prix, Time Trials, solo or team VS, Balloon Battle and Coin Runners. Choose Mirror or 200cc as the extra class.
- **Free Roam.** Practise with a chosen item or random item boxes.
- **VS items.** Item Switch, Fever and Meltdown.
- **Auto Drive.** Watch any racer in chase, first-person or cinematic view.
- **Lower screen.** Auto-zoom minimap and full course map.
- **Graphics.** Extended dynamic shadows, adjustable bloom, opponent detail and map refresh rate. Choose widescreen or stereoscopic 3D.
- **License cards.** Check Grand Prix results across platforms.

## Platform features

**Retro Deluxe Settings → Platforms → Platform Features**

Choose **Off**, **Course** (matching platform only) or **All**. **Display Range** filters the course list by platform.

| Platform | Features |
| --- | --- |
| SNES | Feather |
| N64 | Customizable comic effects |
| GBA | Red Shell traps |
| GCN | Giant Bananas and Karts flying animations |
| DS | Snaking |
| Wii | Bike wheelies |
| 3DS | First-person view |
| Wii U | Anti-gravity on supported sections and half-pipes |
| Switch | Purple Mini-Turbo |
| Switch 2 | Charge jumps, midair tricks, wall rides and pole spins |
| Tour / RMX | Auto-Accelerate |
| Arcade GP | Hit notifications |

## Building

### Map and build

With a [prepared workspace](docs/COURSES.md#shared-inputs), run these commands from the project root.

```sh
python3 tools/build_rd.py --init-slots
# Fill in the file column in data/slots.csv and save it.
python3 tools/build_rd.py --slots data/slots.csv
```

You can also double-click [build.bat](build.bat) on Windows or [build.command](build.command) on macOS once the table exists. On Linux run `sh build.command`. Only the files you assign are converted. The [slot guide](docs/COURSES.md) covers paths, validation and installation.

### Requirements

- Your own US Mario Kart Wii disc image (RMCE01, ISO or WBFS) and [`CFL_Res.dat` from your own 3DS](docs/BUILD.md#copy-cfl_resdat-with-godmode9).
- Local music in `asset/audio/` or a separate `Retro-Deluxe-3DS-Music` folder with the [499 listed audio files](config/rd-music.json).
- Python 3.11+, Node.js, npm, Git, FFmpeg, a host C/C++ compiler, Wiimms SZS Tools, devkitARM, libctru, picasso, tex3ds and 3dsxtool. CIA builds also need makerom and bannertool.

### Other tools

Already used the downloader? Run `python3 tools/build_rd.py --from-downloads` to [build from a partial download](docs/RD-DISTRIBUTION.md#updated-and-incomplete-downloads). For generated files stuck at 51/74, see [repair generated headers](docs/BUILD.md#repair-generated-headers).

The [build guide](docs/BUILD.md) covers program-only builds and shared assets. The [downloader](docs/RD-DISTRIBUTION.md), [manual import](docs/MANUAL-COURSE-DOWNLOADS.md) and [download links](docs/COURSE-DOWNLOAD-LINKS.md) are optional sources. The [manual build reference](docs/MANUAL-BUILD.md) documents the full legacy workflow.

## Installing and running

For a mapped build, copy the contents of `build/rd-slots/3ds/rd-3ds/` into a [prepared RD installation](docs/COURSES.md#install) at `sd:/3ds/rd-3ds/`. Keep the generated program and its slot packs together.

- **Homebrew Launcher** — Run `rd-3ds.3dsx`.
- **HOME Menu** — Install the matching CIA.

When updating, keep `rksys.dat`, `rdext.dat`, backups, license settings and personal Mii files.

## Controls

### Driving and items

| Action | Controls |
| --- | --- |
| Steer | Circle Pad left or right |
| Accelerate | Hold A |
| Brake or reverse | Hold B |
| Hop | Tap R |
| Drift | Hold R while turning |
| Ramp trick | Press R at the ramp’s edge |
| Directional trick | Y + Circle Pad or D-pad |
| Up trick | Y with the Circle Pad centered, D-pad up or ZR |
| Use or trail an item | Press L to use, hold L to trail |
| Throw forward or backward | Circle Pad up or down + L |
| Use items repeatedly | Hold ZL |
| Look behind | Hold X |
| Look around | C Stick |
| Toggle speedometer | Tap SELECT |
| Switch maps | Tap the lower screen in Free Roam or with touch switching enabled |
| Pause | START |

### Platform controls

Enable the corresponding [platform feature](#platform-features) first.

| Platform | Action | Controls |
| --- | --- | --- |
| SNES | Feather jump | Press L with a Feather |
| GBA | Red Shell trap | Hold the Circle Pad down and release a Red Shell |
| GCN | Giant Banana | Press L to use, hold L to trail |
| DS | Snaking | Steer out and back in twice during a kart drift. Repeat twice more for purple sparks with Purple Drift enabled. |
| Wii | Bike wheelie | D-pad up, ZR or Y with the Circle Pad centered |
| 3DS | Toggle first person | Hold SELECT |
| 3DS | Look up in first person | Push the Circle Pad fully up twice and hold on the second push |
| Switch | Purple Mini-Turbo | Drift until the sparks turn purple, then release R |
| Switch 2 | Charge Jump | Drive straight, hold R with the Circle Pad centered, then release R |
| Switch 2 | Midair trick | Press R while airborne |
| Switch 2 | Adjust orientation | In midair, tilt the Circle Pad and press R |
| Switch 2 | Wall Ride | Approach a wall after a charge jump or trick. Steer toward it to climb or away to descend. Press R to jump off. |
| Switch 2 | Pole spin | Graze a pole after a charge jump, midair trick or wall jump |
| Tour / RMX | Auto-Accelerate | Double-tap A while driving manually |

### Auto Drive and spectator cameras

| Action | Controls |
| --- | --- |
| Start with Auto Drive | Press SELECT on the final confirmation screen |
| Toggle Auto Drive in Free Roam | START → Auto Drive → A |
| Follow another racer | D-pad left or right |
| Return to your kart | D-pad up or down |
| Toggle first person | Hold SELECT with First Person enabled |
| Toggle cinematic view | Double-tap A in Auto Drive |
| Change camera shot | Press Y in cinematic view |
| Toggle HUD | Press B in cinematic view |

## Contributing

For bug reports, include your hardware or emulator, mode, course and steps to reproduce. Specify whether you tested the build or played the game.

Keep game assets, generated files, saves and system resources out of source changes. Preserve third-party license notices.

## Credits

### Development and tools

- **dudewhat** - original Mario Kart Wii 3DS port.
- **MiniBandit** - the continuation this project builds on.
- **Epic** - Redux and Retro Deluxe 3DS development.
- **DarthMDev**: Upstream drawing performance fix, race sound fixes and menu cadence
- **Codiak540**: Upstream performance testing and optimisation research (course-object detail distance, particle limit, performance log idea)
- **janedoemk3ds**: Upstream performance research with Codiak540 (lighter models, visibility culling, faster course drawing; PR #40 in repo mkw-3ds)
- **vabold / Kinoko** - Mario Kart Wii physics.
- **noclip.website** - BRRES model parsing.
- **LagoLunatic / gclib** - disc and texture utilities.
- **devkitPro, libctru and Citro3D** - Nintendo 3DS development and graphics libraries.
- **CFL contributors** - native Mii rendering support.
- **ogws and mkw decompilation projects** - original-behavior references.
- **Project CTR / makerom and bannertool contributors** - packaging tools.

See [LICENSE](LICENSE), [NOTICE](NOTICE) and [licenses/](licenses/) for
attribution and licensing, including unresolved original-port and CFL license
scopes. The root MIT text does not cover the whole snapshot. Mario Kart Wii is copyright Nintendo; this is
an unofficial fan project and is not affiliated with Nintendo.
