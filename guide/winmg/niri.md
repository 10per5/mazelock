# niri

Build and install the default Wayland backend:

```sh
predep install
```

Add to `~/.config/niri/config.kdl`:

```kdl
// Launch mazelock after 5 minutes idle.
spawn-at-startup "swayidle" "-w" "timeout" "300" "mazelock"

// Optional: make sure the locker opens fullscreen.
window-rule {
    match app-id="^mazelock$"
    open-fullscreen true
}
```

Notes:

- niri does not ship its own idle timeout helper; `swayidle` works with
  Wayland compositors exposing the idle-notify protocol.
- The app-id is `mazelock` (the backend sets it with
  `xdg_toplevel_set_app_id`).
- Restart niri (`niri msg action quit` and start again, or log out/in) to
  apply `spawn-at-startup` changes.
- For a quick test, use a 10-second timeout and run mazelock directly from a
  terminal.
