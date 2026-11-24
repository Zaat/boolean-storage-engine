#!/usr/bin/env python3
from pathlib import Path
import re, subprocess, argparse
parser = argparse.ArgumentParser(description="Compare maintained C source with an archived pre-format snapshot")
parser.add_argument("original", type=Path)
parser.add_argument("maintained", type=Path)
args = parser.parse_args()
old, new = args.original.resolve(), args.maintained.resolve()
# C translation-phase line splicing, then tokenize comments, literals, identifiers, operators.
pat=re.compile(r'//[^\n]*|/\*.*?\*/|(?:u8|L|u|U)?"(?:\\.|[^"\\])*"|(?:L|u|U)?\'(?:\\.|[^\'\\])*\'|[A-Za-z_]\w*|(?:\d|\.\d)[A-Za-z_0-9.]*|<<=|>>=|\.\.\.|->|\+\+|--|<<|>>|<=|>=|==|!=|&&|\|\||\*=|/=|%=|\+=|-=|&=|\^=|\|=|##|[^\s]',re.S)
def tokens(s): return [t for t in pat.findall(s.replace('\\\n','')) if not t.startswith(('//','/*'))]
# GCC assert expands the original expression spelling and source line. Normalize only these diagnostic arguments.
assert_diag=re.compile(r'__assert_fail\s*\(\s*"(?:\\.|[^"\\])*"\s*,\s*"(?:\\.|[^"\\])*"\s*,\s*\d+\s*,')
for p in sorted(new.glob('*.[ch]')):
 assert tokens((old/p.name).read_text())==tokens(p.read_text()), p.name
 print(f'{p.name}: source tokens identical (ignoring comments and line splices)')
for name in ['v32_hybrid.c','v32_write_test.c','v31_format_test.c','v30_init_test.c','v25_codec_test.c','v27_arena_test.c','v28_budget_test.c','v29_write_test.c','v31_entropy_test.c']:
 for shift in (14,15):
  args=['gcc','-E','-P','-march=native','-fopenmp',f'-DBLOCK_SHIFT={shift}',name]
  a=subprocess.check_output(args,cwd=old,text=True); b=subprocess.check_output(args,cwd=new,text=True)
  a=assert_diag.sub('__assert_fail("assertion", "source", 0,',a); b=assert_diag.sub('__assert_fail("assertion", "source", 0,',b)
  assert tokens(a)==tokens(b),f'{name} {shift}'
  print(f'{name} BLOCK_SHIFT={shift}: preprocessed tokens identical (excluding assert diagnostic spelling/line)')
print('Source token and selected preprocessed configuration checks passed')
