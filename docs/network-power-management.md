# NETWORK power management / Zarzadzanie energia

Requirements recorded 2026-12-02. Design only; firmware implementation and hardware validation pending.

## PL
- NETWORK / SIEC: niezalezne przelaczniki Wi-Fi i Bluetooth, rzeczywisty stan radia, profil offline, tryb czytania ECO oraz USPij.
- Wylaczenie Wi-Fi zatrzymuje APRS-IS, zadania sieciowe i serwer WWW; bez utraty ustawien lub samoczynnego ponownego laczenia. BT OFF konczy skan i polaczenia, zwalnia stos i kontroler. Stany radia zachowac po restarcie i wybudzeniu.
- ECO: zachowac EPUB/TXT, dotyk, joystick, zakladki i automatyczne przewracanie stron. Zatrzymac niepotrzebne odswiezanie zegara i odpytywanie czujnikow; ograniczyc obciazenie CPU. Nie stosowac automatycznego glebokiego snu podczas aktywnego czytania bez wyraznej zgody.
- Uspienie kieszonkowe: zapis pozycji i ustawien, koniec transferow SD/USB/WWW lub odmowa uspienia, bezpieczne zamkniecie plikow, wygaszenie radia i faktyczne wylaczenie zasilania na akumulatorze. Zachowac obraz e-ink. Przed wylaczeniem trwale zapisac znacznik blokady i poprzedni widok; nie kasowac go przed poprawna autoryzacja. Dotyk, kierunki manipulatora i timery nie odblokowuja urzadzenia.
- Uzytkownik zatwierdzil 2026-12-02 nowa sekwencje tylko srodkowym przyciskiem: fabryczne wlaczenie (~2 s), zwolnienie, krotkie nacisniecie i zwolnienie, ponowne nacisniecie przez co najmniej 3 s, zwolnienie przed przywroceniem UI. Zastepuje poprzednia propozycje PRAWO -> LEWO -> SRODEK. Sprzet moze wlaczyc sie przypadkowo; nie wolno wtedy uruchamiac Wi-Fi, BT, dotyku ani odswiezania EPD przed poprawna sekwencja. Bledna sekwencja lub timeout oznacza powrot do wylaczenia, po uwzglednieniu ryzyka stale wcisnietego PWR. Producent podaje 10 uA w stanie RTC-only, nie jako wynik pomiaru naszego firmware.
- W przypadku USB: jawny komunikat o ograniczeniu; ewentualny tryb blokady dotyku odroznic od rzeczywistego wylaczenia. Nie deklarowac 10 uA bez pomiaru.
- Zachowac istniejace funkcje manipulatora w stanie aktywnym (dlugie nacisniecie HOME); ewentualny skrot uspienia rozstrzygnac oddzielnie. Brak zmian sprzetowych.

## EN
Independent actual Wi-Fi and Bluetooth on/off controls in NETWORK, offline reading ECO profile, software pocket sleep with real battery power-off and a persistent boot lock. User-approved sequence (2026-12-02): factory center-button power-on (~2 s), release, short press and release, hold center for at least 3 s, release before restoring UI. This supersedes right-left-center. Accidental physical power-on remains possible; do not activate radios, touch or refresh EPD before validation. Incorrect or timed-out input returns to power-off subject to safe held-button handling. Preserve credentials, radio preferences, reader position and bookmarks. Stop background network work when offline; never silently reconnect. Preserve touch/joystick/automatic pagination while actively reading. Save and close storage safely, refuse sleep during active transfers, restore previous view on successful unlock. USB-powered full shutdown is unavailable. Do not equate touch lock with true shutdown. Preserve existing HOME gesture while active unless separately approved.

Source: https://docs.m5stack.com/en/core/Paper_v1.1

## Wake implementation constraints
GPIO 38 is the center input; verify polarity and physical power-latch behavior on M5Paper v1.1. Use early boot gate before enabling normal M5Unified services, radio, touch or drawing; verify that required power-hold and NVS initialization work safely. Proposed timeout 10 s and short press duration 80-600 ms (implementation defaults, not separately approved); debounce and require distinct releases. Never treat a button held from initial power-on as confirmation. Preserve the lock on reset and failed unlock; do not enter a reboot/power cycling loop if the button remains pressed. Verify whether safe shutdown is possible while PWR is asserted; if not, use a low-activity wait-for-release state. Full USB-powered shutdown is unavailable; explicitly distinguish a USB lock fallback. Do not claim immunity to accidental sequences or measured current without hardware tests. Light sleep is not the selected default.

## Verification
- Build and verify firmware fits flash partitions.
- Confirm true radio shutdown and no automatic restart of disabled radios.
- Offline EPUB/TXT and automatic pagination regression; bookmark and position persistence.
- Suspend/resume APRS, web setup, Wi-Fi and BT without credentials loss.
- Sleep refused during SD writes, failed position save or active transfer.
- On battery: verify touch, timer, direction and individual press rejection; factory power-on alone must not unlock. Test approved center-only sequence, missing release, long continuous pressure, bounce, timeouts, resets, repeated accidental boot and USB insertion. Confirm radios remain off until successful unlock and no phantom page turn occurs.
- USB behavior is explicit; verify recovery after cable removal.
- Measure current during normal reading, ECO and pocket sleep; verify existing reader and network tests.
