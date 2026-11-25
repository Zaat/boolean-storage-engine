#!/usr/bin/env python3
"""Read-only global-address catalog for the verified V50 RUN6 dataset.
Metadata is durable on clean close, not a crash-atomic transaction with payload.
No generator in the read path; other encoding modes are deliberately rejected.
"""
import argparse, json, pathlib, sqlite3, struct
MAGIC=0x314b4c4237345653; POOL_MAGIC=0x31504f4f50303456; MASK=(1<<64)-1
PHASES=('init','mutate','scan0','invert','scan1')
GROUP_BITS=4194304; SHARD_GROUPS=11921; N=8; TOTAL=N*SHARD_GROUPS*GROUP_BITS

def exact(f,n,off=None):
    if off is not None: f.seek(off)
    b=f.read(n)
    if len(b)!=n: raise ValueError('short read')
    return b

def header(f,bits):
    m,n,b,c=struct.unpack('<QQQQ',exact(f,32,0))
    if (m,n,b,c)!=(MAGIC,bits,4096,bits//32768): raise ValueError('bad extent header')
    return c

def pool_read(path,bits):
    with path.open('rb') as f:
        m,words,n,h=struct.unpack('<QQQQ',exact(f,32))
        if m!=POOL_MAGIC or words!=bits//64 or n>4000: raise ValueError('bad pool header')
        raw=exact(f,n*16)
        if f.read(1): raise ValueError('pool trailing bytes')
    chk=14695981039346656037
    for v in raw: chk=((chk^v)*1099511628211)&MASK
    if (chk^words^n)!=h: raise ValueError('bad pool checksum')
    entries=list(struct.iter_unpack('<QQ',raw))
    if any(w>=words or (i and entries[i-1][0]>=w) for i,(w,v) in enumerate(entries)): raise ValueError('pool order')
    return dict(entries)

def create(root,stages):
    db=root/'catalog.sqlite'; assert not db.exists(), 'refuse overwrite'
    records=[]
    for i in range(N):
        b=root/f'shard-{i}'; p=root/f'shard-{i}.pool'; bits=SHARD_GROUPS*GROUP_BITS
        logs=[json.loads((stages/f'{phase}-{i}.json').read_text()) for phase in PHASES]
        assert all(x['ok'] and x['rc']==0 and x['bits']==bits and x['before']==x['after'] for x in logs)
        with b.open('rb') as f: header(f,bits)
        pool_read(p,bits)
        allocated=b.stat().st_blocks*512+p.stat().st_blocks*512
        assert allocated==logs[-1]['base_alloc']+logs[-1]['pool_alloc']
        records.append((i,i*bits,bits,b.name,p.name,b.stat().st_size,p.stat().st_size,allocated,'verified_inverted'))
    with sqlite3.connect(db) as con:
        con.execute('PRAGMA synchronous=FULL')
        con.execute('CREATE TABLE dataset(id INTEGER PRIMARY KEY CHECK(id=1), profile TEXT, seed TEXT, total_bits INTEGER, format TEXT, state TEXT)')
        con.execute('CREATE TABLE shards(id INTEGER PRIMARY KEY, first_bit INTEGER UNIQUE, bits INTEGER, backing TEXT, pool TEXT, backing_size INTEGER, pool_size INTEGER, allocated INTEGER, state TEXT)')
        con.execute('INSERT INTO dataset VALUES(1,?,?,?,?,?)',('B2b','0',TOTAL,'V47 extent + V48 RUN6 / V40 pool','verified_inverted'))
        con.executemany('INSERT INTO shards VALUES(?,?,?,?,?,?,?,?,?)',records)
    print('catalog_created',len(records),TOTAL,sum(x[7] for x in records))

def connect(root):
    c=sqlite3.connect((root/'catalog.sqlite').as_uri()+'?mode=ro',uri=True)
    c.row_factory=sqlite3.Row
    return c

def get(root,addr):
    with connect(root) as c:
        d=c.execute('SELECT * FROM dataset WHERE id=1').fetchone()
        if not 0<=addr<d['total_bits']: raise IndexError('global bit outside store')
        s=c.execute('SELECT * FROM shards WHERE first_bit<=? ORDER BY first_bit DESC LIMIT 1',(addr,)).fetchone()
        local=addr-s['first_bit']; assert local<s['bits']
        b=root/s['backing']; p=root/s['pool']; assert b.stat().st_size==s['backing_size'] and p.stat().st_size==s['pool_size']
        with b.open('rb') as f:
            n=header(f,s['bits']); block,within=divmod(local,32768)
            off,lm,cap=struct.unpack('<QII',exact(f,16,32+block*16)); length=lm&0xffffff; mode=lm>>24
            if mode!=3 or not 5<=length<=cap<=4112 or cap%8 or off<32+n*16 or off+cap>s['backing_size']: raise ValueError('unsupported or malformed extent')
            raw=exact(f,length,off)
        replacement=pool_read(p,s['bits']).get(local//64)
        if replacement is not None: return (replacement>>(local%64))&1
        count,=struct.unpack('<I',raw[:4]); packed=int.from_bytes(raw[4:],'little')
        if not 0<count<=32768 or length!=4+(count*6+7)//8 or packed>>(count*6): raise ValueError('bad run tokens')
        pos=0; answer=None
        for i in range(count):
            t=packed&63; packed>>=6; end=pos+(t&31)+1
            if pos<=within<end: answer=t>>5
            pos=end
        if pos!=32768 or answer is None: raise ValueError('bad run length')
        return answer

def main():
    p=argparse.ArgumentParser();p.add_argument('root',type=pathlib.Path);p.add_argument('command',choices=['create','status','get']);p.add_argument('values',nargs='*');a=p.parse_args(); root=a.root.resolve()
    if a.command=='create': create(root,pathlib.Path(a.values[0]));return
    if a.command=='get':
        for v in a.values: print(v,get(root,int(v)))
    else:
        with connect(root) as c:
            print('integrity',c.execute('PRAGMA integrity_check').fetchone()[0]);print(dict(c.execute('SELECT * FROM dataset').fetchone()))
            for s in c.execute('SELECT * FROM shards ORDER BY id'): print(dict(s))
if __name__=='__main__': main()
