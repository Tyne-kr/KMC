#include <stdio.h>
#include <dlfcn.h>
#include <CoreFoundation/CoreFoundation.h>
typedef int (*C_t)(void); typedef CFArrayRef (*S_t)(int); typedef uint64_t (*A_t)(int);
static long long n(CFDictionaryRef d, CFStringRef k){ long long v=-1; CFNumberRef x=CFDictionaryGetValue(d,k); if(x&&CFGetTypeID(x)==CFNumberGetTypeID()) CFNumberGetValue(x,kCFNumberSInt64Type,&v); return v; }
int main(void){
  void*h=dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight",RTLD_LAZY);
  C_t c=(C_t)dlsym(h,"SLSMainConnectionID"); S_t s=(S_t)dlsym(h,"SLSCopyManagedDisplaySpaces"); A_t a=(A_t)dlsym(h,"SLSGetActiveSpace");
  int cid=c(); CFArrayRef ds=s(cid); printf("activeSpace=%llu displays=%ld\n",a(cid),(long)CFArrayGetCount(ds));
  for(CFIndex i=0;i<CFArrayGetCount(ds);i++){ CFDictionaryRef d=CFArrayGetValueAtIndex(ds,i);
    CFStringRef id=CFDictionaryGetValue(d,CFSTR("Display Identifier")); char b[256]={0}; if(id) CFStringGetCString(id,b,sizeof b,kCFStringEncodingUTF8);
    CFDictionaryRef cur=CFDictionaryGetValue(d,CFSTR("Current Space")); CFArrayRef sp=CFDictionaryGetValue(d,CFSTR("Spaces"));
    printf("display[%ld] id=%s current=%lld spaces=%ld:",(long)i,b,cur?n(cur,CFSTR("id64")):-1,sp?(long)CFArrayGetCount(sp):0L);
    for(CFIndex j=0;sp&&j<CFArrayGetCount(sp);j++){ CFDictionaryRef x=CFArrayGetValueAtIndex(sp,j); printf(" [%ld id=%lld type=%lld]",(long)j,n(x,CFSTR("id64")),n(x,CFSTR("type"))); }
    printf("\n"); }
  CFRelease(ds); return 0; }
