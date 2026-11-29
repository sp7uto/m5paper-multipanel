# v0.1.4 — Language / Język

Global language applies to dashboard, header/footer and SETUP. Each of eight modules independently inherits global or overrides with Polish / English. Default English preserves the previous UI; all modules inherit. Language-only form saves `multipanel/lang_v1`, independent of Wi-Fi/APRS/rotation, no reboot. Invalid record falls back to EN. Web uses UTF-8 Polish; display uses ASCII Polish until Latin Extended font and layout are tested. Future DE/ES are planned, not selectable yet.

PL: język globalny i nadpisanie dla modułów. Osobny zapis, bez restartu i bez zmiany Wi-Fi. Domyślnie EN (zgodność z poprzednim ekranem), wszystkie moduły dziedziczą. Polski w WWW z diakrytyką, na ekranie zapis uproszczony do czasu testów fontu. DE/ES w przyszłości.

Acceptance: global PL/EN, mixed languages, inheritance after switching global, persistence after reset, Wi-Fi/APRS settings unchanged, both rotations and joystick, all labels fit. Hardware pending.
