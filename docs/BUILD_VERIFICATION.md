# WinIsland 0.8.0 verification

## Runtime baseline

The runtime passed native MSVC, eight Windows suites and six Linux model suites. Hosted Windows verification includes native sensor styles/regions, controlled navigation/input, GPU screenshots, idle rendering suspension and a fresh frame after reveal. Diagnostics, MakeAppx, development signing and MSIX install/identity also passed on disposable runners.

The navigation suite includes 289 checks. Synthetic geometry covers widths 800, 1280, 1920, 2560, 3440 and 3840 at 100/125/150/200% scale, including negative coordinates. These are model/native tests with supplied inputs, not physical display observations.

## Public installer

Preparation CI passed on 2026-11-29: per-user Inno Setup compiled, installed, reinstalled, launched in diagnostic mode and uninstalled on a disposable Windows runner. The smoke verified executable identity, Start menu and uninstall registration, and settings/pins preservation. The native Windows/Linux/UI and developer MSIX jobs also passed. A same-version reinstall was tested; an upgrade from an older public installer and interactive wizard traversal were not observed.

Public release automation repeats these checks for tagged previews and publishes only after all jobs pass. Check the public Actions result for the exact released commit.

Setup and the portable app are unsigned. Neither imports certificates. The separate developer MSIX test does not make Setup trusted or enable notification previews in unpackaged installations.

## Pending desktop checks

Physical sensor-to-pill movement, Explorer drag reveal, rapid navigation/control targeting, source changes during scrubbing with two real providers, real fullscreen apps and actual monitor/DPI changes. Check 2560 × 1440 and other resolutions at 100/125/150/200%, negative coordinates and monitor changes. Also complete accessibility, device-loss and measured CPU/RAM/frame-pacing checks.

No numeric CPU, memory or frame-rate target is claimed. Automated screenshots use controlled inputs, not real provider or physical pointer observations. The release remains a preview.

## Published preview

[Public tagged CI](https://github.com/SatoruAkaibara/WinIsland/actions/runs/46246763986) passed Windows, Linux, Setup smoke, developer MSIX and publishing jobs for source `71ff0c2113a78e91986f74b8fffc912609b1fc42`, tag `v0.8.0-preview.1`. The attached public files are unsigned Setup, portable ZIP and SHA256SUMS.txt. Physical Windows interaction checks remain pending as described above.
