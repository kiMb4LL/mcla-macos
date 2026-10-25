#!/usr/bin/env python3
"""Report COLOR fetch swizzles as diagnostic candidates, without changing shaders."""
import argparse,pathlib,re,json
p=argparse.ArgumentParser(description=__doc__);p.add_argument('prepared',type=pathlib.Path);p.add_argument('--output',type=pathlib.Path,required=True);a=p.parse_args()
identities={}
for line in (a.prepared/'mcla_metal_shader_info.h').read_text().splitlines():
 m=re.search(r'\{0x([A-F0-9]+)ull,true,.*0x([A-F0-9]+)ull\},',line)
 if m:identities[m[2]]=m[1]
rows=[]
for path in sorted(a.prepared.glob('vs-*.metal')):
 reads=[]
 for n,line in enumerate(path.read_text().splitlines(),1):
  if 'input.iColor' not in line:continue
  m=re.search(r'input\.(iColor\d+)\)\)\.([xyzw]+)',line)
  reads.append({'line':n,'input':m[1] if m else None,'swizzle':m[2] if m else None,'expression':line.strip()})
 if reads:rows.append({'key':path.stem[3:],'source_hash':identities.get(path.stem[3:]),'reads':reads,'requires_runtime_declaration_check':True})
report={'vertex_shaders':len(list(a.prepared.glob('vs-*.metal'))),'with_color_reads':len(rows),'note':'A COLOR passthrough is not proof of a bug. Confirm packed vertex declaration and actual draw/effect before changing channel order.','shaders':rows}
a.output.write_text(json.dumps(report,indent=2));print(f"Audited {report['vertex_shaders']} vertex programs: {len(rows)} contain COLOR reads")
print('COLOR xyzw candidate source count:',len(set(r['source_hash'] for r in rows if any(v['swizzle']=='xyzw' for v in r['reads']))))
