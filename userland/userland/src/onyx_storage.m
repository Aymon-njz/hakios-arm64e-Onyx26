/* SPDX-License-Identifier: MIT
 * Fallback for unavailable Apple physical-media capacity on this plaintext
 * development port. All values come from the actual exposed filesystems.
 */
#import <Foundation/Foundation.h>
#include <sys/mount.h>
#include <stdint.h>
#include <stdio.h>
#include <limits.h>
#import <objc/runtime.h>
extern CFTypeRef MGCopyAnswer(CFStringRef key);
NSDictionary *onyx_storage_capacity(NSDictionary *original,uint64_t systemTotal,uint64_t dataTotal,uint64_t dataAvailable)
{
 if(!dataTotal||dataAvailable>dataTotal||systemTotal>UINT64_MAX-dataTotal)return original;
 uint64_t combined=systemTotal+dataTotal;
 if(combined>INT64_MAX)return original;
 id value=[original objectForKey:@"TotalDiskCapacity"];
 if([value isKindOfClass:objc_getClass("NSNumber")]&&[value longLongValue]>0&&[value unsignedLongLongValue]>=dataAvailable)return original;
 NSMutableDictionary *result=original?[[original mutableCopy] autorelease]:(NSMutableDictionary *)[objc_getClass("NSMutableDictionary") dictionary];
 [result setObject:[objc_getClass("NSNumber") numberWithUnsignedLongLong:combined] forKey:@"TotalDiskCapacity"];
 [result setObject:[objc_getClass("NSNumber") numberWithUnsignedLongLong:dataTotal] forKey:@"TotalDataCapacity"];
 [result setObject:[objc_getClass("NSNumber") numberWithUnsignedLongLong:systemTotal] forKey:@"TotalSystemCapacity"];
 [result setObject:[objc_getClass("NSNumber") numberWithUnsignedLongLong:dataAvailable] forKey:@"AmountDataAvailable"];
 fprintf(stderr,"onyx-storage: invalid native TotalDiskCapacity=%s; exposed system=%llu data=%llu available=%llu total=%llu\n",value?[[value description] UTF8String]:"missing",(unsigned long long)systemTotal,(unsigned long long)dataTotal,(unsigned long long)dataAvailable,(unsigned long long)combined);
 return result;
}
#ifndef ONYX_STORAGE_TEST
static CFTypeRef storageAnswer(CFStringRef key)
{
 CFTypeRef native=MGCopyAnswer(key);
 if(!key||CFGetTypeID(key)!=CFStringGetTypeID()||(!CFEqual(key,CFSTR("DiskUsage"))&&!CFEqual(key,CFSTR("uyejyEdaxNWSRQQwHmXz1A"))))return native;
 if(native&&CFGetTypeID(native)!=CFDictionaryGetTypeID())return native;
 struct statfs system,data;if(statfs("/",&system)||statfs("/private/var",&data))return native;
 if(!system.f_bsize||!data.f_bsize||system.f_blocks>UINT64_MAX/system.f_bsize||data.f_blocks>UINT64_MAX/data.f_bsize||data.f_bavail>data.f_blocks)return native;
 @autoreleasepool {
  NSDictionary *result=onyx_storage_capacity((NSDictionary *)native,system.f_blocks*system.f_bsize,data.f_blocks*data.f_bsize,data.f_bavail*data.f_bsize);
  if(result==(id)native)return native;
  CFTypeRef replacement=CFRetain((CFTypeRef)result);if(native)CFRelease(native);return replacement;
 }
}
__attribute__((used)) static const struct {const void *replacement,*original;} interposers[] __attribute__((section("__DATA,__interpose")))={{(const void *)storageAnswer,(const void *)MGCopyAnswer}};
#endif
