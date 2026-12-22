#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
from pathlib import Path
import argparse,subprocess,tempfile,sys,os
p=argparse.ArgumentParser();p.add_argument('--apfs-tools',type=Path,required=True);a=p.parse_args();sys.path.insert(0,str(a.apfs_tools));import apfs
script=Path(__file__).resolve().parents[1]/'repack-system.py'
with tempfile.TemporaryDirectory() as t:
 t=Path(t);root=t/'root';(root/'System/Library/LaunchDaemons').mkdir(parents=True);(root/'usr/share').mkdir(parents=True);(root/'Applications/Test.app').mkdir(parents=True)
 files={'Applications/Test.app/binary':os.urandom(2<<20),'Applications/Test.app/large-compressed':b'repeat-me'*200000,'Applications/Test.app/inline':b'x'*100,'Applications/Test.app/empty':b''}
 for name,data in files.items():(root/name).write_bytes(data)
 (root/'Applications/Test.app/link').symlink_to('binary');(root/'System/Library/LaunchDaemons/old.plist').write_bytes(b'old')
 jobs=t/'jobs';jobs.mkdir();(jobs/'new.plist').write_bytes(b'new');contract=t/'contract';contract.write_text('onyx-ios26-system-jobs-v1\n')
 source=t/'source.apfs';out=t/'new.apfs'
 subprocess.run([sys.executable,str(a.apfs_tools/'mkapfs.py'),'-z','-o',str(source),'System='+str(root)],check=True,stdout=subprocess.DEVNULL)
 subprocess.run([sys.executable,str(script),'--apfs-tools',str(a.apfs_tools),'--source',str(source),'--jobs',str(jobs),'--contract',str(contract),'--output',str(out)],check=True,stdout=subprocess.DEVNULL)
 c=apfs.Container(str(out));v=apfs.pick_volume(c,None)
 for name,data in files.items():assert v.inode(v.lookup('/'+name)[0]).contents()==data,name
 assert v.inode(v.lookup('/Applications/Test.app/link')[0]).symlink_target_bytes()==b'binary'
 assert not v.lookup('/System/Library/LaunchDaemons/old.plist');assert v.inode(v.lookup('/System/Library/LaunchDaemons/new.plist')[0]).contents()==b'new'
 assert v.inode(v.lookup('/usr/share/onyx/system-jobs-inline')[0]).contents()==contract.read_bytes();c.close()
 print('PASS: unchanged plain/resource-compressed/inline/empty files and symlink preserved; intended jobs replaced; contract verified')
