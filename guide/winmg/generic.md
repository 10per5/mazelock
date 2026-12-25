# Other window managers / compositors

## Wayland compositors

Build the default Wayland backend:

```sh
predep install
```

Most Wayland compositors support compositor idle notifications that
`swayidle` can consume. Start it from your compositor's autostart mechanism:

```sh
swayidle -w timeout 300 'mazelock'
```

Examples of where to put that command:

- **Autostart file/command in your compositor**: e.g. `exec-once`,
  `spawn-at-startup`, `exec`, or an `autostart` config block.
- **Session wrapper**: run it in the script that launches the compositor,
  before the final `exec` of the compositor.
- **Compositor's own idle daemon**: set its timeout/lock action command to
  `mazelock` (for example hypridle's `on-timeout`).

If your compositor requires config entries with argument arrays, split the
command into arguments:

```text
swayidle -w timeout 300 mazelock
```

The Wayland backend sets the app-id to `mazelock`, so optional window rules
can match `app-id="mazelock"` or `class:^(mazelock)$` depending on the
compositor.

## X11 window managers

Build the X11 backend:

```sh
predep install-x11
```

Use `xss-lock` (recommended) from your WM's autostart hook or `~/.xinitrc`:

```sh
xset s 300 300 &
xss-lock -- mazelock &
```

Or use `xautolock`:

```sh
xautolock -time 5 -locker "mazelock" &
```

Common X11 WM examples:

- **bspwm**: add both commands to `bspwmrc` or `sxhkd` startup.
- **awesome**: run them with `awful.spawn.with_shell` in `rc.lua`.
- **dwm**: run them from `~/.xinitrc` before `exec dwm`, or patch
  `autostart` entries in `dwm.c`.
- **openbox / fluxbox**: add them to the session autostart file, or launch
  them from `~/.xinitrc`.

## Checking which display server you are on

```sh
echo "WAYLAND_DISPLAY=${WAYLAND_DISPLAY:-}"
echo "DISPLAY=${DISPLAY:-}"
```

If `WAYLAND_DISPLAY` is set, build/use the default Wayland backend. If only
`DISPLAY` is set, use `predep build-x11`.
