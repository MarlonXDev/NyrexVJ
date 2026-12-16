<p align="center">
  <img src="docs/icon.png" alt="NyrexVJ" width="128">
</p>

<h1 align="center">NyrexVJ</h1>

<p align="center">
  Live-Visuals für Partys, Club-Abende und VRChat-Events.<br>
  Für Windows, macOS und Linux. Nichts zu installieren.<br>
  <a href="README.md">English</a> · <a href="CHANGELOG.de.md">Änderungsprotokoll</a> · <a href="https://github.com/MarlonXDev/NyrexVJ/releases">Download</a>
</p>

<p align="center">
  <img src="docs/screenshot-main-de.png" alt="Das Hauptfenster von NyrexVJ mit Clip-Raster, Ausgabe und Effekten" width="100%">
</p>

NyrexVJ spielt visuelle Clips auf Ebenen ab, legt Effekte darüber, folgt deiner Musik und schickt das Bild an OBS, einen Beamer oder einen zweiten Bildschirm. Wenn du Resolume Arena kennst, kommt dir die Aufteilung vertraut vor. Das Programm startet in einer Sekunde und bringt 162 generierte Clips, 237 Effekte und 42 fertige Looks mit, damit du sofort loslegen kannst.

> Stand: v0.134.0. Das [Änderungsprotokoll](CHANGELOG.de.md) listet alles auf, was sich in jeder Version geändert hat.

## Download

**Windows:** Lade `NyrexVJ.exe` von der [Release-Seite](https://github.com/MarlonXDev/NyrexVJ/releases) und starte sie. Es ist eine einzelne Datei, es gibt kein Installationsprogramm. Windows SmartScreen kann warnen, weil die Datei nicht signiert ist: "Weitere Informationen" und dann "Trotzdem ausführen" wählen. Damit das Programm im Startmenü oder in der Taskleiste steht, klickst du die Datei (oder ihr Taskleistensymbol, während sie läuft) mit der rechten Maustaste an und wählst Anheften.

**macOS:** Lade `NyrexVJ-macos.zip` von derselben Seite, entpacke sie und zieh NyrexVJ in den Ordner Programme. Es ist eine App für Macs mit Apple Silicon und Intel ab macOS 11, die FFmpeg-Bibliotheken für Videoclips sind schon drin. Die App ist nicht von Apple signiert, deshalb blockiert macOS den ersten Start: Öffne Systemeinstellungen, Datenschutz & Sicherheit und wähle "Trotzdem öffnen". Ton kommt von jedem Eingang, für den Systemton nimmst du ein Loopback-Gerät wie BlackHole. An OBS geht das Bild per Syphon. Ein Test auf einem echten Mac ist noch nicht eingetragen.

**Linux:** Lade `NyrexVJ-linux-x64` von derselben Seite, führe `chmod +x NyrexVJ-linux-x64` aus und starte die Datei. Es braucht glibc 2.35 oder neuer (Ubuntu 22.04, Debian 12, Fedora, Arch), eine X11- oder XWayland-Sitzung und einen Grafiktreiber mit OpenGL 3.3. Audio läuft über PulseAudio oder PipeWire. Videoclips brauchen die FFmpeg-Bibliotheken, siehe [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md).

Auf der Release-Seite liegt auch `SHA256SUMS.txt`, mit der du deinen Download prüfen kannst. NyrexVJ aktualisiert sich selbst: Es fragt beim Start GitHub, bereitet eine neue Version im Hintergrund vor und zeigt oben rechts eine Karte mit Jetzt neu starten oder Später. Unter Einstellungen, Updates wählst du zwischen dem neuesten Build (Standard) und nur stabilen Releases.

## Erste Schritte

1. **NyrexVJ starten.** Der Willkommensbildschirm zeigt, was neu ist. Schließ ihn, dann siehst du das Clip-Raster.
2. **Einen Clip abspielen.** Ein Klick auf eine Zelle spielt ihren Clip auf dieser Ebene ab, ein Klick auf eine Spaltenüberschrift oder die Tasten `1` bis `8` starten die ganze Spalte. Der Reiter Bibliothek rechts listet alle Clips und Effekte, ein Klick legt einen Clip in die gewählte Zelle.
3. **Der Musik folgen lassen.** Öffne die Einstellungen (`Strg+,`), Audio und wähle, was zugehört wird: Systemaudio (alles, was dein PC abspielt, zum Beispiel ein DJ-Programm), ein Mikrofon oder ein Line-In. Das Demo-Signal ist ein eingebauter Beat zum Ausprobieren ohne Musik. Ebenen, Master und jeder Effektwert können dann Bass, Mitten, Höhen, Pegel oder Kick folgen.
4. **Zeigen.** Ausgabe, Ausgabefenster öffnen öffnet ein normales Fenster, das du auf einen Beamer oder einen zweiten Bildschirm ziehen kannst. `F11` in diesem Fenster macht es auf dem Bildschirm zum Vollbild, auf dem es liegt, mit `Esc` verlässt du das Vollbild. Für OBS unter Windows setzt du in den Einstellungen unter Ausgabe den Haken bei "Per Spout an OBS senden" und fügst in OBS die Quelle "Spout2 Capture" hinzu (dafür braucht es das [obs-spout2-plugin](https://github.com/Off-World-Live/obs-spout2-plugin)). Unter macOS sendet derselbe Schalter per Syphon, und OBS hat die Quelle "Syphon Client" schon eingebaut.
5. **Deinen Look behalten.** Der Reiter Presets speichert alles, was du eingestellt hast, und die letzte Sitzung kommt beim nächsten Start des Programms zurück.

<p align="center">
  <img src="docs/screenshot-audio-de.png" alt="Das Einstellungsfenster auf der Seite Audio" width="100%">
</p>

## Was es kann

- **Clips und Effekte.** 162 generierte Clips (Fraktale, geraymarchte 3D-Welten, Neon-Szenen, Laser-Netze, Partikel, Text), 237 Effekte, 42 Werks-Looks. Deine eigenen Videos und Bilder laufen auch, mit Abspielkopf, Ein- und Ausstiegspunkten, Schleifen und Geschwindigkeit.
- **16 Decks.** Jedes Deck ist ein vollständiger Satz aus Ebenen und Spalten. Gewechselt wird mit einem von 20 Übergängen, in Sekunden oder Beats.
- **Musik und Tempo.** Tempo antippen, dem Audio folgen lassen oder von DJ-Programmen und anderen Werkzeugen übernehmen (Einstellungen, Sync). Acht Makro-Regler und vier tempogebundene LFOs bewegen Werte im Takt.
- **Ausgänge.** Ein Vollbild-Ausgabefenster, bis zu vier Ausgänge mit Slices, Verzerrung und Edge-Blending für Beamer, Spout an OBS (Windows), Syphon (macOS), NDI, OMT, Netzwerk-Streams (SRT, RTSP) und Laser über einen Ether Dream oder einen Helios-DAC.
- **Live-Quellen.** Zeig das Bild eines anderen Programms (Spout unter Windows, Syphon unter macOS), eines anderen Computers (NDI oder OMT), einer Webcam oder einer Capture-Karte.
- **Steuerung.** Spiel es mit einem MIDI-Controller, über OSC aus TouchDesigner, Max oder Python von einer Webseite auf dem Handy oder mit einem Elgato Stream Deck ohne die Elgato-Software.
- **Aufnahme.** Nimm die Show als Videodatei auf, während sie läuft.
- **Selbst bauen.** 3D-Szenen im Clip Creator, Effekte aus Nodes oder Shader-Clips (GLSL, Shadertoy, ISF). Lade eigene 3D-Modelle (`.glb`, `.gltf`) und füge Plugins hinzu. Offizielle Plugins (Beat Patterns, Countdown, VHS) aus [NyrexVJ-Plugins](https://github.com/MarlonXDev/NyrexVJ-Plugins) installierst du unter Einstellungen, Plugins.
- **Shows und VJ-Werkzeuge.** Eine Show-Zeitleiste mit Keyframes, DMX- und VRChat-Bühnensteuerung, Show-Pakete, um eine Show auf einen anderen Computer zu bringen, und ein Import für Resolume-Kompositionen.
- **Deine Sprache.** 45 vollständig übersetzte Oberflächensprachen, von Englisch, Deutsch, Spanisch und Französisch bis Ukrainisch, Griechisch, Vietnamesisch und Isländisch, sowie 11 Farbthemen. Die Webseite gibt es in allen davon. Das Standardthema ist Arena.

<p align="center">
  <img src="docs/screenshot-creator-de.png" alt="Der Clip Creator mit einer leuchtenden Kugel" width="100%">
</p>

<p align="center">
  <img src="docs/screenshot-nodes-de.png" alt="Der Node-Effekt-Editor" width="100%">
</p>

## Tasten und Maus

| Eingabe | Aktion |
| --- | --- |
| Klick auf eine Zelle | Den Clip auf seiner Ebene abspielen |
| Klick auf eine Spaltenüberschrift oder `1` bis `8` | Die ganze Spalte starten |
| Rechtsklick auf eine Zelle | Clip wählen oder entfernen |
| `Leertaste` | Tempo antippen |
| `Bild auf` / `Bild ab` | Vorheriges oder nächstes benutztes Deck |
| `Strg+1` bis `8` | Deck 1 bis 8 (mit `Umschalt`: Deck 9 bis 16) |
| `B` | Blackout |
| `F11` / `Esc` | Vollbild-Ausgabe öffnen oder verlassen |
| `Strg+,` | Einstellungen |
| `F1` | Handbuch |
| Rechtsklick auf einen Regler | Auf den Standardwert zurücksetzen |

## Hilfe

Das Handbuch ist Teil des Programms: **Hilfe, Handbuch** oder `F1`. Es hat 40 Kapitel, vom ersten Start bis zu Shows, Ausgängen und Fehlersuche, mit Suche und Bildern, und es funktioniert ohne Internet. Es gibt es auf Deutsch und Englisch. Anleitungen zu einzelnen Themen wie OSC, NDI oder der Web-Oberfläche liegen im Ordner [docs](docs/). Ein Fehler oder ein Wunsch? Einstellungen, Fehlerbericht macht eine Textdatei mit Version, System und dem Ende des Logs und öffnet ein vorausgefülltes Issue auf GitHub, in das du die Datei ziehst.

## Für Entwickler

Wie du NyrexVJ baust, die Tests laufen lässt und wo was liegt, steht in [CONTRIBUTING.md](CONTRIBUTING.md).

## Software von Dritten

NyrexVJ nutzt [GLFW](https://www.glfw.org/), [Dear ImGui](https://github.com/ocornut/imgui), [Spout2](https://github.com/leadedge/Spout2) (Windows), [Syphon](https://github.com/Syphon/Syphon-Framework) und [miniaudio](https://github.com/mackron/miniaudio) (macOS), [glad](https://github.com/Dav1dde/glad), [stb](https://github.com/nothings/stb) und [nlohmann/json](https://github.com/nlohmann/json). NDI wird aus der Runtime geladen, die du selbst installierst, und gehört nicht zu NyrexVJ. Die macOS-App enthält LGPL-Builds von FFmpeg. Die Lizenztexte stehen in [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

## Lizenz

MIT, siehe [LICENSE](LICENSE).
