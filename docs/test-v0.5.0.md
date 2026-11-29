# v0.5.0 — READER TXT hardware tests

Owner confirmed 20 of 21 checks: TXT rendering, Polish glyphs, width fit, font size, line spacing, margins, justification, NEXT/PREV, preserved position after typography changes, fullscreen and joystick, progress, restart resume, automatic page turn, interval, disabling auto, countdown, EOF stop, no observed hangs, GALLERY+, clock/APRS. SERIF/SANS switching unconfirmed, not a reported failure.

Owner requires independent portrait/landscape text orientation, distinct from global display rotation. Reflow using logical 540x960 or 960x540 reading dimensions, preserve byte offset, settings and AUTO PAGE; map touch and controls consistently. Implement and test before EPUB. Full safety/size-limit and hash regressions not separately reported.

## Follow-up acceptance
Owner confirmed SERIF/SANS switching works. All 21 original checklist items now accepted. Independent portrait orientation remains a new requirement before EPUB. Owner also requested a wider choice of font families; plan selection of additional readable Polish-capable fonts, with firmware size and licensing checks.
