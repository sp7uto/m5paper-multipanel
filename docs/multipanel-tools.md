# MultiPanel Tools — integration plan / plan integracji

Status: proposed contract; no firmware or existing installer migration yet.

## PL
Trzy niezależne repozytoria: Pocket Terminal (LilyGO T-Display S3), M5Paper MultiPanel (v1.1) i planowane MultiPanel Tools (wspólny konfigurator i programator). Każde zachowuje własne wydania, historię i Wiki PL/EN. Narzędzia nie przechowują kodu firmware. Obecne adresy działających instalatorów pozostają bez zmian do potwierdzenia migracji.

Konfigurator: wspólny, wersjonowany JSON z identyfikatorem urządzenia, wersją schematu, modułami i ustawieniami specyficznymi dla platformy. Import starej konfiguracji, podgląd zmian, walidacja, eksport lokalny bez przesyłania sekretów. Adaptery do istniejących formatów urządzeń; import JSON do firmware wymaga oddzielnej implementacji i testów. Nie zmieniać istniejących kluczy NVS bez migracji.

Programator: rozróżnia ESP32-S3 (LilyGO) i ESP32 (M5Paper); sam typ układu nie identyfikuje płytki. Wymaga wyboru dokładnego modelu, wersji i trybu instalacji. CI wiąże obraz z konkretnym commitem, sprawdza rzeczywistą tablicę partycji, dostępność plików i SHA-256. Pełne flashowanie wymaga potwierdzenia kopii flash i konfiguracji; aktualizacja zachowująca ustawienia dopiero po potwierdzeniu kompatybilności układu partycji i NVS. Brak poprawnego artefaktu lub niezgodność blokuje instalację. Status kompilacji i testów fizycznych podawany osobno.

Rozwój modułów równoległy: SYSTEM, HOME, METEO, NETWORK, APRS, HA, RADIO, MQTT; SENSOR i POWER zależnie od możliwości platformy. Wspólna macierz funkcji i wersje schematu, niezależne wydania firmware. Wiki i Pages w PL/EN w każdym projekcie.

## EN
Three independent repositories: Pocket Terminal (LilyGO T-Display S3), M5Paper MultiPanel (v1.1), and planned MultiPanel Tools (shared configuration generator and USB installer). Each keeps its own releases, history and bilingual Wiki. Tools do not contain firmware source. Existing installer URLs remain unchanged until migration is validated.

Use versioned JSON with a device identifier, schema version, modules and platform-specific settings. Import legacy configurations, preview changes, validate and export locally without uploading secrets. Device-specific adapters are required; JSON import into firmware is not implemented by this plan. Preserve NVS keys or provide tested migration.

Installer: distinguish ESP32-S3 and ESP32, require exact board selection, version and installation mode. A chip family alone does not identify a board. CI pins source commits and verifies actual partition tables, file availability and SHA-256. Full installation requires backup confirmation; settings-preserving updates require validated NVS and partition compatibility. Block invalid or unavailable builds. Report build and hardware validation separately.

Develop common modules in parallel, with a feature matrix and shared schema versions but independent firmware releases. SENSOR and POWER are device-specific. All repositories maintain Polish and English Wiki and Pages.

## Related projects
- [Pocket Terminal](https://github.com/sp7uto/pocket-terminal-LILYGO-T-Display-S3)
- [M5Paper MultiPanel](https://github.com/sp7uto/m5paper-multipanel)
- [LoRa APRS Tools — architectural reference](https://github.com/sp7uto/LoRa_APRS_Tools)

