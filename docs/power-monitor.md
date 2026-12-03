# POWER Monitor / Monitor energii – 0.6.6-power1

## PL
POWER > AKUMULATOR: napiecie z ADC M5Unified, szacowany procent wedlug biblioteki, czas sesji. Niewiarygodne odczyty oznaczane N/A; zakres plausybilnosci 2500–4500 mV nie jest zakresem bezpiecznej eksploatacji ani progiem odciecia. Prad, ladowanie i autonomia N/A. M5Paper w M5Unified 0.2.2 ma pmic_adc; getBatteryCurrent() zwraca domyslne 0, isCharging() charge_unknown. Nie interpretujemy ich jako pomiaru 0 mA lub braku ladowania.

POWER > AKTYWNOSC: probkowane czasy od startu licznika w setup: Wi-Fi aktywne (tryb rozny od OFF albo blad sterownika), BT aktywny (kontroler/stos niezwolniony), oba RF wylaczone, czytanie, czytanie ECO, proba Pocket Sleep oraz przedzialy nieobserwowane. Probka co ok. 1 s w petli, dodatkowo przy otwarciu POWER i diagnostyce USB. Czas przydzielany do poprzedniego stanu, nie jest pomiarem czasu emisji radiowej. Przedzialy >5 s zaliczane do nieobserwowanych; kategorie moga sie nakladac. Czas proby snu nie oznacza fizycznego snu. Liczniki 64-bit, obsluga przepelnienia millis przy normalnym probkowaniu. Reset przy restarcie, brak zapisu NVS/SD, brak dodatkowego taska i okresowego pomiaru ADC. Bez automatycznego odswiezania EPD przez liczniki; dotychczasowe zachowanie zegara panelu pozostaje.

MP POWER INFO: odczyt napiecia, szacowanego procentu, czasu sesji/obserwowanego/nieobserwowanego, czasow RF, czytania, ECO, proby snu, dotychczasowej diagnostyki CPU. Brak danych: -1 dla napiecia/procentu, NA/UNKNOWN dla pradu/ladowania/autonomii.

## EN
Battery and Activity tabs. ADC voltage and library-estimated percentage are shown on explicit screen redraw/USB request. M5Paper ADC-only power backend does not provide trustworthy current or charging state; runtime is not estimated. Sampled session-only counters (approx. 1 s) for Wi-Fi/BT controller state, both RF off, reading/ECO and pocket rehearsal; intervals above 5 s are unknown. Categories overlap and are not RF airtime. No persistent writes, new task, periodic ADC or counter-driven EPD updates. Normal clock behavior unchanged. No physical power-off or experimental CPU switching enabled.

## Validation
- Host: sample attribution, overlapping radios, RF-off, gap accounting, millis rollover, invalid voltage and percentage.
- Hardware: compare battery voltage with calibrated meter; compare displayed state with actual driver state; test all radio combinations, reading/ECO, trial and serial; assess additional sampling overhead.
- Actual autonomy: external current measurement and battery capacity test; no calculated or historical charge-cycle estimate until measurement method verified.
- Stable firmware and WebFlasher unchanged.

Source: https://github.com/m5stack/M5Unified/blob/0.2.2/src/utility/Power_Class.cpp

## 0.6.6-power2 – POWER HISTORY / historia napiecia
PL: POWER > HISTORIA, zakresy 1 h / 6 h / 24 h / 7 dni. Bufor RAM 673 probek, ok. 15 minut pomiedzy probkami. Pomiar oportunistyczny w zwyklej petli; nie budzi sprzetu, nie odswieza ekranu, nie zapisuje na SD/NVS. Pomija aktywny READER ECO, transfer USB/SD, SETUP, restart, podglad i probe Pocket Sleep. Brak uzupelniania historii wstecz. Niepoprawny odczyt to luka, nie 0 V; wykres nie laczy luk ani odstepow przekraczajacych 16 min. MIN/MAX/DELTA/N odnosza sie do poprawnych probek w oknie; DELTA nie oznacza rozladowania (mozliwe ladowanie). Skala 2.5–4.5 V to skala wykresu, nie progi bezpieczenstwa. Os czasu wzgledem biezacej sesji, nie RTC/NTP. Maksymalnie 673 probki; 7 dni tylko przy odpowiednio dlugiej sesji, nie gwarancja ciaglosci. Restart kasuje historie. Brak dodatkowego taska, brak trwałych zapisow.
USB MP POWER CSV: odczyt calego bufora, naglowek session_ms,voltage_mv,status pomiedzy MP_POWER_CSV_BEGIN i MP_POWER_CSV_END. INVALID ma puste pole napiecia. Brak automatycznego eksportu i brak WWW na tym etapie. Istniejace MP POWER INFO pozostaje.
EN: history chart 1h/6h/24h/7d, bounded 673-sample session RAM ring, opportunistic 15-minute sampling outside reader ECO, setup, transfers and sleep previews/trials. Invalid samples and long gaps not connected. No backfill, wakeups, extra display refresh, flash/SD writes or automatic export. USB CSV on explicit request; timestamps are session milliseconds. No measured autonomy or charge classification.
Tests: ring overwrite, windows, invalid readings, missing intervals and long session timestamps. Physical validation: compare ADC accuracy, graph layout in both panel rotations, CSV output, ECO regression and sampling overhead. No hardware power-off enabled.
