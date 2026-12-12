# Logitech Original theme (0.0.2)

Experimental appearance-only starting point for Harmony-NG v3.1.2, targeting the Harmony Ultimate (skin 100). This is not a reproduction of the stock UI yet. The palette uses approximations of the original look; activity geometry and flat device/command row styling now approximate the stock layout; navigation, fonts and gestures are not changed. The theme inherits Classic assets and fonts if available.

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

## 0.0.2

- Four activity rows per 270-pixel page (68 px, last row 66 px), 45 px icons and uppercase ASCII labels. Touch hit testing shares row geometry and rejects the footer.
- Stock divider if available; fallback theme divider. Device and command lists use flat rows without changing their hit areas.
- Existing action confirmation and active-state labels remain; stock per-activity power action, full continuous scrolling, footer, original font, favourites and gestures are not implemented. Grid/carousel overrides keep existing rendering.
- Verify on host renderer with 0, 1, 4, 5 and 9 activities, long UTF-8 names, active/confirmation states, and page dragging in both directions. Verify device commands and theme switching. Not yet built or tested.
