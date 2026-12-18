# Holly

<img src="shell/linux/holly.png" alt="Holly logo" width="150"/>

**Holly** is a Sega Dreamcast emulator for Windows, named after the Dreamcast's main system chip. It is one of the consoles of **Arcadia**, the Windows app that runs both Holly and [Coppermine](https://github.com/Rabiehw1/Original-Xbox) (Original Xbox).

Holly targets Windows x86-64. Arcadia can launch games, collect session logs and install updates. Please report problems in [Holly issues](https://github.com/Rabiehw1/Holly/issues).

Holly is free software under the GNU General Public License, version 2 or later (see `LICENSE`).

## Downloads

Every push to `master` is built and published on [GitHub Releases](https://github.com/Rabiehw1/Holly/releases) as `holly-<version>-windows-x86_64.zip`. Arcadia installs and updates Holly for you.

## Launching, logs and releases

Holly follows the same conventions as Coppermine, so Arcadia can treat every console the same way.

During a Dreamcast game, press **Xbox Guide** or **Esc** for the game menu. **Tab** remains the default remappable menu key.

### Command line

```
holly.exe [-config_path <folder>] [-logs_path <folder>] [-config section:key=value,...] [<game image>]
```

- `-config_path`: folder for `emu.cfg` and the `data\` folder. Default: the folder holding `holly.exe`.
- `-logs_path`: folder for the logs. Default: `<config folder>\logs`. The `HOLLY_LOGS` environment variable does the same.
- `<game image>`: a `.gdi`, `.chd`, `.cdi` or `.cue` image to start straight away.

### Logs

Files in the logs folder:

- `holly.log`: everything Holly logs. Always written.
- `last-session.json`: how the current or most recent run went.

The previous run's files are kept as `holly.prev.log` and `last-session.prev.json`.

`last-session.json` (schema 1):

| Field | Meaning |
|---|---|
| `schema` | `1` |
| `version`, `commit` | Holly version (`v0.1.N`) and commit |
| `pid` | process ID |
| `started`, `ended` | UTC times; `ended` is `null` while running |
| `state` | `running`, `exited`, `failed` or `crashed`. `running` with a process that no longer exists means it ended without recording why. |
| `detail` | short reason for `failed` or `crashed` |
| `game` | path of the game being run, if any |
| `log` | `holly.log` |

### Releases

The release workflow (`.github/workflows/holly-release.yml`) tags `v<series>.<run number>` (series in `.github/release-series`) and publishes:

- `holly-<version>-windows-x86_64.zip`, plus `holly-windows-x86_64.zip` for fixed `releases/latest/download/` links
- `manifest.json`: schema 1, the same format as Coppermine's. Fields `name` (`Holly`), `console` (`dreamcast`), `version`, `tag`, `commit`, `published`, `release_url`, and `assets` (`windows-x86_64`, and `bootrom` for the experimental clean-room boot ROM), each with `name`, `url`, `size` and `sha256`.
- `SHA256SUMS`

## Clean-room boot ROM

`bootrom/` holds a clean-room Dreamcast boot ROM, written only from public documentation and observed hardware behaviour. It boots a test GD-ROM today but does not run commercial games yet. Its rules, per-file source log and roadmap are in `bootrom/README.md`; each release carries it as `holly-bootrom-<version>.bin`.

## Build from source (Windows)

Visual Studio 2022 with the C++ workload, CMake and Ninja, and the DirectX SDK (June 2010):

```
git clone --recursive https://github.com/Rabiehw1/Holly.git
cd Holly
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Linux, macOS, Android and other platform ports remain available as source. Holly currently publishes and supports Windows builds only.

## Credits

Holly is a fork of [Flycast](https://github.com/flyinghead/flycast) by flyinghead and contributors, derived from [reicast](https://github.com/skmp/reicast-emulator). Their work provides the emulation core. The [Flycast content service](https://flyinghead.github.io/flycast-content/) supplies arcade artwork and the Dreamcast console image.

On 2026-12-18 Holly updated its project links, package metadata, manual, build helpers and in-app credits, and removed inherited sponsorship links.
