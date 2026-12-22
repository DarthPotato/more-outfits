"""Give vicerpf 0.5.0 a matching PSIN shape before it writes the actual XML values.

Only for these three exact stock ZMTs. Intermediate archives never go into loose.
See vicerpf src/pso.rs for the format. Keep block numbers and all existing child
offsets stable, give clones private arrays, and sort whole records with references.
"""
from hashlib import sha256
from struct import unpack_from, pack_into, pack
from outfits_edit import ORIGINAL, ITEMS, require

SOURCE = {
    "catalog_sp": "604b1e3c6962a2826543e671f62472b92e0891b91a7ef2a6277cd27e9d461b8c",
    "catalog_shop_sp": "4447aae240ce69cab0d41e73b75fbaf0e6b49bbf28084e1d7c21be69e763fc8a",
    "catalog_price_sp": "c5b515bfb5518ae2ba7b5b2700b3703ea95b37923f38ecf1b3621518e0691e8c",
}

def blocks(raw):
    h = 8
    while raw[h+8:h+16] == b"\xaa"*8:
        h += 16
    pos = h + 8
    result = {}
    for i in range(8, h, 16):
        size = unpack_from("<I", raw, i+4)[0]
        result[i//16 + 1] = bytearray(raw[pos:pos+size])
        pos += (size+15) & ~15
    require(pos == unpack_from(">I", raw, 4)[0], "bad PSIN end")
    return result

def child(b, row, at, count, stride, dest):
    ref, n, cap = unpack_from("<QHH", row, at)
    source, offset = ref & 0xfffff, ref >> 20
    data = b[source][offset:offset + count*stride]
    require(n == cap == count and len(data) == count*stride, "child layout changed")
    pack_into("<Q", row, at, dest | len(b[dest]) << 20)
    b[dest].extend(data)

def expand(b, root, at, target, n, size, nested=(), ordered=True, shared=False):
    header = b[root]
    ref, length, capacity = unpack_from("<QHH", header, at)
    require(length == capacity == n and ref & 0xfffff == target, "array header changed")
    off = ref >> 20
    data = b[target]
    rows = {}
    for i in range(off, off + n*size, size):
        row = data[i:i+size]
        require(len(row) == size, "short row")
        rows[unpack_from("<I", row)[0]] = row
    require(len(rows) == n and set(ORIGINAL) <= rows.keys(), "missing templates")
    require(list(rows) == sorted(rows) if ordered else tuple(rows) == ORIGINAL, "order")
    for key in ITEMS:
        row = rows[ORIGINAL[0]].copy()
        # Leave inner keys and slot fields for the actual XML edit.
        if ordered:
            pack_into("<I", row, 0, key)
        for spec in nested:
            child(b, row, *spec)
        rows[key] = row
    expanded = b"".join(rows[k] for k in (sorted(rows) if ordered else rows))
    if shared:  # shop arrays are slices of shared blocks
        pack_into("<Q", header, at, target | len(data) << 20)
        data.extend(expanded)
    else:
        require(off == 0 and len(data) == n*size, "expected dedicated block")
        b[target] = bytearray(expanded)
    pack_into("<HH", header, at+8, n+len(ITEMS), n+len(ITEMS))

def prepare(raw, name):
    require(sha256(raw).hexdigest() == SOURCE[name], "unknown stock " + name)
    b = blocks(raw)
    if name == "catalog_sp":
        expand(b, 15, 0x58, 19, 27114, 104, [(56, 1, 8, 2), (72, 3, 16, 22)])
        expand(b, 15, 0x110, 5, 22412, 48, [(32, 2, 24, 23)])
    elif name == "catalog_price_sp":
        expand(b, 20, 0x18, 21, 26696, 64, [(32, 1, 48, 12), (48, 1, 4, 16)])
    else:
        for start in (0x8b740-0x7cda0, 0x9a000-0x7cda0):
            require(b[6][start:start+4] == pack("<I", 0xc2c6a68b), "Saved Outfits")
            expand(b, 6, start+40, 2, 10, 24, ordered=False, shared=True)
        for at, n in ((0x110, 2321), (0x200, 2480)):
            expand(b, 5, at, 4, n, 8, shared=True)
    out = bytearray(raw[:16 + 16*len(b)])
    for i, block in b.items():
        pack_into("<I", out, 16*i-4, len(block))
        out.extend(block)
        out.extend(b"\0" * (-len(out) % 16))
    pack_into(">I", out, 4, len(out))
    out.extend(raw[unpack_from(">I", raw, 4)[0]:])
    # vicerpf recomputes CHKS on the mandatory second pack with the XML.
    require(blocks(out) == b, "layout readback")
    return out
