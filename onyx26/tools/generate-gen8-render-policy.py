#!/usr/bin/env python3
"""Generate a conservative A8XX register policy from the pinned Mesa XML.

Only explicitly documented render usages survive. No numeric register-range
allow rule and no guessing an unannotated/unknown register's permissions.
"""
from pathlib import Path
import hashlib,json,re,xml.etree.ElementTree as ET

port=Path(__file__).resolve().parents[1]
kernel=port.parent/'onyx-ios26-dada-kernel/bsd/dev'
xml=port.parent/'hakios-arm64e-Onyx26/gpu2/src/mesa/src/freedreno/registers/adreno/a6xx.xml'
stock=kernel/'onyx_gpu_core_generated.h'
root=ET.fromstring(xml.read_bytes())
tag=lambda n:n.tag.rsplit('}',1)[-1]
def selected(n):
    v=n.get('variants')
    if not v:return True
    # This database uses chip ranges here. Unknown variant sets fail closed.
    for term in v.split():
        m=re.fullmatch(r'A([2-8])XX(?:-A([2-8])XX|(-))?',term)
        if not m:continue
        low=int(m[1]);high=int(m[2]) if m[2] else 8 if m[3] else low
        if low<=8<=high:return True
    return False

text=stock.read_text();s=text.index('gen8_0_0_protected_regs');e=text.index('};',s)
protected=[tuple(int(v,16) for v in values) for values in re.findall(r'\{(0x[\da-f]+),(0x[\da-f]+),(0x[\da-f]+),(0x[\da-f]+)\}',text[s:e])]
# Explicit Mesa/Dada initialization resets. Names being UNKNOWN do not
# authorize arbitrary values: admission permits zero only for these entries.
zero_reset_names={f'RB_UNKNOWN_{n:04X}' for n in range(0x8818,0x881f)}|{'SP_UNKNOWN_A9A8','VPC_UNKNOWN_CNTL'}
zero_resets=set()
regs={}
def walk(node,base=0,usage='',path=''):
    if not selected(node):return
    t=tag(node);usage=node.get('usage',usage);path=path+'_'+node.get('name','')
    if t in ('array','stripe'):
        if node.get('name')=='SP_MRT_BLEND_CNTL':
            # Pinned Gen8 pipeline/clear emitters use all eight blend targets.
            # XML supplies the bit layout but omits the draw usage annotation.
            assert node.get('variants')=='A8XX-' and node.get('offset')=='0xaa04' and node.get('stride')=='1' and node.get('length')=='8'
            assert len(node)==1 and tag(node[0])=='reg32'
            usage='draw'
        offset=int(node.get('offset','0'),0);length=int(node.get('length','1'),0);stride=int(node.get('stride','0'),0)
        assert 0<=length<=512
        for i in range(length):
            if t=='array' and not len(node) and stride==1 and node.get('type','uint') in ('uint','int','hex','boolean','float','fixed','ufixed'):
                # XML scalar arrays have no child reg node. Preserve all
                # usage/chip/protection/name filters by visiting a reg32.
                scalar=ET.Element('reg32',{'name':'ENTRY','offset':'0','type':node.get('type','uint')})
                walk(scalar,base+offset+i*stride,usage,path)
            else:
                for c in node:walk(c,base+offset+i*stride,usage,path)
        return
    if t in ('reg32','reg64'):
        at=base+int(node.get('offset','0'),0);width=2 if t=='reg64' else 1
        # No CP/SMMU/power/performance control; no undocumented ECO knobs.
        usages={x.strip() for x in usage.split(',')}
        # Exact GMEM tile-visibility bitmap array; no adjacent VSC controls.
        visibility = width == 1 and ((0x0c38 <= at < 0x0c58 and 'VSC_CHANNEL_VISIBILITY' in path) or (0x0c10 <= at < 0x0c30 and 'VSC_PIPE_CONFIG' in path) or (at == 0x0c02 and 'VSC_BIN_SIZE' in path) or (at == 0x0c06 and 'VSC_EXPANDED_BIN_CNTL' in path) or (at in (0x0c32,0x0c33,0x0c36,0x0c37) and 'VSC_PIPE_DATA_' in path))
        if not usages or not usages<={'draw','compute','blit','resolve','cmd'} or not (0x8000<=at<0xc000 or visibility):return
        zero_only=node.get('name') in zero_reset_names
        if any(x in path for x in ('DBG','ECO','PERF','NC_MODE','PRIV','PROTECT')):return
        if 'UNKNOWN' in path and not zero_only:return
        if any(noaccess and at<=end and start<at+width for _,start,end,noaccess in protected):return
        access=0;mask=0;alignment=int(node.get('align','1'),0)
        if node.get('type') in ('address','waddress'):
            access=3 if node.get('type')=='waddress' else 1
            mask=0xffffffffffffffff
        for field in node:
            if tag(field)!='bitfield' or not selected(field):continue
            if field.get('type') in ('address','waddress'):
                lo=int(field.get('low',field.get('pos','0')),0);hi=int(field.get('high',field.get('pos','0')),0)
                # Only direct bit positions. Encoded addresses need an
                # explicit decoder rather than an assumed shift.
                if int(field.get('shr',str(lo)),0)!=lo:return
                access=3 if field.get('type')=='waddress' else 1
                mask=((1<<(hi-lo+1))-1)<<lo
                alignment=max(alignment,1<<lo)
        if access and width!=2:return
        if re.search(r'_SP_(?:VS|HS|DS|GS|FS|PS|CS)_BASE$',path):access=5
        if zero_only:
            assert width==1 and not access
            zero_resets.add(at)
        record=(width,access,mask,alignment,path.strip('_'))
        if at in regs and regs[at]!=record:raise ValueError(f'ambiguous A8XX register {at:#x}')
        regs[at]=record
        return
    if t=='domain' and node.get('name')!='A6XX':return
    if t in ('domain','database'):
        for c in node:walk(c,base,usage,path)
walk(root)
# Exact A8XX defaults emitted by the pinned Mesa/Dada initializer. These
# entries remain fixed-value writes, not general permission for UNKNOWN,
# unannotated registers or performance counter control.
fixed_inits={0xab01:('SP_UNKNOWN_AB01',0,0xab01),0xab23:('SP_UNKNOWN_AB23',0,0xab23),
 0x980b:('PC_UNKNOWN_980B',0x00800280,0x980b),
 0x8130:('GRAS_LRZ_QUALITY_LOOKUP_TABLE',0x09510840,0x8130),
 0x8131:('GRAS_LRZ_QUALITY_LOOKUP_TABLE',0x00000a62,0x8130),
 0xae0f:('SP_PERFCTR_SHADER_MASK',0x3f,0xae0f),0xaa0c:('SP_ALPHA_TEST_CNTL',0,0xaa0c)}
# Sysmem rendering explicitly disables optional LRZ/GMEM attachments.
# Missing usage annotations must not turn these documented zero states
# into permission to program arbitrary GMEM dimensions or LRZ pitch.
fixed_inits.update({0x8110:('GRAS_LRZ_BUFFER_SLICE_PITCH',0,0x8110),
 0x8813:('RB_DEPTH_GMEM_DIMENSION',0,0x8813),0x8814:('RB_STENCIL_GMEM_DIMENSION',0,0x8814)})
for reg in range(0x8930,0x8938):fixed_inits[reg]=('RB_MRT_GMEM_DIMENSION',0,0x8930)
# Pinned Mesa attachment clears disable conservative raster in both PC and GRAS.
# PC's XML lacks usage, so admit only its exact disabled form.
fixed_inits[0x9b08]=('PC_DGEN_SU_CONSERVATIVE_RAS_CNTL',0,0x9b08)
# A8xx XML documents this register but omits usage. Admit only clearing
# inverse-scissor enables; arbitrary inverse rectangles stay unsupported.
fixed_inits[0x0d08]=('VSC_UNKNOWN_0D08',0,0x0d08)
fixed_inits[0x829f]=('GRAS_SC_WINDOW_INV_SCISSOR_CNTL',0,0x829f)
common=xml.parent.parent.parent/'common'
devices=(common/'freedreno_devices.py').read_text()
commands=(xml.parent.parent.parent/'vulkan/tu_cmd_buffer.cc').read_text()
for at,(name,value,base) in fixed_inits.items():
 nodes=[n for n in root.iter() if n.get('name')==name and n.get('offset') and int(n.get('offset'),0)==base and selected(n)]
 assert len(nodes)==1 and at not in regs
 node=nodes[0]
 assert tag(node)=='reg32' or (tag(node)=='array' and int(node.get('length'),0)==(8 if name=='RB_MRT_GMEM_DIMENSION' else 2) and int(node.get('stride'),0)==1 and base<=at<base+int(node.get('length'),0))
 assert not any(noaccess and start<=at<=end for _,start,end,noaccess in protected)
 assert not any(x in name for x in ('DBG','ECO','NC_MODE','PRIV','PROTECT'))
 if name in ('SP_UNKNOWN_AB01','SP_UNKNOWN_AB23','PC_UNKNOWN_980B'):
  assert re.search(r'REG_A[78]XX_'+name+r',\s*0x0*'+format(value,'x')+r'\s*\]',devices)
 regs[at]=(1,0,0,1,'A8XX_'+name+'_FIXED_INIT')
assert 'REG_A6XX_SP_PERFCTR_SHADER_MASK, 0x3f' in commands and 'SP_ALPHA_TEST_CNTL(CHIP)' in commands
# The two LUT words encode (width_log2<<2)|height_log2 for valid rates.
lut=[((i%4)<<2)|(i//4) if i%4<3 and i//4<3 else 0 for i in range(16)]
assert [sum(lut[n*8+i]<<(i*4) for i in range(8)) for n in range(2)]==[fixed_inits[0x8130][1],fixed_inits[0x8131][1]]
for at,(width,*_) in list(regs.items()):
    if width==2:regs.pop(at+1,None) # No high-half alias bypasses address checks.
assert regs and 0x8200 in regs and 0x8000 not in regs
# A8XX SP_UPDATE_CNTL contains only six boolean state-reset selectors.
# Export its exact defined mask so immediate writes can reject reserved bits.
updates=[n for n in root.iter() if tag(n)=='reg32' and n.get('name')=='SP_UPDATE_CNTL' and selected(n)]
assert len(updates)==1
update=updates[0];update_reg=int(update.get('offset'),0)
assert update_reg==0xab1f and regs[update_reg][:2]==(1,0)
fields=[n for n in update if tag(n)=='bitfield' and selected(n)]
assert len(fields)==6 and all(n.get('type')=='boolean' and 'pos' in n.attrib for n in fields)
update_mask=sum(1<<int(n.get('pos'),0) for n in fields);assert update_mask==0x3f
blend_arrays=[n for n in root.iter() if tag(n)=='array' and n.get('name')=='SP_MRT_BLEND_CNTL' and selected(n)]
assert len(blend_arrays)==1
blend=blend_arrays[0];blend_first=int(blend.get('offset'),0);blend_count=int(blend.get('length'),0)
blend_mask=0
for field in blend[0]:
 assert tag(field)=='bitfield' and field.get('name') in ('COLOR_BLEND_EN','ALPHA_BLEND_EN','COMPONENT_WRITE_MASK')
 low=int(field.get('low',field.get('pos','0')),0);high=int(field.get('high',field.get('pos','0')),0)
 blend_mask|=((1<<(high-low+1))-1)<<low
assert (blend_first,blend_count,blend_mask)==(0xaa04,8,0x783)
assert all(regs[blend_first+i][:2]==(1,0) for i in range(blend_count))
out=['/* SPDX-License-Identifier: MIT\n * Generated from pinned Mesa A8XX XML, not an executable capability claim. */',
     f'#define ONYX_GEN8_MRT_BLEND_FIRST 0x{blend_first:x}u',
     f'#define ONYX_GEN8_MRT_BLEND_COUNT {blend_count}u',
     f'#define ONYX_GEN8_MRT_BLEND_MASK 0x{blend_mask:x}u',
     f'#define ONYX_GEN8_SP_UPDATE_CNTL 0x{update_reg:x}u',
     f'#define ONYX_GEN8_SP_UPDATE_CNTL_MASK 0x{update_mask:x}u',
     'struct onyx_render_register {uint32_t reg,width,access,alignment;uint64_t address_mask;};',
     'static const struct onyx_render_register onyx_render_registers[]={']
for at,(width,access,mask,alignment,name) in sorted(regs.items()):
    out.append(f'{{0x{at:x},{width},{access},{alignment},0x{mask:x}ULL}}, /* {name} */')
out.append('};\n')
assert zero_resets==set(range(0x8818,0x881f))|{0xa9a8,0x9313}
out.append('static const uint32_t onyx_render_zero_resets[]={'+','.join(hex(n) for n in sorted(zero_resets))+'};\n')
out.append('struct onyx_render_fixed_init {uint32_t reg,value;};')
out.append('static const struct onyx_render_fixed_init onyx_render_fixed_inits[]={'+','.join('{'+hex(at)+','+hex(value)+'}' for at,(_,value,_) in sorted(fixed_inits.items()))+'};\n')
# Numeric uncompressed hardware format names describe their channel bits.
# Compressed formats below add explicit block geometry; YUV/weight layouts remain excluded.
enumfile=xml.parent/'a6xx_enums.xml'
formats={}
for e in ET.parse(enumfile).iter():
    if tag(e)!='value':continue
    name=e.get('name','');match=re.fullmatch(r'FMT6_((?:\d+_)*\d+)_(?:UNORM|SNORM|UINT|SINT|FLOAT|FIXED)(?:_DEST)?',name)
    if match:
        channels=[int(x) for x in match[1].split('_')];bits=sum(channels)
        if bits%8==0 and 0<bits<=128:formats[int(e.get('value'),0)]=(bits//8,len(channels),1,1,name)
    elif name=='FMT6_A8_UNORM':formats[int(e.get('value'),0)]=(1,1,1,1,name)
# Block-compressed formats from fd6_format_table.c / Mesa format layouts.
# ASTC uses 128-bit blocks; ETC/EAC and BCn retain their named 4x4 blocks.
compressed8={'ETC2_R11_UNORM','ETC2_R11_SNORM','ETC1','ETC2_RGB8','ETC2_RGB8A1','DXT1',
             'RGTC1_UNORM','RGTC1_UNORM_FAST','RGTC1_SNORM','RGTC1_SNORM_FAST'}
compressed16={'ETC2_RG11_UNORM','ETC2_RG11_SNORM','ETC2_RGBA8','DXT3','DXT5',
              'RGTC2_UNORM','RGTC2_UNORM_FAST','RGTC2_SNORM','RGTC2_SNORM_FAST',
              'BPTC_UFLOAT','BPTC_FLOAT','BPTC'}
for e in ET.parse(enumfile).iter():
    if tag(e)!='value':continue
    name=e.get('name','');short=name.removeprefix('FMT6_')
    astc=re.fullmatch(r'ASTC_(\d+)x(\d+)',short)
    if short in compressed8 or short in compressed16:
        formats[int(e.get('value'),0)]=(8 if short in compressed8 else 16,0,4,4,name)
    elif astc:
        formats[int(e.get('value'),0)]=(16,0,int(astc[1]),int(astc[2]),name)
out+=['struct onyx_render_format {uint32_t format,bytes,channels,blockwidth,blockheight;};',
      'static const struct onyx_render_format onyx_render_formats[]={']
for code,(size,channels,bw,bh,name) in sorted(formats.items()):out.append(f'{{0x{code:x},{size},{channels},{bw},{bh}}}, /* {name} */')
out.append('};\n')
(kernel/'onyx_gen8_render_generated.h').write_text('\n'.join(out))
(port/'graphics/reference/gen8-render-policy.json').write_text(json.dumps({'xml_sha256':hashlib.sha256(xml.read_bytes()).hexdigest(),'format_xml_sha256':hashlib.sha256(enumfile.read_bytes()).hexdigest(),'stock_policy_sha256':hashlib.sha256(stock.read_bytes()).hexdigest(),'registers':len(regs),'scalar_leaf_arrays':'stride1 scalar types only; same usage/chip/protected/name policy as reg32','zero_only_mesa_resets':[hex(n) for n in sorted(zero_resets)],'fixed_mesa_initialization_values':{hex(at):hex(value) for at,(_,value,_) in fixed_inits.items()},'uncompressed_numeric_formats':sum(x[2]==1 for x in formats.values()),'compressed_formats':sum(x[2]>1 for x in formats.values()),'format_policy':'numeric uncompressed channel layouts and ETC/EAC, BCn, ASTC blocks; no planar/special encodings','chip':'A8XX','unknown_registers':'refused','hardware_verified':False},indent=2)+'\n')
print(f'Generated {len(regs)} documented A8XX render-register entries and {len(formats)} image formats')
