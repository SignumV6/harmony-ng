#!/usr/bin/env python3
"""Package a compiled Logitech Original remote-only USB/SSH test build."""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]

def check_arm(path: Path) -> None:
    with path.open("rb") as f:
        h = f.read(20)
    if len(h) != 20 or h[:4] != b"\x7fELF" or h[4] != 1 or h[5] != 1 or int.from_bytes(h[18:20], "little") != 40:
        raise ValueError(f"{path}: expected a 32-bit little-endian ARM ELF")

def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--out", type=Path, required=True, help="New, empty package directory")
    args = ap.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    if any(out.iterdir()):
        ap.error("output directory must be empty")
    for name in ("remote_ui", "remote_sync"):
        src = ROOT / "remote/bin" / name
        check_arm(src)
        (out / "bin").mkdir(exist_ok=True)
        shutil.copy2(src, out / "bin" / name)
    theme = ROOT / "remote/bin/themes/logitech-original"
    if json.loads((theme / "theme.json").read_text(encoding="utf-8")).get("name") != "Logitech Original":
        raise ValueError("Original theme is missing or incorrect")
    shutil.copytree(theme, out / "bin/themes/logitech-original")
    shutil.copy2(ROOT / "remote/deploy_remote.py", out / "deploy_remote.py")
    (out / "tools").mkdir()
    shutil.copy2(ROOT / "tools/ssh_hostkeys.py", out / "tools/ssh_hostkeys.py")
    shutil.copy2(ROOT / "docs/LOGITECH_ORIGINAL_THEME.md", out / "DEVELOPMENT.md")
    shutil.copy2(ROOT / "tools/remote_render/INSTALL_LOGITECH_ORIGINAL.md", out / "INSTALLATION.md")
    (out / "build-commit.txt").write_text(subprocess.check_output(
        ["git", "-C", str(ROOT), "rev-parse", "HEAD"], text=True), encoding="utf-8")
    # Render a non-private fixture using the same C code as the real remote.
    renderer = ROOT / "build/tmp/remote-render/remote_render"
    with tempfile.TemporaryDirectory() as work:
        fs = Path(work)
        shutil.copytree(theme, fs / "data/themes/logitech-original")
        shutil.copy2(ROOT / "tools/remote_render/logitech_original_fixture.json",
                     fs / "data/remote_rf_config.json")
        previews = out / "previews"
        previews.mkdir()
        for view in ("activities", "commands", "devices", "device", "settings",
                     "favorites", "keypad", "gestures", "charging", "help-question"):
            p = previews / (view + ".png")
            subprocess.run([str(renderer), "render", "--root", str(fs), "--theme", "logitech-original",
                            "--active", "1", "--view", view, "-o", str(p)], check=True)
            if p.read_bytes()[:8] != b"\x89PNG\r\n\x1a\n":
                raise ValueError(f"Bad preview {view}")
    files = sorted(p for p in out.rglob("*") if p.is_file())
    (out / "SHA256SUMS.txt").write_text("".join(
        f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.relative_to(out).as_posix()}\n"
        for p in files), encoding="utf-8")
    print(f"Packaged {len(files)} files in {out}")

if __name__ == "__main__":
    main()
