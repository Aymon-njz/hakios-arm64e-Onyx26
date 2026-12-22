/* Native system-app registration, requested by the owner of this development
 * installation. Operates on mobile's registry; does not change icon layout. */
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#import <objc/message.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <notify.h>
#include <dlfcn.h>
#include <sys/mount.h>
#include <mach-o/loader.h>
#include <ptrauth.h>
#include <stdint.h>
#include <string.h>
static void saveStatus(const char *text)
{
 char line[8192];struct timespec now={0};clock_gettime(CLOCK_MONOTONIC,&now);
 snprintf(line,sizeof(line),"apps-v242 pid=%d uid=%d uptime=%lld.%03ld %s",getpid(),geteuid(),(long long)now.tv_sec,now.tv_nsec/1000000,text);
 fprintf(stderr,"onyx-register: %s\n",line);
#ifndef ONYX_REGISTER_TEST
 FILE *f=fopen("/private/var/mobile/Library/Logs/OnyxApps.session-status","a");
 if(f){fprintf(f,"%s\n",line);fflush(f);fsync(fileno(f));fclose(f);}
#endif
}
#ifndef ONYX_REGISTER_TEST
static void reportStorage(void)
{
 FILE *f=fopen("/private/var/mobile/Library/Logs/OnyxStorage.session-status","w");
 if(!f)return;
 const char *paths[]={"/","/private/var","/private/var/mobile"};
 for(unsigned i=0;i<3;i++){
  struct statfs st;if(statfs(paths[i],&st)){fprintf(f,"%s statfs error=%d\n",paths[i],errno);continue;}
  fprintf(f,"%s fs=%s bsize=%u blocks=%llu free=%llu available=%llu total_bytes=%llu free_bytes=%llu\n",paths[i],st.f_fstypename,st.f_bsize,(unsigned long long)st.f_blocks,(unsigned long long)st.f_bfree,(unsigned long long)st.f_bavail,(unsigned long long)st.f_blocks*st.f_bsize,(unsigned long long)st.f_bavail*st.f_bsize);
  NSError *error=nil;NSDictionary *attrs=[[objc_getClass("NSFileManager") defaultManager] attributesOfFileSystemForPath:[objc_getClass("NSString") stringWithUTF8String:paths[i]] error:&error];
  fprintf(f,"Foundation %s size=%s free=%s error=%s\n",paths[i],[[[attrs objectForKey:NSFileSystemSize] description] UTF8String],[[[attrs objectForKey:NSFileSystemFreeSize] description] UTF8String],error?[[error description] UTF8String]:"none");
 }
 fflush(f);fsync(fileno(f));fclose(f);
}
/* Private native registration ABI verified against this UUID only. No symbol
 * rebinding or executable code patching. Refuse any other runtime version. */
static void registerWithNativeError(const char *name)
{
 Class cls=objc_getClass("LSApplicationWorkspace");Method m=class_getInstanceMethod(cls,sel_registerName("registerApplication:"));
 Dl_info info;if(!m||!dladdr((const void *)ptrauth_strip(method_getImplementation(m),ptrauth_key_function_pointer),&info)||!info.dli_fbase)return;
 const struct mach_header_64 *header=info.dli_fbase;const unsigned char uuid[]={0xff,0x03,0xf7,0xe0,0xc8,0x08,0x30,0xb3,0x84,0x02,0x40,0x27,0x4e,0x66,0x67,0x12};
 if(header->magic!=MH_MAGIC_64||header->sizeofcmds>65536||header->ncmds>512)return;
 const uint8_t *at=(const uint8_t *)(header+1),*end=at+header->sizeofcmds;int matched=0;
 for(unsigned i=0;i<header->ncmds;i++){
  if(at+sizeof(struct load_command)>end)return;const struct load_command *lc=(const void *)at;
  if(lc->cmdsize<sizeof(*lc)||lc->cmdsize>(size_t)(end-at))return;
  if(lc->cmd==LC_UUID&&lc->cmdsize==sizeof(struct uuid_command))matched=memcmp(((const struct uuid_command *)lc)->uuid,uuid,16)==0;
  at+=lc->cmdsize;
 }
 if(!matched){saveStatus("native registration NSError path withheld: CoreServices UUID mismatch");return;}
 uintptr_t address=(uintptr_t)header+0x159e20;
 BOOL (*native)(void *,id,uint32_t,id,id*)=ptrauth_sign_unauthenticated((void *)address,ptrauth_key_function_pointer,0);
 NSString *path=[@"/Applications" stringByAppendingPathComponent:[objc_getClass("NSString") stringWithFormat:@"%s.app",name]];
 NSURL *url=[objc_getClass("NSURL") fileURLWithPath:path isDirectory:YES];NSError *error=nil;
 BOOL result=native(NULL,url,0x08000000,NULL,&error);
 char line[4096];snprintf(line,sizeof(line),"native registration %s accepted=%d NSError=%s userInfo=%s",name,result,error?[[error description] UTF8String]:"none",error?[[[error userInfo] description] UTF8String]:"none");saveStatus(line);
}
#endif
/* Match the native FSNode path used by LSRegisterURL, preserving NSError. */
#ifndef ONYX_REGISTER_TEST
static void inspectNativeBundle(const char *name)
{
 @try {
  Class cls=objc_getClass("FSNode");SEL init=sel_registerName("initWithURL:flags:error:");
  Method method=class_getInstanceMethod(cls,init);
  if(!method||method_getNumberOfArguments(method)!=5){saveStatus("FSNode diagnostic ABI unavailable");return;}
  char *types[4]={method_copyReturnType(method),method_copyArgumentType(method,2),method_copyArgumentType(method,3),method_copyArgumentType(method,4)};
  int ok=types[0]&&types[0][0]=='@'&&types[1]&&types[1][0]=='@'&&types[2]&&(types[2][0]=='Q'||types[2][0]=='I')&&types[3]&&types[3][0]=='^'&&types[3][1]=='@';
  char flagsType=types[2]?types[2][0]:0;for(unsigned i=0;i<4;i++)free(types[i]);if(!ok){saveStatus("FSNode diagnostic ABI rejected");return;}
  NSString *path=[@"/Applications" stringByAppendingPathComponent:[objc_getClass("NSString") stringWithFormat:@"%s.app",name]];
  NSURL *url=[objc_getClass("NSURL") fileURLWithPath:path isDirectory:YES];NSError *error=nil;
  id object=[cls alloc];
  object=flagsType=='Q'?((id(*)(id,SEL,id,unsigned long long,id*))objc_msgSend)(object,init,url,0,&error):((id(*)(id,SEL,id,unsigned,id*))objc_msgSend)(object,init,url,0,&error);
  char line[2048];snprintf(line,sizeof(line),"bundle %s FSNode=%s error=%s",name,object?"created":"nil",error?[[error description] UTF8String]:"none");saveStatus(line);
  if(object)for(NSString *selectorName in @[@"bundleInfoDictionaryWithError:",@"bundleIdentifierWithError:"]){
   SEL selector=sel_registerName([selectorName UTF8String]);Method query=class_getInstanceMethod(object_getClass(object),selector);
   if(!query||method_getNumberOfArguments(query)!=3)continue;
   char *r=method_copyReturnType(query),*e=method_copyArgumentType(query,2);int valid=r&&r[0]=='@'&&e&&e[0]=='^'&&e[1]=='@';free(r);free(e);if(!valid)continue;
   error=nil;id result=((id(*)(id,SEL,id*))objc_msgSend)(object,selector,&error);
   snprintf(line,sizeof(line),"bundle %s query=%s result=%s error=%s",name,[selectorName UTF8String],result?"present":"nil",error?[[error description] UTF8String]:"none");saveStatus(line);
  }
  [object release];
 }@catch(NSException *exception){saveStatus([[exception description] UTF8String]);}
}
#endif
/* Verify native records, rather than interpreting a successful registration
 * request as proof that SpringBoard can launch an application. */
static BOOL proxyVerified(NSString *identifier, NSString *path)
{
 Class cls=objc_getClass("LSApplicationProxy");SEL factory=sel_registerName("applicationProxyForIdentifier:");
 Method method=class_getClassMethod(cls,factory);if(!method||method_getNumberOfArguments(method)!=3)return NO;
 char *type=method_copyReturnType(method);BOOL valid=type&&type[0]=='@';free(type);if(!valid)return NO;
 id proxy=((id(*)(id,SEL,id))objc_msgSend)(cls,factory,identifier);if(!proxy)return NO;
 SEL installed=sel_registerName("isInstalled");method=class_getInstanceMethod(object_getClass(proxy),installed);
 if(!method||method_getNumberOfArguments(method)!=2)return NO;
 type=method_copyReturnType(method);valid=type&&(type[0]=='B'||type[0]=='c');free(type);
 if(!valid||!((BOOL(*)(id,SEL))objc_msgSend)(proxy,installed))return NO;
 SEL url=sel_registerName("bundleURL");method=class_getInstanceMethod(object_getClass(proxy),url);
 if(!method||method_getNumberOfArguments(method)!=2)return NO;
 type=method_copyReturnType(method);valid=type&&type[0]=='@';free(type);if(!valid)return NO;
 id location=((id(*)(id,SEL))objc_msgSend)(proxy,url);
 if(![location isKindOfClass:objc_getClass("NSURL")])return NO;
 return [[[location path] stringByResolvingSymlinksInPath] isEqualToString:[path stringByResolvingSymlinksInPath]];
}
static void applicationChange(void)
{
 notify_post("com.apple.mobile.application_installed");
 saveStatus("application change notification posted");
}
int onyx_register_system_bundle_dictionaries(id workspace, NSString *root)
{
 SEL selector=sel_registerName("registerApplicationDictionary:");
 Method method=class_getInstanceMethod(object_getClass(workspace),selector);
 if(!method||method_getNumberOfArguments(method)!=3){saveStatus("dictionary registration method unavailable");return 1;}
 char *r=method_copyReturnType(method),*a=method_copyArgumentType(method,2);
 BOOL valid=r&&(r[0]=='B'||r[0]=='c')&&a&&a[0]=='@';free(r);free(a);
 if(!valid){saveStatus("dictionary registration ABI rejected");return 1;}
 NSFileManager *fm=[objc_getClass("NSFileManager") defaultManager];NSError *error=nil;
 NSArray *names=[fm contentsOfDirectoryAtPath:root error:&error];
 if(!names){saveStatus(error?[[error description] UTF8String]:"Applications directory unavailable");return 1;}
 /* Core user apps precede view services/posters. Register idempotently;
  * querying native proxies must not gate registration of the other apps. */
 NSArray *primary=@[@"Preferences.app",@"MobileSlideShow.app",@"MobileSafari.app",@"Music.app",@"MobileMail.app",@"MobileSMS.app",@"MobileAddressBook.app",@"MobileCal.app",@"MobileNotes.app",@"Calculator.app",@"Camera.app",@"AppStore.app",@"Maps.app",@"MobileTimer.app",@"Reminders.app",@"Weather.app"];
 NSMutableArray *ordered=[NSMutableArray array];
 for(NSString *name in primary)if([names containsObject:name])[ordered addObject:name];
 for(NSString *name in [names sortedArrayUsingSelector:@selector(compare:)])if(![ordered containsObject:name])[ordered addObject:name];
 unsigned submitted=0,accepted=0,rejected=0,skipped=0,verified=0,already=0;
 NSMutableArray *verifyPaths=[NSMutableArray array],*verifyIdentifiers=[NSMutableArray array];
 saveStatus("application directory enumeration and ordering complete");
 for(NSString *name in ordered){@autoreleasepool{
  if(![[name pathExtension] isEqualToString:@"app"])continue;
  NSString *path=[root stringByAppendingPathComponent:name];
  if(![[path stringByResolvingSymlinksInPath] isEqualToString:path]){saveStatus([[NSString stringWithFormat:@"skipped noncanonical path %@ -> %@",path,[path stringByResolvingSymlinksInPath]] UTF8String]);skipped++;continue;}
  NSDictionary *info=[NSDictionary dictionaryWithContentsOfFile:[path stringByAppendingPathComponent:@"Info.plist"]];
  NSString *identifier=info[@"CFBundleIdentifier"],*executable=info[@"CFBundleExecutable"];
  if(![identifier isKindOfClass:[NSString class]]||![identifier length]||![executable isKindOfClass:[NSString class]]||![executable length]||![[executable lastPathComponent] isEqualToString:executable]||![fm isExecutableFileAtPath:[path stringByAppendingPathComponent:executable]]){skipped++;continue;}
  saveStatus([[NSString stringWithFormat:@"registration begin bundle=%@ path=%@",identifier,path] UTF8String]);
  NSMutableDictionary *record=[info mutableCopy];record[@"Path"]=path;record[@"ApplicationType"]=@"System";record[@"IsPlaceholder"]=@NO;record[@"IsContainerized"]=@NO;
  BOOL result=((BOOL(*)(id,SEL,id))objc_msgSend)(workspace,selector,record);[record release];
  submitted++;if(result)accepted++;else rejected++;
  if(result){[verifyPaths addObject:path];[verifyIdentifiers addObject:identifier];}
  char line[1024];snprintf(line,sizeof(line),"bundle=%s accepted=%d verification=deferred",[identifier UTF8String],result);saveStatus(line);
  if(result && ([primary containsObject:name]||accepted%16==0))applicationChange();
 }}
 if(accepted||already)applicationChange();
 /* LSApplicationProxy can synchronously contact lsd. Do not gate the next
  * registration or installation notification on that round trip. */
 saveStatus("all bundle registration requests returned; verification begins");
 for(NSUInteger i=0;i<[verifyPaths count];i++){
  saveStatus([[NSString stringWithFormat:@"verification begin bundle=%@",verifyIdentifiers[i]] UTF8String]);
  BOOL installed=proxyVerified(verifyIdentifiers[i],verifyPaths[i]);if(installed)verified++;
  saveStatus([[NSString stringWithFormat:@"verification returned bundle=%@ installed=%d",verifyIdentifiers[i],installed] UTF8String]);
 }
 char line[512];snprintf(line,sizeof(line),"registration complete submitted=%u accepted=%u already_verified=%u rejected=%u skipped=%u verified=%u; no database rebuild requested; Home Screen verification still required",submitted,accepted,already,rejected,skipped,verified);saveStatus(line);
 return verified && !rejected && verified==submitted+already?0:1;
}
int onyx_register_mobile_system_apps(void)
{
#ifdef ONYX_REGISTER_TEST
 Class cls=objc_getClass("OnyxMockRegistrationWorkspace");
#else
 if(geteuid()!=501){saveStatus("refusing registration: mobile user session required");return 1;}
 if(!dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices",RTLD_LAZY|RTLD_GLOBAL)){saveStatus("CoreServices framework failed to load");return 1;}
 Class cls=objc_getClass("LSApplicationWorkspace");
#endif
 SEL factory=sel_registerName("defaultWorkspace");Method method=class_getClassMethod(cls,factory);
 if(!method||method_getNumberOfArguments(method)!=2){saveStatus("workspace unavailable");return 1;}
 char *type=method_copyReturnType(method);BOOL valid=type&&type[0]=='@';free(type);if(!valid)return 1;
 id workspace=((id(*)(id,SEL))objc_msgSend)(cls,factory);
 saveStatus("begin prioritized native bundle registration; mobile uid501; no global rebuild");
 return onyx_register_system_bundle_dictionaries(workspace,@"/Applications");
}
#ifndef ONYX_REGISTER_TEST
extern int onyx_repair_empty_dock(NSString *);
int main(int argc,char **argv)
{
 if(argc==2&&!strcmp(argv[1],"--repair-dock")){
  if(geteuid()==0&&(setgid(501)||setuid(501)))return 1;
  if(geteuid()!=501)return 1;
  @autoreleasepool{return onyx_repair_empty_dock(@"/private/var/mobile/Library/SpringBoard/IconState.plist");}
 }

 saveStatus("main entered: launchd-managed registration utility");
 /* Run in mobile's launchd user session. Let lsd and installd establish
  * their endpoints before registering bundles and requesting the uid501 scan. */
 struct timespec delay={15,0},left;while(nanosleep(&delay,&left)<0&&errno==EINTR)delay=left;
 @autoreleasepool{@try{reportStorage();return onyx_register_mobile_system_apps();}@catch(NSException *e){saveStatus([[e description] UTF8String]);return 1;}}
}
#endif
