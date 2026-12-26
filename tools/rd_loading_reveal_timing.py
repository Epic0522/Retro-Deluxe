"""Keep authored Detailed loading ink with the pen at overlapping route passes."""

import numpy as np
from scipy.ndimage import distance_transform_edt


def keep_reveal_with_pen(arc, alpha, x, y, path, arc_unit, road_alpha):
    """Advance late ink across the width of the pen's current strip of road."""
    if len(path) < 2 or not path["visible"].any():
        return arc

    points = np.column_stack((path["x"], path["y"])) / arc_unit
    distance = path["arc"].astype(float) / arc_unit
    # Use a short secant so quantization in the encoded path cannot turn
    # neighbouring cross sections in opposite directions.
    before = np.column_stack([np.interp(distance - 1.25, distance, axis) for axis in points.T])
    after = np.column_stack([np.interp(distance + 1.25, distance, axis) for axis in points.T])
    tangent = after - before
    length = np.linalg.norm(tangent, axis=1)
    grounded = (path["visible"] != 0) & (length > 0)
    normal = tangent[:, [1, 0]] * [-1, 1] / np.maximum(length[:, None], .01)
    offsets = np.arange(0., 8.01, .25)

    near_start = np.searchsorted(distance, distance - 14)
    near_end = np.searchsorted(distance, distance + 14, side="right")
    road = np.pad(alpha >= road_alpha, 9)
    field = np.full(alpha.shape, np.inf)
    arrival = distance[:, None] + offsets[None, :] * .18
    for side in (-1, 1):
        ray = np.floor(points[:, None, :] + side * normal[:, None, :] * offsets[None, :, None])
        cols, rows = ray.astype(int).transpose(2, 0, 1)
        connected = np.logical_and.accumulate(road[rows + 9, cols + 9], axis=1) & grounded[:, None]
        width = np.count_nonzero(connected, axis=1)
        # At a crossing the raster continues down the other branch. Bound
        # lateral reach by the lower quartile of nearby valid cross sections.
        valid = np.r_[0, np.cumsum(width > 0)]
        count = valid[near_end] - valid[near_start]
        reach = np.zeros(len(path))
        for steps in range(1, len(offsets) + 1):
            spans = np.r_[0, np.cumsum(width >= steps)]
            retains_width = (spans[near_end] - spans[near_start]) > .75 * count
            reach[retains_width] = steps * .25
        swept = connected & (offsets <= np.maximum(3.5, reach[:, None]))
        np.minimum.at(field, (rows[swept], cols[swept]), arrival[swept])

    # Follow the original antialias fringe connected to the newly swept road.
    separation, nearest = distance_transform_edt(alpha < road_alpha, return_indices=True)
    fringe = (alpha < road_alpha) & (alpha > 0) & (separation <= 1.5)
    field[fringe] = field[tuple(nearest[:, fringe])] + separation[fringe] * .25
    swept = field[y, x]
    # Keep the original rounded front for ordinary short differences.
    return np.where((arc >= 0) & (arc > swept + 8.), swept, arc)
