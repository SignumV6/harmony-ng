# Logitech Original theme (0.1.0-rc1)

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

## 0.0.3-dev

Flat settings list styling, retaining all original Harmony-NG actions and confirmation dialogs. Added regression assertions for row dimensions, touch boundaries, second page and layout overrides in `tests/test_remote_mock_ui.c`. Existing theme command-label rendering is unchanged. The assertions have not yet been executed against a full build.

## 0.0.4-dev

- Header uses stock Juniper battery assets with the original 3700/3850 mV thresholds, or percentages when voltage is unavailable. Missing PNGs fall back to the existing battery graphic. Screen titles and the menu glyph are added without moving the existing tap targets. Menu rows use the original-inspired header palette and dividers.
- The original 22 px header and bottom toolbar are not yet reproduced: the 34 px Harmony-NG header is retained so update, link and menu touch targets remain available. No gesture or RF changes.
- The optional local font tool below generates the theme's font data from a font you already possess; it does not redistribute fonts.

### Local Museo Sans fonts (optional)

Extract `opt/luadraws/fonts/MuseoSans/MuseoSansCyrl_300.otf` from your own remote backup, locally. Do not commit the OTF or generated FAA files. The original theme used 14 px for typical labels and 17 px for activity names; the following uses those sizes with 18/22 px line heights. The existing renderer only generates ASCII glyphs, so this is not full original international text coverage. Use the original build instructions first to build the host renderer and theme package.

```sh
python3 tools/remote_render/local_original_fonts.py --font /path/to/MuseoSansCyrl_300.otf --package build/tmp/remote-themes/logitech-original --renderer build/tmp/remote-render/remote_render
```

Run the font tool after rebuilding the theme package (the theme builder recreates that directory). The files are for local preview and eventual local deployment only. Larger fonts may require further layout adjustments; hardware testing is still outstanding.

## 0.0.5-dev

The original list home now uses the existing inertial list scroller with a separate 68 px row pitch and a 45 px footer. Partial rows remain visible above the footer. The left footer button opens the device browser, the right opens the existing menu above the footer. Touch and physical navigation share the same scroll geometry. The center is intentionally empty until gesture mappings exist. Other home layouts retain their original Harmony-NG pagination. Regression assertions were updated for the partial row, scroll boundaries and footer taps. Full build/hardware tests remain outstanding.

## 0.0.6-dev

Juniper-style 80 px device rows and 65 px command rows, based on the stock layout measurements. Command glyphs move to the right, and device icons use 45 px. Shared row geometry drives rendering, scrolling and touch targets. Device browser and nonempty activity command lists have a functioning bottom toolbar with Back/Menu, and Devices on the activity command list. Other themes retain the original layout. Physical selection remains visible with touch disabled. Hardware/CI validation pending. Favorites and gestures are not yet implemented.

## 0.0.7-dev — explicit favorite buttons

The new Original-theme Favorites view uses a three-column grid with up to nine buttons per page, the stock divider asset and the button's existing synchronized custom icon. It is intentionally limited to commands already configured in Harmony-NG:

1. In the Hub's remote button configuration, add a screen button for the running activity and set its label to `Fav: ARD` (maximum 15 bytes including the prefix in the current RF protocol).
2. Assign an existing device command that directly selects that station, if the device offers one. Optionally select a custom station logo for the button. The project does not ship station logos.
3. Sync the remote, open the active activity's menu and select Favorites. Tap a tile to send the same screen-button ID; swipe to move between pages, or use the footer arrows. Back closes the grid. Physical selection is supported in navigation mode.

This is not yet a full recreation of Logitech favorite channel data, automatic digit sequences, or station database. No guessed digit strings or automatic power changes are sent. The view is invalidated when the activity/config changes, and dispatch is blocked while a config update is pending or the link is lost. Mock regression assertions cover eligibility, closing and invalidation. Build and device tests for this commit are pending.

## 0.0.8-dev — keypad and gesture pad

The Original theme offers a 3 x 4 keypad and a directional gesture pad from the activity menu, if the running activity has matching screen buttons. To configure them, add regular screen buttons in the Hub configuration, using these exact labels and assigning the desired commands on the intended device:

- `Key:0` through `Key:9`, optionally `Key:Clear` and `Key:Enter`.
- `Swipe:Up`, `Swipe:Down`, `Swipe:Left`, `Swipe:Right`, `Swipe:Tap`.

Sync the remote. Unmapped or duplicate labels stay disabled, and only explicit device-command mappings for the running activity are used. Gestures are dispatched once per completed stroke; ambiguous diagonals, small drags and strokes crossing the footer are ignored. A tap means a stationary touch within the pad. Both views close when the activity/config changes, and dispatch is blocked while sync is pending or the link is lost. No long press, double tap, automatic channel digit sequence or stock gesture import is implemented yet. Layout is an original-inspired approximation, not pixel-verified. Existing Harmony-NG themes and RF protocol are unchanged. Tests cover eligibility, duplicate mapping, classifier and lifecycle; build/device validation for this commit is pending.

## 0.0.9-dev — local assets and numeric channels

Original keypad/gesture/charging/footer graphics are loaded from the remote's existing stock asset tree, with drawn fallbacks. Help uses the stock help icon; the existing interactive repair protocol is preserved. Gesture threshold is 60 px; optional `Swipe:Double` and `Swipe:Hold` screen mappings implement a 300 ms double-tap window and a 700 ms stationary hold (dispatch on release, not repeated swipe-hold). No stock gesture import or exact animation timing yet.

For numeric channel selection, first configure all needed `Key:N` buttons in the active activity as explicit commands on the correct TV/receiver. Then label a favorite button `Fav:0123|ARD` or `Fav:0123#|ARD` (the latter appends the explicitly mapped `Key:Enter`). Maximum six digits and the existing 15-byte label limit apply. The favorite's own command is NOT sent for this format; its custom icon is still used. All digits must have unique valid mappings before any command is sent. The remote sends the mapped commands in order, 350 ms apart, without blocking the main loop. A link/config/activity/view change or new input cancels remaining commands; device-specific delays and full original favorite data import are not yet supported. In-flight commands cannot be recalled. No Hub changes required. Regression tests cover syntax and existing gesture/mapping boundaries; CI and hardware tests pending.

## 0.1.0-rc1 — integration and test package

Auxiliary pages use the existing push/pop animation engine. The host renderer now supports `--view favorites|keypad|gestures` with an active activity and the matching configured buttons. The new packaging helper generates an isolated, USB/SSH-only upgrade bundle from the built remote binaries and the Original theme. It does not modify the Hub, sign OTA packages, include proprietary stock files or overwrite the user's existing PC installation directory. The original v3.1.2 distribution and remote backup must be kept for rollback. CI output contains the artifact only when the package build succeeds; wait for ALL firmware tests before trying it on hardware.

This is a release candidate, not an assertion of original parity or verified hardware compatibility. Original data import, swipe-and-hold repeats, the exact stock 22 px header, and exact original animations remain differences. The original fonts are optional and must be generated locally. Numeric channel macros require explicit mappings and use a fixed nominal 350 ms interval. Do not rely on stock power/gesture behavior without a device test.

## Hub hotfix: Microsoft 30 Bit for Vu+ Ultimo 4K

A narrow v3.1.2 backport of the Microsoft 30 Bit waveform and per-device/protocol toggle semantics from upstream [PR #371](https://github.com/iranl/harmony-ng/pull/371), merged 2026-12-04. The 36200 Hz frame uses the stock 30-bit definition. Only single-token repeat-group codes of the form `G:Microsoft 30 Bit:()(0x...)():3` are supported by this hotfix; no other archive protocol or multi-token code support is claimed. The device's existing command names, RF mappings, and pressMinRepeats are retained. The change is confined to the Hub daemon encoder and the existing per-device toggle state. No kernel changes. Tests compare both toggle values and reject malformed and unsupported multi-token codes. The user confirmed that an equivalent raw IR test wakes their receiver; the compiled hotfix still requires on-device testing.

## Original swipe navigation and automatic keypad

With an activity running and its command page visible: swipe right for Favorites, swipe left for the numeric keypad. Reverse the swipe to return to the command page. Vertical swipes and footer arrows page through favorites. Both panels can also open from the active activity menu, even if not yet configured. Existing Fav: buttons are retained; an empty favorite page prompts configuration in the WebUI. No import of legacy MyHarmony favorites is claimed. Explicit Key: mappings take precedence, exact single-digit activity screen labels are accepted, and if no digit mappings exist the keypad can use a unique activity device exposing all ten exact digit commands, via the existing device-index RF message. Two qualifying devices or duplicate digits are never guessed. Clear and Enter need exact mappings. Numeric favorite sequences still require explicit or exact screen-button mappings. The gesture-command pad retains its existing gesture semantics. No changes to the Hub or Vu+ fix.

When several active devices expose all ten digit commands, the keypad footer displays a device selector. Tap it to select/cycle a target; no digit is sent until the user chooses. Closing the keypad clears that choice. Explicit digit screen mappings still take precedence and prevent implicit device selection. Input-level regression checks exercise right/left swipes, returning to the command page, and the selector.

## Activity carousel revision

With Original selected, right swipes within the active command area cycle commands -> favorites -> keypad -> commands; left swipes reverse the cycle. Favorite pages use vertical swipes or footer page arrows, not horizontal swipes. Favorites and keypad are removed from the three-line menu. The gesture-command pad keeps its own gestures. Config sync from a stock v3.1.2 Hub no longer replaces an explicitly selected local Original theme or its list layout. Local theme settings still allow changing to other themes. Other Hub settings remain synchronized. No Hub binaries are changed.

The v3.1.2 RF wire format carries 12 bytes of a screen-button label, not 15. Use `Fav:11|SRTL` and `Fav:22|13th` for full two-line display names Super-RTL and 13th Street. Channel selection still uses the digits before the separator. The importer must verify the active remote slot and the synchronized remote cache, not just the saved Hub map.
