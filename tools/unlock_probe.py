"""Experimental story-only unlock list. Never install on main saves."""
from pathlib import Path
from hashlib import sha256
from struct import pack_into,unpack_from,pack
from outfits_edit import ORIGINAL,ITEMS,require
from audit_package import check_chks
import sys

def expand(raw):
    require(sha256(raw).hexdigest()=='2d5434786dc3086a3534ecfa1f79573a4bd5c69da094c08a7fbe37a865c23ada','unexpected game build')
    check_chks(raw)
    old=unpack_from('<28028I',raw,80)
    require(set(ORIGINAL)<=set(old) and list(old)==sorted(set(old)), 'wrong stock list')
    new=sorted(set(old).union(ITEMS))
    require(len(new)==28050,'collision')
    data=bytearray(raw[:80]+pack('<28050I',*new)+bytes(8)+raw[0x1b640:])
    pack_into('>I',data,4,0x1b640+96)
    pack_into('<I',data,28,len(new)*4)
    pack_into('<HH',data,64,len(new),len(new))
    pack_into('>II',data,len(data)-12,0,0)
    h=0x3fac7125
    for value in memoryview(data).cast('b'):
        h=((h+value)*1025)&0xffffffff
        h^=h>>6
    h=(h*9)&0xffffffff
    h^=h>>11
    pack_into('>II',data,len(data)-12,len(data),(h*32769)&0xffffffff)
    check_chks(data)
    require(data[0x1b6a0:-12]==raw[0x1b640:-12],'changed trailer')
    return data

if __name__=='__main__':
    src,dst=map(Path,sys.argv[1:])
    out=expand(src.read_bytes())
    dst.parent.mkdir(parents=True,exist_ok=True)
    with dst.open('xb') as f:f.write(out)
    print('Verified 28028 old + 22 new keys and CHKS',sha256(out).hexdigest())
