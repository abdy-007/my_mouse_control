# My Mouse Control

Set up a 2E MG330 gaming mouse on Linux: profiles, buttons, light, DPI and report rate. It talks to the mouse directly, with no Wine and nothing running in the background; every setting is stored in the mouse.

![The buttons page](docs/screenshot.png)

This is an independent project, not made or endorsed by 2E.

## Install

On Arch or Omarchy:

```sh
sudo pacman -S --needed base-devel cmake qt6-base qt6-declarative qt6-svg qt6-wayland
bin/build
cmake --install build --prefix ~/.local
```

The first time, the window says the mouse is locked. **Allow access** installs a [udev rule](share/70-my-mouse-control.rules) that lets the logged-in user change this mouse, and asks for your password.

Before anything is changed, the settings the mouse came with are saved to `~/.local/share/my-mouse-control/original.bin`. `my-mouse-control restore` puts them back.

## Keys

| Key | Action |
| --- | --- |
| `1` `2` `3` | Buttons, light, DPI |
| `↑` `↓` | Choose a button |
| `Space` | Change what it does |
| `P` | Switch the profile |
| `L` | Next light mode |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / redo |
| `?` | Show the shortcuts |
| `Q` | Quit |

## Command line

```sh
my-mouse-control status --json
my-mouse-control profile game
my-mouse-control light neon
my-mouse-control bind 9 key:super+f13
my-mouse-control backup mouse.bin
```

`my-mouse-control --help` lists the rest, and `my-mouse-control actions` what a button can do.

## Not there

Macros can't be made or edited. A button that has one keeps it until you bind it to something else.

## Development

`bin/test` builds and runs the tests, which use a simulated mouse. `MY_MOUSE_CONTROL_DEMO=1` opens the window with one too. [docs/protocol.md](docs/protocol.md) describes how the mouse works.
