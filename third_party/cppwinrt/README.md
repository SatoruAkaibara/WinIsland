# Bundled C++/WinRT projection

These 80 generated headers are the include dependency closure of Windows.Foundation, Windows.Foundation.Collections, Windows.Media.Control, Windows.Storage.Streams, Windows.UI.Notifications, Windows.UI.Notifications.Management Windows.ApplicationModel and Windows.Data.Xml.Dom. They avoid an online dependency download during app builds and allow the same projection to compile under MSVC or Zig/Clang.

The code generator was built on Linux from Microsoft cppwinrt with Microsoft's pinned winmd metadata-reader dependency. The local generator identifier `2.0.20261129.0` is a local build tag, not a published Microsoft version number. Do not mix these files with a different base.h or SDK projection.

Exact generator/metadata snapshots and input hashes are in PROVENANCE.json. Generated header comments and LICENSE.txt must be retained. METADATA_LICENSE.txt records the metadata source license. No WinMD, compiler executable, NuGet runtime, or full SDK is required in the distributed source.

The XML DOM root added for test toasts required one documented postprocessing step: nine IInspectable-returning methods had empty consumer temporary and producer output names in this local generator's output. Each is named `winrt_impl_result`, matching its other generated methods, with no ABI change. PROVENANCE.json records the original header hash and replacement counts. Repeat this correction if regenerating with the same generator snapshot.

To regenerate: build cppwinrt using its official CMake project and the pinned winmd reader, run `cppwinrt -input Windows.winmd -output generated -base`, then copy the transitive `#include winrt/...` closure of the eight root headers. The original full projection was produced only under the scratch tooling folder, not in this project.
