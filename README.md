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

## Guide

See [guide/README.md](guide/README.md) for setup snippets for sway, niri,
Hyprland, i3, xmonad, and other window managers / compositors.

## Controls

| Key                       | Action                             |
| ------------------------- | ---------------------------------- |
| Arrow keys                | Move / turn                        |
| Tab                       | Sprint (3x speed)                  |
| Escape                    | Toggle lock screen                 |
| F11 / Arrow Keys          | Toggle auto-walk (right-hand rule) |
| F12 (`--debug` mode only) | Quit                               |

Any keyboard or mouse activity within the first 15 seconds after the
screensaver starts exits immediately without asking for a password.

## Dependencies

* Wayland (default): `wayland-client`, `xkbcommon`

* X11 (`--x11`): X11, Xinerama (with MIT-SHM)

* libdrm (fallback)

* Linux fbdev (last resort)

* libpng (optional, `--usepng`)

## License

GPL v3
