#import <Foundation/Foundation.h>
#include <assert.h>
extern NSDictionary *onyx_storage_capacity(NSDictionary *,uint64_t,uint64_t,uint64_t);
int main(void){@autoreleasepool{
 uint64_t data=68719476736ULL,available=67720073216ULL,system=10651942912ULL;
 NSDictionary *input=@{@"TotalDiskCapacity":@0,@"keep":@"native"};NSDictionary *r=onyx_storage_capacity(input,system,data,available);
 assert([[r objectForKey:@"TotalDiskCapacity"] unsignedLongLongValue]==system+data);assert([[r objectForKey:@"keep"] isEqual:@"native"]);
 assert([[r objectForKey:@"TotalDiskCapacity"] unsignedLongLongValue]-available==system+data-available);
 assert(onyx_storage_capacity(r,system,data,available)==r);
 assert(onyx_storage_capacity(input,UINT64_MAX,data,available)==input);
 assert(onyx_storage_capacity(input,system,data,data+1)==input);
 assert([[input objectForKey:@"TotalDiskCapacity"] intValue]==0);
 puts("PASS: unavailable capacity uses actual exposed volumes, preserves native keys/valid values, rejects overflow/inconsistent free, never modifies input");
}return 0;}
