# READER v0.6.4 — hardware acceptance / akceptacja sprzętowa

Date / Data: 2026-11-30
Device / Urządzenie: M5Paper v1.1
Firmware: v0.6.4, build 46398845403
Firmware source commit: 2b55b147e4a9848c461c41c43c9b6beaf07cbd37
Application SHA-256: 21cb745857d7fd2e50da8f4a82419e0aae1c58c08f7b6e58a7051c60961e718a
Test book / Książka testowa: Lalande 21185 (original EPUB, supplied privately; not redistributed).
Method / Metoda: User-reported physical-device tests, not emulator results / Wyniki zgłoszone przez użytkownika po testach fizycznego urządzenia.

| PL | EN | Result |
|---|---|---|
| Otwarcie oryginalnego EPUB | Original EPUB opens | PASS |
| Prawidłowe wyświetlanie tekstu | Correct text rendering | PASS |
| Polskie znaki | Polish characters | PASS |
| Przewracanie stron | Page turning | PASS |
| Spis treści | Table of contents | PASS |
| Przechodzenie między rozdziałami | Chapter navigation | PASS |
| Wyszukiwanie tekstu | Text search | PASS |
| Dodawanie zakładek | Adding bookmarks | PASS |
| Zapamiętywanie pozycji po restarcie | Position retained after restart | PASS |
| Tryb pełnoekranowy | Fullscreen mode | PASS |
| Automatyczne przewracanie stron | Automatic page turning | FAIL (follow-up user report) |
| Brak samoczynnych restartów | No spontaneous restarts during test | PASS |

PL: 11/12 potwierdzonych, 1 zgłoszone niepowodzenie (uzupełnienie testu: automatyczne przewracanie stron nie działa). Poprawka zgodności EPUB została potwierdzona na rzeczywistej książce bez konwersji. Nie oznacza to pełnej zgodności ze wszystkimi EPUB ani akceptacji pozostałych modułów v0.6.4 (w szczególności SENSOR). Automatyczne przewracanie stron wymaga osobnej próby. Brak dodatkowych uwag użytkownika. Nie zmieniono kodu ani statusu kanału firmware.

EN: 11/12 confirmed, one failure (follow-up test: automatic page turning does not work). EPUB compatibility fix verified on the original real-world book without conversion. This does not establish universal EPUB compatibility or acceptance of other v0.6.4 modules, particularly SENSOR. Automatic page turning needs a separate test. No additional user notes. No source-code or firmware-channel changes.

See / Zobacz: [EPUB compatibility change](epub-compatibility-v0.6.4.md).
