#!/usr/bin/env python3
"""Cook RD loading routes from centered guides and authored DK Summit checkpoints."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile

import numpy as np
from PIL import Image
from scipy.interpolate import PchipInterpolator
from scipy.ndimage import distance_transform_edt, map_coordinates, maximum_filter, minimum_filter
from scipy.spatial import cKDTree
from cook_rd_loading_maps import ROOT, alpha_only, catalog
from cook_rd_detailed_loading import find_image, section

ROAD = 128
ARC_UNIT = 16
REST = 65535
PATH = np.dtype([("x", "<u2"), ("y", "<u2"), ("arc", "<u2"), ("visible", "u1")])
PIXEL = np.dtype([("x", "u1"), ("y", "u1"), ("alpha", "u1"), ("arc", "<u2")])
NEIGHBORS = np.array([(x, y) for y in range(-5, 6) for x in range(-5, 6)])
SUMMIT_CARDS = {"rd_dx_94_0", "rd_dx_94_1"}


def reveal_disk(radius):
    extent = int(np.ceil(radius))
    x, y = np.meshgrid(np.arange(-extent, extent + 1), np.arange(-extent, extent + 1))
    return x*x + y*y <= radius*radius


REVEAL_DISKS = tuple(reveal_disk(radius) for radius in (1, 2, 2.5, 3, 3.5, 4, 4.5, 5, 5.5, 6))


def pen_path(route, alpha):
    # Follow the already centered RD route. Densify it for a distance
    # clock and preserve its hidden spans across disconnected road art.
    missing_link = not np.array_equal(route[0, :2], route[-1, :2])
    if missing_link:
        route = np.vstack((route, route[:1]))
    start = route[:-1, :2].astype(float) + .5
    end = route[1:, :2].astype(float) + .5
    length = np.linalg.norm(end - start, axis=1)
    points, gaps = [], []
    for i, (a, b, distance) in enumerate(zip(start, end, length)):
        if distance == 0:
            continue
        steps = int(np.ceil(distance * 2))
        points.extend(a + (b - a) * np.arange(steps)[:, None] / steps)
        hidden = not route[i, 2] or not route[i + 1, 2] or (missing_link and i == len(length) - 1)
        gaps.extend([hidden] * steps)
    points.append(route[-1, :2] + .5)
    gaps.append(not route[-1, 2])
    return pack_pen(np.asarray(points), gaps, alpha)


def pack_pen(points, gaps, alpha):
    q = np.rint(points * ARC_UNIT).astype(int)
    keep = np.r_[True, np.any(np.diff(q, axis=0) != 0, axis=1)]
    q = q[keep]
    gaps = np.asarray(gaps, dtype=bool)[keep]
    points = q / ARC_UNIT
    sections = np.linalg.norm(np.diff(points, axis=0), axis=1)
    arc = np.rint(np.r_[0, np.cumsum(sections)] * ARC_UNIT).astype(int)
    assert len(q) <= 8192 and arc[-1] < REST and np.all(np.diff(arc) > 0)

    # Decide whether the center remains on the road for the full segment.
    # Half the segment's length bounds the change in edge clearance.
    grid = np.pad(alpha >= ROAD, 5)
    cells = np.floor(points).astype(int)[:, None, :] + NEIGHBORS
    on_road = grid[cells[:, :, 1] + 5, cells[:, :, 0] + 5]
    separation = np.maximum(0, np.abs(cells + .5 - points[:, None, :]) - .5)
    clearance = np.where(on_road, 8, np.linalg.norm(separation, axis=2)).min(axis=1)
    limit = np.r_[np.minimum(clearance[:-1], clearance[1:]) - sections / 2, clearance[-1]]
    visible = (limit >= .125 + 1 / ARC_UNIT) & ~(gaps | np.r_[gaps[1:], gaps[-1]])
    record = np.zeros(len(q), dtype=PATH)
    record["x"], record["y"], record["arc"], record["visible"] = *q.T, arc, visible
    air = gaps | (clearance <= 0)
    return record, points, air


def summit_pen(key, alpha):
    # The two Wii DK Summit variants share its 55 authored race checkpoints.
    # The AI routes fork around ramps and the bowl. In the map's projection
    # the cannon also crosses unrelated road, which a pixel snap can follow.
    courses = catalog("course_catalog.hpp", "Courses[]={")
    index = next(i for i, line in enumerate(courses) if f'"{key}"' in line)
    row = catalog("rd_authored_maps.hpp", "RdAuthoredMaps[]={")[index]
    name = re.search(r'"textures/([^"]+)\.t3x"', row)[1]
    frame = np.array([float(x) for x in re.findall(r"([-\d.]+)f", row)]).reshape(2, 2)
    png = find_image(name + ".png", [ROOT / p for p in (
        "build/rd-pause-side-lines-20261128/textures", "build/rd-art-overview/textures",
        "build/rd-maps/textures", "build/race-maps/textures")])
    if png is None:
        raise ValueError(f"Missing authored map image {name}.png")
    image, _ = alpha_only(png)
    crop = image.getbbox()
    size = alpha.shape[::-1]
    assert np.array_equal(np.asarray(image.crop(crop).resize(size, Image.Resampling.LANCZOS)), alpha)
    kmp = (ROOT / "assets/courses" / key / "course.kmp").read_bytes()
    offset, count = section(kmp, b"CKPT")
    assert count == 55 and kmp[offset + 17] == 0
    assert all(kmp[offset + 20*i + 19] == i + 1 for i in range(count - 1))
    checkpoints = np.array([struct.unpack_from(">4f", kmp, offset + 20*i)
                            for i in range(count)]).reshape(count, 2, 2).mean(axis=1)
    pixels = (checkpoints - frame[0]) / (frame[1] - frame[0]) * image.size
    pixels = (pixels - crop[:2]) * size / (np.array(crop[2:]) - crop[:2])
    segments = np.roll(pixels, -1, axis=0) - pixels
    length = np.linalg.norm(segments, axis=1)
    steps = np.ceil(length / .35).astype(int)
    cannon = 6  # CKPT 6 -> 7 is the cannon, from the upper to the lower stub.
    distance = np.r_[0., np.cumsum(length)]
    sample_at = np.concatenate([distance[i] + length[i] * np.arange(n) / n
                                for i, n in enumerate(steps)])
    # Interpolate the grounded race as an open path from landing to takeoff.
    # Giving the cannon its own straight path avoids a spline across the gap.
    ground_knots = np.r_[distance[cannon + 1:-1], distance[:cannon + 1] + distance[-1]]
    ground_values = np.vstack((pixels[cannon + 1:], pixels[:cannon + 1]))
    ground_curve = PchipInterpolator(ground_knots, ground_values)
    points = np.zeros((len(sample_at), 2))
    first = steps[:cannon].sum()
    last = first + steps[cannon] + 1
    points[:first] = ground_curve(sample_at[:first] + distance[-1])
    points[last - 1:] = ground_curve(sample_at[last - 1:])
    travel = (sample_at[first:last] - distance[cannon]) / length[cannon]
    points[first:last] = pixels[cannon] + travel[:, None] * segments[cannon]
    guide = points[first:last]
    on_road = map_coordinates(alpha, (guide - .5).T[::-1], order=1) >= ROAD
    off = np.flatnonzero(~on_road)
    assert len(off) > 20 and 0 < off[0] and off[-1] < len(guide) - 1
    takeoff, landing = first + off[0] - 1, first + off[-1] + 1
    air = np.zeros(len(points), dtype=bool)
    air[takeoff + 1:landing] = True

    # Keep the checkpoint centerline through the adjacent hairpins. Looking
    # for a new raster center here can hop between two overlapping bends.
    return pack_pen(np.vstack((points, points[:1])), np.r_[air, False], alpha)


def smooth_reveal(arc, alpha, x, y, preserve_passes=False):
    # The RR classifier assigns discrete passes near junctions. Remove
    # one-pixel teeth in the moving front using neighbouring road pixels,
    # then soften that front without blending the timing of distant passes.
    field = np.full(alpha.shape, np.nan, dtype=np.float32)
    field[y, x] = np.where(arc >= 0, arc, np.nan)
    active = np.isfinite(arc) & (arc >= 0)
    rows, cols = y[active], x[active]
    if not len(rows):
        return arc
    windows = np.lib.stride_tricks.sliding_window_view
    local = windows(np.pad(field, 1, constant_values=np.nan), (3, 3))[rows, cols]
    if preserve_passes:
        origin = field[rows, cols, None, None]
        local = np.where(np.abs(local-origin)<=5,local,np.nan)
    centered = np.nanmedian(local, axis=(1, 2))
    field[rows, cols] = centered
    neighbors = windows(np.pad(field, 2, constant_values=np.nan), (5, 5))[rows, cols]
    opacity = windows(np.pad(alpha, 2), (5, 5))[rows, cols].astype(np.float32)/255
    weights = np.outer([1, 4, 6, 4, 1], [1, 4, 6, 4, 1])
    delta = neighbors - centered[:, None, None]
    # A gap in the raster has zero coverage. A large difference across an
    # overlap means the adjoining pixels belong to a different route pass.
    weights = opacity * weights * np.maximum(0, 1 - np.nan_to_num(np.abs(delta), nan=8)/8)
    filtered = centered + (weights*np.nan_to_num(delta)).sum(axis=(1, 2))/weights.sum(axis=(1, 2))
    result = arc.copy()
    result[active] = filtered
    return result


def round_reveal_caps(arc, alpha, x, y):
    """Stamp round ends into the reveal timeline while retaining finished art."""
    field = np.full(alpha.shape, np.inf, dtype=np.float32)
    active = arc >= 0
    field[y[active], x[active]] = arc[active]
    road = np.where(alpha >= ROAD, field, np.inf)
    rounded = field.copy()
    covered = np.zeros(alpha.shape, dtype=bool)
    for disk in REVEAL_DISKS:
        # A circle becomes visible when all of its road pixels have arrived.
        # Each pixel takes the earliest circle that covers it at this size,
        # preferring the largest size that fits its local road width.
        centers = maximum_filter(road, footprint=disk, mode="constant", cval=np.inf)
        stamps = minimum_filter(centers, footprint=disk, mode="constant", cval=np.inf)
        fits = np.isfinite(stamps)
        rounded[fits] = stamps[fits]
        covered |= fits
    if covered.any():
        # Give nearby antialiased fringe pixels the circle's timing, without
        # introducing any coverage outside the original authored silhouette.
        distance, nearest = distance_transform_edt(~covered, return_indices=True)
        fringe = ~covered & np.isfinite(field) & (distance <= 1.5)
        rounded[fringe] = np.maximum(field[fringe],
                                     rounded[tuple(nearest[:, fringe])] + .25*distance[fringe])
    result = arc.copy()
    result[active] = rounded[y[active], x[active]]
    return result


# This wrapper passes RD's centered geometry to RR's actual road/wake/rest
# classifier, independent of RR's original silhouette, title art or assets.
DRIVER = r"""
const input=readFileSync(0);
const n=input.readUInt32LE(0), P=[], air=[], cum=[];
let at=4;
for(let i=0;i<n;++i){
 P.push([input.readFloatLE(at),input.readFloatLE(at+4)]);
 cum.push(input.readFloatLE(at+8));air.push(input[at+12]!==0);at+=13;
}
const pixels=input.subarray(at);
const result=arcMap({P,air,cum,L:cum[n-1]},pixels);
process.stdout.write(Buffer.from(result.arc.buffer));
"""


def cook_card(raw, adapter, content=None):
    summit = content in SUMMIT_CARDS
    assert raw[:4] == b"RDC3" or (summit and raw[:4] == b"RDC4")
    cw, ch = struct.unpack_from("<HH", raw, 4)
    offset = 8 + 4 * cw * ch
    w, h, count, samples = struct.unpack_from("<BBHH", raw, offset)
    stride = 7 if raw[:4] == b"RDC4" else 3
    records = np.frombuffer(raw, PIXEL, count, offset + 14 + stride * samples).copy()
    assert 2 <= samples and w <= 147 and h <= 146
    y, x = records["y"], records["x"]
    alpha = np.zeros((h, w), np.uint8)
    alpha[y, x] = records["alpha"]
    if summit:
        path, points, air = summit_pen(content, alpha)
    else:
        pen = np.frombuffer(raw, "u1", count=3 * samples, offset=offset + 14).reshape(-1, 3)
        path, points, air = pen_path(pen, alpha)
    body = np.argwhere(alpha >= ROAD)
    span = np.ptp(points, axis=0) / np.maximum(1, np.ptp(body, axis=0)[::-1])
    if span.max() < .5 or path["arc"][-1] < 30 * ARC_UNIT:
        # RR fades the whole map in when the guide is too short for it.
        path = path[:0]
        records["arc"] = REST
        flag = bytes(8)
    else:
        flag = raw[offset + 6:offset + 14]
        if summit:
            # Bind road ink only to the grounded pass. The gold pen still
            # travels across the cannon, even where its projection crosses ink.
            arc = np.full(len(records), -1., dtype=np.float32)
        else:
            rgba = np.zeros((256, 256, 4), np.uint8)
            rgba[y, x, :3] = 225
            rgba[y, x, 3] = np.where(records["alpha"] >= ROAD, 255, records["alpha"])
            encoded = np.empty(len(path), dtype=[("pos", "<f4", 3), ("air", "u1")])
            encoded["pos"] = np.column_stack((points, path["arc"] / ARC_UNIT))
            encoded["air"] = air
            result = subprocess.run(["node", str(adapter)], check=True, capture_output=True,
                                    input=struct.pack("<I", len(path)) + encoded.tobytes() + rgba.tobytes())
            arc = np.frombuffer(result.stdout, "<f4").reshape(256, 256)[y, x]
        # RR leaves disconnected art for a lap-end fade. Attach those
        # pixels to the nearest connected pass so they appear as it moves.
        late = arc < 0
        samples_on_road = np.flatnonzero(~air)
        if late.any() and len(samples_on_road):
            tree = cKDTree(points[samples_on_road])
            distance, nearest = tree.query(np.column_stack((x[late], y[late])) + .5)
            arc[late] = path["arc"][samples_on_road[nearest]] / ARC_UNIT + .7 * distance
        arc = smooth_reveal(arc, alpha, x, y)
        arc = round_reveal_caps(arc, alpha, x, y)
        finish = max(0, int(path["arc"][-1]) - 2 * ARC_UNIT)
        records["arc"] = np.where(arc < 0, REST, np.minimum(finish, np.rint(arc * ARC_UNIT)))
    records.sort(order="arc", kind="stable")
    booked = int(np.count_nonzero(records["arc"] < REST))
    data = (b"RDC4" + raw[4:offset] + struct.pack("<BBHH", w, h, count, len(path))
            + flag + path.tobytes() + records.tobytes())
    stats = dict(width=w, height=h, pixels=count, tracedPixels=booked, restPixels=count-booked,
                 pathSamples=len(path), lengthPixels=float(path["arc"][-1]/ARC_UNIT if len(path) else 0),
                 insideRoadCenter=True)
    return data, stats


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path, help="Directory of existing RDC3 maps")
    cli.add_argument("output", type=Path)
    cli.add_argument("--rr-source", type=Path,
                     help="RetroRewind3D 1.0 tools/loading_reveal.cjs")
    cli.add_argument("--content", action="append", help="Limit cooking to the selected course card")
    cli.add_argument("--receipt", type=Path, required=True)
    args = cli.parse_args()
    sources = sorted(args.source.glob("rd_dx_*.bin"))
    if args.content:
        sources = [p for p in sources if p.stem in args.content]
        if {p.stem for p in sources} != set(args.content):
            cli.error("Missing input for at least one requested course card")
    if not sources:
        cli.error("No centered maps found")
    if any(p.stem not in SUMMIT_CARDS for p in sources) and not args.rr_source:
        cli.error("--rr-source is required for general RR route classification")
    author = args.rr_source.read_text() if args.rr_source else None
    args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="rd-reveal-classifier-") as temp:
        adapter = Path(temp) / "classify.cjs"
        if author:
            reference = author[author.index("const EDGE"):author.index("// Centripetal")]
            classify = author[author.index("function sees"):author.index("const input=readFileSync")]
            adapter.write_text("const {readFileSync}=require('node:fs');\n" + reference + classify + DRIVER)

        def one(source):
            try:
                data, stats = cook_card(source.read_bytes(), adapter, source.stem)
            except (AssertionError, subprocess.CalledProcessError, ValueError) as error:
                raise ValueError(f"{source.name}: {error}") from error
            (args.output / source.name).write_bytes(data)
            return dict(content=source.stem, **stats)

        with ThreadPoolExecutor(max_workers=6) as pool:
            rows = list(pool.map(one, sources))
    args.receipt.write_text(json.dumps(dict(rrClassifierSHA256=sha256(author.encode()).hexdigest() if author else None,
        maps=rows), indent=2) + "\n")
    print("Cooked", len(rows), "loading cards,", sum(p.stem in SUMMIT_CARDS for p in sources),
          "from Wii DK Summit checkpoints")


if __name__ == "__main__":
    main()
