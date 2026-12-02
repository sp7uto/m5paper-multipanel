# READER ECO 0.6.6-eco1 / Tryb oszczedny czytnika

Experimental branch; hardware validation pending.

## PL
NETWORK / SIEC > ECO. Wlaczenie profilu zapisuje atomowo nowa polityke w NVS multipanel/radio_v1 (wartosc 4), wylacza Wi-Fi i blokuje BT. Stare wartosci 0..3 pozostaja kompatybilne. Nieprawidlowe wartosci 5..255 oznaczaja oba radia wylaczone, ECO nieaktywny. Wylaczenie ECO pozostawia oba radia wylaczone. Reczne wlaczenie jednego radia anuluje ECO. Zadania APRS, WWW i SNTP korzystaja z poprzedniego mechanizmu RF OFF.

Podczas czytania, po potwierdzeniu faktycznego wylaczenia Wi-Fi i kontrolera BT, ECO wstrzymuje cykliczne odswiezanie zegara i odpytywanie czujnikow. Naglowek czytnika wskazuje READER ECO. Po opuszczeniu czytnika funkcje te wracaja, ale radia pozostaja wylaczone. Zachowane sa dotyk, joystick, pozycja czytania, zakladki, automatyka przewracania i opcjonalny licznik czasu. Zegar RTC nie jest wylaczany. Wylaczenie licznika automatyki w ustawieniach czytnika dodatkowo ogranicza odswiezanie EPD.

W tym etapie nie zmieniamy zegara CPU, zarzadzania zasilaniem SD, czestotliwosci petli UI ani nie uruchamiamy Light Sleep; to oddzielne zmiany wymagajace pomiaru poboru i sprawdzenia opoznien dotyku/manipulatora oraz automatyki. Algorytm Pocket Unlock jest oddzielnie testowalny, ale nie jest jeszcze polaczony z fizycznym wylaczeniem zasilania.

## EN
NETWORK > ECO persists the economy policy using radio_v1 value 4 and disables Wi-Fi and Bluetooth. Values 0..3 remain compatible, invalid values fail closed for both radios. Disabling ECO never re-enables radios. Manually enabling either radio cancels ECO. While reading, once Wi-Fi and the Bluetooth controller are confirmed off, periodic clock refresh and sensor polling are suppressed. READER ECO appears in the non-fullscreen header. Touch, physical controls, reading position, bookmarks, automatic page turns and its optional countdown stay functional. Leaving the reader restores local clock and sensor activity but not the radios. RTC stays active.

CPU frequency changes, SD power management, UI polling changes, Light Sleep and real Pocket Sleep remain separate validation stages. No measured current or battery-life claim.

## Acceptance
- Host tests: all legacy radio values, ECO transition, corrupt values, hardware-off gating.
- CI firmware compilation and partition size check, existing EPUB/reader/sensor tests.
- Physical: toggle ECO, reboot, open EPUB/TXT, test portrait/landscape/fullscreen, touch and joystick, auto page turns, countdown, bookmarks, saved position.
- Confirm RF off and absent background Wi-Fi traffic; both stay off when leaving ECO.
- Confirm clock redraw and sensor polling are suppressed while reading and restored upon exit.
- Compare measured current and page-turn responsiveness with ECO off/on under otherwise identical conditions.
