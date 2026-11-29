# Optional app-local fonts

No Apple fonts are included or downloaded. If you have suitable font files you are entitled to use, place them here before building, or next to the portable executable under `assets/fonts/` (also accepts `fonts/`).

The island and Settings share a DirectWrite custom collection. SF Pro Display/Text/Rounded and SF Mono are preferred when available; otherwise installed SF fonts, Segoe UI Variable Display/Text, then Segoe UI are used. Numeric layouts enable OpenType tabular figures.

Font discovery is bounded to 16 files, 16 MiB per file and 64 MiB total. File extensions: `.otf` and `.ttf`. Restart after adding fonts. App-local fonts are not installed system-wide.
