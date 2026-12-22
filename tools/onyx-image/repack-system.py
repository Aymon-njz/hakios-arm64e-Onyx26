#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Derive a corrected read-only APFS image, preserving original compressed streams.
Avoid a second 10GB compression spool. Requires HakiOS apfs.py/mkapfs.py tools.
No phone access, firmware, Apple binaries, or filesystem writes to the source.
"""
from pathlib import Path
import argparse,hashlib,json,os,stat,struct,sys

def main():
 a=argparse.ArgumentParser(description=__doc__);a.add_argument('--apfs-tools',type=Path,required=True);a.add_argument('--source',type=Path,required=True);a.add_argument('--jobs',type=Path,required=True);a.add_argument('--contract',type=Path,required=True);a.add_argument('--output',type=Path,required=True);args=a.parse_args()
 sys.path.insert(0,str(args.apfs_tools));import apfs as rd;import mkapfs as mk
 # mkapfs's spool copy must be bounded for large unchanged streams.
 import inspect
 assert 'min(left, 4 << 20)' in inspect.getsource(mk.Container.write),'Apply mkapfs-stream-copy.patch first'
 assert args.source.resolve()!=args.output.resolve() and not args.output.exists()
 source=rd.Container(str(args.source));vol=rd.pick_volume(source,None)
 root=mk.Node('',stat.S_IFDIR|0o755);nodes={'':root};original={};root.original=vol.inode(rd.ROOT_DIR_INO_NUM)
 print('Reading source metadata',flush=True)
 for path,name,fid,kind in rd.walk(vol,rd.ROOT_DIR_INO_NUM):
  rel=path.lstrip('/');parent=rel.rsplit('/',1)[0] if '/' in rel else '';ino=vol.inode(fid)
  node=mk.Node(name,ino.mode);node.uid=ino.owner;node.gid=ino.group;node.original=ino
  if ino.is_link:node.target=ino.symlink_target_bytes()
  nodes[parent].children[name]=node;nodes[rel]=node
  if len(nodes)%50000==0:print('Metadata',len(nodes),flush=True)
 jobs=nodes['System/Library/LaunchDaemons'];jobs.children={p.name:mk.read_tree(str(p),p.name) for p in sorted(args.jobs.glob('*.plist'))}
 if 'usr/share/onyx' not in nodes:
  parent=nodes['usr/share'];parent.children['onyx']=mk.Node('onyx',stat.S_IFDIR|0o755);nodes['usr/share/onyx']=parent.children['onyx']
 nodes['usr/share/onyx'].children['system-jobs-inline']=mk.read_tree(str(args.contract),'system-jobs-inline')
 class SourceStreams:
  def __init__(self):self.streams={};self.token=0
  def add(self,ino,sid,size):
   self.token+=1;self.streams[self.token]=(ino.vol,ino.vol.extents(sid),size);return self.token
  def seek(self,token):self.current=self.streams[token];self.pos=0
  def read(self,n):
   assert n<=4<<20
   v,extents,size=self.current;n=min(n,size-self.pos);out=bytearray(n);end=self.pos+n
   for logical,length,physical in extents:
    lo=max(logical,self.pos);hi=min(logical+length,end)
    if lo<hi and physical:
     delta=lo-logical;skip=delta%4096;b=v.c.blocks.raw(physical+delta//4096,(skip+hi-lo+4095)//4096);out[lo-self.pos:hi-self.pos]=b[skip:skip+hi-lo]
   self.pos=end;return bytes(out)
 streams=SourceStreams()
 class ExistingVolume(mk.Volume):
  def collect(self):
   self.items=[];self.root.oid=mk.ROOT_DIR_INO
   def walk(node,path):
    for name in sorted(node.children):
     child=node.children[name];child.oid=self.new_oid();child.path=path+name;self.items.append((child,node.oid))
     if stat.S_ISDIR(child.mode):walk(child,child.path+'/')
   walk(self.root,'');self.data={};self.decmpfs={};self.inline={}
   for node,parent in self.items:
    if not stat.S_ISREG(node.mode):continue
    old=getattr(node,'original',None)
    if old is None:
     node.size=os.path.getsize(node.source)
     if node.size:self.data[node.oid]=('file',node.source,node.size)
     continue
    node.size=old.size
    assert not (set(old.xattrs)-{'com.apple.decmpfs','com.apple.ResourceFork'}),('unsupported attribute',node.path)
    header=old.decmpfs
    if header:
     magic,kind,size=struct.unpack_from('<IIQ',header);assert magic==mk.DECMPFS_MAGIC
     if kind==3:self.inline[node.oid]=header
     elif kind==4:
      flags,data=old.xattrs['com.apple.ResourceFork'];assert flags&rd.XATTR_DATA_STREAM
      sid,size=struct.unpack_from('<QQ',data);new_sid=self.new_oid();self.data[new_sid]=('spool',streams.add(old,sid,size),size);self.decmpfs[node.oid]=(header,new_sid)
     else:raise ValueError('Unsupported compression '+str(kind))
    elif node.size:self.data[node.oid]=('spool',streams.add(old,old.private_id,node.size),node.size)
 volume=ExistingVolume(0,'System',root,True,1793836800*1000000000,streams,[]);container=mk.Container([volume],256,args.output.name)
 print('Laying out corrected image',flush=True);container.layout();print('Writing',container.block_count*4096,'bytes',flush=True);container.write(str(args.output));source.close()
 with args.output.open('rb') as f:digest=hashlib.file_digest(f,'sha256').hexdigest()
 report={'source':str(args.source),'output':str(args.output),'bytes':args.output.stat().st_size,'sha256':digest,'jobs':len(jobs.children),'compressed_streams_preserved':True,'phone_written':False}
 args.output.with_suffix('.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
if __name__=='__main__':main()
