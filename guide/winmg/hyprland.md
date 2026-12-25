# Hyprland

Build and install the default Wayland backend:

```sh
predep install
```

## Using swayidle

Add to `~/.config/hypr/hyprland.conf`:

```conf
exec-once = swayidle -w timeout 300 'mazelock'

# Keep mazelock fullscreen (use this if your Hyprland version supports the
# older windowrulev2 syntax; otherwise replace with `windowrule = ...`).
windowrulev2 = fullscreen, class:^(mazelock)$
```

## Using hypridle

If you already use `hypridle`, add a listener in
`~/.config/hypr/hypridle.conf`:

```conf
general {
    lock_cmd = pidof mazelock || mazelock
}

listener {
    timeout = 300
    on-timeout = mazelock
}
```

And make sure hypridle starts in `hyprland.conf`:

```conf
exec-once = hypridle
```

Notes:

- mazelock's Wayland app-id/class is `mazelock`.
- Do not configure a timeout action that kills mazelock on input; the early
  15-second exit is built into mazelock itself.
- Reload Hyprland configuration or log out/in after editing the config.
