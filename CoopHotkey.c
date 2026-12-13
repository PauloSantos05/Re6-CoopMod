#include <windows.h>
#include <wincrypt.h>
#include <string.h>

/* Only the Steam executable for which the field layouts were measured. */
static int supported(void) {
    static const BYTE expected[32]={0x72,0xb5,0x2d,0x06,0xa1,0xc8,0x78,0xa6,0xd6,0x67,0x01,0xb1,0x92,0xa4,0x75,0x57,0xbd,0x84,0x4a,0x04,0x73,0xd6,0xf3,0xca,0xfb,0x0c,0x73,0x61,0x44,0x23,0x5f,0x74};
    char path[MAX_PATH]; BYTE block[4096],digest[32]; DWORD count,size=32;
    HCRYPTPROV provider=0; HCRYPTHASH hash=0; int ok=0;
    if(!GetModuleFileNameA(NULL,path,sizeof(path))) return 0;
    HANDLE file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,0,NULL);
    if(file==INVALID_HANDLE_VALUE)return 0;
    if(!CryptAcquireContextA(&provider,NULL,NULL,24,CRYPT_VERIFYCONTEXT)||!CryptCreateHash(provider,0x800c,0,0,&hash))goto done;
    for(;;){if(!ReadFile(file,block,sizeof(block),&count,NULL))goto done;if(!count)break;if(!CryptHashData(hash,block,count,0))goto done;}
    ok=CryptGetHashParam(hash,HP_HASHVAL,digest,&size,0)&&size==32&&!memcmp(expected,digest,32);
done:
    if(hash)CryptDestroyHash(hash);
    if(provider)CryptReleaseContext(provider,0);
    CloseHandle(file);return ok;
}
static DWORD field(DWORD object,DWORD offset){
    DWORD value=0;SIZE_T count;
    if(!object || !ReadProcessMemory(GetCurrentProcess(),(void*)(object+offset),&value,4,&count)||count!=4)return 0xffffffff;
    return value;
}
static int set(DWORD object,DWORD offset,DWORD value){
    SIZE_T count;return WriteProcessMemory(GetCurrentProcess(),(void*)(object+offset),&value,4,&count)&&count==4;
}
typedef struct { DWORD packet; WORD buttons; BYTE lt,rt; SHORT axes[4]; } PadState;
typedef DWORD (WINAPI *ReadPad)(DWORD,PadState*);
typedef struct {DWORD slot,entity,actor;} Partner;
static int identify(DWORD table,DWORD slot, Partner *out){
    if(slot>=8)return 0;
    DWORD e=field(table,0x24+slot*4),a=field(e,0x4e50);
    if(!e||e==0xffffffff||!a||a==0xffffffff||field(a,0x40)!=e)return 0;
    out->slot=slot;out->entity=e;out->actor=a;return 1;
}
static int samePartner(DWORD table,Partner p){
    Partner now;return identify(table,p.slot,&now)&&now.entity==p.entity&&now.actor==p.actor;
}
static int transfer(DWORD game,DWORD viewport,Partner from,Partner to,DWORD channel){
    if(field(from.actor,0xce8)!=1||field(from.actor,0xcec)!=channel||
       field(to.actor,0xce8)!=2||field(to.actor,0xcec)!=255)return 0;
    /* Stop the old reader before enabling the new one. Undo partial transfers. */
    if(!set(from.actor,0xce8,2))return 0;
    if(set(from.actor,0xcec,255)){
        if(set(to.actor,0xcec,channel)){
            if(set(to.actor,0xce8,1)){
                if(set(game,viewport,to.slot))return 1;
                set(to.actor,0xce8,2);
            }
            set(to.actor,0xcec,255);
        }
        set(from.actor,0xcec,channel);
    }
    set(from.actor,0xce8,1);return 0;
}
typedef struct {
    DWORD savedEntity,savedActor,channel;
    int held,cycleHeld,modeHeld,cycling;
    Partner home,current,delegated;
    DWORD originalEntityMode,originalActorMode,originalChannel;
    int reverseHeld;
} PlayerState;
static void tick(DWORD base,int player,PlayerState *state,PlayerState *other,ReadPad getPad){
    DWORD viewport=player==0?0x870:0x874,otherViewport=player==0?0x874:0x870;
    DWORD savedEntity=state->savedEntity,savedActor=state->savedActor,channel=state->channel;
    int held=state->held,cycleHeld=state->cycleHeld,modeHeld=state->modeHeld,cycling=state->cycling;
    Partner home=state->home,current=state->current;
        DWORD pid=0,game=field(base,0x13c5454),table=field(base,0x13c6468);
        DWORD slot=field(game,viewport),first=field(game,otherViewport);
        DWORD entity=slot<8?field(table,0x24+4*slot):0,actor=field(entity,0x4e50);
        int down=(GetAsyncKeyState(player==0?VK_F6:VK_F10)&0x8000)!=0;
        GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        int press=down&&!held&&pid==GetCurrentProcessId();held=down;
        int valid=entity&&entity!=0xffffffff&&actor&&actor!=0xffffffff&&field(actor,0x40)==entity;
        DWORD screen=field(game,0x86c);
        int solo=player==0 && screen==0 && first==0xffffffff;
        int split=screen==1 && first<8 && first!=slot;
        int playable=valid && (solo||split) && field(actor,0xce8)==1;
        /* Match P2's logical input device to the actual XInput device. */
        DWORD logical=cycling?channel:field(actor,0xcec);
        DWORD manager=field(base,0x14648e8);
        DWORD device=logical<16?manager+0x3c+logical*0x2d8:0;
        /* XInput indices are not RE6 logical device indices. With a single
           connected gamepad, use its actual XInput slot (Steam Input included).
           With several, require a valid match for the P2 device. */
        DWORD preferred=field(device,0x10), connected=0, pressed=0, modePressed=0, reversePressed=0;
        if(getPad && (playable || state->delegated.entity)){
            for(DWORD i=0;i<4;i++){
                PadState state;
                if(getPad(i,&state)==ERROR_SUCCESS){
                    connected|=1u<<i;
                    if((state.buttons&0x30c0)==0x2040)reversePressed|=1u<<i;
                    if((state.buttons&0x00c0)==0x00c0)pressed|=1u<<i; if((state.buttons&0x10c0)==0x1040)modePressed|=1u<<i;
                }
            }
        }
        /* One physical pad belongs to P2 in keyboard/mouse + pad play.
           With two pads use XInput player order. */
        DWORD selected=(connected&(connected-1)) ? (connected&(1u<<player)) : ((solo||player==1)?connected:0);
        int modeDown=(selected&modePressed)!=0; press|=modeDown&&!modeHeld&&pid==GetCurrentProcessId();modeHeld=modeDown; int chord=(selected&pressed)!=0;
        int cycleDown=chord||((GetAsyncKeyState(player==0?VK_F7:VK_F11)&0x8000)!=0);
        int next=cycleDown&&!cycleHeld&&pid==GetCurrentProcessId();cycleHeld=cycleDown;
        int reverseDown=(selected&reversePressed)!=0;
        int reverse=reverseDown&&!state->reverseHeld&&pid==GetCurrentProcessId();
        state->reverseHeld=reverseDown;
        Partner delegated=state->delegated;
        if(delegated.entity){
            int live=samePartner(table,delegated);
            if(live && slot==delegated.slot && (solo||split) &&
               field(actor,0xce8)==2 && field(actor,0xcec)==255 &&
               !(cycling && samePartner(table,home) && field(home.actor,0xce8)==1) &&
               !reverse && !press && !next)goto finished;
            if(live){
                if(field(delegated.entity,0x4e90)==1)set(delegated.entity,0x4e90,state->originalEntityMode);
                if(field(delegated.actor,0x474)==1)set(delegated.actor,0x474,state->originalActorMode);
                if(field(delegated.actor,0xcec)==255)set(delegated.actor,0xcec,state->originalChannel);
                if(field(delegated.actor,0xce8)==2)set(delegated.actor,0xce8,1);
            }
            state->delegated.entity=0;
            if(reverse){Beep(420,90);goto finished;}
            goto finished;
        }
        if(reverse && playable && slot!=first){
            DWORD ai=field(actor,0x470);
            DWORD em=field(entity,0x4e90),am=field(actor,0x474),ch=field(actor,0xcec);
            if(!ai || ai==0xffffffff || em>1 || am>1 || ch>=16)goto finished;
            if(set(entity,0x4e90,1)){
                if(set(actor,0xcec,255)){
                    if(set(actor,0x474,1)){
                        if(set(actor,0xce8,2)){
                            state->delegated=(Partner){slot,entity,actor};
                            state->originalEntityMode=em;state->originalActorMode=am;
                            state->originalChannel=ch;Beep(720,90);goto finished;
                        }
                        set(actor,0x474,am);
                    }
                    set(actor,0xcec,ch);
                }
                set(entity,0x4e90,em);
            }
            goto finished;
        }
        if(cycling){
            int homeLive=samePartner(table,home);
            int targetLive=samePartner(table,current);
            int homeRestored=homeLive && field(home.actor,0xce8)==1 &&
                             field(home.actor,0xcec)==channel;
            int targetOwns=targetLive && field(current.actor,0xce8)==1 &&
                           field(current.actor,0xcec)==channel;
            if(homeRestored || !targetOwns || !homeLive || !playable || slot!=current.slot){
                if(targetOwns){
                    set(current.actor,0xce8,2);set(current.actor,0xcec,255);
                }
                if(homeLive && field(home.actor,0xce8)==2 && field(home.actor,0xcec)==255){
                    set(home.actor,0xcec,channel);set(home.actor,0xce8,1);
                }
                /* A rescue can restore the original input before restoring its camera.
                   Keep the pending route across temporary scripted screen modes. */
                if(homeLive && slot==current.slot && first!=home.slot){
                    if(!(split||solo))goto finished;
                    if(field(home.actor,0xce8)!=1 || field(home.actor,0xcec)!=channel)
                        goto finished;
                    if(!set(game,viewport,home.slot))goto finished;
                }
                cycling=0;goto finished;
            }
        }
        if(cycling&&press){
            if(!transfer(game,viewport,current,home,channel))goto finished;
            cycling=0;entity=home.entity;actor=home.actor;slot=home.slot;
        }
        if(next&&playable&&!press){
            if(!cycling){if(!identify(table,slot,&home))goto finished;current=home;channel=logical;}
            if(channel>=16)goto finished;
            Partner target=home;
            for(DWORD n=cycling?current.slot+1:0;n<8;n++){
                Partner candidate;
                if((other->cycling&&n==other->home.slot)||n==first||n==home.slot||!identify(table,n,&candidate))continue;
                DWORD cam=field(candidate.entity,0x3324);
                if(cam&&cam!=0xffffffff&&field(candidate.entity,0x4e90)==1&&field(candidate.actor,0x474)==1&&
                   field(candidate.actor,0xce8)==2&&field(candidate.actor,0xcec)==255){target=candidate;break;}
            }
            if(target.slot!=current.slot&&transfer(game,viewport,current,target,channel)){
                current=target;cycling=current.slot!=home.slot;Beep(620,50);
            }
            goto finished;
        }
        if(cycling)goto finished;
        if(savedEntity){
            int same=valid&&entity==savedEntity&&actor==savedActor;
            if(!same||!playable||press){
                if(same){if(field(actor,0x474)==1)set(actor,0x474,0);if(field(entity,0x4e90)==1)set(entity,0x4e90,0);}
                savedEntity=savedActor=0;if(press)Beep(420,90);
            }
        }else if(press){
            DWORD ai=field(actor,0x470);
            if(playable&&ai&&ai!=0xffffffff&&field(entity,0x4e90)==0&&field(actor,0x474)==0&&set(entity,0x4e90,1)){
                if(set(actor,0x474,1)){savedEntity=entity;savedActor=actor;Beep(850,90);}
                else set(entity,0x4e90,0);
            }
        }

finished:
    state->savedEntity=savedEntity;state->savedActor=savedActor;state->channel=channel;
    state->held=held;state->cycleHeld=cycleHeld;state->modeHeld=modeHeld;state->cycling=cycling;
    state->home=home;state->current=current;
}
static DWORD WINAPI monitor(void *unused){
    PlayerState players[2]={0};
    DWORD base=(DWORD)GetModuleHandle(NULL);
    if(!supported())return 0;
    HMODULE xi=LoadLibraryA("xinput1_3.dll");
    ReadPad getPad=xi?(ReadPad)GetProcAddress(xi,"XInputGetState"):NULL;
    for(;;Sleep(30)){
        tick(base,0,&players[0],&players[1],getPad);
        tick(base,1,&players[1],&players[0],getPad);
    }
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID reserved){
    if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(module);HANDLE thread=CreateThread(NULL,0,monitor,NULL,0,NULL);if(thread)CloseHandle(thread);}
    return TRUE;
}







