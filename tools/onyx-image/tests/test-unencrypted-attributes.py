#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
from pathlib import Path
import subprocess,tempfile
repo=Path(__file__).resolve().parents[3]
s=(repo/'base/xnu/files/bsd/miscfs/apfs/apfs_vnops.c').read_text();start=s.index('\tif (am->am_vol.fs_flags & APFS_FS_UNENCRYPTED)');end=s.index('\n\t}',start)+3;body=s[start:end]
pre='#include <stdint.h>\n#include <assert.h>\n#define APFS_FS_UNENCRYPTED 1\n#define PROTECTION_CLASS_D 4\n#define VATTR_RETURN(v,k,n) ((v)->k=(n),(v)->supported=1)\nstruct mount{struct{uint64_t fs_flags;}am_vol;};struct attr{int va_dataprotect_class,supported;};\nstatic void query(struct mount*am,struct attr*vap){'
post='}\nint main(void){struct mount m={{0}};struct attr a={-1,0};query(&m,&a);assert(!a.supported&&a.va_dataprotect_class==-1);m.am_vol.fs_flags=1;query(&m,&a);assert(a.supported&&a.va_dataprotect_class==4);return 0;}\n'
with tempfile.TemporaryDirectory() as t:
 p=Path(t);(p/'test.c').write_text(pre+body+post);subprocess.run(['cc','-Wall','-Wextra','-Werror',str(p/'test.c'),'-o',str(p/'test')],check=True);subprocess.run([str(p/'test')],check=True)
print('PASS: actual APFS block reports None only for explicitly unencrypted volume; encrypted protection is not fabricated')
