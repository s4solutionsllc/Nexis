
<p align="center">
    <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/screenshots/header.png" width="800">
</p>

<p align="center">
  <b>Linux & macOS System Optimizer and Monitor</b><br>
  <sub>Free, open-source, all-in-one system optimizer, monitor, and manager for Linux and macOS</sub>
</p>

<p align="center">
  <a href="https://github.com/s4solutionsllc/Nexis/releases/latest"><img src="https://img.shields.io/github/v/release/s4solutionsllc/Nexis?label=latest%20release" alt="Latest Release"></a>
  <a href="https://github.com/s4solutionsllc/Nexis/actions/workflows/build.yml"><img src="https://github.com/s4solutionsllc/Nexis/actions/workflows/build.yml/badge.svg?branch=native" alt="Build Status"></a>
  <a href="https://github.com/s4solutionsllc/Nexis/blob/native/LICENSE"><img src="https://img.shields.io/github/license/s4solutionsllc/Nexis" alt="License: GPL v3"></a>
  <img src="https://img.shields.io/badge/Qt-6-41cd52?logo=qt" alt="Qt 6">
  <img src="https://img.shields.io/badge/C%2B%2B-17-blue?logo=cplusplus" alt="C++17">
  <img src="https://img.shields.io/badge/platforms-Linux%20%7C%20macOS-lightgrey" alt="Platforms: Linux | macOS">
  <img src="https://img.shields.io/github/downloads/s4solutionsllc/Nexis/total" alt="Downloads">
  <a href="https://launchpad.net/~s4solutionsllc/+archive/ubuntu/nexis"><img src="https://img.shields.io/badge/PPA-s4solutionsllc%2Fnexis-E95420?logo=ubuntu" alt="PPA: s4solutionsllc/nexis"></a>
  <a href="https://aur.archlinux.org/packages/nexis"><img src="https://img.shields.io/aur/version/nexis" alt="AUR version"></a>
    <!--<a href="https://crowdin.com/project/nexis"><img src="https://badges.crowdin.net/nexis/localized.svg" alt="Crowdin"></a>-->
</p>

## Features

### Monitor
- **Dashboard** -- Real-time CPU, memory, disk, GPU, and network monitoring with customizable tile layouts, a system health score, and a one-click maintenance wizard
- **Hardware Info** -- Detailed system, processor, graphics, memory, battery, and disk information at a glance
- **Resource Monitor** -- Historical charts for CPU, memory, GPU, network, and disk I/O
- **Kiosk Mode** -- F11 fullscreen dashboard-only mode for dedicated monitoring displays
- **GPU Monitoring** -- GPU utilization tracking for NVIDIA, AMD, and Intel (Linux); Apple Silicon (macOS)
- **Battery & Disk Health** -- Battery cycle count and capacity degradation, SMART disk health (NVMe + SATA)

### Manage
- **System Cleaner** -- Remove package caches, crash reports, application logs, app caches, and unused Flatpak runtimes
- **Scheduled Cleaning** -- Automated background cleaning via systemd, launchd, or cron with exclusion rules
- **Disk Tools** -- Find large/old files and scan for duplicates across directories
- **File Search** -- Search files by name, extension, size, and date with advanced filters
- **Process Manager** -- View, sort, filter, and manage running processes
- **Service Manager** -- Start, stop, and toggle system services (systemd / launchd)
- **Startup Apps** -- Manage auto-start applications with configurable delay
- **Package Uninstaller** -- Uninstall packages via APT, DNF, Pacman, Snap (Linux) or Homebrew (macOS)

### System
- **Docker Management** -- GUI for managing Docker images, containers, and volumes
- **System Logs** -- View, filter, and search journald/syslog entries by severity
- **Hosts File Editor** -- Manage `/etc/hosts` entries with DNS cache flushing
- **Network Diagnostics** -- Ping, traceroute, DNS lookup, open ports viewer, and firewall management
- **Power Profiles** -- Switch between power-saver, balanced, and performance modes (Linux); Spotlight rebuild, disk verify, and LaunchServices rebuild (macOS)
- **APT Repository Manager / Homebrew Taps** -- Manage package repositories with health checks, diagnostics, and one-click repair
- **Desktop Settings** -- Adjust GNOME (Linux) or macOS desktop preferences
- **Command Palette** -- Ctrl+K quick-navigation to any page or action
- **Theme Support** -- Dark, light, and system-auto color schemes
- **Internationalization** -- 34 languages supported

## How Nexis Compares

| | **Nexis** | Stacer (fork)¹ | Mission Center | BleachBit | OnyX | CleanMyMac |
|---|:---:|:---:|:---:|:---:|:---:|:---:|
| **Linux support** | :white_check_mark: | :white_check_mark: | :white_check_mark: | :white_check_mark: | :x: | :x: |
| **macOS support** | :white_check_mark: | :x: | :x: | Experimental | :white_check_mark: | :white_check_mark: |
| **Real-time monitoring** | :white_check_mark: | :white_check_mark: | :white_check_mark: | :x: | :x: | Partial |
| **GPU monitoring** | :white_check_mark: | :x: | :white_check_mark: | :x: | :x: | :x: |
| **Hardware info panel** | :white_check_mark: | :x: | Partial | :x: | :x: | :x: |
| **Battery & disk health** | :white_check_mark: | :x: | :x: | :x: | :x: | :x: |
| **System cleaning** | :white_check_mark: | :white_check_mark: | :x: | :white_check_mark: | :white_check_mark: | :white_check_mark: |
| **Scheduled cleaning** | :white_check_mark: | :x: | :x: | :x: | :x: | :x: |
| **Secure file shredding** | :white_check_mark: | :x: | :x: | :white_check_mark: | :x: | :white_check_mark: |
| **Disk analysis & duplicates** | :white_check_mark: | :x: | :x: | :x: | :x: | :white_check_mark: |
| **Process/service management** | :white_check_mark: | :white_check_mark: | :white_check_mark: | :x: | :x: | Partial |
| **Package uninstaller** | :white_check_mark: | :white_check_mark: | :x: | :x: | :white_check_mark: | :white_check_mark: |
| **App updater** | Partial⁴ | :x: | :x: | :x: | :x: | :white_check_mark: |
| **Malware removal** | :x: | :x: | :x: | :x: | :x: | :white_check_mark: |
| **Docker management** | :white_check_mark: | :x: | :x: | :x: | :x: | :x: |
| **System log viewer** | :white_check_mark: | :x: | :x: | :x: | :x: | :x: |
| **Network diagnostics** | :white_check_mark: | :x: | :x: | :x: | :x: | :x: |
| **Wake-on-LAN** | :white_check_mark: | :x: | :x: | :x: | :x: | :x: |
| **Kiosk mode** | :white_check_mark: | :x: | :x: | :x: | :x: | :x: |
| **Open source** | :white_check_mark: GPL-3.0 | :white_check_mark: GPL-3.0 | :white_check_mark: GPL-3.0 | :white_check_mark: GPL-3.0 | :x: | :x: |
| **Price** | **Free** | Free | Free | Free | Free | $34.95/year² |
| **Last release**³ | Sep 2026 | Sep 2026 | Jul 2026 | Sep 2026 | Sep 2026 | Active |

¹ Upstream [Stacer](https://github.com/oguzhaninan/Stacer) was officially abandoned (last release 2019); the actively maintained community fork ([QuentiumYT/Stacer](https://github.com/QuentiumYT/Stacer), now the Debian upstream) is compared here.
² Subscription (1 Mac); a one-time license is also available, now $89.95.
³ As of September 2026; Nexis's own cell reflects its actual last release rather than that check date.
⁴ macOS only: Homebrew cask update checks plus a verified download/install path for non-Homebrew apps that publish a Sparkle feed.

*Based on each project's documented features and release data, verified September 2026. Spotted an error? Corrections welcome via [issue](https://github.com/s4solutionsllc/Nexis/issues).*

## Background

Nexis began as a fork of [Stacer](https://github.com/oguzhaninan/Stacer), a popular Linux system optimizer created by oguzhaninan. After the original project went inactive (last release 2019, officially declared abandoned), development continued here -- porting to Qt 6 and C++17, adding native macOS support, GPU monitoring, a hardware info panel, kiosk mode, and fixing hundreds of bugs and regressions inherited from the upstream codebase. As the feature-set diverged, the project was rebranded as Nexis to reflect that it had become something new. Stacer's lineage lives on in two places today: the [QuentiumYT fork](https://github.com/QuentiumYT/Stacer), which carries Stacer forward on Linux, and Nexis, which grew into a cross-platform rebuild. Stacer laid the foundation; Nexis is where it goes from here.

## Downloads

Install via [PPA](#install-via-ppa-ubuntu), [COPR](#install-via-copr-fedora), [AUR](#install-via-aur-arch-linux), or [Homebrew](#install-via-homebrew-macos) for automatic updates (on Debian or Devuan, see [Install on Debian / Devuan](#install-on-debian--devuan)), or download pre-built binaries from the [Releases page](https://github.com/s4solutionsllc/Nexis/releases/latest):

- **Linux x86_64**: `.deb` package, `.AppImage` portable, standalone binary
- **Linux ARM64** (aarch64): `.deb` package, `.AppImage` portable, standalone binary
- **macOS Apple Silicon**: `.dmg` disk image

### Install via PPA (Ubuntu)

```bash
sudo add-apt-repository ppa:s4solutionsllc/nexis
sudo apt update
sudo apt install nexis
```

Supports Ubuntu 26.04 (Resolute) and 26.10 (Stonking) on both x86_64 and ARM64. Updates are delivered automatically via `apt upgrade`. (Ubuntu 25.04 Plucky and 25.10 Questing both reached end-of-life and are no longer PPA series.)

> **Ubuntu 22.04 / 24.04 (and Linux Mint Zena):** Nexis 2.6+ requires Qt 6.8 LTS, which is not available in those repositories. Install via [AppImage](https://github.com/s4solutionsllc/Nexis/releases/latest) or upgrade to Ubuntu 26.04+.

> **Ubuntu 26.04 with the amd64v3 architecture variant enabled:** if you opted into the [amd64v3 microarchitecture repos](https://documentation.ubuntu.com/release-notes/26.04/summary-for-lts-users/#architecture-variants-and-amd64v3), `apt` may fail to resolve the Nexis PPA because it only publishes plain `amd64` packages. Edit the PPA's deb822 `.sources` file under `/etc/apt/sources.list.d/` and add an explicit `Architectures: amd64` field:
> ```
> Types: deb
> URIs: https://ppa.launchpadcontent.net/s4solutionsllc/nexis/ubuntu/
> Suites: resolute
> Components: main
> Architectures: amd64
> Signed-By: /usr/share/keyrings/s4solutionsllc-ubuntu-nexis.gpg
> ```
> Then run `sudo apt update` again.

### Install via COPR (Fedora)

```bash
sudo dnf copr enable luke-s4solutions/nexis
sudo dnf install nexis
```

Supports Fedora 43, Fedora 44, and Rawhide on x86_64. Updates are delivered automatically via `dnf upgrade`. Packages are built and signed by [COPR](https://copr.fedorainfracloud.org/coprs/luke-s4solutions/nexis/); `dnf copr enable` imports the repository's GPG key on first use.

> **COPR is not an official Fedora repository.** It is Fedora's community build service — packages there are not reviewed by Fedora QA. `dnf copr enable` will ask you to confirm this before adding the repo.

### Install via AUR (Arch Linux)

```bash
yay -S nexis
```

Also works with `paru` or any other AUR helper. Builds from source — requires Qt6 development packages which are pulled in automatically. Updates are delivered via `yay -Syu`.

### Install on Debian / Devuan

There is no Debian apt repository or Debian-archive package yet. On Debian 13 and Devuan 6 install the native **`_debian13.deb`** from the [Releases page](https://github.com/s4solutionsllc/Nexis/releases/latest); on Debian 12 and Devuan 5 install the **AppImage**, which bundles Qt 6 and runs on glibc 2.35 or newer.

| Distribution | Install with |
|---|---|
| Debian 13 (trixie) / Devuan 6 Excalibur | `nexis_<version>-1_<arch>_debian13.deb` (amd64 or arm64) |
| Debian 12 (bookworm) / Devuan 5 Daedalus | AppImage (bookworm's Qt 6.4 is below Nexis's Qt 6.8 floor) |

```bash
# Debian 13 / Devuan 6 — apt resolves Qt 6.8 from the stock archive
sudo apt install ./nexis_*_debian13.deb
```

```bash
# AppImage (Debian 12 / Devuan 5, or any release if you prefer it).
# AppImages need FUSE 2 to mount themselves.
sudo apt install libfuse2t64        # Debian 13 / Devuan 6 (on Debian 12 / Devuan 5: libfuse2)

chmod +x Nexis-*-x86_64.AppImage
./Nexis-*-x86_64.AppImage
```

Use the `aarch64` AppImage on ARM64. If you would rather not install FUSE, run `./Nexis-*.AppImage --appimage-extract-and-run`.

> **Don't use the `_ubuntu2604.deb` on Debian.** It is built against Ubuntu 26.04's Qt 6.10 and depends on `libqt6core6t64 (>= 6.10.2)`, so `apt install` fails with unmet dependencies on Debian 12/13 and Devuan. The `_debian13.deb` is built on Debian 13 and pins Qt 6.8.

**Devuan and other systems without systemd.** Nexis runs, but the parts that talk to systemd do nothing useful:

- **Services** shows "Services requires systemd" instead of a service list; start, stop, enable and disable are not available. Use `service` / `rc-update` / `update-rc.d` from a terminal.
- **System Logs** needs `journalctl`; without journald the page reports that it could not start it.
- **Boot analysis** and the **systemd-oomd** panel report that `systemd-analyze` / `systemd-oomd` are not available.
- **SSD TRIM** can still run `fstrim` on demand, but its weekly-timer status and toggle are systemd-only and will read "disabled".
- **Firewall** (ufw) status is read from `/etc/ufw/ufw.conf` when `systemctl` is absent.

Everything else (dashboard, processes, resources, cleaner, uninstaller, disk tools, network) does not depend on systemd.

### Install via Homebrew (macOS)

```bash
brew tap s4solutionsllc/nexis
brew trust s4solutionsllc/nexis        # required on Homebrew 6.0+ (third-party tap)
brew install --cask nexis
```

Requires macOS 14+ (Sonoma) on Apple Silicon. Updates are delivered via `brew upgrade --cask nexis`.

> **Homebrew 6.0+** requires third-party taps to be trusted before their casks
> will load. Without `brew trust`, `brew install`/`upgrade`/`outdated` refuse the
> cask with `Refusing to load cask … from untrusted tap`, so new releases never
> appear. Trusting the tap once is sufficient; future upgrades work normally.

## Screenshots

<p align="center">
    <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/screenshots/dashboard.png" width="700">
    <br><em>Dashboard -- real-time system monitoring</em>
</p>

<p align="center">
    <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/screenshots/system-cleaner.png" width="700">
    <br><em>System Cleaner -- remove caches, logs, and crash reports</em>
</p>

<p align="center">
    <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/screenshots/resource-monitor.png" width="700">
    <br><em>Resources -- historical CPU, memory, GPU, network, and disk I/O charts</em>
</p>

<details>
<summary><strong>View all screenshots</strong></summary>
<br>

| Page | Screenshot |
|---|---|
| Hardware Info | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/screenshots/hardware-info.png" width="500"> |
| Startup Apps | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/startup-apps.png" width="500"> |
| Search | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/search.png" width="500"> |
| Services | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/services.png" width="500"> |
| Processes | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/processes.png" width="500"> |
| Uninstaller | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/uninstaller.png" width="500"> |
| System Logs | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/system-logs.png" width="500"> |
| Resources | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/resources-overview.png" width="500"> |
| Helpers | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/helpers-hosts.png" width="500"> |
| APT Repository Manager | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/apt-repos.png" width="500"> |
| GNOME Settings | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/gnome-settings.png" width="500"> |
| GNOME Settings (Window Manager) | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/gnome-settings-windowmanager.png" width="500"> |
| GNOME Settings (Mouse/Touchpad) | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/gnome-settings-mouse.png" width="500"> |
| Settings | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/settings.png" width="500"> |
| Feedback | <img src="https://raw.githubusercontent.com/s4solutionsllc/Nexis/native/website/public/images/guide/feedback.png" width="500"> |

</details>

## Building from Source

### Prerequisites

#### Linux

Install Qt 6 development libraries:

**Ubuntu / Debian:**
```bash
sudo apt install cmake g++ qt6-base-dev qt6-charts-dev qt6-svg-dev \
  qt6-tools-dev-tools qt6-l10n-tools
```

**Fedora / RHEL:**
```bash
sudo dnf install cmake gcc-c++ qt6-qtbase-devel qt6-qtcharts-devel \
  qt6-qtsvg-devel qt6-qttools-devel qt6-linguist
```

**Arch Linux:**
```bash
sudo pacman -S cmake qt6-base qt6-charts qt6-svg qt6-tools
```

> **Note:** On minimal or headless environments you may also need `libgl1-mesa-dev` (Debian/Ubuntu) or equivalent OpenGL headers.

#### macOS

```bash
brew install qt@6 cmake adwaita-icon-theme
```

After installing, ensure Qt is in your path:
```bash
export PATH="$(brew --prefix qt@6)/bin:$PATH"
```

### Build

```bash
mkdir -p build && cd build
cmake .. -DCMAKE_PREFIX_PATH=$(brew --prefix qt@6)
make -j$(sysctl -n hw.ncpu)
```

## Development

Nexis is co-authored by [Claude Code](https://claude.ai/claude-code), Anthropic's AI coding agent. Claude Code contributes to architecture decisions, feature implementation, bug fixes, CI/CD pipelines, and release engineering -- working alongside the human maintainer as a pair-programming partner.

## Translations

Nexis supports 34 languages. Translations are managed via [Crowdin](https://crowdin.com/project/nexis) -- no coding required to contribute. Sign up, pick a language, and start translating in your browser.

New translations are automatically synced back to this repository via pull request.

### Maintainer Setup

To enable the Crowdin sync pipeline for a new fork:

1. Create a project at [crowdin.com](https://crowdin.com) (free for open source).
2. Add two repository secrets in GitHub Settings > Secrets:
   - `CROWDIN_PROJECT_ID` -- numeric project ID from the Crowdin dashboard.
   - `CROWDIN_PERSONAL_TOKEN` -- personal access token from Crowdin account settings.
3. Seed the project with existing translations (one-time):
   ```bash
   brew install crowdin                # macOS
   export CROWDIN_PROJECT_ID=<id>
   export CROWDIN_PERSONAL_TOKEN=<token>
   crowdin upload sources --config crowdin.yml
   crowdin upload translations --config crowdin.yml --auto-approve-imported
   ```
4. The `crowdin-sync.yml` GitHub Action handles ongoing sync automatically.

## Contributing

Bug reports and feature requests are welcome! Please [open an issue](https://github.com/s4solutionsllc/Nexis/issues) or submit a pull request. See [CHANGELOG.md](CHANGELOG.md) for release history.

## Maintenance & Releases

Nexis is a free, GPL-3.0 reference product with a single named full-time maintainer (no capacity time-box). If you are a future maintainer (human or agent) inheriting the project, read these in order:

- [`docs/MAINTAINER_SOP.md`](docs/MAINTAINER_SOP.md) — ownership, time-box, on-call cadence, decision rights.
- [`RELEASE.md`](RELEASE.md) — end-to-end release runbook (tag, build matrix, code signing, Homebrew/AUR/PPA bumps, CVE expedited path, post-release verification, dry-run procedure).

---
Nexis is maintained by [S4 Solutions](https://s4solutions.ai/products/nexis?utm_source=github&utm_medium=referral&utm_campaign=nexis_readme), built and operated by [S4's agent workforce](https://s4solutions.ai/?utm_source=github&utm_medium=referral&utm_campaign=nexis_readme). IT, operations and AI consulting for growing businesses. Our fee is tied to the results we deliver.
