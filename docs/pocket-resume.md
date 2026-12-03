# Pocket Resume / Wznowienie pracy – 0.6.6-pocket1

## PL
Etap testowy. Nie uzbraja blokady startowej, nie wylacza zasilania ani radii. Nie zmienia stabilnego firmware lub WebFlashera.
Rekord testowy mp_pocket_test/resume (286 bajtow) zawiera wersje MPR1, widok HOME/NETWORK/READER, orientacje i pelny ekran czytnika, dokladna sciezke, identyfikator SHA-256 z istniejacego czytnika i pozycje bajtowa tekstu, CRC32. Walidacja dlugosci, wersji, flag, sciezki, integralnosci i zgodnosci z ksiazka. Zapis NVS z odczytem kontrolnym. Rekord nie jest automatycznie odczytywany przy starcie.

Polecenia USB (115200):
- MP POCKET SAVE: zachowaj aktualny stan, tylko HOME/NETWORK/READER, po zapisaniu oczekujacych ustawien czytnika. Odrzuc transfer, SETUP, restart, podglad, niedostepna karte/ksiazke.
- MP POCKET CHECK: odczyt i walidacja rekordu, bez zmiany ekranu.
- MP POCKET RESTORE: jawne wznowienie z rekordu, bez restartu lub wylaczenia. Dla ksiazki ponowny odczyt i zgodnosc identyfikatora oraz granicy UTF-8. Brak lub zmiana ksiazki oznacza bezpieczny powrot do HOME albo pozostawienie aktualnego widoku, zależnie od etapu bledu. Nie wpisuj obcej pozycji do NVS.
Przywrocenie orientacji i pelnego ekranu dotyczy sesji, nie nadpisuje preferencji orientacji. Odtwarzana pozycja nie jest od razu zapisywana jako nowa zakladka. NETWORK wraca do glownego ekranu modulu, READER do tekstu (nie do wyszukiwania lub ustawien). Inne moduly nie sa jeszcze obslugiwane.
Wynik: MP_POCKET_END=OK/ERROR, MP_POCKET_POWER_OFF=0. Zapis/odczyt rekordu nie jest dowodem dzialania prawdziwego uspienia.

## EN
Explicit USB-only checkpoint save/check/restore. Versioned fixed 286-byte record with CRC32, exact path, reader SHA-256 identity, byte offset, orientation/fullscreen and HOME/NETWORK/READER view. Verified NVS readback in isolated mp_pocket_test namespace. No automatic boot behavior, physical power-off, radio policy change, or pocket lock activation. Missing/changed book must not receive stale offset. Restore ordinary reader view, not transient menus; other modules not supported. Orientation and position restoration are session-only until normal user actions persist new settings/position.

## Host tests
Roundtrip home/network/reader, corruption at every byte, invalid path, max path, bad view, invalid offset/boundary, mismatched book and noncanonical record.

## Physical test plan
1. Open a known EPUB, choose an offset, record SAVE/CHECK and expected reader page.
2. Restart normally, verify no automatic restoration, execute CHECK then RESTORE. Confirm correct page, orientation and fullscreen.
3. Rename or replace book and attempt RESTORE. Confirm safe failure, no stale position write.
4. Repeat with TXT, both orientations and radio combinations. Check USB transfer conflicts and no regression of bookmarks/automatic pagination.
5. Actual Pocket Sleep remains a separate hardware-gated stage: validate M5Paper power hold and release, USB behavior, EPD busy completion, early boot button gate before normal peripheral initialization, and recovery from stuck button. A verified checkpoint alone cannot authorize power-off.

## 0.6.6-pocket2 – integrated rehearsal / proba zintegrowana

PL: NETWORK > WYGASZACZ > TEST SNU oraz READER > SET > TEST SNU (takze USB MP POCKET REHEARSE). Oba radia musza byc wylaczone w polityce oraz sterownikach; brak zmiany ustawien RF. Weryfikacja rekordu NVS, jednorazowe wyswietlenie okładki/wlasnego obrazu lub pozostawienie ekranu, kontrola displayBusy() z limitem 10 s. Dopiero po gotowosci EPD rozpoczyna sie symulowane wlaczenie: zwolnienie, przytrzymanie srodka 2 s, zwolnienie, krotkie nacisniecie 80–600 ms i zwolnienie, ponowne przytrzymanie >=3 s i zwolnienie. Dotyk i boczne przyciski nie steruja UI w probie; kontroler dotyku nadal jest zasilany. W razie bledu, timeout 25 s lub USB cancel, powrot do normalnej pracy; to celowe zabezpieczenie trybu probnego, nie docelowe zachowanie prawdziwego snu. Odrzucony test nie wylacza i nie restartuje sprzetu. Poprawna sekwencja przywraca rekord, z kontrola tozsamosci ksiazki. Nie ma blokady startowej ani trwałego znacznika uspienia. Nie mierzyc autonomii w tym trybie.

EN: Integrated rehearsal only, requires both radios disabled and controllers idle. Verified checkpoint, context saver, bounded EPD busy polling, simulated 2-second power-on followed by approved release/short press/release/3-second hold/release. Normal UI ignores touch and side inputs during rehearsal; touch hardware remains powered. Trial cancels safely on error, USB input or timeout and never cuts power or arms boot lock. Actual boot gate and power-off remain unimplemented.

### Hardware gate
Reviewed M5Unified 0.2.2 Power_Class.cpp: powerOff() calls Display.sleep(), waitDisplay(), lowers power_hold and may enter deep sleep if power remains. M5Paper uses ADC battery monitoring and isCharging() may return charge_unknown; cannot treat this as proof of absence of USB. No call to powerOff(), GPIO power-hold manipulation or ESP sleep is enabled by pocket2. Need verify real USB/power detection, button polarity and latch under continuous pressure, EPD completion and early initialization ordering on the specific unit before adding a physical power-off adapter. Do not equate displayBusy()==false with verified electrical shutdown.
Source: https://github.com/m5stack/M5Unified/blob/0.2.2/src/utility/Power_Class.cpp
