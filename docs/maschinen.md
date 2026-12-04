# dvd.warp · Deck und Maschinen

dvd.warp ist ein spielbares Instrument zur Zeitreise durch verschiedene Bearbeitungsstufen eines Klangs. Eine Eingangsschleife landet auf der Source-Disc. Der Reader kann sie versetzt lesen, als Spektrum einfrieren oder durch Schnitt und Diffusion verändern. Das Ergebnis lässt sich als nächste Generation zurückschreiben. Von dort kann es erneut gelesen, verzweigt und bearbeitet werden.

## Das Deck heute

Die aktuelle Oberfläche ist die **Hauptseite der künftigen Maschine**. Auf dem Deck sieht man, welche Generation gerade gelesen wird, wo ein Signal abzweigt und welcher Eingriff die nächste Bearbeitung beeinflusst. Die einzelnen Maschinen sollen später vom Deck aus erreichbar und dort verknüpfbar sein. Ihre eigenen Ansichten geben Platz für die Regler, die man beim Spielen der jeweiligen Maschine braucht.

| Bereich | Was heute spielbar ist |
| --- | --- |
| **Transport, Reader und Schnitt** | Capture hält bis zu vier Beats. Der Reader lässt sich positionieren, anhalten, umkehren und transponieren. Walk und Skip spielen 16tel über die Generationen. Align bindet Skip an das 16tel-Raster, Splice regelt die Übergänge. Host-Transport und lokales Hold steuern den Ablauf. |
| **Freeze und Smear** | Freeze hält eine spektrale Textur der gewählten Disc. Smear verbindet Slices über Echo und Diffusion. Zwei feste Steuerwege sind spielbar. Die Stärke des Spektrums verschiebt die Leseposition, und die Frequenzbalance der Tail kann die nächste Generation wählen. |
| **Print und Generationen** | Mix, Spektrum, Reader oder Tail auf eine von drei Print-Generationen schreiben. Jeder Print kann solo laufen oder Ausgangspunkt für einen weiteren Freeze sein. Lesekopf und Rillen zeigen Position und aufgezeichneten Versatz. |
| **Morph, Motion und Out** | Das Morph-Feld bedient je nach Modus Patch, Blend oder Smear. Der Motion Buffer zeichnet fünf Reglerbewegungen auf und kann einen Abschnitt von ein, zwei oder vier Takten wiederholen. Out zeigt Spektrogramm, Stereo-Bild und Pegel. |

## Besprochene Maschinen und Ausbaustufen

| Maschine | Geplante Rolle |
| --- | --- |
| **Zeitprisma** | Drei Frequenzbänder auf unabhängige Reader verteilen. Jedes Band kann ein anderes Stück Zeit lesen. Der Spread auf dem Morph-Feld verteilt die Zeitversätze. Eine erste Verbindung lässt die Smear-Tail den Lesepunkt der Höhen verschieben. |
| **Spectral Stretch** | Aus dem heutigen Freeze eine Maschine für lange, zeitlich gedehnte Texturen entwickeln. Ein gehaltenes Spektrum kann sich über einen längeren Abschnitt entwickeln und als neue Generation zurück auf eine Disc gelangen. |
| **Grains** | Kurze Ausschnitte aus einer gewählten Generation als einzelne Grains lesen. Position, Länge und Dichte formen zwischen erkennbarem Slice und Textur. Ein Step oder Trigger kann eine Wolke auslösen. |
| **Pitch Feedback** | Einen transponierten Rücklauf spielbar machen. Mehrere Durchläufe können aus einer Note eine ansteigende, fallende oder wiederkehrende Tonfolge formen. Der Rücklauf ist ein möglicher Print-Tap. |
| **Tape** | Eine eigene Zeitmaschine für Beschleunigen, Bremsen, Umkehren und Schwankungen der Wiedergabegeschwindigkeit. Der Verlauf einer Tape-Geste kann aufgenommen und erneut abgespielt werden. |
| **Schnitt, Follow und Rückschreiben** | Die vorhandenen Funktionen zu eigenständig patchbaren Maschinen ausbauen. Schnitte, Steps und abgeschlossene Prints können Ereignisse liefern. Print soll gezielt in eine gewählte Generation schreiben oder von dort einen Bearbeitungszweig eröffnen. |

Reader, Freeze, Print, Smear und Motion liefern dafür bereits spielbare Bausteine. Die Tabelle beschreibt geplante Funktionen und Anschlüsse.

## Wie die Maschinen zusammenarbeiten sollen

- **Audio** kann zum nächsten Eingang oder zum Write Head fließen. So lässt sich zum Beispiel der Ausgang von Spectral Stretch drucken und mit dem Reader weiterspielen.
- **Modulation** überträgt einen fortlaufenden Wert. Die Tail kann den Zeitversatz eines Prisma-Bands beeinflussen. Die Tiefe der Verknüpfung bleibt am Deck bedienbar.
- **Trigger** löst eine Aktion aus. Ein Schnitt oder ein Step kann einen Grain starten und das Ende eines Prints kann einen neuen Freeze auslösen.

Durchgezogene Linien führen Audio, gestrichelte Linien zeigen Steuerung. Trigger sollen beim Auslösen kurz an ihrem Port aufleuchten. Bei einer verschachtelten Verbindung soll man auf dem Deck ablesen können, welcher Ausgang welchen Eingang erreicht und welcher Schritt gerade reagiert.

## Vorschlag für die nächsten Schritte

1. **Zeitprisma und eine frei setzbare Verbindung.** Den ersten Patch `Smear Tail → Zeitprisma: Höhenversatz` auf dem Deck anschließen und dessen Audio als Print zurückschreiben. Damit lässt sich der Ablauf vom Spielen über das Patchen bis zur nächsten Generation in einem Durchgang testen.
2. **Patch-Zustand und Generationen speichern.** Verbindungen, Regler, Audiodaten und gehaltene Motion-Loops sollen sich mit einem Set wieder öffnen lassen. Heute bleiben Audio und Motion im laufenden Plugin. Für Prints fehlen außerdem ein Schutz vor versehentlichem Überschreiben und eine Möglichkeit, einen gelungenen Stand zu exportieren.
3. **Live mit Ableton testen.** Tempoänderungen, Loop-Sprünge, Hold und das erneute Öffnen eines Sets mit mehreren Maschinen ausprobieren. Für Rückkopplungen braucht es klar sichtbare Pegel, begrenzbare Verstärkung und eine schnelle Möglichkeit, den Rückweg zu unterbrechen.
