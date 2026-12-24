# Testing SierraBreezeModern

Use a separate build directory. The install script recreates `build/`, installs
system-wide and disables tests. These commands need the normal build dependencies
and Qt 6 Test. They run without installation or a running KWin session.

```sh
cmake -S . -B build/tests -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/tests --parallel 3
ctest --test-dir build/tests -V -R '^decorationtest$'
```

The test loads the settings plugin from the build tree with Qt's offscreen
platform. It uses a temporary configuration directory, separate system defaults
and a disabled session bus. The test run should have zero failures.

- `projectIdentity` checks the decoration name, settings panel ID, default theme
  and configuration filename.
- `cornerSettings` exercises the corner, letter spacing and macOS button checkboxes, Apply, reload, Defaults and radius
  persistence. Resetting just the top checkbox must enable Apply.
- `decorationPreview` loads the built decoration through KWin's private preview
  module. It checks painted pixels for left alignment and fractional width,
  edge-specific radii, maximization and a settings reload. It also switches the
  macOS button layout on and off and checks that shadows are only redrawn when
  their settings change. Qt QML development
  files enable this test. Install the KWin decoration preview module to run it.
  Check the verbose output for skips when validating a release.
- `topCornerGeometry`, `frameGeometry` and `captionGeometry` check corner
  clipping, screen edges, fractional dimensions, button clearance and narrow
  titles without requiring the preview module.
- `titleFontSpacing` checks that the letter spacing option yields fractional
  letter widths.
- `dialogOnlyRule` and `exceptionRoundTrip` check modal matching, invalid and
  disabled expressions, foreground overrides, legacy rules and deletion.
- `topCornerCost` times construction of a single rounded title path. To compare
  two Release builds on the same machine, run this command in each checkout.

```sh
build/tests/bin/decorationtest topCornerCost -median 7
```

## Live KWin checks

Use a disposable Plasma session with a nonzero radius and contrasting wallpaper.
Record Plasma and Qt versions, display scale, border size and button layout.
Use these checks before publishing a release.

| Case | Steps and expected result |
| --- | --- |
| Corner transitions | Toggle each corner option independently. Maximize, restore, tile left and right, then maximize vertically. Check for square screen edges where requested, matching blur and visible corners, and a clean return to the restored shape. Repeat with translucent decoration and maximized resizing enabled. |
| Left caption | Choose left alignment and a wide border. Remove all left buttons, then add a group back. Narrow the window with a long title. Text should stay inside the frame, clear the controls and elide cleanly. |
| Frame width | At 100%, 125% and 150% scale, slowly resize by the right edge. Check the title fill against the client at both edges. Repeat with the separator enabled and disabled. |
| Window rules | Match an application class, enable Only for modal dialogs and hide the title. Open the app and its modal dialog. Only the dialog should lose its title. Reopen settings to check the rule and foreground color. |
| Responsiveness | Follow the [KWin profiling cases](../agents/PERFORMANCE.md) for runtime changes. |

For compatibility checks, build with the oldest supported KDecoration3 headers
and a current set. Record the exact versions and any missing APIs. To exercise
the fallback with modern headers, configure a separate build directory with
`-DBUILD_TESTING=ON -DSBM_HAVE_BORDER_RADIUS=OFF` and repeat the suite.
