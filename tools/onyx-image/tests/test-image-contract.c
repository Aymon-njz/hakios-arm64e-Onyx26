/* SPDX-License-Identifier: MIT */
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
static int crossfs;
static int test_stat(const char *p,struct stat *s){int r=stat(p,s);if(!r&&crossfs&&strstr(p,"LaunchDaemons"))s->st_dev++;return r;}
#define stat(a,b) test_stat(a,b)
#include "../../../userland/userland/src/onyx_system_jobs.h"
static void write_marker(const char *root,const char *data){char p[512];snprintf(p,sizeof(p),"%s/usr/share/onyx/system-jobs-inline",root);FILE*f=fopen(p,"w");assert(f);fputs(data,f);fclose(f);}
int main(void){char root[]="/tmp/onyx-contract-XXXXXX";assert(mkdtemp(root));char p[512];const char *dirs[]={"usr","usr/share","usr/share/onyx","System","System/Library","System/Library/LaunchDaemons"};
for(unsigned i=0;i<sizeof(dirs)/sizeof(dirs[0]);i++){snprintf(p,sizeof(p),"%s/%s",root,dirs[i]);assert(!mkdir(p,0700));}
assert(!onyx_system_jobs_inline(root));write_marker(root,"wrong\n");assert(!onyx_system_jobs_inline(root));write_marker(root,"onyx-ios26-system-jobs-v1\n");assert(onyx_system_jobs_inline(root));crossfs=1;assert(!onyx_system_jobs_inline(root));crossfs=0;write_marker(root,"onyx-ios26-system-jobs-v1\nextra");assert(!onyx_system_jobs_inline(root));
snprintf(p,sizeof(p),"%s/usr/share/onyx/system-jobs-inline",root);unlink(p);for(int i=5;i>=0;i--){snprintf(p,sizeof(p),"%s/%s",root,dirs[i]);rmdir(p);}rmdir(root);
puts("PASS: exact contract and same-volume jobs accepted; missing/wrong/overlong/cross-volume contracts retain legacy behavior");return 0;}
