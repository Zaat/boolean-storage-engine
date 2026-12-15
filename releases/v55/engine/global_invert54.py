"""Cooperative global physical inversion. One active planner; durable barriers.
Process-death recovery only. Legacy tools are unsupported on adopted stores.
"""
import fcntl
import json
import os
import pathlib
import stat
import uuid
import reserve54
from tier54 import guard_fs

from global54 import GROUP_BITS, MAX_SHARDS, MAX_MANIFEST
from inversion54 import Inversion, HERE, MAX_STATE, MAX_JOURNAL, hashbytes, fileid
from relocate import identity, wrap, unwrap
from session54 import HDR, BASE_MAGIC, atomic, cut, read_bounded, syncdir

GLOBAL_MAX = 512 << 10
MARKER_MAX = 4096


class GlobalInversion:
    def __init__(self, manifest, planner=HERE/'invert54', worker=HERE/'reloc54', frames=1024):
        self.manifest = pathlib.Path(manifest).resolve(strict=True)
        self.statepath = pathlib.Path(str(self.manifest)+'.inversion')
        self.planner, self.worker, self.frames = planner, worker, frames
        self.shared = os.getenv("INV_RESERVE", "0") == "shared"
        self.reserved = self.shared or os.getenv("INV_RESERVE", "0") == "1"
        self.lock = None
        self.locks = {}
        self.roots, self.sizes = [], []
        self.chunks = self.maxjournal = self.journal_total = 0
        try:
            self.lock = os.open(str(self.manifest)+'.global-lock', os.O_RDWR|os.O_CREAT|os.O_NOFOLLOW, 0o600)
            fcntl.flock(self.lock, fcntl.LOCK_EX|fcntl.LOCK_NB)
            self.raw = read_bounded(self.manifest, MAX_MANIFEST)
            obj = json.loads(self.raw)
            if set(obj) != {'schema','shards'} or type(obj['schema']) is not int or obj['schema'] != 2:
                raise ValueError('manifest schema')
            if not isinstance(obj['shards'], list) or not 1 <= len(obj['shards']) <= MAX_SHARDS:
                raise ValueError('shard count')
            first = 0
            for item in obj['shards']:
                if set(item) != {'first','groups','root'} or type(item['first']) is not int or item['first'] != first or type(item['groups']) is not int or not 1 <= item['groups'] <= 8000 or not isinstance(item['root'],str) or not item['root']:
                    raise ValueError('shard range')
                root = (self.manifest.parent/item['root']).resolve(strict=True)
                if root in self.roots:
                    raise ValueError('duplicate root')
                self.roots.append(root)
                self.sizes.append(item['groups']*GROUP_BITS)
                first += item['groups']
            self.bits = first*GROUP_BITS
            # All locks before preflight, in stable pathname order. No worker retained.
            seen = set()
            for root in sorted(self.roots):
                fd = os.open(root/'lock', os.O_RDWR|os.O_CREAT|os.O_NOFOLLOW, 0o600)
                self.locks[root] = fd
                fcntl.flock(fd, fcntl.LOCK_EX|fcntl.LOCK_NB)
                for name in ('lock','base','arena','base.pool','directory'):
                    st = (root/name).stat(follow_symlinks=False)
                    ident = (st.st_dev,st.st_ino)
                    if not stat.S_ISREG(st.st_mode) or ident in seen:
                        raise ValueError('duplicate or invalid backing')
                    seen.add(ident)
                if fileid(fd)[:2] != identity((root/'lock').stat(follow_symlinks=False))[:2]:
                    raise ValueError('lock replaced')
            for root,bits in zip(self.roots,self.sizes):
                with (root/'base').open('rb') as f:
                    magic,n,block,count = HDR.unpack(f.read(HDR.size))
                if magic not in BASE_MAGIC or n != bits or block != 4096 or count != n//32768:
                    raise ValueError('base geometry')
        except BaseException:
            self.close()
            raise

    def close(self):
        for fd in self.locks.values():
            os.close(fd)
        self.locks.clear()
        if self.lock is not None:
            os.close(self.lock)
            self.lock = None

    def __enter__(self): return self
    def __exit__(self,*args): self.close()

    def reserve_root(self,i):
        root=self.roots[i]
        if not self.shared:return root
        return next(r for r in self.roots if r.stat().st_dev==root.stat().st_dev)

    def cleanup_order(self):
        # Shared anchors remain barred until all dependent receipts are retired.
        return sorted(range(len(self.roots)),key=lambda i:self.roots[i]==self.reserve_root(i))

    def local(self,i,op=None):
        root=self.roots[i]
        return Inversion(root,self.planner,self.worker,self.frames,held_lock=self.locks[root],global_op=op,reserved=self.reserved,reserve_root=self.reserve_root(i))

    def snapshot_identity(self,i):
        root=self.roots[i]
        out={'root':str(root),'bits':self.sizes[i],
                'base':identity((root/'base').stat(follow_symlinks=False)),
                'arena':identity((root/'arena').stat(follow_symlinks=False)),
                'directory':hashbytes(read_bounded(root/'directory',MAX_STATE))}
        if self.reserved:out['reserve']=reserve54.slot_id(self.reserve_root(i))
        return out

    def marker(self,s,i):
        return {'v':1,'op':s['op'],'manifest':s['manifest'],'shard':i}

    def check_marker(self,s,i):
        p=self.roots[i]/'global-inversion'
        if unwrap(read_bounded(p,MARKER_MAX))!=self.marker(s,i):
            raise ValueError('global barrier mismatch')

    def save(self,s,wanted='',prefix='global-cursor'):
        raw=wrap(s)
        if len(raw)>GLOBAL_MAX: raise ValueError('global state bound')
        atomic(self.statepath,raw,wanted,prefix)

    def state(self, *, verify_backing=True):
        s=unwrap(read_bounded(self.statepath,GLOBAL_MAX))
        if (set(s) not in ({'v','op','manifest','phase','cursor','shards'}, {'v','op','manifest','phase','cursor','shards','reserved'}, {'v','op','manifest','phase','cursor','shards','reserved','shared'}) or s['v']!=1 or
                not isinstance(s['op'],str) or len(s['op'])!=32 or s['manifest']!=hashbytes(self.raw) or
                read_bounded(self.manifest,MAX_MANIFEST)!=self.raw or
                s['phase'] not in ('preflight','barriers','invert','complete') or type(s['cursor']) is not int or
                not 0<=s['cursor']<=len(self.roots) or len(s['shards'])!=len(self.roots) or
                (s['phase']=='complete' and s['cursor']!=len(self.roots)) or
                (s['phase']=='barriers' and s['cursor']!=0)):
            raise ValueError('global state')
        self.reserved=s.get('reserved',False)
        self.shared=s.get('shared',False)
        if type(self.reserved) is not bool or type(self.shared) is not bool or (self.shared and not self.reserved):raise ValueError('reservation policy')
        for i,x in enumerate(s['shards']):
            if set(x)!=({'root','bits','base','arena','directory','reserve'} if self.reserved else {'root','bits','base','arena','directory'}) or x['root']!=str(self.roots[i]) or x['bits']!=self.sizes[i]:
                raise ValueError('global shard identity')
            if verify_backing and self.reserved and not (s['phase']=='complete' and not (self.roots[i]/'global-inversion').exists()) and reserve54.slot_id(self.reserve_root(i))!=x['reserve']:raise ValueError('global reservation identity')
            if not verify_backing:continue
            for name in ('base','arena'):
                actual=identity((self.roots[i]/name).stat(follow_symlinks=False))
                # Completed cleanup can permit ordinary mutation on that shard.
                width=2 if s['phase']=='complete' and not (self.roots[i]/'global-inversion').exists() else 3
                if actual[:width]!=x[name][:width]: raise ValueError('backing replaced')
        return s

    def preflight_space(self):
        # Conservative admission estimate only, NOT a dedicated reservation.
        # Retained receipts accumulate per shard; charge them to their tier.
        tiers={}
        for root in self.roots:
            dev=root.stat().st_dev
            tiers.setdefault(dev,[root,0])[1]+=MAX_STATE+MARKER_MAX
        dev=self.manifest.parent.stat().st_dev
        tiers.setdefault(dev,[self.manifest.parent,0])[1]+=2*GLOBAL_MAX
        for root,extra in tiers.values():
            guard_fs(root,3*MAX_JOURNAL+2*MAX_STATE+extra,'global inversion filesystem headroom')
        cg=pathlib.Path('/sys/fs/cgroup')
        lim=(cg/'memory.max').read_text().strip()
        if lim!='max' and int(lim)-int((cg/'memory.current').read_text()) < (512<<20)+8*MAX_JOURNAL+sum(v[1] for v in tiers.values())+2*MAX_STATE:
            raise RuntimeError('global inversion memory headroom')

    def start(self,wanted=''):
        if self.statepath.exists(): raise ValueError('global inversion already pending')
        # Validate capacity/codec geometry on every shard before publishing intent.
        self.preflight_space()
        shards=[]
        for i,root in enumerate(self.roots):
            if any((root/n).exists() for n in ('global-inversion','inversion','inversion-redo','redo')):
                raise ValueError('recover existing operation before global inversion')
            with self.local(i) as x:
                checked=x.prepare()
            ident=self.snapshot_identity(i)
            if any(ident[k]!=checked[k] for k in ('base','arena','directory')) or ident.get('reserve')!=checked.get('reserve'):
                raise ValueError('preflight identity changed before intent')
            shards.append(ident)
        if read_bounded(self.manifest,MAX_MANIFEST)!=self.raw: raise ValueError('manifest changed')
        self.save({'v':1,'op':uuid.uuid4().hex,'manifest':hashbytes(self.raw),'phase':'barriers','cursor':0,'shards':shards,'reserved':self.reserved,'shared':self.shared},wanted,'global-intent')

    def start_staged(self,wanted=''):
        """Publish read-only preflight intent; no Boolean bytes are changed.
        Unlike start(), this is explicitly resumable. Global API is blocked;
        ordinary direct shard access is allowed until barriers are installed,
        but any changed snapshot invalidates the entire preflight.
        """
        if self.statepath.exists():raise ValueError('global inversion already pending')
        self.preflight_space();shards=[]
        for i,root in enumerate(self.roots):
            if any((root/n).exists() for n in ('global-inversion','inversion','inversion-redo','redo')):
                raise ValueError('recover existing operation before staged preflight')
            shards.append(self.snapshot_identity(i))
        if read_bounded(self.manifest,MAX_MANIFEST)!=self.raw:raise ValueError('manifest changed')
        self.save({'v':1,'op':uuid.uuid4().hex,'manifest':hashbytes(self.raw),'phase':'preflight','cursor':0,'shards':shards,'reserved':self.reserved,'shared':self.shared},wanted,'preflight-intent')

    def preflight_step(self,max_shards=1,wanted=''):
        """Validate at most max_shards whole shards, advancing only on success.
        All prior identity evidence is rechecked under the complete lock set.
        Pending physical inversion is not started by this method.
        """
        if type(max_shards)!=int or max_shards<1:raise ValueError('preflight budget')
        s=self.state()
        if s['phase']=='barriers':return True
        if s['phase']!='preflight':raise ValueError('not a staged preflight')
        self.preflight_space()
        for i,root in enumerate(self.roots):
            if self.snapshot_identity(i)!=s['shards'][i] or any((root/n).exists() for n in ('global-inversion','inversion','inversion-redo','redo')):
                raise ValueError('staged preflight identity changed')
        for i in range(s['cursor'],min(len(self.roots),s['cursor']+max_shards)):
            with self.local(i) as x:checked=x.prepare()
            ident=self.snapshot_identity(i)
            if ident!=s['shards'][i] or any(ident[k]!=checked[k] for k in ('base','arena','directory')) or ident.get('reserve')!=checked.get('reserve'):
                raise ValueError('staged preflight identity changed during scan')
            s=dict(s,cursor=i+1);self.save(s,wanted,'preflight-cursor');cut(f'preflight-shard-{i}',wanted)
        if s['cursor']==len(self.roots):
            self.save(dict(s,phase='barriers',cursor=0),wanted,'preflight-complete');return True
        return False

    def cancel_preflight(self):
        """Discard only read-only intent, even if direct shard access changed
        its identity. Never discard physical recovery state or local redo.
        """
        s=self.state(verify_backing=False)
        if s['phase']!='preflight' or any((r/n).exists() for r in self.roots for n in ('global-inversion','inversion','inversion-redo','redo')):
            raise ValueError('cannot cancel physical operation')
        self.statepath.unlink();syncdir(self.manifest.parent)

    def run(self,wanted='',max_chunks=None):
        if max_chunks is not None and (type(max_chunks)!=int or max_chunks<1):raise ValueError('chunk budget')
        if not self.statepath.exists(): return False
        initial_chunks=self.chunks
        s=self.state()
        if s['phase']=='preflight':raise ValueError('finish staged preflight first')
        if s['phase']=='barriers':
            # An unmarked shard may have changed after an interrupted barrier install.
            # Fail closed before any physical inversion, rather than silently adopt it.
            for i,root in enumerate(self.roots):
                if self.snapshot_identity(i)!=s['shards'][i] or any((root/n).exists() for n in ('inversion','inversion-redo','redo')):
                    raise ValueError('shard changed during barrier installation')
                p=root/'global-inversion'
                if p.exists(): self.check_marker(s,i)
                else: atomic(p,wrap(self.marker(s,i)),wanted,'barrier')
                cut(f'barrier-{i}',wanted)
            s=dict(s,phase='invert');self.save(s,wanted,'barriers-ready')
        if s['phase']=='invert':
            for i in range(len(self.roots)):self.check_marker(s,i)
            for i in range(s['cursor']):
                with self.local(i,s['op']) as x:
                    if not x.statepath.exists() or x.state()['op']!=s['op'] or x.state()['phase']!='done':
                        raise ValueError('missing completed shard receipt')
                    x.run(retain_done=True)
            for i in range(s['cursor'],len(self.roots)):
                with self.local(i,s['op']) as x:
                    localcut=wanted.split(':',2)[2] if wanted.startswith(f'local:{i}:') else ''
                    if not x.statepath.exists():
                        if self.snapshot_identity(i)!=s['shards'][i]: raise ValueError('unstarted shard changed')
                        atomic(x.statepath,wrap(x.prepare(s['op'],verified=s['shards'][i])),localcut,'intent')
                    elif x.state()['op']!=s['op']: raise ValueError('foreign shard operation')
                    budget=None if max_chunks is None else max_chunks-(self.chunks-initial_chunks)
                    if budget is not None and budget<=0:return False
                    complete=x.run(localcut,max_chunks=budget,retain_done=True)
                    self.chunks+=x.chunks;self.maxjournal=max(self.maxjournal,x.maxjournal);self.journal_total+=x.journal_total
                    if not complete:
                        if max_chunks is None:raise ValueError('missing shard intent')
                        return False
                cut(f'shard-done-{i}',wanted)
                s=dict(s,cursor=i+1);self.save(s,wanted,'global-cursor')
                cut(f'shard-committed-{i}',wanted)
                if max_chunks is not None and self.chunks-initial_chunks>=max_chunks:return False
            s=dict(s,phase='complete');self.save(s,wanted,'global-complete')
        # All physical values complete before any barrier is cleared. The global
        # API still rejects while cleanup is pending. Direct access to a cleaned
        # shard may resume; do not touch it again on cleanup replay.
        for i in self.cleanup_order():
            root=self.roots[i]
            p=root/'global-inversion'
            if not p.exists():continue
            self.check_marker(s,i)
            receipt=root/'inversion'
            if receipt.exists():
                with self.local(i,s['op']) as x:
                    if x.state()['op']!=s['op'] or x.state()['phase']!='done' or x.redo.exists():raise ValueError('invalid completion receipt')
                    x.run(retain_done=True)
                receipt.unlink();syncdir(root)
            cut(f'receipt-removed-{i}',wanted)
            p.unlink();syncdir(root);cut(f'barrier-removed-{i}',wanted)
        self.statepath.unlink();cut('global-finish',wanted);syncdir(self.manifest.parent)
        return True
