# sway

Build and install the default Wayland backend:

```sh
predep install
```

Add to `~/.config/sway/config`:

```conf
# Start swayidle and launch mazelock after 5 minutes idle.
exec swayidle -w timeout 300 'mazelock'

# Optional: launch mazelock before suspend/lid close too.
# exec swayidle -w timeout 300 'mazelock' before-sleep 'mazelock'

# Optional: ensure the locker is always fullscreen.
for_window [app_id="mazelock"] fullscreen enable
```

Notes:

- Do not add a `resume 'pkill mazelock'` action; after the initial 15-second
  grace period, input should unlock through mazelock's password flow.
- `mazelock` sets its Wayland app-id to `mazelock`, which is what the
  `for_window` rule matches.
- Reload sway (`Mod+Shift+C`) or log out/in to start the new `swayidle` entry.
- Test with `swayidle -w timeout 10 'mazelock'` if you want a quick check.
