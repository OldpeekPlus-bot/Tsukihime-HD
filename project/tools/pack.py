"""Assemble and verify the standalone APK using the active Windows edition."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zipfile


RELEASE_SHA256 = "cc88fa0efd3ff47b8e7b564b14ad210d724ca494ea6a914e5bc8330b925dad9c"
BASELINE = {
    "0.txt": "099b7b2ba63de771e6ad79eb0779beeaa7a6c9ccd96ada87ebd3daeb6c673050",
    "arc.nsa": "c6198b02fd7384d7f5ace683c604c058b7e01a97c49f96dccfc4fcd9a01070ba",
    "default.ttf": "47abbd99116646a21c0207c112ae2422ab8470722b9924b4ec788772d1d1e5b5",
}
LIBRARIES = {
    "libonsyuri.so", "libSDL2.so", "libSDL2_image.so", "libSDL2_mixer.so",
    "libSDL2_ttf.so", "liblua.so", "libjpeg.so", "libbz2.so",
}


def sha256(source):
    return hashlib.file_digest(source, "sha256").hexdigest()


def game_inventory(game_dir):
    sources = {
        "0.txt": game_dir / "0.txt",
        "arc.nsa": game_dir / "arc.nsa",
        "default.ttf": game_dir / "\u5fae\u8f6f\u7b80\u6977\u4f53.TTF",
    }
    for song in range(1, 11):
        name = f"bgm/{song:02d}.wav"
        sources[name] = game_dir / name

    entries = []
    for name, source in sources.items():
        with source.open("rb") as stream:
            digest = sha256(stream)
        if name in BASELINE and digest != BASELINE[name]:
            raise ValueError(f"{source} differs from the reviewed Windows baseline")
        entries.append({"file": name, "size": source.stat().st_size, "sha256": digest})
    return sources, entries


def nsa_inventory(source):
    assets = []
    with source.open("rb") as stream:
        count, base = struct.unpack(">HI", stream.read(6))
        index = stream.read(base - 6)
        position = 0
        for _ in range(count):
            end = index.index(0, position)
            filename = index[position:end].decode("ascii").replace("\\", "/")
            format_id, offset, size, original = struct.unpack_from(">BIII", index, end + 1)
            if base + offset + size > source.stat().st_size:
                raise ValueError(f"Archive member out of bounds: {filename}")
            assets.append({
                "file": filename, "format": format_id,
                "archive_size": size, "original_size": original,
            })
            position = end + 14
    return assets


def official_libraries(source):
    with source.open("rb") as stream:
        if sha256(stream) != RELEASE_SHA256:
            raise ValueError(f"Unexpected upstream APK digest: {source}")
    with zipfile.ZipFile(source) as package:
        return {
            name: package.read(name)
            for name in package.namelist()
            if name.startswith("lib/") and name.endswith(".so")
        }


def built_libraries(source):
    result = {}
    for file in sorted(source.glob("*/*.so")):
        result[f"lib/{file.parent.name}/{file.name}"] = file.read_bytes()
    return result


def elf_segment_alignments(data):
    if data[:4] != b"\x7fELF" or data[5] != 1:
        raise ValueError("A native library is not a little-endian ELF file")
    if data[4] == 2:
        phoff = struct.unpack_from("<Q", data, 32)[0]
        entsize, count = struct.unpack_from("<HH", data, 54)
        alignment_at = 48
        alignment_format = "<Q"
    else:
        phoff = struct.unpack_from("<I", data, 28)[0]
        entsize, count = struct.unpack_from("<HH", data, 42)
        alignment_at = 28
        alignment_format = "<I"
    segments = []
    for offset in range(phoff, phoff + count * entsize, entsize):
        if struct.unpack_from("<I", data, offset)[0] == 1:
            segments.append(struct.unpack_from(alignment_format, data, offset + alignment_at)[0])
    if not segments:
        raise ValueError("A native library has no loadable ELF segment")
    return segments


def native_inventory(libraries):
    entries = []
    abi_members = {}
    for name, data in sorted(libraries.items()):
        _, abi, file = name.split("/")
        abi_members.setdefault(abi, set()).add(file)
        alignment = min(elf_segment_alignments(data))
        if abi in ("arm64-v8a", "x86_64") and alignment < 16384:
            raise ValueError(f"{name}: smallest PT_LOAD alignment is {alignment}, need 16384")
        entries.append({
            "file": name, "size": len(data), "sha256": hashlib.sha256(data).hexdigest(),
            "minimum_PT_LOAD_alignment": alignment,
        })
    if "arm64-v8a" not in abi_members:
        raise ValueError("The intended Xiaomi 17 arm64-v8a ABI is missing")
    for abi, members in abi_members.items():
        if LIBRARIES - members:
            raise ValueError(f"{abi} missing {sorted(LIBRARIES - members)}")
    return entries


def create_apk(arguments):
    sources, entries = game_inventory(arguments.game)
    font_report = None
    if arguments.fonts:
        if not arguments.fallback_license:
            raise ValueError("Packaged fallback font requires its SIL OFL license")
        font_report = json.loads((arguments.fonts / "fonts.json").read_text(encoding="utf-8"))
        if font_report["legacy_font_sha256"] != BASELINE["default.ttf"]:
            raise ValueError("Prepared font came from a different Windows baseline")
        entries = [entry for entry in entries if entry["file"] != "default.ttf"]
        for name in ("default.ttf", "fallback.otf"):
            file = arguments.fonts / name
            sources[name] = file
            with file.open("rb") as stream:
                entries.append({"file": name, "size": file.stat().st_size, "sha256": sha256(stream)})
    nsa = nsa_inventory(sources["arc.nsa"])
    if arguments.native_dir:
        libraries = built_libraries(arguments.native_dir)
        build_type = "compiled from source"
    else:
        libraries = official_libraries(arguments.upstream_apk)
        build_type = "verified public upstream release"
    native = native_inventory(libraries)
    file_list = "".join(
        f"{entry['sha256']}\t{entry['size']}\t{entry['file']}\n" for entry in entries
    )

    with zipfile.ZipFile(arguments.linked) as linked, zipfile.ZipFile(
            arguments.output, mode="w", compression=zipfile.ZIP_DEFLATED,
            compresslevel=3, allowZip64=False) as output:
        for info in linked.infolist():
            output.writestr(info, linked.read(info))
        for dex in sorted(arguments.dex.glob("classes*.dex")):
            output.write(dex, dex.name)
        if "classes.dex" not in output.namelist():
            raise ValueError("D8 output is missing classes.dex")
        for name, data in sorted(libraries.items()):
            output.writestr(name, data, compress_type=zipfile.ZIP_STORED)
        for name, file in sources.items():
            output.write(file, "assets/game/" + name)
        output.writestr("assets/game-files.tsv", file_list)
        output.write(arguments.license, "assets/licenses/OnscripterYuri.txt")
        if arguments.fonts:
            output.write(arguments.fallback_license, "assets/licenses/NotoSerifCJK-OFL.txt")

    manifest = {
        "edition": "Windows root NScripter 2.61 / Tsukihime Ver.1.2",
        "engine_revision": "08f744b31cc1907b66a15f0402e62321a131ed81",
        "engine_provenance": build_type,
        "payload_bytes": sum(entry["size"] for entry in entries),
        "payload": entries,
        "fonts": font_report,
        "arc_nsa_members": nsa,
        "native_libraries": native,
    }
    arguments.report.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"Packed {len(entries)} game files, {len(nsa)} archive members and {len(native)} native libraries.")


def verify_apk(apk, report):
    manifest = json.loads(report.read_text(encoding="utf-8"))
    with zipfile.ZipFile(apk) as package:
        expected = {
            "assets/game/" + entry["file"]: entry for entry in manifest["payload"]
        }
        expected.update({entry["file"]: entry for entry in manifest["native_libraries"]})
        for name, entry in expected.items():
            info = package.getinfo(name)
            with package.open(info) as item:
                if info.file_size != entry["size"] or sha256(item) != entry["sha256"]:
                    raise ValueError(f"Incorrect APK entry: {name}")
        if set(name for name in package.namelist() if name.startswith("assets/game/")) != {
                name for name in expected if name.startswith("assets/game/")}:
            raise ValueError("APK contains files outside the reviewed game payload")
        with package.open("assets/game-files.tsv") as member:
            expected_index = "".join(
                f"{entry['sha256']}\t{entry['size']}\t{entry['file']}\n"
                for entry in manifest["payload"]
            ).encode("utf-8")
            if member.read() != expected_index:
                raise ValueError("The installed asset manifest does not match the reviewed payload")
    print(f"Verified {len(expected)} signed-APK entries against SHA-256 inventory.")


def main():
    arguments = argparse.ArgumentParser()
    mode = arguments.add_subparsers(dest="mode", required=True)
    pack = mode.add_parser("pack")
    for name in ("game", "linked", "dex", "license", "output", "report"):
        pack.add_argument(f"--{name}", required=True, type=Path)
    pack.add_argument("--fonts", type=Path)
    pack.add_argument("--fallback-license", type=Path)
    kind = pack.add_mutually_exclusive_group(required=True)
    kind.add_argument("--native-dir", type=Path)
    kind.add_argument("--upstream-apk", type=Path)
    verify = mode.add_parser("verify")
    verify.add_argument("apk", type=Path)
    verify.add_argument("report", type=Path)
    options = arguments.parse_args()
    if options.mode == "pack":
        create_apk(options)
    else:
        verify_apk(options.apk, options.report)


if __name__ == "__main__":
    main()


