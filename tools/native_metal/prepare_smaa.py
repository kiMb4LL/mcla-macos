#!/usr/bin/env python3
"""Translate canonical foundation SMAA SPIR-V into embedded macOS Metal source.
Generic post-processing code only; no captured game shaders are used.
"""
import argparse, pathlib, re, struct, subprocess, hashlib
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--source',type=pathlib.Path,required=True,help='Theft4 smaa_shaders.inc')
p.add_argument('--spirv-cross',type=pathlib.Path,required=True)
p.add_argument('--output',type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
text=a.source.read_text();sources=[]
for array,entry in [('smaa_edge_high_ps','mclaSmaaEdge'),('smaa_weight_high_ps','mclaSmaaWeight'),('smaa_neighborhood_ps','mclaSmaaNeighborhood')]:
 match=re.search(r'inline constexpr uint32_t '+array+r'\[\] = \{(.*?)\};',text,re.S)
 if not match:raise ValueError(array)
 words=[int(w,16) for w in re.findall(r'0x[0-9A-Fa-f]+',match[1])]
 if words[0]!=0x07230203:raise ValueError('not SPIR-V')
 spv=a.output/(array+'.spv');spv.write_bytes(struct.pack('<'+'I'*len(words),*words))
 metal=a.output/(array+'.metal')
 subprocess.run([str(a.spirv_cross.resolve()),str(spv),'--msl','--msl-version','30100','--rename-entry-point','main',entry,'frag','--output',str(metal)],check=True)
 sources.append(metal.read_text())
header='''#pragma once
#import <Foundation/Foundation.h>
// Generic SMAA high preset from the Theft4 foundation, translated by SPIRV-Cross.
// Original SMAA MIT notices: LICENSE.txt, AreaTex.h, SearchTex.h.
// smaa_shaders.inc SHA-256: '''+hashlib.sha256(a.source.read_bytes()).hexdigest()+'\n'
header+='static NSString* const kMCLASmaaSources[]={\n'+',\n'.join('@R"SMAA(\n'+s+')SMAA"' for s in sources)+'\n};\n'
(a.output/'MCLASmaaSources.h').write_text(header)
