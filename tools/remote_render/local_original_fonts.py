#!/usr/bin/env python3
"""Generate optional local fonts for an already-built Logitech Original theme."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font", type=Path, required=True, help="Local Museo Sans OTF/TTF")
    parser.add_argument("--package", type=Path, required=True, help="Built theme package")
    parser.add_argument("--renderer", type=Path, required=True, help="Built host renderer")
    args = parser.parse_args()
    font = args.font.resolve(strict=True)
    renderer = args.renderer.resolve(strict=True)
    package = args.package.resolve(strict=True)
    theme_path = package / "theme.json"
    theme = json.loads(theme_path.read_text(encoding="utf-8"))
    if theme.get("name") != "Logitech Original" or package.name != "logitech-original":
        parser.error("--package must be the built Logitech Original theme")
    if font.suffix.lower() not in (".otf", ".ttf") or not font.is_file():
        parser.error("--font must be an existing OTF/TTF file")
    # Convert both fonts before changing the package. Avoid keeping a copy of the input font.
    with tempfile.TemporaryDirectory(prefix=".local-fonts-", dir=package) as tmp:
        staged = Path(tmp)
        for role, px, height, baseline in (("main", 14, 18, 14), ("title", 17, 22, 17)):
            out = staged / (role + ".faa")
            subprocess.run([str(renderer), "font", "--ttf", str(font),
                            "--px", str(px), "--height", str(height),
                            "--baseline", str(baseline), "-o", str(out)], check=True)
            data = out.read_bytes()
            if len(data) < 675 or data[:4] != b"FAA1" or int.from_bytes(data[6:10], "little") != len(data) - 675:
                raise ValueError(f"Invalid generated font: {out.name}")
        fonts = package / "fonts"
        fonts.mkdir(exist_ok=True)
        for role in ("main", "title"):
            (staged / (role + ".faa")).replace(fonts / (role + ".faa"))
        theme["fonts"] = {"main": "fonts/main.faa", "title": "fonts/title.faa"}
        out = staged / "theme.json"
        out.write_text(json.dumps(theme, indent=2) + "\n", encoding="utf-8")
        out.replace(theme_path)
    print("Local fonts installed in", package)


if __name__ == "__main__":
    main()
