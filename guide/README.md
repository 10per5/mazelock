# mazelock integration guide

mazelock runs fullscreen as a maze screensaver / screen locker. This folder
contains copy-paste configuration snippets for common window managers and
compositors.

## Quick behavior notes

- By default mazelock shows one random content (`maze`, `pipe`, `fish`, or
  `flower`) on all displays. Use repeatable `--effect <name>[,<target>]` rules to mix
  content, e.g. `--effect maze,primary --effect fish,secondary`; targets are
  `all` (default), `both`, `primary`, and `secondary`.
- In the first **15 seconds**, keys or pointer input not bound by the active
  content exit mazelock immediately without asking for a password. Bound game
  keys (for example arrow keys in the maze, fish, flower or pipe effects) are
  delivered to that content instead.
- After that window, unbound input switches the maze into lock/password mode,
  and the password overlay is shown on every display.
- Idle timeouts below use `300` seconds (5 minutes); change it to whatever you
  prefer.
- If your session starts with a minimal `PATH`, use the absolute path to the
  binary in the config snippets, e.g. `/usr/local/bin/mazelock`.

## Choose the right build

The default build is native Wayland; X11 WMs need the X11 build.

```sh
# Wayland (default): sway, niri, Hyprland, etc.
predep install

# X11: i3, xmonad, bspwm, awesome, etc.
predep install-x11
```

`predep install` / `predep install-x11` build and install `mazelock` to
`/usr/local/bin` (using `sudo` when needed). If you only want to build, use
`predep` / `predep build-x11` instead.

Without predep (premake5 + make standalone):

```sh
# Wayland (default)
premake5 gmake2
make config=release
sudo install -Dm755 bin/mazelock /usr/local/bin/mazelock

# X11
premake5 --x11 gmake2
make config=release
sudo install -Dm755 bin/mazelock /usr/local/bin/mazelock
```

Omit `sudo` if `/usr/local/bin` is writable, or install to `~/.local/bin`.

## Window managers

| Session       | Display server | Build           | Idle helper             | Guide                                          |
| ------------- | -------------- | --------------- | ----------------------- | ---------------------------------------------- |
| sway          | Wayland        | `predep`        | `swayidle`              | [winmg/sway.md](winmg/sway.md)                 |
| niri          | Wayland        | `predep`        | `swayidle`              | [winmg/niri.md](winmg/niri.md)                 |
| Hyprland      | Wayland        | `predep`        | `swayidle`/`hypridle`   | [winmg/hyprland.md](winmg/hyprland.md)         |
| i3            | X11            | `predep build-x11` | `xss-lock`/`xautolock` | [winmg/i3.md](winmg/i3.md)                 |
| xmonad        | X11            | `predep build-x11` | `xss-lock`/`xautolock` | [winmg/xmonad.md](winmg/xmonad.md)         |
| other WMs     | both           | matching        | compositor/WM helper    | [winmg/generic.md](winmg/generic.md)           |

## Manual test

Run mazelock directly from a terminal in your graphical session:

```sh
mazelock
```

- Move the mouse or press an unbound key within 15 seconds: it should exit
  without a password prompt. In the maze, arrow keys should still play.
- Wait past 15 seconds, press a key, then type the password and press Enter.
