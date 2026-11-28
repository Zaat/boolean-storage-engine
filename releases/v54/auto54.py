"""Experimental packed session pressure manager. Single cooperative owner.
Maintenance before a user flip changes representation only, never logical bits.
A failed admission may leave completed maintenance commits, not partial flips.
"""
from collections import Counter
import itertools
from packed54 import Store as Packed, MAX_FRAMES
from session54 import CAP, BATCH

class PoolFull(ValueError):
    pass

class Store(Packed):
    def __init__(self, root, worker, limit=None, mode=4, high=12000, low=8000, rounds=8):
        if (type(high)!=int or type(low)!=int or not 0<=low<high<=CAP or
                type(rounds)!=int or not 1<=rounds<=32):
            raise ValueError('pressure policy')
        self.high,self.low,self.rounds=high,low,rounds
        self.maintenance_commits=0
        super().__init__(root,worker,limit,mode)

    def projected(self, words):
        return len(self.pool)+sum(w not in self.pool for w in words)

    def service(self, words=(), wanted='', target=None):
        """Bounded dense-first selection; do not revisit blocked sparse frames.
        First try the economical policy; force only under pressure if needed.
        Return measured commits, not a promise that capacity is available.
        """
        words=set(words)
        target=self.low if target is None else target
        if type(target)!=int or not 0<=target<=CAP: raise ValueError('target')
        result={'rounds':0,'removed':0,'forced':0,'commits':0}
        for force in (False,True):
            seen=set()
            budget=self.rounds if force else max(0,self.rounds//2)
            while self.projected(words)>target and result['rounds']<budget:
                counts=Counter(w//512 for w in self.pool)
                candidates=sorted((i for i in counts if i not in seen), key=lambda i:(-counts[i],i))[:MAX_FRAMES]
                if not candidates: break
                seen.update(candidates)
                r=super().compact(wanted,force=force,frames=candidates)
                result['rounds']+=1
                result['forced']+=int(force)
                result['removed']+=r['removed']
                if r['removed']:
                    self.maintenance_commits+=1
                    result['commits']+=1
        result['projected']=self.projected(words)
        return result

    def flip(self, addresses, wanted='', maintenance_cut=''):
        a=list(itertools.islice(addresses,BATCH+1))
        if not 0<len(a)<=BATCH or any(type(b)!=int or not 0<=b<self.bits for b in a):
            raise ValueError('addresses')
        words={b//64 for b in a}
        info={'rounds':0,'removed':0,'forced':0,'commits':0,'projected':self.projected(words)}
        if info['projected']>self.high:
            info=self.service(words,maintenance_cut)
        if self.projected(words)>CAP:
            raise PoolFull('bounded pool/arena pressure; new flip batch not committed')
        super().flip(a,wanted)
        return info
