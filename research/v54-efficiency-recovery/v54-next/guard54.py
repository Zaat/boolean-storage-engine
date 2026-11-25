import os,subprocess,tempfile,pathlib,sys
E=dict(os.environ,V49_WORKERS='2');exe=sys.argv[1] if len(sys.argv)>1 else '/tmp/v54-int-san';baseline=sys.argv[2] if len(sys.argv)>2 else '/tmp/v53-base';n=0
for profile in range(6):
 for mode in (4,5):
  with tempfile.TemporaryDirectory(dir='/mnt/data',prefix='v54-guard-') as w:
   p=str(pathlib.Path(w)/'store')
   for s in ('init','mutate','scan0','invert','scan1'):
    cmd=[exe,s,'0','2','2',str(profile),'0',str(mode),p];r=subprocess.run(cmd,env=E,capture_output=True,text=True,timeout=15);assert r.returncode==0,(cmd,r.stdout,r.stderr);assert 'PASS stage=' in r.stdout;n+=1
   print('profile',profile,'mode',mode,'5 sanitizer stages PASS',flush=True)
print(n,'stages PASS')
with tempfile.TemporaryDirectory(dir='/mnt/data',prefix='v54-cross-') as w:
 p=pathlib.Path(w)/'store';args=['0','2','2','3','0'];subprocess.run([exe,'init',*args,'4',str(p)],env=E,check=True,capture_output=True)
 def reject(x,mode=4):
  r=subprocess.run([x,'scan0',*args,str(mode),str(p)],env=dict(E,V52_UNMUTATED='1'),capture_output=True,text=True,timeout=15);assert r.returncode!=0 and 'FAIL' in r.stderr,(r.returncode,r.stdout,r.stderr);return r.stderr.strip()
 print('V53 rejects E8:',reject(baseline,3));print('V54 E16 rejects E8:',reject(exe,3))
 raw=p.read_bytes()
 for label,offset,value in [('reserved',39,raw[39]|128),('bad offset',32,raw[32]^1),('zero len',36,0),('bad magic',0,raw[0]^1)]:
  b=bytearray(raw);b[offset]=value
  if label=='zero len': b[37]&=0xe0
  p.write_bytes(b); print(label,reject(exe));p.write_bytes(raw)
print('6 rejection tests PASS')
