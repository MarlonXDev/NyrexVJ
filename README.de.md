<p align="center">
  <img src="docs/icon.png" alt="NyrexVJ" width="112">
</p>

<h1 align="center">NyrexVJ</h1>

<p align="center">
  Ein kostenloses VJ-Programm für VRChat-Events und Partys.<br>
  Für Windows, macOS und Linux.
</p>

<p align="center">
  <a href="https://marlonxdev.github.io/NyrexVJ/de/">Webseite</a> ·
  <a href="https://marlonxdev.github.io/NyrexVJ/de/handbuch/">Handbuch</a> ·
  <a href="#download">Download</a> ·
  <a href="CHANGELOG.de.md">Änderungsprotokoll</a> ·
  <a href="README.md">English</a>
</p>

<p align="center">
  <img src="site/assets/pictures/de/main-window.webp" alt="Das Hauptfenster von NyrexVJ: oben das Clip-Raster, darunter die Vorschau, die Ausgabe, die Einstellungen und die Bibliothek" width="100%">
</p>

NyrexVJ spielt Clips auf Ebenen, legt Effekte darüber, folgt deiner Musik und schickt das Bild an OBS, in einen Stream oder an einen Projektor. 162 Clips, 237 Effekte und 42 fertige Looks sind eingebaut. Deine eigenen Videos, Bilder, Shader und 3D-Modelle spielen daneben. Das Programm ist Open Source und kostenlos, und du brauchst kein Konto.

> Stand: v0.136.0. Das [Änderungsprotokoll](CHANGELOG.de.md) zeigt, was sich in jeder Version geändert hat.

## Was es kann

- **Abende mit mehreren DJs.** Das Line-up kennt jeden DJ mit Zeit, Deck, Logo und Farben. Du bereitest das nächste Deck ungesehen vor, und *Nächster DJ* wechselt alles mit einem Druck. Ein Standbild oder ein Notfallbild verdeckt, was die Gäste nicht sehen sollen.
- **Direkt an einen Streaming-Dienst.** Bild und Ton gehen ohne OBS an VRCDN, TopazChat, Twitch oder deinen eigenen Server, und an bis zu vier davon gleichzeitig. Der Videoplayer einer VRChat-Welt spielt den Stream von dort.
- **Nur die Musik.** Die Visuals können dem Ton eines einzelnen Programms folgen, zum Beispiel dem Browser, dann bleiben Stimmen und Nachrichtentöne draußen. Das geht unter Windows 10 ab Version 2004 und unter Linux, nicht unter macOS. Sie können auch dem Stream eines DJs folgen, der zu Hause spielt.
- **Licht für VRChat-Welten.** NyrexVJ zeichnet den Streifen, den VRSL liest, ins Video. Die Kanäle kommen aus dem Programm selbst oder über Art-Net oder sACN aus einem Lichtprogramm wie QLC+.
- **Eine Bühne in 3D.** Der Clip Creator baut Szenen aus Formen, Lichtern und `.glb`-Modellen. LED-Wände in einer Szene können ein Video, eine Kamera oder die Ebenen darunter zeigen.
- **Eigene Effekte.** Der Knoten-Editor macht Effekte, Quellen und Übergänge ohne Code. Wenn du doch Code schreibst, gibt es einen Editor für GLSL-, Shadertoy- und ISF-Shader.
- **Übergänge.** 20 eingebaute Übergänge, 215 aus dem freien Projekt GL Transitions und deine eigenen Videos wechseln Decks, Ebenen und einzelne Clips.
- **Musik und Tempo.** Bass, Mitten, Höhen und Kick bewegen jeden Wert eines Effekts, einer Ebene oder des Masters. Das Tempo kommt vom Tippen, aus dem Ton oder vom DJ: Pro DJ Link, Ableton Link, Mixxx, MIDI-Clock oder Timecode.
- **Ausgänge.** Bis zu vier Ausgänge für Projektoren und Bildschirme haben Slices, Masken, Verformung und weiche Kanten. Das Bild geht auch per Spout, Syphon, NDI und OMT an andere Programme und Computer, an einen Laser und in eine Videodatei.
- **Steuerung.** MIDI, OSC, Stream Deck, Gamepad, ein Lichtpult über Art-Net und eine Webseite für dein Handy.
- **Sprachen.** 45 Sprachen für die Oberfläche und 11 Farbthemen.

Die [Seite Funktionen](https://marlonxdev.github.io/NyrexVJ/de/features.html) hat die ganze Liste mit den Grenzen. Zwei weitere Seiten gehen [eine Clubnacht in VRChat](https://marlonxdev.github.io/NyrexVJ/de/vrchat.html) und [ein Event](https://marlonxdev.github.io/NyrexVJ/de/events.html) Schritt für Schritt durch.

## Download

- **Windows:** [NyrexVJ.exe](https://github.com/MarlonXDev/NyrexVJ/releases/latest/download/NyrexVJ.exe) für Windows 10 oder neuer, 64 Bit. Es ist eine einzelne Datei ohne Installer. Windows SmartScreen kann warnen, weil das Programm nicht signiert ist. Wähl *Weitere Informationen*, dann *Trotzdem ausführen*.
- **macOS:** [NyrexVJ-macos.zip](https://github.com/MarlonXDev/NyrexVJ/releases/latest/download/NyrexVJ-macos.zip) für macOS 11 oder neuer, auf Apple Silicon und Intel. Entpack die Datei und zieh NyrexVJ in den Ordner Programme. Die App ist nicht von Apple signiert, deshalb blockiert macOS den ersten Start. Öffne *Systemeinstellungen, Datenschutz & Sicherheit* und wähl *Trotzdem öffnen*.
- **Linux:** [NyrexVJ-linux-x64](https://github.com/MarlonXDev/NyrexVJ/releases/latest/download/NyrexVJ-linux-x64) für 64-Bit-Systeme mit glibc 2.35 oder neuer, zum Beispiel Ubuntu 22.04 oder Debian 12. Mach die Datei mit `chmod +x NyrexVJ-linux-x64` ausführbar. Sie braucht eine X11- oder XWayland-Sitzung und für den Ton PulseAudio oder PipeWire.

Du brauchst eine Grafikkarte mit einem Treiber für OpenGL 3.3. Videos, Kameras, Streams und Aufnahmen benutzen die FFmpeg-Bibliotheken. In der macOS-App stecken sie schon drin. Unter Windows und Linux holt sie der Knopf *FFmpeg herunterladen und einrichten* unter *Einstellungen, Video*.

Diese Links führen zur neuesten fertigen Version. Die Datei für macOS kommt manchmal etwas später als die anderen. Nimm bis dahin die der Version davor von der [Release-Seite](https://github.com/MarlonXDev/NyrexVJ/releases). Dort liegen auch der neueste Build und die Prüfsummen.

NyrexVJ sucht beim Start nach Updates, lädt sie im Hintergrund und bittet um einen Neustart. Am Anfang folgt es dem neuesten Build, der mit jeder Änderung neu entsteht. Für Events wählst du unter *Einstellungen, Updates* den Kanal *Stabile Releases*.

## Erste Schritte

1. **Starte NyrexVJ.** Ein Look ist geladen, du siehst also sofort ein Bild. Schließ das Willkommensfenster.
2. **Spiel einen Clip.** Klick im Raster auf eine Zelle. Die Tasten `1` bis `8` starten eine ganze Spalte.
3. **Wähl den Ton.** Öffne den Reiter *Audio* und klick auf die Liste *Quelle*. Unter Windows und Linux wählst du deinen Player oder Browser unter *Ein Programm, zum Beispiel der Browser*. Auf dem Mac nimmst du einen Eingang. Ohne Musik nimmst du das *Demo-Signal*.
4. **Tipp den Takt.** Drück `Leertaste` ein paar Mal im Takt der Musik.
5. **Nimm einen Effekt dazu.** Öffne den Reiter *Browser*, dann *Bibliothek*, dann *Effekte* und klick auf *Glow*. Er wirkt auf die gewählte Ebene.
6. **Lass sie reagieren.** Öffne das Fenster *Ebene*. Wähl unter *Audio-Reaktivität* in der ersten Liste *Kick* und in der zweiten *Helligkeit*, und zieh den Regler nach rechts.
7. **Schick das Bild raus.** Für OBS unter Windows hakst du im Menü *Ausgabe* den Punkt *Per Spout an OBS senden* an. Für einen Projektor öffnest du im selben Menü *Ausgänge und Mapping...*, wählst den Bildschirm und drückst `F11`. Für eine VRChat-Welt gehst du zu *Einstellungen, Stream*.

Alles, was du änderst, wird mit der Sitzung gespeichert. Der [Schnellstart im Handbuch](https://marlonxdev.github.io/NyrexVJ/de/handbuch/first-show.html) erklärt dieselben Schritte genauer.

## Was getestet wurde und was nicht

NyrexVJ ist jung und ändert sich schnell.

**Bei jeder Änderung:** Das Programm wird für Windows, Linux und macOS gebaut, und seine Unit-Tests laufen auf allen dreien. Danach startet der Build das fertige Programm und testet es mit Software-Grafik, also ohne Grafikkarte: unter Windows die Shader, laufende Clips, die API, die Ausgänge, Aufnahme, Video und vier Minuten Belastung, unter Linux dazu einen Dauerlauf und Bildvergleiche.

**Mit Ersatz:** Streams mit Servern auf demselben Computer. NDI, OMT, MIDI unter Linux, Art-Net, der VRSL-Streifen, Kameras, DJ-Player, Stream Deck, Laser und der Reserve-PC mit Programmen, die das echte Gerät ersetzen.

**Noch nicht festgehalten:** ein Lauf auf einem PC mit echter Grafikkarte, in VRChat und mit echten Geräten. Das heißt Projektoren, Lichtknoten, Laser und Streaming-Dienste, und auch ein Lauf über mehrere Stunden auf so einem PC. Der Ton eines einzelnen Programms wurde unter Linux ausprobiert, nicht unter Windows. Probier also vor deinem Event alles aus.

Die Einzelheiten stehen in [docs/COMPATIBILITY.md](docs/COMPATIBILITY.md), die offenen Probleme in [docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md), beides auf Englisch.

## Hilfe

- Das [Handbuch](https://marlonxdev.github.io/NyrexVJ/de/handbuch/) hat 61 Kapitel mit Bildern, auf Deutsch und Englisch. Es steckt auch im Programm: Drück `F1`. Dort hat es eine Suche und funktioniert ohne Internet.
- Die Webseite beantwortet [häufige Fragen](https://marlonxdev.github.io/NyrexVJ/de/faq.html).
- Ein Fehler oder ein Wunsch? *Einstellungen, Fehlerbericht* schreibt eine Textdatei mit Version, System und dem Ende des Protokolls und öffnet auf GitHub eine Fehlermeldung, in die du die Datei ziehst. NyrexVJ schickt nichts von selbst.

## Für Entwickler

[CONTRIBUTING.md](CONTRIBUTING.md) erklärt auf Englisch, wie du NyrexVJ baust, wie du die Tests laufen lässt und wo was liegt. Anleitungen zu einzelnen Themen wie OSC, NDI und der Weboberfläche liegen im Ordner [docs](docs/).

## Software von Dritten

NyrexVJ benutzt [GLFW](https://www.glfw.org/), [Dear ImGui](https://github.com/ocornut/imgui), [glad](https://github.com/Dav1dde/glad), [stb](https://github.com/nothings/stb), [nlohmann/json](https://github.com/nlohmann/json), [NanoSVG](https://github.com/memononen/nanosvg), [QR Code generator](https://github.com/nayuki/QR-Code-generator), [meshoptimizer](https://github.com/zeux/meshoptimizer), die Shader von [GL Transitions](https://github.com/gl-transitions/gl-transitions) und die Schnittstellen von [CLAP](https://github.com/free-audio/clap) und [VST3](https://github.com/steinbergmedia/vst3_pluginterfaces), unter Windows [Spout2](https://github.com/leadedge/Spout2), unter macOS [Syphon](https://github.com/Syphon/Syphon-Framework) und [miniaudio](https://github.com/mackron/miniaudio). Die macOS-App enthält LGPL-Builds von [FFmpeg](https://ffmpeg.org/). NDI gehört nicht zu NyrexVJ, es wird aus der Runtime geladen, die du selbst installierst. Die Lizenztexte stehen in [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

## Lizenz

NyrexVJ steht unter der [MIT-Lizenz](LICENSE).
