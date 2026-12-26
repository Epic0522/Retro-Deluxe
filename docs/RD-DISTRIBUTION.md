# Course downloader

Start in the project root after [extracting the disc](MANUAL-BUILD.md#1-prepare-the-workspace). Keep the virtual environment active. Use a fresh `data/course-inputs` directory for the first build.

## 1. Prepare the WBZ decoder

Install [Wiimms SZS Tools](https://szs.wiimm.de/wszst/). Build its auto-add directory once from your RMCE01 extraction. The three demo archives supply extra objects and lighting.

```sh
export PYTHONPATH="$PWD/vendor/gclib${PYTHONPATH:+:$PYTHONPATH}"
disc="$PWD/data/extracted/Race/Course"
wszst autoadd --DEST "$PWD/build/auto-add" "$disc" \
  "$disc/loser_demo.szs" "$disc/ring_mission.szs" "$disc/winningrun_demo.szs"
```

## 2. Fetch the courses

For **ARC DK Jungle** (also shown as **GP DK Jungle**), set `DX_TRACKS` to your local Mario Kart Wii Deluxe X `mkwdx/Tracks` directory. The tool checks `191.szs` against the pinned course contents. A verified `data/course-inputs/rd_dx_191_0.szs` can also be reused without this option.

```sh
python3 tools/fetch_rd_courses.py --output data/course-inputs \
  --dx-tracks "$DX_TRACKS" --retail-courses "$disc" --autoadd build/auto-add --jobs 3
```

The default set contains **443 inputs**. The tool downloads 397 from public releases, copies 40 from your disc and one from Deluxe X, then creates five five-lap variants from verified base courses. It checks each archive before installing it. Music is supplied separately.

## 3. Check the result

```sh
python3 tools/fetch_rd_courses.py --verify-only --output data/course-inputs
```

Continue with [resource conversion](MANUAL-BUILD.md#2-convert-resources) when the last line reads `Verified 443/443 course inputs.`

| Task | How |
| --- | --- |
| List names, keys and sources offline | `python3 tools/fetch_rd_courses.py --list` |
| Try two courses first | Append `--keys dx:11:0 dx:161:0` to the fetch command. |
| Resume or retry | Repeat the fetch command. Verified files stay in place. Reduce `--jobs` to 1 if the server throttles requests. |
| Check one local file | Add `--keys dx:0:1` to the verification command. This checks `data/course-inputs/rd_dx_0_1.szs`. |
| Fix a mismatch | Move the reported file aside. Fetch that key again or obtain the exact version from the [source manifest](../config/rd-release-courses.json). |
| Locate a missing decoder | Pass `--wszst /path/to/wszst`. If a WBZ needs missing objects, rebuild auto-add with all three demo archives. |

Verification accepts a matching decoded U8 hash or identical file paths and contents. Some inputs need source-specific lap, speed, checkpoint or object fixes. The downloader applies those before checking the result. The legacy Tokyo Blur Dynamic archive (`dx:161:0`) is downloaded and verified but never converted or packed. The playable Dynamic version is `dx:161:5`. This leaves **442 packaged entries**. Two historical Ancient Lake entries marked `package-only` are excluded by default.
