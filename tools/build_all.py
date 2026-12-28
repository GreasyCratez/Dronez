"""Full standalone build and verification pipeline for GreasyCratez Dronez.

    python tools/build_all.py

Order: parameter contract -> programs -> DSP probe -> native build (params.json) -> skin over the baked plates ->
logo check -> tile and icon -> full SDK build (native + arm32 + arm64 + validator) -> host_sim -> preset_report_check
-> preview_ui -> package zip. The plates (panel_paint.py, then render_plates.py in Blender) are made separately.
"""
import json
import os
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
os.chdir(root)
sdk = Path(os.environ.get("MPC_SDK", root.parents[1])).resolve()
hand = Path(os.environ.get("GC_HANDBOOK", sdk / "plugins/GreasyCratez-Handbook"))
py = sys.executable


def run(*args, log=None):
    print(">", *args, flush=True)
    r = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    text = r.stdout.decode(errors="replace")
    print(text, flush=True)
    if log:
        Path("build/" + log).write_text(text, encoding="utf-8")
    r.check_returncode()
    return text


def main():
    ext = ".exe" if os.name == "nt" else ""
    dll = "build/native/dronez." + ("dll" if ext else "dylib" if sys.platform == "darwin" else "so")
    sim = sdk / ".sdk-tools" / ("host_sim" + ext)
    report = sdk / ".sdk-tools" / ("preset_report_check" + ext)
    Path("build").mkdir(exist_ok=True)

    run(py, "tools/panel.py")
    run(py, "tools/bank.py")
    run(py, "tools/build_probe.py")
    probe = str(root / "build" / ("probe" + ext))
    run(py, "tools/probe_all.py", log="probe.log")               # every test side by side, then the timed ones alone
    run(probe, "show")

    shutil.rmtree("skins", ignore_errors=True)
    run(py, str(sdk / "tools/build.py"), str(root), "--target", "native", log="native.log")
    run(py, "tools/make_skin.py", "build/params.json", "skins", "--preview", "docs/skin-preview", log="skin.log")

    if (hand / "tools/logo_check.py").exists():
        run(py, str(hand / "tools/logo_check.py"), str(root))

    run(py, "-c", "import sys; sys.path.insert(0, 'tools'); import art; art.tile_art().save('build/tile_art.png')")
    run(py, str(sdk / "tools/make_tile.py"), str(root),
        "--background", "build/tile_art.png", "--dim", "0.28", "--blur", "0",
        "--accent", "#e2a074", "--preview", "build/grid.png")

    run(py, str(sdk / "tools/build.py"), str(root), log="sdk.log")
    run(str(sim), dll, "test", "--wav", "build/test.wav", log="host.log")
    if report.exists():
        run(str(report), dll, "--changed", "--linked", log="preset.log")          # parameter 2 (Ratio Set) fills in the ratios
    else:
        print("Preset reporting checker unavailable. Run before release.")

    shutil.rmtree("build/preview", ignore_errors=True)
    run(py, str(sdk / "tools/preview_ui.py"), str(root), log="preview.log")
    dest = root / "docs/skin-preview/sdk"
    dest.mkdir(exist_ok=True, parents=True)
    for path in Path("build/preview").glob("TUI*.png"):
        shutil.copy(path, dest)
    (root / "docs/screenshots").mkdir(exist_ok=True)
    shutil.copy(root / "docs/skin-preview/1-PLAY.png", root / "docs/screenshots/dronez.png")

    run(py, str(sdk / "tools/package.py"), str(root))
    ver = json.loads(Path("plugin.json").read_text(encoding="utf-8"))["version"]
    with zipfile.ZipFile("dist/dronez-%s-mpc.zip" % ver) as z:
        assert z.testzip() is None
        for arch in ("arm32", "arm64"):
            assert any(n.endswith("VST/dronez-%s.so" % arch) for n in z.namelist())
    print("Dronez standalone build and tests complete.")


if __name__ == "__main__":
    main()
