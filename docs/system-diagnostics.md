# SYSTEM Diagnostics / Diagnostyka systemowa – 0.6.6-system1

## PL
SYSTEM > OGOLNE: firmware, przyczyna ostatniego resetu (ESP-IDF), czas pracy z esp_timer, ostatni znany stan i wolne miejsce SD. Istniejace SETUP i montowanie/odmontowanie SD pozostaja w tej zakladce.
SYSTEM > PAMIEC: wolny heap, minimum od startu, najwiekszy wolny blok wewnetrznego RAM, wolna/calkowita PSRAM i najwiekszy wolny blok PSRAM. Heap z API Arduino nie jest rownowazny pojedynczemu blokowi alokacji. Brak testow obciazeniowych.
SYSTEM > USLUGI: Wi-Fi i Bluetooth (stan sterownikow wobec polityki, kod bledu BT), SD (ostatnia weryfikacja), APRS-IS, APRS API (kod ostatniego wyniku), HTTP (uruchomienie serwera), ostatnia waznosc SHT30, bledy zapisu polityki RF i zegara CPU. Stan WAIT nie jest sam w sobie awaria. Utworzenie taska nie dowodzi jego dalszej zywotnosci; HTTP STARTED nie jest testem dostepnosci sieciowej.
USB 115200: MP SYSTEM INFO; raport MP_SYSTEM_BEGIN do MP_SYSTEM_END=OK. Bez hasel, SSID, adresow MAC, list urzadzen BT, tresci ksiazek, tokenow i danych pozycji APRS. Nie wykonuje dodatkowych odczytow SD, polaczen HTTP, skanow RF, pomiarow czujnikow ani zapisow NVS. Migawka jest pobierana na zadanie (normalne odswiezanie UI pozostaje), brak nowego taska.
RECOVERY zachowuje wlasna ograniczona liste polecen; MP RECOVERY INFO pozostaje osobne.
## EN
SYSTEM overview, memory and services tabs plus explicit USB MP SYSTEM INFO snapshot. Reset cause, monotonic uptime, free/minimum heap and largest internal/PSRAM blocks, SD cached state, radio policy versus driver state, APRS worker creation and last status, HTTP started and last SHT30 validity. No credentials, device lists, book content or station locations. Read-only snapshot, no new periodic job, active probes or storage writes. Existing setup/SD actions remain in overview. Recovery stays isolated.
## Validation
Host classifications: disabled/active mismatch, waiting on-demand BT, fault, SD verification and service states. Hardware: compare serial and UI snapshots, verify RF combinations and failure states, no credential leakage, memory diagnostics with reader/gallery loads, normal and recovery boot. Do not equate reported service status with measured availability or driver state with current consumption. Stable release and WebFlasher unchanged.
