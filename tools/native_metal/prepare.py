from pathlib import Path
from minmax_source_alpha import patch as patch_minmax_source_alpha
import concurrent.futures,struct,subprocess,json,re,ast
import argparse,sys
parser=argparse.ArgumentParser(description='Prepare captured MCLA shader/ABI variants as Metal source. No game data leaves this Mac.')
parser.add_argument('--capture',type=Path,required=True)
parser.add_argument('--output',type=Path,required=True)
parser.add_argument('--reference',type=Path)
args=parser.parse_args()
root=Path(__file__).resolve().parents[2]
subprocess.run([sys.executable,str(Path(__file__).with_name('audit_capture.py')),str(args.capture)],check=True)
capture=args.capture.resolve();out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
containers=out/'containers';containers.mkdir(exist_ok=True)
subprocess.run([str(root/'out/native-metal/tools/mcla_shader_containers'),str(capture),str(containers)],check=True)
upstream=(args.reference or root.parent/'mcla-4ios').resolve();
if subprocess.check_output(['git','-C',str(upstream),'rev-parse','HEAD'],text=True).strip()!='90eb2d9cf334cdef3aacc64aee035ed07ee65407':raise SystemExit('Unexpected MCLA-4iOS reference revision')
records=[json.loads(l) for l in (capture/'manifest.jsonl').read_text().splitlines()]
identities={row[stage]:(row[stage+'_source'],stage) for row in records for stage in ['vs','ps'] if row[stage]!='0000000000000000'}
def real_definitions(path):
 data=path.read_bytes()
 # Compiler treats shader-owned floats as uniform registers; the native
 # adapter overlays their live values. Preserve real integer loop definitions.
 if not data:return bytes(20)+bytes(8)
 if len(data)<20:raise ValueError(path)
 pos=20
 while pos+4<=len(data):
  count=struct.unpack_from('>H',data,pos+2)[0]
  if not count:pos+=4;break
  if pos+8>len(data):raise ValueError('truncated float definitions')
  pos+=8
 else:raise ValueError('no float terminator')
 ints=bytearray()
 while pos+4<=len(data) and struct.unpack_from('>I',data,pos)[0]!=0:
  if pos+8>len(data):raise ValueError('truncated integer definitions')
  reg,count=struct.unpack_from('>HH',data,pos)
  if reg<8992 or reg>9116 or (reg-8992)%4 or not 0<count<=32 or pos+8+count*4>len(data):raise ValueError(f'invalid loop definitions {path}: reg={reg}, count={count}')
  ints+=data[pos:pos+8+count*4];pos+=8+count*4
 if pos+4>len(data):raise ValueError('no integer terminator')
 payload=bytes(4)+ints+bytes(4)
 return bytes(16)+struct.pack('>I',len(payload))+payload
# Reuse only audited functions/constants from the pinned builder. No iOS compiler invocation.
module=ast.parse((upstream/'tools/build_mcla_metal_shaders.py').read_text());namespace={'re':re}
for node in module.body:
 if isinstance(node,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='GAMMA_HELPERS' for t in node.targets):exec(compile(ast.Module(body=[node],type_ignores=[]),'<gamma-helper>','exec'),namespace)
 if isinstance(node,ast.FunctionDef) and node.name=='add_xenos_texture_gamma':exec(compile(ast.Module(body=[node],type_ignores=[]),'<gamma-helper>','exec'),namespace)
def build(path):
 stage,key=path.stem.split('-');data=path.read_bytes();virtual,physical=struct.unpack_from('>II',data,4);definition,shader=struct.unpack_from('>II',data,20)
 defs=real_definitions(capture/'metadata'/f'{stage}-definitions-{key}.bin')
 prefix=data[:definition]+defs;prefix+=bytes((-len(prefix))%16);new_shader=len(prefix);tail=data[shader:virtual];result=bytearray(prefix+tail+data[virtual:virtual+physical]);struct.pack_into('>I',result,4,len(prefix)+len(tail));struct.pack_into('>I',result,24,new_shader)
 fixed=out/(path.stem+'.bin');fixed.write_bytes(result);hlsl=out/(path.stem+'.hlsl')
 r=subprocess.run([str(root/'out/native-metal/tools/mcla-xenosrecomp'),str(fixed),str(hlsl),str(upstream/'tools/mcla-xenosrecomp/shader_common.h')],capture_output=True,text=True)
 if r.returncode:return {'shader':path.stem,'error':'translate '+r.stderr[:1200]}
 text=hlsl.read_text();text=re.sub(r'^[\t ]*r[0-9]+\. = .*\n','',text,flags=re.M);hlsl.write_text(text)
 r=subprocess.run([str(root/'out/native-metal/tools/patch_mcla_shader_abi'),str(hlsl),stage],capture_output=True,text=True)
 if r.returncode:return {'shader':path.stem,'error':'ABI '+r.stderr[:1200]}
 text=namespace['add_xenos_texture_gamma'](hlsl.read_text(),hlsl);attrs=[]
 def attribute(match):
  typ,name,semantic=match.groups();attrs.append((int(semantic),len(attrs),typ,name));return f'{typ} {name} [[attribute({len(attrs)-1})]]'
 text=re.sub(r'(float[1-4]?|uint[1-4]?|int[1-4]?)\s+(\w+)\s+\[\[attribute\((\d+)\)\]\]',attribute,text).replace('[[early_fragment_tests]]','')
 if stage=='ps':
  outputs=sorted(set(map(int,re.findall(r'float4 oC(\d+) \[\[color\(',text))));epilogue=['#ifdef __air__']
  for i in outputs:
   o=864+i*48;epilogue += [f'output.oC{i} *= *reinterpret_cast<device float4*>(g_PushConstants.SharedConstants + {o});',f'float4 lo{i}=*reinterpret_cast<device float4*>(g_PushConstants.SharedConstants + {o+16});',f'float4 hi{i}=*reinterpret_cast<device float4*>(g_PushConstants.SharedConstants + {o+32});',f'output.oC{i} = select(output.oC{i}, clamp(output.oC{i}, lo{i}, hi{i}), lo{i} <= hi{i});']
  epilogue+=['#endif','\treturn output;'];text=text.replace('\treturn output;','\n'.join(epilogue))
 if stage=='ps':text=patch_minmax_source_alpha(text)
 (out/(path.stem+'.metal')).write_text(text)
 textures=0;colors=0;constants=[0]*4
 for slot in set(re.findall(r's(\d+)_Texture(?:2D|3D|Cube)DescriptorIndex',text)):textures |= 1<<int(slot)
 for slot in re.findall(r'\[\[color\((\d+)\)\]\]',text):colors |= 1<<int(slot)
 expressions=[v.strip() for v in re.findall(r'g_MCLAConstants\(([^)]+)\)',text) if v.strip()!='INDEX']
 if any(not v.isdigit() for v in expressions):constants=[2**64-1]*4
 else:
  for v in expressions:
   register=int(v)
   if not 0<=register<256:raise ValueError('constant register')
   constants[register//64] |= 1<<(register%64)
 return {'shader':path.stem,'key':key,'hash':identities[key][0],'vertex':stage=='vs','textures':textures,'colors':colors,'constants':constants,'attributes':attrs,'real_loop_definitions':True}
with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:results=list(pool.map(build,sorted(containers.glob('*.bin'))))
(out/'manifest.json').write_text(json.dumps(results,indent=2));errors=[r for r in results if 'error' in r];print('Prepared',len(results),'native Metal programs;',len(errors),'translation errors',flush=True)
for e in errors[:10]:print(e)
header=['#pragma once','#include <cstdint>','struct MCLAMetalAttribute { uint8_t semantic, location, components, numeric; };','struct MCLAMetalShaderInfo { uint64_t hash; bool vertex; uint32_t textures, colors; uint64_t constants[4]; uint32_t count; MCLAMetalAttribute attributes[32]; uint64_t key; };','inline constexpr MCLAMetalShaderInfo kMCLAMetalShaders[] = {']
for r in results:
 if 'error' in r:continue
 fields=['{%d,%d,%d,%d}'%(semantic,location,int(typ[-1]) if typ[-1].isdigit() else 1,1 if typ.startswith('uint') else 2 if typ.startswith('int') else 0) for semantic,location,typ,name in r['attributes']]
 masks=','.join('0x%016Xull'%v for v in r['constants']);header.append('{0x%sull,%s,0x%Xu,0x%Xu,{%s},%d,{%s},0x%sull},'%(r['hash'],str(r['vertex']).lower(),r['textures'],r['colors'],masks,len(fields),','.join(fields),r['key']))
header+=['};',''];(out/'mcla_metal_shader_info.h').write_text('\n'.join(header))

if errors:sys.exit(1)
subprocess.run([str(root/'out/native-metal/tools/validate_shaders'),str(out)],check=True)
