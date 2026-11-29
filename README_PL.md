# M5Paper MultiPanel

[English](README.md) | [Wiki](https://github.com/sp7uto/m5paper-multipanel/wiki)

Modułowy panel e-ink dla M5Paper v1.1. Niezależny projekt towarzyszący LilyGO T-Display S3.

**Status:** pre-alpha, bez zweryfikowanego firmware. Najpierw kopia flash pod Windows, następnie testy sprzętu.

## Moduły

SYSTEM, HOME, METEO, NETWORK (IPv4, IPv6, DNS, ICMP z trzema próbami), APRS, SENSOR, Home Assistant, RADIO, POWER.

Dokumentacja PL/EN, Wiki, Pages, USB i docelowo OTA. Nie publikujemy kopii flash ani sekretów.


## Test 2026-11-29
Pierwsza wersja uruchomiona na fizycznym M5Paper v1.1 po wykonaniu dwóch zgodnych kopii fabrycznych i weryfikacji zapisu. Wersja graficzna v0.1.1: kompilacja i 7/7 testów pulpitu, dotyku i ekranu zakończone powodzeniem. [Raport](docs/test-v0.1.1.md). Nie jest to wydanie stabilne.

## v0.1.2 — ROTATION

Testy fizyczne M5Paper v1.1: 7/7 zaliczonych. Domyślna orientacja pozioma 180° względem v0.1.1; ROTATE przełącza oba położenia, NVS zapamiętuje wybór. Dotyk działa w obu orientacjach. [Raport testów](docs/test-v0.1.2.md). Automatyczny obrót i pozostałe planowane moduły nie zostały zweryfikowane.
