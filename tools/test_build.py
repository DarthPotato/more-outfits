"""Offline tests and loose-archive builder. Runs in an empty work directory."""
from argparse import ArgumentParser
from pathlib import Path
import hashlib
import os
import shutil
import subprocess

from outfits_edit import INPUT, ITEMS, NAMES, SLOTS, build, digest, le, require, xml
from psin_layout import prepare

def check_xml(inputs, edited, work, garage):
    again = work / "again"
    build(edited, again)
    for name, count in zip(INPUT, (4, 4, 3)):
        original = (garage if name == "catalog_sp" and garage else xml(inputs, name)).read_text("utf8")
        data = xml(edited, name).read_bytes()
        require(data == xml(again, name).read_bytes(), "second edit changed XML")
        text = data.decode()
        for key in ITEMS:
            require(text.count(le(key)) == count, f"{name}: {key:X}")
        if name == "catalog_sp":
            for slot, label in zip(SLOTS, NAMES):
                require(text.count(le(slot)) == text.count(le(label, 8)) == 1, "slot identity")
            for v in ("5b3914b6", "de5cd587"):
                require(original.count(v) == text.count(v), "garage edits lost")
        if name == "catalog_shop_sp":
            for n in (2343, 2502):
                require(f'<_0xA8A86A60 n="{n}">' in text, "missing reverse list")
        del original, text, data
    bad = xml(again, "catalog_sp")
    bad.write_bytes(bad.read_bytes().replace(b'c6a951e2', b'00000000', 1))
    try:
        build(again, work / "rejected")
    except ValueError as e:
        require("partially edited" in str(e), "unexpected rejection")
    else:
        raise ValueError("accepted corrupt catalog")
    require(not (work / "rejected").exists(), "partial output")
    print("PASS idempotence, identity, garage counts and rejection")

def twocar(a, work, run, base):
    # Feed only the two extracted game tables to the garage builder.
    estate = "levels/americas/script_data.rpf/realestate_data.zmt"
    run("convert", str(base) + "/" + estate, "-o", work / "estate")
    clean = xml(work / "fresh", "catalog_sp")
    real = work / "estate" / base.name / (estate + ".xml")
    root = work / "twocar"
    subprocess.run(["node", a.twocar / "scripts/twocar.js", "build", clean, real,
                    a.twocar / "data/garages.json", root], check=True, cwd=work,
                   env=dict(os.environ, TMP=str(work), TEMP=str(work)),
                   creationflags=getattr(subprocess, "BELOW_NORMAL_PRIORITY_CLASS", 0))
    built = root / "pack/story000/story000.rpf"
    combined = xml(built / "data/itemdatabase", "catalog_sp")
    require(digest(combined.read_text("utf8")) == INPUT["catalog_sp"][1], "unknown garage edits")
    old, new = clean.read_bytes(), combined.read_bytes()
    require(old.count(b"5b3914b6")-new.count(b"5b3914b6")==11 and
            new.count(b"de5cd587")-old.count(b"de5cd587")==11, "garage substitutions")
    if a.garage:
        sibling = a.garage.parents[2] / "levels/americas/script_data.rpf"
        run("convert", str(sibling) + "/realestate_data.zmt", "-o", work / "installed")
        installed = work / "installed/script_data.rpf/realestate_data.zmt.xml"
        def body(path):
            return path.read_text("utf8").split("\n", 2)[2]
        require(body(installed) == body(built / (estate + ".xml")), "different garage location edits")
        print("PASS garage real estate matches installed script_data")
    return combined


def catalogs(a, work, run):
    base = a.game / "pack/story000/story000.rpf"
    mini = work / "base/story000.rpf/data/itemdatabase"
    edits = work / "xml"
    for name in INPUT:
        archive = mini / (name + ".rpf")
        run("extract", base, "-p", "data/itemdatabase/" + archive.name, "-o", work / "base")
        run("extract", archive, "-o", work / "raw")
        run("convert", str(archive) + f"/{name}.zmt", "-o", work / "fresh")
        p = Path(name + ".rpf") / (name + ".zmt")
        target = work / "layout" / p
        target.parent.mkdir(parents=True)
        target.write_bytes(prepare((work / "raw" / p).read_bytes(), name))
    garage = None
    if a.garage:
        run("convert", str(a.garage) + "/catalog_sp.zmt", "-o", work / "garage")
        garage = xml(work / "garage", "catalog_sp")
        require(digest(garage.read_text("utf8")) == INPUT["catalog_sp"][1], "wrong garage mod")
    if a.twocar:
        generated = twocar(a, work, run, base)
        if garage:
            require(digest(generated.read_text("utf8")) == digest(garage.read_text("utf8")),
                    "garage catalog differs from twocar.js")
            print("PASS installed catalog matches twocar.js build")
        garage = generated
    build(work / "fresh", edits, garage)
    check_xml(work / "fresh", edits, work, garage)
    run("mod", "pack", mini, work / "layout", "-o", work / "stage")
    run("mod", "pack", work / "stage", edits, "-o", work / "packed")
    for name in INPUT:
        archive = work / "packed" / (name + ".rpf")
        run("convert", str(archive) + f"/{name}.zmt", "-o", work / "back")
        require(xml(edits, name).read_bytes() == xml(work / "back", name).read_bytes(),
                "full XML readback failed for " + name)
    dest = work / "verified/data/itemdatabase"
    dest.mkdir(parents=True)
    for name in INPUT:
        shutil.copyfile(work / "packed" / (name + ".rpf"), dest / (name + ".rpf"))
    print("PASS all three vicerpf XML readbacks (including comments)")

def scripts(a, work, run):
    from scripts_edit import patch, prove
    parent = a.game / "pack/story000/story000_script.rpf"
    path = Path("levels/americas/script/script_story000_master.rpf")
    run("extract", parent, "-p", path.as_posix(), "-o", work / "game")
    archive = work / "game" / parent.name / path
    run("extract", archive, "-o", work / "decoded")
    original = work / "decoded" / archive.name
    edited = work / "changes" / archive.name
    patch(original, edited)
    run("mod", "pack", archive.parent, edited.parent, "-o", work / "built")
    rebuilt = work / "built" / archive.name
    run("extract", rebuilt, "-o", work / "backscript")
    prove(original, edited, work / "backscript" / archive.name)
    # Both LMB reads must use the same parent, including DirectStorage.
    replacement = work / "parent_input" / parent.name / path
    replacement.parent.mkdir(parents=True)
    shutil.copyfile(rebuilt, replacement)
    target = work.parent / "rpf/pack/story000"
    target.mkdir(parents=True)
    run("mod", "pack", parent.parent, work / "parent_input", "-o", target)
    run("extract", target / parent.name, "-p", path.as_posix(), "-o", work / "check_parent")
    require((work / "check_parent" / parent.name / path).read_bytes() == rebuilt.read_bytes(),
            "nested script archive changed during parent rebuild")

def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("vicerpf", type=Path)
    parser.add_argument("output", type=Path, help="new scratch folder, will contain loose/story000")
    parser.add_argument("--game", type=Path, default=Path(r"C:\games\GTA6"))
    parser.add_argument("--garage", type=Path, help="installed Two-Car Garages catalog_sp.rpf")
    parser.add_argument("--twocar", type=Path, help="TwoCarGarages release folder (requires node)")
    parser.add_argument("--only", choices=["catalogs", "scripts"])
    a = parser.parse_args()
    for arg in ("game", "garage", "twocar"):
        if getattr(a, arg):
            setattr(a, arg, getattr(a, arg).resolve())
    dest = a.output.resolve()
    require(not dest.is_relative_to(a.game.resolve()), "output cannot be under the game")
    dest.mkdir(parents=True, exist_ok=False)
    work = dest / "intermediate"
    work.mkdir()
    tmp = str(work)
    try:
        def run(*args):
            subprocess.run([a.vicerpf.resolve(), *args, "--exe", a.game.resolve() / "game_scarlett_master.exe"],
                           check=True, cwd=work, env=dict(os.environ, TMP=tmp, TEMP=tmp),
                           creationflags=getattr(subprocess, "BELOW_NORMAL_PRIORITY_CLASS", 0))
        if a.only != "scripts":
            catalogs(a, work, run)
        if a.only != "catalogs":
            scripts(a, work, run)
        if a.only != "scripts":
            (dest / "loose").mkdir()
            (work / "verified").rename(dest / "loose/story000")
    finally:
        require(work.resolve() == dest / "intermediate", "unexpected scratch path")
        shutil.rmtree(work)
    for f in sorted(dest.rglob("*.rpf")):
        print(hashlib.sha256(f.read_bytes()).hexdigest(), f.relative_to(dest))

if __name__ == "__main__":
    main()
