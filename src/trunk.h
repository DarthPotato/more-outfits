// A car trunk keeps up to five outfits as menu rows (item keys), not as saved outfits. A page change moves the rows to other
// saved outfits, so the trunk's rows have to move with them. The lists are the game scripts' int[5] arrays: a heap block
// header (0x21), the array's type pointer, then five keys (0: empty).
constexpr int TRUNK=5;
inline int rowOf(unsigned key) {
    if(!key) return -1;
    for(int i=0;i<32;++i) if(rows[i].key==key) return i;
    return -1;
}
// The row that shows on page TO what KEY shows on page FROM. Keys that aren't saved outfits stay.
inline unsigned moveKey(unsigned key,int from,int to) {
    const int row=rowOf(key);
    return row<0 ? key : rows[(row+starts[from]-starts[to]+64)%32].key;
}
struct Trunks {
    uint64_t type=0;             // the arrays' type pointer
    char *low=nullptr,*high=nullptr;   // the script heap they're in
    static bool usable(const MEMORY_BASIC_INFORMATION& m) {
        return m.State==MEM_COMMIT && m.Type==MEM_PRIVATE && (m.Protect&0xff)==PAGE_READWRITE && !(m.Protect&(PAGE_GUARD|PAGE_WRITECOMBINE|PAGE_NOCACHE));
    }
    static bool copy(const void* from,void* to,size_t n) { SIZE_T got=0; return ReadProcessMemory(GetCurrentProcess(),from,to,n,&got) && got==n; }
    // Calls EACH(address of the five keys, the keys) for every trunk in [a,b). want 0: any type, and then all five must be
    // saved outfits or empty. EACH returns false to stop.
    template<class F> static void sweep(char* a,char* b,uint64_t want,F each) {
        constexpr size_t part=1u<<20, extra=32;
        std::vector<uint32_t> buf((part+extra)/4);
        const char* mine=reinterpret_cast<char*>(buf.data()); const char* mineEnd=mine+part+extra;
        MEMORY_BASIC_INFORMATION m;
        for(;a<b && VirtualQuery(a,&m,sizeof m);a=static_cast<char*>(m.BaseAddress)+m.RegionSize) {
            if(!usable(m)) continue;
            auto base=static_cast<char*>(m.BaseAddress);
            for(size_t off=0;off<m.RegionSize;off+=part) {
                const size_t left=m.RegionSize-off, ask=left<part+extra ? left : part+extra;
                SIZE_T got=0;
                if(mine<base+off+ask && base+off<mineEnd) continue;   // our own copy
                if(!ReadProcessMemory(GetCurrentProcess(),base+off,buf.data(),ask,&got)) continue;
                for(size_t i=0;i+9<=got/4 && i*4<part;i+=2) {
                    if(buf[i]!=0x21 || buf[i+1]) continue;
                    const uint64_t type=buf[i+2]|uint64_t(buf[i+3])<<32;
                    if(want ? type!=want : type<0x10000 || type>>47 || type&7) continue;
                    int outfits=0, others=0;
                    for(int k=0;k<TRUNK;++k) { const unsigned key=buf[i+4+k]; if(rowOf(key)>=0) ++outfits; else if(key) ++others; }
                    if(!outfits || (!want && others)) continue;
                    uint64_t first;
                    if(!want && !copy(reinterpret_cast<void*>(type),&first,8)) continue;
                    if(!each(base+off+i*4+16,&buf[i+4],type)) return;
                }
            }
        }
    }
    // Slow the first time (seconds): for a thread of its own.
    bool find() {
        char* hit=nullptr; uint64_t kind=0;
        sweep(nullptr,reinterpret_cast<char*>(0x7fffffff0000),0,[&](char* at,const uint32_t*,uint64_t t){hit=at;kind=t;return false;});
        MEMORY_BASIC_INFORMATION m;
        if(!hit || !VirtualQuery(hit,&m,sizeof m)) return false;
        void* own=m.AllocationBase; char* end=static_cast<char*>(own);
        while(VirtualQuery(end,&m,sizeof m) && m.AllocationBase==own) end=static_cast<char*>(m.BaseAddress)+m.RegionSize;
        low=static_cast<char*>(own); high=end; type=kind;
        return true;
    }
    // Every trunk's rows from page FROM to page TO. Returns how many trunks; bad counts failed writes.
    int move(int from,int to,int& bad) {
        int n=0; bad=0;
        if(!type || from==to) return 0;
        sweep(low,high,type,[&](char* at,const uint32_t* was,uint64_t) {
            uint32_t now[TRUNK];
            for(int k=0;k<TRUNK;++k) now[k]=moveKey(was[k],from,to);
            ++n; if(!memWrite(at,now,sizeof now)) ++bad;
            return true;
        });
        return n;
    }
};
