"""Restore connector-exported JSONL text blobs to a NEW directory; no network.
Input records: path, sha (Git blob SHA-1), part (zero-based), total, content.
Only UTF-8 text supported. Verify every blob before writing any output.
"""
import argparse,hashlib,json,pathlib,re

def restore(paths,dest):
    blobs={}
    for path in paths:
        for line in path.read_text().splitlines():
            if not line.strip():continue
            r=json.loads(line);name=r['path'];sha=r['sha'];part=r['part'];total=r['total'];content=r['content']
            rel=pathlib.PurePosixPath(name)
            if rel.is_absolute() or not rel.parts or '..' in rel.parts or str(rel)!=name or '\\' in name:raise ValueError('unsafe path')
            if not re.fullmatch(r'[0-9a-f]{40}',sha) or type(part)!=int or type(total)!=int or not 0<=part<total<=10000 or not isinstance(content,str):raise ValueError('invalid record')
            a=blobs.setdefault(name,(sha,total,{}))
            if a[:2]!=(sha,total) or part in a[2]:raise ValueError('inconsistent/duplicate part')
            a[2][part]=content
    if not blobs:raise ValueError('empty transfer')
    verified={}
    for name,(sha,total,parts) in blobs.items():
        if len(parts)!=total:raise ValueError('missing part: '+name)
        b=''.join(parts[i] for i in range(total)).encode('utf-8');actual=hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
        if actual!=sha:raise ValueError('blob mismatch: '+name)
        verified[name]=b
    dest.mkdir(parents=False,exist_ok=False)
    for name,b in verified.items():
        p=dest/name;p.parent.mkdir(parents=True,exist_ok=True)
        with p.open('xb') as f:f.write(b)
    print(f'PASS {len(verified)} verified Git text blobs, {sum(map(len,verified.values()))} bytes')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('destination',type=pathlib.Path);p.add_argument('chunks',type=pathlib.Path,nargs='+');a=p.parse_args();restore(a.chunks,a.destination)
