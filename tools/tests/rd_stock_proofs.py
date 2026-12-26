"""Verify real stock proof and reject mismatched provenance links."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from audit_rd_compatibility import load_stock_proofs, proven_stock_folder, file_sha
from cook_retro_deluxe import entries

proofs = load_stock_proofs()
entries_by_key = {e['key']: e for e in entries()}
key = ('dx:88:0', 'obj08_itembox__itembox_000')
entry = entries_by_key[key[0]]
assert proven_stock_folder(entry, key[1], proofs)
for field, value in [('resource', 'wrong.brres'), ('model', 'wrong'), ('archive_sha256', '0'*64),
                     ('brres_sha256', '0'*64), ('listing_sha256', '0'*64),
                     ('model_json_sha256', '0'*64), ('asset_key', 'wrong')]:
    row = dict(proofs[key]); row[field] = value
    assert proven_stock_folder(entry, key[1], {key: row}) is None, field
assert proven_stock_folder(dict(entry, content='wrong'), key[1], proofs) is None
import tempfile
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory) / 'mutable-proof'
    path.write_bytes(b'old')
    original = file_sha(path)
    path.write_bytes(b'new')
    assert file_sha(path) != original
import hashlib
import json
from unittest.mock import patch
import audit_rd_compatibility as audit
with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    base = root / 'build/dx-feedback-11'
    parent = base / 'provenance-phase8/proof-index.json'
    overlay = base / 'provenance-phase13/stock-proof-index.json'
    manifest = root / 'project/wii-stock-assets.json'
    snapshot = parent.parent / 'export_brres.snapshot.mjs'
    for path in [parent, overlay, manifest]:
        path.parent.mkdir(parents=True, exist_ok=True)
    manifest.write_text('fixture manifest')
    snapshot.write_text('fixture exporter')
    sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
    original = dict(proofs[key])
    parent.write_text(json.dumps(dict(version=1, manifest_sha256=sha(manifest),
                                     exporter_sha256=sha(snapshot), proofs=[original])))
    updated = dict(original, listing_sha256='1'*64, receipt_sha256='2'*64)
    with patch.object(audit, 'ROOT', root):
        overlay.write_text(json.dumps(dict(parent_sha256=sha(parent), proofs=[updated])))
        assert audit.load_stock_proofs()[key] == updated
        for field in ['resource', 'archive_sha256', 'brres_sha256', 'model_json_sha256', 'folder']:
            wrong = dict(updated, **{field: 'changed'})
            overlay.write_text(json.dumps(dict(parent_sha256=sha(parent), proofs=[wrong])))
            assert audit.load_stock_proofs()[key] == original, field
        overlay.write_text(json.dumps(dict(parent_sha256='0'*64, proofs=[updated])))
        assert audit.load_stock_proofs()[key] == original
print('PASS valid stock proof, provenance mismatch and changed-file hash rejection')
print('PASS receipt/list overlay preserves every source pin and its parent hash')
