# v0.1.8 — Hardware acceptance / Testy sprzetowe

Owner report, 2026-11-29. Source `68e9715c5fc2c212c7acac885b6fa8a70c5266da`, [successful build](https://github.com/sp7uto/m5paper-multipanel/actions/runs/46267190266).

All 8 reported hardware checks PASS: boot, preserved Wi-Fi/languages, joystick, LAN setup, API indicator visible, LAN diagnostics, real radar stations, watched stations. This accepts the diagnostics release, not the hybrid API transport.

```text
APRS-IS=ONLINE
RX=19
POS=8
OK=2
FIL=6
CACHE_FRESH=7
LOCAL=1
WATCHED=1
API_STATUS=-2
API_HTTP=0
API_TRANSPORT=28674
API_ATTEMPTS=1
API_BYTES=0
API_ROWS=0
API_AGE_REJECTED=0
API_POSITIONS=0
API_ERROR=ESP_ERR_HTTP_CONNECT
UTC_EPOCH=1795959506
FREE_HEAP=187960
RADIUS_KM=20
ALL_TYPES=0
```

Live counters coherent (8=2+6). HTTPS failed before HTTP response; DNS, TCP, TLS, certificate bundle behavior are not isolated. OpenAPRS public map queries documented as anonymous at https://openaprs.ai/docs/api. Next: one independent TLS 1.2 GraphQL request from LAN workstation, no key, no insecure certificate bypass. Keep working APRS-IS and v0.1.8 unchanged. STORAGE roadmap next after independent connectivity check; no SD writes or format authorized in first stage.
