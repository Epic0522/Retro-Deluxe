"""Supplement MK7's authored WaterDive plane where a roof hides its surface.

The Wii ports retain the corresponding marker Y and original route positions.
Only the checked tunnel spans (including their existing surface overlap) are
covered. No visual surface, road or object collision is modified.
"""
from hashlib import sha256
import struct

TUNNELS = {
    # MK7 Gctr_UnderGround GOBJ 96 (0x141), scale from the original route.
    'rd_dx_112_0': ('62f1f31b0e083fb7b801cbca39d9c23eac6151bf3dacc1ca2e21c5affec47164', 48, 60, 8164.9560546875),
    'rd_dx_112_1': ('fcf045090b089a55e40bfaf5e1dc2bf2be79544f429ed15ce5857a684060c5a0', 48, 60, 8164.9560546875),
    # MK7 Gctr_WarioShip GOBJ 100 (0x141): four route points inside the covered hull.
    'rd_dx_113_1': ('d54efbfce52202a4dde8533a3866b1fced747835f418034ca06185a6b760e140', 16, 20, 18999.9609375),
}


def tunnel_triangles(content, kmp_path):
    digest, start, end, height = TUNNELS[content]
    raw = kmp_path.read_bytes()
    if sha256(raw).hexdigest() != digest:
        raise ValueError(f'WaterDive checkpoint source changed: {content}')
    header_size = struct.unpack_from('>H', raw, 10)[0]
    sections = {raw[header_size+offset:header_size+offset+4]: header_size+offset
                for offset, in struct.iter_unpack('>I', raw[16:header_size])}

    marker_start = sections[b'GOBJ']
    size = struct.unpack_from('>H', raw, marker_start+4)[0]
    markers = [struct.unpack_from('>f', raw, entry+8)[0]
               for i in range(size) if (struct.unpack_from('>H', raw, (entry := marker_start+8+i*60))[0] & 0x3ff) == 7]
    if markers != [height]:
        raise ValueError(f'WaterDive height differs from the source marker: {content}')

    checkpoints = sections[b'CKPT']
    path = []
    for i in range(start, end+1):
        left_x, left_z, right_x, right_z, _, _, prev, following = struct.unpack_from(
            '>4f4B', raw, checkpoints+8+i*20)
        if prev+1 != i or (i != end and following != i+1):
            raise ValueError(f'WaterDive path is no longer continuous: {content}')
        path.append(([left_x,height,left_z], [right_x,height,right_z]))

    triangles = []
    for (left, right), (next_left, next_right) in zip(path, path[1:]):
        triangles.extend([left+right+next_left, right+next_right+next_left])
    return triangles
