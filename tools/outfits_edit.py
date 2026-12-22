"""Offline editor for Xbox 1.0.2.1 vicerpf XML. No XML reformatting or in-place writes."""
from hashlib import sha256
from pathlib import Path
from argparse import ArgumentParser
import re

# vicerpf hash joaat / name64 mo_wardrobe_slot_11 ... mo_wardrobe_slot_32
ITEMS = tuple(int(s, 16) for s in """
38654A29 24D8230F 172987B2 8F66782A 8194DC87 6E39B5D1 C7636823 B8BDCAD8 A3EFA13C 18F60633
8BBFEBC1 763DC0BD 6E3B30B8 5FF19425 D32F7A9F C478DD32 D94306D2 E6F9A23F 3DC94FDD 1C928C8C 5FD21306 7225B7AD
""".split())
NAMES = tuple(int(s, 16) for s in """
9AA15A8E7DFA78B2 8617E6689A433007 42C51CA3F2A52972 EB1709F3C324A48B 470EA6FEDA64C820
01FB88A4BB65FA58 FD6DFAE4471B92B1 6C80D55B82A5D2A8 373B3DFEBA3FD773 1A7E73C2D717DBFF
84BFCB61D158C4AE 489C8085BA131226 352707F422BD385F 1FC8186C481C25DC 8A1B49D616E868F5
0B6226DC26D517FC 29F874208F82B653 4A35ADF47D847D4F 37BBBBCF2C99C0CB 6C7E5C84E25C7ACE 0E8FD40B369EEED0 8EC3C34DA8C53FCE
""".split())
SLOTS = tuple(range(0xCA6379D6, 0xCA6379EA)) + (0xCA6379D4, 0xCA6379D5)  # Retain earlier save IDs
ORIGINAL = (0x08BD7232, 0x1B501757, 0x698933EC, 0x5B4B9771, 0x4CD67A87,
            0x3EAFDE3A, 0xB20AC4EE, 0xA518AB0A, 0x967E0DD5, 0x4C28756B)
# Full XML data fingerprints. Only the vicerpf comment and line endings may vary.
# The second item catalog is the result of the 11 Two-Car Garages substitutions.
INPUT = {
    "catalog_sp": ("286ecca49f072620c31ea63ed58f5eb29c0cfb7715775f93c966b937c8535d1d",
                   "2a5484f88fb305a3e30c1597b5fa9182fdd6cca6e3b5d593194db8527e03627e"),
    "catalog_shop_sp": ("39453c90daae7b93bdce8c76ee639869dc0da4a46481d2c68f8ee1935524c89e",),
    "catalog_price_sp": ("f5fc3f681e2ce0a59945207adc59efe49d7aade133a36a96134409398c6d286f",),
}
OUTPUT = {
    "catalog_sp": ("514e849ca3dbcc8f67fffd8c7e00d6c2329cd522d408752c890dee8adf75a144",
                   "32d2c18b7e295554f6d9b0a3080b3d347b8f89f2c3f78cfdbd5380e88b183d6f"),
    "catalog_shop_sp": ("e77eb4d7157a04f2d7e1c424ae52d1c7f4fb5890768dc4aa8d3647db3d8a9f7b",),
    "catalog_price_sp": ("6f8a738992fbd4907ffc87d70d086eb4f81f3d8d1a1e61e4d6022b4baca4bf84",),
}

def require(condition, reason):
    if not condition:
        raise ValueError(reason)

def le(value, size=4):
    return value.to_bytes(size, "little").hex()

def digest(text):
    lines = text.split("\n", 2)
    require(len(lines) == 3 and lines[0] == '<?xml version="1.0"?>'
            and re.fullmatch(r"<!-- PSIN data \(vicerpf\): (?:(?!--).)* -->", lines[1]),
            "unexpected XML header")
    return sha256(lines[2].encode()).hexdigest()

def table(text, tag, indent, count, kind, field, anchor="", ordered=True):
    """Splice one known array. Keep every original item byte-for-byte."""
    pad = " " * indent
    header = f'{pad}<_0x{tag} n="{count}">\n'
    start = text.index(anchor) + len(anchor) if anchor else 0
    if not anchor:
        require(text.count("\n" + header) == 1, f"ambiguous table {tag}")
    left = text.index(header, start)
    if anchor:
        require(left == start, f"wrong table after {anchor}")
    end = text.index("\n" + pad + f"</_0x{tag}>", left) + 1
    body = text[left+len(header):end]
    prefix = f'{pad}  <Item type="_0x{kind}">\n'
    parts = body.split(prefix)
    require(parts[0] == "" and len(parts) == count + 1, f"bad count {tag}")
    rows = {}
    for part in parts[1:]:
        m = re.match(r' +<' + field + r' hex="1">([0-9a-f]+)</' + field + '>\n', part)
        require(m and part.endswith(pad + "  </Item>\n"), f"bad row {tag}")
        key = int.from_bytes(bytes.fromhex(m[1]), "little")
        require(key not in rows, f"duplicate in {tag}")
        rows[key] = prefix + part
    require((list(rows) == sorted(rows) if ordered else tuple(rows) == ORIGINAL)
            and set(ORIGINAL) <= rows.keys(), f"unexpected order or missing items in {tag}")
    base = rows[ORIGINAL[0]]
    if field == "_0xD3B360C4":
        require(all(">8ba6c6c2<" in rows[k] for k in ORIGINAL), "wrong shop parent")
    for item, slot, name in zip(ITEMS, SLOTS, NAMES, strict=True):
        require(item not in rows, f"collision {item:08X}")
        entry = base.replace(le(ORIGINAL[0]), le(item))
        if kind == "00000101":
            require("c6a951e2" in base and "612362be00e027ab" in base and "bb367a85" in base,
                    "unexpected slot template")
            entry = entry.replace("c6a951e2", le(slot)).replace("612362be00e027ab", le(name, 8))
        if kind == "00000100":
            # Opaque PSIN array of one word, allocated in block 16 by psin_layout.
            ref = 16 | ((139240 + 4 * ITEMS.index(item)) << 20)
            entry = entry.replace("1000004c00000000", le(ref, 8))
        rows[item] = entry
    keys = sorted(rows) if ordered else list(rows)
    new = header.replace(str(count)+'">', str(len(rows))+'">') + "".join(rows[k] for k in keys)
    return text[:left] + new + text[end:]

def edit(name, s):
    if name == "catalog_sp":
        s = table(s, "C53812FF", 4, 27114, "00000101", "_0x6098A50E")
        return table(s, "50B297C8", 2, 22412, "00000106", "_0x6098A50E")
    if name == "catalog_price_sp":
        return table(s, "77378909", 2, 26696, "00000100", "_0x6098A50E")
    require(name == "catalog_shop_sp", "wrong catalog")
    for shop, count in (("cb694358", 2321), ("79f9f7d1", 2480)):
        owner = f'      <_0x38E4FA9C hex="1">{shop}00000000</_0x38E4FA9C>\n'
        parent = s.index('                  <kEY hex="1">8ba6c6c2</kEY>', s.index(owner))
        pos = s.index('                  <_0x4DF9D633 n="10">', parent)
        anchor = s[parent:pos]
        require("c7da5d8c" in anchor and len(anchor) < 1400, "Current Outfit missing")
        # The two parent rows are identical. Restrict the search to this shop.
        at = s.index(owner)
        s = s[:at] + table(s[at:], "4DF9D633", 18, 10, "2A3854F6", "kEY", anchor, False)
        reverse = f'      <kEY hex="1">{shop}00000000</kEY>\n'
        s = table(s, "A8A86A60", 6, count, "CD89D43A", "_0xD3B360C4", reverse)
    return s

def xml(root, name):
    return root / (name + ".rpf") / (name + ".zmt.xml")

def build(source, out, catalog=None):
    plan = {}
    for name in INPUT:
        path = catalog if name == "catalog_sp" and catalog else xml(source, name)
        require(path.resolve() != xml(out, name).resolve(), "choose a separate output folder")
        data = path.read_bytes()
        s = data.decode("utf-8").replace("\r\n", "\n")
        h = digest(s)
        done = h in OUTPUT[name]
        require(done or h in INPUT[name], f"unknown or partially edited {name}: {h}")
        plan[name] = (data, s, h, done)
    require(len({row[3] for row in plan.values()}) == 1, "mixed edited and unedited catalogs")
    for name, (data, s, h, done) in plan.items():
        if not done:
            result = edit(name, s)
            require(digest(result) == OUTPUT[name][INPUT[name].index(h)], f"wrong result {name}")
            data = (result.replace("\n", "\r\n") if b"\r\n" in data else result).encode()
        dst = xml(out, name)
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_bytes(data)
        print(name, "already patched" if done else "added 22 slots")

if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path, help="folder containing catalog_*.rpf/*.zmt.xml")
    cli.add_argument("out", type=Path)
    cli.add_argument("--catalog", type=Path, help="override catalog_sp XML with Two-Car Garages XML")
    args = cli.parse_args()
    build(args.source, args.out, args.catalog)
