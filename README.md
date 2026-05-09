<img width="1176" height="443" alt="image" src="https://github.com/user-attachments/assets/7b9b1883-322b-42cb-82e4-f4238ba5509c" />

<img width="1169" height="541" alt="image" src="https://github.com/user-attachments/assets/b1a75118-1f03-4bc1-93e1-414b03b25092" />

# kate-retro-scanlines-plugin

There's nothing practical or efficient about this theme plugin. But I love it. I would never have done this without AI, because there is no earthly reason to work so hard just to make your IDE look like a retro terminal, given the other pressures of life. The rest of this is AI. It works, I'm using it, but if you have problems, ask an AI, not me. I will be happy to patch or update as needed. 

# What is the what

A Kate text editor plugin that renders a configurable CRT phosphor scanline overlay over the editor and optionally the full window chrome.

![Phosphor green text with horizontal scanline bands]

## Features

- Horizontal scanline bands rendered as a transparent `QWidget` overlay — no QSS hacks, no compositor tricks
- Configurable via **Settings → Configure Kate → Retro Scanline Overlay**:
  - Band color (any QColor)
  - Band opacity (0–255)
  - Band height (px)
  - Pitch / period (px)
  - Coverage: **Editor only** or **Full window** (toolbar, sidebar, status bar)
- Settings persist across sessions via `KSharedConfig`
- Live update — changes apply immediately without restarting Kate

## Requirements

| Dependency | Version |
|---|---|
| Qt | 6.x |
| KFrameworks (KF6) | 6.x |
| — KF6CoreAddons | |
| — KF6Config | |
| — KF6WidgetsAddons | |
| — KF6TextEditor | |
| CMake | ≥ 3.20 |
| C++ | 17 |

## Building

```bash
cmake -B build -DCMAKE_INSTALL_PREFIX=~/.local
cmake --build build -j$(nproc)
cmake --install build
```

This installs `libkatescanlineplugin.so` to:

```
~/.local/lib/qt6/plugins/kf6/ktexteditor/
```

## Making Kate find the plugin

Kate needs `QT_PLUGIN_PATH` to include the parent of `kf6/` at launch. If you installed to `~/.local`, add this to your Kate launch environment:

```bash
export QT_PLUGIN_PATH="$HOME/.local/lib/qt6/plugins:$QT_PLUGIN_PATH"
```

A wrapper script at `~/.local/bin/kate` (placed before `/usr/sbin/kate` in `$PATH`) is the cleanest approach:

```bash
#!/bin/bash
exec env \
  QT_PLUGIN_PATH="${HOME}/.local/lib/qt6/plugins" \
  /usr/sbin/kate "$@"
```

## Enabling the plugin

Kate reads plugin enable/disable state from the **session file**, not `katerc`. For the default (anonymous) session:

1. Kill Kate with `SIGKILL` (not SIGTERM — SIGTERM triggers a session save that overwrites changes):
   ```bash
   pkill -KILL kate
   ```
2. Edit `~/.local/share/kate/anonymous.katesession`:
   ```ini
   [Kate Plugins]
   libkatescanlineplugin=true
   ```
   Note: the key is `libkatescanlineplugin` — **with the `lib` prefix**, matching the `.so` basename.
3. Relaunch Kate.
4. Go to **Settings → Configure Kate → Retro Scanline Overlay** to tune the effect.

## Notes

- Default settings: black bands, alpha 50, 2 px height, 4 px pitch, editor-only coverage. Raise opacity to ~100–150 for a more dramatic effect on dark themes.
- The overlay uses `Qt::WA_TransparentForMouseEvents` so it never interferes with editing.
- Full-window coverage mode parents the overlay to `mainWindow->window()` and uses a `ChildAdded` event filter to stay on top of newly added child widgets.

## License

Free for individuals, nonprofits, open-source projects, and organizations with
annual revenue under $10M — use it, fork it, ship it.

If your organization exceeds that threshold, the Poison Pill License applies:
you must treat workers and the earth with basic decency, or your rights
terminate. See [LICENSE](LICENSE) for the full terms and the manifesto behind
them.
