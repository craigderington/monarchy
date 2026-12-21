---
name: omawalls
description: Read and set per-monitor Omarchy theme wallpapers.
---

Run `omawalls list --json` for the current theme, active monitor names and available paths.
Use `omawalls set OUTPUT PATH --json` to choose a listed wallpaper on a single monitor.
Use `omawalls reset OUTPUT --json` to let that monitor follow Omarchy again.
Pass paths as single quoted arguments. Only modify requested displays.
Verify with `omarchy-shell omawalls status` once the image has loaded.
