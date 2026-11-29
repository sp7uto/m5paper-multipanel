# v0.4.1 — GALLERY+ hardware acceptance

Owner confirmed all 13 checks: JPG/PNG/BMP/QOI, NEXT/PREV, zoom in/out, pan, 90-degree rotation, FIT, FULL, tap restores controls, joystick navigation in fullscreen, BACK returns to directory, no observed hangs, clock and APRS operational.

Owner noted that resolution numerals were absent from the test images themselves, attributed to the previously generated common image template, not a gallery defect. Future test library should embed actual pixel dimensions, format, grayscale steps and corner markers in each image. No firmware change required for this observation.

Accepted within tested scope. Full library hash regression, malformed image handling and maximum memory limits not separately demonstrated. Next: v0.5.0 READER TXT, UTF-8 Polish glyphs, pagination, adjustable font and persistent reading position.
