# v0.1.5 — Partial hardware acceptance / Czesciowe testy sprzetowe

Owner-reported tests, 2026-11-29. Source commit `001ce59f33052c904eaf407bce9318204fe4ca89`; [build](https://github.com/sp7uto/m5paper-multipanel/actions/runs/46259836564).

| Test | Result |
|---|---|
| Joystick at 180 degrees | PASS |
| Joystick at 0 degrees | PASS |
| Wi-Fi and language settings preserved | PASS |
| APRS-IS connection active | PASS |
| Eight-digit SETUP password | NOT TESTED |
| SETUP password persistence | NOT TESTED |
| Real stations on radar | NOT CONFIRMED |
| Watched trackers | NOT CONFIRMED |

APRS counters reported: RX=11, POS=4, OK=0, FIL=4. Four decoded positions were rejected by the combined radius/mobile filter. Which filter caused the rejection is not established; no assertion of decoder failure or reception success for particular stations. Next test: temporarily enable all station types at the existing radius, observe counters; if needed extend radius separately. Restore original settings after diagnosis. No firmware change needed for this test.
