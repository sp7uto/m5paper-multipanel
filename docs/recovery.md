# RECOVERY / Tryb awaryjny – 0.6.6-recovery1

## PL
Tryb awaryjny uruchamiany tylko celowo. Na starcie trzymaj boczny klawisz A (M5Unified BtnA, GPIO37 wedlug kodu biblioteki M5Paper) jeszcze przez co najmniej 1.2 s po inicjalizacji M5.begin. Nie uzywaj srodkowego przycisku jako gestu recovery. Normalny start bez wcisnietego A nie ma dodatkowego oczekiwania. Fizyczny kierunek zalezy od orientacji obudowy; potwierdzic na sprzecie. Tryb nie aktywuje prawdziwego Pocket Sleep.
- Po M5.begin, przed storageInit, odczytem ustawien aplikacji, uruchomieniem Wi-Fi, rejestracja tras WWW i tworzeniem zadan APRS, wybierana jest osobna sciezka. Stos Wi-Fi w trybie OFF, BT nieuruchamiany; sprawdzany stan sterownikow i raportowany ewentualny blad. Nie zmieniamy zapisanej polityki RF.
- Bez automatycznego montowania SD przez aplikacje, bez jej testow zapisu, bez dostepu do plikow. Bez ladowania konfiguracji aplikacji, bez kasowania danych i bez zapisywania NVS. Inicjalizacja M5Unified/Arduino odbywa sie normalnie i nie jest objeta ta gwarancja.
- Wlasny ekran PL/EN, brak odswiezania okresowego. Wlasna petla obslugi; ignoruje dotyk, normalne menu, komendy plikowe i uslugi sieciowe.
- Wyjscie: zwolnij A, zwolnij C, przytrzymaj C co najmniej 2 s, zwolnij. Alternatywnie USB 115200, polecenie MP RECOVERY RESTART. Restart normalny bez przytrzymania A; nie zmienia ustawien i nie przywraca ustawien fabrycznych.
- MP RECOVERY INFO: stan RF (z API), SD mounted, przyczyna resetu, wolny heap/PSRAM. Brak danych uwierzytelniajacych. Inne polecenia odrzucane.
- Nie wykrywamy automatycznie petli restartow, nie zapisujemy licznikow awarii i nie ustawiamy trwalego znacznika recovery. Nie zastępuje bootloadera ani flashowania. Nie pomoze przy awarii przed lub podczas M5.begin.

## EN
Intentional recovery boot: hold M5Unified side key A (GPIO37 on M5Paper per library) through initialization and for at least 1.2 s afterward. No extra wait in normal boot when A is not pressed. Isolated path after M5.begin, before app preferences, SD mount, radio services, HTTP and APRS workers. RF off status checked; no application settings writes, SD access or destructive commands. Library/Arduino initialization still runs. Exit via release A/C, hold C 2 s and release, or USB MP RECOVERY RESTART. USB MP RECOVERY INFO is read-only. No persistent recovery flag, automatic boot-loop detector or power-off integration. Not a substitute for the ROM bootloader or reflashing.

## Acceptance
Host tests: initial no key, deliberate hold, early release, rollover, stuck exit key, premature release, valid exit.
Hardware: verify physical A/C directions and timing in both orientations; normal boot, held-A boot, RF off, unmounted SD, read-only USB info, refused mutating commands, deliberate exit, unchanged NVS settings and SD contents, recovery with missing card. If firmware fails before M5.begin completes, use documented reflashing procedure.
Stable firmware 0.6.5 and WebFlasher unchanged.
