# Mouse Companion

A small window that opens at your mouse pointer on KDE Plasma, like Win+V on
Windows. Written in C++ with Qt, for Arch and CachyOS. It needs Plasma 6 on
Wayland, which is the default there.

| Tab | What it does | Key |
| --- | --- | --- |
| Clipboard | Everything you copied: text, pictures, files. Search, pin, paste | Win+V |
| Emoji | Type a word, press Enter, it lands in your text | Win+. |
| Accents | Type a letter for its accents, or a word such as "degree" for a symbol | Win+; |
| Zones | Splits each monitor into columns, like FancyZones | Win+← and Win+→ |
| Workspaces | Saves which apps are open and where, and opens them again | Win+Ctrl+` |
| Text | Reads the words in scanned PDFs and pictures | Win+Shift+T to snip the screen |
| Tools | Screenshot, record, pick a color, measure, keep a window on top, remap keys, resize pictures | See below |
| Quick settings | System, light or dark colors, keep awake, shortcut keys | |

## Install

```bash
sudo pacman -S --needed base-devel git
```

```bash
git clone https://github.com/chrislanejones/mouse-companion.git
```

```bash
cd mouse-companion/arch && makepkg -si
```

Open **Mouse Companion** from the app menu once. It starts by itself after that.
KDE already uses some of these keys, so the window asks before taking them:
click **Use them here**.

To remove it: `sudo pacman -R mouse-companion`. Your history is in
`~/.local/share/mouse-companion` and settings in `~/.config/mouse-companion`.
KDE's own keys come back from System Settings, Keyboard, Shortcuts.

This is new. It has been tried in a live Plasma 6.7 session on Ubuntu, but not yet
installed on Arch or CachyOS, so please open an issue if something is off.

## Good to know

- **Zones.** A super-wide monitor is set to thirds the first time it is plugged
  in. Other screens are left alone. Hold Shift while dragging a window to drop it
  in a zone. These are KDE's own tiles, so a layout you draw by hand (Win+T) is kept.
- **Workspaces** cover the virtual desktop you are on. Opening one moves windows that are
  already open and starts the rest; your other windows are left alone. Apps start
  fresh, without the files they had open. For a shortcut or icon of its own, run
  `mouse-companion --open-workspace "Work"`.
- **Keyboard Manager** is in Tools, or `mouse-companion --keys`. Keys, such as Caps Lock
  to Esc, change in a keymap KDE loads from `~/.config/xkb`, so they need no root and
  keep working when the app is closed. Log out and in once after the first install.
  Delete them there before you uninstall. Games that read raw key positions may not
  notice. Shortcuts can press other keys, type text or open something, when you let go.
- **Scanned PDFs.** Right-click one in Dolphin and choose **Extract text**, or drop
  it on the Text tab. **Save searchable PDF** makes a copy with selectable words.
  Nothing leaves your computer.
- **Snips** use Spectacle: draw a box, press Enter, and the words are copied. To skip
  Enter, turn on capture-on-release in Spectacle's settings.
- **Passwords** copied from KeePassXC and other managers that mark them are never
  recorded. Anything else you copy is kept, readable only by your user, until it is
  pushed out by newer copies or you clear it. **Pause** stops recording.
- **Shift+Enter** or Shift+click pastes without formatting. **Ctrl+P** pins, **Delete**
  deletes, **Ctrl+1** to **Ctrl+8** switch tabs, and **Esc** closes.
- **Tools** use PowerToys' keys: **Win+Shift+C** picks a color, **Win+Ctrl+T** keeps the
  window you are in on top, and **Win+Ctrl+Shift+M** measures. Screenshots and
  recordings open Spectacle.
- **Resize pictures** is also in Dolphin's right-click menu. It makes copies beside the
  originals, turned the right way up, without the camera's date and place.
- **Keep awake** cannot stop a laptop sleeping when you shut the lid.
- **Colors** follow KDE, and change with it while the window is open. Choose **Light** or
  **Dark** in Quick settings to keep it that way whatever KDE uses.
- Other languages for reading pictures: install `tesseract-data-spa` and so on.

## Working on it

```bash
cmake -B build && cmake --build build && ctest --test-dir build
```

Pasting only works from the installed copy, because KWin checks the app's launcher
file before letting it press keys.

| File | Holds |
| --- | --- |
| `src/app.cpp` | Joins everything up: pasting, shortcuts, zones, tray |
| `src/popup.cpp`, `src/*page.cpp` | The window, and one file per tab |
| `src/pictures.cpp`, `src/ruler.cpp` | Resizing and color text, and the screen ruler |
| `data/companion.js` | Runs inside KWin: opens the window at the pointer |
| `data/zones.js` | Runs inside KWin: builds zones and moves windows |
| `src/remaps.cpp` | Writes the keymap for remapped keys; remembers remapped shortcuts |
| `data/workspaces.js`, `src/workspaces.cpp` | Saves and places windows; starts missing apps |

A new tab is a `Page` class, one `addTab` line in `src/popup.cpp`, and a name in the
`Tab` list in `src/app.h`. The emoji list comes from
[emojibase](https://github.com/milesj/emojibase) (MIT); `tools/make-emoji.mjs` rebuilds it.
`tools/make-accents.py` holds the accents and symbols.

## License

[MIT](LICENSE). The emoji data keeps [its own MIT notice](data/emoji.LICENSE).
