# Continuation instructions

Read `HANDOFF.md` before editing and `docs/ARCHITECTURE.md` for deliberate deviations from the supplied plan. Keep HANDOFF.md current after meaningful progress and before ending a session. Preserve this file and the original plan.

This is a native C++20 Windows desktop app, not a website. Do not introduce Electron, a WebView, a polling render loop, or mock OS integrations presented as working features. Do not send clipboard content to any network service. This repo has no external dependency downloads.

Use Visual Studio 2022 with Desktop development with C++, a Windows 11 SDK, and CMake for the Windows host. The portable core also builds with GCC/Clang on Linux. `scripts/build-cross.sh` additionally builds the current host with Zig 0.17.1/Clang and MinGW headers; this has succeeded. The media service uses the bundled third_party/cppwinrt projection; retain its licenses/provenance and never mix it with another base.h. Cross-compilation does not replace a Windows desktop test or a native MSVC build. Never imply that Linux core tests validate the Windows UI or that unmeasured RAM/CPU targets have been achieved.

For platform changes, build on Windows and run the manual checklist when that environment is available. If unavailable, clearly record that fact and make Windows verification the next step. No agent delegation is requested by this file.
