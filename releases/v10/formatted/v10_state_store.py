"""Experimental persistent state index. SQLite provides transactionality, not V9's allocator.
Each page stores exactly 65536 flags in sparse, zlib, or raw representation.
Benchmark uses clustered and scattered synthetic IDs; compares indexed SQL rows.
"""
import sqlite3, random, time, os, tempfile, zlib, struct, json, sys
from collections import defaultdict, Counter
U=1<<36; P=1<<16; B=P//8

def encode(ids,fast=False):
    ids=sorted(set(ids));
    if fast and len(ids)<=16: return b'S'+struct.pack('<'+'H'*len(ids),*ids)
    raw=bytearray(B)
    for i in ids: raw[i>>3]|=1<<(i&7)
    sparse=b'S'+struct.pack('<'+'H'*len(ids),*ids)
    comp=b'Z'+zlib.compress(raw,1)
    return min((sparse,comp,b'R'+raw),key=len)
def bits(blob):
    if blob[0]==90: return int.from_bytes(zlib.decompress(blob[1:]),'little')
    if blob[0]==82: return int.from_bytes(blob[1:],'little')
    raw=bytearray(B)
    for (i,) in struct.iter_unpack('<H',blob[1:]): raw[i>>3]|=1<<(i&7)
    return int.from_bytes(raw,'little')
def decode(blob):
    if blob[0]==83: return [x[0] for x in struct.iter_unpack('<H',blob[1:])]
    a=bits(blob); out=[]
    while a:
        b=a&-a;out.append(b.bit_length()-1);a^=b
    return out

def groups(ids):
    d=defaultdict(list)
    for x in ids: d[x>>16].append(x&65535)
    return d

def run(kind,n,root):
    rng=random.Random(42); hot=rng.sample(range(U//P),512)
    def sample():
        if kind=='clustered': return {rng.choice(hot)*P+rng.randrange(P) for _ in range(n)}
        if kind=='mixed': return {rng.choice(hot)*P+rng.randrange(P) for _ in range(n//2)} | {rng.randrange(U) for _ in range(n//2)}
        return {rng.randrange(U) for _ in range(n)}
    a,b,c=sample(),sample(),sample(); b|=set(sorted(a)[:n//4]); c|=set(sorted(a)[n//8:n//4]); delta=set(sorted(a&b-c)[:n//10]); expected=a&b-c
    # Two independent persistent stores; measure each after committed writes and reopen.
    for mode in ('rows','pages','pages_fast','hybrid'):
        path=os.path.join(root,kind+'_'+mode+'.db'); conn=sqlite3.connect(path); conn.execute('PRAGMA synchronous=FULL'); conn.execute('PRAGMA journal_mode=DELETE')
        if mode in ('rows','hybrid'):conn.execute('CREATE TABLE rows(flag INTEGER,id INTEGER,PRIMARY KEY(flag,id)) WITHOUT ROWID')
        if mode!='rows':conn.execute('CREATE TABLE state(flag INTEGER,page INTEGER,data BLOB,PRIMARY KEY(flag,page)) WITHOUT ROWID')
        t=time.perf_counter(); hist=Counter()
        dense=set()
        if mode=='hybrid':
            density=Counter(x>>16 for ids in (a,b,c) for x in ids);dense={p for p,count in density.items() if count>=32};conn.execute('CREATE TABLE page_routes(page INTEGER PRIMARY KEY)');conn.executemany('INSERT INTO page_routes VALUES(?)',((p,) for p in sorted(dense)))
        for f,ids in enumerate((a,b,c)):
            if mode in ('rows','hybrid'):conn.executemany('INSERT INTO rows VALUES(?,?)',((f,x) for x in sorted(ids) if mode=='rows' or x>>16 not in dense))
            if mode!='rows':
                def entries():
                    for p,v in sorted(groups(ids).items()):
                        if mode=='hybrid' and p not in dense:continue
                        blob=encode(v,mode!='pages');hist[chr(blob[0])]+=1;yield f,p,blob
                conn.executemany('INSERT INTO state VALUES(?,?,?)',entries())
        conn.commit(); ingest=time.perf_counter()-t;conn.close();size_before=os.path.getsize(path);conn=sqlite3.connect(path)
        if mode=='hybrid':dense={p[0] for p in conn.execute('SELECT page FROM page_routes')}
        def query():
            out=set()
            if mode in ('rows','hybrid'):out={x[0] for x in conn.execute('SELECT a.id FROM rows a JOIN rows b ON b.flag=1 AND b.id=a.id LEFT JOIN rows c ON c.flag=2 AND c.id=a.id WHERE a.flag=0 AND c.id IS NULL')}
            if mode=='rows':return out
            for p,x,y,z in conn.execute('SELECT a.page,a.data,b.data,c.data FROM state a JOIN state b ON b.flag=1 AND b.page=a.page LEFT JOIN state c ON c.flag=2 AND c.page=a.page WHERE a.flag=0'):
                if mode!='pages' and x[0]==y[0]==83 and (not z or z[0]==83):
                    local=set(decode(x))&set(decode(y))
                    if z: local.difference_update(decode(z))
                    out.update((p<<16)+i for i in local);continue
                v=bits(x)&bits(y)&~(bits(z) if z else 0)
                while v:
                    bit=v&-v;out.add((p<<16)+bit.bit_length()-1);v^=bit
            return out
        times=[]
        for _ in range(3):
            t=time.perf_counter();r=query();times.append(time.perf_counter()-t);assert r==expected
        t=time.perf_counter()
        if mode in ('rows','hybrid'):conn.executemany('INSERT OR IGNORE INTO rows VALUES(2,?)',((x,) for x in sorted(delta) if mode=='rows' or x>>16 not in dense))
        if mode!='rows':
            for p,ids in groups(delta).items():
                if mode=='hybrid' and p not in dense:continue
                old=conn.execute('SELECT data FROM state WHERE flag=2 AND page=?',(p,)).fetchone(); merged=set(decode(old[0]) if old else [])|set(ids)
                conn.execute('INSERT OR REPLACE INTO state VALUES(2,?,?)',(p,encode(merged,mode!='pages')))
        conn.commit();update=time.perf_counter()-t;conn.close();conn=sqlite3.connect(path);assert query()==expected-delta;conn.close()
        print(json.dumps(dict(workload=kind,mode=mode,universe=U,flags=3,stored_memberships=sum(map(len,(a,b,c))),result_count=len(expected),updates=len(delta),ingest_s=ingest,query_median_s=sorted(times)[1],update_s=update,file_bytes=size_before,final_file_bytes=os.path.getsize(path),codec_counts=hist,errors=0)),flush=True)
        os.unlink(path)
if __name__=='__main__':
    with tempfile.TemporaryDirectory(dir='/mnt/data') as root:
        run('clustered',120000,root);run('scattered',30000,root);run('mixed',120000,root)
