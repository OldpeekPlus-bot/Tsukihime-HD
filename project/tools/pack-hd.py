"""Assemble the HD variant from the already-signed 1.0.10 resource payload."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import zipfile

from pack import built_libraries, native_inventory, verify_apk

BASE_SHA256 = "387ccb6e96e3928b56441d5898d2131600996bee268010b5b217d3da90b857bf"


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def nsa_members(stream, size):
    count, offset = struct.unpack(">HI", stream.read(6))
    encoded = stream.read(offset - 6)
    cursor = 0
    for _ in range(count):
        end = encoded.index(0, cursor)
        name = encoded[cursor:end].decode("ascii").replace("\\", "/")
        format_id, start, length, original = struct.unpack_from(">BIII", encoded, end + 1)
        if length <= 0 or offset + start + length > size:
            raise ValueError(f"Bad NSA member: {name}")
        yield {"file": name, "format": format_id, "archive_size": length, "original_size": original}
        cursor = end + 14


def create_apk(args):
    original_sha256 = digest(args.base_apk)
    published = "9249f6a186121d3022623511ebf14d7743813cd6d6fc63228a7da387470ec25c"
    current = (Path(__file__).resolve().parents[2] / "release" / "Tsukihime-HD-SHA256.txt").read_text().split()[0]
    if original_sha256 not in (BASE_SHA256, published, current):
        raise ValueError("Use a verified base or HD release APK")
    artwork_info = json.loads(args.artwork_overlay.with_name("artwork.json").read_text(encoding="utf-8"))
    artwork_sha256 = digest(args.artwork_overlay)
    if (artwork_info["source_apk_sha256"] != original_sha256
            or artwork_info["overlay_sha256"] != artwork_sha256):
        raise ValueError("Stale artwork manifest or NSA overlay")

    libraries = built_libraries(args.native_dir)
    native = native_inventory(libraries)
    with zipfile.ZipFile(args.base_apk) as base:
        entries = []
        manifest = base.read("assets/game-files.tsv").decode("utf-8")
        if original_sha256 in (published, current):
            manifest = "".join(line for line in manifest.splitlines(True) if not line.rstrip().endswith("\tarc1.nsa"))
        for line in manifest.splitlines():
            sha256, size, name = line.split("\t")
            entries.append({"file": name, "size": int(size), "sha256": sha256})
        if len(entries) != 14 or len({entry["file"] for entry in entries}) != 14:
            raise ValueError("Unexpected 1.0.10 resource list")
        original_nsa = base.getinfo("assets/game/arc.nsa")
        with base.open(original_nsa) as stream:
            nsa = list(nsa_members(stream, original_nsa.file_size))
        overlay = {"file": "arc1.nsa", "size": args.artwork_overlay.stat().st_size, "sha256": artwork_sha256}
        with args.artwork_overlay.open("rb") as stream:
            overlay_members = list(nsa_members(stream, overlay["size"]))
        if [row["file"] for row in overlay_members] != [row["file"] for row in artwork_info["artwork"]]:
            raise ValueError("Artwork index differs from archive manifest")

        with zipfile.ZipFile(args.linked) as linked, zipfile.ZipFile(
            args.output, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=3, allowZip64=False
        ) as out:
            for item in linked.infolist():
                out.writestr(item, linked.read(item))
            for dex in sorted(args.dex.glob("classes*.dex")):
                out.write(dex, dex.name)
            if "classes.dex" not in out.namelist():
                raise ValueError("Missing D8 output")
            for name, data in sorted(libraries.items()):
                out.writestr(name, data, compress_type=zipfile.ZIP_STORED)
            for entry in entries:
                path = "assets/game/" + entry["file"]
                with base.open(path) as src, out.open(path, "w") as dst:
                    shutil.copyfileobj(src, dst, 1024 * 1024)
            for name in base.namelist():
                if name.startswith("assets/licenses/"):
                    out.writestr(name, base.read(name))
            out.write(args.artwork_overlay, "assets/game/arc1.nsa", compress_type=zipfile.ZIP_STORED)
            out.writestr("assets/game-files.tsv",
                         manifest + f"{overlay['sha256']}\t{overlay['size']}\t{overlay['file']}\n")
    entries.append(overlay)
    report = {
        "edition": "Tsukihime 1.0.10 HD art with playback toggle",
        "source_apk_sha256": original_sha256,
        "engine_revision": "08f744b31cc1907b66a15f0402e62321a131ed81",
        "payload_bytes": sum(entry["size"] for entry in entries),
        "payload": entries,
        "arc_nsa_members": nsa,
        "hd_arc_nsa_members": overlay_members,
        "hd_scale": artwork_info["scale"],
        "hd_counts": artwork_info["counts"],
        "native_libraries": native,
    }
    args.report.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"Copied 14 original game files, added {len(overlay_members)} HD pictures.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify", type=Path)
    for flag in ("base-apk", "artwork-overlay", "native-dir", "linked", "dex", "output", "report"):
        parser.add_argument("--" + flag, type=Path)
    args = parser.parse_args()
    if args.verify:
        verify_apk(args.verify, args.report)
    else:
        create_apk(args)


if __name__ == "__main__":
    main()
