# v0.1.3 — Shared SETUP, joystick and APRS radar

Wi-Fi is configured once in SYSTEM > SETUP, using a physically initiated WPA2 setup access point with a generated password shown on the screen, no cloud upload, five-minute timeout and cancel. Join the displayed network and open http://192.168.4.1/. Save restarts the device. Wi-Fi and APRS/location settings are saved together in NVS; existing rotation key stays unchanged. Password is not prefilled. WPA personal networks only.

Manipulator: BtnA previous, BtnC next, BtnB short selects, long returns HOME (or cancels SETUP). Touch remains available. Both orientations need hardware tests. Focus redraws use the existing e-ink quality mode.

APRS receive-only: radar, trackers, station list and details; 15 km default, 30 min freshness, 5 min screen refresh. Unsupported packet formats are ignored. No packet transmission.

PL: Wi-Fi jest wspolne dla wszystkich modulow. SYSTEM > SETUP uruchamia zabezpieczony, tymczasowy AP; haslo na ekranie, 5 min limit. Manipulator: A poprzedni, C nastepny, B wybor, dlugi B powrot. Radar APRS tylko odbior. Testy sprzetowe oczekuja. v0.1.2 pozostaje zaakceptowana baza.
