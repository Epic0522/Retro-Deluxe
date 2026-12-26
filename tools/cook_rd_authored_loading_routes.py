#!/usr/bin/env python3
"""Bake the loading marker and reveal from each racing course's KMP routes."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
from pathlib import Path
import re
import struct

import numpy as np
from PIL import Image
from scipy.interpolate import PchipInterpolator
from scipy.ndimage import distance_transform_edt, map_coordinates
from scipy.sparse import csr_matrix
from scipy.sparse.csgraph import dijkstra, connected_components
from scipy.spatial import cKDTree

from cook_rd_detailed_loading import section
from rd_loading_reveal_timing import keep_reveal_with_pen
from cook_rd_loading_maps import ROOT, alpha_only, catalog, route, samples as legacy_samples
from cook_rd_rr_loading_maps import ARC_UNIT, PIXEL, ROAD, pack_pen, smooth_reveal, round_reveal_caps


def path_graph(kmp, checkpoints):
    field = b"CKPT" if checkpoints else b"ENPT"
    groups_field = b"CKPH" if checkpoints else b"ENPH"
    at, count = section(kmp, field)
    records = [kmp[at+20*i:at+20*(i+1)] for i in range(count)]
    if checkpoints:
        points = np.array([struct.unpack_from(">4f", row) for row in records]).reshape(-1, 2, 2).mean(axis=1)
        starts = [i for i, row in enumerate(records) if row[17] == 0]
    else:
        points = np.array([struct.unpack_from(">3f", row)[::2] for row in records])
        starts = [0]
    at, groups_count = section(kmp, groups_field)
    groups = [kmp[at+16*i:at+16*(i+1)] for i in range(groups_count)]
    exits = {row[0]+row[1]-1: [groups[idx][0] for idx in row[8:14] if idx < groups_count]
             for row in groups if row[1]}
    successors = [
        ([row[19]] if checkpoints and row[19] < count else exits.get(i, []) if checkpoints else
         exits.get(i, [i+1] if i+1 < count else []))
        for i, row in enumerate(records)]
    if not len(points):
        return []
    start = starts[0] if starts else 0
    pending = [(start, [])]
    results = []
    for _ in range(35000):
        if not pending:
            break
        node, prefix = pending.pop()
        route = prefix + [node]
        following = [idx for idx in successors[node] if idx not in route and idx < count]
        closed = start in successors[node]
        if closed or not following:
            results.append((points[route], closed))
        pending.extend((idx, route) for idx in reversed(following))
    closed = any(loop for _, loop in results)
    return sorted([(p, loop) for p, loop in results if loop == closed and len(p) >= 3],
                  key=lambda result: -len(result[0]))[:12]


def layout(card):
    assert card[:4] == b"RDC4"
    cw, ch = struct.unpack_from("<HH", card, 4)
    h = 8 + 4*cw*ch
    width, height, count, path_count = struct.unpack_from("<BBHH", card, h)
    rows = np.frombuffer(card, PIXEL, count, h+14+path_count*7).copy()
    assert len(card) == h+14+7*path_count+5*count
    alpha = np.zeros((height,width), np.uint8)
    alpha[rows["y"],rows["x"]] = rows["alpha"]
    flag = np.frombuffer(card, "<u2", 4, h+6).reshape(2, 2) / ARC_UNIT
    return h, rows, alpha, flag


def projection(rows, alpha, folders):
    options = []
    size = alpha.shape[::-1]
    for row in rows:
        names = re.findall(r'"textures/([^"]+)\.t3x"', row)
        if not names:
            continue
        name = names[-1] + ".png"
        values = re.findall(r"(-?\d+(?:\.\d*)?(?:[eE][+-]?\d+)?)f", row)
        frame = np.array(list(map(float, values[:4]))).reshape(2, 2)
        if np.any(frame[1] <= frame[0]):
            continue
        for image_path in (folder/name for folder in folders):
            if not image_path.is_file():
                continue
            image, _ = alpha_only(image_path)
            crop = image.getbbox()
            if not crop:
                continue
            reference = np.asarray(image.crop(crop).resize(size, Image.Resampling.LANCZOS))
            error = np.mean(np.abs(alpha.astype(float)-reference))
            scale = np.array(image.size)/(frame[1]-frame[0])
            resize = size/(np.array(crop[2:])-crop[:2])
            bias = -(frame[0]*scale+crop[:2])*resize
            options.append((float(error), image_path, scale*resize, bias))
            if error == 0:
                return options[-1]
    if not options:
        raise ValueError("Missing matching authored map image")
    return min(options, key=lambda candidate: candidate[0])


def legacy_projection(key, kmp, rows, alpha, cards):
    # Some cards predate the current art. Their original RDC2 guide still
    # has the world-to-map projection encoded before screen-space snapping.
    flag = re.findall(r"\{([^{}]+)\}", rows[1])[-2:]
    world_flag = np.array([[float(v) for v in re.findall(r"([-\d.]+)f", p)]
                           for p in flag])
    coordinates, closed = route(kmp)
    world = legacy_samples(np.asarray(coordinates),closed,world_flag)
    for folder in cards:
        card = folder/(key+".bin")
        if not card.is_file():
            continue
        raw = card.read_bytes()
        assert raw[:4] == b"RDC2"
        cw, ch = struct.unpack_from("<HH", raw, 4)
        h = 8+4*cw*ch
        w, hgt, pixels, count = struct.unpack_from("<BBHH", raw, h)
        if (hgt,w) != alpha.shape or count != len(world):
            continue
        old = np.frombuffer(raw,PIXEL,pixels,h+14+4*count)
        if not np.array_equal(alpha[old["y"],old["x"]],old["alpha"]):
            continue
        target = np.frombuffer(raw,"<u2",2*count,h+14).reshape(-1,2)/ARC_UNIT
        fit = np.array([np.polyfit(world[:,axis],target[:,axis],1) for axis in range(2)])
        scale, bias = fit.T
        error = np.linalg.norm(world*scale+bias-target,axis=1).max()
        if error <= .75 and np.all(scale > 0):
            return float(error),card,scale,bias
    raise ValueError("Unable to register the archived authored map")


def sample_route(points, closed, cannon, alpha):
    points = points[np.r_[True, np.linalg.norm(np.diff(points, axis=0), axis=1) > .015]]
    if closed and np.linalg.norm(points[-1] - points[0]) > .015:
        points = np.vstack((points, points[:1]))
    length = np.linalg.norm(np.diff(points, axis=0), axis=1)
    distance = np.r_[0., np.cumsum(length)]
    # A wrapped, local cubic keeps the finish seam smooth while bounding
    # every coordinate between adjacent authored guide points.
    if closed:
        knots = np.r_[distance[-2]-distance[-1], distance, distance[-1]+distance[1]]
        curve = PchipInterpolator(knots, np.vstack((points[-2], points, points[1])))
    else:
        curve = PchipInterpolator(distance, points)
    steps = np.ceil(length / .40).astype(int).clip(1)
    sample_at = np.r_[np.concatenate([distance[i] + length[i]*np.arange(n)/n
                                      for i, n in enumerate(steps)]), distance[-1]]
    samples = curve(sample_at)
    planar = np.r_[0, np.cumsum(steps)]
    airborne = np.zeros(len(samples), dtype=bool)
    for index, edge_length in enumerate(length):
        if edge_length < 14 or not len(cannon):
            continue
        end_dist = np.min(np.linalg.norm(cannon-points[index+1], axis=1))
        if end_dist > max(4, .2*edge_length):
            continue
        a, b = planar[index:index+2]
        straight = np.linspace(points[index], points[index+1], b-a+1)
        off = np.flatnonzero(map_coordinates(alpha, (straight-.5).T[::-1], order=1)<ROAD)
        if len(off) < .35*len(straight):
            continue
        samples[a:b+1] = straight
        airborne[a+off[0]:a+off[-1]+1] = True
    return samples, airborne


def rotate_guide(points, flag):
    direction = np.roll(points, -1, axis=0)-points
    lengths = np.square(direction).sum(axis=1)
    frac = ((flag-points)*direction).sum(axis=1)/np.maximum(lengths, .0001)
    drop = points+direction*frac.clip(0, 1)[:,None]
    nearest = int(np.argmin(np.square(drop-flag).sum(axis=1)))
    return np.vstack((drop[nearest], np.roll(points, -nearest-1, axis=0)))


def choose_guide(kmp, alpha, scale, bias, flag):
    check = path_graph(kmp, True)
    enemy = path_graph(kmp, False)
    at, count = section(kmp, b"CNPT")
    cannons = np.array([struct.unpack_from(">3f", kmp, at+28*i)[::2] for i in range(count)]).reshape(-1,2)*scale+bias
    distance = distance_transform_edt(alpha < ROAD)
    road = np.argwhere(alpha >= ROAD)[:, ::-1]+.5
    results = []
    for label, routes in (("checkpoints", check), ("enemy-route", enemy)):
        for coordinates, closed in routes:
            if not closed and any(loop for _,loop in check):
                continue
            projected = coordinates*scale+bias
            if label == "enemy-route" and closed:
                projected = rotate_guide(projected, flag)
            samples, cannon = sample_route(projected, closed, cannons, alpha)
            distances = map_coordinates(distance, (samples-.5).T[::-1], order=1,
                                        mode="constant", cval=16.)
            on_ground = ~cannon
            if not on_ground.any():
                continue
            tree = cKDTree(samples[on_ground])
            coverage = np.mean(np.minimum(tree.query(road)[0], 35.))
            wrong = np.mean(np.minimum(distances[on_ground],16.))
            max_step = float(np.linalg.norm(np.diff(samples, axis=0),axis=1).max(initial=0))
            start_error = np.linalg.norm(samples[0]-flag)
            # Primary lap checkpoints win when equally well registered.
            score = 3*wrong + coverage + .2*start_error + (0.75 if label=="enemy-route" else 0.)
            results.append((score,label,samples,cannon,closed,wrong,coverage,max_step))
    if not results:
        raise ValueError("No viable authored route")
    return min(results,key=lambda item:item[0])


def inset_map(alpha, points, flag):
    edge = np.array(alpha.shape[::-1],dtype=float)
    outside = np.max(np.abs(points-np.clip(points,0,edge-.0625)))
    if outside <= .0625:
        return alpha,points,flag,0.
    origin = np.floor(np.minimum(-1.,points.min(axis=0)-1.))
    end = np.ceil(np.maximum(edge+1.,points.max(axis=0)+1.))
    scale = min(1.,146./(end-origin).max())
    size = tuple((np.ceil((end-origin)*scale/2)*2).astype(int))
    canvas = Image.fromarray(alpha).transform(size,Image.Transform.AFFINE,
        (1./scale,0,origin[0],0,1./scale,origin[1]),Image.Resampling.BICUBIC)
    return np.asarray(canvas),(points-origin)*scale,(flag-origin)*scale,float(outside)


def trace_road(alpha, points, arc):
    # Spread each real path sample across its own road surface. A shortcut in
    # the 2D projection can't reveal the opposite bank of a gap or hairpin.
    road = alpha >= ROAD
    y, x = np.nonzero(road)
    centers = np.column_stack((x,y)) + .5
    label = np.full((road.shape[0]+2,road.shape[1]+2),-1,dtype=int)
    label[y+1,x+1] = np.arange(len(x))
    edge_from,edge_to,weights = [],[],[]
    for dx,dy in ((1,0),(0,1),(1,1),(-1,1)):
        there = label[y+1+dy,x+1+dx]
        allowed = there >= 0
        if dx and dy:
            allowed &= (label[y+1+dy,x+1]>=0) | (label[y+1,x+1+dx]>=0)
        here = np.flatnonzero(allowed)
        there = there[allowed]
        edge_from.extend((here,there))
        edge_to.extend((there,here))
        weights.extend((np.full(len(here),np.hypot(dx,dy)),)*2)
    graph = csr_matrix((np.concatenate(weights),(np.concatenate(edge_from),np.concatenate(edge_to))),
                       shape=(len(x),len(x)))
    _, nearest = cKDTree(centers).query(points)
    seeds, selected = np.unique(nearest,return_index=True)
    time = np.full(len(x),np.inf)
    time[seeds] = arc[selected]
    distances, _, owner = dijkstra(graph,directed=False,indices=seeds,
                                    min_only=True,return_predecessors=True)
    live = owner>=0
    time[live] = time[owner[live]] + .65*distances[live]

    # An entirely detached graphic has no road connection to the chosen
    # branch. Attach it at its nearest grounded passage and reveal it from
    # that edge, so it never pops in as a separate end-of-lap layer.
    detached = 0
    if not live.all():
        _, islands = connected_components(graph,directed=False)
        ground_tree = cKDTree(points)
        for island in np.unique(islands[~live]):
            body = np.flatnonzero(islands==island)
            gap, guide = ground_tree.query(centers[body])
            near = int(np.argmin(gap))
            dist = dijkstra(graph,directed=False,indices=int(body[near]))[body]
            time[body] = arc[guide[near]] + .65*(gap[near]+dist)
            detached += 1

    field = np.zeros(road.shape,dtype=np.float32)
    field[y,x] = time
    distance, neighbor = distance_transform_edt(~road,return_indices=True)
    fringe = (~road) & (alpha>0)
    field[fringe] = field[tuple(neighbor[:,fringe])] + .25*distance[fringe]
    return field,detached


def cook_card(source, headers, roots, images, archived):
    key = source.stem
    h, records, alpha, flag = layout(data := source.read_bytes())
    world = next((r/key/"course.kmp" for r in roots if (r/key/"course.kmp").is_file()),None)
    if world is None:
        raise ValueError("No matching course.kmp for "+key)
    raw = world.read_bytes()
    error, picture, scale, bias = projection(headers[key],alpha,images)
    art_error = error
    if error > 1.:
        error, picture, scale, bias = legacy_projection(key,raw,headers[key],alpha,archived)
    _, mode, samples, cannon, closed, wrong, coverage, _ = choose_guide(raw,alpha,scale,bias,flag.mean(axis=0))
    alpha,samples,flag,inset = inset_map(alpha,samples,flag)
    if inset:
        y,x = np.nonzero(alpha)
        records = np.zeros(len(x),dtype=PIXEL)
        records["y"],records["x"],records["alpha"] = y,x,alpha[y,x]
    path, points, air = pack_pen(samples,cannon,alpha)
    y, x = records["y"], records["x"]
    ground = np.flatnonzero(~air)
    if not len(ground):
        raise ValueError("No road-registered points for "+key)
    timeline, detached = trace_road(alpha,points[ground],path["arc"][ground]/ARC_UNIT)
    arc = timeline[y,x]
    arc = smooth_reveal(arc, alpha, x, y, preserve_passes=True)
    arc = round_reveal_caps(arc,alpha,x,y)
    arc = keep_reveal_with_pen(arc, alpha, x, y, path, ARC_UNIT, ROAD)
    records["arc"] = np.minimum(int(path["arc"][-1])-2*ARC_UNIT, np.rint(arc*ARC_UNIT))
    records.sort(order="arc", kind="stable")
    header = struct.pack("<BBHH",*alpha.shape[::-1],len(records),len(path))
    flag_bytes = np.rint(flag*ARC_UNIT).astype("<u2").tobytes()
    output = data[:h] + header + flag_bytes + path.tobytes() + records.tobytes()
    return output, dict(key=key, source=str(world), kmpSHA256=sha256(raw).hexdigest(),
            guide=mode, image=str(picture), imageError=art_error, projectionError=error, closed=closed, samples=len(path),
            air=int(air.sum()), cannon=int(cannon.sum()), offRoadError=float(wrong), detached=detached,
            routeCoverageError=float(coverage), inset=inset,
            lengthPixels=float(path["arc"][-1]/ARC_UNIT))


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source",type=Path,help="Existing Detailed loading cards")
    cli.add_argument("output",type=Path)
    cli.add_argument("--course-assets",type=Path,action="append",default=[])
    cli.add_argument("--map-images",type=Path,action="append",default=[])
    cli.add_argument("--registration-cards",type=Path,action="append",default=[])
    cli.add_argument("--content",action="append",default=[])
    cli.add_argument("--receipt",type=Path,required=True)
    args=cli.parse_args()
    courses=catalog("course_catalog.hpp","Courses[]={")
    art=catalog("rd_authored_maps.hpp","RdAuthoredMaps[]={")
    photo=catalog("rd_map_assets.hpp","RdMapCourses[]={")
    keys=[re.findall(r'"(rd_dx_\d+_\d+)"',row) for row in courses]
    headers={keys[i][-1]:(art[i],photo[i]) for i in range(len(keys)) if keys[i]}
    roots=(ROOT/"assets/courses",*args.course_assets)
    folders=(*args.map_images,*(ROOT/path for path in (
         "build/rd-pause-side-lines-20261128/textures","build/rd-art-overview/textures",
         "build/rd-maps/textures","build/race-maps/textures","project/map-outline-fixes-20261106/textures")))
    cards=sorted(k for k in headers if not args.content or k in args.content)
    assert cards and (not args.content or set(cards)==set(args.content))
    args.output.mkdir(parents=True,exist_ok=True)
    def one(key):
        f=args.source/(key+".bin")
        try:
            updated, stat=cook_card(f,headers,roots,folders,args.registration_cards)
        except (AssertionError,ValueError,FileNotFoundError) as error:
            return dict(key=key,error=str(error) or type(error).__name__)
        (args.output/f.name).write_bytes(updated)
        return stat
    with ThreadPoolExecutor(max_workers=6) as pool:
        report=list(pool.map(one,cards))
    args.receipt.write_text(json.dumps(report,ensure_ascii=False,indent=2)+"\n")
    errors=[r for r in report if "error" in r]
    print(len(report)-len(errors),"loading routes cooked;",len(errors),"failed")
    for row in errors:
        print(row["key"],row["error"])
    if errors:
        raise SystemExit(1)


if __name__=="__main__":
    main()
