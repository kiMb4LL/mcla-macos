#!/usr/bin/env python3
"""Append Xenos MIN/MAX source-alpha emulation before native output scaling."""
import re
MARKER='MCLA_MINMAX_SOURCE_ALPHA_ABI=1'
def patch(text):
 if MARKER in text:return text
 pattern=r'(output\.oC([0-3]) \*= \*reinterpret_cast<device float4\*>\(g_PushConstants.SharedConstants \+ ([0-9]+)\);)'
 seen=set()
 def inject(m):
  i=int(m[2]);seen.add(str(i));expected=864+i*48
  if int(m[3])!=expected:raise ValueError('unexpected output ABI offset')
  return ('// '+MARKER+'\n'
   '{ uint mclaBlendFlags=*reinterpret_cast<device uint*>(g_PushConstants.SharedConstants + '+str(1056+i*4)+');\n'
   '  float mclaBlendAlpha=clamp(output.oC'+str(i)+'.a,0.0f,1.0f);\n'
   '  if(mclaBlendFlags&1u)output.oC'+str(i)+'.rgb*=mclaBlendAlpha;\n'
   '  if(mclaBlendFlags&2u)output.oC'+str(i)+'.a*=mclaBlendAlpha; }\n'+m[1])
 changed,count=re.subn(pattern,inject,text)
 declared=set(re.findall(r'float4 oC([0-3]) \[\[color\(',text))
 if declared!=seen:raise ValueError(f'output epilogue mismatch: {seen} vs {declared}')
 return changed
if __name__=='__main__':
 import argparse,pathlib,shutil
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('source',type=pathlib.Path);p.add_argument('output',type=pathlib.Path);a=p.parse_args()
 if a.output.exists():p.error('output must be a new directory')
 a.output.mkdir(parents=True);programs=0
 for f in a.source.glob('*.metal'):
  text=f.read_text();text=patch(text) if f.name.startswith('ps-') else text
  (a.output/f.name).write_text(text);programs+=1
 for name in ['mcla_metal_shader_info.h','manifest.json']:
  f=a.source/name
  if f.exists():shutil.copy2(f,a.output/name)
 print(f'Prepared {programs} shaders with appended source-alpha blend ABI; originals unchanged')
