"""Simulated ENOSPC during metadata publication. Never exhaust host storage.
Real physical backing; injected partial temp writes before rename, not power loss.
"""
import errno,os,pathlib,tempfile,sys
from unittest.mock import patch
import inversion54 as inv
import reserve54 as reserve
from test_inversion54 import setup,verify,complement,PLANNER,WORKER
from auto54 import Store
from session54 import atomic as actual_atomic

for parent in ('/mnt/data','/dev/shm'):
 for prefix in ('redo','cursor','final-plan','directory','done'):
  with tempfile.TemporaryDirectory(prefix='meta55-',dir=parent) as d:
   r=pathlib.Path(d);_,before,_,_=setup(r,7,3);reserve.provision(r)
   original=[(r/p).read_bytes() for p in ('base','arena','directory')]
   with inv.Inversion(r,PLANNER,WORKER,64,reserved=True) as x:x.start()
   calls=[]
   def failing(path,data,wanted='',prefix_arg=''):
    if prefix_arg==prefix and not calls:
     calls.append(prefix_arg)
     temp=path.with_name(path.name+'.tmp');temp.write_bytes(data[:max(1,len(data)//2)])
     raise OSError(errno.ENOSPC,'injected partial metadata temp write')
    return actual_atomic(path,data,wanted,prefix_arg)
   try:
    with patch.object(inv,'atomic',failing),patch.object(reserve,'atomic',failing):
     with inv.Inversion(r,PLANNER,WORKER,64,reserved=True) as x:x.run()
    raise AssertionError('did not inject')
   except OSError as ex:assert ex.errno==errno.ENOSPC and calls==[prefix]
   if prefix=='redo':assert original==[(r/p).read_bytes() for p in ('base','arena','directory')] and not (r/'inversion-redo').exists()
   if prefix=='cursor':assert (r/'inversion-redo').exists()
   try:Store(r,WORKER);raise AssertionError('barrier bypass')
   except ValueError as e:assert 'inversion pending' in str(e)
   with inv.Inversion(r,PLANNER,WORKER,64,reserved=True) as x:assert x.run();assert not x.run()
   verify(r,complement(before));print(parent,prefix,'injected partial metadata ENOSPC, barrier retained, exact recovery PASS',flush=True)
