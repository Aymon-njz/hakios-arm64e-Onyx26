#!/usr/bin/env python3
"""Extract configured Onyx GPU facts; no runtime capabilities are fabricated."""
from pathlib import Path
import re,json,hashlib
p=Path(__file__).resolve().parents[1];stock=p.parent/'onyx-sm8735-modules/qcom/opensource/graphics-kernel/adreno-gpulist.h'
dt=p/'deployment/k15-dada-worker/recovery-csot/onyx-recovery-fdt.dts'
s=stock.read_text();s=s[s.index('static const struct adreno_gen8_core adreno_gpu_core_gen8_6_0 ='):];s=s[:s.index('\n};')]
d=dt.read_text();gpu=d[d.index('qcom,kgsl-3d0@'):];gpu=gpu[:gpu.index('qcom,chipid')+70]
def prop(n):return int(re.search(re.escape(n)+r'\s*=\s*<(0x[0-9a-f]+)>',d)[1],16)
assert 'qcom,adreno-gpu-gen8-6-0' in d and prop('qcom,chipid')==0x44030000
bank=int(re.search(r'\.highest_bank_bit\s*=\s*(\d+)',s)[1]);channels=int(re.search(r'\.num_ddr_channels\s*=\s*(\d+)',s)[1]);assert bank==16 and channels==4
expr=re.search(r'\.gmem_size\s*=\s*\(([^)]+)\)',s)[1];sizes={'SZ_2M':2<<20,'SZ_256K':256<<10,'SZ_128K':128<<10};size=sum(sizes[t.strip()] for t in expr.split('+'))
facts={'chip_id':prop('qcom,chipid'),'gmem_bytes':size,'highest_bank_bit':bank,'ddr_channels':channels,'ubwc_configured_version':prop('qcom,ubwc-mode'),'ubwc_swizzle':prop('qcom,sde-ubwc-swizzle'),'minimum_access_bytes':prop('qcom,min-access-length')}
assert facts['ubwc_configured_version']==5 and facts['ubwc_swizzle']==6 and facts['minimum_access_bytes']==32
# Same exponent encoding as adreno_get_ahb_timeout_val (stock adreno.c).
hub=int(re.search(r'\.gmu_hub_clk_freq\s*=\s*(\d+)',s)[1]);noc=int(re.search(r'\.noc_timeout_us\s*=\s*(\d+)',s)[1])
cycles=(hub//1000000)*noc
if cycles&(cycles-1)==0:cycles-=1
exponent=cycles.bit_length()-1
assert 1000*(hub//1000000)<=1<<exponent and 0<exponent<=31
ahb=(stock.parent/'adreno.h').read_text();macro=re.search(r'^#define ADRENO_AHB_CNTL_DEFAULT (.*)$',ahb,re.M)[1]
assert re.fullmatch(r'\(BIT\(\d+\)(?: \| BIT\(\d+\))*\)',macro)
default=sum(1<<int(x) for x in re.findall(r'BIT\((\d+)\)',macro))
facts.update(gmu_hub_hz=hub,noc_timeout_us=noc,ahb_timeout_control=default|(exponent-1))
assert facts['ahb_timeout_control']==0x1b13
text='/* SPDX-License-Identifier: MIT\n * Configured board facts, not GPU execution/compression proof.\n * Generated from stock Gen8.6 catalog and captured Onyx recovery DT.\n * Swizzle uses the system-wide UBWC setting, corroborating Dada,\n * not Dada GPU size/channel counts. */\n'
for n,v in facts.items():text+=f'#define ONYX_GPU_BOARD_{n.upper()} 0x{v:x}u\n'
(p.parent/'onyx-ios26-dada-kernel/bsd/dev/onyx_gpu_device_generated.h').write_text(text)
(p/'graphics/reference/gen8-device-facts.json').write_text(json.dumps({'facts':facts,'stock_sha256':hashlib.sha256(stock.read_bytes()).hexdigest(),'recovery_dt_sha256':hashlib.sha256(dt.read_bytes()).hexdigest(),'scope':'configured board facts, HBB16 matches programmed core policy; no runtime UBWC claim','swizzle_source':'system-wide UBWC property in real recovery DT'},indent=2)+'\n')
print('Generated Onyx GPU configured device facts')
