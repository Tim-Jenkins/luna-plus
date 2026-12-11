# 2. Game text uses one code page, not Windows' own

Date: 2026-12-11
Status: Accepted

## Context

The game's text is 8-bit multibyte, not Unicode:
- **Source:** CP949 (Korean) string literals. ADR 0001 compiles them with `/source-charset:.949 /execution-charset:.949`, so their bytes match the original build.
- **Data files:** CP949 in the Korean data. The 2008 Taiwan server pack is Big5 (code page 950). The English CBT client's text is ASCII.
- **Network and database:** character names, chat and item names are `char` arrays in fixed-size structs, passed between client and servers as bytes.

The client (built `_MBCS`) and the engine treated those bytes with Windows' own code page:
- `ID3DXFont::DrawTextA` and `GetTextExtentPoint32A` convert with it.
- `IsDBCSLeadByte`, `CharNext`/`CharPrev` and the CRT's `_mbs*`/`_tcs*` functions split characters with it.

On a Korean Windows that is CP949 and everything works. On any other language, Korean draws as Latin-1 garbage, and cursor movement, backspace and line breaks split double-byte characters. Wine behaves the same unless its locale is Korean.

Options considered (#8):
1. **One game code page, applied at the boundaries.** The game decides the code page of its text, and every place that turns bytes into characters uses it.
2. **UTF-8 or wide strings throughout.** This changes the fixed-size `char` fields shared by client and servers, every data file and the database: close to a rewrite.
3. **Require a Korean system locale** (Windows setting, Locale Emulator, Wine `LANG`). No code, but every player must change system settings, and it doesn't help with Big5 data.

## Decision

Option 1. All game text is in one **game code page**: 949 by default, or set in `system/launcher.sav` with `codePage = <n>` (for example 950 for the Taiwan data).

- `[CC]Header/GameCodePage.h` holds it:
  - `GetGameCodePage` and `SetGameCodePage`. Setting it also calls `_setmbcp`, so the CRT's `_mbs*`/`_tcs*` functions follow it.
  - `IsGameLeadByte`, `GameCharNext` and `GameCharPrev` replace `IsDBCSLeadByte`, `CharNext` and `CharPrev`.
  - The client and the servers both compile it, so name filtering and message splitting in `[CC]Header` agree on both sides.
- **Drawing:** the renderer converts ANSI text to Unicode with that code page before drawing (`CFontBuffer::DrawText`, `CFontCache`). The client passes the code page through a new export, `SetTextCodePage`. `cFont` measures text the same way.
- **Text stays bytes everywhere else:** files, structs, the network and the database are unchanged, so the wire format and data stay compatible with the original builds.

## Consequences

- Korean text draws and edits the same on any Windows language and under Wine, without changing the system locale.
- One client runs with one code page. Data mixing encodings (such as Big5 names next to Korean literals) can't all display at once; pick the code page of the data in use.
- Glyphs still depend on the font. The game's `2002_EYA.ttf` covers Korean; other scripts may need another font.
- IME input in an ANSI window is converted by Windows with the system code page, which loses Hangul on non-Korean Windows. Reading the composition as Unicode and converting it to the game code page is separate work (#8).
- The servers' ODBC data sources need `AutoTranslate = No`, or the driver converts the database's text to the server machine's code page before the game sees it (`docs/running-locally.md`, step 3).
- The servers default to 949. A server set that uses other data would need the same setting on the server side; there's none yet.
- Moving to Unicode later (option 2) is still possible. This decision doesn't block it, and the boundary functions are the places that would change.
