#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <string.h>
#include "vendor/minhook/include/MinHook.h"

/* Exact BH6 1.0.6.165 only. Host verifies hash before injection. */
typedef struct { WORD buttons; BYTE lt,rt; SHORT lx,ly,rx,ry; } GAMEPAD;
typedef struct { DWORD packet; GAMEPAD pad; } STATE;
typedef DWORD (WINAPI *GETSTATE)(DWORD,STATE*);
/* GCC 3.4 lacks thiscall: fastcall with a dummy EDX argument has the same
   ECX self and zero stack arguments as this particular thiscall target. */
typedef void (__attribute__((fastcall)) *PADUPDATE)(void*,void*);
typedef void (__attribute__((fastcall)) *CONVERT)(void*,void*,void*);
typedef DWORD (__attribute__((fastcall)) *REMAP)(void*,void*,DWORD);
typedef struct {
 DWORD magic,version,enabled,source,index,stop,ready,error;
 DWORD callbacks,routed,active,connected,pulseUntil,restored,filtered;
 DWORD p1,partner,entityMode,actorMode,padMode;
 float p1pos[3],partnerpos[3];
 DWORD nativeButtons;
 float nativeAxes[4];
 DWORD packet;
 DWORD physicalButtons,physicalLT,physicalRT,engineRaw,engineMapped;
 DWORD p1HP,partnerHP,actionToken,p1ActionToken,weaponPointer; /* legacy label: +0x3324 is uCameraCtrl, NOT a weapon */
} SHARED;
static SHARED *s;
static DWORD base;
static PADUPDATE originalPad;
static GETSTATE physicalState;
static GETSTATE previousState;
static volatile LONG inHook;
static volatile LONG accepting;
static void **iat;
static void *savedIat;
static HANDLE mapping;
static BYTE shadow[0x2d8];
static CONVERT convert;
static REMAP remap;
static DWORD rd(DWORD a){return *(DWORD*)a;}
static int valid(DWORD a,DWORD n){
 MEMORY_BASIC_INFORMATION m;
 if(!a || !VirtualQuery((void*)a,&m,sizeof(m)))return 0;
 return m.State==MEM_COMMIT && !(m.Protect&(PAGE_NOACCESS|PAGE_GUARD)) && a+n>=a && a+n<=(DWORD)m.BaseAddress+m.RegionSize;
}
static int scene(DWORD *p1,DWORD *partner,DWORD *actor,DWORD *pad){
 DWORD table=rd(base+0x13c6468);
 if(!valid(table,0x44))return 0;
 *p1=rd(table+0x24); *partner=rd(table+0x28);
 if(!valid(*p1,0x5180)||!valid(*partner,0x5180))return 0;
 if(*(short*)(*p1+0xf10)<=0||*(short*)(*partner+0xf10)<=0)return 0;
 if(rd(*p1+0x4e90)!=0||rd(*partner+0x4e90)!=1)return 0;
 *actor=rd(*partner+0x4e50);
 if(!valid(*actor,0x1000)||rd(*actor+0x40)!=*partner||rd(*actor+0x474)!=1)return 0;
 *pad=*actor+0xce0;
 return rd(*pad)==base+0x12a8f6c && rd(*pad+8)==2;
}
static DWORD WINAPI filteredState(DWORD index,STATE *state){
 DWORD p1,p2,actor,pad;
 if(accepting && s && s->enabled && s->source==0 && index==s->index && scene(&p1,&p2,&actor,&pad)){
  InterlockedIncrement((LONG*)&s->filtered);
  if(state)ZeroMemory(state,sizeof(*state));
  return ERROR_DEVICE_NOT_CONNECTED;
 }
 return previousState(index,state);
}
static float axis(SHORT x){return x<0?(float)x/32768.0f:(float)x/32767.0f;}
static void polar(float x,float y,float dead,float *angle,float *mag){
 float len=(float)sqrt(x*x+y*y);
 if(len<dead){*angle=0;*mag=0;return;}
 *angle=(float)(-atan2(x,y)*57.29577951308232);
 *mag=(len-dead)/(1-dead);if(*mag>1)*mag=1;
}
static void __attribute__((fastcall)) hookedPad(void *self,void *unused){
 DWORD p1,p2,actor,pad,buttons=0; STATE st; DWORD backup[7];float axes[6];int route=0;
 InterlockedIncrement(&inHook);
 if(s)InterlockedIncrement((LONG*)&s->callbacks);
 if(accepting && s && s->enabled && scene(&p1,&p2,&actor,&pad) && (DWORD)self==pad){
  ZeroMemory(&st,sizeof(st));
  if(s->source==0){
   s->connected=physicalState(s->index,&st)==ERROR_SUCCESS;
   if(s->connected){
    /* Use native bindings and converters on a private device copy. */
    memcpy(shadow+0x2a8,&st,sizeof(st));
    convert((void*)rd(base+0x14648e8),0,shadow);
    s->engineRaw=rd((DWORD)shadow+0x15c);
    buttons=remap(self,0,s->engineRaw);s->engineMapped=buttons;
    s->physicalButtons=st.pad.buttons;s->physicalLT=st.pad.lt;s->physicalRT=st.pad.rt;
    polar(axis(st.pad.lx),axis(st.pad.ly),0.24f,&axes[0],&axes[2]);
    polar(axis(st.pad.rx),axis(st.pad.ry),0.265f,&axes[1],&axes[3]);
    axes[4]=(float)st.pad.lt/255;axes[5]=(float)st.pad.rt/255;route=1;
   }
  }else if(s->source==1 && (LONG)(s->pulseUntil-GetTickCount())>0){
   ZeroMemory(axes,sizeof(axes));axes[0]=0;axes[2]=0.45f;route=1;
  }
  if(route){
   memcpy(backup,(void*)(pad+0x10),sizeof(backup));
   *(DWORD*)(pad+0x10)=buttons;
   memcpy((void*)(pad+0x14),axes,sizeof(axes));
   s->p1=p1;s->partner=p2;s->entityMode=rd(p2+0x4e90);s->actorMode=rd(actor+0x474);s->padMode=rd(pad+8);
   s->packet=st.packet;InterlockedIncrement((LONG*)&s->routed);
  }
 }
 originalPad(self,0);
 if(route){
  /* Restore AI-generated source fields after the native reader consumed this frame. */
  memcpy((void*)(pad+0x10),backup,sizeof(backup));
  memcpy(s->p1pos,(void*)(p1+0x50),12);memcpy(s->partnerpos,(void*)(p2+0x50),12);
  s->nativeButtons=rd(pad+0x1dc);memcpy(s->nativeAxes,(void*)(pad+0x1c4),16);
  s->p1HP=*(unsigned short*)(p1+0xf10);s->partnerHP=*(unsigned short*)(p2+0xf10);
  s->actionToken=rd(p2+0xf58);s->p1ActionToken=rd(p1+0xf58);s->weaponPointer=rd(p2+0x3324);
 }
 if(s)s->active=route;
 InterlockedDecrement(&inHook);
}
static DWORD WINAPI worker(void *unused){
 char name[80];DWORD old;MH_STATUS status;
 wsprintfA(name,"Local\\RE6PartnerCombat_%lu",GetCurrentProcessId());
 mapping=CreateFileMappingA(INVALID_HANDLE_VALUE,0,PAGE_READWRITE,0,sizeof(SHARED),name);
 if(!mapping)return 1;
 s=(SHARED*)MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(SHARED));if(!s)return 2;
 ZeroMemory(s,sizeof(*s));s->magic=0x52364332;s->version=2;
 base=(DWORD)GetModuleHandleA(0);
 if(!valid(base+0x997640,9)||memcmp((void*)(base+0x997640),"\x83\xec\x1c\x0f\x57\xc9\x56\x8b\xf1",9)){s->error=10;return 10;}
 physicalState=(GETSTATE)GetProcAddress(LoadLibraryA("xinput1_3.dll"),"XInputGetState");
 if(!physicalState){s->error=11;return 11;}
 {DWORD manager=rd(base+0x14648e8),i;int found=0;
  if(!valid(manager,0x2dd0)){s->error=20;return 20;}
  for(i=0;i<16;i++){
   BYTE *device=(BYTE*)(manager+0x3c+i*0x2d8);
   if(device[7]==4 && *(DWORD*)(device+0x10)==0){memcpy(shadow,device,sizeof(shadow));found=1;break;}
  }
  if(!found){s->error=21;return 21;}
 }
 convert=(CONVERT)(base+0xb3e4e0);remap=(REMAP)(base+0x996740);
 if(memcmp((void*)convert,"\x83\xec\x14\x53\x55\x56",6)||memcmp((void*)remap,"\x8b\x44\x24\x04\x33\xd2",6)){s->error=22;return 22;}
 iat=(void**)(base+0x13b6910);
 /* Resolve delayed import before saving it; preserve an existing FusionFix hook. */
 {STATE warmup;((GETSTATE)*iat)(0,&warmup);}
 savedIat=*iat;previousState=(GETSTATE)savedIat;
 if(MH_Initialize()!=MH_OK){s->error=12;return 12;}
 status=MH_CreateHook((void*)(base+0x997640),hookedPad,(void**)&originalPad);
 if(status!=MH_OK){s->error=100+status;return s->error;}
 if(MH_EnableHook((void*)(base+0x997640))!=MH_OK){s->error=13;return 13;}
 if(!VirtualProtect(iat,4,PAGE_READWRITE,&old)){s->error=14;MH_DisableHook((void*)(base+0x997640));return 14;}
 InterlockedExchangePointer(iat,filteredState);VirtualProtect(iat,4,old,&old);
 accepting=1;s->ready=1;
 while(!s->stop)Sleep(20);
 accepting=0;s->enabled=0;
 /* No unload: the library remains dormant until process exit, avoiding callback races. */
 if(VirtualProtect(iat,4,PAGE_READWRITE,&old)){
  if(*iat==filteredState)InterlockedExchangePointer(iat,savedIat);
  VirtualProtect(iat,4,old,&old);
 }
 MH_DisableHook((void*)(base+0x997640));
 while(inHook)Sleep(1);
 s->restored=1;s->ready=0;
 return 0;
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID unused){
 if(reason==DLL_PROCESS_ATTACH){HANDLE t;DisableThreadLibraryCalls(module);t=CreateThread(0,0,worker,0,0,0);if(t)CloseHandle(t);}
 return TRUE;
}
