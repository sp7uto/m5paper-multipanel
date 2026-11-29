# v0.1.2 — Landscape orientation / Orientacja pozioma

- Default / Domyslnie: rotation 3, 180 degrees relative to v0.1.1.
- ROTATE button: switch between rotation 1 and 3; return to HOME, preserve eight tiles.
- NVS: multipanel/rotation (uint8); no changes to Wi-Fi keys or partition layout. Invalid values use 3.
- Save failure is shown in the footer. No accelerometer in M5Paper v1.1; automatic rotation requires external IMU.

Hardware acceptance pending / Testy oczekuja: both orientations, touch in all eight tiles and footer buttons, rotation persistence across reset, no unexpected reboot or ghosting. Existing v0.1.1 artifact remains the accepted rollback.
