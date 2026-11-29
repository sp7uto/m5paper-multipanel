# v0.1.6 — LAN SETUP

Open http://<device LAN IP>/ from your existing trusted network. Login admin and the existing eight-digit SETUP password shown by SYSTEM > SETUP. HTTP Digest authentication on LAN, per-session form nonce. Do not expose the HTTP service to the Internet or untrusted networks; no TLS. Wi-Fi password not prefilled. On LAN, language/APRS changes preserve Wi-Fi and do not reboot; changed APRS settings refresh the APRS-IS session and clear old station positions. Changes to Wi-Fi credentials still require restart. When offline, physical SETUP starts the existing temporary WPA2 AP for initial/recovery configuration. Closing the LAN info screen does not disable the web configurator. NVS layout preserved. Hardware tests pending.

PL: konfigurator w sieci lokalnej pod IP panela; admin i dotychczasowe 8 cyfr. Zmiana ustawien APRS bez restartu i bez rozlaczania Wi-Fi; przy zmianie ustawien APRS sesja APRS-IS jest odnawiana. AP awaryjny tylko offline. HTTP Digest nie szyfruje tresci; nie wystawiac do Internetu. Testy oczekuja.

v0.1.5 filter test: all station types at 15 km RX=7 POS=3 OK=3 FIL=0 (owner report). Previous mobile-only test RX=11 POS=4 OK=0 FIL=4. Confirms decoded positions are accepted with all-stations filter; actual tracker-specific display still unverified.
