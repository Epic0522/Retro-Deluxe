"""Run with python3 tools/tests/test_fetch_rd_updates.py. No game data or downloads."""
import hashlib
import io
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import fetch_rd_courses as fetch


def u8(files):
    """Small flat U8 fixture, without requiring the converter environment."""
    names = bytearray(b"\0")
    records = []
    for name, data in files.items():
        records.append((len(names), data))
        names.extend(name.encode() + b"\0")
    count = 1 + len(records)
    size = count * 12 + len(names)
    raw = bytearray(32 + size)
    struct.pack_into(">4sIII", raw, 0, fetch.U8_MAGIC, 32, size, len(raw))
    struct.pack_into(">III", raw, 32, 1 << 24, 0, count)
    raw[32 + count * 12:] = names
    for i, (name, body) in enumerate(records, 1):
        struct.pack_into(">III", raw, 32 + 12 * i, name, len(raw), len(body))
        raw.extend(body)
    return bytes(raw)


def fixture():
    tags = b"KTPT ENPT ENPH ITPT ITPH CKPT CKPH GOBJ POTI AREA CAME JGPT CNPT MSPT STGI".split()
    header = 16 + 4 * len(tags)
    kmp = bytearray(header)
    for i, tag in enumerate(tags):
        length = {b"KTPT": 28, b"CKPT": 20, b"STGI": 12}.get(tag, 0)
        struct.pack_into(">I", kmp, 16 + 4 * i, len(kmp) - header)
        kmp.extend(struct.pack(">4sHH", tag, int(bool(length)), 0) + bytes(length))
    struct.pack_into(">4sIHH", kmp, 0, b"RKMD", len(kmp), len(tags), header)
    kmp[-12] = 3
    kcl = struct.pack(">4I", 60, 72, 84, 116) + bytes(104)
    model = bytearray(104) + struct.pack(">4sII", b"MDL0", 12, 11) + b"3DModels(NW4R)\0course\0"
    struct.pack_into(">4sHHIHH4sI", model, 0, b"bres", 0xfeff, 0, len(model), 16, 2, b"root", 88)
    for base, name, target in [(24, 116, 64), (64, 131, 104)]:
        struct.pack_into(">II", model, base, 40, 1)
        struct.pack_into(">II", model, base + 32, name - base, target - base)
    return {"course.kmp": kmp, "course.kcl": kcl, "course_model.brres": model}


class CourseUpdates(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.output = Path(temp.name) / "output"
        self.manual = Path(temp.name) / "manual"
        self.manual.mkdir()
        self.name = "rd_dx_192_0.szs"
        self.path = self.manual / self.name
        self.archive = u8(fixture())
        self.path.write_bytes(self.archive)
        self.row = next(row for row in fetch.load_manifest(fetch.MANIFEST) if row["key"] == "dx:192:0")

    def run_fetch(self, *args, key="dx:192:0"):
        return subprocess.run([sys.executable, str(Path(fetch.__file__)), "--output", str(self.output),
                               "--keys", key, *args], capture_output=True, text=True)

    def test_wbz_uses_explicit_normal_speed_before_strict_check(self):
        # These downloads have STGI 0000. Both pinned U8s have 3f80 (1.0).
        rows = {r["key"]: r for r in fetch.load_manifest(fetch.MANIFEST)}
        self.output.mkdir()
        args = SimpleNamespace(output=self.output, verify_only=False, manual_list=None, manual_dir=None,
                               autoadd=self.manual, wszst=sys.executable, allow_updated_courses=False)
        def decode(command, cwd, **kwargs):
            self.assertIn("--speed-mod", command)
            self.assertEqual(float(command[command.index("--speed-mod") + 1]), 1.0)
            (cwd / "course.szs").write_bytes(self.archive)
        for key, track in (("dx:192:0", 19304), ("dx:43:1", 14859)):
            with self.subTest(key=key):
                self.assertEqual(rows[key]["source"]["id"], track)
                row = dict(rows[key], u8_sha256=hashlib.sha256(self.archive).hexdigest())
                with patch.object(fetch, "fetch_wbz"), patch.object(fetch.subprocess, "run", side_effect=decode):
                    self.assertEqual(fetch.stage(row, args), (key, "staged and verified", True))

    def test_remote_zip_retries_ignored_ranges_without_reading_whole_zip(self):
        url = "https://example.org/course.zip"
        def response(status, block):
            stream = io.BytesIO(bytes(64))
            stream.geturl = lambda: url
            stream.status = status
            stream.headers = {"Content-Range": block}
            if status == 200:
                stream.read = lambda *args: self.fail("received a full archive instead of a range")
            return stream
        samples = [response(200, ""), response(206, "bytes 64-127/200"), response(206, "bytes 0-63/200")]
        with patch.object(fetch, "urlopen", side_effect=samples) as get:
            with fetch.RemoteZip(url) as archive:
                self.assertEqual(archive.size, 200)
            self.assertEqual(get.call_count, 3)
        with patch.object(fetch, "urlopen", side_effect=[response(200, "") for _ in range(3)]):
            with self.assertRaisesRegex(OSError, "missing Content-Range"):
                fetch.RemoteZip(url)

    def test_waiting_message_names_active_key_and_keeps_the_job(self):
        from contextlib import redirect_stdout
        from threading import Event
        started, release = Event(), Event()
        real_wait = fetch.wait

        def blocked(row, args):
            started.set()
            if not release.wait(5):
                raise AssertionError("timed out waiting for progress report")
            return row["key"], "verified existing file", True

        def timeout(pending, **kwargs):
            self.assertTrue(started.wait(5))
            self.assertEqual(kwargs["timeout"], 30)
            if not release.is_set():
                return set(), set(pending)
            return real_wait(pending, **kwargs)

        class Capture(io.StringIO):
            def write(self, text):
                if "Waiting for: dx:43:1" in text:
                    release.set()
                return super().write(text)

        argv = ["fetch_rd_courses.py", "--verify-only", "--output", str(self.output), "--keys", "dx:43:1"]
        with patch.object(sys, "argv", argv), patch.object(fetch, "stage", blocked), \
                patch.object(fetch, "wait", timeout), redirect_stdout(Capture()) as log:
            self.assertEqual(fetch.main(), 0)
        self.assertIn("Finished 0/1. Waiting for: dx:43:1", log.getvalue())
        self.assertIn("Verified 1/1 course inputs.", log.getvalue())

    def test_existing_and_manual_updates_are_opt_in(self):
        result = self.run_fetch("--manual-dir", str(self.manual))
        self.assertEqual(result.returncode, 1)
        self.assertIn("Course contents mismatch", result.stdout)
        self.assertFalse((self.output / self.name).exists())
        result = self.run_fetch("--manual-dir", str(self.manual), "--allow-updated-courses")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("WARNING", result.stdout)
        self.assertIn("0 verified, 1 updated", result.stdout)
        report = json.loads((self.output / "rd-course-updates.json").read_text())
        self.assertEqual(report["decoded_u8_sha256"], {"dx:192:0": hashlib.sha256(self.archive).hexdigest()})
        self.assertEqual(self.run_fetch("--verify-only").returncode, 1)
        self.assertEqual(self.run_fetch("--verify-only", "--allow-updated-courses").returncode, 0)
        checklist = self.manual / "missing.html"
        self.assertEqual(self.run_fetch("--manual-list", str(checklist), "--allow-updated-courses").returncode, 0)
        self.assertIn("--allow-updated-courses", checklist.read_text())
        self.assertIn("Accepted updates", checklist.read_text())
        self.path.write_bytes(b"broken")
        result = self.run_fetch("--manual-dir", str(self.manual), "--allow-updated-courses")
        self.assertEqual(result.returncode, 0)
        self.assertEqual((self.output / self.name).read_bytes(), self.archive)

    def test_sparse_downloads_ignore_reserved_invalid_and_unmapped_files(self):
        from rd_slots import downloaded, verify_downloads
        for key in ('dx_161_0', 'dx_11_0', 'other'):
            (self.manual / ('rd_' + key + '.szs')).write_bytes(b'corrupt')
        selected = downloaded(self.manual)
        self.assertEqual(set(selected), {'dx:11:0', 'dx:192:0'})
        with self.assertRaisesRegex(ValueError, 'No usable'):
            verify_downloads(selected, False)
        self.assertEqual(set(verify_downloads(selected, True)), {'dx:192:0'})
        self.assertEqual(self.path.read_bytes(), self.archive)

    def test_original_content_matches_without_compatibility_mode(self):
        pinned = dict(self.row, u8_sha256=hashlib.sha256(self.archive).hexdigest())
        self.assertIsNone(fetch.check_course(self.path, pinned))
        pinned = dict(self.row, members_sha256=fetch.member_sha256(self.archive))
        self.assertIsNone(fetch.check_course(self.path, pinned, allow_updated=True))

    def test_partial_input_failure_is_reported_without_overwriting(self):
        self.output.mkdir()
        path = self.output / self.name
        path.write_bytes(b"an invalid archive")
        result = self.run_fetch("--manual-dir", str(self.manual), "--allow-updated-courses")
        self.assertEqual(result.returncode, 1)
        self.assertIn("Failed keys: dx:192:0", result.stdout)
        self.assertEqual(path.read_bytes(), b"an invalid archive")

    def test_retail_and_exact_patch_inputs_remain_pinned(self):
        for key in ("dx:6:0", "dx:30:2", "dx:96:1", "dx:190:1", "dx:161:0"):
            row = next(row for row in fetch.load_manifest(fetch.MANIFEST) if row["key"] == key)
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "contents mismatch"):
                fetch.check_course(self.path, row, allow_updated=True)

    def test_missing_truncated_and_malformed_inputs_rejected(self):
        files = fixture()
        for name in files:
            bad = dict(files)
            del bad[name]
            for candidate in (bad, {**files, name: bytes(len(files[name]))}):
                self.path.write_bytes(u8(candidate))
                with self.subTest(name=name), self.assertRaisesRegex(ValueError, name):
                    fetch.check_course(self.path, self.row, allow_updated=True)
        self.path.write_bytes(u8({**files, "../escape": b"not a safe filename"}))
        with self.assertRaisesRegex(ValueError, "Invalid U8 member"):
            fetch.check_course(self.path, self.row, allow_updated=True)
        files["course_model.brres"] = files["course_model.brres"].replace(b"3DModels", b"notModel")
        self.path.write_bytes(u8(files))
        with self.assertRaisesRegex(ValueError, "Missing course_model.brres model dictionary"):
            fetch.check_course(self.path, self.row, allow_updated=True)

    def test_full_batch_counts_changed_and_missing_inputs_separately(self):
        self.output.mkdir()
        rows = []
        for index in range(443):
            key = f"dx:{index + 1000}:0"
            row = dict(self.row, key=key)
            if index < 434:
                row["u8_sha256"] = hashlib.sha256(self.archive).hexdigest()
            rows.append(row)
            path = self.output / (fetch.course_stem(key) + ".szs")
            path.write_bytes(self.archive)
        manifest = self.manual / "manifest.json"
        manifest.write_text(json.dumps({"schema": 1, "courses": rows}))
        command = [sys.executable, str(Path(fetch.__file__)), "--output", str(self.output),
                   "--manifest", str(manifest), "--verify-only"]
        strict = subprocess.run(command, capture_output=True, text=True)
        self.assertEqual(strict.returncode, 1)
        self.assertIn("Verified 434/443", strict.stdout)
        command.append("--allow-updated-courses")
        compatible = subprocess.run(command, capture_output=True, text=True)
        self.assertEqual(compatible.returncode, 0, compatible.stderr)
        self.assertIn("Accepted 443/443 course inputs (434 verified, 9 updated)", compatible.stdout)
        path.unlink()
        missing = subprocess.run(command, capture_output=True, text=True)
        self.assertEqual(missing.returncode, 1)
        self.assertIn("Accepted 442/443 course inputs (434 verified, 8 updated)", missing.stdout)
        self.assertIn("Failed keys: dx:1442:0", missing.stdout)
        self.assertFalse((self.output / "rd-course-updates.json").exists())

    def test_derived_variant_still_requires_expected_laps(self):
        source = self.manual / "rd_dx_11_0.szs"
        self.path.rename(source)
        result = self.run_fetch("--manual-dir", str(self.manual), "--allow-updated-courses", key="dx:11:1")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("0 verified, 2 updated", result.stdout)
        (self.output / "rd_dx_11_1.szs").write_bytes(self.archive)
        result = self.run_fetch("--verify-only", "--allow-updated-courses", key="dx:11:1")
        self.assertEqual(result.returncode, 1)
        self.assertIn("Wrong lap count", result.stdout)


if __name__ == "__main__":
    unittest.main()
