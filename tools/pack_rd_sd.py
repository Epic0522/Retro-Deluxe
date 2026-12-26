"""Pack one stage of the local Retro Deluxe SD tree into MPK1 files."""
import argparse
import shutil
import struct
import tempfile
from itertools import accumulate
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LIMIT = 1 << 31


def write_pack(root, names, output):
    strings = bytearray()
    table = []
    for name in names:
        table.append((len(strings), (root / name).stat().st_size))
        strings.extend(name.encode() + b"\0")
    offset = (12 + len(table) * 12 + len(strings) + 31) & ~31
    with output.open("xb") as f:
        f.write(struct.pack("<4sII", b"MPK1", len(names), len(strings)))
        for index, size in table:
            if size == 0 or offset + size >= LIMIT:
                raise ValueError(f"Empty file or MPK1 offset overflow in {output.name}")
            f.write(struct.pack("<III", index, offset, size))
            offset += (size + 31) & ~31
        f.write(strings)
        for name, (_, size) in zip(names, table):
            f.write(bytes(-f.tell() % 32))
            start = f.tell()
            with (root / name).open("rb") as src:
                shutil.copyfileobj(src, f, 1024 * 1024)
            if f.tell() != start + size:
                raise ValueError(f"Input changed during packing: {name}")
        f.write(bytes(-f.tell() % 32))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", choices=["courses", "resources"])
    parser.add_argument("--root", type=Path, default=ROOT / "sd-card/3ds/rd-3ds")
    parser.add_argument("--output", type=Path, default=ROOT / "build/rd-packs")
    args = parser.parse_args()
    root = args.root
    if args.stage == "courses":
        from fetch_rd_courses import MANIFEST, load_manifest
        names = sorted("packs/rd_" + r["key"].replace(":", "_") + ".pak"
                       for r in load_manifest(MANIFEST) if r["role"] == "playable")
        sizes = []
        for name in names:
            with (root / name).open("rb") as src:
                if src.read(4) != b"MPK1":
                    raise ValueError(f"Invalid inner pack: {name}")
            sizes.append((root / name).stat().st_size)
        total = sum(sizes)
        sizes_so_far = list(accumulate(sizes, initial=0))
        split = min(range(1, len(names)), key=lambda n: abs(total - 2 * sizes_so_far[n]))
        groups = {"courses-0.pak": names[:split], "courses-1.pak": names[split:]}
    else:
        names = []
        for folder in ("Race", "models", "textures"):
            paths = [p.relative_to(root).as_posix() for p in (root / folder).rglob("*")
                     if p.is_file() and not p.is_symlink() and not p.name.startswith(".")]
            if not paths:
                parser.error(f"Missing or empty input folder: {root / folder}")
            names.extend(paths)
        groups = {"resources.pak": sorted(names)}
    args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.output) as scratch:
        for filename, group in groups.items():
            write_pack(root, group, Path(scratch) / filename)
        for filename, group in groups.items():
            (Path(scratch) / filename).replace(args.output / filename)
            print(filename, len(group), "files")


if __name__ == "__main__":
    main()
