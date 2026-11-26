# Filter

Klang- und Rauschfilter für Funkempfang, herausgelöst aus [OnAir](https://github.com/adswill/OnAir) (Kristijonas Adomaitis und Mitwirkende, GPLv3), mit behobenen Fehlern.

**Stand: Stufe 1 von 5** – die Filterbibliothek mit Tests. Die Bedienoberfläche (Audio-Modus, IQ-Modus mit RTL-SDR) folgt in den nächsten Stufen.

## Bausteine

| Baustein | Datei | Was er macht |
|---|---|---|
| Klangbereinigung | `lib/src/audio_cleanup.cpp` | Rauschminderung, automatische und manuelle Kerbe, Sprach-EQ, De-Esser, Rauschsperre, Pegelausgleich mit Begrenzer |
| KI-Rauschentferner | `lib/src/neural_nr.cpp` + `third_party/rnnoise` | RNNoise (Xiph.Org), nur für Sprache |
| Filterkette | `lib/src/audio_control.cpp` | Hoch-/Tiefpass, Kerbe, Auto-Kerbe, Klarifier, 5-Band-EQ, De-Emphasis, AGC, Squelch (Pegel, SNR, CTCSS, DCS) |
| AM-Prozessor | `lib/src/am_proc.cpp` | Trägerfang, Synchrondemodulation, ECSS, automatische Bandbreite, Pfeif-/Brummkerben, Rauschminderung, Pegelregler, Begrenzer |
| Störaustaster | `lib/src/noise_blanker.cpp` | Impulsstörungen im IQ-Signal austasten (aus OnAirs allgemeinem Empfänger herausgelöst) |
| Gemeinsame Auto-Kerbe | `lib/include/dect2/audio/auto_notch.h` | Tonverfolger, den Klangbereinigung und Filterkette jetzt beide nutzen |

## Behobene Fehler

Siehe [CHANGES.md](CHANGES.md). Kurz:

1. **CTCSS-Squelch** öffnete bei benachbarten Tönen (71 Fehlöffnungen bei 50 Tönen) → jetzt 0.
2. **Klarifier** ließ Spiegeltöne durch (unter 1 kHz nur 7–19 dB unterdrückt) → jetzt 60–70 dB.
3. **Auto-Kerbe der Filterkette** entfernte Sprache (Änderung größer als die Sprache selbst) → Sprache bleibt unverändert, Pfeiftöne werden weiter entfernt.
4. **Ein-/Ausschalten der Klangbereinigung**: 39 ms Kammfilter-Effekt → 6 ms sauberes Ein-/Ausblenden.
5. **Stereo nach Mono-Phasen**: rechter Kanal spielte alten Ton → behoben.

## Bauen

Voraussetzungen: CMake 3.20+, ein C++20-Compiler (Visual Studio 2022, GCC 11+ oder Clang 14+).

```
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Unter Windows baut GitHub Actions bei jeder Änderung automatisch (siehe `.github/workflows/build.yml`).

## Lizenz

GPL-3.0-or-later (wie OnAir), siehe [LICENSE](LICENSE). RNNoise steht unter BSD-3-Clause (`third_party/rnnoise/COPYING`).
Die Filter stammen aus OnAir: https://github.com/adswill/OnAir – jede geänderte Stelle ist im Code mit „Filter fix“ bzw. „Filter:“ markiert.
