# v0.5.1.1 — hardware retest

Owner confirms sample EPUB opens correctly after the explicit PSRAM DEFLATE state fix. Opening regression resolved for the tested file. Previous reset cause was not independently verified by serial logs. Full EPUB reader acceptance and other book formats remain pending. CI run 46302199592 succeeded, commit 94da086388ab659b66bf30b58a76fab19cfe3d76.

## Full hardware acceptance
Owner confirms 17/17 checks: EPUB opening, text, Polish glyphs, paragraphs/headings, chapter order, NEXT/PREV, font family/size, spacing/margins, justification, portrait/landscape, fullscreen/joystick, AUTO PAGE, resume after restart, TXT, GALLERY+, clock/APRS, no observed hangs. Accepted within tested scope. Larger and malformed books still require independent hardware tests.

## Owner requirements for v0.5.2
Kindle-inspired document navigation: previous/next chapter, go to selected position, beginning, table of contents, document and chapter reading progress / remaining. Integrate bookmarks and intuitive reading overlay; preserve exact text offset and orientation. Separate actual EPUB navigation hierarchy (EPUB3 nav/EPUB2 NCX) from fallback spine-derived chapter titles. TXT gets common navigation without fabricated chapter structure. Estimated time remaining, if implemented, must use observed reading rate and clearly mark estimates; no estimate before sufficient samples.
