"""Read-only release checks. Only the temporary working folder is written.
Usage: python -B audit_package.py VICERPF GAME TEST-INSTALL SCRATCH
Use the complete test-install folder and a short, writable SCRATCH directory.
"""
from pathlib import Path
from argparse import ArgumentParser
from hashlib import sha256
import os
import re
import struct
import subprocess
import shutil
import uuid

from outfits_edit import ORIGINAL, ITEMS, NAMES, SLOTS, OUTPUT, xml, digest, require
from psin_layout import blocks
from scripts_edit import SITES, SLOT_TYPE, SLOT_IDS, ITEM_TYPES, transform, enum

MASTER = 'script_story000_master.rpf'
REL = Path('levels/americas/script') / MASTER

def check_chks(b):
    # vicerpf src/pso.rs, checksum(): seeded signed-byte Jenkins checksum.
    require(b[-20:-12] == b'CHKS\x00\x00\x00\x14', 'missing PSIN checksum')
    n, want = struct.unpack_from('>II', b, len(b)-12)
    require(n == len(b), 'wrong PSIN length')
    h = 0x3fac7125
    for c in memoryview(b[:-12] + bytes(8) + b[-4:]).cast('b'):
        h = ((h + c) * 1025) & 0xffffffff
        h ^= h >> 6
    h = (h * 9) & 0xffffffff
    h ^= h >> 11
    require((h * 32769) & 0xffffffff == want, 'bad PSIN checksum')

def check_tables(name, raw):
    b = blocks(raw)
    def rows(parent, pos, n, stride, ordered=True):
        ref, count, cap = struct.unpack_from("<QHH", parent, pos)
        block = b[ref & 0xfffff]
        i = ref >> 20
        require(count == cap == n and i+n*stride <= len(block), "invalid array bounds")
        result = {u32(block, j):block[j:j+stride] for j in range(i, i+n*stride, stride)}
        require(len(result)==n, "duplicate key")
        if ordered:
            require(list(result)==sorted(result), "unsorted index")
        return result
    def u32(row, i):
        return struct.unpack_from("<I", row, i)[0]
    keys = ORIGINAL + ITEMS
    if name == "catalog_sp":
        items = rows(b[15], 0x58, 27136, 104)
        presentation = rows(b[15], 0x110, 22434, 48)
        for k in keys:
            require(u32(items[k], 16)==u32(presentation[k], 8)==k and
                    u32(items[k], 20)==0x857a36bb, "item or presentation")
        ids = tuple(u32(items[k], 48) for k in keys)
        require(len(set(ids))==32 and set(ids[:10]) <= set(SLOT_IDS) and ids[10:]==SLOTS,
                "item-to-slot mapping")
        require(tuple(struct.unpack_from("<Q",items[k],40)[0] for k in ITEMS)==NAMES,
                "item names")
    elif name == "catalog_price_sp":
        prices = rows(b[20], 24, 26718, 64)
        for k in keys:
            require(u32(prices[k], 8)==k and k in rows(prices[k], 32, 1, 48) and
                    0xe4df46d5 in rows(prices[k], 48, 1, 4), "price data")
    else:
        for pos, rev, n in [(0x8b740-0x7cda0,0x110,2343),(0x9a000-0x7cda0,0x200,2502)]:
            require(u32(b[6],pos)==0xc2c6a68b and
                    tuple(rows(b[6],pos+40,32,24,False))==keys, "Saved Outfits")
            reverse = rows(b[5],rev,n,8)
            require(all(u32(reverse[k],4)==0xc2c6a68b for k in keys), "wrong parent")


def check_branch(lines, loc):
    # Interpret the signed comparisons between the upper guard and the modified
    # branch. Other instructions in this window reload the selector or return.
    indexes = {ip:i for i,(ip,_) in enumerate(lines)}
    at = indexes[loc]
    start = max(i for i in range(at) if lines[i][1]==b"push.i32 -899450390")
    require(lines[start+1][1].startswith(b"bgt L_") and
            int(lines[start+1][1][6:],16) > loc+6, "upper guard")
    def route(value, stock):
        ip = start
        while ip <= at:
            address, op = lines[ip]
            if op.startswith((b"ldloc",b"ldthisind",b"ldfld",b"ldarg")):
                ip += 1
                continue
            if op.startswith((b"jmp ", b"ret")):
                return op
            require(op.startswith(b"push.i32 "), "unknown selector instruction")
            threshold = int(op.split()[1])
            cond, label = lines[ip+1][1].split()
            if address==loc and stock:
                threshold, cond = -899450390, b"beq"
            if {b"bgt":value>threshold, b"beq":value==threshold, b"bge":value>=threshold}[cond]:
                dest = int(label[2:],16)
                if dest > loc+6:
                    return label
                require(indexes[dest]>ip, "back edge")
                ip = indexes[dest]
            else:
                ip += 2
        return b"fallthrough"
    original = route(-899450390, True)
    for k in (*SLOT_IDS, *SLOTS, min(SLOTS)-1, max(SLOTS)+2):
        signed = k if k < 2**31 else k-2**32
        want = original if k in SLOTS else route(signed, True)
        require(route(signed, False)==want, f"selector {loc:x} / {k:x}")


def compare_listings(before, after, offsets):
    # Reverse precisely two equal-length token changes per site. This also
    # checks every branch target and leaves all trunk instructions intact.
    data = bytearray(after.read_bytes())
    for loc in offsets:
        at = data.index(f" {loc:x}  push.i32 -899450412".encode())
        window = data[max(0,at-1200):at+100]
        lines = [(int(ip,16),op.strip()) for ip,op in
                 re.findall(rb"(?m)^ +([0-9a-f]+)  (.+)$", window)]
        check_branch(lines,loc)
        for ip, new, old in ((loc, b'push.i32 -899450412', b'push.i32 -899450390'),
                             (loc+6, b'bge L_', b'beq L_')):
            prefix = f" {ip:x}  ".encode()
            pos = data.index(prefix+new,at,at+100)+len(prefix)
            data[pos:pos+len(new)] = old
    require(data == before.read_bytes(), 'additional instruction or label change')


def audit(vicerpf, game, package_root, tmp, standalone=False):
    mount = package_root / "loose/moreoutfits/story000"
    garage = package_root / "loose/twocar-garages/story000"
    archives = {n:(garage if n=="catalog_sp" else mount)/"data/itemdatabase"/(n+".rpf")
                for n in OUTPUT}
    plugin = package_root / "MoreOutfits.asi"
    parent = package_root / "rpf/pack/story000/story000_script.rpf"
    want = {plugin, parent, *archives.values(), package_root/"INSTALL-TEST.md"}
    require(want == {p for p in package_root.rglob("*") if p.is_file()}, "install file list")
    require(plugin.read_bytes()==(Path(__file__).resolve().parents[1]/"build/MoreOutfits.asi").read_bytes(),
            "wrong plugin")
    exe = game/'game_scarlett_master.exe'
    def run(*cmd):
        subprocess.run([vicerpf, *cmd, '--exe', exe], check=True, cwd=tmp,
                       env=dict(os.environ, TMP=str(tmp), TEMP=str(tmp)),
                       creationflags=getattr(subprocess, 'BELOW_NORMAL_PRIORITY_CLASS', 0))
    require(sha256(exe.read_bytes()).hexdigest() ==
            'e95020b2fa4a721db3df59fdecf75621730ac559d8835252f6c3b658d5a08993', 'game build')
    require(len(set(ITEMS + SLOTS))==44 and len(set(NAMES))==22, 'colliding key')
    for algorithm, expected in [("joaat",ITEMS), ("name64",NAMES)]:
        cmd = [vicerpf, "hash", algorithm, *(f"mo_wardrobe_slot_{i}" for i in range(11,33))]
        output = subprocess.check_output(cmd, cwd=tmp, env=dict(os.environ,TMP=str(tmp),TEMP=str(tmp)),
                                         creationflags=getattr(subprocess,"BELOW_NORMAL_PRIORITY_CLASS",0))
        require(tuple(int(t,16) for t in output.splitlines())==expected, algorithm)
    for name in OUTPUT:
        archive = archives[name]
        run('verify', archive, '--deep')
        run('extract', archive, '-o', tmp/'data')
        raw = (tmp/'data'/archive.name/(name+'.zmt')).read_bytes()
        check_chks(raw)
        check_tables(name,raw)
        run('convert', str(archive)+'/'+name+'.zmt', '-o', tmp/'xml')
        text = xml(tmp/'xml',name).read_text(encoding='utf8')
        require(digest(text) == OUTPUT[name][0 if standalone else -1], 'unexpected catalog '+name)
        print('PASS binary tables, XML and CHKS', name, flush=True)
    outer = game/'pack/story000/story000_script.rpf'
    run('extract', outer, '-p', REL.as_posix(), '-o', tmp/'game')
    original = tmp/'game'/outer.name/REL
    run('verify', parent, '--deep')
    run('extract', parent, '-o', tmp/'parent')
    run('extract', outer, '-o', tmp/'stock_parent')
    built, stock = tmp/'parent'/outer.name, tmp/'stock_parent'/outer.name
    def entries(root):
        return {p.relative_to(root) for p in root.rglob('*') if p.is_file()}
    require(entries(built) == entries(stock) and REL in entries(stock), 'parent inventory')
    for path in entries(stock) - {REL}:
        require((built/path).read_bytes() == (stock/path).read_bytes(), 'unexpected parent change')
    package = built/REL
    run('verify', package, '--deep')
    for key, archive in [('before', original), ('after', package)]:
        run('extract', archive, '-o', tmp/key)
        for name in SITES:
            run('convert', str(archive)+'/'+name+'.zscript', '-o', tmp/(key+'asm'))
    src, dst = tmp/'before'/MASTER, tmp/'after'/MASTER
    paths = {p.name for p in src.iterdir()}
    require(len(paths)==745 and paths=={p.name for p in dst.iterdir()}, 'script inventory')
    for entry in sorted(paths):
        name = Path(entry).stem
        old, new = (src/entry).read_bytes(), (dst/entry).read_bytes()
        if name not in SITES:
            require(old == new, 'unexpected change to '+entry)
            continue
        require(transform(name, old)==new and len(old)==len(new), 'unexpected bytes '+entry)
        compare_listings(tmp/'beforeasm'/MASTER/(entry+'.asm'),
                         tmp/'afterasm'/MASTER/(entry+'.asm'), SITES[name][1])
        if name == 'native':
            for desc in (*ITEM_TYPES, SLOT_TYPE):
                values = enum(old, desc)[2]
                updated = enum(new, desc)[2]
                orig = SLOT_IDS if desc == SLOT_TYPE else ORIGINAL
                extra = SLOTS if desc == SLOT_TYPE else ITEMS
                require(set(orig) <= set(values) and not set(extra).intersection(values), 'enum inputs')
                require(tuple(sorted(values + extra, key=lambda v:v^0x80000000)) == updated, 'enum order')
        print('PASS comparison listing', name, flush=True)
    print('PASS all 745 entries, 5 enums, 18 comparisons and no other instruction changes')

if __name__ == '__main__':
    ap = ArgumentParser(description=__doc__)
    ap.add_argument('--standalone', action='store_true', help='Expect stock garage data')
    for name in ('vicerpf','game','install','scratch'):
        ap.add_argument(name, type=Path)
    args = ap.parse_args()
    folder = args.scratch.resolve()
    require(folder.is_dir() and not folder.is_relative_to(args.game.resolve()), 'invalid scratch')
    # Inherit folder permissions so vicerpf can write in a restricted workspace.
    work = folder / ("audit-" + uuid.uuid4().hex[:8])
    work.mkdir()
    try:
        audit(args.vicerpf.resolve(), args.game.resolve(), args.install.resolve(), work, args.standalone)
    finally:
        require(work.resolve().parent == folder, "unexpected audit path")
        shutil.rmtree(work)
