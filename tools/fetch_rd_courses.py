#!/usr/bin/env python3
"""Fetch the pinned Retro Deluxe course inputs into a clean local directory."""

import argparse
import hashlib
import io
import json
import math
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
from html import escape
from http.client import HTTPException
from pathlib import Path
from urllib.parse import urlencode, urlsplit
from urllib.request import Request, urlopen
from zipfile import BadZipFile, ZipFile

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "config/rd-release-courses.json"
MAX_DOWNLOAD = 128 * 1024 * 1024
U8_MAGIC = b"U\xaa8-"
USER_AGENT = "RetroDeluxe-3DS-Course-Fetch/1"


def load_manifest(path):
    manifest = json.loads(path.read_text(encoding="utf-8"))
    if manifest["schema"] != 1:
        raise ValueError("Unsupported course manifest schema")
    rows = manifest["courses"]
    keys = set()
    for row in rows:
        key = row["key"]
        if not re.fullmatch(r"(dx|bt):[0-9]+:[0-9]+", key) or key in keys:
            raise ValueError(f"Invalid or duplicate course key: {key}")
        if (row["role"] == "download-only") != (key == "dx:161:0"):
            raise ValueError(f"Invalid download-only role for {key}")
        keys.add(key)
        if row["role"] not in ("playable", "download-only", "package-only") or not row["name"]:
            raise ValueError(f"Invalid course role or name for {key}")
        for field in ("u8_sha256", "members_sha256"):
            if not re.fullmatch(r"[0-9a-f]{64}", row[field]):
                raise ValueError(f"Invalid {field} for {key}")
        source = row["source"]
        if "laps" in source and (
                source["kind"] not in ("wbz", "manual_laps")
                or type(source["laps"]) is not int or not 1 <= source["laps"] <= 9):
            raise ValueError(f"Invalid lap count for {key}")
        if "fix_checkpoint_links" in source and (
                source["kind"] != "wbz" or source["fix_checkpoint_links"] is not True):
            raise ValueError(f"Invalid checkpoint link fix for {key}")
        if "speed_factor" in source:
            speed = source["speed_factor"]
            if (source["kind"] != "wbz" or type(speed) not in (int, float)
                    or not math.isfinite(speed) or speed <= 0):
                raise ValueError(f"Invalid speed factor for {key}")
        if "move_directory" in source:
            move = source["move_directory"]
            if (source["kind"] != "wbz" or not re.fullmatch(r"[0-9a-f]{64}", move["u8_sha256"])
                    or any(not re.fullmatch(r"[A-Za-z0-9_-]+(?:/[A-Za-z0-9_-]+)*", move[field])
                           for field in ("from", "to"))):
                raise ValueError(f"Invalid directory move for {key}")
        if "restore_retail_itembox" in source and (
                source["kind"] != "wbz" or "move_directory" in source
                or not re.fullmatch(r"[0-9a-f]{64}", source["restore_retail_itembox"])):
            raise ValueError(f"Invalid retail item box restoration for {key}")
        if "ai_parameters" in source:
            ai = source["ai_parameters"]
            if (source["kind"] != "wbz" or "move_directory" in source or "restore_retail_itembox" in source
                    or urlsplit(ai["action_url"]).scheme != "https"
                    or any(not re.fullmatch(r"[0-9a-f]{64}", ai[field])
                           for field in ("u8_sha256", "action_sha256"))
                    or len(ai["speed"]) != 5
                    or any(type(value) not in (int, float) or not math.isfinite(value)
                           for value in ai["speed"])):
                raise ValueError(f"Invalid AI parameters for {key}")
        if "zip_range" in source and (source["kind"] != "direct" or "zip_member" not in source
                                      or source["zip_range"] is not True):
            raise ValueError(f"Invalid ZIP range setting for {key}")
        if source["kind"] == "retail":
            if not re.fullmatch(r"[A-Za-z0-9_]+\.szs", source["file"]):
                raise ValueError(f"Invalid disc file for {key}")
        elif source["kind"] in ("wbz", "direct"):
            if urlsplit(source["url"]).scheme != "https":
                raise ValueError(f"HTTPS download required for {key}")
            if "zip_member" in source and not source["zip_member"].lower().endswith(".szs"):
                raise ValueError(f"Expected a .szs member for {key}")
        elif source["kind"] == "manual_laps":
            if "laps" not in source:
                raise ValueError(f"Missing manual lap count for {key}")
        elif source["kind"] != "unresolved":
            raise ValueError(f"Unknown source kind for {key}: {source['kind']}")
    for row in rows:
        source = row["source"]
        if source["kind"] == "manual_laps" and (
                source["base_key"] not in keys or source["base_key"] == row["key"]):
            raise ValueError(f"Invalid base course for {row['key']}")
    return rows


def read_u8(path):
    with path.open("rb") as stream:
        data = stream.read(MAX_DOWNLOAD + 1)
    if len(data) > MAX_DOWNLOAD:
        raise ValueError("Course archive exceeds the size limit")
    if data[:4] == b"Yaz0":
        from gclib.yaz0_yay0 import Yaz0

        if len(data) < 16 or int.from_bytes(data[4:8], "big") > MAX_DOWNLOAD:
            raise ValueError("Invalid Yaz0 header or decoded size")
        data = Yaz0.decompress(io.BytesIO(data)).getvalue()
    if not data.startswith(U8_MAGIC):
        raise ValueError("Expected a U8 or Yaz0-compressed U8 course archive")
    return data


def u8_members(data):
    root, fst_size, data_start = struct.unpack_from(">III", data, 4)
    root_type, _, count = struct.unpack_from(">III", data, root)
    strings = root + count * 12
    fst_end = min(root + fst_size, data_start)
    if (root < 16 or root_type >> 24 != 1
            or not root + 12 <= strings <= fst_end <= data_start <= len(data)):
        raise ValueError("Invalid U8 file table")
    directories = [(b"", count)]
    files = {}

    for index in range(1, count):
        while index >= directories[-1][1]:
            directories.pop()
        parent, parent_end = directories[-1]
        info, offset, size = struct.unpack_from(">III", data, root + index * 12)
        kind, name_start = info >> 24, strings + (info & 0xFFFFFF)
        name_end = data.index(0, name_start, fst_end)
        name = data[name_start:name_end]
        if not name or b"/" in name or b"\\" in name or name == b"..":
            raise ValueError("Invalid U8 member name")
        path = parent + b"/" + name if parent else name

        if kind == 1:
            if not index < size <= count:
                raise ValueError("Invalid U8 directory range")
            if name == b".":
                if index != 1 or parent:
                    raise ValueError("Unexpected U8 point directory")
                path = b""
            # Some older archives record the root end for nested directories.
            directories.append((path, min(size, parent_end)))
        elif kind == 0:
            if name == b"." or path in files or offset < data_start or offset + size > len(data):
                raise ValueError("Invalid or duplicate U8 file")
            files[path] = (offset, size)
        else:
            raise ValueError("Unknown U8 member type")

    return files


def member_sha256(data):
    """Hash every file path and payload in a U8 archive, independent of packing."""
    digest = hashlib.sha256()
    view = memoryview(data)
    for path, (offset, size) in sorted(u8_members(data).items()):
        digest.update(struct.pack(">I", len(path)))
        digest.update(path)
        digest.update(hashlib.sha256(view[offset:offset + size]).digest())
    return digest.hexdigest()


def validate_course_structure(data, row):
    """Check the input formats used by the converters, without claiming file identity."""
    members = u8_members(data)

    def require(name, minimum):
        offset, size = members.get(name.encode(), (0, 0))
        if size < minimum:
            raise ValueError(f"Missing or truncated {name}")
        return memoryview(data)[offset:offset + size]

    # import_courses.kmp_database and the race builder consume the section
    # table, a starting grid, stage settings and (for races) checkpoints.
    kmp = require("course.kmp", 16)
    magic, length, count, header = struct.unpack_from(">4sIHH", kmp)
    if (magic != b"RKMD" or length != len(kmp) or not count
            or not 16 + 4 * count <= header <= length):
        raise ValueError("Invalid course.kmp header")
    offsets = [header + offset for offset in struct.unpack_from(f">{count}I", kmp, 16)]
    strides = {b"KTPT": 28, b"ENPT": 20, b"ENPH": 16, b"ITPT": 20, b"ITPH": 16,
               b"CKPT": 20, b"CKPH": 16, b"GOBJ": 60, b"AREA": 48, b"CAME": 72,
               b"JGPT": 28, b"CNPT": 28, b"MSPT": 28, b"STGI": 8, b"POTI": 4}
    sections = {}
    for start, end in zip(offsets, offsets[1:] + [length]):
        if not start + 8 <= end <= length:
            raise ValueError("Invalid course.kmp section offsets")
        tag, records = struct.unpack_from(">4sH", kmp, start)
        if tag in sections or records * strides.get(tag, 0) > end - start - 8:
            raise ValueError("Invalid course.kmp section data")
        sections[tag] = records
        if tag == b"STGI" and records and "laps" in row["source"]:
            if kmp[start + 8] != row["source"]["laps"]:
                raise ValueError("Wrong lap count for course variant")
    if not strides.keys() <= sections.keys():
        raise ValueError("Incomplete course.kmp section table")
    if not sections.get(b"KTPT") or not sections.get(b"STGI"):
        raise ValueError("Missing course.kmp start or stage data")
    if row["key"].startswith("dx:") and not sections.get(b"CKPT"):
        raise ValueError("Race course.kmp has no checkpoints")

    # race_map_bake.kcl_triangles indexes the prism data from offset + 16.
    kcl = require("course.kcl", 60)
    positions, normals, prisms, blocks = struct.unpack_from(">4I", kcl)
    if not (60 <= positions < normals < prisms + 16 < blocks < len(kcl)
            and (normals - positions) % 12 == 0 and (blocks - prisms) % 16 == 0):
        raise ValueError("Invalid course.kcl section offsets")
    vertices, directions = (normals - positions) // 12, (prisms + 16 - normals) // 12
    for _, point, face, e1, e2, e3, _ in struct.iter_unpack(">f6H", kcl[prisms + 16:blocks]):
        if point >= vertices or max(face, e1, e2, e3) >= directions:
            raise ValueError("Invalid course.kcl prism index")

    brres = require("course_model.brres", 24)
    size, root = struct.unpack_from(">IH", brres, 8)
    if (brres[:6] != b"bres\xfe\xff" or not 16 <= root <= size - 8 or size > len(brres)
            or brres[root:root + 4] != b"root"):
        raise ValueError("Invalid course_model.brres")
    root_end = root + struct.unpack_from(">I", brres, root + 4)[0]

    # Follow the same resource dictionaries as cook_course_objects.brres_names.
    def entries(base):
        if not root + 8 <= base <= root_end - 8 <= size - 8:
            raise ValueError("Invalid course_model.brres dictionary offset")
        length, count = struct.unpack_from(">II", brres, base)
        if not 24 + 16 * count <= length <= root_end - base:
            raise ValueError("Invalid course_model.brres dictionary size")
        for i in range(count):
            name, target = struct.unpack_from(">II", brres, base + 32 + 16 * i)
            if base + name >= size or base + target >= size:
                raise ValueError("Invalid course_model.brres resource offset")
            yield base + name, base + target

    label = b"3DModels(NW4R)\0"
    models = next((group for name, group in entries(root + 8)
                   if brres[name:name + len(label)] == label), None)
    if models is None:
        raise ValueError("Missing course_model.brres model dictionary")
    for _, model in entries(models):
        if (root_end <= model <= size - 12 and brres[model:model + 4] == b"MDL0"
                and 12 <= struct.unpack_from(">I", brres, model + 4)[0] <= size - model):
            break
    else:
        raise ValueError("Missing or truncated course_model.brres model")


def can_accept_update(row):
    source = row["source"]
    # Never apply source-specific repairs to unreviewed archive revisions.
    return (row["role"] == "playable" and source["kind"] in ("wbz", "direct", "manual_laps")
            and not any(key in source for key in ("ai_parameters", "move_directory", "restore_retail_itembox")))


def check_course(path, row, *, allow_updated=False):
    """Return the decoded hash for a non-pinned update, None for an exact match."""
    return check_decoded(read_u8(path), row, allow_updated=allow_updated)


def check_decoded(data, row, *, allow_updated=False):
    actual = hashlib.sha256(data).hexdigest()
    if actual == row["u8_sha256"] or member_sha256(data) == row["members_sha256"]:
        return None
    if allow_updated and can_accept_update(row):
        validate_course_structure(data, row)
        return actual
    hint = (" Add --allow-updated-courses to accept a structurally valid revision from a trusted source."
            if can_accept_update(row) else "")
    raise ValueError(f"Course contents mismatch (decoded U8 SHA-256 {actual}).{hint}")


def fetch(url, destination, headers=None):
    request = Request(url, headers={"User-Agent": USER_AGENT, **(headers or {})})
    for attempt in range(3):
        try:
            with urlopen(request, timeout=25) as response, destination.open("wb") as output:
                if urlsplit(response.geturl()).scheme != "https":
                    raise ValueError("The download redirected to a non-HTTPS URL")
                advertised = response.headers.get("Content-Length")
                if advertised and int(advertised) > MAX_DOWNLOAD:
                    raise ValueError("Download exceeds the size limit")
                total = 0
                while chunk := response.read(128 * 1024):
                    total += len(chunk)
                    if total > MAX_DOWNLOAD:
                        raise ValueError("Download exceeds the size limit")
                    output.write(chunk)
                if advertised and total != int(advertised):
                    raise OSError(f"Incomplete transfer ({total} of {advertised} bytes)")
            return
        except (OSError, HTTPException):
            if attempt == 2:
                raise


def fetch_icedrive_share(url, destination):
    headers = {"User-Agent": "Mozilla/5.0", "Referer": url, "Origin": "https://icedrive.net"}
    with urlopen(Request(url, headers=headers), timeout=25) as page:
        html = page.read(1024 * 1024).decode("utf-8", errors="replace")
    match = re.search(r"downloadPublicItems\(\['(file-[0-9]+)'\]", html)
    if not match:
        raise ValueError("Expected a single public Icedrive file")
    query = urlencode({"items": match.group(1), "public": 1})
    api = "https://apis.icedrive.net/v3/webapp/download-multi?" + query
    with urlopen(Request(api, headers={**headers, "Accept": "application/json"}), timeout=25) as response:
        metadata = json.loads(response.read(1024 * 1024))
    links = metadata.get("urls", [])
    if len(links) != 1:
        raise ValueError("Unable to resolve the single Icedrive download")
    download = links[0]["url"]
    address = urlsplit(download)
    if address.scheme != "https" or not address.hostname:
        raise ValueError("The Icedrive download is not an HTTPS URL")
    fetch(download, destination, headers)


class RemoteZip(io.RawIOBase):
    """Read a public Riivolution ZIP's directory and selected entries over HTTPS."""

    def __init__(self, url):
        super().__init__()
        self.url = url
        self.position = 0
        self.size = None
        self.read_range(0, 64)

    def seekable(self):
        return True

    def tell(self):
        return self.position

    def seek(self, offset, whence=io.SEEK_SET):
        if whence == io.SEEK_CUR:
            offset += self.position
        elif whence == io.SEEK_END:
            offset += self.size
        elif whence != io.SEEK_SET:
            raise ValueError("Invalid seek mode")
        if offset < 0:
            raise OSError("Invalid ZIP offset")
        self.position = offset
        return offset

    def read(self, size=-1):
        remaining = max(0, self.size - self.position)
        size = remaining if size < 0 else min(size, remaining)
        if size == 0:
            return b""
        data = self.read_range(self.position, size)
        self.position += size
        return data

    def read_range(self, start, size):
        if size > MAX_DOWNLOAD:
            raise ValueError("ZIP range exceeds the size limit")
        byte_range = f"{start}-{start + size - 1}"
        request = Request(self.url, headers={"User-Agent": USER_AGENT, "Range": "bytes=" + byte_range,
                                             "Accept-Encoding": "identity"})
        for attempt in range(3):
            try:
                with urlopen(request, timeout=25) as response:
                    if urlsplit(response.geturl()).scheme != "https":
                        raise ValueError("The download redirected to a non-HTTPS URL")
                    advertised = response.headers.get("Content-Range", "")
                    match = re.fullmatch(f"bytes {byte_range}/([0-9]+)", advertised)
                    if response.status != 206 or not match:
                        # A cache may serve the whole ZIP or the wrong block. Close
                        # without reading it, and revalidate this range on retry.
                        request.add_header("Cache-Control", "no-cache")
                        raise OSError(f"Expected ZIP bytes {byte_range}, got HTTP {response.status} "
                                      f"({advertised or 'missing Content-Range'})")
                    total = int(match[1])
                    if total < start + size or self.size not in (None, total):
                        raise ValueError("The size of the remote ZIP changed during the download")
                    data = response.read(size + 1)
                    if len(data) != size:
                        raise OSError("Incomplete ZIP byte range")
                    self.size = total
                    return data
            except (OSError, HTTPException):
                if attempt == 2:
                    raise


def extract_zip_member(archive, member_name, candidate):
    member = archive.getinfo(member_name)
    if member.is_dir() or max(member.file_size, member.compress_size) > MAX_DOWNLOAD:
        raise ValueError("Invalid course size in ZIP")
    with archive.open(member) as content, candidate.open("wb") as output:
        shutil.copyfileobj(content, output)


def course_stem(key):
    return "rd_" + key.replace(":", "_")


def manual_names(rows):
    # Use the whole manifest so a shared file keeps its name even with --keys.
    names = {}
    for row in rows:
        source = row["source"]
        if source["kind"] not in ("wbz", "direct"):
            continue
        stem = course_stem(row["key"])
        suffix = ".wbz" if source["kind"] == "wbz" else ".zip" if "zip_member" in source else ".szs"
        names.setdefault(source["url"], stem + suffix)
        if "ai_parameters" in source:
            names.setdefault(source["ai_parameters"]["action_url"], stem + "_ai.wbz")
    return names


def write_manual_list(rows, args):
    downloads = {}
    invalid = []
    for row in rows:
        key, source = row["key"], row["source"]
        if (args.output / (course_stem(key) + ".szs")).exists():
            _, status, ok = stage(row, args)
            if not ok:
                invalid.append(f"{key} — {status}")
            continue
        if source["kind"] not in ("wbz", "direct"):
            continue
        label = f'{key} · {row["name"]} {source.get("version", "")}'.strip()
        page = source.get("page", "")
        description = escape(label)
        if urlsplit(page).scheme == "https":
            description += f' · <a href="{escape(page)}">Source</a>'
        if "zip_member" in source:
            description += f'<br><small>{escape(source["zip_member"])}</small>'
        downloads.setdefault(source["url"], []).append(description)
        if "ai_parameters" in source:
            url = source["ai_parameters"]["action_url"]
            downloads.setdefault(url, []).append(escape(label + " · AI data"))

    selection = " --keys " + " ".join(args.keys) if args.keys else ""
    flag = " --allow-updated-courses" if args.allow_updated_courses else ""
    path = args.manual_list
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8") as out:
        out.write("""<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Retro Deluxe · Manual course downloads</title>
<style>
body{max-width:64rem;margin:2rem auto;padding:0 1rem;font:16px/1.5 system-ui;color:#192640}
h1{line-height:1.15} a{color:#1348b8} code{font-size:1rem;overflow-wrap:anywhere} table{border-collapse:collapse;width:100%}
td,th{text-align:left;padding:.7rem;overflow-wrap:anywhere} th{background:#192640;color:white}
tr:nth-child(even){background:#eff5ff} small{color:#485974}
</style>
<h1>Retro Deluxe · Manual course downloads</h1>
<p>Find a key with Ctrl+F or ⌘F. Save each download once in <code>data/manual-courses/</code>
under the exact name shown. Keep ZIPs intact. If a host limits requests, wait before retrying.</p>
<p>Use the updated script and the setup in <code>docs/MANUAL-COURSE-DOWNLOADS.md</code>.
Disc files and derived variants need no download. For the standard build paths, run from the project root.</p>
<code>python3 tools/fetch_rd_courses.py --manual-dir data/manual-courses --output data/course-inputs --retail-courses data/extracted/Race/Course --autoadd build/auto-add""")
        out.write(selection + flag)
        out.write(f"""</code>
<p>Verify the full set before continuing with resource conversion.</p>
<code>python3 tools/fetch_rd_courses.py --verify-only --output data/course-inputs{flag}</code>
""")
        if args.updated:
            out.write("<h2>Accepted updates outside the release manifest</h2>")
            for key, digest in sorted(args.updated.items()):
                out.write(f"<p>{key} · decoded U8 SHA-256 {digest}</p>\n")
        if invalid:
            out.write("<h2>Existing files that failed verification</h2>"
                      "<p>Check dependencies or move the affected files aside, then regenerate this list.</p>")
            for issue in invalid:
                out.write(f"<p>{escape(issue)}</p>\n")
        out.write(f"<h2>{len(downloads)} downloads for missing inputs</h2>")
        out.write("<table><tr><th>Course</th><th>Link</th><th>Save as</th></tr>\n")
        for url, labels in downloads.items():
            out.write(f'<tr><td>{"<br>".join(labels)}</td><td><a href="{escape(url)}">Download</a></td>'
                      f'<td><code>{args.manual_names[url]}</code></td></tr>\n')
        out.write("</table></html>\n")
    print(f"{len(downloads)} downloads, {len(invalid)} invalid existing inputs. Open {path}")


def copy_local(path, target):
    if path.stat().st_size > MAX_DOWNLOAD:
        raise ValueError(f"Course archive exceeds the size limit: {path}")
    shutil.copyfile(path, target)


def fetch_wbz(url, wbz, args):
    if args.manual_dir is None:
        fetch(url, wbz)
    else:
        copy_local(args.manual_dir / args.manual_names[url], wbz)
    with wbz.open("rb") as stream:
        if len(header := stream.read(16)) < 16 or header[:4] != b"WBZa":
            raise ValueError("Download was not a WBZ archive")


def lap_variant(base, laps):
    """Edit only STGI's lap byte. The caller verifies the entire resulting U8."""
    raw = read_u8(base)
    start, size = u8_members(raw)[b"course.kmp"]
    data = bytearray(raw)
    kmp = memoryview(data)[start:start + size]
    if kmp[:4] != b"RKMD":
        raise ValueError("Invalid course.kmp")
    sections, header = struct.unpack_from(">HH", kmp, 8)
    if not 16 + 4 * sections <= header <= size:
        raise ValueError("Invalid KMP section table")
    for i in range(sections):
        offset = header + struct.unpack_from(">I", kmp, 16 + 4 * i)[0]
        if kmp[offset:offset + 4] == b"STGI" and offset + 9 <= size:
            kmp[offset + 8] = laps
            return data
    raise ValueError("Missing STGI lap setting")


def stage(row, args):
    key = row["key"]
    source = row["source"]
    kind = source["kind"]
    destination = args.output / (course_stem(key) + ".szs")

    def accepted(digest, message):
        if digest is None:
            return key, message, True
        args.updated[key] = digest
        return key, f"WARNING: accepted updated course outside manifest (decoded U8 SHA-256 {digest})", True

    try:
        if destination.exists() or destination.is_symlink():
            digest = check_course(destination, row, allow_updated=args.allow_updated_courses)
            return accepted(digest, "verified existing file")
        if args.verify_only or args.manual_list:
            return key, "missing", False
        if kind == "unresolved":
            return key, "public source still needs an exact match", False

        with tempfile.TemporaryDirectory(prefix=".course-", dir=args.output) as temp:
            work = Path(temp)
            candidate = work / "course.szs"
            if kind == "manual_laps":
                base_key = source["base_key"]
                base = args.output / (course_stem(base_key) + ".szs")
                check_course(base, args.by_key[base_key], allow_updated=args.allow_updated_courses)
                candidate.write_bytes(lap_variant(base, source["laps"]))
            elif key == "dx:191:0" and args.dx_tracks is not None and (args.dx_tracks / "191.szs").is_file():
                shutil.copyfile(args.dx_tracks / "191.szs", candidate)
            elif kind == "retail":
                if args.retail_courses is None:
                    return key, "set --retail-courses to the extracted Race/Course directory", False
                shutil.copyfile(args.retail_courses / source["file"], candidate)
            elif (args.manual_dir is not None and (kind == "wbz" or "zip_member" in source)
                  and (args.manual_dir / destination.name).is_file()):
                # A finished SZS can replace the original source only if it passes check_course.
                copy_local(args.manual_dir / destination.name, candidate)
            elif kind == "wbz":
                if args.autoadd is None or not args.autoadd.is_dir():
                    return key, "set --autoadd to the Wiimms SZS Tools auto-add directory", False
                decoder = shutil.which(args.wszst)
                if decoder is None:
                    return key, "wszst is required to decode WBZ files", False
                wbz = work / "course.wbz"
                fetch_wbz(source["url"], wbz, args)
                decompress = [
                    str(Path(decoder).resolve()), "decompress", "--u8",
                    "--autoadd-path", str(args.autoadd.resolve()),
                ]
                command = [*decompress, "--dest", candidate.name]
                kmp_options = []
                if "laps" in source:
                    kmp_options.append(f"{source['laps']}LAPS")
                if source.get("fix_checkpoint_links"):
                    kmp_options.append("FIX-CKPH")
                if kmp_options:
                    command.extend(["--kmp", ",".join([*kmp_options, "INPLACE"])])
                if "speed_factor" in source:
                    command.extend(["--speed-mod", str(source["speed_factor"])])
                subprocess.run(command + [wbz.name], cwd=work, check=True, capture_output=True,
                               text=True, timeout=120)
                move = source.get("move_directory")
                retail_itembox = source.get("restore_retail_itembox")
                ai = source.get("ai_parameters")
                patch = move or ai
                base_hash = patch["u8_sha256"] if patch else retail_itembox
                if base_hash:
                    if hashlib.sha256(read_u8(candidate)).hexdigest() != base_hash:
                        raise ValueError("Decoded WBZ differs from the pinned patch input")
                    extracted = work / "content"
                    tool = command[0]
                    subprocess.run([tool, "extract", "--dest", extracted.name, candidate.name],
                                   cwd=work, check=True, capture_output=True, text=True, timeout=120)
                    if move:
                        (extracted / move["from"]).rename(extracted / move["to"])
                    elif retail_itembox:
                        shutil.copyfile(args.autoadd / "itembox.brres", extracted / "itembox.brres")
                    else:
                        donor = work / "ai-action.wbz"
                        donor_u8 = work / "ai-action.u8"
                        fetch_wbz(ai["action_url"], donor, args)
                        subprocess.run([*decompress, "--dest", donor_u8.name, donor.name], cwd=work,
                                       check=True, capture_output=True, text=True, timeout=120)
                        data = read_u8(donor_u8)
                        offset, size = u8_members(data)[b"AIParam/AIParam.baa"]
                        action = data[offset:offset + size]
                        if hashlib.sha256(action).hexdigest() != ai["action_sha256"]:
                            raise ValueError("AI action parameters differ from the pinned input")
                        directory = extracted / "AIParam"
                        directory.mkdir()
                        (directory / "AIParam.baa").write_bytes(action)
                        (directory / "AIParam.bas").write_bytes(struct.pack(">5f", *ai["speed"]))
                    candidate.unlink()
                    subprocess.run([tool, "create", "--u8", "--dest", candidate.name, extracted.name],
                                   cwd=work, check=True, capture_output=True, text=True, timeout=120)
            elif args.manual_dir is not None:
                local = args.manual_dir / args.manual_names[source["url"]]
                if "zip_member" in source:
                    with ZipFile(local) as archive:
                        extract_zip_member(archive, source["zip_member"], candidate)
                else:
                    copy_local(local, candidate)
            elif source.get("zip_range"):
                with RemoteZip(source["url"]) as download, ZipFile(download) as archive:
                    extract_zip_member(archive, source["zip_member"], candidate)
            else:
                download = work / "download"
                address = urlsplit(source["url"])
                if address.hostname == "icedrive.net" and address.path.startswith("/s/"):
                    fetch_icedrive_share(source["url"], download)
                else:
                    fetch(source["url"], download)
                if "zip_member" in source:
                    with ZipFile(download) as archive:
                        extract_zip_member(archive, source["zip_member"], candidate)
                else:
                    download.rename(candidate)
            digest = check_course(candidate, row, allow_updated=args.allow_updated_courses)
            candidate.replace(destination)
        return accepted(digest, "staged and verified")
    except subprocess.CalledProcessError as error:
        detail = (error.stderr or error.stdout).strip()
        return key, f"wszst failed ({error.returncode}): {detail}", False
    except (BadZipFile, HTTPException, ImportError, IndexError, KeyError, OSError,
            RuntimeError, ValueError, struct.error, subprocess.TimeoutExpired) as error:
        return key, str(error), False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, default=MANIFEST)
    parser.add_argument("--output", type=Path, help="Local directory for verified course inputs")
    parser.add_argument("--allow-updated-courses", action="store_true",
                        help="Accept structurally valid revisions of trusted public courses and report changed hashes")
    parser.add_argument("--keys", nargs="+", help="Stage just these course keys")
    parser.add_argument("--include-package-only", action="store_true",
                        help="Also include the two historical Ancient Lake archives")
    parser.add_argument("--retail-courses", type=Path, help="Race/Course from your own Wii disc")
    parser.add_argument("--dx-tracks", type=Path, help="Optional local Deluxe X Tracks directory to reuse ARC DK Jungle offline")
    parser.add_argument("--autoadd", type=Path, help="Wiimms SZS Tools auto-add directory")
    parser.add_argument("--wszst", default="wszst", help="Wiimms SZS Tool executable")
    parser.add_argument("--jobs", type=int, default=3)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--list", action="store_true", help="List inputs without downloads")
    mode.add_argument("--verify-only", action="store_true", help="Verify already staged files without downloads")
    mode.add_argument("--manual-list", type=Path, metavar="FILE.html",
                      help="Write a browser checklist of missing downloads without network access")
    mode.add_argument("--manual-dir", type=Path, help="Use only local course downloads, never the network")
    args = parser.parse_args()
    if args.manual_list and args.manual_list.suffix.lower() != ".html":
        parser.error("--manual-list requires an .html output file")
    if args.manual_dir and not args.manual_dir.is_dir():
        parser.error(f"Manual download directory does not exist: {args.manual_dir}")
    if not args.list and args.output is None:
        parser.error("--output is required except with --list")
    if args.manual_dir and args.manual_dir.resolve() == args.output.resolve():
        parser.error("Keep --manual-dir separate from the verified --output directory")
    if not 1 <= args.jobs <= 8:
        parser.error("--jobs must be between 1 and 8")
    try:
        rows = load_manifest(args.manifest)
    except (KeyError, OSError, TypeError, ValueError) as error:
        parser.error(f"Invalid manifest: {error}")
    if args.manual_list or args.manual_dir:
        args.manual_names = manual_names(rows)
    args.by_key = by_key = {row["key"]: row for row in rows}
    if args.keys:
        unknown = set(args.keys) - by_key.keys()
        if unknown:
            parser.error("Unknown course keys: " + ", ".join(sorted(unknown)))
        rows = [by_key[key] for key in dict.fromkeys(args.keys)]
    elif not args.include_package_only:
        rows = [row for row in rows if row["role"] != "package-only"]
    if args.list:
        for row in rows:
            label = row["role"]
            source = row["source"]
            reference = source.get("page") or source.get("file") or source.get("base_key") or ""
            print(row["key"], label, source["kind"], row["name"], reference, sep="\t")
        return 0

    args.output = args.output.resolve()
    if not args.verify_only and not args.manual_list:
        args.output.mkdir(parents=True, exist_ok=True)
    failures = []
    args.updated = {}
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        # Finish base downloads before derived variants, even with --jobs 1.
        ready = [r for r in rows if r["source"]["kind"] != "manual_laps"]
        variants = [r for r in rows if r["source"]["kind"] == "manual_laps"]
        requested = {r["key"] for r in rows}
        if not args.verify_only:
            for row in variants:
                base = row["source"]["base_key"]
                target = args.output / (course_stem(row["key"]) + ".szs")
                if base not in requested and not target.exists():
                    ready.append(by_key[base])
                    requested.add(base)
        if args.manual_list:
            try:
                write_manual_list(ready + variants, args)
            except OSError as error:
                parser.error(str(error))
            return 0
        finished = 0
        for batch in (ready, variants):
            # A slow transfer must not block status lines from the other workers.
            pending = {pool.submit(stage, row, args): row["key"] for row in batch}
            while pending:
                done, _ = wait(pending, timeout=30, return_when=FIRST_COMPLETED)
                if not done:
                    active = [key for task, key in pending.items() if task.running()]
                    print(f"Finished {finished}/{len(requested)}. Waiting for: " + " ".join(active), flush=True)
                for task in done:
                    del pending[task]
                    key, status, ok = task.result()
                    finished += 1
                    print(f"{key}: {status}", flush=True)
                    if not ok:
                        failures.append(key)
    accepted = len(requested) - len(failures)
    if args.updated:
        print(f"Accepted {accepted}/{len(requested)} course inputs "
              f"({accepted - len(args.updated)} verified, {len(args.updated)} updated).")
        if not args.verify_only:
            report = args.output / "rd-course-updates.json"
            try:
                with tempfile.TemporaryDirectory(dir=args.output) as tmp:
                    path = Path(tmp) / report.name
                    path.write_text(json.dumps({"decoded_u8_sha256": args.updated}, sort_keys=True, indent=2)
                                    + "\n", encoding="utf-8")
                    path.replace(report)
                print(f"Updates accepted in this run: {report}")
            except OSError as error:
                parser.error(f"Could not save update report: {error}")
    else:
        print(f"Verified {accepted}/{len(requested)} course inputs.")
    if failures:
        print("Failed keys: " + " ".join(sorted(failures)))
    if failures and not args.verify_only and not args.manual_dir:
        print("Download trouble? See docs/MANUAL-COURSE-DOWNLOADS.md for offline import.")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
