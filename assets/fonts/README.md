# Fonts

Geist and Geist Mono, Kestrel's typefaces, built into the program so that nothing is read from the
operating system. The files are V1's, unchanged (revision `60d688b3`, `assets/fonts`).

| File | Weight | Used for |
| --- | --- | --- |
| `Geist-Regular.ttf` | 400 | body, caption |
| `Geist-Medium.ttf` | 500 | body-strong, label |
| `Geist-SemiBold.ttf` | 600 | display, title, heading, overline |
| `GeistMono-Regular.ttf` | 400 | data, data-sm, code |
| `GeistMono-Medium.ttf` | 500 | data-lg |

From Vercel's release [v1.9.2](https://github.com/vercel/geist-font/releases/tag/v1.9.2), under the SIL
Open Font Licence 1.1 (`OFL.txt`).

## Fallbacks for Greek, arrows and relations

Geist has no Greek letters, and Geist Mono lacks some arrows and mathematical relations. As the design
system says, each Geist face has Noto merged behind it; Geist's own glyphs always come first.

| File | Characters | Merged behind |
| --- | --- | --- |
| `NotoSans-Greek-Regular.ttf`, `-Medium`, `-SemiBold` | Greek, U+0370 to U+03FF | Geist of the same weight |
| `NotoSansMono-Greek-Regular.ttf`, `-Medium` | Greek, U+0370 to U+03FF | Geist Mono of the same weight |
| `NotoSansMath-Arrows-Regular.ttf` | arrows and relations, U+2190 to U+22FF | every face |

From the hinted TTFs in [notofonts.github.io](https://github.com/notofonts/notofonts.github.io), under the
SIL Open Font Licence 1.1 (`OFL-Noto.txt`, `OFL-Noto-Math.txt`). They are subsets holding only those
ranges, made for V1 with fontTools:

```
python -m fontTools.subset NotoSans-Regular.ttf --unicodes=U+0370-03FF --hinting --layout-features='*' \
    --output-file=NotoSans-Greek-Regular.ttf
python -m fontTools.subset NotoSansMath-Regular.ttf --unicodes=U+2190-21FF,U+2200-22FF --hinting \
    --layout-features='*' --output-file=NotoSansMath-Arrows-Regular.ttf
```

A Kestrel given to anyone must carry the three licence files with it; building the fonts in does not
do that. Nothing packages them yet.

## How they get into the program

The build runs `tools/fonts/generate.py`, which writes each file as an array of bytes in C++, with one
number read from inside it: its line height in ems. The result goes in the build folder and is not
committed.
