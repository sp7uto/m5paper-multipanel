# NETWORK power management / Zarzadzanie energia

Requirements recorded 2026-12-02. Design only; firmware implementation and hardware validation pending.

## PL
- NETWORK / SIEC: niezalezne przelaczniki Wi-Fi i Bluetooth, rzeczywisty stan radia, profil offline, tryb czytania ECO oraz USPij.
- Wylaczenie Wi-Fi zatrzymuje APRS-IS, zadania sieciowe i serwer WWW; bez utraty ustawien lub samoczynnego ponownego laczenia. BT OFF konczy skan i polaczenia, zwalnia stos i kontroler. Stany radia zachowac po restarcie i wybudzeniu.
- ECO: zachowac EPUB/TXT, dotyk, joystick, zakladki i automatyczne przewracanie stron. Zatrzymac niepotrzebne odswiezanie zegara i odpytywanie czujnikow; ograniczyc obciazenie CPU. Nie stosowac automatycznego glebokiego snu podczas aktywnego czytania bez wyraznej zgody.
- Uspienie kieszonkowe: zapis pozycji i ustawien, koniec transferow SD/USB/WWW lub odmowa uspienia, bezpieczne zamkniecie plikow, wygaszenie radia, brak wybudzenia dotykiem, bocznymi kierunkami lub timerem. Zachowac obraz e-ink. Wybudzenie dlugim nacisnieciem srodka manipulatora i powrot do poprzedniego widoku/strony; bez przypadkowego przewrocenia strony.
- Preferowac fabryczne wylaczenie zasilania przez API M5Unified na akumulatorze, po weryfikacji wersji biblioteki i obslugi RTC. Producent potwierdza wlaczenie srodkowym przyciskiem PWR (~2 s), brak mozliwosci wylaczenia przy zasilaniu USB oraz specyfikacje 10 uA przy aktywnym tylko RTC.
- W przypadku USB: jawny komunikat o ograniczeniu; ewentualny tryb blokady dotyku odroznic od rzeczywistego wylaczenia. Nie deklarowac 10 uA bez pomiaru.
- Zachowac istniejace funkcje manipulatora w stanie aktywnym (dlugie nacisniecie HOME); ewentualny skrot uspienia rozstrzygnac oddzielnie. Brak zmian sprzetowych.

## EN
Independent actual Wi-Fi and Bluetooth on/off controls in NETWORK, offline reading ECO profile, software pocket sleep with deliberate physical middle-button wake. Preserve credentials, radio preferences, reader position and bookmarks. Stop background network work when offline; never silently reconnect. Preserve touch/joystick/automatic pagination while actively reading; disable touch wake in pocket sleep. Save and close storage safely, refuse sleep during active transfers, restore previous view on wake. Use documented hardware power-off on battery after library verification; USB-powered shutdown is unavailable. Do not equate touch lock with true shutdown. Preserve existing HOME gesture while active unless separately approved.

Source: https://docs.m5stack.com/en/core/Paper_v1.1

## Verification
- Build and verify firmware fits flash partitions.
- Confirm true radio shutdown and no automatic restart of disabled radios.
- Offline EPUB/TXT and automatic pagination regression; bookmark and position persistence.
- Suspend/resume APRS, web setup, Wi-Fi and BT without credentials loss.
- Sleep refused during SD writes, failed position save or active transfer.
- On battery: verify screen touch, side directions and timers do not wake pocket sleep; middle button wakes and restores reading state.
- USB behavior is explicit; verify recovery after cable removal.
- Measure current during normal reading, ECO and pocket sleep; verify existing reader and network tests.
