#import <Foundation/Foundation.h>
#include <assert.h>
extern int onyx_register_mobile_system_apps(void);
static unsigned calls;static BOOL scanResult;
@interface OnyxMockRegistrationWorkspace : NSObject
+ (id)defaultWorkspace;
- (BOOL)_LSPrivateRebuildApplicationDatabasesForSystemApps:(BOOL)s internal:(BOOL)i user:(BOOL)u uid:(unsigned *)uid;
@end
@implementation OnyxMockRegistrationWorkspace
+ (id)defaultWorkspace{static id object;if(!object)object=[OnyxMockRegistrationWorkspace new];return object;}
- (BOOL)_LSPrivateRebuildApplicationDatabasesForSystemApps:(BOOL)s internal:(BOOL)i user:(BOOL)u uid:(unsigned *)uid{assert(s&&!i&&!u&&uid&&*uid==501);calls++;return scanResult;}
@end
int main(void){@autoreleasepool{
 assert(onyx_register_mobile_system_apps()==1&&calls==1);
 scanResult=YES;assert(onyx_register_mobile_system_apps()==0&&calls==2);
 puts("PASS: native scan targets mobile uid501, system-only flags, failure propagates, native success preserved");
}return 0;}
