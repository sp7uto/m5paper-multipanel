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

## ECO2 – CPU and background work / CPU i zadania tla

PL: 0.6.6-eco2 zapisuje normalne taktowanie po M5.begin. Po 2 s bezczynnosci gotowego czytnika z aktywnym ECO i faktycznie wylaczonymi radiami, poza ustawieniami/nawigacja, obniza CPU do 80 MHz. Normalny zegar przywracany przed obsluga wejscia, renderowaniem, zapisem pozycji i ustawien, automatycznym przewracaniem, USB i zmiana polityki radiowej. Zachowano 30 ms odstep petli UI. Nie zmieniano zegara ponizej 80 MHz ani nie wlaczano light sleep. Przy bledzie zmiany zegara blokujemy kolejne obnizanie i zglaszamy blad przez Serial. W ECO w czytniku automatyczne odswiezanie cache APRS zostaje wstrzymane (reczne polecenie USB nadal dziala); wraca po wyjsciu z czytnika. Nie kasujemy cache ani nie zmieniamy sposobu zapisu ksiazek.

EN: eco2 reduces CPU to 80 MHz after two seconds of eligible reader idle; restores original boot frequency on activity, before rendering, storage, auto page turns, USB and radio policy changes. Preserves UI polling cadence. Pauses automatic APRS cache maintenance while reading in ECO. No light sleep, SD rail changes or claims of measured savings.

USB command: MP POWER INFO reports normal/current MHz, transition count, cumulative milliseconds at low clock, fault flag. Serial input restores normal clock before processing; reported actual MHz is therefore the active service frequency, not proof of idle clock. Counters are session-only. Hardware acceptance: compare current at same screen, RF off, ECO off/on; verify original clock restored, page rendering latency, SD/PSRAM, USB, auto pagination, sensor and network recovery; no spontaneous reboot. Test clock failure fallback. No stable release or WebFlasher changes.

## ECO3 – stability first / Stabilnosc przede wszystkim

PL: Kompilacja ECO2 (run 46995078589) i testy hosta zakonczone powodzeniem. Nie jest to dowod bezpiecznej zmiany zegara na fizycznym M5Paper. Zgodnie z wymaganiem uzytkownika, ECO3 domyslnie blokuje dynamiczna zmiane taktowania. Kod pozostaje do przyszlych testow, ale wymaga osobnego builda z MP_EXPERIMENTAL_ECO_CPU=1. Normalny build nie uruchamia tego mechanizmu. MP POWER INFO raportuje MP_CPU_EXPERIMENT_ENABLED=0. Bez testow sprzetowych nie aktywujemy Light Sleep, zmian zasilania SD/EPD ani automatycznego wylaczenia zasilania. Pocket Unlock jest nadal tylko testowanym algorytmem. Zachowujemy stabilne wydanie 0.6.5 i WebFlasher. Najpierw testy RF i ECO na normalnym zegarze, potem osobny eksperyment CPU z porownaniem poboru i regresja; publikacja po akceptacji.

EN: ECO2 CI passed, but hardware safety is not established. ECO3 keeps experimental CPU switching disabled by default (MP_EXPERIMENTAL_ECO_CPU=0); an explicit experimental build is needed to test it. No light sleep, SD/EPD rail switching or physical power-off integration enabled until hardware validation. Existing stable release and installer unchanged.
