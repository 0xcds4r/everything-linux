# Everything for Linux

A fast local filename search tool for Linux, inspired by the original
Everything for Windows. This is an independent implementation: it shares the
idea (an in-memory filename index with instant queries), not the Windows code.

The current version is a from-scratch `0.0.4` rewrite with a graphite/phosphorus
UI, live `inotify` indexing, metadata filters and an Everything-like query
language.

![status](https://img.shields.io/badge/status-alpha-orange)
![version](https://img.shields.io/badge/version-0.0.4-ffb547)
![release](https://github.com/0xcds4r/everything-linux/actions/workflows/release.yml/badge.svg)

## Features

- Instant substring, wildcard and regex search over a local filename index.
- Everything-style query syntax: AND / OR / NOT, quotes and filters.
- Filters: `ext:`, `path:`, `parent:`, `name:`, `file:`, `folder:`, `type:`,
  `size:`, `dm:`.
- Options: `case:`, `regex:`, `ww:`, `count:`.
- Sort by name, path, size, modification time, extension or kind.
- Metadata in the result list: type badge, name with match highlighting, path,
  size with a relative bar, relative modification time.
- Live filesystem monitoring with `inotify` and batched updates.
- Results appear immediately while the first index is still being built.
- Binary index cache, loaded on start and saved on exit.
- Multi-root indexing with path/name exclusions.
- Keyboard-driven UI (Enter, Ctrl+Enter, Ctrl+C, Ctrl+R, Ctrl+L, F5).
- Settings dialog with per-option explanations, validation and unsaved-change state.
- Original Everything icon, IBM Plex fonts and a hicolor desktop installation.

## Screenshots

| Main window | Searching |
|---|---|
| <img src="assets/screenshots/main.png" alt="Main window" width="100%"> | <img src="assets/screenshots/searching.png" alt="Search results" width="100%"> |

<img src="assets/screenshots/settings.png" alt="Settings" width="100%">

## Build

Dependencies:

```bash
sudo apt install g++ make libglfw3-dev libgl1-mesa-dev
# Fedora: sudo dnf install gcc-c++ make glfw-devel mesa-libGL-devel
# Arch:   sudo pacman -S base-devel glfw mesa
```

Build and run:

```bash
./build.sh
./run.sh
```

Or with make directly:

```bash
make -j"$(nproc)"
make run
make clean
```

The binary is written to `builds/everything`.

## Tests

```bash
./tests/run.sh
# or
make test
```

The test binary covers records, wildcard/size/date matchers, query parsing,
parallel search and sorting, index persistence, filesystem scanning, and CLI /
search-bar commands.

## Install

```bash
sudo ./install.sh                 # /usr/local
./install.sh --user               # ~/.local
./install.sh --prefix /opt/everything
./install.sh --uninstall
```

The installer puts the binary, IBM Plex fonts, desktop entry, hicolor icons and
the hicolor `index.theme` in place, then refreshes the desktop and icon caches.
Icons are generated from the reference `everything.exe` with:

```bash
python3 tools/extract_icon.py .for_decompile/everything.exe data
```

## Releases

Every push to `main` builds, tests and updates the rolling
[`latest` release](https://github.com/0xcds4r/everything-linux/releases/latest).
The release contains `everything-linux-x86_64.tar.gz` and its SHA-256 checksum.

Install from the latest release:

```bash
curl -L -o /tmp/everything-linux.tar.gz \
  https://github.com/0xcds4r/everything-linux/releases/latest/download/everything-linux-x86_64.tar.gz
mkdir -p /tmp/everything-linux
tar -xzf /tmp/everything-linux.tar.gz -C /tmp/everything-linux
sudo cp -r /tmp/everything-linux/usr/local/. /usr/local/
sudo gtk-update-icon-cache -f -t /usr/local/share/icons/hicolor
sudo update-desktop-database /usr/local/share/applications
```

### Fast install

```bash
curl -fsSL https://github.com/0xcds4r/everything-linux/releases/latest/download/everything-linux-x86_64.tar.gz \
  | sudo tar -xz -C /usr/local --strip-components=3
sudo gtk-update-icon-cache -f -t /usr/local/share/icons/hicolor
sudo update-desktop-database /usr/local/share/applications
```

For a user-local install:

```bash
mkdir -p ~/.local
curl -fsSL https://github.com/0xcds4r/everything-linux/releases/latest/download/everything-linux-x86_64.tar.gz \
  | tar -xz -C ~/.local --strip-components=3
gtk-update-icon-cache -f -t ~/.local/share/icons/hicolor
update-desktop-database ~/.local/share/applications
```

The version is stored in [`VERSION`](VERSION).

## Usage

```bash
./builds/everything                     # default config + default roots
./builds/everything -s "conf"           # initial query
./builds/everything -p /etc -s "nginx"  # add a root for this run
./builds/everything -reindex            # rebuild the cache
./builds/everything -help
```

Command-line options:

| Option | Meaning |
|---|---|
| `-s`, `-search <text>` | Initial search |
| `-p`, `-path <path>` | Add an indexed root |
| `-sort <key>` | `name`, `path`, `size`, `modified`, `extension`, `kind` |
| `-ascending`, `-descending` | Sort order |
| `-case`, `-nocase` | Case sensitivity |
| `-regex`, `-noregex` | Regex mode |
| `-ww`, `-noww` | Whole-word mode |
| `-matchpath`, `-nomatchpath` | Match full paths instead of names |
| `-reindex` | Rebuild the index on start |
| `-nodb` | Do not load/save the cache |
| `-config <file>` | Alternative config file |
| `-db <file>` | Alternative cache file |

## Search syntax

Search terms are AND-ed by default. Use `|` for OR and `!` for NOT.

```text
conf                       filename/path depending on "path" mode
"two words"                quoted term
nginx | apache             either term
!node_modules              exclude term
ext:cpp;h;hpp              extension list
path:/etc/nginx            substring in the full path
parent:/etc                exact parent directory
name:readme                filename only
file: size:>10m            regular files larger than 10 MiB
folder:                    directories only
type:audio                 audio extension set
dm:today                   modified today
dm:>=2024-01-01            modified on/after 1 Jan 2024
case: conf                 case-sensitive search
regex: ^nginx.*\.conf$     regular expression
ww: exact                  whole word only
count:200                  limit result count
```

Typed commands in the search bar:

```text
>> max_results_count: 500
>> sort: size
>> descending
>> reindex
>> add_root: /srv
>> help
```

## Files

- Config: `~/.config/everything-linux/config.ini`
- Cache: `~/.cache/everything-linux/index.bin`
- Both follow `XDG_CONFIG_HOME` / `XDG_CACHE_HOME`.

## Architecture

| Layer | Files | Responsibility |
|---|---|---|
| Core | `src/core/Types.h`, `Config.*`, `Logger.h` | Records, settings, logging |
| Index | `src/index/*` | Scan, database, inotify monitor, service lifecycle |
| Search | `src/search/*` | Query parser, matcher, parallel search engine |
| App | `src/app/*` | Async search orchestration, GLFW/ImGui lifecycle |
| UI | `src/ui/*` | Theme, fonts, search bar, result table, row renderer, footer, settings |
| Platform | `src/platform/*` | XDG paths, `xdg-open`, formatting |
| Packaging | `build.sh`, `run.sh`, `install.sh`, `data/` | Build/run/install, desktop entry, icons |

## Limitations

- No file-content search yet.
- No EFU file lists, bookmarks, filters, HTTP/FTP/ETP server or Windows service
  protocol.
- `inotify` watches are capped by `monitor_watch_limit` (default 50 000
  directories). When the budget is exhausted, press F5/Ctrl+R to rescan.
- `dm:` uses the modification time; creation and access times are not indexed.

## Credits

- Original idea: Everything by voidtools.
- Previous Linux prototype: 0xcds4r.
- IBM Plex fonts: IBM, SIL Open Font License 1.1, see
  `external/fonts/LICENSE-IBMPlex.txt`.
