# Änderungen gegenüber OnAir

Grundlage: OnAir, Stand vom 26.11.2026 (github.com/adswill/OnAir, Branch `main`).
Jede Änderung ist im Quelltext mit „Filter fix“ (Fehlerbehebung) oder „Filter:“ (Anpassung) kommentiert.
Die Messwerte stammen aus `tests/test_filter_fixes.cpp`, einmal gegen den Originalcode und einmal gegen diesen Stand.

## Fehlerbehebungen

| # | Problem in OnAir | Ursache | Behebung | Vorher | Nachher |
|---|---|---|---|---|---|
| 1 | CTCSS-Squelch öffnet bei Nachbartönen (z. B. 159,8 Hz, wenn 162,2 Hz eingestellt ist) | Messblock 0,2 s: Töne unter ~5 Hz Abstand nicht unterscheidbar; Vergleich nur mit ±12 Hz | 0,8-s-Fenster, alle 0,2 s aktualisiert (4 Teilblöcke, phasenstetiger Oszillator); zusätzlich 6 dB Abstand zu beiden Nachbartönen der Normtabelle verlangt | 71 Fehlöffnungen | 0 Fehlöffnungen, kein Ton verpasst, Öffnen nach ≤ 0,8 s |
| 2 | Klarifier/CW-Tonhöhe erzeugt Spiegeltöne | Hilbert-Filter mit nur 63 Werten (Hamming) | 383 Werte, Kaiser-Fenster (β = 5), Verzögerung 4 ms | Spiegel 7,5 / 13 / 19 / 32 dB unter dem Nutzton (bei 300/500/700/1000 Hz) | 60 / 69 / 71 / 69 dB |
| 3 | Auto-Kerbe der Filterkette entfernt Sprache | NLMS-Linienverstärker mit 0,5 ms Verzögerung: stimmhafte Sprache ist darüber genauso vorhersagbar wie ein Pfeifton | Ersetzt durch den Tonverfolger der Klangbereinigung (`auto_notch.h`), je Kanal | Änderung 7,6 dB *größer* als die Sprache | Sprache unverändert; Pfeifton im Sprachband 22,7 dB gedämpft |
| 4 | Tonverfolger verliert Pfeiftöne mitten in Sprache | Spur wurde nach 5 Analysefenstern (~50 ms) ohne Treffer gelöscht – jede Silbe verdeckt den Ton | Spur hält 24 Fenster (~0,25 s); Bestätigung weiterhin erst nach 22 Treffern bei stabilem Pegel | Pfeifton bei 1234 Hz in Sprache: 0 dB gedämpft | 22–24 dB |
| 5 | Ein-/Ausschalten der Klangbereinigung klingt kurz „phasig“ | Überblendung von unverzögertem und um 5 ms verzögertem Ton, dazu leere Verzögerungsleitung | Kurzes Abblenden: Eingang 3 ms aus, dann Kettenausgang 3 ms ein (und umgekehrt) | 38,6 ms Mischklang je Umschaltung | 6,1 ms sauberes Ein-/Ausblenden |
| 6 | Nach Mono-Phase spielt der rechte Kanal alten Ton | Rechter Kanal wurde bei Mono nicht weitergerechnet | Rechter Kanal wird immer gerechnet | Übereinstimmung mit dem Eingang 5,2 dB | exakt |

## Anpassungen (kein Fehler)

- `dect2/common/ring.h`: ersetzt durch eine Minimalfassung (nur der Typ `cf32`); OnAirs Fassung hängt an Rust-Code.
- `lib/src/dsp_compat.cpp`: eigene, portable FFT (`fftSplit`) – OnAirs Fassung enthält SIMD- und macOS-Code, der hier nicht gebraucht wird.
- `noise_blanker.{h,cpp}`: Störaustaster aus `general_rx.cpp` als eigene Klasse, Verhalten unverändert.
- `auto_notch.h`: Tonverfolger aus `audio_cleanup.cpp` in eine eigene Datei verschoben, damit beide Ketten ihn nutzen.
- `std::popcount` statt `__builtin_popcount`, damit Visual Studio den Code übersetzt.

## Stufe 2: Programm (Audio-Modus)

- Windows-Programm `Filter.exe` (Win32 + Direct3D 11 + Dear ImGui 1.92.2b), keine Installation, keine Laufzeitbibliotheken nötig.
- Audio-Engine mit miniaudio: Eingang und Ausgang frei wählbar, Puffer zwischen beiden (einstellbare Verzögerung 20–300 ms).
  Reihenfolge wie in OnAir: Klangbereinigung → Filterkette → Lautstärke.
- Oberfläche: Spektrum vorher/nachher, Pegelanzeigen, Zustand (Squelch, Rauschsperre, Rauschminderung, AGC), alle Regler beider Ketten,
  A/B-Umschalter „Gefiltert / Original“.
- Einstellungen werden in `%APPDATA%\Filter\filter.ini` gespeichert.
- RNNoise: Arrays variabler Länge durch feste Größen ersetzt (Visual Studio kennt keine VLAs).
- Bekannte Grenze: Laufen Eingang und Ausgang mit leicht verschiedenen Taktraten, gleicht Filter das durch gelegentliches Verwerfen bzw. kurzes
  Nachfüllen aus (bei 0,5 % Taktunterschied etwa alle 12 s). Eine Abtastratenanpassung folgt später.
