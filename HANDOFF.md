# WinIsland 0.8.0 public preview handoff

## Source and distribution

Native C++20 Windows 11 x64. Version 0.8.0 adds independent feature transitions, wheel navigation, idle hiding, a native hover sensor and automatic/manual media selection. See docs/SMART_NAVIGATION.md and docs/ARCHITECTURE.md.

The public snapshot uses fresh history, excluding private development/installation records. Runtime behavior is preserved from the tested v0.8 baseline; the project's in-app link now opens the public repository. Public preparation adds documentation, the user-selected MIT license, per-user Setup, packaging verification and release automation.

Setup installs for the current user with a Start menu shortcut and uninstaller, preserves preferences and imports no certificates. The portable ZIP remains available. Both are unpackaged executables; notification previews are unavailable. Public preview downloads are unsigned. Never advise disabling Windows protections.

Developer MSIX tests use ephemeral self-signed certificates on disposable runners; that kit is not the public installation path. Stable signed distribution needs a durable trusted publisher. No private signing key is distributed.

## Verification

The v0.8 runtime passed native MSVC, eight Windows suites, six Linux suites, native GPU smoke, hidden-frame suspension/reveal, diagnostics, MakeAppx and signed-package install/identity on hosted runners. These are automated results. Physical sensor/corridor traversal, Explorer drag reveal, two real providers, real fullscreen, actual monitor/DPI changes, accessibility and measured performance remain pending.

Public preparation checks passed on 2026-11-29: native MSVC/eight Windows suites, six Linux suites, GPU smoke/idle recovery, developer MSIX identity and the new Setup install/reinstall/diagnostic launch/uninstall test. The latter verified executable identity, per-user shortcut/uninstall registration and settings/pins preservation. Public download archive integrity and SHA-256 checks passed. Release automation waits for every build/package job. See docs/BUILD_VERIFICATION.md and docs/WINDOWS_CHECKLIST.md. Do not describe synthetic tests as physical observations.

Publication is pending creation of the clean public repository and release. Existing development history remains private. The prepared Setup is unsigned; its successful CI installation does not establish publisher trust or physical Windows interaction quality.

## Continue work

Read AGENTS.md and docs/ARCHITECTURE.md before edits. Preserve native OS integration, coalesced callbacks, bounded resources and opt-in local-only capture. Keep this handoff current. Preserve Setup AppId across upgrades. Source maintenance must not change user certificate trust or install on a user's PC.
