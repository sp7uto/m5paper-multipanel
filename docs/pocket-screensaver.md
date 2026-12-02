# Pocket Sleep screensaver / Wygaszacz ekranu

User-approved context selection; portable policy and EPUB cover extraction implemented. Display and power-off integration remain disabled pending validation.

## PL
- READER > USPij: okladka aktualnie otwartej ksiazki, niezaleznie od ustawienia systemowego. NETWORK / SIEC > POCKET SLEEP > USPij: wlasny obraz wskazany przez uzytkownika albo wybrany ekran systemowy (ostatni ekran lub wbudowany ekran uspienia). Brak poprawnej okladki (w tym TXT), brak pliku lub blad przygotowania oznacza zachowanie ostatniego ekranu.
- Wybor wlasnego obrazu z istniejacej galerii lub pliku na microSD. Preferowany PNG 960x540 lub 540x960, skala szarosci; bez deformacji, z zachowaniem orientacji. Wykorzystac istniejacy sprawdzany dekoder galerii, obowiazujace limity rozmiaru i walidacje, bez nowej biblioteki. Inne istniejace formaty galerii (baseline JPG, BMP, QOI) dopiero po testach.
- Przed uspieniem zapisac pozycje i ustawienia, sprawdzic brak aktywnych transferow, przygotowac caly obraz w buforze, zamknac plik. Jesli brak pliku, karta niedostepna, brak pamieci lub blad dekodowania, zachowac poprzedni ekran i kontynuowac bezpieczne uspienie; nie restartowac i nie wymagac sieci.
- Jednorazowe wyswietlenie, potwierdzenie zakonczenia odswiezania EPD przed odcieciem zasilania; brak timerow, animacji i okresowych odswiezen. Jesli zapis danych lub stan EPD jest niepewny, nie wylaczac zasilania.
- Zachowac obraz przez okres blokady, rowniez przy przypadkowym wlaczeniu. Dopiero poprawna sekwencja srodkowego przycisku przywraca ostatni modul/strone. Nie uruchamiac radia ani dotyku przed odblokowaniem.
- Zapis preferencji osobnym kluczem NVS, bez zmian danych ksiazek i radio_v1. Wbudowany prosty ekran nie zalezy od SD. Funkcja opcjonalna; ostatni ekran pozwala uniknac dodatkowego odswiezenia.
- Brak zmian WebFlasher, stabilnego firmware lub ustawien zasilania w tym etapie.

## EN
User-approved behavior: sleep requested from READER uses the current book cover, independently of panel preferences. Sleep requested from NETWORK/panel uses the selected user image or explicit last/built-in screen mode. Missing or invalid image retains last screen (including TXT without a cover). Prefer native-resolution grayscale PNG (960x540 or 540x960); preserve aspect ratio and orientation. Reuse bounded validated gallery decoder, no new library. Persist selection separately. Save reader state and close files before power-off. Prepare image in memory before changing display; missing/invalid image or allocation failure falls back to retaining current screen. Wait for actual EPD refresh completion; if data save or display completion is uncertain, refuse power-off. No animations, timers or refreshes during sleep. Keep the image through accidental boot and restore previous view only after accepted center-button sequence. No radio or touch before unlock. Last-screen mode avoids one extra refresh.

## Acceptance
- Valid image, missing file, unmounted SD, corrupt file, insufficient memory, both rotations and orientations.
- Preserve reader state and prevent power-off during writes.
- Complete EPD update before power cut; verify unchanged image while powered off and during rejected unlock.
- Confirm return to same page, no phantom input, no unexpected RF activation.
- Measure incremental energy cost of one refresh and confirm no periodic wake.

## Implementation stage 1
- include/pocket_screensaver.h: deterministic context selection, 24 selection checks and 8 shutdown-safety combinations. No GPIO or display side effects.
- include/reader_epub.h: separate readCover() for EPUB3 manifest cover-image property and EPUB2 metadata name=cover. PNG and JPEG only; ZIP entry limit 512 KiB, existing exact length, CRC, safe local path and encryption checks. Binary extraction is explicit; default XML/text path still rejects NUL bytes. No external URL, image guessing, extraction to disk or cover parsing in normal reading path. Caller must still validate dimensions and decode using existing gallery pipeline. A cover may be unsupported without affecting reading.
- New host fixtures: EPUB2/3 PNG success, absent, external, ambiguous, invalid, oversized, bad CRC, no cover, DRM. Ordinary reading must remain functional for cover errors.
- Integration pending: GALLERY selection, NVS path, READER/NETWORK sleep command, screen buffer composition, display-completion check and restore/power latch. No actual sleep function enabled by these commits.

## Implementation stage 2 – 0.6.6-saver1
- GALLERY: select currently decoded image with SET SAVER / WYGASZACZ, confirm NVS readback. Verified mounted SD and unchanged epoch required. Stores path, not bitmap; original is never modified.
- NETWORK > SCREENSAVER: selected custom path or explicit LAST SCREEN / BUILTIN options; PREVIEW. Selecting a new custom file in GALLERY replaces the previous selection. Choosing last/builtin clears the custom path; choose it again in GALLERY if needed.
- READER > SET > SAVER PREVIEW: current EPUB cover, independent of system selection. TXT/no usable cover keeps settings view and reports fallback.
- NVS multipanel/saver_v1: L (last, default), B (builtin), C plus absolute validated SD path. No migration of radio or reader settings.
- Bounded PSRAM decode before changing EPD; reuse gallery limits and image dimensions checks; scale proportionally to current viewport. No power-off, no RF changes. Preview exits on new touch/physical button action, USB input or 15 s timeout; automatic reader timer resets on exit. This timeout applies to preview only, not future real sleep.
- Existing transfers/setup/reboot block preview. During preview web servicing is briefly paused, max 15 s after frame rendering. Validate on hardware; no publishing stable.
- Pending: persistent resume state, early boot unlock, reliable EPD completion and real power-off. CPU switching still disabled by default.
