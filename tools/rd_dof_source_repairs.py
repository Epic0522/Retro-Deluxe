"""Explicit missing-BTI source repairs; never edits original course assets.

The original loader has no authored fallback for these five missing bindings.
Use the existing shared authored IA8 texture, retaining each original PDOF.
This is a source repair, not a claim about the original undefined texture.
"""
import hashlib
from cook_retro_deluxe import ROOT

REPAIR_TEXTURE = 'assets/courses/rd_dx_23_2/posteffect/posteffect.bti'
REPAIR_TEXTURE_SHA256 = 'f1d261b7af79574059ae52adebd419edf962092aa3aeb6037fb574544fbc3a7b'
_COMMON_PDOF = '5427671f90e69a4300983e5b42a8be37df64d21ffb6f17469ebd99e370429756'
SOURCE_REPAIRS = {
    'dx:40:0': _COMMON_PDOF,
    'dx:121:0': _COMMON_PDOF,
    'dx:125:1': _COMMON_PDOF,
    'dx:133:0': 'edbfe0bda3b8e220dc99af9177728c9e80c6949d59841156d9493eebfd263457',
    'bt:3:0': _COMMON_PDOF,
}

def texture_source(key, folder):
    original = folder/'posteffect.bti'
    if original.is_file() or key not in SOURCE_REPAIRS:
        return original, False
    assert hashlib.sha256((folder/'posteffect.bdof').read_bytes()).hexdigest() == SOURCE_REPAIRS[key], key
    repaired = ROOT/REPAIR_TEXTURE
    assert hashlib.sha256(repaired.read_bytes()).hexdigest() == REPAIR_TEXTURE_SHA256
    return repaired, True
