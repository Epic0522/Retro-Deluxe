#!/usr/bin/env python3
"""Author the fixed-order Retro Deluxe word animation on the approved scene."""

import argparse
import copy
import hashlib
import json
import math
import re
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
STATES = ("class", "evo", "moder")
SEQUENCE = (1, 0, 1, 2, 1)
HOLD_TICKS = 300
LETTER_TICKS = 6
LETTER_COUNT = 11
LEG_TICKS = HOLD_TICKS + LETTER_COUNT * LETTER_TICKS
PERIOD = 4 * LEG_TICKS


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def letter_state(tick, letter):
    phase = int(tick) % PERIOD
    leg, elapsed = divmod(phase, LEG_TICKS)
    return SEQUENCE[leg + (elapsed >= HOLD_TICKS + letter * LETTER_TICKS)]


def append_accessor(document, buffer, values, kind, component=5126):
    types = {5126: "<f4", 5123: "<u2"}
    array = np.asarray(values, dtype=types[component])
    buffer.extend(bytes((-len(buffer)) % 4))
    offset = len(buffer)
    buffer.extend(array.tobytes())
    view = len(document["bufferViews"])
    document["bufferViews"].append(dict(buffer=0, byteOffset=offset, byteLength=array.nbytes))
    accessor = dict(bufferView=view, componentType=component, count=len(array), type=kind)
    if component == 5126:
        accessor.update(min=np.atleast_1d(array.min(axis=0)).tolist(),
                        max=np.atleast_1d(array.max(axis=0)).tolist())
    document["accessors"].append(accessor)
    return len(document["accessors"]) - 1


def prepare_artwork(base, output):
    receipt = json.loads((ROOT / "build/rd-title-logo/receipt.json").read_text())
    source = ROOT / "assets/retro-deluxe-title"
    for name, expected in receipt["inputs"].items():
        assert digest(source / name) == expected

    atlas = Image.new("RGBA", (256, 128))
    main_box = receipt["mainBox"]
    main = Image.open(source / "mk.png").convert("RGBA").crop(main_box)
    main = main.convert("RGBa").resize((256, 31), Image.Resampling.LANCZOS).convert("RGBA")
    atlas.paste(main, (0, 0))
    glyphs = []
    cursor = 1
    for glyph in receipt["glyphs"]:
        box = glyph["sourceBox"]
        width = round((box[2] - box[0]) * .14)
        height = round((box[3] - box[1]) * .14)
        assert height <= 28 and cursor + width <= 255
        for state, name in enumerate(STATES):
            filename = f'{glyph["index"]:02d}-{glyph["letter"]}-{name}.png'
            original = Image.open(ROOT / "build/rd-title-logo/letters" / filename).convert("RGBA")
            assert original.size == (box[2] - box[0], box[3] - box[1])
            reduced = original.convert("RGBa").resize((width, height), Image.Resampling.LANCZOS)
            atlas.paste(reduced.convert("RGBA"), (cursor, 33 + state * 32))
        glyphs.append(dict(index=glyph["index"], letter=glyph["letter"], sourceBox=box,
                           atlasBox=[cursor, 65, cursor + width, 65 + height]))
        cursor += width + 3
    assert cursor <= 257
    atlas.save(output / "logo-unbled.png")
    subprocess.run([sys.executable, str(ROOT / "tools/release/banner/prepare_logo_texture.py"),
                    str(output / "logo-unbled.png"), str(output / "logo.png")], check=True)
    padded = Image.open(output / "logo.png").convert("RGBA")
    pixels = np.array(padded)
    guard = np.array(padded.getchannel("A").filter(ImageFilter.MaxFilter(5)))
    # A two-texel colour guard covers every bilinear footprint that has
    # nonzero alpha. Distant transparent RGB need not occupy compressed data.
    pixels[guard == 0, :3] = 0
    quantized = (pixels // 16) * 17
    Image.fromarray(quantized).save(output / "logo.png")

    document = json.loads((base / "banner.gltf").read_text())
    buffer = bytearray((base / "banner.bin").read_bytes())
    metadata = json.loads((base / "production_data.json").read_text())
    logo_node = next(node for node in document["nodes"] if node["name"] == "name")
    mesh = document["meshes"][logo_node["mesh"]]
    template_material = mesh["primitives"][0]["material"]
    composition = metadata["composition"]
    unit = composition["logoWidth"] / 1600
    source_center = (main_box[1] + max(g["sourceBox"][3] for g in glyphs)) / 2

    def quad(source_box, atlas_box, material):
        left, top, right, bottom = source_box
        x0 = (left - 800) * unit
        x1 = (right - 800) * unit
        y0 = composition["logoCenter"] + (source_center - bottom) * unit
        y1 = composition["logoCenter"] + (source_center - top) * unit
        depth = composition["logoDepth"]
        u0, v0, u1, v1 = atlas_box
        positions = [[x0, y0, depth], [x1, y0, depth],
                     [x1, y1, depth], [x0, y1, depth]]
        # This exporter already flips image rows for the native texture.
        # Its final vertex coordinates consume the original top-down V.
        uv = [[u0 / 256, v1 / 128], [u1 / 256, v1 / 128],
              [u1 / 256, v0 / 128], [u0 / 256, v0 / 128]]
        attributes = dict(POSITION=append_accessor(document, buffer, positions, "VEC3"),
                          NORMAL=append_accessor(document, buffer, [[0, 0, -1]] * 4, "VEC3"),
                          TEXCOORD_0=append_accessor(document, buffer, uv, "VEC2"))
        indices = append_accessor(document, buffer, [0, 2, 1, 0, 3, 2, 0, 1, 2, 0, 2, 3],
                                  "SCALAR", 5123)
        return dict(attributes=attributes, indices=indices, material=material)

    mesh["primitives"] = [quad(main_box, [0, 0, 256, 31], template_material)]
    for glyph in glyphs:
        name = f'rd_glyph_{glyph["index"]:02d}'
        material = copy.deepcopy(document["materials"][template_material])
        material["name"] = name
        material_index = len(document["materials"])
        document["materials"].append(material)
        metadata["materials"][name] = None
        mesh["primitives"].append(quad(glyph["sourceBox"], glyph["atlasBox"], material_index))
    metadata["counts"]["name"] = 24
    document["buffers"][0]["byteLength"] = len(buffer)
    (output / "banner.bin").write_bytes(buffer)
    (output / "banner.gltf").write_text(json.dumps(document, separators=(",", ":")))
    (output / "production_data.json").write_text(json.dumps(metadata, separators=(",", ":")))
    schedule = dict(sequence=list(SEQUENCE), states=list(STATES), holdTicks=HOLD_TICKS,
                    letterTicks=LETTER_TICKS, legTicks=LEG_TICKS, periodTicks=PERIOD,
                    glyphs=glyphs, mainBox=main_box, sourceCenter=source_center,
                    sourceHashes=receipt["inputs"], atlasSize=[256, 128], textureBytes=65536)
    (output / "rd-logo.json").write_text(json.dumps(schedule, indent=2))
    return schedule


def build_native_graph(converter, output, dependency):
    # The approved exporter is a top-level script. Reuse its geometry, GX
    # materials and compact character curves, then add the word animation.
    source = converter.read_text()
    source, replacements = re.subn(r"O=Path\('[^'\n]+'\)", f"O=Path({str(output)!r})", source, count=1)
    assert replacements == 1
    source = source.split("payload=pc.write(cg)", 1)[0]
    sys.path.insert(0, str(dependency))
    namespace = dict(__file__=str(converter))
    exec(compile(source, str(converter), "exec"), namespace)
    cg = namespace["cg"]
    model = namespace["m"]
    return namespace, cg, model


def add_word_animation(cg, model):
    from cgfx.canm import (CANM, CANMBoneVector2, FloatAnimationCurve, FloatSegment,
                           InterpolationType, QuantizationType, RepeatMethod, StepLinear64Key)
    from cgfx.animation import AnimationGroupMember, AnimationGroupMemberType

    group = model.animation_group_descriptions.dict["MaterialAnimation"]
    # The scene previously had no material animation. Bind only the eleven
    # translated coordinates that this animation actually evaluates.
    group.members.dict.nodes = group.members.dict.nodes[:1]
    animation = CANM()
    animation.name = "COMMON"
    animation.target_animation_group_name = "MaterialAnimation"
    animation.frame_size = float(PERIOD)
    template = model.materials["banner_logo_alpha"]
    material_offsets = {}
    for letter in range(LETTER_COUNT):
        name = f"rd_glyph_{letter:02d}"
        material = model.materials[name]
        for field in ("user_data", "material_color", "rasterization", "fragment_operations",
                      "texture_mappers", "shader", "fragment_shader"):
            setattr(material, field, getattr(template, field))
        coordinator = material.texture_coordinators[0]
        coordinator.matrix_mode = 0
        coordinator.should_generate_matrix = True
        path = f'Materials["{name}"].TextureCoordinators[0].Translate'
        member = AnimationGroupMember()
        member.object_type = AnimationGroupMemberType.TextureCoordinator
        member.path = path
        member.member = name
        member.blend_operation_index = "TextureCoordinators[0]"
        member.value_offset = 28
        member.value_size = 8
        member.unknown = 2
        member.field_type = 5
        member.field_index = 0
        member.value_index = 2
        member.parent_name = name
        group.members.add(path, member)

        curve = FloatAnimationCurve()
        curve.start_frame = 0.
        curve.end_frame = float(PERIOD)
        curve.pre_repeat_method = curve.post_repeat_method = RepeatMethod.Repeat
        segment = FloatSegment()
        segment.start_frame = 0.
        segment.end_frame = float(PERIOD)
        segment.interpolation = InterpolationType.Nearest
        segment.quantization = QuantizationType.StepLinear64
        # DCC Maya subtracts its translation. With native top-down V, a
        # negative parameter advances to the following atlas row.
        keys = [(0, 0.)]
        for leg, state in enumerate(SEQUENCE[1:]):
            tick = leg * LEG_TICKS + HOLD_TICKS + letter * LETTER_TICKS
            keys.append((tick, (1 - state) * .25))
        keys.append((PERIOD, 0.))
        segment.keys = [StepLinear64Key(float(tick), float(value)) for tick, value in keys]
        curve.segments = [segment]
        element = CANMBoneVector2()
        element.bone_path = path
        element.x = 0.
        element.y = curve
        animation.member_animations_data.add(path, element)
        material_offsets[name] = (element, member, keys)
    cg.data.material_animations.add("COMMON", animation)
    return animation, material_offsets


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base-work", type=Path, required=True)
    parser.add_argument("--base-converter", type=Path, required=True)
    parser.add_argument("--pycgfx-root", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--bannertool", type=Path, required=True)
    parser.add_argument("--audio-config", type=Path,
                        default=ROOT / "project/rd-banner-audio.json")
    parser.add_argument("--register", action="store_true",
                        help="Select this build for subsequent HOME packages")
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    for path in args.base_work.iterdir():
        if path.is_file() and path.suffix in (".png", ".bin", ".json", ".gltf"):
            (output / path.name).write_bytes(path.read_bytes())
    schedule = prepare_artwork(args.base_work, output)
    namespace, cg, model = build_native_graph(args.base_converter, output, args.pycgfx_root)
    animation, members = add_word_animation(cg, model)
    payload = namespace["pc"].write(cg)
    assert len(payload) < 512 * 1024
    (output / "banner.cgfx").write_bytes(payload)
    audio_config = json.loads(args.audio_config.read_text())
    cwav = ROOT / audio_config["cwav"]
    assert digest(cwav) == audio_config["cwavSHA256"]
    subprocess.run([str(args.bannertool), "makebanner", "-ci", str(output / "banner.cgfx"),
                    "-ca", str(cwav), "-o", str(output / "banner.bnr")], check=True)
    receipt = dict(sequence=schedule["sequence"], holdTicks=HOLD_TICKS,
                   letterTicks=LETTER_TICKS, periodTicks=PERIOD, cgfxBytes=len(payload),
                   bannerBytes=(output / "banner.bnr").stat().st_size,
                   cgfxSHA256=digest(output / "banner.cgfx"), bannerSHA256=digest(output / "banner.bnr"),
                   audioSHA256=digest(cwav), modelBones=model.skeleton.bones.len(),
                   glyphMaterialCount=LETTER_COUNT, logoTextureBytes=65536,
                   skeletalAnimationOffset=namespace["anim"].offset,
                   skeletalMembers={name: namespace["anim"].member_animations_data[name].offset
                                    for name in namespace["anim"].member_animations_data},
                   materialAnimationOffset=animation.offset,
                   logoPrimitives=[dict(
                       streamOffset=model.shapes.data.contents[mesh.shape_index].vertex_attributes.data.contents[0].offset,
                       indexOffset=model.shapes.data.contents[mesh.shape_index].primitive_sets.data.contents[0].primitives.data.contents[0].index_streams.data.contents[0].offset)
                       for mesh in model.meshes.data.contents if mesh.mesh_node_name == "name"],
                   materialMembers={name: dict(offset=element.offset, groupOffset=member.offset,
                                               keys=keys, materialOffset=model.materials[name].offset)
                                    for name, (element, member, keys) in members.items()},
                   nativeSources=["https://github.com/gdkchan/SPICA/blob/master/SPICA/Formats/Common/TextureTransform.cs",
                                  "https://github.com/gdkchan/SPICA/blob/master/SPICA/Formats/CtrGfx/Model/Material/GfxTextureCoord.cs"],
                   baseConverterSHA256=digest(args.base_converter), hardwareTested=False)
    (output / "build-receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
    if args.register:
        manifest = dict(schema=1, banner=str((output / "banner.bnr").relative_to(ROOT)),
                        bannerSHA256=receipt["bannerSHA256"],
                        producer="tools/release/build_rd_banner.py", sequence=list(SEQUENCE),
                        states=list(STATES), holdTicks=HOLD_TICKS, letterTicks=LETTER_TICKS,
                        periodTicks=PERIOD, audioConfig=str(args.audio_config.resolve().relative_to(ROOT)),
                        hardwareTested=False)
        (ROOT / "project/rd-home-banner.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(json.dumps({key: receipt[key] for key in ("cgfxBytes", "bannerBytes", "bannerSHA256")}), flush=True)


if __name__ == "__main__":
    main()
