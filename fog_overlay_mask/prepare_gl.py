from pathlib import Path
import re,json,hashlib,struct
import argparse
root=Path(__file__).resolve().parent
parser=argparse.ArgumentParser(description='Generate local OpenGL regression fixtures.')
parser.add_argument('game', type=Path)
parser.add_argument('gib', type=Path)
args=parser.parse_args()
game=args.game
mod=args.gib
# Verify the native pairing used to choose the test fixture, not merely that
# an arbitrary vertex/fragment pair happens to link. This reads the EXE only.
exe=(game/'DoorKickers2.exe').read_bytes()
pe=struct.unpack_from('<I',exe,60)[0];section=pe+24+struct.unpack_from('<H',exe,pe+20)[0]
sections=[struct.unpack_from('<IIII',exe,section+40*i+8) for i in range(struct.unpack_from('<H',exe,pe+6)[0])]
def image_bytes(va,n):
 rva=va-0x140000000
 for vs,start,size,raw in sections:
  if start<=rva<start+size:return exe[raw+rva-start:raw+rva-start+n]
 raise ValueError('Address outside game image')
def load_name(va):
 code=image_bytes(va,7);assert code[:3] in [b'\x4c\x8d\x05',b'\x48\x8d\x15']
 address=va+7+struct.unpack_from('<i',code,3)[0]
 return image_bytes(address,160).split(b'\0')[0].decode()
# 116's initialization is optimized differently. Derive the unique native
# shader request from the exact executable instead of reusing 114 addresses.
def native_path_pair_115():
 assert hashlib.sha256(exe).hexdigest()=='fea4c924fc3a05aa3979e895d8df1aac8196514f2632fc73105551fe87c12f99'
 assert struct.unpack_from('<I',exe,pe+24+56)[0]==0x1586000
 target=0x1401d3c20
 field=0x908
 refs={b'\x4c\x8d\x05':[],b'\x48\x8d\x15':[]}
 for i,(vs,rva,size,raw) in enumerate(sections):
  if not struct.unpack_from('<I',exe,section+40*i+36)[0]&0x20000000:continue
  code=exe[raw:raw+size]
  for op,expected in ((b'\x4c\x8d\x05','data/shaders/downscaleUI.frag'),(b'\x48\x8d\x15','data/shaders/path.vert')):
   at=code.find(op)
   while at>=0 and at+7<=len(code):
    va=0x140000000+rva+at
    try:
     if load_name(va)==expected:refs[op].append(va)
    except (ValueError,UnicodeDecodeError,struct.error):pass
    at=code.find(op,at+1)
 candidates=set()
 for frag in refs[b'\x4c\x8d\x05']:
  for vert in refs[b'\x48\x8d\x15']:
   if abs(frag-vert)>128:continue
   first=max(frag,vert)+7
   for request in range(first,first+128):
    call=image_bytes(request,5)
    if len(call)!=5 or call[0]!=0xe8 or request+5+struct.unpack_from('<i',call,1)[0]!=target:continue
    store=image_bytes(request+5,12)
    # MOV [renderer + disp32], EAX, with optional extended base register.
    if any(store[j]==0x89 and store[j+1]&0xf8==0x80 and store[j+1]&7!=4 and
           store[j+2:j+6]==struct.pack('<I',field) for j in range(len(store)-5)):
     candidates.add(request)
 if len(candidates)!=1:
  raise ValueError(f'116 native grenade trajectory shader pair/store not uniquely verified: {sorted(hex(c) for c in candidates)}')
 return 'data/shaders/path.vert','data/shaders/downscaleUI.frag',candidates.pop(),field

if struct.unpack_from('<I',exe,pe+8)[0]==0x6b2bada8:
 native_vertex,native_fragment,request,field=native_path_pair_115()
else:
 for fragment, vertex, request, field in (
     (0x1401414d2,0x1401414df,0x140141528,0x8bc),
     (0x140148142,0x14014814f,0x140148198,0x904),
     (0x140148262,0x14014826f,0x1401482b8,0x908),
     (0x140140132,0x14014013f,0x140140188,0x908),
 ):
     if image_bytes(fragment,3)!=b'\x4c\x8d\x05' or image_bytes(vertex,3)!=b'\x48\x8d\x15':
         continue
     native_fragment=load_name(fragment)
     native_vertex=load_name(vertex)
     if (native_vertex,native_fragment)==('data/shaders/path.vert','data/shaders/downscaleUI.frag'):
         break
 else:
     raise ValueError('Could not verify the native grenade trajectory shader pair')
 if request in (0x1401482b8,0x140140188):
     timestamp,image_size,sha,request_target=(
         (0x6b0f18c3,0x14c6000,'4b453c079e52102fd4598de86855b374d290059bd30b82a8e7f73168df518e40',0x1401bda60)
         if request==0x1401482b8 else
         (0x6b0fe9fc,0x14a5000,'9847f612b2ccd97f98a0d8dcddfdbae53e23bc24ad6531db8c5e56b8b0a93b90',0x1401b21b0))
     assert struct.unpack_from('<I',exe,pe+8)[0]==timestamp
     assert struct.unpack_from('<I',exe,pe+24+56)[0]==image_size
     assert hashlib.sha256(exe).hexdigest()==sha
     assert request+5+struct.unpack('<i',image_bytes(request+1,4))[0]==request_target
 assert image_bytes(request,1)==b'\xe8'
 store=image_bytes(request+5,8)
 if request in (0x1401482b8,0x140140188) and store[:6]!=b'\x89\x86'+struct.pack('<I',field):
     raise ValueError('1.14 grenade trajectory shader store mismatch')
 if b'\x89' not in store or struct.pack('<I',field) not in store:
     raise ValueError('Could not verify the grenade trajectory shader field')
(root/'native-path-pair.json').write_text(json.dumps({'vertex':native_vertex,'fragment':native_fragment,'shaderField':f'GameRenderer+{field:#x}','requestCall':hex(request),'exeSHA256':hashlib.sha256(exe).hexdigest()},indent=2)+'\n')
records={}
def expand(text):
 def include(m):
  rel=m[1].removeprefix('data/');p=mod/rel
  if not p.exists():p=game/'data'/rel
  data=p.read_bytes();records[str(p)]=hashlib.sha256(data).hexdigest();return expand(data.decode())
 return re.sub(r'#pragma include\s*<([^>]+)>',include,text)
out=root/'gl-fixtures';out.mkdir(exist_ok=True)
defines='\n#define lowp\n#define mediump\n#define highp\n#define MAX_INSTANCES 1\n#define VERTEX_OUTPUT_POSITION\n#define LIGHTING_ENABLED\n#define FOG_OF_WAR\n'
for name in ['patched-0-fov_mask_falloff.frag','patched-1-fov_mask_falloff.frag','patched-1-unified.frag','patched-0-area_highlight.frag']:
 text=expand((root/'fixtures'/name).read_text())
 extra=defines+('\n#define PIXEL_TEXTURE_DIFFUSE\n#define IS_HUMAN\n' if 'falloff' in name else '')
 (out/name).write_text(text.replace('#version 140','#version 140'+extra,1))
(out/'fov-mask.vert').write_text(expand((game/'data/shaders/fov_mask.vert').read_text()).replace('#version 140','#version 140'+defines,1))
(root/'live-fixture-sources.json').write_text(json.dumps(records,indent=2)+'\n')

precision='\n#define lowp\n#define mediump\n#define highp\n#define MAX_INSTANCES 1\n'
for name in ['path.vert','unified.vert']:
 text=expand((game/'data/shaders'/name).read_text())
 extra=precision+('\n#define VERTEX_OUTPUT_POSITION\n#define VERTEX_COLOR\n' if name=='unified.vert' else '')
 (out/name).write_text(text.replace('#version 140','#version 140'+extra,1))
path_frag=expand((root/'fixtures/patched-0-downscaleUI.frag').read_text())
(out/'grenade-path.frag').write_text(path_frag.replace('#version 140','#version 140'+precision+'\n#define VERTEX_COLOR\n#define PIXEL_TEXTURE_DIFFUSE\n',1))
area=expand((root/'fixtures/patched-0-area_highlight.frag').read_text())
(out/'area-ellipse.frag').write_text(area.replace('#version 140','#version 140'+precision+'\n#define VERTEX_OUTPUT_POSITION\n#define HIGHLIGHT_ELLIPSE\n',1))
(root/'live-fixture-sources.json').write_text(json.dumps(records,indent=2)+'\n')

# Exact uploaded suspicion fragment; pair it with the native unified vertex.
# Exercise both FOG_OF_WAR variants and keep all existing fixture modes.
sus=root/'fixtures/patched-0-suspicion_zones.frag'
for variant in ('plain','fog'):
 for stage in ('vert','frag'):
  (out/f'suspicion-{variant}.{stage}').unlink(missing_ok=True)
if sus.exists():
 for variant in ('plain','fog'):
  flags=precision+'\n#define VERTEX_OUTPUT_POSITION\n'
  if variant=='fog': flags+='\n#define FOG_OF_WAR\n'
  for stage,source in (('vert',game/'data/shaders/unified.vert'),('frag',sus)):
   text=expand(source.read_text())
   (out/f'suspicion-{variant}.{stage}').write_text(text.replace('#version 140','#version 140'+flags,1))
 (root/'live-fixture-sources.json').write_text(json.dumps(records,indent=2)+'\n')

# 0.9.11 trace flags 0x1400000: the native shader define registration
# order selects VERTEX_MULTIPLY_COLOR and PIXEL_TEXTURE_DIFFUSE.
# Also compile an unrelated lit/fog variant with the batch branch excluded.
batch_text=expand((root/'fixtures/patched-batch-unified.frag').read_text())
batch_flags=precision+'\n#define VERTEX_MULTIPLY_COLOR\n#define PIXEL_TEXTURE_DIFFUSE\n#define VERTEX_TEXCOORD1\n#define VERTEX_COLOR\n'
(out/'batch-unified.frag').write_text(batch_text.replace('#version 140','#version 140'+batch_flags,1))
batch_vert=expand((game/'data/shaders/unified.vert').read_text())
(out/'batch-unified.vert').write_text(batch_vert.replace('#version 140','#version 140'+batch_flags,1))
(out/'batch-unified-unrelated.frag').write_text(batch_text.replace('#version 140','#version 140'+defines,1))
(root/'live-fixture-sources.json').write_text(json.dumps(records,indent=2)+'\n')
