# fetch-win

A `donut.c`-inspired system fetch tool that spins your OS logo in 3D with live-updating system info — ported natively to Windows.

![demo](demo.gif)

`fetch` turns any ASCII/Unicode logo into a 3D point cloud based on character density and renders it as a rotating relief with Blinn-Phong shading. System info is gathered natively with zero external runtime dependencies.

Based on [areofyl/fetch](https://github.com/areofyl/fetch) (originally inspired by [gentoo.c](https://github.com/areofyl/gentoo.c)).

---

## About this fork

Upstream `areofyl/fetch` targets Linux and macOS only. This fork adds a native Win32 platform backend (Console API, Registry, DXGI, IP Helper, `GetSystemPowerStatus`) so `fetch.exe` runs directly in Windows Terminal and ConHost with no WSL, Cygwin, or MSYS layer.

- **Modular layout:** `fetch.c` is split into `src/{core,config,logo,platform,renderer}`.
- **Separate versioning:** Version numbers in [`VERSION`](VERSION) are tracked independently from upstream.
- **Read-only upstream:** Upstream changes are ported by hand rather than merged (merging would undo the `src/` refactor). See [`docs/development.md`](docs/development.md) for details.

| Remote | Repository | Fetch | Push |
|---|---|---|---|
| `origin` | `ViolaPeracia/fetch-win` | yes | **yes** |
| `upstream` | `areofyl/fetch` | yes | **disabled** (`git remote set-url --push upstream DISABLED`) |

---

## Build & Test

CI builds and tests both **Windows (MinGW-w64)** and **Linux (POSIX)** on every push to `main` (see [`.github/workflows/ci.yml`](.github/workflows/ci.yml)).

### Windows (MinGW-w64 + CMake — recommended)

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Binary output: `.\build\fetch.exe`.

Alternative with `mingw32-make`:

```powershell
mingw32-make
mingw32-make test
mingw32-make smoke
```

### Linux / macOS

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/fetch
```

Alternative with `make`:

```sh
make
make test
./fetch
```

### Optional: Add `fetch.exe` to User `PATH` (Windows)

Copy `fetch.exe` to a directory (e.g. `C:\Tools\fetch`) and append it to your User `PATH` without overwriting existing entries:

```powershell
$fetchDir = "C:\Tools\fetch"
$userPath = [Environment]::GetEnvironmentVariable("Path", "User")
if ([string]::IsNullOrWhiteSpace($userPath)) {
    [Environment]::SetEnvironmentVariable("Path", $fetchDir, "User")
} elseif (($userPath -split ';') -notcontains $fetchDir) {
    [Environment]::SetEnvironmentVariable("Path", "$userPath;$fetchDir", "User")
}
```

Open a new terminal and verify with `where.exe fetch`.

---

## Usage & Controls

```powershell
fetch                        # run interactively until any key or Ctrl-C
fetch -l arch                # load a specific logo (built-in or via fastfetch)
fetch --shading-mode blocks  # 2x2 sub-cell quadrant shading
fetch --box --frames 60      # boxed info, stop after 60 frames
```

- **Exit:** Press any key (the keypress passes through to your shell) or `Ctrl-C`.
- **Rotate:** Click and drag the logo with the mouse; release to fling it with momentum.

### CLI Options

CLI flags always override configuration file settings.

| Flag | Description |
|---|---|
| `-l`, `--logo <name>` | Logo name (built-in: `windows`/`win`/`win10`/`win11`, `gentoo`; or any `fastfetch` logo) |
| `--rotate-x` / `--rotate-y` | Lock rotation to the X or Y axis |
| `-s`, `--speed <float>` | Rotation speed multiplier (`-1000` to `1000`, default `1.0`) |
| `--size <float>` | Logo scale (`0.5` to `5.0`, default `1.0`) |
| `--depth <float>` | 3D extrusion depth (`0.1` to `10.0`, default auto-scaled) |
| `--height <n>` | Override render height in rows (`1` to `200`) |
| `--box` | Draw a Unicode border box around the system info block |
| `--no-info` | Render only the 3D logo |
| `--no-color` | Disable logo coloring |
| `--frames <n>` | Stop after `n` frames (default: run forever) |
| `--infinite` | Run forever (compatibility alias; now default) |
| `--shading-mode <mode>` | `ascii` (default), `blocks` (2×2), or `sextants` (2×3) |
| `--shading-chars <str>` | Custom shading ramp (UTF-8 supported) |
| `-V`, `--version` | Show version |
| `-h`, `--help` | Show help |

---

## Configuration & Custom Logos

Full references: [`docs/configuration.md`](docs/configuration.md) · [`docs/custom-logos.md`](docs/custom-logos.md)

Files are resolved in order (first existing file wins):

- **Windows:** `%APPDATA%\fetch\{config,logo.txt}` → `%USERPROFILE%\.config\fetch\{config,logo.txt}` → `%HOME%\.config\fetch\{config,logo.txt}`
- **Linux / macOS:** `$XDG_CONFIG_HOME/fetch/{config,logo.txt}` → `~/.config/fetch/{config,logo.txt}`

Example `config` (line-oriented `key=value`, not JSON):

```ini
# Fields to display (in order; comment out or remove to hide)
os
host
kernel
uptime
packages
shell
display
wm
cpu
gpu
memory
swap
disk
ip
battery
powerprofile
colors

# Blank line separator and custom static fields
# ---
# custom_Editor=neovim

# Extra disks (Windows: disk=D:\  |  POSIX: disk=/home)
# disk=D:\

# Appearance & 3D settings
label_color=magenta
speed=1.0
size=1.0
depth=1.0
shading_mode=ascii
box=0
show_title=1
solid_edges=0
# height=36
```

Custom `logo.txt` files support ANSI SGR colors and an optional `# distro: <name>` header on line 1 to pick the color scheme. If `fastfetch` is installed, `-l <name>` invokes it directly without a shell.

---

## Shading Modes

Full reference: [`docs/shading-modes.md`](docs/shading-modes.md)

| `ascii` (default) | `blocks` | `sextants` |
|:---:|:---:|:---:|
| ![ascii](docs/shading-ascii.png) | ![blocks](docs/shading-blocks.png) | ![sextants](docs/shading-sextants.png) |
| brightness mapped to `.,-~:;=!*#$@` | 2×2 sub-cell quadrant coverage | 2×3 sub-cell sextant coverage |

`blocks` works in any UTF-8 terminal; `sextants` requires a font with the *Symbols for Legacy Computing* block.

---

## Native Windows System Info

All Windows metrics are gathered via Win32 APIs with static fields cached at startup and fast dynamic fields (**uptime**, **memory**, **swap**, **battery**) refreshed in place every ~1 second (20 frames):

- **OS / Host / Kernel / Uptime:** Registry, NT build info, high-resolution tick counter
- **CPU / GPU / Display:** Registry/system info, DXGI adapter & VRAM, active display mode & refresh rate
- **Memory / Swap / Disk:** `GlobalMemoryStatusEx`, volume APIs (auto-switches `GiB` → `TiB` at ≥ 1 TiB, extra drives via `disk=`)
- **Network / Battery / Power Profile:** IP Helper API (IPv4/IPv6), `GetSystemPowerStatus`, active Windows power scheme
- **Shell / Terminal / Theme / Font / Cursor:** Parent process snapshot, Windows Terminal / ConHost detection, dark/light mode
- **Packages:** Per-manager counts for **winget**, **Scoop**, and **Chocolatey** (reported separately, never summed)

---

## How It Works

1. **Logo loading** — loads `logo.txt`, built-in art, or `fastfetch` output (preserving ANSI SGR colors).
2. **Heightmap & point cloud** — maps each character's visual density to Z-depth, extrudes interior cells into Z layers (and edges too when `solid_edges=1`), and computes surface normals via finite differences.
3. **Projection & shading** — rotates and perspective-projects points onto a z-buffer with Blinn-Phong lighting, mapping brightness to the selected shading mode.
4. **Atomic rendering** — writes each frame in a single buffer write to eliminate flicker while updating live fields in place.

For a deep dive into the original algorithm, see the [upstream blog post](https://asdesai.com/blog/how-fetch-works/).

---

## Documentation

- [`docs/configuration.md`](docs/configuration.md) — full config options, colors, sanitization, and fields
- [`docs/custom-logos.md`](docs/custom-logos.md) — creating custom ASCII/Unicode/ANSI logos
- [`docs/shading-modes.md`](docs/shading-modes.md) — sub-cell shading details
- [`docs/development.md`](docs/development.md) — build notes, strict C11 rules, and upstream porting workflow
- [`docs/archive/roadmap.md`](docs/archive/roadmap.md) — completed Windows port design history

## License

See [`LICENSE`](LICENSE).
