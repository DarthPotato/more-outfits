#define NOMINMAX
#include <windows.h>
#include <cstdint>
#include <cstdio>
#ifndef WARDROBE_PAGES_TEST
#include "main.h"
#endif
namespace {
struct Mapping {unsigned index,key,slot;};
constexpr Mapping rows[]={
{933,0x08BD7232,0xE251A9C6},
{2934,0x1B501757,0xFD375F91},
{11274,0x698933EC,0xFEFD631D},
{9762,0x5B4B9771,0x9C0B9D3B},
{8248,0x4CD67A87,0x9DC7A0B3},
{6727,0x3EAFDE3A,0xB8A05664},
{19006,0xB20AC4EE,0xCA6379EA},
{17670,0xA518AB0A,0x880274E1},
{16139,0x967E0DD5,0x563E915A},
{8183,0x4C28756B,0x6D89BEDC},
{6092,0x38654A29,0xCA6379D6},
{3954,0x24D8230F,0xCA6379D7},
{2511,0x172987B2,0xCA6379D8},
{15390,0x8F66782A,0xCA6379D9},
{13890,0x8194DC87,0xCA6379DA},
{11762,0x6E39B5D1,0xCA6379DB},
{21252,0xC7636823,0xCA6379DC},
{19736,0xB8BDCAD8,0xCA6379DD},
{17548,0xA3EFA13C,0xCA6379DE},
{2701,0x18F60633,0xCA6379DF},
{14998,0x8BBFEBC1,0xCA6379E0},
{12643,0x763DC0BD,0xCA6379E1},
{11763,0x6E3B30B8,0xCA6379E2},
{10260,0x5FF19425,0xCA6379E3},
{22467,0xD32F7A9F,0xCA6379E4},
{20959,0xC478DD32,0xCA6379E5},
{23122,0xD94306D2,0xCA6379E6},
{24494,0xE6F9A23F,0xCA6379E7},
{6637,0x3DC94FDD,0xCA6379E8},
{3068,0x1C928C8C,0xCA6379E9},
{10245,0x5FD21306,0xCA6379D4},
{12191,0x7225B7AD,0xCA6379D5}};
// Overlap slots 23-30 on the last page so no unrelated items are ever exposed.
constexpr int starts[]={0,10,20,22};
constexpr unsigned slot(int page,int i) {
    return rows[(i+starts[page])%32].slot;
}
static_assert(sizeof(rows)/sizeof(rows[0])==32);
volatile LONG step=0;
void keys(DWORD vk,WORD,BYTE,BOOL,BOOL alt,BOOL repeat,BOOL up) {
    if (alt || repeat || up) return;
    if (vk==VK_OEM_4 || vk==VK_PRIOR) InterlockedExchange(&step,-1);
    if (vk==VK_OEM_6 || vk==VK_NEXT) InterlockedExchange(&step,1);
}
template<class T> bool fetch(const void* addr,T& dest) {return memRead(addr,&dest,sizeof dest)!=0;}
// Detect the active mapping from the records, including a rotated cold start.
// A zero delta is strictly an inspection, including at initial load.
int change(int delta) {
    auto base=static_cast<BYTE*>(getGameBase());
    BYTE *catalog=nullptr,*items=nullptr;
    uint16_t count=0,registered=0;
    if (!base || getGameVersion()!=1794606036 || !fetch(base+0x78aba68,registered) || registered!=53 ||
        !fetch(base+0xabb75a0,catalog) || !catalog || !fetch(catalog+0x58,items) || !items ||
        !fetch(catalog+0x60,count) || count!=27136) return -1;
    unsigned *fields[32],before[32];
    int page=0;
    for(int i=0;i<32;i++){
        auto rec=items+rows[i].index*104;
        unsigned key,inner,type;
        fields[i]=reinterpret_cast<unsigned*>(rec+48);
        if(!fetch(rec,key)||key!=rows[i].key||!fetch(rec+16,inner)||inner!=key||
           !fetch(rec+20,type)||type!=0x857a36bb||!fetch(fields[i],before[i]))return -1;
        if (i==0) while(page<4 && before[0]!=slot(page,0)) ++page;
        if (page==4 || before[i]!=slot(page,i))return -1;
    }
    if(!delta)return page;
    const int next=(page+delta+4)%4;
    int done=0;
    for(;done<32;done++){
        const unsigned value=slot(next,done);
        if(!memWrite(fields[done],&value,sizeof value)) break;
    }
    bool ok=done==32;
    for(int i=0;i<done && ok;i++){
        unsigned value;
        ok=fetch(fields[i],value)&&value==slot(next,i);
    }
    if(!ok){
        bool restored=true;
        for(int i=0;i<done;i++)if(!memWrite(fields[i],before+i,4))restored=false;
        for(int i=0;i<32;++i){
            unsigned value;
            if(!fetch(fields[i],value)||value!=before[i])restored=false;
        }
        return restored ? -2 : -3;
    }
    return next;
}
#ifndef WARDROBE_PAGES_TEST
void run(){
    logLine("WardrobePages 32 test: waiting for catalog. Change pages outside the wardrobe.");
    bool ready=false, disabled=false;
    unsigned attempts=0;
    for(;;){
        int delta=InterlockedExchange(&step,0);
        if(!disabled && (delta || (!ready && attempts++%10==0))){
            if(delta)logLine(delta>0 ? "WardrobePages: next requested" : "WardrobePages: previous requested");
            const int page=change(ready ? delta : 0);
            char msg[160];
            if(page>=0){
                sprintf_s(msg,"Wardrobe page %d/4 (slots %d-%d). %s",page+1,starts[page]+1,starts[page]+10,
                          ready ? "Reopen Saved Outfits." : "Use PgUp/PgDn outside the wardrobe.");
                ready=true;
            }else if(!ready){
                if(delta)logLine("WardrobePages: catalog not ready");
                WAIT(100);
                continue;
            }else{
                disabled=true;
                sprintf_s(msg,"WardrobePages stopped (%d). Exit without saving.",page);
            }
            logLine(msg);
            showNotification(msg);
        }
        WAIT(100);
    }
}
#endif
}
#ifndef WARDROBE_PAGES_TEST
BOOL APIENTRY DllMain(HMODULE mod,DWORD why,LPVOID){
    if(why==DLL_PROCESS_ATTACH){scriptRegister(mod,run);keyboardHandlerRegister(keys);}
    if(why==DLL_PROCESS_DETACH){keyboardHandlerUnregister(keys);scriptUnregister(mod);}
    return TRUE;
}
#endif
