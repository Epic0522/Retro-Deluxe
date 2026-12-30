# Build Retro Deluxe

Start with [Map your courses](COURSES.md) to build from any subset of local files. The launcher reads `data/slots.csv` automatically. On a fresh checkout with no prepared headers it creates a blank table. Use `--init-slots` to create one explicitly. This step never downloads courses.

A fresh checkout still needs shared Wii resources, interface assets and generated headers. See [resource prerequisites](#resource-prerequisites). The sections below cover the original program and optional full-catalog stages.

## Repair generated headers

If a comparison reports **51/74**, keep the files that passed and the Wii converter outputs that had different sizes. The latter can still supply the data needed for RD. From the RD project root, point the launcher at your local Wii conversion workspace. It reads `include/mkw/` or `build/generated/mkw/`, the extracted font under `assets/race-ui/Font/`, and original billboard models under `assets/courses/`.

```sh
python3 tools/build_rd.py --stage headers --header-source "/path/to/Wii-workspace" --from-downloads
```

Omit `--header-source` if these inputs are already in this checkout. You can also point it at an existing generated directory containing `mkw/` or at the folder of headers itself. Missing source files still require the [corresponding converters](MANUAL-RESOURCE-STAGES.md). The launcher preserves replaced files under `build/previous-headers-*/` and installs verified results in `build/generated/mkw/`. The build runs this repair automatically. `--check` only reports status.

- **Slot builds** require 69 shared inputs. Use `--from-downloads` or `--slots data/slots.csv` on the headers command. No course archives are needed for this step. The slot build generates the catalog, effects, lighting, bloom, solar shadows and map data for your selection.
- **Original program** requires 74 inputs. Omit the slot option. The repair step regenerates reviewed shadow declarations, draw ranges and catalog metadata. It accepts the original lighting and bloom tables or regenerates and checks them against the 443 pinned inputs in `data/course-inputs/` and RMCE01 `data/extracted/Race/Common.szs`. Activate the project Python environment for regeneration. The original Wii tables cover only 42 archives.

## Rebuild the program

Install devkitARM, libctru and the devkitPro 3DS tools including picasso and 3dsxtool. The default SDK locations are `C:\devkitPro` and `/opt/devkitpro`. Set `DEVKITPRO` for other locations.

The repository includes a manifest of filenames and SHA-256 hashes. The 74 generated headers and includes themselves come from a matching local RD conversion. The course downloader does not generate them. If you have only the source checkout, read [Resource prerequisites](#resource-prerequisites) first.

1. Put the 74 generated RD files listed in [generated-inputs.json](../config/generated-inputs.json) under `build/generated/mkw/`. The compiler also looks in `include/mkw/`. Use `--headers PATH` for a different directory containing `mkw/`.
2. Run `python3 tools/build_rd.py --check` to check the SDK, source list and generated file hashes. Course and music counts only show which files are present.
3. Run `python3 tools/build_rd.py --stage program`. This works offline. The result is **`sd-card/3ds/rd-3ds/rd-3ds.3dsx`**. Use it with the matching RD SD resources.

The program build assembles and validates the shaders, builds Citro3D and CFL, compiles the 281 [program sources](MANUAL-PROGRAM-SOURCES.txt), then links the ELF and creates the 3DSX. Reruns reuse unchanged objects. Use `--jobs 2` on low-memory hosts.

For a CIA, prepare [HOME artwork](HOME-BANNER.md) first. Install makerom and supply a directory containing `icon.icn` and `banner.bnr`. Set the title version for your build.

```sh
python3 tools/build_rd.py --stage program --cia-art /path/to/production --cia-version 505
```

The CIA appears at `build/Mario-Kart-Retro-Deluxe.cia`. It still needs the SD resources. The script does not install anything on the console.

## Copy CFL_Res.dat with GodMode9

The build uses the shared Mii graphics archive from your own 3DS. This is separate from the CFL Tool model `IconBody.iqm`. If you already have a working copy, skip to step 5.

1. With [GodMode9](https://3ds.hacks.guide/godmode9-usage.html) already installed as a Luma3DS payload, hold **START** while powering on. Select **GodMode9** if the chainloader menu appears.
2. Open **[1:] SYSNAND CTRNAND** and browse to `title/0004009b/00010202/content/`. This is [shared data title 0004009B00010202](https://docs.mikage.app/Title_list/#0004009b-shared-data-archives).
3. Press **A** on the `.app` file, choose **NCCH image options…** → **Mount image to drive**, and open the mounted drive. Enter the **romfs** folder. If the title has multiple `.app` files, use the one containing `romfs/CFL_Res.dat`.
4. Highlight **CFL_Res.dat**, press **A** and select **Copy to 0:/gm9/out**. This only needs read access to NAND. Cancel any prompt to unlock NAND writing. Power off before removing the SD card.
5. On your computer, copy `SD:/gm9/out/CFL_Res.dat` to **`data/CFL_Res.dat`** in the project, creating `data/` if needed. Keep the filename unchanged.

To validate the file on its own, run the following command from the repository root. It checks all 20 sections and stages a copy in `build/native-mii-resource/mii/`. The launcher's `prepare` stage does this automatically.

```sh
python3 tools/stage_native_mii_resource.py data/CFL_Res.dat
```

If validation fails, check that you copied the individual file inside `romfs/`. Renaming an `.app` or `romfs.bin` file will fail.

## Prepare inputs for the optional full catalog

Use the [build requirements](../README.md#requirements). Put your own US RMCE01 revision 0 ISO or WBFS in `data/` and [your 3DS Mii resource](#copy-cfl_resdat-with-godmode9) at `data/CFL_Res.dat`. The launcher prompts for missing paths. If more than one image is present, select one with `--disc`. On Windows use `py -3` instead of `python3` if needed.

```sh
python3 tools/build_rd.py --stage prepare --disc "/path/to/Mario Kart Wii.iso" --cfl "/path/to/CFL_Res.dat"
```

This stage prepares the Python environment, checks the disc and native Mii resource, stages local music, generates the icon header, builds Wiimms auto-add and fetches and verifies the courses. It uses `asset/audio/` from this checkout. Use `--music /path/to/Retro-Deluxe-3DS-Music` for another folder containing `audio/`. Files must match the [music manifest](../config/rd-music.json).

The build fetches missing pinned gclib, CFL Tool and noclip dependencies as their stages need them. It installs Python requirements in `.venv` and runs `npm ci` for the exporters. Keep local changes outside `node_modules`. For offline builds, prepare those dependencies and the noclip patch first, then add `--offline`.

### Resume courses

For a mismatch on `dx:43:1` or `dx:192:0`, update the repository and retry the affected keys. Both WBZ files need a stage speed factor of 1.0 to match the original hashes.

```sh
python3 tools/build_rd.py --stage courses --keys dx:43:1 dx:192:0
```

If other downloads have changed, see [updated and incomplete downloads](RD-DISTRIBUTION.md#updated-and-incomplete-downloads). You can build a partial set directly with `python3 tools/build_rd.py --from-downloads`.

Keep `data/course-inputs/`. If the server throttles downloads, open `build/manual-courses.html` and follow the [manual download guide](MANUAL-COURSE-DOWNLOADS.md). The default course stage tries local files in `data/manual-courses/` first, then fetches remaining inputs online. Use `--manual-dir` to disable online course fetching or `--offline` to disable all dependency and course downloads.

```sh
python3 tools/build_rd.py --stage courses --offline --keys dx:21:2 dx:22:1
python3 tools/build_rd.py --stage courses --jobs 1
```

Use `--wszst /path/to/wszst` if the decoder is outside PATH. A filtered run covers only the selected keys. Only the full legacy conversion requires 443 verified inputs.

## Resource prerequisites

Use the [manual resource reference](MANUAL-RESOURCE-STAGES.md) and [conversion guide](MANUAL-BUILD.md#2-convert-resources) for operations that require separate inputs. The old bulk converters for the Wii base, drivers and vehicles are absent from this release.

### Where to put the inputs

Paths are relative to the repository root. This table covers the launcher's main checks. Individual converters also require the assets listed in the [resource reference](MANUAL-RESOURCE-STAGES.md).

| Input | Expected location |
| --- | --- |
| US disc and native Mii resource | One `.iso` or `.wbfs` in `data/` and `data/CFL_Res.dat` |
| Local music | `asset/audio/rd/` and `asset/audio/tracks/`. This checkout includes the 499 files. |
| CFL Tool model | The launcher fetches it during online preparation. For offline use, place [IconBody.iqm](https://github.com/Epic0522/cfl-tool-archive/blob/e75c8add3b91da024b1d6d50c24dd8dea28a6e0e/data/IconBody.iqm) in `vendor/cfl-tool/data/`. |
| Course files | Put manual downloads in `data/manual-courses/`. The importer writes verified SZS files to `data/course-inputs/`. |
| Generated program files | `build/generated/mkw/` or `include/mkw/`. For example, the manifest entry `mkw/course_catalog.hpp` goes at `build/generated/mkw/course_catalog.hpp`. |
| Original Wii base | `sd-card/3ds/rd-3ds/race.pak` must match [wii-stock-assets.json](../project/wii-stock-assets.json). Keep it separate from the final RD pack. |
| Roster and garage | `sd-card/3ds/rd-3ds/models/roster.json` and `sd-card/3ds/rd-3ds/models/garage.json` with their converted models |
| Driver effects and battle balloons | `build/driver-effects/receipt.json` and `build/battle-balloon-assets/receipt.json` with their asset files |
| Maps and effects | `build/rd-maps/<content>.json` and `build/rd-effects/<content>/course-effects.json` with their textures and banks. For `dx:21:2`, use `rd_dx_21_2` for `<content>`. |
| Interface and remaining resources | `build/rd-labels/receipt.json`, `build/rd-cups/receipt.json` and their textures, plus `build/loose-resources/{Race,models,textures}/` |

### What each stage does

| Stage | Required local work | What the script does |
| --- | --- | --- |
| `convert` | Prepare the [stock Wii assets](../project/wii-stock-assets.json), including the original `race.pak`, model lists, roster, garage, driver effects and battle balloon receipts. Supply RD maps and effect banks for non-stock courses. | Checks course inputs, bundles exporters, unpacks common assets and fonts, prepares audio and start lines, cooks the playable courses and generates catalog, map and race data. |
| `headers` | Supply Wii conversion outputs or existing RD headers. | Repair shared or original program tables. |
| `pack` | Finish the interface, racer LOD, Mii, preview and other resource stages. Prepare [loose resources](MANUAL-BUILD.md#3-pack-the-sd-resources). | Packs the menu, race assets and overlays, both course bundles and loose resources into five files in `build/rd-packs/`. |
| `all` | Supply all of the above and the generated program inputs. | Runs preparation, conversion, compilation and packing, then stages the program, five packs and loose media under `build/rd-sd/3ds/rd-3ds/`. This end-to-end path still needs full validation. |

```sh
python3 tools/build_rd.py --stage all
```

Explicit stages run independently of the slot table. Without a table, the launcher can rebuild a prepared program. Only explicit resource stages request catalog downloads. Use a dedicated checkout for the full conversion since it regenerates files under `include/mkw/` and `sd-card/`.
