# NETWORK power management / Zarzadzanie energia

Requirements recorded 2026-12-02. Design only; firmware implementation and hardware validation pending.

## PL
- NETWORK / SIEC: niezalezne przelaczniki Wi-Fi i Bluetooth, rzeczywisty stan radia, profil offline, tryb czytania ECO oraz USPij.
- Wylaczenie Wi-Fi zatrzymuje APRS-IS, zadania sieciowe i serwer WWW; bez utraty ustawien lub samoczynnego ponownego laczenia. BT OFF konczy skan i polaczenia, zwalnia stos i kontroler. Stany radia zachowac po restarcie i wybudzeniu.
- ECO: zachowac EPUB/TXT, dotyk, joystick, zakladki i automatyczne przewracanie stron. Zatrzymac niepotrzebne odswiezanie zegara i odpytywanie czujnikow; ograniczyc obciazenie CPU. Nie stosowac automatycznego glebokiego snu podczas aktywnego czytania bez wyraznej zgody.
- Uspienie kieszonkowe: zapis pozycji i ustawien, koniec transferow SD/USB/WWW lub odmowa uspienia, bezpieczne zamkniecie plikow, wygaszenie radia, brak wybudzenia dotykiem, bocznymi kierunkami lub timerem. Zachowac obraz e-ink. Wybudzenie przez sekwencje PRAWO -> LEWO -> SRODEK przytrzymany przez co najmniej 3000 ms, interpretacja wymagania uzytkownika; powrot do poprzedniego widoku/strony bez przypadkowego przewrocenia strony. Nieprawidlowa sekwencja, zwolnienie srodka przed 3000 ms lub przekroczenie limitu czasu resetuja stan blokady.
- Dla sekwencji preferowac ESP32 light sleep z wybudzaniem GPIO 37 (prawo), 39 (lewo), 38 (srodek), po weryfikacji stanow aktywnych, zasilania i peryferiow. Wybudzenie procesora nie oznacza odblokowania UI; dotyk i radia pozostaja nieaktywne do zatwierdzenia sekwencji. Fabryczne pelne wylaczenie zasilania moze byc osobna opcja, ale nie obsluguje takiej sekwencji przed wlaczeniem ESP32. Producent potwierdza wlaczenie srodkowym przyciskiem PWR (~2 s), brak mozliwosci wylaczenia przy zasilaniu USB oraz specyfikacje 10 uA przy aktywnym tylko RTC.
- W przypadku USB: jawny komunikat o ograniczeniu; ewentualny tryb blokady dotyku odroznic od rzeczywistego wylaczenia. Nie deklarowac 10 uA bez pomiaru.
- Zachowac istniejace funkcje manipulatora w stanie aktywnym (dlugie nacisniecie HOME); ewentualny skrot uspienia rozstrzygnac oddzielnie. Brak zmian sprzetowych.

## EN
Independent actual Wi-Fi and Bluetooth on/off controls in NETWORK, offline reading ECO profile, software pocket sleep with deliberate physical wake sequence RIGHT -> LEFT -> CENTER held for 3000 ms. Preserve credentials, radio preferences, reader position and bookmarks. Stop background network work when offline; never silently reconnect. Preserve touch/joystick/automatic pagination while actively reading; disable touch wake in pocket sleep. Save and close storage safely, refuse sleep during active transfers, restore previous view on wake. Use GPIO light sleep for sequence-gated pocket lock; hardware power-off is a distinct optional mode and cannot enforce the sequence before power-on. USB-powered full shutdown is unavailable. Do not equate touch lock with true shutdown. Preserve existing HOME gesture while active unless separately approved.

Source: https://docs.m5stack.com/en/core/Paper_v1.1

## Wake implementation constraints
GPIO mapping: right 37, left 39, center 38 (M5Paper v1.1). For initial implementation use light sleep GPIO wake, with no touch wake source; restart sleep after rejected input and wait for button release to prevent repeated wake. Proposed inter-step timeout 5 s; not yet approved or tested. Measure board-level current; RTC-only 10 uA specification does not apply to sequence-capable light sleep. Deep sleep / ULP alternative requires separate electrical and firmware validation.

ESP-IDF reference: https://docs.espressif.com/projects/esp-idf/en/release-v4.4/esp32/api-reference/system/sleep_modes.html

## Verification
- Build and verify firmware fits flash partitions.
- Confirm true radio shutdown and no automatic restart of disabled radios.
- Offline EPUB/TXT and automatic pagination regression; bookmark and position persistence.
- Suspend/resume APRS, web setup, Wi-Fi and BT without credentials loss.
- Sleep refused during SD writes, failed position save or active transfer.
- On battery: verify screen touch, timers and individual button presses do not unlock pocket sleep; only right, left, center held for 3 seconds restores reading state. Verify incomplete, incorrect and timed-out sequences, held buttons and bounce.
- USB behavior is explicit; verify recovery after cable removal.
- Measure current during normal reading, ECO and pocket sleep; verify existing reader and network tests.
