# Pinned apps and file shelf

## Pins configuration

On first run WinIsland creates `%LocalAppData%\WinIsland\pins.json` with Files and Notepad pins if that file does not exist. Existing configuration is never replaced by defaults.

Open **Apps → Pinned apps → Edit**, update the JSON, save, then choose **Reload**. The editor is Notepad. Changes take effect on Reload or the next app launch; the app does not poll the file.

```json
{
  "version": 1,
  "pins": [
    {"name": "Files", "target": "C:\\Windows\\explorer.exe"},
    {"name": "Notes", "target": "C:\\Users\\Pao\\Documents"},
    {"name": "Project", "target": "https://example.com"}
  ]
}
```

Replace the example paths with paths that exist on your machine. Windows may be installed on a drive other than C:. Forward slashes also work for drive-rooted paths. Backslashes in JSON must be doubled.

| Setting | Limit or rule |
| --- | --- |
| File encoding | UTF-8; an initial UTF-8 BOM is accepted |
| Size | At most 65,536 bytes |
| Root keys | Exactly `version` and `pins`, in either order |
| Version | Integer literal `1` |
| Pin count | 0–12, shown six per page |
| Pin keys | Exactly `name` and `target`, in either order |
| Name | 1–48 UTF-16 units; no control characters |
| Target | 1–2,048 UTF-16 units |
| Local targets | Absolute drive-rooted or normal UNC file/folder paths |
| Web targets | http:// or https:// URLs |
| Unsupported | Relative paths, device namespaces, command lines with arguments, arbitrary URI schemes, comments, trailing commas, duplicate/unknown keys, invalid Unicode |

A pin opens its target with the normal Windows Open action. Executable arguments and working-directory customization are not supported. Invalid configurations keep the previous successfully loaded pins. A reload failure shows an explanation and does not silently substitute unrelated defaults.

Icons are extracted on load/reload, scaled to a bounded 48 × 48 GPU cache, and drawn with spring magnification on hover. Missing icons do not prevent a pin from appearing. Native icon extraction and appearance need Windows verification. File/network access during icon extraction is synchronous; profile before adding many network targets.

`QuickAppsService::save` validates before writing, flushes a temporary file, then replaces the JSON. The current UI edits through Notepad and uses Reload; no in-app pin form is present yet.

## Shelf workflow

1. Drag one or more existing files/folders from Explorer over the capsule. Apps opens its Shelf view.
2. Drop to stage path references. The app does not copy, rename or move the original files.
3. Drag a shelf row into a compatible receiving app, Explorer window, upload field or attachment area. The source offers the standard Unicode `CF_HDROP` format and **copy only**.
4. Use x to remove one reference or Clear to empty the shelf. Neither deletes files. Shelf state disappears on exit.

The receiving app decides what a file drop does, such as attaching a file or copying it to a destination folder. A completed drag does not automatically remove the shelf entry. Escape or releasing over an incompatible target cancels the transfer.

| Limit | Value |
| --- | --- |
| Staged references | 8 |
| Path length | Up to 32,767 UTF-16 units per reference |
| Transfer payload | At most 600,000 bytes |
| Duplicates | Exact path matches are ignored |
| Batch failures | All-or-nothing; a bad item/full shelf leaves the previous shelf intact |
| Transfer formats | Unicode `CF_HDROP` with bounded header/string parsing |
| Not supported yet | Virtual attachments, cloud placeholders without real paths, ANSI drops, file-content promises, reordering, persistent shelf history |

Existing paths are checked on staging and drag-out; files can become unavailable after staging. Drop interoperability has not been tested on Windows. Test with Explorer, a browser upload field and the apps you actually use before relying on it.
