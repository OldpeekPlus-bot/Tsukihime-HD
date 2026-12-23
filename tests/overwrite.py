"""Build and exercise the actual Android slot implementation in a disposable x86_64 AVD."""
import argparse
import pathlib
import subprocess
import tempfile

here = pathlib.Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument("--sdk", type=pathlib.Path, required=True)
parser.add_argument("--serial", required=True)
parser.add_argument("--baseline", type=pathlib.Path, help="Optional HD.9 ONScripter_file.cpp")
args = parser.parse_args()
adb = [str(args.sdk/"platform-tools/adb.exe"), "-s", args.serial]
clang = args.sdk/"ndk/28.2.13676358/toolchains/llvm/prebuilt/windows-x86_64/bin/clang++.exe"
source = next((here.parent/"engine-source").glob("*/src/onsyuri/ONScripter_file.cpp"))
template = (here/"overwrite.cpp.in").read_text("utf8")
if subprocess.check_output(adb+["shell","getprop","ro.kernel.qemu"]).strip() != b"1":
    raise SystemExit("Use a disposable emulator only")
with tempfile.TemporaryDirectory() as d:
    name = pathlib.Path(d).name
    for path, version in ((args.baseline, "original"), (source, "fixed")):
        if path is None:
            continue
        text = path.read_text("utf8")
        impl = text[text.index("using SlotBytes"):].split("\n}\n#endif",1)[0]
        if not impl.rstrip().endswith("}"):
            raise RuntimeError("Cannot locate slot namespace")
        cpp = pathlib.Path(d)/(version+".cpp")
        exe = pathlib.Path(d)/version
        cpp.write_text(template.replace("// SLOT_IMPLEMENTATION", impl), "utf8")
        subprocess.run([clang, "--target=x86_64-linux-android27", "-std=c++11", "-O2",
                        "-static-libstdc++", "-D"+version.upper(), cpp, "-lz", "-llog", "-o", exe], check=True)
        remote = "/data/local/tmp/"+name+"-"+version
        subprocess.run(adb+["push",str(exe),remote],check=True)
        try:
            subprocess.run(adb+["shell","chmod","700",remote],check=True)
            subprocess.run(adb+["shell",remote],check=True)
        finally:
            subprocess.run(adb+["shell","rm","-f",remote],check=True)
