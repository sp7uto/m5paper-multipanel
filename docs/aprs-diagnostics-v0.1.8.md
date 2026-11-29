# v0.1.8 — APRS diagnostics

Owner report v0.1.7: SP7UTO-7 displayed with data; SP7UTO-10 visible in TRACKERS only; API indicator not visible. This is consistent with local mobile-only filtering (watched calls are independent). Do not alter the filter policy without user request. API source of these positions has not been confirmed.

- Move API indicator to a dedicated larger line; shift radar heading down to avoid possible overlap.
- Authenticated LAN `/aprs` page linked from SETUP, read-only. Shows atomic-consistent live counters, cache counts, API attempt/status/HTTP/transport/response bytes/raw rows/age-rejected rows/valid rows, bounded GraphQL error and UTC epoch/free heap. No credentials shown. API status -7 task allocation failure, -8 request in progress. Existing source, rate policy, filters and NVS unchanged.
- OpenAPRS docs https://openaprs.ai/docs/api state map station queries have anonymous access with shared limit. No claim of successful API response until device test. No insecure fallback.
- PL: czytelny status API, diagnostyka LAN bez zmiany ustawien. Filtr mobilnosci pozostaje bez zmian. Testy sprzetowe oczekuja.
