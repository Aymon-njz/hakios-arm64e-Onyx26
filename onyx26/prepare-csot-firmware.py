#!/usr/bin/env python3
"""Prepare local vendor firmware; no firmware is added to the kernel repository."""
from pathlib import Path
import hashlib, json, struct
p=Path(__file__).resolve().parent
EXPECTED='cbb267a2885d0c1e4eca6949b02ae68fc7d36c4cd1413ee2ef3c211b34560405'
def parse(b):
 if len(b)!=196608 or hashlib.sha256(b).hexdigest()!=EXPECTED:
  raise ValueError('Expected verified Onyx CSOT application firmware')
 u=lambda i:struct.unpack_from('<I',b,i)[0]
 end=u(0)
 if end<48 or end>len(b) or end%16 or b[32]&2 or b[40]&16:
  raise ValueError('Unsupported firmware header/cascade/overlay')
 if b[-3:]!=b'NVT' or b[-4096]+b[-4095]!=255:
  raise ValueError('Invalid firmware trailer/version')
 parts=[(u(0),u(4),u(8),u(24)),(u(12),u(16),u(20),u(28))]
 for i in range(48,end,16):
  dest,size,src,crc=struct.unpack_from('<IIII',b,i)
  if size:
   parts.append((src,dest,size,crc))
   # The stock non-cascade parser repeats this Header descriptor thereafter.
   if src<end:break
 for src,dest,size,crc in parts:
  if not size or src+size>=len(b) or not (dest+size<0x16000 or 0x20000<=dest and dest+size<0x34000):
   raise ValueError('Firmware partition outside allowed file/SRAM range')
 return parts
if __name__=='__main__':
 b=(p/'stock-306/verified-touch-files/novatek_nt38771_o10u_fw_csot.bin').read_bytes();parts=parse(b)
 text='/* Generated from local stock firmware. Do not distribute. */\n'
 text+='static const struct onyx_fw_part onyx_csot_parts[] = {\n'+''.join(' { %#x, %#x, %#x, %#x },\n'%x for x in parts)+'};\n'
 text+='static const uint8_t onyx_csot_fw[] = {\n'+''.join(','.join(hex(x) for x in b[i:i+24])+',\n' for i in range(0,len(b),24))+'};\n'
 out=p/'out/onyx_csot_firmware.inc'
 if not out.exists() or out.read_text()!=text:out.write_text(text)
 (p/'out/onyx_csot_firmware.json').write_text(json.dumps({'sha256':EXPECTED,'version':b[-4096],'parts':[dict(zip(['source','sram','size_minus_one','crc'],x)) for x in parts]},indent=2)+'\n')
 print('Prepared verified CSOT firmware,',len(parts),'partitions,',sum(x[2]+1 for x in parts),'SRAM bytes')
