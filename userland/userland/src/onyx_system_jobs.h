/* SPDX-License-Identifier: MIT
 * A versioned, filesystem-verified contract between the image and early init.
 * Legacy images keep their bootstrap overlay. New images retain real system jobs.
 * Requires mini.h's POSIX declarations before inclusion. */
#ifndef ONYX_SYSTEM_JOBS_H
#define ONYX_SYSTEM_JOBS_H
static int onyx_system_jobs_inline(const char *root)
{
 static const char marker[]="onyx-ios26-system-jobs-v1\n";
 char path[256],bytes[sizeof(marker)];struct stat root_stat,jobs_stat,contract_stat;
 const char *suffix="/usr/share/onyx/system-jobs-inline";size_t n=strlen(root),m=strlen(suffix);
 if(n+m>=sizeof(path)||stat(root,&root_stat)!=0)return 0;
 memcpy(path,root,n);memcpy(path+n,suffix,m+1);
 if(stat(path,&contract_stat)!=0||contract_stat.st_dev!=root_stat.st_dev)return 0;
 int fd=open(path,O_RDONLY,0);if(fd<0)return 0;
 ssize_t got=read(fd,bytes,sizeof(bytes));close(fd);
 if(got!=(ssize_t)(sizeof(marker)-1)||memcmp(bytes,marker,sizeof(marker)-1)!=0)return 0;
 suffix="/System/Library/LaunchDaemons";m=strlen(suffix);
 if(n+m>=sizeof(path))return 0;
 memcpy(path+n,suffix,m+1);
 return stat(path,&jobs_stat)==0&&jobs_stat.st_dev==root_stat.st_dev;
}
#endif
