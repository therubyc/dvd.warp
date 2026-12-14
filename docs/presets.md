# dvd.warp · Presets und Klangziele (0.7.0)

Jedes Werkspreset ist für genau ein Klangziel gebaut. Ein Preset setzt nur seine eigenen Parameter, alles andere geht auf den Standardwert zurück. Gehaltenes Audio (Source, Prints, Reel) bleibt dabei unangetastet. Presets mit einer leeren REEL nehmen sofort 8 Beats auf. Ist auf der REEL schon Audio, bleibt es dort.

## Wie geprüft wurde

Vier eigene Testsamples (synthetisch, 120 BPM): ein Beat (Kick, Snare, Hats), eine gesungene Vokal-Phrase, E-Piano-Akkorde und ein Pluck-Arpeggio. Jedes Preset läuft offline durch den echten Prozessor, mit Host-Transport bei 120 BPM. Das Sample läuft 8–12 s in Schleife, danach kommt Stille, damit man die Ausklingzeit sieht. Bei den „Morph“-Varianten fährt der Morph der jeweiligen Maschine während des Durchlaufs von 0 auf 1.

Messwerte (verglichen mit dem trockenen Sample):

- **Ähnlichkeit**: Korrelation der Spektrogramme. 1 heißt gleich, 0 heißt völlig verwandelt.
- **Tonhöhe**: Verschiebung des Durchschnittsspektrums in Halbtönen.
- **Raster**: Anteil der Anschläge, die auf einem 16tel liegen.
- **Ausklang**: Zeit nach dem Ende des Inputs, bis der Pegel um 30 dB gefallen ist. „≥ 8 s“ heißt, dass er über das ganze Messfenster nicht gefallen ist.
- **Breite**: Seite/Mitte. Die Testsamples sind außer den Akkorden mono, also 0.
- **Anschlag/Abklang**: steilster Anstieg geteilt durch steilsten Abfall der Hüllkurve. Werte über 1 heißen „vorwärts gezupft“, unter 1 „rückwärts“.

## Ziele und Ergebnis

| Preset | Ziel | Kriterium | Gemessen | |
| --- | --- | --- | --- | --- |
| LASER STUTTER | Ein Beat springt zwischen seinen eigenen 16teln, bleibt aber im Raster | Ähnlichkeit < 0.4 und Raster ≥ 0.9 | Ähnlichkeit 0.15, Raster 1.00 (trocken 0.98), Pegel −20.7 dB (trocken −21.5) | ✓ |
| LASER STUTTER + Morph | Morph X macht es chaotischer | Raster sinkt | Raster 0.43, Ähnlichkeit 0.07 | ✓ |
| DISCMAN BRAKE | Halbe Geschwindigkeit, eine Oktave tiefer | −12 ± 1 Halbtöne | −11.25 HT, Helligkeit 0.51× | ✓ |
| DISCMAN BRAKE + Morph | Morph X bremst weiter Richtung Stillstand | noch tiefer | −15 HT, Helligkeit 0.29× | ✓ |
| BACKWARDS ECHO | Jede Phrase läuft rückwärts und hinterlässt ein Echo | Anschlag/Abklang < 1, Ausklang ≥ 1 s | 0.34 (trocken 5.15), Ausklang 1.3 s | ✓ |
| ICE SHEET | Jeder Input friert zu einer stehenden Fläche ein, die nach dem Input weiterklingt | Ausklang ≥ 6 s, kaum Anschläge | Akkorde und Stimme: Ausklang ≥ 8 s, 0.1 Anschläge/s, Stimme wird breit (0.76) | ✓ |
| VOICE CHOIR | Eine Stimme wird zu einem breiten Chor aus Grains, gestreut in Oktaven und Quinten | Breite ≥ 0.3 aus Mono, Pegel innerhalb 6 dB | Breite 0.37, Ausklang 4 s, −19.7 dB (trocken −14.1) | ✓ |
| TAPE GENES | Ein Beat wird an seinen Schlägen geschnitten, ein Schlag loopt als Gene | Ähnlichkeit < 0.2, dichte Wiederholung | Ähnlichkeit 0.10, 11 Anschläge/s (trocken 3.9) | ✓ |
| TAPE GENES + REEL-Morph | Morph wandert durch die Schläge und streut die Tonhöhe | Tonhöhenstreuung steigt | Streuung 13 HT (statisch 0.3), Ähnlichkeit 0.01 | ✓ |
| DISSOLVE | Das Original bleibt hörbar, zerfließt aber in eine lange Fahne | Ähnlichkeit ≥ 0.6, Ausklang ≥ 2 s | Ähnlichkeit 0.80, Ausklang 3.0 s | ✓ |
| BROKEN DISC | Der Leser wandert durch die Disc und springt in der Tonhöhe | aus dem Raster, Tonhöhe verschoben | Raster 0.11, −5 HT | ✓ |
| BROKEN DISC + Morph | Morph X zieht die Tonhöhe weiter runter | stärkere Verschiebung | −11 HT, Streuung 10 HT | ✓ |

## Was dabei aufgefallen und schon behoben ist

- **REEL war viel zu leise.** Die gefensterten Genes lagen 8–13 dB unter dem Input. Die REEL hat jetzt +6 dB Ausgleich. Danach liegt TAPE GENES 2 dB und VOICE CHOIR 5.6 dB unter dem trockenen Sample.
- **Ein Preset hat eine geladene Reel gelöscht.** Jetzt nimmt ein Preset nur auf eine leere Reel auf.

## Was offen ist

- ICE SHEET auf der Stimme ist 10 dB leiser als das Original. Bei 34-facher Dehnung liest STRETCH in 8 s nur die erste Note, und die ist leiser als die ganze Phrase. Mit langer Dehnung ist das so gewollt, aber der Pegel sollte im Ableton-Test geprüft werden.
- Die Messwerte zeigen, dass das Ziel technisch erreicht ist. Ob es gut klingt, entscheidest du beim Hören. Die MP3s liegen im Projekt unter `dvd-warp/0.7-ziele/`.
