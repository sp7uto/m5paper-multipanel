# Bluetooth Manager / Menedzer Bluetooth

Development preview 0.6.6-bt1, based on meteo-v0.6.0 (0.6.5).

## PL
Pulpit > SIEC (NETWORK) > BLUETOOTH. Przycisk Wi-Fi wraca do dotychczasowych informacji sieciowych. Jezyk dziedziczony z modulu NETWORK. Dotyk i joystick korzystaja z istniejacego mechanizmu nawigacji.

Pierwszy etap: pasywny skan BLE (5 s), wyszukiwanie Classic (4 jednostki inquiry po 1,28 s, dodatkowy czas na nazwy), lista maksymalnie 32 urzadzen, adres, nazwa (jesli dostepna), RSSI, stronicowanie, STOP i diagnostyka RAM. Bluetooth uruchamiany na zadanie, wygaszany po skanie lub opuszczeniu submenu. Wi-Fi pozostaje wlaczone. Nie paruje, nie zapisuje urzadzen, nie wysyla danych APRS. Brak automatycznego uruchomienia po restarcie.

Nastepne etapy: polaczenia Classic SPP i BLE GATT, znane urzadzenia, terminal SPP, transport KISS (osobny od radaru APRS-IS), MeshCore i czujniki BLE. Nie sa jeszcze zaimplementowane. Nie zakladamy zgodnosci KISS z BLE bez sprawdzenia protokolu trackera.

## EN
Dashboard > NETWORK > BLUETOOTH. Wi-Fi returns to the existing network details. Language inherits NETWORK settings; touch and joystick use existing navigation.

First stage: passive BLE scan (5 s), Classic discovery (4 inquiry units of 1.28 s plus possible name lookup), up to 32 entries with address, available name, RSSI and pagination; STOP and heap diagnostics. Bluetooth starts on demand and is shut down after scanning or leaving the submenu. Wi-Fi remains enabled. No pairing, persistence, APRS transmission or automatic startup.

Next: Classic SPP and BLE GATT connections, known devices, SPP terminal, KISS transport separate from APRS-IS radar, MeshCore and BLE sensors. Not implemented yet.

## Acceptance checklist / Testy odbiorcze
- [ ] PlatformIO build, flash/partition fit, no release publication.
- [ ] Boot, Wi-Fi, authenticated LAN setup, SD, reader EPUB, automatic page turns, APRS radar and sensor regressions.
- [ ] Both landscape orientations, touch and joystick; NETWORK language PL/EN.
- [ ] BLE and Classic scans with known devices, RSSI, pagination, empty list, limit.
- [ ] STOP, back to Wi-Fi, HOME, rotation, long joystick press while scanning.
- [ ] Repeat alternating scans 20 times; verify internal heap and no reboot.
- [ ] Wi-Fi and APRS-IS coexistence; examine serial MP_BT_SCAN_DONE and heap diagnostics.
- [ ] Low memory/error recovery; verify controller idle after teardown; restart required on teardown failure.
- [ ] Power consumption and no scanning on boot.

Physical validation pending. Keep 0.6.5 as rollback; do not erase NVS or SD. No changes to stable web installer.
