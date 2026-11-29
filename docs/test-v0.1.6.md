# v0.1.6 — Hardware acceptance / Testy sprzetowe

Owner report, 2026-11-29. Source commit `f6bb95c934f6f6acb6aa82a2907088d52bdbaa7c`, [successful build](https://github.com/sp7uto/m5paper-multipanel/actions/runs/46261652780).

| Test | Result |
|---|---|
| Existing Wi-Fi configuration preserved | PASS |
| LAN SETUP access | PASS |
| Eight-digit password login | PASS |
| APRS radius change without reboot | PASS |
| APRS station filter change without reboot | PASS |
| Language change without reboot | PASS |
| Joystick operation preserved | PASS |
| Actual APRS station reception/display | NOT CONFIRMED |

Seven of eight reported checks passed. LAN setup accepted by owner; APRS reception remains open for this version. Previous v0.1.5 all-stations filter test at 15 km: RX=7 POS=3 OK=3 FIL=0. This does not establish reception on v0.1.6. Offline recovery AP, PIN persistence across reboot, and individual tracked station display were not independently confirmed by this report. No firmware changes made.
