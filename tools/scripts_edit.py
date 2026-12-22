"""Build four same-size zscript replacements for script_story000_master.rpf."""
from pathlib import Path
from hashlib import sha256
from struct import pack, unpack_from, pack_into
from outfits_edit import require, ORIGINAL, ITEMS, SLOTS

SITES = {
    "shared": ("f139eda90a90ea0461743f892bb3e066fe8467e5fc1d3ce3ef42b87909bdfbae",
               [0xbf33b, 0x449c33, 0x4a35e3, 0x4a39c3, 0x523301, 0x5e649c,
                0x5e678d, 0x722238, 0x76bcc0, 0x7ce601]),
    "native": ("6cdf735f747d2cff10ef926c573d11c549186d3853c8b3926022e76ab466e22b",
               [0x4a9a, 0x2b94d]),
    "gamemodes": ("ece274f74d3cdec22d66b61661f7b91d41b5149b18b7354c52a9b04b04557f58",
                  [0x10e2db, 0x1e356c, 0x217a18, 0x2618b4, 0x2a5535]),
    "antiqueintro": ("e01868eba581661b9b272ab7420864982fb753468606627079b64ced8a045323", [0x40e]),
}
OLD = bytes.fromhex("F6 C2 D7 29 A8 04 51 3B")
# push.i32 0xCA6379D4, bge. Verify the operand as well as the branch
# before spending time rebuilding the full archive (vicerpf 0.5 script.rs).
NEW = bytes.fromhex("F6 C2 21 29 A8 04 A7 76")
require((NEW[2] ^ 0x85) * 0x6D % 256 == min(SLOTS) & 255, 'wrong wardrobe lower bound')
UPPER = OLD[:6] + bytes.fromhex("39 5D")
BASE = 0x50000000
POOL = 0x180
TYPES = range(0x19a110, 0x21fcf0, 136)
SLOT_TYPE = 0x1d8a78
ITEM_TYPES = (0x1cf288, 0x1d2720, 0x1db9c0, 0x1f5b50)
SLOT_IDS = tuple(int(i,16) for i in """
85cfe63f 880274e1 89db5aec 9c0b9d3b 9d26590d 9dc7a0b3 a1205245 a714bf1a b8a05664 ca6379ea
d7dcbfc1 e251a9c6 e2c176d8 ebb951c3 fad4d047 fd375f91 fefd631d 1116fccb 13cbed55 1d58649e
2750d0b2 3db5f65a 41e5e6b6 44a72b72 548503aa 563e915a 5ced8cf1 5f255430 687cb981 6d89bedc 765d2dbe
""".split())

def word(b, i):
    return unpack_from("<I", b, i)[0]

def put(b, i, value):
    pack_into("<I", b, i, value)

def enum(b, desc, size=4):
    require(desc in TYPES and word(b, desc+32) == 0x80000029, "not an enum")
    p = word(b, desc+40) - BASE
    n = word(b, desc+48)
    first = POOL + word(b, p)
    require(POOL <= first < first+n*size <= TYPES.start, "bad enum bounds")
    return first, p, unpack_from(f"<{n}I", b, first)

def merge(old, more):
    # The VM sorts these as signed int32. The engine registry is unsigned.
    result = sorted((*old, *more), key=lambda k: k ^ 0x80000000)
    require(len(result) == len(set(result)), "enum collision")
    return result

def relocate(src, out):
    """Preserve code and resource lengths, the metadata pool and all type indices.

    Two duplicated immutable value arrays can share their identical copies. This
    frees 340 + 372 bytes inside the pool. Store the extended slot list there.
    Four large item enums grow in place. Move their following metadata (including
    three small neighboring lists) to the remaining room and fix both pointer kinds.
    """
    require(word(src, 0xf0) == BASE+POOL and word(src, 0x30) == BASE+TYPES.start
            and word(src, 0x28) == len(TYPES), "native module layout")
    for start, end, twin in [(0x47998, 0x47aec, 0x5400), (0x75e42, 0x75fb6, 0x222b9)]:
        twin_end = twin + end-start
        require(src[start:end] == src[twin:twin_end] and word(src, twin_end) == twin-POOL
                and word(src, end) == start-POOL and src.count(pack("<I", start-POOL)) == 1,
                "expected a private duplicate array")
        put(out, end, twin-POOL)
    first, link, values = enum(src, SLOT_TYPE)
    require((first, link, values) == (0x83294, 0x83310, SLOT_IDS), "slot values")
    pack_into("<53I", out, 0x47998, *merge(values, SLOTS))
    put(out, link, 0x47998-POOL)
    put(out, SLOT_TYPE+48, 53)
    # Descriptor, expected size, range immediately after the values, new location,
    # adjacent enum's pool-relative link (if present), expected tagged references.
    moves = [
        (ITEM_TYPES[0], 41210, 0x75349, 0x753c5, 0x47a6d, 0x753c5, 3),
        (ITEM_TYPES[1], 5430,  0x7c91a, 0x7c982, 0x75e42, 0x7c982, 3),
        (ITEM_TYPES[2], 39796, 0xab8d7, 0xab93b, 0x75eab, None,    6),
        (ITEM_TYPES[3], 39377, 0x13fcdd,0x13fd45,0x75f11,0x13fd19,4),
    ]
    occupied = set(range(0x47998, 0x47998+212))
    for desc, count, start, end, dst, adjacent, refs in moves:
        first, link, values = enum(src, desc)
        require(len(values) == count and set(ORIGINAL) <= set(values) and
                first+4*count == link == start and end-start >= 4*len(ITEMS), "wrong item enum")
        free = range(dst, dst + end-start)
        require(not occupied.intersection(free) and all(0x47998 <= i < 0x47aec or
                0x75e42 <= i < 0x75fb6 for i in free), "relocation overlap")
        occupied.update(free)
        out[dst:dst+end-start] = src[start:end]
        delta = dst-start
        pointers = []
        for d in TYPES:
            for pos in (d+40, d+96):
                target = word(src, pos)-BASE
                if start <= target < end:
                    require(word(src, pos+4) == 0, "tagged pointer")
                    pointers.append(pos)
                    put(out, pos, BASE+target+delta)
        require(len(pointers) == refs, "pointer count")
        if adjacent:
            rel = word(src, adjacent)
            require(start <= POOL+rel < end and src.count(pack("<I", rel)) == 1,
                    "adjacent enum pointer")
            put(out, adjacent+delta if adjacent < end else adjacent, rel+delta)
        pack_into(f"<{count+len(ITEMS)}I", out, first, *merge(values, ITEMS))
        put(out, desc+48, count+len(ITEMS))
    check_enums(src, out)

def check_enums(before, after):
    seen = set()
    for d in TYPES:
        if word(before,d+32) != 0x80000029 or not word(before,d+48):
            continue
        oldloc = word(before, d+40)-BASE
        newloc = word(after, d+40)-BASE
        oldstart = word(before, oldloc)+POOL
        newstart = word(after, newloc)+POOL
        count = word(before,d+48)
        if d in (*ITEM_TYPES, SLOT_TYPE):
            seen.add(d)
            want = merge(enum(before,d)[2], SLOTS if d == SLOT_TYPE else ITEMS)
            require(list(enum(after,d)[2]) == want, "wrong enum membership")
        else:
            # Other underlying types include byte and 64-bit enums.
            require(count == word(after,d+48), "other count")
            size = oldloc-oldstart
            require(size in (count, count*2, count*4, count*8)
                    and before[oldstart:oldloc] == after[newstart:newstart+size],
                    "unrelated enum changed")
    require(len(seen) == 5, "enum coverage")

def transform(name, src):
    fingerprint, offsets = SITES[name]
    require(sha256(src).hexdigest() == fingerprint, f"unexpected {name}.zscript")
    code = word(src, 0xe8)-BASE
    length = word(src, 0xf8)
    positions = [code+i for i in offsets]
    require(code+length <= len(src) and src.count(OLD) == len(offsets), "site count")
    for i in positions:
        sig = src[i-120:i+24]
        require(code <= i-120 and i+24 <= code+length and src[i:i+8] == OLD
                and UPPER in sig[:120] and src.count(sig) == 1, f"ambiguous {name}+{i-code:x}")
    out = bytearray(src)
    if name == "native":
        relocate(src, out)
    for i in positions:
        out[i:i+8] = NEW
    require(len(src) == len(out) and OLD not in out and out.count(NEW) == len(offsets), "patch count")
    return out

def patch(original, edited):
    files = list(original.glob("*.zscript"))
    require(len(files) == 745 and sum(p.read_bytes().count(OLD) for p in files) == 18,
            "unexpected story archive")
    changes = {name: transform(name, (original/(name+".zscript")).read_bytes()) for name in SITES}
    edited.mkdir(parents=True)
    for name, data in changes.items():
        (edited/(name+".zscript")).write_bytes(data)
    print("PASS 18 distinct comparison sites and five expanded enums")

def prove(original, edited, back):
    paths = {p.name for p in original.iterdir()}
    require(paths == {p.name for p in back.iterdir()} and len(paths) == 745, "lost scripts")
    changed = set()
    for name in paths:
        src, got = (original/name).read_bytes(), (back/name).read_bytes()
        if src == got:
            continue
        changed.add(name)
        require(got == (edited/name).read_bytes() and len(src) == len(got), name)
        code = word(src, 0xe8)-BASE
        restored = bytearray(got)
        for off in SITES[Path(name).stem][1]:
            i = code+off
            require(got[i:i+8] == NEW and src[i:i+8] == OLD, "comparison")
            restored[i:i+8] = OLD
        require(restored[code:] == src[code:], "unintended bytecode edit")
        if name == "native.zscript":
            check_enums(src, got)
        else:
            require(restored == src, "unintended metadata edit")
    require(changed == {n+".zscript" for n in SITES}, "changed file set")
    print("PASS all 745 decoded scripts, exactly four changed, all other bytecode unchanged")
