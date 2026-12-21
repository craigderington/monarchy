---
name: monarchy
description: Read and set per-monitor Omarchy theme wallpapers.
---

Run `monarchy list --json` for the current theme, active monitor names and available paths.
Use `monarchy set OUTPUT PATH --json` to choose a listed wallpaper on a single monitor.
Use `monarchy reset OUTPUT --json` to let that monitor follow Omarchy again.
Use `monarchy service install --json` to install and enable the `local.monarchy` shell service.
Pass paths as single quoted arguments. Only modify requested displays.
Verify with `omarchy-shell monarchy status` once the image has loaded.
