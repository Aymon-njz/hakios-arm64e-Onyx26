#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
from pathlib import Path
import tempfile,plistlib,subprocess,sys,os
script=Path(__file__).resolve().parents[3]/'userland/userland/mkjobs.py'
with tempfile.TemporaryDirectory() as t:
 t=Path(t);root=t/'custom-extracted-root';jobs=root/'System/Library/LaunchDaemons';jobs.mkdir(parents=True);(root/'usr/libexec').mkdir(parents=True)
 for label in ['com.apple.dmd','com.apple.watchdogd']:
  exe='/usr/libexec/'+label;(root/exe.lstrip('/')).write_bytes(b'fixture')
  (jobs/(label+'.plist')).write_bytes(plistlib.dumps(dict(Label=label,ProgramArguments=[exe],MachServices={label:True})))
 for major in ['16','26']:
  out=t/major;out.mkdir();env=dict(os.environ,IOS_MAJOR=major,IOS='custom-name')
  subprocess.run([sys.executable,str(script),'--rest',str(root),str(out)],env=env,check=True,stdout=subprocess.DEVNULL)
  assert (out/'com.apple.dmd.plist').exists()==(major=='26')
  assert not (out/'com.apple.watchdogd.plist').exists()
 print('PASS: iOS26 dmd kept with custom extraction name; iOS16 policy and hardware watchdog exclusion retained')
