// Compile with build.bat test <path-to-PE>. Never load the game as a module.
// Read .text into a private buffer. Only the synthetic builder below is called.
#define MOREOUTFITS_TEST
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>

static uint8_t* image;
static DWORD version = 1794606036;
static bool failHook, hooked;
static void* rejectWrite;
static void fakeBuilder();
static void (*callback)();
static void* getGameBase() { return image; }
static DWORD getGameVersion() { return version; }
static BOOL memRead(const void* p, void* dst, size_t size) {
    memcpy(dst,p,size);
    return TRUE;
}
static BOOL memWrite(void* dst, const void* p, size_t size) {
    if (rejectWrite == dst) return FALSE;
    memcpy(dst,p,size);
    return TRUE;
}
static int hookInstall(HMODULE, void* p, void* fn, void** original, const void* expected, int n) {
    assert(!hooked && p == image+0x5c46330 && n==21 && !memcmp(p, expected,n));
    if (failHook) return 0;
    *original = reinterpret_cast<void*>(&fakeBuilder);
    callback = reinterpret_cast<void (*)()>(fn);
    hooked = true;
    return 9;
}
static BOOL hookRemove(int id) {
    assert(id==9 && hooked);
    hooked = false;
    return TRUE;
}
#include "../src/moreoutfits.cpp"

static Entry fake[64], snapshot[64];
static int fault;
static void fakeBuilder() {
    assert(*targets.immediate==(fault==8 ? 16 : 64));
    memset(fake, 0xAC, sizeof fake);
    for (int i=0; i<31; ++i) {
        fake[i].id = stock[i].id;
        fake[i].flag = stock[i].flag;
    }
    *targets.registry = {fake, 31, 64};
    *(image+0x78aba58) = 1;
    if (fault==1) fake[4].id++;
    if (fault==2) fake[8].flag ^= 1;
    if (fault==3) targets.registry->capacity=32;
    if (fault==4) targets.registry->count=30;
    if (fault==5) rejectWrite=&targets.registry->count;
    if (fault==6) rejectWrite=fake;
    if (fault==7) *(image+0x78aba58) = 0;
    memcpy(snapshot, fake, sizeof fake);
}

int main(int argc, char** argv) {
    if (argc!=2 || !argv[1][0]) return 2;
    FILE* f=nullptr;
    assert(!fopen_s(&f, argv[1], "rb") && f);
    image=static_cast<Byte*>(VirtualAlloc(nullptr,0x7900000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    assert(image && fread(image,1,0x400,f)==0x400);
    auto nt=reinterpret_cast<IMAGE_NT_HEADERS64*>(image+reinterpret_cast<IMAGE_DOS_HEADER*>(image)->e_lfanew);
    auto s=IMAGE_FIRST_SECTION(nt);
    assert(nt->FileHeader.TimeDateStamp==timestamp && s->VirtualAddress==4096 &&
           s->Misc.VirtualSize==99875174 && !memcmp(s->Name,".text",6));
    assert(!fseek(f,s->PointerToRawData,SEEK_SET));
    assert(fread(image+s->VirtualAddress,1,s->Misc.VirtualSize,f)==s->Misc.VirtualSize);
    fclose(f);
    // Decode the 31 MOV constants from the actual builder independently.
    unsigned found=0;
    for (size_t i=0x5c46330; i<0x5c46a9c; ++i) {
        auto p=image+i;
        if (p[0]!=0xc7 || p[1]!=4 || (p[2]!=0xc1 && p[2]!=0xc8)) continue;
        uint32_t id;
        memcpy(&id,p+3,4);
        const auto k=std::find_if(std::begin(stock),std::end(stock),[&](Known v){return v.id==id;});
        assert(k!=std::end(stock) && k->flag==(p[7]==0xc6 ? p[11] : 0));
        const unsigned bit=1u << (k-stock);
        assert(!(found & bit));
        found |= bit;
    }
    assert(found==0x7fffffff);
    auto reg=reinterpret_cast<Table*>(image+0x78aba60);
    version++;
    install();
    assert(state==-1 && !hooked);
    version--;
    state=0;
    for (const auto& site: sites) {
        image[site.rva]^=1;
        install();
        assert(state==-1 && !hooked);
        image[site.rva]^=1;
        state=0;
        Byte scratch[64];
        assert(site.size<=sizeof scratch);
        memcpy(scratch,image+0x2000,site.size);
        memcpy(image+0x2000,site.bytes,site.size);
        install();
        assert(state==-1 && !hooked);
        memcpy(image+0x2000,scratch,site.size);
        state=0;
    }
    image[0x5c46600]^=1; // integrity failure outside all five patterns
    install();
    assert(state==-1 && !hooked);
    image[0x5c46600]^=1;
    state=0;
    reg->data=fake;
    install();
    assert(state==-1 && !hooked);
    reg->data=nullptr;
    state=0;
    failHook=true;
    install();
    assert(state==-1 && !hooked && *targets.immediate==16);
    failHook=false;
    for (fault=8; fault>=0; --fault) {
        state=0;
        rejectWrite=nullptr;
        *reg={};
        install();
        assert(state==2 && hooked && *targets.immediate==16);
        if (fault==8) targets.immediate[4]^=1;
        callback();
        if (fault==8) targets.immediate[4]^=1;
        assert(*targets.immediate==16 && !changed);
        if (fault) {
            assert(state==-1 && !owned && !memcmp(fake,snapshot,sizeof fake));
            assert(reg->count==(fault==4 ? 30 : 31));
        } else {
            assert(state==3 && reg->count==53 && owned==fake);
            for (int i=1;i<53;++i) assert(fake[i-1].id<fake[i].id);
            for (const auto& orig : stock)
                assert(std::count_if(fake,fake+53,[&](Entry a){return a.id==orig.id && a.flag==orig.flag;})==1);
            for (unsigned i=0; i<22; ++i)
                assert(std::count_if(fake,fake+53,[&](Entry a){return a.id==0xCA6379D4+i && a.flag==0;})==1);
            callback(); // repeat initialization
            assert(state==3 && reg->count==53);
            fake[12].flag^=1;
            assert(!undoTable() && reg->count==53);
            fake[12].flag^=1;
        }
        unload();
        assert(!hooked && !owned && !memcmp(fake,snapshot,sizeof fake));
        assert(reg->count==(fault==4 ? 30 : 31));
    }
    puts("PASS EXE patterns, IDs, flags, failure paths, repeated build, restore (mock SDK)");
    VirtualFree(image,0,MEM_RELEASE);
}
