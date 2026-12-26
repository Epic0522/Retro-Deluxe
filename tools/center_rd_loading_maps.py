#!/usr/bin/env python3
"""Place the Detailed loading marker along the middle of the visible road."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import struct

import numpy as np
from scipy.ndimage import label, map_coordinates
from scipy.spatial import cKDTree

ROOT = Path(__file__).resolve().parents[1]
TICKS = 102
ROAD_ALPHA = 128
RECORD = np.dtype([("x", "u1"), ("y", "u1"), ("alpha", "u1"), ("time", "<u2")])
OFFSETS = np.arange(-18, 18.25, .25)
FOOTPRINT = np.array([(x, y) for y in range(-3, 4) for x in range(-3, 4)])
CENTER_DISTANCE = np.linalg.norm(FOOTPRINT, axis=1)
EDGE_DISTANCE = np.linalg.norm(np.maximum(0, np.abs(FOOTPRINT) - .5), axis=1)
MAX_STEP = 12


def cross_section(point, normal, alpha):
    cut = point + OFFSETS[:, None] * normal
    samples = map_coordinates(alpha, (cut - .5).T[::-1], order=1, mode="constant", cval=0)
    road = samples >= ROAD_ALPHA
    edges = np.flatnonzero(np.diff(np.r_[False, road, False])).reshape(-1, 2)
    if not len(edges):
        return point
    limits = OFFSETS[edges - np.array([0, 1])]
    centers = limits.mean(axis=1)
    # Select the cross-section closest to the authored race direction.
    cost = np.maximum(limits[:, 0], -limits[:, 1]).clip(0) + .20 * np.abs(centers)
    return point + centers[cost.argmin()] * normal


def follow_continuously(costs, road, start, closed):
    neighbors = cKDTree(road)
    previous = np.array([start])
    total = np.zeros(1)
    states = [previous]
    links = []
    for step, costs_at_step in enumerate(costs[1:], 1):
        if closed and step == len(costs) - 1:
            # The last sample is allowed to hold near the start. A short
            # wait is preferable to jumping to a different branch.
            preferred = np.flatnonzero(np.square(road - road[start]).sum(axis=1) <= MAX_STEP ** 2)
        else:
            preferred = np.argpartition(costs_at_step, min(64, len(road) - 1))[:64]
        survivors = previous[np.argsort(total)[:32]]
        if not np.any(np.square(road[previous, None, :] - road[preferred, :]).sum(axis=2) <= MAX_STEP ** 2):
            nearby = np.unique(np.concatenate(neighbors.query_ball_point(road[survivors[:6]], MAX_STEP)))
            preferred = nearby[np.argsort(costs_at_step[nearby])[:64]]
        candidates = np.union1d(preferred, survivors)
        offsets = road[previous, None, :] - road[candidates, :]
        motion = np.square(offsets).sum(axis=2)
        transition = np.where(motion <= MAX_STEP ** 2, total[:, None] + .12 * motion, np.inf)
        parent = transition.argmin(axis=0)
        travel_cost = transition[parent, np.arange(len(candidates))]
        reachable = np.isfinite(travel_cost)
        previous = candidates[reachable]
        total = travel_cost[reachable] + costs_at_step[previous]
        states.append(previous)
        links.append(parent[reachable])
    current = total.argmin()
    if closed:
        gap = np.square(road[previous] - road[start]).sum(axis=1)
        valid = np.flatnonzero(gap <= MAX_STEP ** 2)
        if len(valid):
            current = valid[total[valid].argmin()]
    chosen = [states[-1][current]]
    for state, link in zip(states[-2::-1], reversed(links)):
        current = link[current]
        chosen.append(state[current])
    return np.array(chosen[::-1])


def center_route(raw, alpha):
    closed = np.array_equal(raw[0], raw[-1])
    path = raw[:-1] if closed else raw
    route = np.linspace(0, len(raw) - 1, TICKS + 1)
    points = np.stack([np.interp(route, np.arange(len(raw)), channel) for channel in raw.T], -1)
    step = max(1, len(raw) // 120)
    at = np.rint(route).astype(int)
    before, after = at - step, at + step
    if closed:
        before %= len(path)
        after %= len(path)
    else:
        before = before.clip(0, len(path) - 1)
        after = after.clip(0, len(path) - 1)
    tangent = path[after] - path[before]
    tangent /= np.linalg.norm(tangent, axis=1).clip(.001)[:, None]
    normals = tangent[:, [1, 0]] * [-1, 1]
    road_y, road_x = np.nonzero(alpha >= ROAD_ALPHA)
    if not len(road_x):
        raise ValueError("map has no solid road pixels")
    road = np.stack((road_x, road_y), -1)
    # Use the actual edges of off-road pixel squares when sizing the marker.
    terrain = np.pad(alpha >= ROAD_ALPHA, 3)
    ox, oy = FOOTPRINT.T
    allowed = terrain[road_y[:, None] + 3 + oy, road_x[:, None] + 3 + ox]
    clearance = np.min(np.where(allowed, 8, EDGE_DISTANCE), axis=1)
    radii = np.clip(np.floor((clearance - .125) * 16), 1, 44).astype(np.uint8)
    costs = []
    for point, normal in zip(points, normals):
        middle = cross_section(point, normal, alpha)
        error = np.square(road + .5 - middle).sum(axis=1)
        deviation = np.square(road + .5 - point).sum(axis=1)
        costs.append(error + .10 * deviation - .65 * np.minimum(clearance, 4))
    best = np.array([cost.argmin() for cost in costs])
    jumps = np.square(np.diff(road[best], axis=0)).sum(axis=1)
    breaks = np.array([], dtype=int)
    if np.any(jumps > MAX_STEP ** 2):
        islands, _ = label(alpha >= ROAD_ALPHA, np.ones((3, 3)))
        island_at = islands[road[best, 1], road[best, 0]]
        breaks = np.flatnonzero((jumps > (2 * MAX_STEP) ** 2) & (np.diff(island_at) != 0)) + 1
        for first, end in zip(np.r_[0, breaks], np.r_[breaks, len(best)]):
            if np.any(jumps[first:end - 1] > MAX_STEP ** 2):
                best[first:end] = follow_continuously(costs[first:end], road, best[first],
                                                      closed and not len(breaks))
    result = np.column_stack((road[best], radii[best])).astype(np.uint8)
    drift = np.linalg.norm(road[best] + .5 - points, axis=1)
    if closed:
        end_step = np.linalg.norm(road[best[-2]] - road[best[0]])
        if end_step <= MAX_STEP:
            result[-1] = result[0]
    for i in breaks:
        # Some courses have genuinely disconnected artwork. Cross that
        # gap with the marker hidden, then resume on the next road.
        result[i - 1:i + 1, 2] = 0
        result[max(0, i - 2), 2] //= 2
        result[min(TICKS, i + 1), 2] //= 2
    return result, float(drift.max())


def center_card(data):
    assert data[:4] == b"RDC2"
    cw, ch = struct.unpack_from("<HH", data, 4)
    header = 8 + cw * ch * 4
    w, h, pixels, count = struct.unpack_from("<BBHH", data, header)
    assert len(data) == header + 14 + 4 * count + 5 * pixels
    flag = data[header + 6:header + 14]
    raw = np.frombuffer(data, "<u2", count=count * 2, offset=header + 14).reshape(-1, 2) / 16
    records = np.frombuffer(data, RECORD, count=pixels, offset=header + 14 + 4 * count).copy()
    alpha = np.zeros((h, w), np.uint8)
    alpha[records["y"], records["x"]] = records["alpha"]
    assert len(raw) >= 2
    route, drift = center_route(raw, alpha)
    # Reveal every pixel beside the centered route and guarantee that the
    # entire footprint is visible before the corresponding dot is drawn.
    order = np.zeros((h, w), np.uint16)
    x, y = records["x"].astype(int), records["y"].astype(int)
    points = route[:, :2].astype(int)
    for start in range(0, pixels, 512):
        end = slice(start, start + 512)
        nearest = np.argmin((x[end, None] - points[:, 0]) ** 2 + (y[end, None] - points[:, 1]) ** 2, axis=1)
        order[y[end], x[end]] = nearest * 65534 // TICKS
    for tick, (x0, y0, radius) in enumerate(route):
        if not radius:
            continue
        visible = CENTER_DISTANCE < radius / 16 + .5
        hit_x, hit_y = FOOTPRINT[visible].T + np.array([x0, y0])[:, None]
        assert np.all((hit_x >= 0) & (hit_x < w) & (hit_y >= 0) & (hit_y < h))
        assert np.all(alpha[hit_y, hit_x] >= ROAD_ALPHA)
        order[hit_y, hit_x] = np.minimum(order[hit_y, hit_x], tick * 65534 // TICKS)
    records["time"] = order[y, x]
    records.sort(order="time", kind="stable")
    payload = struct.pack("<BBHH", w, h, pixels, len(route)) + flag + route.tobytes() + records.tobytes()
    visible = route[:, 2] > 0
    steps = np.linalg.norm(np.diff(points, axis=0), axis=1)
    stats = dict(samples=len(route), narrowSamples=int(np.count_nonzero(visible & (route[:, 2] < 12))),
                 maxGuideCorrection=round(drift, 2), hiddenSamples=int((~visible).sum()),
                 maxStep=round(float(steps[visible[:-1] & visible[1:]].max(initial=0)), 2),
                 safeFootprint=True)
    return b"RDC3" + data[4:header] + payload, stats


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("output", type=Path)
    cli.add_argument("--source", type=Path, action="append", required=True,
                     help="Directory with cooked course cards, highest priority first")
    cli.add_argument("--receipt", type=Path, required=True)
    args = cli.parse_args()
    catalog = (ROOT / "include/mkw/course_catalog.hpp").read_text().split("Courses[]={", 1)[1].split("\n};", 1)[0]
    contents = [re.findall(r'"([^"]*)"', row)[5] for row in catalog.splitlines() if row.startswith('{"')]
    contents = [content for content in contents if not content.startswith("rd_bt_")]
    args.output.mkdir(exist_ok=True, parents=True)

    def one(content):
        name = content + ".bin"
        source = next(root / name for root in args.source if (root / name).is_file())
        try:
            new, stats = center_card(source.read_bytes())
        except (AssertionError, ValueError) as error:
            raise ValueError(f"{content}: {error}") from error
        (args.output / name).write_bytes(new)
        return dict(content=content, **stats)

    with ThreadPoolExecutor(max_workers=6) as pool:
        receipt = list(pool.map(one, contents))
    args.receipt.write_text(json.dumps(receipt, indent=2) + "\n")
    print(f"Verified {len(receipt)} maps and {sum(row['samples'] for row in receipt)} marker positions")


if __name__ == "__main__":
    main()
