![Monarchy](monarchy.svg)

# Monarchy

Per-monitor Omarchy theme wallpapers for Hyprland.

![Three displays with separate wallpapers in Monarchy](example.png)

Open **Monarchy** from the Omarchy launcher, or run `monarchy open`. Click a screen, then a thumbnail. The map updates and the picker returns to the displays. **Follow Omarchy** removes the override for just that screen.

The map uses the current Hyprland layout, including scale and rotation. Each active, independent display gets its own choice. A monitor with a unique description keeps its choice when a dock renumbers its ports. Displays with identical descriptions use connector names to tell them apart. Mirrored outputs follow their source.

Selections are saved by theme in `~/.local/state/monarchy/wallpapers.json`. The picker reads both the active theme's backgrounds and `~/.config/omarchy/backgrounds/<theme-name>/`. Missing selections fall back to the shared wallpaper on reload. Switching themes restores that theme's choices. Omarchy controls the lock screen and any screens that follow it.

## Install

On Omarchy, install the package from the Omarchy repository and enable its shell service in your graphical session:

```bash
omarchy-pkg-add monarchy
monarchy service install
```

To build and install locally from source instead (requiring CMake, a C++17 compiler, Qt 6 Base, Declarative, SVG, Image Formats, Wayland and Multimedia, FFmpeg, and jq):

```bash
bin/test
cmake --install build --prefix ~/.local
monarchy service install
```

`monarchy service install` backs up `~/.config/omarchy/shell.json` on first install, writes the `local.monarchy` plugin into `~/.config/omarchy/plugins/local.monarchy`, validates it, and enables it in Omarchy. Rerun it after updating to refresh the plugin files. Once the system package is installed, remove any local build with `xargs rm < build/install_manifest.txt` so it does not shadow `/usr/bin/monarchy`.

The service draws only assigned screens, using click-through surfaces below application windows. It reads selections at startup and after changes to the theme, settings or connected screens. The picker can stay closed. Videos loop muted and may use additional GPU and battery power. Animated image files use a still frame.

To suspend overrides on every screen, run `omarchy plugin disable local.monarchy`. To resume, run `omarchy plugin enable local.monarchy`. Run `omarchy-shell monarchy status` to see which screens are showing overrides. Empty entries follow Omarchy.

## Keyboard

| Key | Action |
| --- | --- |
| Arrow keys | Move the selection |
| Space or Enter | Open a screen or choose a wallpaper |
| R | Follow Omarchy on the selected screen |
| Ctrl+Z / Ctrl+Shift+Z | Undo or redo in this session |
| Escape | Return to the map or close |
| ? | Show shortcuts |
| Q | Quit the picker |

## Command line

Use `monarchy list --json` to find display names and available absolute paths. Use `monarchy set OUTPUT "/path/from/the/list" --json` or `monarchy reset OUTPUT --json` to change one display. These commands use the running Hyprland session without opening a window. `monarchy service install --json` installs and enables the `local.monarchy` shell service, and `monarchy skill install` installs optional agent instructions.

## Development

`bin/test` builds and runs the offscreen Qt tests with temporary themes and simulated displays. `bin/preview` checks the live layout offscreen with several languages and palettes. `bin/example` uses ImageMagick and a fictional setup to reproduce the screenshot above.
