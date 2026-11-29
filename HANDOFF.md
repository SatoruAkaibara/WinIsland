# WinIsland 0.8.0 public preview handoff

## Source and distribution

Native C++20 Windows 11 x64. Version 0.8.0 adds independent feature transitions, wheel navigation, idle hiding, a native hover sensor and automatic/manual media selection. See docs/SMART_NAVIGATION.md and docs/ARCHITECTURE.md.

The public snapshot uses fresh history, excluding private development/installation records. Runtime behavior is preserved from the tested v0.8 baseline; the project's in-app link now opens the public repository. Public preparation adds documentation, the user-selected MIT license, per-user Setup, packaging verification and release automation.

Setup installs for the current user with a Start menu shortcut and uninstaller, preserves preferences and imports no certificates. The portable ZIP remains available. Both are unpackaged executables; notification previews are unavailable. Public preview downloads are unsigned. Never advise disabling Windows protections.

Developer MSIX tests use ephemeral self-signed certificates on disposable runners; that kit is not the public installation path. Stable signed distribution needs a durable trusted publisher. No private signing key is distributed.

## Verification

The v0.8 runtime passed native MSVC, eight Windows suites, six Linux suites, native GPU smoke, hidden-frame suspension/reveal, diagnostics, MakeAppx and signed-package install/identity on hosted runners. These are automated results. Physical sensor/corridor traversal, Explorer drag reveal, two real providers, real fullscreen, actual monitor/DPI changes, accessibility and measured performance remain pending.

Public preparation checks passed on 2026-11-29: native MSVC/eight Windows suites, six Linux suites, GPU smoke/idle recovery, developer MSIX identity and the new Setup install/reinstall/diagnostic launch/uninstall test. The latter verified executable identity, per-user shortcut/uninstall registration and settings/pins preservation. Public download archive integrity and SHA-256 checks passed. Release automation waits for every build/package job. See docs/BUILD_VERIFICATION.md and docs/WINDOWS_CHECKLIST.md. Do not describe synthetic tests as physical observations.

The public repository is https://github.com/SatoruAkaibara/WinIsland. Its fresh history contains no private development commits. Public source commit 71ff0c2113a78e91986f74b8fffc912609b1fc42 is tagged v0.8.0-preview.1. The public release is https://github.com/SatoruAkaibara/WinIsland/releases/tag/v0.8.0-preview.1. Its tagged release workflow passed all five jobs, including publishing, in https://github.com/SatoruAkaibara/WinIsland/actions/runs/46246763986. Setup, portable ZIP and SHA256SUMS.txt are attached directly to the release. Setup is unsigned; successful CI installation does not establish publisher trust or physical Windows interaction quality. Existing private development history remains private.

## Continue work

Read AGENTS.md and docs/ARCHITECTURE.md before edits. Preserve native OS integration, coalesced callbacks, bounded resources and opt-in local-only capture. Keep this handoff current. Preserve Setup AppId across upgrades. Source maintenance must not change user certificate trust or install on a user's PC.
