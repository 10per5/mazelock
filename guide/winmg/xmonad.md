# xmonad

Build and install the X11 backend:

```sh
predep install-x11
```

Add `xss-lock` to your existing startup hook in `~/.xmonad/xmonad.hs`:

```haskell
import XMonad
import XMonad.Util.Run (spawnOnce)

myStartupHook :: X ()
myStartupHook = do
    spawnOnce "xset s 300 300"
    spawnOnce "xss-lock -- mazelock"

main :: IO ()
main = xmonad $ def
    { startupHook = myStartupHook
    }
```

If you already have a `myStartupHook`, just add the two `spawnOnce` lines to it
rather than replacing your existing startup actions.

## Alternative: session startup file

If you start xmonad from `~/.xinitrc` instead:

```sh
xset s 300 300 &
xss-lock -- mazelock &
exec xmonad
```

## Alternative: xautolock

```haskell
spawnOnce "xautolock -time 5 -locker \"mazelock\""
```

Notes:

- xmonad uses X11, so build with `predep build-x11`.
- Recompile/restart xmonad after editing `xmonad.hs` (`xmonad --recompile`).
- `spawnOnce` avoids starting duplicate `xss-lock` instances across xmonad
  restarts.
