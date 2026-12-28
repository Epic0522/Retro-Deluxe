<p align="center">
  <img src="tools/release/artwork/logo.png" alt="Mario Kart Retro Deluxe" width="460">
</p>

# Retro Deluxe

Retro Deluxe brings [Mario Kart Wii 3DS Redux](https://github.com/Epic0522/MarioKartWii-3DS-Redux) to courses from across the Mario Kart series.

**Offline play only.** Requires a New Nintendo 3DS family system.

[Course list](docs/COURSES.md) | [Platform features](#platform-features) | [Controls](#controls) | [Build guide](#building) | [Course credits](docs/COURSE-CREDITS.md)

## Features

- **Courses.** 52 cups, 208 tracks and 40 battle arenas. The [443-entry catalog](docs/COURSES.md) includes alternate layouts and one download-only archive. Filter by platform or version.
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

### Build launcher

Double-click [build.bat](build.bat) on Windows or [build.command](build.command) on macOS. On Linux run `sh build.command`. See the [launcher guide](docs/BUILD.md) for offline builds and individual stages.

To rebuild the 3DSX, install Python 3.11+ and the devkitPro 3DS toolchain, then provide the [74 generated RD files](config/generated-inputs.json). These files are absent from a fresh checkout. Run `python3 tools/build_rd.py --check` to list missing program inputs. For a full SD build, check the [required resource paths](docs/BUILD.md#resource-prerequisites) before downloading courses.

### Requirements

- Your own US Mario Kart Wii disc image (RMCE01, ISO or WBFS) and [`CFL_Res.dat` from your own 3DS](docs/BUILD.md#copy-cfl_resdat-with-godmode9).
- Local music in `asset/audio/` or a separate `Retro-Deluxe-3DS-Music` folder with the [499 listed audio files](config/rd-music.json).
- Python 3.11+, Node.js, npm, Git, FFmpeg, a host C/C++ compiler, Wiimms SZS Tools, devkitARM, libctru, picasso, tex3ds and 3dsxtool. CIA builds also need makerom and bannertool.

### Manual steps

1. [Prepare the workspace and extract the disc](docs/MANUAL-BUILD.md#1-prepare-the-workspace).
2. [Fetch and verify 443 course inputs](docs/RD-DISTRIBUTION.md) or [import manual downloads](docs/MANUAL-COURSE-DOWNLOADS.md). [All 397 download links](docs/COURSE-DOWNLOAD-LINKS.md). The legacy Tokyo Blur Dynamic archive is download-only.
3. [Convert resources](docs/MANUAL-BUILD.md#2-convert-resources).
4. [Pack the SD resources](docs/MANUAL-BUILD.md#3-pack-the-sd-resources).
5. [Build the 3DSX](docs/MANUAL-BUILD.md#4-compile-the-game).
6. [Build the CIA](docs/MANUAL-BUILD.md#5-optional-cia) (optional).

## Installing and running

Copy `sd-card/3ds/rd-3ds/` to `sd:/3ds/rd-3ds/`. Both launch methods require these files.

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

### Course authors

[Full credits by course and version](docs/COURSE-CREDITS.md) cover all 403 racing layouts and 40 battle arenas. Thanks to the Mario Kart Wii Deluxe and Retro Rewind teams for their course collections and to the MKWiiki Library and Wiimm for cataloguing the releases.

-Frax-, acaruso, AltairYoshi, AndyK, Atlas, BBO214, Bear, Betelrama, Brawlboxgaming, Bri, Bruh de la Boi, bugsy, Cats4Life, ChaosShadow23, Cotni, cpFusion, CrazyManRick, Crile, CyrusTheYoshi, D-Turnip, Darkmario957, DarkyBenji, Demonz, Destiney13131vr, Diego Vapy, DJ Lowgey, Dylanmario, Ermelber, FJRoyet, Flint, Fraz, Fuffina, FunkyDude15, FunkyRacer, Gabriela, Golden RS, Hyruyoshi, Iggy Ze Koopa, ISwearChris, James, Jasperr, Jaunn666, JealCat, JorisMKW, Josei, KaneTheSnowman, KantoEpic, kHacker35000vr, King Boo Gaming, Kozakura, LTC 91, Luca, maczkopeti, MikuMK, Mr. Brian, MrFluffy, MrKoeikoei, MysterE99, Mystora, NiAlBlack, Nintendo, Numerosity, ordartz, Outlaw Runner, Paratroopa3, PlayersPurity, Pointy Pighead Games, Quajeek99, Questorian, Retrostyle12, Riidefi, Ro, Saiveeon, SamanthaMK, ScyHigh, SeaOfPixels, Seeky, Skipper93653, Slimeserver, Sniki, Squadaloo, SquireTurnbolt, Strobenz, sup3rsmash8, Super-Daisy55, SuperMario64DS, TacoJosh, TailsCraft, the_j_d0c, TheBeefBai, TheGamingBram, Toadette Hack Fan, Tock, Torran, UltraWario, Vanillavaquita, Velo, Waltz, Wexos, xBlue98, xMeap826, Yoshidude4, Zachruff, Zeraora, zilly, ZPL.

See [LICENSE](LICENSE), [NOTICE](NOTICE) and [licenses/](licenses/) for
attribution and licensing, including unresolved original-port and CFL license
scopes. The root MIT text does not cover the whole snapshot. Mario Kart Wii is copyright Nintendo; this is
an unofficial fan project and is not affiliated with Nintendo.
