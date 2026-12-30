# Download courses by hand

**Optional catalog workflow.** For a partial build, [map local files to slots](COURSES.md). You can stop after obtaining your chosen files. The 443-file check applies only to the complete legacy catalog.

[Browse all 397 download links and filenames](COURSE-DOWNLOAD-LINKS.md) without running the downloader.

If you see HTTP 403, HTTP 429 or repeated timeouts, stop the automatic fetch with Ctrl+C. **Keep `data/course-inputs/`**. The importer checks files already there and leaves them in place. You can finish a few missing courses at a time.

Use the updated `tools/fetch_rd_courses.py` and [course manifest](../config/rd-release-courses.json) from the same checkout. Run commands in the project root with the build environment active. On Windows, use `python` in place of `python3` if needed.

Keep `vendor/gclib` on `PYTHONPATH` in this shell. A new shell may need one of these commands.

```sh
export PYTHONPATH="$PWD/vendor/gclib${PYTHONPATH:+:$PYTHONPATH}"
```

```powershell
$env:PYTHONPATH = "$PWD\vendor\gclib;$env:PYTHONPATH"
```

## 1. List the missing downloads

```sh
python3 tools/fetch_rd_courses.py --output data/course-inputs --manual-list build/manual-courses.html
```

Open **`build/manual-courses.html`** in your browser. The script builds this checklist locally. Use Ctrl+F or ⌘F to find a key from the log. To list just two keys, append `--keys dx:21:2 dx:22:1` to the command.

Create **`data/manual-courses/`** in your file manager. Click **Download** and save each file there using the exact **Save as** name, including the extension. Enable file extensions in Explorer to avoid names like `rd_dx_21_2.wbz.wbz`.

| Log key | Download | Save as |
| --- | --- | --- |
| `dx:21:2` | [Download WBZ](https://library.mkwiiki.org/scripts/download.php?id=15417) | `data/manual-courses/rd_dx_21_2.wbz` |
| `dx:22:1` | [Download WBZ](https://ct.wiimm.de/d/7791) | `data/manual-courses/rd_dx_22_1.wbz` |

- Keep WBZ files and ZIPs intact. Renaming a WBZ to SZS will fail. For a large ZIP, you can instead extract the exact member shown and save it as the destination SZS for that key, e.g. `rd_bt_28_0.szs`.
- Download a shared file once. For `dx:190:1`, save both `rd_dx_190_0.wbz` and `rd_dx_190_1_ai.wbz`.
- If you already have a finished SZS from the same release, put it in the manual folder as `rd_dx_21_2.szs` for `dx:21:2`, for example. It takes priority over the WBZ and must pass the same checks.
- If a link opens a web page, use its download button. Check **Source** for the pinned version. A saved error page or a different revision will fail. Respect access restrictions and wait if the host rate-limits you.

## 2. Import without network access

Complete [disc extraction](MANUAL-BUILD.md#1-prepare-the-workspace) and [WBZ decoder setup](RD-DISTRIBUTION.md#1-prepare-the-wbz-decoder) once.

If you use PowerShell and have not built the auto-add directory yet, run this once after extracting the disc and installing Wiimms SZS Tools.

```powershell
wszst autoadd --DEST build/auto-add data/extracted/Race/Course data/extracted/Race/Course/loser_demo.szs data/extracted/Race/Course/ring_mission.szs data/extracted/Race/Course/winningrun_demo.szs
```

To import just the two examples, run this command.

```sh
python3 tools/fetch_rd_courses.py --manual-dir data/manual-courses --output data/course-inputs --retail-courses data/extracted/Race/Course --autoadd build/auto-add --keys dx:21:2 dx:22:1
```

To import everything available, omit the key filter.

```sh
python3 tools/fetch_rd_courses.py --manual-dir data/manual-courses --output data/course-inputs --retail-courses data/extracted/Race/Course --autoadd build/auto-add
```

The importer decodes WBZ files with `wszst`, applies the required course edits, reads the selected ZIP members, copies 40 disc inputs and builds five variants from verified bases. By default only verified files enter `data/course-inputs/`, where the build expects them. Missing files produce errors without triggering online requests. Successful imports survive a partial run. Repeat step 1 to refresh the checklist. See [updated and incomplete downloads](RD-DISTRIBUTION.md#updated-and-incomplete-downloads) for trusted updates and building from a partial import.

## 3. Verify and resume the build

```sh
python3 tools/fetch_rd_courses.py --verify-only --output data/course-inputs
```

Wait for **`Verified 443/443 course inputs.`** before returning to [resource conversion](MANUAL-BUILD.md#2-convert-resources). A filtered check such as `2/2` covers only the selected keys. To resume automatic downloads later, run the [normal fetch command](RD-DISTRIBUTION.md#2-fetch-the-courses) without `--manual-dir`.

| Problem | What to check |
| --- | --- |
| `unrecognized arguments` | Update the checkout that contains the downloader. |
| `set --autoadd` or missing objects | Rebuild `build/auto-add` with the three demo archives in the decoder setup. Pass `--wszst` with the path to the executable if it is outside PATH. |
| Existing file failed verification | Check the Python environment first. If the file is wrong, move only that SZS out of `data/course-inputs/` and regenerate the list. The importer never replaces an existing file. |
| No downloads listed but verification is incomplete | Run the unfiltered import. Disc files and derived variants have no download links. Check `--retail-courses` and the base key for any remaining errors. |
