# MultiPanel STORAGE roadmap / Plan modulu STORAGE

Owner confirmed an 8 GB microSD card installed in M5Paper v1.1. This is a proposed staged roadmap, not a hardware acceptance result.

## Stage 1 — v0.1.9 candidate, after v0.1.8 acceptance
- Verify board-specific SD wiring and initialization against official M5Paper v1.1 documentation and M5Unified compatibility.
- Detect/mount existing card without formatting, repartitioning, repair or deletion. Inspect filesystem, total/used/free capacity and mount status. First test is read-only at the application level; no creation of files or directories. Card filesystem and condition are not yet known.
- SYSTEM/STORAGE and authenticated LAN diagnostics: card presence/mount status, capacity, free space, errors. Failure or missing card must not block other modules.

## Stage 2 — controlled writes, only after stage 1 passes
- Create a dedicated `/multipanel/` directory only after checking for conflicts. Never overwrite existing unrelated content. Keep NVS as authoritative configuration store; no plaintext Wi-Fi passwords or secrets on SD.
- Central serialized filesystem access, bounded storage usage and error handling. Temporary files, flush/close, validated snapshots and recoverable previous versions. No claim of power-loss atomicity on FAT. Test remove/reinsert and sudden restart safely; no automatic format.
- APRS persistent cache: latest known station positions with original observation timestamps, source and validity; restore only after reliable UTC time, reject expired/unknown timestamps, retain 30-minute freshness policy. Older positions may be shown as explicitly historical only in a future separate history view. Rate-limit writes. No simulated station data.

## Stage 3 — shared module archives
- APRS tracks/messages, METEO time series, NETWORK reachability and latency, SENSOR logs, RADIO logs, HA events, SYSTEM diagnostic logs and non-secret configuration backups.
- Per-module retention/size limits; rotation only of explicitly owned archive files, no deletion of foreign files. Authenticated LAN browsing/export restricted to application-owned paths, no arbitrary filesystem access.
- Device must continue working without SD or with unavailable/full card. Test rollback, orientation, Wi-Fi and APRS regression at each stage.

## PL
Karta 8 GB staje sie wspolnym magazynem modulow. Najpierw wykrywanie i odczyt pojemnosci bez zapisu; potem kontrolowany zapis do `/multipanel/`, trwala pamiec APRS z prawdziwym wiekiem danych i archiwa pozostalych modulow. Nie formatowac, nie usuwac cudzych plikow, nie zapisywac hasel Wi-Fi na karcie. Brak karty nie moze blokowac urzadzenia. Implementacja po sprawdzeniu v0.1.8.
