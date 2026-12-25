# mazelock

Linux fullscreen maze game / screen locker. Navigate a 3D ray-cast maze with arrow keys. Password is currently hardcoded [password\_overlay.hpp](https://github.com/10per5/mazelock/blob/main/src/security/password_overlay.hpp#L11), or with premake5 param.

<br />

<div align="center">

[![Watch the video](https://ik.imagekit.io/10per5/mazelock.png?tr=w-320,h-240,cm-pad_resize "Watch the video")](https://ik.imagekit.io/10per5/mazelock-photosensitive.mp4)

</div>

## Build

Use `predep` to configure and build the project. The default backend is native
Wayland.

```sh
predep              # Wayland build (default)
predep install      # Wayland build + install to /usr/local/bin
predep build-x11    # X11 build
predep install-x11  # X11 build + install to /usr/local/bin
```

If invoking `premake5` directly instead, backend selection is also available as
premake options:

```sh
premake5 gmake2                  # Wayland (default)
premake5 --wl gmake2             # Wayland explicitly
premake5 --backend=wl gmake2     # Wayland via --backend
premake5 --x11 gmake2            # X11
premake5 --backend=x11 gmake2    # X11 via --backend
```

Standalone build and install without predep:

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

Omit `sudo` if `/usr/local/bin` is writable by your user, or install to
`~/.local/bin` instead.

`--usepng` can be combined with any backend.

WASD movement is enabled by default alongside the arrow keys
(`WASD_MOVEMENT=1`). To build without WASD, configure with
`premake5 --no-wasd gmake2` (or pass `-DWASD_MOVEMENT=0` to the compiler).

## Display content / effects

By default mazelock picks one random visual content (`maze`, `pipe`, `fish`,
or `flower`) and runs it on **all** displays. Use `--effect <name>[,<target>]`
to choose content; the flag is repeatable and later rules override earlier
ones for the same target.

- Content names: `random`, `maze`, `pipe`, `fish`, `flower`, `none`
- Targets: `all` (default), `both`, `primary`, `secondary`
- `random` selects from `maze`, `pipe`, `fish`, `flower`.

```sh
mazelock                                  # random effect on all displays
mazelock --effect fish                    # fish on all displays
mazelock --effect maze,primary            # maze on main, random on others
mazelock --effect maze,primary --effect fish,secondary
mazelock --effect none,secondary          # black secondary displays
```

The same syntax works in `config.txt` via `effect = <name>[,<target>]`
(repeat the key for multiple rules). In the first 15 seconds, keys or pointer
activity **not bound** by the active content dismiss it immediately; bound
keys are delivered to the game/effect instead. After that window, unbound
input goes through the password/lock flow on every display.

### Interactive content

- **maze**: arrow keys or WASD move/turn, `Tab` sprints, `F11` toggles
  auto-walk, `F1` resets, `F10`/`F11` combos work as before.
- **pipe** (snake): arrow keys or WASD steer the growing pipe tip; steering
  into a wall or the pipe network crashes it and restarts from another free
  spot.
- **fish**: a quiet reef that wakes up when touched. Feed fish, watch them
  grow and drop collectible coins, pet/play/rest them, and read their little
  thought bubbles. A tool dock appears while the tank is awake: context (pie
  menu), pet, move, and feed; right-click always drops food. Keys `1`-`4`
  switch tools, `Tab` cycles selection, and arrow keys or WASD swim the
  selected fish. With the feed tool active, a treat strip offers growth
  pellets, loveberries (bonded adults breed and hatch a baby), and evo snacks
  (fully grown fish gain a visible mutation). Fish build bonds by swimming
  together.
- **flower**: left-click cuts down a flower (or prunes a vine strand, which
  then regrows), bursting petals/leaves and letting fresh shoots surge up in
  its place; arrow keys or WASD wake a little bug and hop it from bloom to
  bloom.

## Guide

See [guide/README.md](guide/README.md) for setup snippets for sway, niri,
Hyprland, i3, xmonad, and other window managers / compositors.

## Controls

| Key                       | Action                             |
| ------------------------- | ---------------------------------- |
| Arrow keys / WASD        | Move / turn / play                 |
| F4                        | Cycle screensaver content          |
| Tab                       | Sprint (3x speed)                  |
| Escape                    | Toggle lock screen                 |
| F11 / Arrow Keys          | Toggle auto-walk (right-hand rule) |
| F12 (`--debug` mode only) | Quit                               |
| Mouse right-click (fish)  | Drop food                          |
| Mouse left-click (fish)   | Use the active fish tool           |
| `1`-`4` (fish)            | Context / pet / move / feed tool   |
| Tab (fish)                | Cycle selected fish                |
| Arrow keys / WASD (fish)  | Swim the selected fish             |
| Mouse left-click (flower) | Cut a flower / prune a vine strand |
| Arrow keys / WASD (pipe)  | Steer the pipe snake               |
| Arrow keys / WASD (flower)| Wake / hop the little garden bug   |

In the first 15 seconds after the screensaver starts, any key or pointer input
that the active content does not bind exits immediately without asking for a
password. Bound game controls still play normally.

## Dependencies

* Wayland (default): `wayland-client`, `xkbcommon`

* X11 (`--x11`): X11, Xinerama (with MIT-SHM)

* libdrm (fallback)

* Linux fbdev (last resort)

* libpng (optional, `--usepng`)

## License

GPL v3
