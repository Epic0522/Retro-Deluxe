# Map your courses

Retro Deluxe provides slots. You supply the files and choose where they go. A single race or battle arena is enough for a playable selection. Unassigned positions stay empty and require no download. The [downloader](RD-DISTRIBUTION.md) and [download links](COURSE-DOWNLOAD-LINKS.md) are optional. Only the files you assign go into your course pack.

## Make a slot table

Run these commands from the repository root with Python 3.11 or newer. On Windows you can use `py -3` in place of `python3`.

```sh
python3 tools/build_rd.py --init-slots
```

Open **`data/slots.csv`** in a spreadsheet or text editor. Keep the header and save as UTF-8 CSV. The tool refuses to overwrite an existing table.

1. Filter the **cup** column by platform, such as SNES, N64 or DS, or choose a battle cup. The table has 208 race positions in 52 cups, extra variants and 40 arena positions. One historical archive is reserved and omitted.
2. Put a path to a local Wii-format `.szs` or `.wbz` in **file**. Use a full path or a path relative to the CSV. Unzip any ZIP first. Choose racing courses for `dx` and arenas for `bt`.
3. Optionally enter a short **label** for the menu. The default is the filename without its extension. The menu font accepts printable ASCII for these labels. Paths can contain non-ASCII characters.
4. Leave unused file cells blank or remove those rows. **key** identifies the slot. Cup, position and variant are hints. To move a course, move its file and label to another row. A variant works even if its main position has no file.

A minimal table works too. Here `my-course.szs` is a placeholder for a local file under `data/tracks/`.

```csv
key,file,label
dx:11:0,tracks/my-course.szs,My Course
```

For an SZS already staged by the downloader, the relative path from the default table is `course-inputs/<filename>.szs`. The mapper accepts other compatible archives without requiring a downloader hash. The downloader still verifies its own inputs. Use only files you trust and have permission to use.

## Shared inputs

Use a prepared [RD workspace](BUILD.md#resource-prerequisites). Converting selected files needs the following items.

- Your US RMCE01 extraction at `data/extracted/`, including `Race/Common.szs` and the original `Race/Course/` directory for shared effects. Pass `--extracted PATH` to use an existing extraction elsewhere or `--disc PATH` to extract your own ISO or WBFS.
- The [build tools](../README.md#requirements), including Node.js, tex3ds and a host C++ compiler. WBZ decoding also uses Wiimms SZS Tools. Use `--wszst PATH` if needed. The first online run can install Python and exporter dependencies. It never fetches course files in slot mode.
- For the program, install the devkitPro 3DS toolchain and put the [matching generated inputs](../config/generated-inputs.json) under `build/generated/mkw/`. The [header repair step](BUILD.md#repair-generated-headers) checks 69 shared files. The mapper generates catalog, effect, lighting, bloom, solar shadow and map tables for your actual selection.

A source checkout and a disc alone cannot create all shared RD assets. Use `--pack-only` to convert the selected courses without the 3DS program inputs. This produces packs and matching headers under `build/rd-slot-pack/` for development. Run the normal slot build once the shared inputs are ready to produce the matching executable.

## Build

```sh
python3 tools/build_rd.py --slots data/slots.csv --check
python3 tools/build_rd.py --slots data/slots.csv
```

The check validates paths and program inputs. Run `python3 tools/build_rd.py --slots data/slots.csv --pack-only` to build just the course data and headers. The build checks archive contents, converts the selected models, lighting, maps and effects, then builds matching packs and a 3DSX. Add `--offline` once the Python environment, gclib and `build/export_brres.mjs` are ready. Use `--cia-art` as described in the [build guide](BUILD.md#rebuild-the-program) for an optional CIA.

With the default table in place you can also run **build.bat** or **build.command**. To maintain different sets, create another table with `--init-slots --slots data/other.csv` and build with `--slots data/other.csv`. Explicit stages like `--stage all` use the separate legacy workflow and ignore the default table.

## Build from downloader output

Run `python3 tools/build_rd.py --from-downloads` to map the playable files already staged under `data/course-inputs/`. For a different downloader output folder, append its path after `--from-downloads`. This leaves your CSV untouched. Missing slots stay empty, rejected files are listed, and at least one usable file is required. Use [compatibility mode](RD-DISTRIBUTION.md#updated-and-incomplete-downloads) for trusted revisions.

Both CSV and downloader builds write `sun.json` beside the generated headers in `build/rd-slots/` or `build/rd-slot-pack/`. The mapper reuses reviewed positions for matching source data and looks for a sun disk in the sky or an active sun object on custom courses. If the direction is missing or ambiguous, it picks a repeatable random direction based on the course data. Moving the same course to another slot keeps its direction.

## Install

Copy the contents of **`build/rd-slots/3ds/rd-3ds/`** into a copy of your matching RD installation at `sd:/3ds/rd-3ds/`. Keep the shared `menu.pak`, `race.pak`, `resources.pak`, Mii resources, audio and other shared media. You can omit `courses-0.pak` and `courses-1.pak`. Use only the `slots-*.pak` files from the same build as the program. Move any older slot packs aside before copying. For a CIA, install the matching program separately.

Keep personal files and backups outside the generated output directories. Changing a slot can change which course an existing record refers to. Back up your saves before switching sets.

## How empty positions work

- Time Trials, Free Roam and VS can use individual racing positions. Random selection skips empty positions. Grand Prix needs all four positions of one cup, with at least one eligible variant for each.
- Battle needs at least one assigned arena. A completely empty table builds a menu with no playable courses.
- Platform filters and driving features follow slot assignments. Extra variants share a position. The mapper skips old course previews and uses the newly baked map. Music and native course behavior still follow the slot. Course-specific patches from other archives do not transfer automatically.
- Fewer files reduce downloads and storage. Complex models, custom objects and unsupported archive features can still fail conversion or gameplay. Test each selection on the intended hardware.
