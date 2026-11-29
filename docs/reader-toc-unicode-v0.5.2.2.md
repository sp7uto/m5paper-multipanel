# v0.5.2.2 — UNICODE TOC FIX

Owner reports Polish diacritics replaced by question marks in GO TO / TABLE OF CONTENTS after v0.5.2.1 acceptance. Root cause: TOC display used filesShort(), intentionally ASCII-only, not a parser or book-content issue.

Replace only TOC title display with existing generated DejaVu Sans 20px bitmap glyphs, including Polish diacritics. Bounded UTF-8 decoding and actual glyph-width fitting with ellipsis; keep nesting indentation and separate percentage field. Same font in both orientations; book font selection and size unaffected. Unsupported glyphs still use existing '?' fallback. No changes to reading layout, navigation, position identity, NVS, SD storage, file browser or touch zones.

Host tests cover all 18 Polish accented letters, UTF-8 truncation boundaries, width/ellipsis and malformed input. Existing font generator validates glyph coverage and nonempty bitmaps. Hardware checks: reference EPUB TOC titles with Polish letters in both orientations, nested titles, page navigation and links. Long titles may be shortened by ellipsis. Other UI/file names remain unchanged.
