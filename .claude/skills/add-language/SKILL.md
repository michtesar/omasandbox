---
name: add-language
description: Translate Omasandbox into another language that Omarchy supports, or fix a translation.
---

1. Copy the keys of `src/i18n/en.json` to `src/i18n/<code>.json`, with Omarchy's code for the language (`de`, `pt-BR`). A missing text shows in English, so a partial file is fine.
2. Translate names the way a player would say them. Tools (`Erase`, `Heat`, `Cool`) are verbs. `Light` and `Lead` are the noun and the metal. Keep `%1` and `%Ln`; counted texts need every plural form of the language.
3. List the file in `src/resources.qrc`. When it is complete, add the code to `COMPLETE` in `scripts/i18n-sync.py`.
4. The pixel font has to have the letters. Accented Latin is put together from the letter and its accent; other scripts fall back to a system font. Missing glyphs go into `data/font.txt`. Add the code to `theFontHasEveryLetter` in the tests if the font covers it.
5. `just test`, then look at it with `--language <code>`: the window, settings and help. Long words must not be cut off.
6. Translate `GenericName` and `Comment` in `share/omasandbox.desktop`.
