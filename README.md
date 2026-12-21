![Three displays with separate wallpapers in Monitor Wallpapers](example.png)

# Monitor Wallpapers

Open **Monitor Wallpapers** from the Omarchy launcher, or run `omawalls open`. Click a screen, then a thumbnail. The map updates and the picker returns to the displays. **Follow Omarchy** removes the override for just that screen.

The map uses the current Hyprland layout, including scale and rotation. Each active, independent display gets its own choice. A monitor with a unique description keeps its choice when a dock renumbers its ports. Displays with identical descriptions use connector names to tell them apart. Mirrored outputs follow their source.

Selections are saved by theme in `~/.local/state/omawalls/wallpapers.json`. The picker reads both the active theme's backgrounds and `~/.config/omarchy/backgrounds/<theme-name>/`. Missing selections fall back to the shared wallpaper on reload. Switching themes restores that theme's choices. Omarchy controls the lock screen and any screens that follow it.

## Install locally

On Omarchy with Hyprland, Quickshell and Qt 6, run `bin/test` and then `bin/install` in the graphical session. The build uses CMake and a C++17 compiler with Qt Base and Declarative. Install the Qt SVG, image formats, Wayland and Multimedia plugins, FFmpeg, desktop-file-utils and jq. The installer copies the app and launcher into `~/.local`, backs up the existing shell configuration on first install, and enables the `local.omawalls` service in the user plugin directory. To update, rerun both commands.

The service draws only assigned screens, using click-through surfaces below application windows. It reads selections at startup and after changes to the theme, settings or connected screens. The picker can stay closed. Videos loop muted and may use additional GPU and battery power. Animated image files use a still frame.

To suspend overrides on every screen, run `omarchy plugin disable local.omawalls`. To resume, run `omarchy plugin enable local.omawalls`. Run `omarchy-shell omawalls status` to see which screens are showing overrides. Empty entries follow Omarchy.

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

Use `omawalls list --json` to find display names and available absolute paths. Use `omawalls set OUTPUT "/path/from/the/list" --json` or `omawalls reset OUTPUT --json` to change one display. These commands use the running Hyprland session without opening a window. `omawalls skill install` installs optional agent instructions.

## Development

`bin/test` builds and runs the offscreen Qt tests with temporary themes and simulated displays. `bin/preview` checks the live layout offscreen with several languages and palettes. `bin/example` uses ImageMagick and a fictional setup to reproduce the screenshot above.
