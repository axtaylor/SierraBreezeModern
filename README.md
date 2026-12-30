# SierraBreezeModern

> [!WARNING]
> **SierraBreezeModern is deprecated and no longer maintained.**
> Development has moved to [SierraBreezeEnhanced](https://github.com/axtaylor/SierraBreezeEnhanced), which includes everything from this fork plus newer fixes and button styles. Please report issues there.

### Moving to SierraBreezeEnhanced

1. Optional: copy your settings **before** you install. This won't overwrite existing SierraBreezeEnhanced settings.
   ```sh
   cp -n ~/.config/sierrabreezemodernrc ~/.config/sierrabreezeenhancedrc
   ```
2. Install [SierraBreezeEnhanced](https://github.com/axtaylor/SierraBreezeEnhanced#readme).
3. Open **System Settings → Colors & Themes → Window Decorations**, select **Sierra Breeze Enhanced** and click **Apply**.
4. Uninstall this version from the folder you built it in:
   ```sh
   sudo cmake --build build/release --target uninstall
   ```
   If you installed it with `install.sh`, use `build` instead of `build/release`.

If you used one of the Modern Sierra or Modern Dark Aurorae button styles, pick your style again after moving. They are now called SBE Sierra and SBE Dark Aurorae. Your other saved settings carry over.

___

SierraBreezeModern is a native KWin window decoration for KDE Plasma 6. It lets
you position the window title, customize buttons and shadows, and control how
corners look when a window is tiled or maximized.

![Modern window style](screenshots/modern-window.png)


![Active window buttons](screenshots/ActiveButtons.gif)

![Inactive window buttons](screenshots/InactiveButtons.gif)

## Install from source

Use a Plasma 6.3 or newer desktop with **KDecoration3** development files that
match your installed KWin. The build uses C++20, Qt 6.6 or newer, KDE Frameworks
6, CMake and Extra CMake Modules. Build the plugin again after a KWin upgrade
if Plasma can no longer load it.

The package commands below install **build dependencies**. Download the source
from this repository's **Code** menu, extract it, and open a terminal in the
directory containing `CMakeLists.txt`. Once you've installed the dependencies for
your distribution, continue to [Build and activate](#build-and-activate).

### Fedora KDE Plasma Desktop

[KDecoration development package](https://packages.fedoraproject.org/pkgs/kdecoration/kdecoration-devel/)

```sh
sudo dnf install gcc-c++ cmake make extra-cmake-modules gettext \
  qt6-qtbase-devel qt6-qtbase-private-devel qt6-qtdeclarative-devel \
  kdecoration-devel kf6-kcmutils-devel kf6-kconfig-devel kf6-kconfigwidgets-devel \
  kf6-kcoreaddons-devel kf6-kguiaddons-devel kf6-kiconthemes-devel \
  kf6-ki18n-devel kf6-kwindowsystem-devel libxcb-devel
```

### Arch Linux and EndeavourOS

[KDecoration package and dependencies](https://archlinux.org/packages/extra/x86_64/kdecoration/)

```sh
sudo pacman -S --needed base-devel cmake extra-cmake-modules gettext \
  qt6-base qt6-declarative kdecoration kcmutils kconfig kconfigwidgets \
  kcoreaddons kguiaddons kiconthemes ki18n kwindowsystem libxcb
```

### Debian 13 and Kubuntu 26.04

KDecoration3 development files are available for [Debian 13](https://packages.debian.org/trixie/libkdecorations3-dev)
and [Ubuntu 26.04](https://packages.ubuntu.com/resolute/libkdecorations3-dev).

```sh
sudo apt update
sudo apt install build-essential cmake extra-cmake-modules gettext \
  qt6-base-dev qt6-base-private-dev qt6-declarative-dev libxcb1-dev \
  libkdecorations3-dev libkf6kcmutils-dev libkf6config-dev libkf6configwidgets-dev \
  libkf6coreaddons-dev libkf6guiaddons-dev libkf6iconthemes-dev \
  libkf6i18n-dev libkf6windowsystem-dev
```

### openSUSE Tumbleweed

```sh
sudo zypper install gcc-c++ cmake make extra-cmake-modules gettext-tools \
  qt6-widgets-devel qt6-dbus-devel qt6-gui-private-devel qt6-declarative-devel libxcb-devel \
  kdecoration6-devel kf6-kcmutils-devel kf6-kconfig-devel kf6-kconfigwidgets-devel \
  kf6-kcoreaddons-devel kf6-kguiaddons-devel kf6-kiconthemes-devel \
  kf6-ki18n-devel kf6-kwindowsystem-devel
```

### Alpine Linux

Enable the [community repository](https://pkgs.alpinelinux.org/package/edge/community/x86_64/kdecoration-dev) for your Alpine release. Run these commands
as root or with `doas`.

```sh
apk add build-base cmake extra-cmake-modules gettext-dev libxcb-dev \
  qt6-qtbase-dev qt6-qtbase-private-dev qt6-qtdeclarative-dev kdecoration-dev \
  kcmutils-dev kconfig-dev kconfigwidgets-dev kcoreaddons-dev kguiaddons-dev \
  kiconthemes-dev ki18n-dev kwindowsystem-dev
```

### Build and activate

Run the first two commands as your normal user. The final command installs the
decoration, shared library and settings panel system-wide. On Alpine, use
`doas` in place of `sudo`.

```sh
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr -DKDE_INSTALL_USE_QT_SYS_PATHS=ON
cmake --build build/release --parallel 3
sudo cmake --install build/release
```

Open **System Settings → Colors & Themes → Window Decorations**, select
**SierraBreezeModern** and click **Apply**. If the list was already open,
close and reopen System Settings. If KWin still shows the previous build,
save your work and sign out and back in.

**Upgrading from a previous fork?** Select another decoration before removing
the old installation. Use its package manager or original build directory to
uninstall it. The new settings file is `~/.config/sierrabreezemodernrc`.
To reuse your settings, close System Settings and copy the previous decoration's
configuration file to that path before first use. Keep the original as a backup.
Reselect any custom Sierra or Dark Aurorae button preset under its new
**Modern** name.

## Customize the decoration

Click the edit icon on the SierraBreezeModern tile to open its settings.
Choose a **corner radius** above zero to see rounded corners. Rounding the
top corners of maximized windows is off by default. The bottom-corner checkbox
appears when KWin supports clipping borderless windows.

If letters in window titles look unevenly spaced, turn on **Fractional letter
spacing**. Full font hinting rounds each letter to a whole pixel, and some fonts
show it more than others. **macOS buttons on the left** shows Close, Minimize and
Maximize on the left and ignores Plasma's **Titlebar Buttons** layout, including
any extra buttons, until you turn it off.

The **General** tab also controls title alignment, button style and spacing,
the title bar gradient and opacity. Use **Window-Specific Overrides** to match
a window title or class with a regular expression. **Only for modal dialogs**
limits a rule to modal windows.

![SierraBreezeModern settings with an 8 px corner radius](screenshots/Settings.png)

## Troubleshooting

- **CMake cannot find KDecoration3.** Check that the development package
  contains `KDecoration3Config.cmake`. Older Plasma 5 packages supply a
  different interface.
- **The decoration is missing from System Settings.** Check that the install
  log places `sierrabreezemodern.so` in Qt 6's `org.kde.kdecoration3` plugin
  directory. The settings module goes in `org.kde.kdecoration3.kcm`.
  Run `qtpaths6 --plugin-dir` to check your distribution's Qt plugin path.

## Uninstall

Select another decoration and click **Apply**. From the same checkout you
built, run the uninstall target using the original build directory.

```sh
sudo cmake --build build/release --target uninstall
```

Keep the build directory until uninstall completes. Your personal settings
remain in `~/.config/sierrabreezemodernrc`.

## Development

See the [architecture](agents/ARCHITECTURE.md), [performance checks](agents/PERFORMANCE.md)
and [test instructions](tests/README.md).

## License and credits

SierraBreezeModern is an independently maintained fork of work by Salva Ardid, Tsu Jan,
the KDE window decoration authors and the contributors listed in the
[change log](ChangeLog) and repository history. The combined project is
distributed under the [GNU GPL v3](LICENSE). Individual source files retain
their copyright and license notices.
