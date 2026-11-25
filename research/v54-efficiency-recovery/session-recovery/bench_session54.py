"""Matched session lifecycle timing, not cold-storage I/O benchmark."""
import os, pathlib, random, subprocess, tempfile, time
from session54 import Session
from test_session54 import ENGINE,WORKER

def run():
    with tempfile.TemporaryDirectory(dir='/mnt/data') as d:
        for seed,order in [(0,('reopen','reuse')),(15111065706836454659,('reuse','reopen'))]:
            base=pathlib.Path(d)/f'base-{seed}'
            subprocess.run([ENGINE,'init','0','384','384','3',str(seed),'4',str(base)],check=True,stdout=subprocess.DEVNULL,env=dict(os.environ,V49_WORKERS='2'))
            bits=384*4194304; rng=random.Random(42); addresses=[rng.randrange(bits) for _ in range(128)];results={}
            for mode in order:
                start=time.perf_counter()
                if mode=='reuse':
                    with Session(base,WORKER) as s: values=[s.read(b) for b in addresses]
                else:
                    values=[]
                    for b in addresses:
                        with Session(base,WORKER) as s:values.append(s.read(b))
                dt=time.perf_counter()-start;results[mode]=values
                print(f'seed={seed} mode={mode} bits={bits} queries={len(addresses)} elapsed={dt:.6f}',flush=True)
            assert results['reuse']==results['reopen']
            base.unlink();pathlib.Path(str(base)+'.pool').unlink()
        print('Both 128-query value arrays match; session lifecycle only, no cold-cache claim.',flush=True)
if __name__=='__main__':run()
