#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Independently verify preserved APFS file metadata/compressed payloads, not only a boot screenshot."""
from pathlib import Path
import argparse,hashlib,struct,sys,json
p=argparse.ArgumentParser();p.add_argument('--apfs-tools',type=Path,required=True);p.add_argument('--source',type=Path,required=True);p.add_argument('--image',type=Path,required=True);a=p.parse_args();sys.path.insert(0,str(a.apfs_tools));import apfs
oldc=apfs.Container(str(a.source));newc=apfs.Container(str(a.image));old=apfs.pick_volume(oldc,None);new=apfs.pick_volume(newc,None)
print('Indexing rebuilt image',flush=True);index={path:(fid,kind) for path,name,fid,kind in apfs.walk(new,apfs.ROOT_DIR_INO_NUM)}
def stream_hash(v,sid,size):
 h=hashlib.sha256();extents=v.extents(sid)
 for off in range(0,size,4<<20):
  n=min(4<<20,size-off);data=bytearray(n)
  for logical,length,physical in extents:
   lo=max(off,logical);hi=min(off+n,logical+length)
   if lo<hi and physical:
    delta=lo-logical;skip=delta%4096;b=v.c.blocks.raw(physical+delta//4096,(skip+hi-lo+4095)//4096);data[lo-off:hi-off]=b[skip:skip+hi-lo]
  h.update(data)
 return h.digest()
files=dirs=links=0
for path,name,fid,kind in apfs.walk(old,apfs.ROOT_DIR_INO_NUM):
 if path.startswith('/System/Library/LaunchDaemons/'):continue
 assert path in index,path
 before=old.inode(fid);after=new.inode(index[path][0]);assert (before.mode,before.owner,before.group)==(after.mode,after.owner,after.group),path
 if before.is_dir:dirs+=1;continue
 if before.is_link:assert before.symlink_target_bytes()==after.symlink_target_bytes(),path;links+=1;continue
 assert before.is_reg and after.is_reg,path;assert before.size==after.size,path
 hb=before.decmpfs;ha=after.decmpfs;assert hb==ha,path
 if hb and struct.unpack_from('<I',hb,4)[0]==4:
  fb,db=before.xattrs['com.apple.ResourceFork'];fa,da=after.xattrs['com.apple.ResourceFork'];assert fb==fa
  sb,nb=struct.unpack_from('<QQ',db);sa,na=struct.unpack_from('<QQ',da);assert nb==na
  assert stream_hash(old,sb,nb)==stream_hash(new,sa,na),path
 elif not hb and before.size:assert stream_hash(old,before.private_id,before.size)==stream_hash(new,after.private_id,after.size),path
 files+=1
 if files%10000==0:print('Verified files',files,flush=True)
assert new.lookup('/usr/share/onyx/system-jobs-inline');assert new.lookup('/System/Library/LaunchDaemons/com.apple.dmd.plist');assert new.lookup('/System/Library/LaunchDaemons/com.onyx.register-apps.plist')
print(json.dumps({'preserved_files_verified':files,'directories_verified':dirs,'symlinks_verified':links,'changed_scope':'launch jobs and image contract only','all_preserved_stored_payloads_hashed':True}),flush=True);oldc.close();newc.close()
