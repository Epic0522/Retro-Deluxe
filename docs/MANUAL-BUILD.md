# Manual build

**Optional catalog workflow.** For a partial build, [map local files to slots](COURSES.md). You can stop after obtaining your chosen files. The 443-file check applies only to the complete legacy catalog.

For a prepared workspace, use the [build launcher](BUILD.md) to compile the program in one step.

Run from the **Retro Deluxe source package** in a writable directory. Commands use a POSIX shell. Replace `/external` with your own input directory. Keep the disc, extracted data, native Mii files and builds out of source control.

## 1. Prepare the workspace

Install devkitARM, libctru, picasso, 3dsxtool, tex3ds, Python 3, Node.js, npm, FFmpeg, Git, a host C/C++ compiler and Wiimms SZS Tools. Put the executables on PATH. Use the versions in [dependencies.json](../dependencies.json) and [toolchain.lock.json](../tools/release/toolchain.lock.json).

Keep the bundled Kinoko, Citro3D and CFL patches. Place the pinned noclip.website and gclib checkouts under `vendor/noclip` and `vendor/gclib`. Apply `patches/noclip-brres.patch` to noclip.

For the 3DS Mii resources, [copy `CFL_Res.dat` with GodMode9](BUILD.md#copy-cfl_resdat-with-godmode9) to `data/CFL_Res.dat` in this checkout.

For Mii portraits, download [IconBody.iqm](https://github.com/Epic0522/cfl-tool-archive/blob/e75c8add3b91da024b1d6d50c24dd8dea28a6e0e/data/IconBody.iqm) from the [CFL Tool archive](https://github.com/Epic0522/cfl-tool-archive) and save it as `vendor/cfl-tool/data/IconBody.iqm`. The generator verifies the file against `icon_body_sha256` in `dependencies.json`. You can also use an existing checkout or extracted snapshot.

For automated downloads, use `cfl_tool.url` and `cfl_tool.commit`. The `upstream_url` and `upstream_commit` fields identify [jamesrhg’s original CFL Tool](https://github.com/jamesrhg/cfl-tool) for attribution.

To keep the snapshot outside the source tree, use the following command in place of the native Mii icon generation step in [the resource stages](MANUAL-RESOURCE-STAGES.md). Point it at the extracted directory containing `data/`.

```sh
python3 tools/generate_native_icon.py --cfl-tool /external/cfl-tool
```

```sh
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r requirements.txt
npm ci --no-audit --no-fund
mkdir -p build sd-card/3ds/rd-3ds/mii
python3 tools/extract_disc.py /external/RMCE01.iso data/extracted --list-only
python3 tools/extract_disc.py /external/RMCE01.iso data/extracted --prefix Race/ --prefix Scene/ --prefix sound/ --prefix thp/ --prefix Boot/ --prefix rel/
python3 tools/stage_native_mii_resource.py data/CFL_Res.dat
cp build/native-mii-resource/mii/CFL_Res.dat sd-card/3ds/rd-3ds/mii/
```

Check the game ID in `data/extracted/disc-files.json`. Use **RMCE01**. WBFS is also supported. [Fetch and verify the courses](RD-DISTRIBUTION.md) or [import manual downloads offline](MANUAL-COURSE-DOWNLOADS.md) before continuing.

## 2. Convert resources

Set `game` to the local SD staging folder. Use the two music directories under `asset/audio/` or copy them from the separate music package. The [music manifest](../config/rd-music.json) lists 499 files, including the looping title theme at `audio/rd/title.brstm`. Stock streams and sound effects come from the disc.

```sh
game=sd-card/3ds/rd-3ds
mkdir -p "$game/audio"
cp -R asset/audio/tracks asset/audio/rd "$game/audio/"
python3 tools/unpack_szs.py data/extracted/Race/Common.szs assets/common
python3 tools/unpack_szs.py data/extracted/Scene/UI/Font.szs assets/race-ui/Font
node tools/bundle_cooker.mjs tools/export_brres.ts
python3 tools/generate_startline_policy.py
```

| Order | Inputs and outputs |
| --- | --- |
| Wii assets | Use the [resource stage reference](MANUAL-RESOURCE-STAGES.md) for common objects, drivers, karts, menu, sound and native Mii. Prepare the original Wii `race.pak` and associated maps and effects before stock course reuse. The expected inputs are in `project/wii-stock-assets.json`. |
| RD courses | Run the course commands below. Each key resolves to a verified file in `data/course-inputs/`. The cooker writes models, object lists and native course files under `$game`. |
| Maps and effects | Prepare `build/rd-maps/<content>.json` and its textures, then `build/rd-effects/<content>/course-effects.json` and its banks. Use the map and race effect tools in the resource reference. Run `python3 tools/configure_rd_maps.py` after all maps exist. |
| Interface | Prepare RD title, labels, cup icons and loading art using the corresponding `cook_rd_*` converters. Assemble preview movies with `tools/assemble_course_previews.py`. Keep movies and audio loose. |

One reserved archive is verified but skipped during full conversion. Check per-course receipts under `build/rd-courses/` for missing inputs.

```sh
python3 tools/cook_retro_deluxe.py --keys dx:11:0 --jobs 1
python3 tools/cook_retro_deluxe.py --keys all --jobs 4
python3 tools/configure_retro_deluxe.py
```

## 3. Pack the SD resources

Use a clean staging tree. Keep the original Wii base pack available until stock conversion finishes. Run these after the relevant conversion stages, including the driver and battle resources required by `resource_manifest.py`.

```sh
python3 tools/pack_menu_assets.py --output build/base-menu.pak
python3 tools/pack_rd_shared.py --base build/base-menu.pak --output "$game/menu.pak"
python3 tools/resource_manifest.py > build/runtime-files.json
python3 tools/pack_race_assets.py build/runtime-files.json build/race.pak --exclude-menu "$game/menu.pak"
python3 tools/pack_rd_courses.py --keys all
python3 tools/pack_rd_sd.py courses
# Stage remaining assets as described below before running this command.
python3 tools/pack_rd_sd.py resources --root build/loose-resources
```

Before packing resources, copy the remaining converted assets into `build/loose-resources/{Race,models,textures}/`, preserving their relative paths. Include course SZS and list files required at runtime. Omit geometry already in the course packs and assets already in menu or race packs to avoid exceeding the archive size limit.

Apply any racer LOD and Mii overlays with `pack_racer_lod.py` and `pack_mii_racers.py` before copying the final `race.pak`. The last two commands write `courses-0.pak`, `courses-1.pak` and `resources.pak` to `build/rd-packs/`. Copy these alongside `menu.pak` and `race.pak` in the game directory. Only pack clean converted inputs. Keep any files opened directly by the game alongside the archives.

## 4. Compile the game

After generating the menu and Lakitu headers under `build/generated/mkw/`, prepare the additional race graphics.
Use `assets/common/` from Race/Common and the extracted `assets/race-ui/Font/kart_kanji_font.brfnt`.
Run this before collecting generated headers.

```sh
node tools/bundle_cooker.mjs tools/export_brres.ts
node tools/bundle_cooker.mjs tools/export_driver.ts
node tools/bundle_cooker.mjs tools/export_joints.ts
python3 tools/cook_race_extras.py --out build/generated/mkw
```

Generate the [external headers](../config/generated-inputs.json) with their respective converters. Keep the supplied RD cup order and catalog slot numbers. Do not mix in headers from Redux or a different course set.

```sh
python3 -c 'from pathlib import Path as P; from tools.mii_shader import variant; P("build/mii.v.pica").write_text(variant(P("src/mkw.v.pica").read_text()))'
picasso -o build/game.shbin src/mkw.v.pica src/effect.v.pica build/mii.v.pica
python3 -c 'from pathlib import Path as P; from tools.shader_outputs import check_binary; b=P("build/game.shbin").read_bytes(); check_binary(b); P("build/shader_data.hpp").write_text("#pragma once\n#include <cstdint>\nalignas(4) static const uint8_t mkw_shader[]={"+",".join(map(str,b))+"};\n")'
```

Compile the Citro3D and CFL C sources using [library flags](MANUAL-LIBRARY-FLAGS.json) and archive each with `arm-none-eabi-ar rcs`. CFL needs its own `source/vshader.v.pica` assembled and converted to `vshader_shbin.h` with `vshader_shbin` and `vshader_shbin_size`.

Compile each of the [281 program sources](MANUAL-PROGRAM-SOURCES.txt) to a separate object, keeping subdirectories to avoid filename collisions. Example for one file, with generated headers under `build/generated/mkw/` and both libraries under `build/`:

```sh
arch="-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft"
arm-none-eabi-g++ $arch -std=gnu++23 -O2 -g -ffp-contract=off \
  -mword-relocations -ffunction-sections -fdata-sections -fno-exceptions \
  -fno-rtti -fcheck-new -fno-strict-aliasing -D__3DS__ -DREVOLUTION \
  -DMKW_RELEASE -DKINOKO_QUIET -Ivendor/kinoko/include -Ivendor/kinoko/source \
  -Ibuild/generated -Iinclude -Ivendor/cfl-mii/include -Ivendor/citro3d/include \
  -I"$DEVKITPRO/libctru/include" -Ibuild -c src/animation.cpp -o build/animation.o
```

List the object paths in `build/objects.rsp`, one quoted path per line, then link and convert the ELF.

```sh
arm-none-eabi-g++ $arch -flto=auto -O2 -g -ffp-contract=off -specs=3dsx.specs \
  -Wl,--gc-sections -Wl,--wrap=linearAlloc -Wl,--wrap=linearMemAlign \
  -Wl,--wrap=linearRealloc -Wl,--wrap=linearGetSize -Wl,--wrap=linearFree \
  -Wl,--wrap=linearSpaceFree -Wl,--wrap=fopen @build/objects.rsp \
  build/libCFL.a build/libcitro3d.a -L"$DEVKITPRO/libctru/lib" -lctru -lm -o build/rd-3ds.elf
3dsxtool build/rd-3ds.elf "$game/rd-3ds.3dsx"
```

## 5. Optional CIA

Prepare the [HOME icon and banner](HOME-BANNER.md). The external-SD title uses product code `CTR-P-RDX3` and Title ID `000400000F4B5900`. Remove the RomFS section from a working copy of the template. The example uses title version 505.

```sh
sed '/^RomFs:$/{N;d;}' tools/release/mkw-3ds.rsf > build/external-sd.rsf
makerom -f cia -target t -exefslogo -elf build/rd-3ds.elf -rsf build/external-sd.rsf \
  -icon /external/home-banner/production/icon.icn -banner /external/home-banner/production/banner.bnr \
  -ver 505 -DAPP_REMASTER=0 -o build/Mario-Kart-Retro-Deluxe.cia
```

Check the Title ID and TMD version before installing. [Copy the SD resources](../README.md#installing-and-running) even when using the CIA.

The full clean-disc process remains unverified. Stock asset matching, course-specific maps and effects, preview inputs and generated headers require manual checks.
