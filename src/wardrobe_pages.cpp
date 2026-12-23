#define NOMINMAX
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <vector>
#ifndef WARDROBE_PAGES_TEST
#include "main.h"
#include "natives.h"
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
#include "trunk.h"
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
Trunks trunks;
volatile LONG finding=0;   // 1 while the thread looks for the trunks
DWORD WINAPI findThread(LPVOID) {
    const DWORD t=GetTickCount();
    const bool found=trunks.find();
    char msg[160];
    sprintf_s(msg,"WardrobePages: trunk outfits %s after %lu ms",found ? "found" : "not found (none stored yet?)",GetTickCount()-t);
    logLine(msg);
    InterlockedExchange(&finding,0);
    return 0;
}
void startFinding() {
    if(trunks.type || InterlockedCompareExchange(&finding,1,0)) return;
    if(HANDLE h=CreateThread(nullptr,0,findThread,nullptr,0,nullptr)) CloseHandle(h); else InterlockedExchange(&finding,0);
}
// The page and the trunks change in one go, between two script frames.
int turn(int page,int delta) {
    const int next=change(delta);
    if(next<0) return next;
    int bad=0;
    const int n=trunks.move(page,next,bad);
    char msg[160];
    sprintf_s(msg,"WardrobePages: page %d to %d, %d trunk lists moved, %d failed",page+1,next+1,n,bad);
    logLine(msg);
    return next;
}
void run(){
    logLine("WardrobePages 32: waiting for the game's item list.");
    bool ready=false, disabled=false, wantHome=false;
    int page=0; unsigned attempts=0;
    Vector3 where{};
    for(;;WAIT(100)){
        const int delta=InterlockedExchange(&step,0);
        if(disabled) continue;
        if(!ready){
            if(delta) logLine("WardrobePages: item list not ready");
            if(attempts++%10 || (page=change(0))<0) continue;
            ready=true;
            showNotification("More Outfits: page 1/4. [ and ] change the page while the wardrobe is closed.");
            logLine("WardrobePages: ready");
        }
        const bool playing=PLAYER::IS_PLAYER_PLAYING(0);
        if(playing && attempts && !wantHome && !trunks.type){ attempts=0; WAIT(5000); startFinding(); }   // once, at the start
        if(delta){
            if(finding){ showNotification("More Outfits: still getting ready. Try again in a few seconds."); continue; }
            const int next=turn(page,delta);
            char msg[160];
            if(next<0){
                disabled=true;
                sprintf_s(msg,"WardrobePages stopped (%d). Exit without saving.",next);
            }else{
                page=next; wantHome=false; where=ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(),TRUE);
                sprintf_s(msg,"Outfits page %d/4 (slots %d-%d). Reopen Saved Outfits.",page+1,starts[page]+1,starts[page]+10);
            }
            logLine(msg); showNotification(msg);
            continue;
        }
        if(!page) continue;
        // Back to page 1 once the player walks away: the game saves the trunk's rows, and they mean page 1 after a restart.
        if(!wantHome){
            const Vector3 now=ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(),TRUE);
            const float dx=now.x-where.x, dy=now.y-where.y, dz=now.z-where.z;
            if(playing && dx*dx+dy*dy+dz*dz<12.f*12.f) continue;
            wantHome=true; startFinding();   // a first outfit may have gone into a trunk on this page
        }
        if(finding) continue;
        const int next=turn(page,-page);
        wantHome=false;
        if(next<0){ disabled=true; showNotification("More Outfits stopped. Exit without saving."); continue; }
        page=next;
        showNotification("More Outfits: back to page 1/4.");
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
