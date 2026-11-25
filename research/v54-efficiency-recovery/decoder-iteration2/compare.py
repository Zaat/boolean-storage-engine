import pathlib,json,shutil
from bench54 import trial
root=pathlib.Path(__file__).resolve().parent
runs=[]
for seed,order in [(0,['base','old','new','e8']),(15111065706836454659,['e8','new','old','base'])]:
 for name in order:
  mode={'base':3,'old':5,'new':5,'e8':4}[name];exe=root/('new' if name=='e8' else name)
  r=trial(mode,seed,384,3,str(exe));r['name']=name
  dest=f'{name}-{seed}.log';shutil.move(root/r['log'],root/dest);r['log']=dest;runs.append(r)
  (root/'comparison.json').write_text(json.dumps(runs,indent=2)+'\n')
