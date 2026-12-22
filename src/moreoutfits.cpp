// More Outfits, ViceHook x64. Story build 1.0.2.1 only.
// The loose story archive provides VM data and comparisons. This DLL owns
// only the engine hook, the reservation immediate, and registry additions.
#define NOMINMAX
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <algorithm>
#include <iterator>
#ifndef MOREOUTFITS_TEST
#include "main.h"
#endif

namespace {
using Byte = uint8_t;
struct Entry { uint32_t id; uint8_t flag; uint8_t pad[3]; };
struct Table { Entry* data; uint16_t count, capacity; };
static_assert(sizeof(Entry)==8 && offsetof(Table, count)==8 && sizeof(Table)==16);
struct Known { uint32_t id; uint8_t flag; };
constexpr Known stock[] = {
    {0x1116FCCB,1}, {0x13CBED55,1}, {0x1D58649E,1}, {0x2750D0B2,1}, {0x3DB5F65A,0},
    {0x41E5E6B6,1}, {0x44A72B72,1}, {0x548503AA,1}, {0x563E915A,0}, {0x5CED8CF1,1},
    {0x5F255430,1}, {0x687CB981,1}, {0x6D89BEDC,0}, {0x765D2DBE,0}, {0x85CFE63F,1},
    {0x880274E1,0}, {0x89DB5AEC,1}, {0x9C0B9D3B,0}, {0x9D26590D,0}, {0x9DC7A0B3,0},
    {0xA1205245,1}, {0xA714BF1A,1}, {0xB8A05664,0}, {0xCA6379EA,0}, {0xD7DCBFC1,1},
    {0xE251A9C6,0}, {0xE2C176D8,1}, {0xEBB951C3,0}, {0xFAD4D047,1}, {0xFD375F91,0},
    {0xFEFD631D,0}
};
constexpr uint16_t beforeCount = 31, afterCount = 53, capacity = 64;
static_assert(std::size(stock)==beforeCount);
constexpr uint32_t firstSlot = 0xCA6379D4;
constexpr DWORD timestamp = 1794606036;
constexpr Byte builder[] = {0x56,0x48,0x83,0xec,0x20,0x48,0x8b,0x0d,0x24,0x57,0xc6,0x01,
    0x48,0x85,0xc9,0x0f,0x85,0x8a,0x07,0x00,0x00};
constexpr Byte reserve[] = {0x48,0x8d,0x0d,0x14,0x57,0xc6,0x01,0x31,0xf6,0xba,0x10,0,0,0,
    0x45,0x31,0xc0,0x48,0xc7,0x05,0xff,0x56,0xc6,0x01};
constexpr Byte caller[] = {0x48,0x89,0xc6,0xe8,0xdf,0xfd,0x00,0x04,0xe8,0x6a,0xee,0xfd,0x03,
    0xe8,0x45,0xd9,0xb3,0x00,0x88,0x44,0x24,0x27};
constexpr Byte lookup[] = {0x31,0xc0,0x85,0xc9,0x74,0x49,0x66,0x83,0x3d,0x0a,0x39,0x13,0x05,
    0,0x74,0x3f,0x48,0x8d,0x15,0xf1,0x38,0x13,0x05};
constexpr Byte consumer[] = {0x66,0x83,0x3d,0xfc,0x52,0xc7,0x05,0,0x0f,0x84,0x4f,0x02,0,0,
    0x31,0xf6,0x4c,0x8d,0x25,0xdd,0x52,0xc7,0x05};

struct Site { const char* name; const Byte* bytes; size_t size; DWORD rva; };
constexpr Site sites[] = {
    {"builder", builder, sizeof builder, 0x5c46330},
    {"reserve", reserve, sizeof reserve, 0x5c46345},
    {"caller", caller, sizeof caller, 0x1c36549},
    {"lookup", lookup, sizeof lookup, 0x2778150},
    {"character loop", consumer, sizeof consumer, 0x1c36764}
};
struct Targets { Byte* entry; Byte* immediate; Table* registry; };
Targets targets{};
HMODULE self{};
wchar_t logfile[MAX_PATH]{};
int hookId = 0;
using BuildFn = void (*)();
void* trampoline = nullptr;
Entry saved[afterCount]{}, published[afterCount]{};
Entry* owned = nullptr;
volatile LONG state = 0; // 0 new, 1 installing, 2 armed, 3 extended, -1 inactive
bool changed = false;

void note(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    char msg[384];
    vsnprintf(msg, sizeof msg, fmt, args);
    va_end(args);
#ifdef MOREOUTFITS_TEST
    puts(msg);
#else
    FILE* f = nullptr;
    if (*logfile && _wfopen_s(&f, logfile, L"a")==0 && f) {
        SYSTEMTIME t{};
        GetLocalTime(&t);
        fprintf(f, "%02u:%02u:%02u  %s\n", t.wHour, t.wMinute, t.wSecond, msg);
        fclose(f);
    }
    logLine(msg);
#endif
}

uint32_t resolve(const Byte* p, uint32_t next) {
    int32_t disp;
    memcpy(&disp, p, 4);
    return next + static_cast<uint32_t>(disp);
}

// Require every exact sequence once in .text, then cross-check the call,
// the registry pointer/count and the complete 31-entry builder through RET.
bool locate(Byte* base, Byte* code, size_t size, Targets& result) {
    Byte* hit[std::size(sites)]{};
    bool valid = true;
    for (size_t i=0; i<std::size(sites); ++i) {
        const Site& s = sites[i];
        unsigned count = 0;
        if (size < s.size) return false;
        Byte* end = code + size - s.size + 1;
        for (auto p=code; p<end;) {
            p = static_cast<Byte*>(memchr(p, s.bytes[0], end-p));
            if (!p) break;
            if (!memcmp(p, s.bytes, s.size)) {
                hit[i] = p;
                if (++count == 2) break;
            }
            ++p;
        }
        note("MoreOutfits %s matches=%u expected RVA=%08lX", s.name, count, s.rva);
        valid &= count==1 && hit[i]==base+s.rva;
    }
    if (!valid || hit[0]+0x79f > code+size) return false;
    uint32_t h = 2166136261u;
    for (int i=0; i<0x79f; ++i) h = (h ^ hit[0][i])*16777619u;
    DWORD reg = resolve(hit[0]+8, sites[0].rva+12);
    if (h != 0x40a376d8 || reg != 0x78aba60 ||
        resolve(hit[1]+3, sites[1].rva+7)!=reg ||
        resolve(hit[2]+4, sites[2].rva+8)!=sites[0].rva ||
        resolve(hit[3]+9, sites[3].rva+14)!=reg+8 ||
        resolve(hit[3]+19, sites[3].rva+23)!=reg-8 ||
        resolve(hit[4]+3, sites[4].rva+8)!=reg+8 ||
        resolve(hit[4]+19, sites[4].rva+23)!=reg-8) return false;
    result = {hit[0], hit[1]+10, reinterpret_cast<Table*>(base+reg)};
    return true;
}

bool inspect(Byte* base, Targets& out) {
    __try {
        if (!base) return false;
        auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew<=0 || dos->e_lfanew>0x1000)
            return false;
        auto nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            nt->FileHeader.NumberOfSections>96 ||
            nt->FileHeader.TimeDateStamp != timestamp || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
            nt->OptionalHeader.SizeOfImage != 0xB06D000) return false;
        auto s = IMAGE_FIRST_SECTION(nt);
        for (unsigned i=0; i<nt->FileHeader.NumberOfSections; ++i,++s) {
            if (!memcmp(s->Name, ".text", 6) && s->VirtualAddress==0x1000 &&
                s->Misc.VirtualSize==99875174)
                return locate(base, base+s->VirtualAddress, s->Misc.VirtualSize, out);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return false;
}

bool compose(const Entry* source, Entry* result) {
    for (size_t i=0; i<beforeCount; ++i) {
        if (source[i].id!=stock[i].id || source[i].flag!=stock[i].flag) return false;
        result[i] = source[i];
    }
    for (uint32_t i=0; i<afterCount-beforeCount; ++i) result[beforeCount+i] = {firstSlot+i, 0, {}};
    std::sort(result, result+afterCount, [](Entry a, Entry b){return a.id<b.id;});
    for (int i=1; i<afterCount; ++i) if (result[i-1].id >= result[i].id) return false;
    return true;
}

bool publish() {
    Table t{};
    Table* reg = targets.registry;
    Byte sorted = 0;
    if (!memRead(reg, &t, sizeof t) || !t.data || t.count!=beforeCount || t.capacity!=capacity ||
        !memRead(reinterpret_cast<Byte*>(reg)-8, &sorted, 1) || sorted!=1 ||
        !memRead(t.data, saved, sizeof saved) || !compose(saved, published)) return false;
    Table recheck{};
    if (!memRead(reg, &recheck, sizeof recheck) || recheck.data!=t.data ||
        recheck.count!=t.count || recheck.capacity!=t.capacity) return false;
    // The only caller does not consume the array until the builder returns.
    if (!memWrite(t.data, published, sizeof published)) return false;
    if (!memWrite(&reg->count, &afterCount, sizeof afterCount)) {
        if (!memWrite(t.data, saved, sizeof saved)) note("MoreOutfits rollback FAILED. Exit without saving.");
        return false;
    }
    owned = t.data;
    return true;
}

bool undoTable() {
    if (!owned) return true;
    Table t{};
    Entry current[afterCount];
    auto reg = targets.registry;
    if (!memRead(reg, &t, sizeof t) || t.data!=owned || t.count!=afterCount || t.capacity!=capacity ||
        !memRead(t.data, current, sizeof current) || memcmp(current, published, sizeof current)) return false;
    if (!memWrite(&reg->count, &beforeCount, sizeof beforeCount)) return false;
    if (!memWrite(t.data, saved, sizeof saved)) {
        memWrite(&reg->count, &afterCount, sizeof afterCount);
        return false;
    }
    owned = nullptr;
    return true;
}

bool setReserve(Byte expect, Byte value) {
    Byte* p = targets.immediate;
    DWORD old, ignored;
    if (!p || *p!=expect || !VirtualProtect(p, 1, PAGE_EXECUTE_READWRITE, &old)) return false;
    bool ok = *p==expect;
    if (ok) {
        *p = value;
        changed = value!=16;
        ok = FlushInstructionCache(GetCurrentProcess(), p, 1)!=0;
    }
    if (!VirtualProtect(p, 1, old, &ignored)) {
        note("MoreOutfits failed to restore page protection");
        return false;
    }
    return ok;
}

void detour() {
    // A rebuild frees the old allocation. Never retain it over the original call.
    owned = nullptr;
    const LONG phase = InterlockedCompareExchange(&state, 1, 1);
    // The registry may be built long after the scan. Recheck the instruction
    // context before touching it, even on a second initialization.
    const bool ready = (phase==2 || phase==3) &&
        !memcmp(targets.immediate-10, reserve, sizeof reserve) && setReserve(16, 64);
    reinterpret_cast<BuildFn>(trampoline)();
    const bool restored = !changed || setReserve(64, 16);
    if (ready && restored && publish()) {
        InterlockedExchange(&state, 3);
        note("MoreOutfits ACTIVE 31 -> 53, wardrobe target 32, reserve instruction restored");
    } else {
        InterlockedExchange(&state, -1);
        note("MoreOutfits STOP registry or reserve mismatch. Exit without saving.");
    }
}

void unload() {
    InterlockedExchange(&state, -1);
    const bool hookOK = !hookId || hookRemove(hookId);
    if (hookOK) hookId = 0;
    const bool codeOK = !changed || setReserve(64,16);
    const bool tableOK = undoTable();
    note("MoreOutfits unload hook=%d code=%d registry=%d. Restart before playing.", hookOK, codeOK, tableOK);
}

void install() {
    if (InterlockedCompareExchange(&state, 1, 0)!=0) return;
    note("MoreOutfits test 1.0.2.1 preflight");
    Table t{};
    if (getGameVersion()!=timestamp || !inspect(static_cast<Byte*>(getGameBase()), targets)) {
        note("MoreOutfits STOP build, patterns or builder mismatch");
    } else if (!memRead(targets.registry, &t, sizeof t) || t.data || t.count || t.capacity) {
        note("MoreOutfits STOP registry already initialized or unreadable. Cold start required.");
    } else {
        // MinHook via the SDK. The five stolen bytes are push rsi and sub rsp,20h.
        // The reservation is only changed inside the hook, after successful installation.
        InterlockedExchange(&state, 2);
        hookId = hookInstall(self, targets.entry, reinterpret_cast<void*>(&detour),
                             &trampoline, builder, sizeof builder);
        if (hookId>0) {
            note("MoreOutfits hook installed. Require ACTIVE before testing.");
            return;
        }
        hookId = 0;
        note("MoreOutfits STOP ViceHook refused builder hook");
    }
    InterlockedExchange(&state, -1);
}

#ifndef MOREOUTFITS_TEST
void watch() {
    install(); // also covers loaders which do not call ViceHookOnLoad
    LONG last = 0;
    for (;;) {
        LONG phase = InterlockedCompareExchange(&state, 0, 0);
        if (phase!=last) {
            if (phase==-1) showNotification("More Outfits stopped. Exit without saving. See MoreOutfits.log");
            if (phase==3) showNotification("More Outfits registry active. Test saves only.");
            last = phase;
        }
        WAIT(500);
    }
}
#endif
} // namespace

#ifndef MOREOUTFITS_TEST
extern "C" __declspec(dllexport) void ViceHookOnLoad() { install(); }

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason==DLL_PROCESS_ATTACH) {
        self = module;
        wchar_t path[MAX_PATH];
        DWORD n = GetModuleFileNameW(module, path, MAX_PATH);
        if (n && n<MAX_PATH) {
            if (auto slash = wcsrchr(path, L'\\')) {
                if (size_t(slash-path)+1+std::size(L"MoreOutfits.log") > std::size(logfile)) return FALSE;
                slash[1] = 0;
                swprintf_s(logfile, L"%lsMoreOutfits.log", path);
            }
        }
        if (!*logfile) return FALSE;
        unloadHandlerRegister(module, unload);
        scriptRegister(module, watch);
    } else if (reason==DLL_PROCESS_DETACH) {
        scriptUnregister(module);
    }
    return TRUE;
}
#endif
