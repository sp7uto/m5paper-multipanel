# Pocket Sleep screensaver / Wygaszacz ekranu

Design proposal, not enabled in firmware. Requires user acceptance and physical power-off validation.

## PL
- NETWORK / SIEC > POCKET SLEEP > WYGASZACZ: ostatni ekran (domyslnie), okladka aktualnej ksiazki (pozniejszy etap), wlasny obraz, prosty ekran uspienia wbudowany w firmware.
- Wybor wlasnego obrazu z istniejacej galerii lub pliku na microSD. Preferowany PNG 960x540 lub 540x960, skala szarosci; bez deformacji, z zachowaniem orientacji. Wykorzystac istniejacy sprawdzany dekoder galerii, obowiazujace limity rozmiaru i walidacje, bez nowej biblioteki. Inne istniejace formaty galerii (baseline JPG, BMP, QOI) dopiero po testach.
- Przed uspieniem zapisac pozycje i ustawienia, sprawdzic brak aktywnych transferow, przygotowac caly obraz w buforze, zamknac plik. Jesli brak pliku, karta niedostepna, brak pamieci lub blad dekodowania, zachowac poprzedni ekran i kontynuowac bezpieczne uspienie; nie restartowac i nie wymagac sieci.
- Jednorazowe wyswietlenie, potwierdzenie zakonczenia odswiezania EPD przed odcieciem zasilania; brak timerow, animacji i okresowych odswiezen. Jesli zapis danych lub stan EPD jest niepewny, nie wylaczac zasilania.
- Zachowac obraz przez okres blokady, rowniez przy przypadkowym wlaczeniu. Dopiero poprawna sekwencja srodkowego przycisku przywraca ostatni modul/strone. Nie uruchamiac radia ani dotyku przed odblokowaniem.
- Zapis preferencji osobnym kluczem NVS, bez zmian danych ksiazek i radio_v1. Wbudowany prosty ekran nie zalezy od SD. Funkcja opcjonalna; ostatni ekran pozwala uniknac dodatkowego odswiezenia.
- Brak zmian WebFlasher, stabilnego firmware lub ustawien zasilania w tym etapie.

## EN
Optional static pocket-sleep image: retain last screen (default), built-in sleep screen, user-selected SD gallery image, book cover in a later stage. Prefer native-resolution grayscale PNG (960x540 or 540x960); preserve aspect ratio and orientation. Reuse bounded validated gallery decoder, no new library. Persist selection separately. Save reader state and close files before power-off. Prepare image in memory before changing display; missing/invalid image or allocation failure falls back to retaining current screen. Wait for actual EPD refresh completion; if data save or display completion is uncertain, refuse power-off. No animations, timers or refreshes during sleep. Keep the image through accidental boot and restore previous view only after accepted center-button sequence. No radio or touch before unlock. Last-screen mode avoids one extra refresh.

## Acceptance
- Valid image, missing file, unmounted SD, corrupt file, insufficient memory, both rotations and orientations.
- Preserve reader state and prevent power-off during writes.
- Complete EPD update before power cut; verify unchanged image while powered off and during rejected unlock.
- Confirm return to same page, no phantom input, no unexpected RF activation.
- Measure incremental energy cost of one refresh and confirm no periodic wake.
