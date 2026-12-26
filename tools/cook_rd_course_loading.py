"""Pack the approved RD loading animation as lossless native-pixel masks."""
import argparse
from dataclasses import dataclass
from math import pi, sin
from hashlib import sha256
from pathlib import Path

from PIL import Image, ImageChops, ImageSequence

PROJECT = Path(__file__).resolve().parent.parent
PREVIEWS = PROJECT / "outputs/rd-course-loading-20261123"
CORE_SHA256 = "75cb64ae17ccd99418377baa8aafbb8e77d17bb3b2132fa8d1449baee8235448"
EXTRA_SHA256 = "3a9d1d3645378d0595d07539f35729fac18f7acd3c727fd8ab21a20ed7ff4a87"
# Catalogue order, with GBA/GCN and Wii/DS swapped relative to the review sheet.
REVIEW_CELLS = (0, 1, 3, 2, 5, 4, 6, 7, 8, 9)
LCD_WIDTH, LCD_HEIGHT = 320, 240
WIDTH, HEIGHT, TOP = 176, 48, 192
FRAME_MS, FADE_MS, HOLD_MS = 20, 280, 880
CORE_TRAVEL, EXTRA_TRAVEL = 1080, 760


@dataclass
class Clip:
    width: int
    forward: list
    returning: list


def encode(samples):
    """Store runs of black/white, repeated shades, and literal shades."""
    encoded = bytearray()
    start = 0
    while start < len(samples):
        shade = samples[start]
        stop = start + 1
        if shade in (0, 255) or samples[start:start + 3] == bytes([shade]) * 3:
            while stop < min(start + 64, len(samples)) and samples[stop] == shade:
                stop += 1
            count = stop - start - 1
            if shade == 0:
                encoded.append(count)
            elif shade == 255:
                encoded.append(0x40 | count)
            else:
                encoded.extend((0x80 | count, shade))
        else:
            while stop < min(start + 64, len(samples)):
                value = samples[stop]
                if value in (0, 255) or samples[stop:stop + 3] == bytes([value]) * 3:
                    break
                stop += 1
            encoded.append(0xC0 | (stop - start - 1))
            encoded.extend(samples[start:stop])
        start = stop
    return bytes(encoded)


def approved_poses(preview, digest, travel):
    if sha256(preview.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Expected the approved animation in {preview}")
    returning = FADE_MS + travel + HOLD_MS
    starts = (FADE_MS, returning)
    poses = {stamp: None for start in starts for stamp in range(start, start + travel + 1, FRAME_MS)}
    elapsed = 0
    with Image.open(preview) as sheet:
        for frame in ImageSequence.Iterator(sheet):
            end = elapsed + frame.info["duration"]
            samples = [stamp for stamp in range(elapsed, end, FRAME_MS) if stamp in poses]
            if samples:
                image = frame.convert("L")
                for stamp in samples:
                    poses[stamp] = image
            elapsed = end
    if any(pose is None for pose in poses.values()):
        raise ValueError("Missing a frame from one of the approved directions")
    return tuple([poses[stamp] for stamp in range(start, start + travel + 1, FRAME_MS)]
                 for start in starts)


def lcd_cell(sheet, box):
    source = sheet.crop(box)
    lcd = Image.new("L", (LCD_WIDTH, LCD_HEIGHT))
    lcd.paste(source, ((LCD_WIDTH - source.width) // 2, LCD_HEIGHT - source.height))
    return lcd


def tour_pose(original, incoming, elapsed):
    if elapsed <= 0:
        return original
    if elapsed >= EXTRA_TRAVEL:
        return incoming
    # Keep the approved collision and use the actual LCD boundary for ingress.
    contact = original.getbbox()[2] - incoming.getbbox()[0]
    entrance = original.width // 2 + 82
    impact = 180
    if elapsed < impact:
        entering = entrance - (entrance - contact) * (elapsed / impact) ** 1.25
        outgoing = 0
    else:
        elapsed -= impact
        rebound = 4 * sin(pi * min(1, elapsed / 48)) ** 2
        follow = min(1, max(0, (elapsed - 36) / 200))
        entering = contact * (1 - follow) ** 2.4 + rebound
        launch = min(1, elapsed / 205)
        outgoing = max((contact + 84) * (1 - (1 - launch) ** 1.52), contact - entering)
    a = Image.new("L", original.size)
    b = Image.new("L", original.size)
    a.paste(original, (-round(outgoing), 0))
    b.paste(incoming, (round(entering), 0))
    return ImageChops.lighter(a, b)


def approved_clips(core, extra):
    forward, returning = approved_poses(core, CORE_SHA256, CORE_TRAVEL)
    clips = []
    for cell in REVIEW_CELLS:
        x = 12 + cell % 2 * 332
        y = 45 + cell // 2 * 79
        box = (x, y, x + 320, y + 56)
        clips.append(Clip(WIDTH, [lcd_cell(pose, box) for pose in forward],
                          [lcd_cell(pose, box) for pose in returning]))

    # Play the peak once, then reuse the approved retreat down to the
    # three-pixel mosaic (half the peak grid) before the 880 ms hold.
    snes = clips[0]
    strike, retreat, settle, resume = 51, 4, 11, 15
    assert snes.forward[strike].tobytes() == snes.returning[0].tobytes()
    snes.forward = snes.forward[:strike + 1] + snes.returning[retreat:settle + 1]
    snes.returning = [snes.returning[settle]] + snes.returning[resume:]

    forward, returning = approved_poses(extra, EXTRA_SHA256, EXTRA_TRAVEL)
    tour_box = (12, 219, 312, 275)
    tour_forward = []
    tour_return = []
    for poses, destination in ((forward, tour_forward), (returning, tour_return)):
        start, end = poses[0].crop(tour_box), poses[-1].crop(tour_box)
        a, b = lcd_cell(poses[0], tour_box), lcd_cell(poses[-1], tour_box)
        for elapsed, pose in enumerate(poses):
            stamp = elapsed * FRAME_MS
            if tour_pose(start, end, stamp).tobytes() != pose.crop(tour_box).tobytes():
                raise ValueError(f"Tour motion differs from the approved frame at {stamp} ms")
            destination.append(tour_pose(a, b, stamp))
    clips.append(Clip(LCD_WIDTH, tour_forward, tour_return))
    gp = (324, 219, 624, 275)
    clips.append(Clip(WIDTH, [lcd_cell(pose, gp) for pose in forward],
                      [lcd_cell(pose, gp) for pose in returning]))
    return clips


def emit(clips, destination):
    offsets = {}
    packed = bytearray()
    frames = []
    animations = []
    for clip in clips:
        animations.append((len(frames), len(clip.forward), len(clip.returning), clip.width))
        assert clip.forward[0].tobytes() == clip.returning[-1].tobytes()
        assert clip.forward[-1].tobytes() == clip.returning[0].tobytes()
        left = (LCD_WIDTH - clip.width) // 2
        for lcd in clip.forward + clip.returning:
            mask = lcd.crop((left, TOP, left + clip.width, TOP + HEIGHT))
            if mask.histogram()[0] != lcd.histogram()[0] - (LCD_WIDTH * LCD_HEIGHT - clip.width * HEIGHT):
                raise ValueError("A nonblack pixel falls outside the packed rectangle")
            # Match libctru's rotated framebuffer, with consecutive bottom-up columns.
            samples = mask.transpose(Image.Transpose.ROTATE_270).tobytes()
            if samples not in offsets:
                offsets[samples] = len(packed)
                packed.extend(encode(samples))
            frames.append(offsets[samples])

    lines = [
        "// Generated by tools/cook_rd_course_loading.py from the approved RD previews.",
        "namespace mkw::course_loading {",
        f"inline constexpr unsigned Width = {WIDTH}, MaxWidth = {LCD_WIDTH}, Height = {HEIGHT}, Top = {TOP};",
        f"inline constexpr unsigned FrameMs = {FRAME_MS};",
        "struct Animation { unsigned first, count, returnCount, width; };",
        "inline constexpr Animation Animations[] = {",
    ]
    for first, count, return_count, width in animations:
        lines.append(f"    {{{first}, {count}, {return_count}, {width}}},")
    lines += ["};", "inline constexpr std::uint32_t FrameOffsets[] = {"]
    for start in range(0, len(frames), 12):
        lines.append("    " + ", ".join(map(str, frames[start:start + 12])) + ",")
    lines += ["};", "inline constexpr unsigned char FrameBytes[] ="]
    for start in range(0, len(packed), 48):
        row = packed[start:start + 48]
        lines.append('    "' + "".join(f"\\x{b:02x}" for b in row) + '"')
    lines += [";", "}", ""]
    destination.write_text("\n".join(lines))
    print(f"{len(frames)} frames across {len(clips)} platforms, {len(offsets)} unique masks, {len(packed):,} encoded bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", default=PREVIEWS / "rd-course-loading-return.gif", type=Path)
    parser.add_argument("--extra", default=PREVIEWS / "rd-course-loading-tour-gp-v3.gif", type=Path)
    parser.add_argument("--output", default=PROJECT / "include/mkw/rd_course_loading_frames.inc", type=Path)
    args = parser.parse_args()
    emit(approved_clips(args.core, args.extra), args.output)
