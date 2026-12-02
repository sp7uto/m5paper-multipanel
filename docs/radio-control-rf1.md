# Radio Control 0.6.6-rf1 / Sterowanie radiem

Development branch only. No hardware verification or confirmed CI build yet.

## PL
NETWORK / SIEC zawiera niezalezne przelaczniki Wi-Fi oraz BT. Stan zapisywany w NVS multipanel/radio_v1 (bit 0 Wi-Fi, bit 1 BT). Migracja: brak klucza oznacza dotychczasowe Wi-Fi wlaczone, BT zablokowany; nieprawidlowy odczyt lub niedostepne NVS ma skutkowac wylaczeniem obu radii. Zapis i odczyt kontrolny przed zmiana; nie kasujemy danych Wi-Fi, SD ani ustawien czytnika.

Wi-Fi OFF: zatrzymanie serwera WWW, blokada ponownego laczenia, WIFI_OFF, pauza APRS-IS i historii, wygaszenie SNTP przez zadanie historii. SETUP nie uruchamia AP gdy Wi-Fi wylaczone; powrot do NETWORK. Wi-Fi ON: laczenie z dotychczasowa siecia, wznowienie uslug. Blad zastosowania trybu sygnalizowany, ponowienie operacji dostepne.

BT OFF: blokada nowych skanow i polecenie zatrzymania aktywnego skanu, asynchroniczne zamkniecie stosu i kontrolera. BT ON: zezwolenie na uruchomienie na zadanie (nie stale nadawanie); skan BLE/Classic uruchamia radio, jego koniec je wygasza. Stan fizycznego kontrolera prezentowany niezaleznie od zezwolenia. W razie nieudanej deinitializacji BT wymagany restart. Obecna wersja nie ma polaczen SPP/GATT; pozniejsze moduly musza respektowac wspolna polityke.

## EN
Independent persistent radio controls, verified NVS write before apply. Wi-Fi OFF disables reconnect, stops web server, pauses APRS stream/history and SNTP; setup cannot silently enable an AP. BT OFF disallows scans and requests cancellation; BT ON authorizes on-demand use, not continuous controller activation. No credentials erased. Actual controller state is separate from permission.

## Acceptance / Odbior
- [ ] CI build and partition fit; artifacts labelled 0.6.6-rf1, not 0.6.5.
- [ ] All four settings combinations; Wi-Fi off with BLE/Classic scan allowed and Wi-Fi on with BT disabled.
- [ ] Reboot retains each combination; upgrade without radio_v1 retains Wi-Fi, BT disabled.
- [ ] Verify Wi-Fi truly stopped, no reconnect, no AP on SETUP, no new APRS network requests.
- [ ] Re-enable Wi-Fi using existing credentials; authenticated LAN setup and APRS recover.
- [ ] Disable BT during scan; verify controller idle and new scans blocked.
- [ ] Measure battery current in all combinations, including both radios disabled.
- [ ] Reader EPUB/TXT, bookmarks, auto pagination, sensor and SD regressions.
- [ ] Test NVS and driver failures; no silent state mismatch or credential loss.
- [ ] Confirm Wi-Fi off/on during APRS TLS request; outstanding request may unwind asynchronously.
- [ ] Check both landscape rotations and both UI languages.

Pocket Sleep, ECO CPU optimizations and POWER diagnostics remain separate future stages.
