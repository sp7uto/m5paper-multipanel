# MultiPanel STORAGE roadmap / Plan modulu STORAGE

Owner confirmed an 8 GB microSD card installed in M5Paper v1.1. This is a proposed staged roadmap, not a hardware acceptance result.

## Stage 1 — v0.1.9 candidate, after v0.1.8 acceptance
- Verify board-specific SD wiring and initialization against official M5Paper v1.1 documentation and M5Unified compatibility.
- Detect/mount existing card without formatting, repartitioning, repair or deletion. Inspect filesystem, total/used/free capacity and mount status. Owner subsequently confirmed the 8 GB card is empty and authorized use. v0.1.9 extends the first test to a bounded write/readback in /multipanel/storage-test.txt, without formatting or overwriting existing files. Hardware acceptance passed (see docs/test-v0.1.9.md).
- SYSTEM/STORAGE and authenticated LAN diagnostics: card presence/mount status, capacity, free space, errors. Failure or missing card must not block other modules.

## Stage 2 — controlled writes, only after stage 1 passes
- Create a dedicated `/multipanel/` directory only after checking for conflicts. Never overwrite existing unrelated content. Keep NVS as authoritative configuration store; no plaintext Wi-Fi passwords or secrets on SD.
- Central serialized filesystem access, bounded storage usage and error handling. Temporary files, flush/close, validated snapshots and recoverable previous versions. No claim of power-loss atomicity on FAT. Test remove/reinsert and sudden restart safely; no automatic format.
- APRS persistent cache: latest known station positions with original observation timestamps, source and validity; restore only after reliable UTC time, reject expired/unknown timestamps, retain 30-minute freshness policy. Older positions may be shown as explicitly historical only in a future separate history view. Rate-limit writes. No simulated station data.

## Stage 3 — shared module archives
- APRS tracks/messages, METEO time series, NETWORK reachability and latency, SENSOR logs, RADIO logs, HA events, SYSTEM diagnostic logs and non-secret configuration backups.
- Per-module retention/size limits; rotation only of explicitly owned archive files, no deletion of foreign files. Authenticated LAN file manager as a separate SD-card administration section, with full-card scope explicitly requested by owner; confine all paths to the mounted SD filesystem, never expose internal flash/NVS or credentials.
- Device must continue working without SD or with unavailable/full card. Test rollback, orientation, Wi-Fi and APRS regression at each stage.

## PL
Karta 8 GB staje sie wspolnym magazynem modulow. Najpierw wykrywanie i odczyt pojemnosci bez zapisu; potem kontrolowany zapis do `/multipanel/`, trwala pamiec APRS z prawdziwym wiekiem danych i archiwa pozostalych modulow. Nie formatowac, nie usuwac cudzych plikow, nie zapisywac hasel Wi-Fi na karcie. Brak karty nie moze blokowac urzadzenia. Implementacja po sprawdzeniu v0.1.8.

## Stage 4 — SD card file manager in MultiPanel SETUP (owner-requested)
Target after v0.1.9 hardware acceptance and serialized storage access foundation. Keep existing /storage endpoint; add a clearly named SD card section in both PL/EN with card health, total/used/free capacity, and file/directory browser from card root.

- Browse directories, list filenames, types, sizes and modification dates where valid; bounded/paginated listing. Download via streamed response and upload via multipart streaming to a temporary file, no whole-file RAM buffering. Confirm verified size, flush and close before renaming. Refuse overwriting by default; explicit replacement confirmation and recoverable backup where feasible. Document FAT file-size limit and device/network performance limits.
- Create directories, rename, remove selected files, remove empty directories. Recursive erase is a separate confirmed operation, never automatic. Protect in-use module archives, prevent concurrent writes, path traversal, control characters, and HTML injection. No access outside SD root. Keep downloads and uploads local to authenticated LAN; no Internet exposure. Mutations require POST and validated CSRF nonce; authenticate upload callbacks before opening a file or accepting data.
- Separate maintenance actions: erase all SD files and format card. Distinguish deleting files from creating a filesystem. Format only after explicit confirmation of irreversible data loss, preferably physical confirmation on M5Paper with a short-lived authorization; never format on mount failure automatically. Verify supported board/library formatting API before implementing; preserve flash/NVS and Wi-Fi settings. Suspend module SD access, close all handles, perform maintenance, remount and verify; handle failures without automatic retries or deletion. Offer safe unmount before card removal.
- Build/test sequence: listing and download, then upload and individual file management, then separately verified destructive maintenance. Test on owner's empty card; do not implement destructive operations until read/write and display/SPI coexistence are hardware-confirmed. Keep APRS-IS working without card. No automatic filesystem repair or format.

PL: sekcja Karta SD w SETUP: katalogi, pobieranie i wysylanie plikow, tworzenie katalogow, zmiana nazw, usuwanie. Osobno konserwacja: wymazanie plikow, formatowanie po potwierdzeniu na urzadzeniu i bezpieczne odmontowanie. Operacje strumieniowe, uwierzytelnione, tylko na karcie SD. Zadnych automatycznych formatow. Najpierw test v0.1.9.

## Stage 5 — multi-source file import (owner requested Google Drive)
- Local browser file selection is the baseline; accept OS-provided files from synced Google Drive folders, Android/iOS document providers where exposed by the browser, and NAS-mounted directories. No cloud authentication needed in firmware for these paths.
- Optional Google Picker + Drive API in multipanel-tools, registered HTTPS origin, OAuth client configuration and explicit user consent with drive.file scope. Keep Google tokens in browser session memory, never in ESP32, SD, logs or public repository. No Google password collection. Import selected binary files; export native Google Docs/Sheets/Slides in supported formats (e.g. PDF, TXT, CSV where applicable). Respect permissions and quotas. References: https://developers.google.com/workspace/drive/picker/guides/web-picker and https://developers.google.com/workspace/drive/api/guides/manage-downloads .
- Important feasibility gate: HTTPS hosted companion cannot assume unrestricted direct uploads to an HTTP private LAN ESP32; browser mixed-content, local-network-access, CORS and OAuth origin policies must be tested. Safe fallback: download/export to client, then use local authenticated SD upload. Optional local trusted bridge (e.g. NAS) only after design review; no public ESP32 exposure, no disabled browser security or wildcard credentialed CORS.
- Future source adapters: NAS/WebDAV (including Synology), OneDrive, Dropbox, OPDS/Calibre and HTTPS URL import. Do not implement arbitrary server-side URL fetching without SSRF safeguards, destination restrictions and TLS validation. No automatic sync or deletion of source files in first iteration.
- Use a common validated upload pipeline: selected target directory, file size/free space checks, bounded streaming, no overwrite by default, temp file and verified completion, user-visible errors. All sources optional; local file upload remains functional offline. No fixed version for cloud integration until v0.2.1 upload acceptance.
