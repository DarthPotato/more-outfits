// Synthetic catalog only. No game or save files needed.
#define WARDROBE_PAGES_TEST
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <cstring>
#include <vector>

static std::vector<BYTE> image(0xabb75a0+8);
static void* getGameBase(){ return image.data(); }
static unsigned getGameVersion(){ return 1794606036; }
static int writes, failAt=-1, badAt=-1;
static BOOL memRead(const void* src,void* dest,size_t n){
    memcpy(dest,src,n);
    return TRUE;
}
static BOOL memWrite(void* dst,const void* src,size_t n){
    if(++writes==failAt) return FALSE;
    memcpy(dst,src,n);
    if(writes==badAt) *static_cast<BYTE*>(dst)^=1;
    return TRUE;
}
#include "../src/wardrobe_pages.cpp"

template<class T> void put(BYTE* dst,T value){ memcpy(dst,&value,sizeof(value)); }
int main(){
    std::vector<BYTE> catalog(128), items(27136*104);
    put(image.data()+0x78aba68,uint16_t(53));
    put(image.data()+0xabb75a0,catalog.data());
    put(catalog.data()+0x58,items.data());
    put(catalog.data()+0x60,uint16_t(27136));
    for(int i=0;i<32;++i){
        auto rec=items.data()+104*rows[i].index;
        put(rec,rows[i].key);
        put(rec+16,rows[i].key);
        put(rec+20,0x857a36bbu);
        put(rec+48,slot(1,i));
    }
    // Every page is a permutation. Collectively the ten visible rows reach all 32 slots.
    bool reached[32]={};
    for (int p=0;p<4;p++){
        for(int i=0;i<32;i++){
            int hits=0;
            for(int j=0;j<32;j++){
                if(slot(p,j)==rows[i].slot){++hits;if(j<10)reached[i]=true;}
            }
            assert(hits==1);
        }
    }
    for(bool hit:reached)assert(hit);
    auto original=items;
    assert(change(0)==1 && !writes);
    for(int delta : {1,-1}){
        int page=1;
        for(int i=0;i<4;++i){
            page=(page+delta+4)%4;
            assert(change(delta)==page && change(0)==page);
        }
        assert(items==original);
    }
    for(int i=1;i<=32;++i){
        writes=0; failAt=i;
        assert(change(1)==-2 && items==original);
        writes=0; failAt=-1; badAt=i;
        assert(change(-1)==-2 && items==original);
        badAt=-1;
    }
    writes=0;
    items[104*rows[31].index+48]^=1;
    assert(change(1)==-1 && !writes);
    keys(VK_NEXT,1,0,0,0,0,0);
    assert(InterlockedExchange(&step,0)==1);
    keys(VK_PRIOR,1,0,0,0,0,0);
    assert(InterlockedExchange(&step,0)==-1);
    keys(VK_NEXT,1,0,0,0,1,0);
    keys(VK_NEXT,1,0,0,0,0,1);
    assert(step==0);
    // A trunk's rows keep meaning the same saved outfit on every page, and come back unchanged.
    for(int from=0;from<4;++from) for(int to=0;to<4;++to) for(int i=0;i<32;++i){
        const unsigned moved=moveKey(rows[i].key,from,to);
        assert(slot(from,i)==slot(to,rowOf(moved)) && moveKey(moved,to,from)==rows[i].key);
    }
    assert(moveKey(0,1,0)==0 && moveKey(0xFD0F8001,1,0)==0xFD0F8001);
    // Two trunks and two look-alikes in a heap of their own.
    writes=0; failAt=badAt=-1;
    auto heap=static_cast<BYTE*>(VirtualAlloc(nullptr,1u<<22,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    static uint64_t kind[8], otherKind[8];
    auto block=[&](size_t at,void* type,unsigned a,unsigned b,unsigned c,unsigned d,unsigned e){
        put(heap+at,uint64_t(0x21)); put(heap+at+8,type); const unsigned v[]={a,b,c,d,e}; memcpy(heap+at+16,v,20); };
    block(0x0ffff0,kind,rows[7].key,rows[0].key,0,0,0);              // across two reads
    block(0x200000,kind,rows[3].key,0xFD0F8001,0,0,0);
    block(0x300000,otherKind,rows[1].key,5,6,7,8);                   // another type
    block(0x300040,kind,1,2,3,4,5);                                  // no outfit in it
    std::vector<BYTE> before(heap,heap+(1u<<22));
    Trunks t; assert(t.find() && t.type==reinterpret_cast<uint64_t>(kind) && t.low==reinterpret_cast<char*>(heap));
    int bad; assert(t.move(0,1,bad)==2 && !bad);
    assert(*reinterpret_cast<unsigned*>(heap+0x0ffff0+16)==moveKey(rows[7].key,0,1));
    assert(*reinterpret_cast<unsigned*>(heap+0x200000+20)==0xFD0F8001);
    assert(!memcmp(heap+0x300000,&before[0x300000],0x80));
    assert(t.move(1,3,bad)==2 && t.move(3,0,bad)==2 && !memcmp(heap,before.data(),before.size()));
    puts("PASS: rotated start, both directions, all 64 failure cases, invalid map and keys, trunk rows and trunk search");
}
