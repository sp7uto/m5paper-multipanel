# v0.5.2.2 — UNICODE TOC FIX hardware acceptance

Firmware commit `762c417d3b1be1de654b08d7065871fd6e903c80`, CI run `46312396368` successful.

Owner confirms 7/7 checks:
- Polish glyphs in landscape TOC.
- Polish glyphs in portrait TOC.
- Readability of the new font.
- Nested indentation and percentage indicators.
- Chapter navigation remains functional.
- Hyperlinks and touch page turns remain functional.
- No observed hangs.

No additional remarks. Accepted within tested scope. Exhaustive Unicode coverage and long-title truncation were not separately confirmed on hardware. No firmware changes in this report.

Next release: v0.5.3 — BOOKMARKS & SEARCH. Reuse the Unicode label rendering for bookmark and search result snippets.
