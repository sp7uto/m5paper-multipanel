# v0.1.7 — Partial hardware acceptance

Owner report, 2026-11-29. Source `b517435ce55383e9ddeb966b1c2d6acfb855c095`, [successful build](https://github.com/sp7uto/m5paper-multipanel/actions/runs/46265543752).

PASS: boot, preserved Wi-Fi and languages, LAN setup, live APRS-IS.
NOT CONFIRMED: history API positions, faster radar population, SP7UTO-10, cache retention after filter changes.

Reported counters: RX=22 POS=8 OK=1 FIL=8. API status and row count not supplied. Counters are independently sampled atomics, so a consistent snapshot is not guaranteed; cause of discrepancy not confirmed. No conclusion about API transport or decoding can be drawn from this report. Next: obtain API status and row count from radar screen; if absent, improve diagnostic visibility. No firmware changes made.
