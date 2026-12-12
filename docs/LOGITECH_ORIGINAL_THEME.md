# Logitech Original theme (0.0.1)

Experimental appearance-only starting point for Harmony-NG v3.1.2, targeting the Harmony Ultimate (skin 100). This is not a reproduction of the stock UI yet. The palette uses approximations of the original look; geometry, navigation, fonts and gestures are not changed. The theme inherits Classic assets and fonts if available.

No proprietary Logitech images, fonts or source files are included. Keep stock assets local to the device or test environment.

Build from the repository root on a host with Python and a C compiler:

```sh
python3 tools/remote_render/build_theme.py logitech-original
```

Render a preview with a locally prepared filesystem root (see tools/remote_render/README.md):

```sh
cp -r build/tmp/remote-themes/logitech-original ROOT/data/themes/
build/tmp/remote-render/remote_render render --root ROOT --theme logitech-original --view activities -o activities.png
```

The root must already contain the themes directory and a sample remote configuration. The theme is untested on hardware.
