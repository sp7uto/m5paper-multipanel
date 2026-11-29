# MultiPanel READER, GALLERY and FILES roadmap / Plan rozwoju

Owner requested integrated ebook reader (EPUB, MOBI, possibly PDF), multi-format image viewer and related utilities on M5Paper v1.1. These are proposed modules, not implemented or hardware-tested features. Preserve existing firmware, modules, languages and settings; no separate firmware installation required.

## Foundations
Complete hardware acceptance of SD browser and authenticated upload/file administration. SD and display share SPI; serialize access, close handles between UI operations, avoid background SD writes during rendering. Keep NVS authoritative for settings; no credentials on card. Use bounded buffers, PSRAM when available, measure free heap and firmware partition size. Handle absent/full/corrupt SD, malformed files, cancellation, and power loss. No auto-format. Modules must not destabilize APRS, METEO or NETWORK.

Suggested folders: /multipanel/books, /multipanel/images, /multipanel/documents, /multipanel/comics, /multipanel/reader-state, /multipanel/cache. Create only when needed, never overwrite foreign files. Reader/gallery may browse user files anywhere on mounted SD. Cache can be rebuilt independently; reading progress uses recoverable records.

## READER
Start TXT UTF-8 with Polish glyphs, pagination, portrait/landscape, font size, chapter/bookmarks and last position. Native DRM-free EPUB 2/3 subset next, including cover, metadata, spine/TOC and bounded XHTML parsing, images and safe ZIP handling. Reference atomic14/diy-esp32-epub-reader (original M5Paper support); inspect license, dependencies and memory/partition budget before reuse. Do not assume Paper S3 firmware works on original ESP32. MOBI/PRC, AZW3, FB2 via conversion first; evaluate bounded native parser later. PDF initially offline rendered grayscale page images + manifest; no promise of native general PDF renderer. CBZ sequential image pages, HTML/Markdown simplified text rendering. No DRM bypass. Disable scripts, remote resources and external entity expansion; bound archive expansion and entries.

## GALLERY
Native JPG/PNG/BMP/QOI via M5GFX where compatible. Validate dimensions before decoding, limit allocation, scale to panel, grayscale/dithering, orientation, fit/zoom/pan, optional thumbnails and slideshow. GIF first frame, TIFF/WebP/SVG only after compatibility and resource tests, otherwise convert. No executable SVG content. Reference https://docs.m5stack.com/en/arduino/m5gfx/m5gfx_image and https://docs.m5stack.com/en/arduino/m5paper/sdcard.

## FILES / DOCUMENTS
Local file browser on touch display, text/CSV/log/JSON previews with limits, open recognized types in reader/gallery. Later offline station logs, manuals, maps, checklists, personal notes, calendar import, QR display; optional OPDS catalog or authenticated Calibre content server integration. Document previews are read-only by default. Do not execute file content.

## Conversion companion
Consider adding optional local conversion to multipanel-tools: rasterize PDF to 540x960 or 960x540 grayscale pages with manifest and source title; convert unsupported books to EPUB/TXT through user-controlled tools. Client-side/offline processing preferred, no cloud upload by default. Keep original files. Verify third-party licenses and actual format compatibility before implementing.

## Delivery order
1. v0.2.0 SD browser/TLS acceptance; existing storage roadmap remains active.
2. File manager upload and basic operations; serialized storage and persistent APRS cache according to existing roadmap.
3. FILES + TXT reader and native image gallery, shared navigation and orientation.
4. Native EPUB after feasibility prototype and license review.
5. Conversion companion, PDF page viewer and CBZ; later optional advanced formats and catalogs.
Version numbers for later stages not fixed. Validate each stage on original M5Paper v1.1, including RAM, SPI, display orientation, Wi-Fi and APRS regression. PL/EN and per-module language overrides retained. Do not port heavy reader to LilyGO without separate feasibility assessment.
