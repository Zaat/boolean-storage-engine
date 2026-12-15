"""Restore exact full-run text evidence and live plan into a fresh directory."""
from pathlib import Path
import base64, gzip, hashlib, json, sys
root=Path(__file__).resolve().parent
e=root/'evidence'
out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=False)
raw=gzip.decompress(base64.b64decode(''.join(p.read_text().strip() for p in sorted(e.glob('full-run-*.b64'))),validate=True))
assert hashlib.sha256(raw).hexdigest()==json.loads((e/'phase-timings.json').read_text())['raw_evidence_json_sha256']
d=json.loads(raw); hashes=json.loads((e/'file-sha256.json').read_text());assert set(d)==set(hashes)
for name,value in d.items():
    assert Path(name).name==name and hashlib.sha256(value.encode()).hexdigest()==hashes[name]
    (out/name).write_bytes(value.encode())
plan=gzip.decompress(base64.b64decode((e/'live-plan.json.gz.b64').read_text().strip(),validate=True))
assert hashlib.sha256(plan).hexdigest()==json.loads(d['plan.json'])['source_sha']
(out/'live-plan.json').write_bytes(plan)
print(f'Verified {len(d)} exact full-run files and live placement plan')
