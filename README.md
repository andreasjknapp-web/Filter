# Filter

Klang- und Rauschfilter für Funkempfang, herausgelöst aus [OnAir](https://github.com/adswill/OnAir) (Kristijonas Adomaitis und Mitwirkende, GPLv3), mit behobenen Fehlern.

**Stand: Stufe 2 von 5** – Windows-Programm im Audio-Modus: Ton aus einem Audiogerät (z. B. virtuelles Audiokabel vom SDR-Programm) läuft durch alle Klangfilter und geht auf Lautsprecher oder Kopfhörer. Der IQ-Modus mit RTL-SDR folgt in Stufe 3.

## Herunterladen und starten

1. Auf GitHub unter **Releases** → „Filter – aktueller Stand“ die Datei `Filter-Windows.zip` herunterladen.
2. Entpacken und `Filter.exe` starten (keine Installation nötig). Windows zeigt beim ersten Start evtl. „Der Computer wurde durch Windows geschützt“ – auf „Weitere Informationen“ → „Trotzdem ausführen“ klicken (das Programm ist nicht signiert).
3. Links unter **Audio** den **Eingang** wählen (z. B. „CABLE Output“, wenn dein SDR-Programm auf das virtuelle Audiokabel ausgibt) und den **Ausgang** (Lautsprecher).
4. Oben auf **Start** drücken. Mit **Gefiltert / Original** hörst du sofort den Unterschied.

Tipp: Ein virtuelles Audiokabel gibt es kostenlos z. B. als „VB-Audio Virtual Cable“. Im SDR-Programm stellst du als Audioausgang „CABLE Input“ ein, in Filter als Eingang „CABLE Output“.

Die Einstellungen speichert Filter in `%APPDATA%\Filter\filter.ini`.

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

Voraussetzungen: CMake 3.20+, ein C++20-Compiler (Visual Studio 2022 oder neuer; unter Linux GCC 11+ / Clang 14+ für Bibliothek, Tests und das Vorschau-Werkzeug).

```
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Unter Windows baut GitHub Actions bei jeder Änderung automatisch (siehe `.github/workflows/build.yml`).

## Aufbau

- `lib/` – die Filterbibliothek (aus OnAir)
- `app/` – das Programm: Audio-Engine (`engine.cpp`, miniaudio), Oberfläche (`ui.cpp`, Dear ImGui), Einstellungen, Windows-Fenster (`main_win32.cpp`, Direct3D 11)
- `tools/preview.cpp` – zeichnet die Oberfläche ohne Bildschirm als PNG (zum Prüfen)
- `tests/` – Tests der Filter und der Engine

## Lizenz

GPL-3.0-or-later (wie OnAir), siehe [LICENSE](LICENSE). RNNoise steht unter BSD-3-Clause (`third_party/rnnoise/COPYING`), Dear ImGui unter MIT, miniaudio unter MIT-0 / Public Domain, die Schriften Inter und JetBrains Mono unter der SIL Open Font License 1.1.
Die Filter stammen aus OnAir: https://github.com/adswill/OnAir – jede geänderte Stelle ist im Code mit „Filter fix“ bzw. „Filter:“ markiert.
