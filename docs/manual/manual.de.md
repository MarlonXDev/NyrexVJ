<!-- NyrexVJ-Handbuch, Deutsch. Quelle für das Handbuch-Fenster im Programm und für die Webseite. Regeln: docs/MANUAL.md -->

# Willkommen bei NyrexVJ {#welcome}

Dieses Kapitel sagt, was NyrexVJ ist, listet auf, was du damit machen kannst, und zeigt, wo jeder Teil erklärt wird. Es verrät dir auch, wie du dieses Handbuch liest und was ausprobiert wurde und was nicht.

## Was NyrexVJ ist {#what-is}

NyrexVJ ist ein Programm für Live-Visuals. Du spielst generative Clips, 3D-Szenen, Videos und eigene Shader auf Layern ab, legst Effekte darüber, lässt alles auf deine Musik reagieren und schickst das fertige Bild an OBS, einen Projektor oder einen Bildschirm. Es ist für VRChat-Events und Partys gemacht und so klein, dass es in einer Sekunde startet: eine Datei, kein Installer, keine Game-Engine.

Wenn du Resolume Arena oder ähnliche Programme kennst, kommt dir die Aufteilung bekannt vor. Das Deck-Fenster mit dem Clip-Raster füllt etwas mehr als die obere Hälfte. Direkt unter dem Raster liegen die Deck-Knöpfe und die Transportleiste. Die untere Hälfte hat links Ausgabe über Vorschau, dann die Tabs Master und Ebene, dann die Tabs Clip und Trigger. Rechts liegt ein Block aus drei Tabs: Browser, Audio und Status. Die Menüleiste ist ganz oben und die Statusleiste ganz unten. Jedes Fenster ist in [Das Fenster im Überblick](#tour) benannt.

## Was du damit machen kannst {#what-you-can-do}

- Clips aus einem Raster mit bis zu 32 Spalten und 16 Layern abspielen (anfangs 8 mal 4), bis zu 16 Decks anlegen und mit 20 Übergängen zwischen ihnen gleiten. Siehe [Das Clip-Raster](#clip-grid), [Decks und Übergänge](#decks) und [Layer und Mischmodi](#layers).
- Aus 92 eingebauten Effekten und 92 eingebauten Clips wählen: 43 Generatoren, 7 3D-Szenen, 9 Partikel-Clips, 20 Live-Eingänge und 13 Routing- und Feedback-Clips. Siehe [Effekte](#effects) und [Die Bibliothek](#library).
- Eigene Bilder und Videos, eigene Shader (GLSL, Shadertoy und ISF), glTF-Modelle und Text-Clips abspielen. Siehe [Video- und Bild-Clips](#video), [Deine eigenen Shader](#shaders), [3D-Modelle](#models) und [Text, Partikel und Effektketten](#generators).
- Im Clip Creator 3D-Szenen bauen und mehrere Layer in eine gemeinsame 3D-Welt legen, damit sich ihre Objekte gegenseitig verdecken. Siehe [Der Clip Creator](#creator) und [Gemeinsame 3D-Welten](#creator/shared-worlds).
- Eigene Effekte aus Nodes bauen, ohne Code zu schreiben. Siehe [Der Node-Effekt-Editor](#nodes).
- Layer, Master und jeden Effektwert auf Bass, Mitten, Höhen, Pegel oder Kick deiner Musik reagieren lassen, oder auf Makros, LFOs und den Beat. Siehe [Audio und Musik](#audio) und [Makros, LFOs und das Beat-Raster](#modulation).
- Das Bild anderer Programme, von Kameras, Capture-Karten und Netzwerk-Streams zeigen: Spout, NDI, RTSP, SRT und UDP. Siehe [Live-Quellen: Spout, NDI und Kameras](#live-sources).
- Das Bild per Spout an OBS schicken, per NDI, SRT oder RTSP an andere Computer, an bis zu vier Ausgabefenster mit Mapping und Kantenüberblendung und in eine Videodatei. Siehe [Ausgänge, Mapping und OBS](#outputs), [Netzwerk-Ausgabe: SRT und RTSP](#live-sources/network-output) und [Aufnahme](#recording).
- Eine Show in ihrem eigenen Tempo Bild für Bild in eine Videodatei rendern, mit einer Warteschlange für mehrere Aufträge. Siehe [Offline-Render](#recording/record-offline).
- Die Show mit einem MIDI-Controller, OSC, einer Webseite auf dem Handy oder einem Skript steuern. Siehe [Steuerung: MIDI, OSC und die Webseite](#control).
- Einem DJ oder einer Uhr folgen: MIDI-Clock, Timecode, Pro DJ Link, StageLinq, Ableton Link und Mixxx. Eine Show auf mehreren Computern laufen lassen, mit einem Reserve-PC, der übernimmt, und gemeinsam an einem Projekt arbeiten. Siehe [Show-Sync und Timecode](#sync).
- Die Show mit Keyframes auf einer Zeitleiste, mit Ereignis-Automatisierung und mit DJ-Show-Automatisierung automatisieren. Siehe [Die Show-Zeitleiste](#timeline).
- Bühnenlicht per DMX über Art-Net steuern, dazu ein VRSL-Streifen im Video und VRChat-Avatar-Parameter, und LED-Pixel-Mapping und einen Bühnen-Simulator nutzen. Siehe [Bühne: DMX, VRSL und VRChat](#stage).
- Plugins für neue Modulationsquellen, Bildquellen und Effekte hinzufügen und ein Plugin in einem eigenen Prozess laufen lassen, damit ein Absturz die Show nicht mitreißt. Siehe [Plugins](#plugins) und [Ein Plugin in einem eigenen Prozess ausführen](#plugins/plugin-process).
- Looks als Presets speichern, eine ganze Show als Show-Paket auf einen anderen Computer bringen, Community-Pakete teilen und mit ResoPort eine Resolume-Komposition importieren. Siehe [Presets und Sitzungen](#presets).
- Einen Farblook aus einer LUT-Datei nutzen, HDR-Videos abspielen und die Farbe jeder Anzeige einrichten. Siehe [Farbe: LUTs, HDR-Videos und die Anzeige](#color).
- Die Oberfläche in 45 Sprachen benutzen, mit Arbeitsbereichen, einem Hochkontrast-Modus und Tastaturbedienung. Siehe [Sprachen](#languages) und [Oberfläche, Arbeitsbereiche und Barrierefreiheit](#interface).

## Was ausprobiert wurde {#what-tried}

NyrexVJ wird hauptsächlich unter Linux gebaut und getestet, und viele Bildprüfungen liefen auf Software-OpenGL ohne Grafikkarte. Die Hardware ist die Schwachstelle. Grafikkarten, Projektoren, DMX-Geräte, DJ-Geräte, NDI- und SDI-Karten, VRChat und Handys wurden nie ausprobiert. Niemand hat gesehen, dass NyrexVJ.exe in einem Test startet und zeichnet, Windows ist also der am wenigsten geprüfte Teil. Jedes Kapitel sagt in einfachen Worten, wo das eine Rolle spielt. Die Liste der offenen Grenzen steht in docs/KNOWN_ISSUES.md.

> Hinweis: Steht in einem Kapitel "nicht probiert", hat noch niemand diesen Teil mit dem echten Gerät, Programm oder System laufen lassen. Behandle ihn als neu, wenn du dich bei einer Show darauf verlässt.

## So benutzt du dieses Handbuch {#how-to-use}

Du liest gerade das Handbuch-Fenster des Programms. Öffne es jederzeit mit `F1` oder über das Menü Hilfe, Handbuch. Links steht die Kapitelliste, rechts der Text. Klick auf ein blau unterstrichenes Wort, um zu einem anderen Kapitel oder Abschnitt zu springen, und geh mit Zurück über dem Text wieder zurück. Das Suchfeld oben in der Liste findet Kapitel, in denen alle eingegebenen Wörter vorkommen, und `Strg+F` setzt den Cursor dorthin.

Derselbe Text steht mit Bildern auf der Webseite. Das Handbuch gibt es auf Deutsch und auf Englisch. Das Programm zeigt die deutsche Fassung, wenn die Sprache Deutsch ist, und für alle anderen Sprachen die englische.

Du weißt nicht, wo du anfangen sollst? [Deine erste Show in fünf Minuten](#first-show) bringt dich vom ersten Start zu einem Look, den du gespeichert hast. [Schritt für Schritt: häufige Aufgaben](#recipes) hat kurze Anleitungen für die Aufgaben, nach denen am häufigsten gefragt wird. Das [Glossar](#glossary) erklärt Wörter wie Genlock, LTC, NDI oder LUT.

> Tipp: Lies zuerst [Deine erste Show in fünf Minuten](#first-show). Alles danach ist Nachschlagewerk, das du in beliebiger Reihenfolge lesen kannst.

![Das Handbuch-Fenster mit dem Inhalt links und einem Kapitel rechts](manual-window.webp)

## Schreibweisen in diesem Handbuch {#conventions}

Menüpfade stehen als Menü, Eintrag, zum Beispiel heißt Einstellungen, Audio die Seite Audio im Einstellungsfenster. Schaltflächen, Regler und Tabs stehen so, wie sie auf dem Bildschirm erscheinen. Tasten stehen in Code-Schrift, zum Beispiel `Strg+Umschalt+R`. Ein Wert in Code-Schrift ist etwas, das du eintippst, oder ein Dateiname.

Die Hinweise in diesem Handbuch gibt es in drei Arten. Ein Tipp erleichtert die Arbeit, ein Hinweis ergänzt ein Detail, und eine Warnung sagt dir, was dich eine Show kosten kann.

Clip- und Effektnamen bleiben in jeder Sprache englisch, weil sie Namen und keine Sätze sind. Die Namen im deutschen Handbuch folgen der deutschen Oberfläche Wort für Wort.
# Installation und erster Start {#install}

Dieses Kapitel bringt NyrexVJ auf deinen Computer und durch den ersten Start. Es sagt, was du für Windows, macOS und Linux herunterlädst, wie du den Download prüfst, was du tust, wenn das Programm nicht startet, wohin deine Dateien kommen, wie du FFmpeg für Videos einrichtest und wie Updates und ihre farbigen Hinweise funktionieren.

## Windows {#windows}

Lade `NyrexVJ.exe` von der [Releases-Seite](https://github.com/MarlonXDev/NyrexVJ/releases) des Projekts auf GitHub herunter. Es ist eine einzelne Datei und braucht keinen Installer: Leg sie in einen beliebigen Ordner und starte sie. Du brauchst Windows 10 oder neuer (64 Bit) und einen Grafiktreiber mit OpenGL 3.3, sonst nichts. Windows SmartScreen warnt eventuell, weil das Programm nicht signiert ist. Wähle Weitere Informationen und dann Trotzdem ausführen.

Das Release enthält außerdem `NyrexVJ-windows-x64.zip` mit dem Programm, den Changelogs und den Readmes sowie `SHA256SUMS.txt`, siehe [Prüfe deinen Download](#install/install-checksums).

Die Größe der Oberfläche folgt von selbst der Skalierung, die Windows für den Bildschirm einstellt (in Windows unter System, Anzeige, Skalierung: 100, 125, 150, 200 Prozent und so weiter), und sie folgt einer Änderung, wenn du das Fenster auf einen anderen Bildschirm ziehst. Das erste Fenster wird so viel größer, wie die Skalierung und die empfohlene Größe sagen, damit Texte und Knöpfe ihren Platz behalten. Ist das dir noch zu klein oder zu groß, hat Einstellungen, Aussehen, Skalierung zusätzlich den Regler Oberflächengröße (auch `Strg+=`, `Strg+-` und `Strg+0`), und das Kästchen Bildschirmskalierung übernehmen lässt sich ausschalten.

> Hinweis: Das Windows-Programm wird gebaut und seine automatischen Tests laufen auf einem Build-Server durch, aber niemand hat in den Tests des Projekts gesehen, dass `NyrexVJ.exe` auf einem echten Windows-PC startet und zeichnet. Alles, was es nur unter Windows gibt, zum Beispiel Spout, der Windows-Updater und das Anstecken von Bildschirmen im Betrieb, gilt deshalb als nicht ausprobiert. docs/KNOWN_ISSUES.md hat die vollständige Liste der offenen Grenzen.

## Linux {#linux}

Lade `NyrexVJ-linux-x64` herunter und mach die Datei mit `chmod +x NyrexVJ-linux-x64` ausführbar, oder nimm `NyrexVJ-linux-x64.tar.gz`, das das Programm mit den Lizenzen, den Changelogs und einer Liste seiner Bibliotheken enthält. Du brauchst glibc 2.35 oder neuer (Ubuntu 22.04 oder neuer, Debian 12 oder neuer, Fedora oder Arch), eine X11- oder XWayland-Sitzung und einen Grafiktreiber mit OpenGL 3.3. Das Linux-Programm wird ohne eigene Wayland-Unterstützung gebaut, unter Wayland läuft es also über XWayland.

Zum Starten des Programms selbst muss nichts installiert werden. Jede der folgenden Bibliotheken wird erst geladen, wenn du die passende Funktion benutzt. Fehlt eine, ist nur diese Funktion aus, und das Programm sagt dir, welche Datei es nicht gefunden hat.

| Funktion | Was sie braucht |
| --- | --- |
| Ton vom Computer, von einem Mikrofon oder LTC-Timecode | PulseAudio, oder PipeWire mit seinem PulseAudio-Server (`libpulse-simple.so.0`, `libpulse.so.0`) |
| MIDI-Eingang, MIDI-Clock und MTC | ALSA (`libasound.so.2`) |
| Video-Clips, Kameras und Netzwerk-Streams | Die FFmpeg-Bibliotheken, siehe [FFmpeg für Video einrichten](#install/install-ffmpeg) |
| Updates und der FFmpeg-Download | `libcurl.so.4` |
| Ordner und Webseiten öffnen | `xdg-open` |
| NDI | Die NDI-Runtime (`libndi.so.6`, `libndi.so.5` oder `libndi.so`), die nicht zu NyrexVJ gehört |

> Hinweis: Spout, der Weg, das Bild ohne Fensteraufnahme an OBS zu schicken, gibt es nur unter Windows. Nutze unter Linux das Ausgabefenster oder NDI. Auch die Rückmeldung an einen MIDI-Controller (leuchtende Pads, bewegte Fader) gibt es in dieser Version nur unter Windows. NDI wurde nie mit der echten NDI-Runtime ausprobiert.

## macOS {#macos}

Lade `NyrexVJ-macos.zip`, öffne sie und zieh NyrexVJ in den Ordner Programme. Es ist eine App für Macs mit Apple Silicon und mit Intel und braucht macOS 11 (Big Sur) oder neuer. Die FFmpeg-Bibliotheken für Videoclips, Kameras und Aufnahmen stecken in der App, für Video musst du also nichts einrichten.

Die App ist nicht von Apple signiert. Beim ersten Start sagt macOS, dass es die App nicht prüfen kann. Öffne Systemeinstellungen, Datenschutz & Sicherheit, scroll runter zur Meldung über NyrexVJ, wähle Trotzdem öffnen und bestätige. Auf älteren macOS-Versionen macht ein Rechtsklick auf die App und Öffnen dasselbe. Das machst du einmal.

| Funktion | Unter macOS |
| --- | --- |
| Ton von einem Mikrofon oder Interface | Jeder Core-Audio-Eingang. macOS fragt einmal, ob NyrexVJ das Mikrofon benutzen darf |
| Ton anderer Programme (Systemton) | macOS gibt Programmen den Systemton nicht von selbst. Installiere ein Loopback-Gerät wie BlackHole, schick den Ton dorthin und wähle es als Eingang. Sein Name kennzeichnet es als Systemton |
| Clip-Ton und Cue-Ausgang | Jeder Core-Audio-Ausgang |
| MIDI-Eingang, -Ausgang, Clock und MTC | Core MIDI, jeder Port, den macOS zeigt |
| Bild zu und von anderen Programmen | Syphon statt Spout. Per Spout an OBS senden in Einstellungen, Ausgabe sendet per Syphon, und OBS hat die Quelle Syphon Client schon eingebaut. Aus dem Spout-Eingang wird der Syphon-Eingang |
| Video-Dekodierung in Hardware | VideoToolbox |
| Grafik | OpenGL 3.3 oder neuer vom Grafikchip. Gibt es keinen, zum Beispiel in einer virtuellen Maschine, nimmt NyrexVJ den Software-Renderer von macOS, der viel langsamer ist. Das Log sagt, welcher benutzt wird |
| NDI | Die NDI-Runtime oder das NDI SDK for Apple, die nicht zu NyrexVJ gehören |
| Verschlüsselte Zusammenarbeit | OpenSSL 3 aus Homebrew (`brew install openssl@3`) |

Nimm `Cmd`, wo dieses Handbuch `Strg` sagt. Der Datenordner ist `~/Library/Application Support/NyrexVJ`.

> Hinweis: Die macOS-App wird auf den Mac-Build-Maschinen von GitHub gebaut, mit ihren automatischen Tests geprüft und gestartet. Diese Maschinen haben keine echte Grafikkarte, kein Audiogerät und kein MIDI-Gerät. Auf einem echten Mac hat sie noch niemand laufen lassen. Syphon, Core Audio, Core MIDI und das Selbst-Update unter macOS wurden nie mit echten Programmen und Geräten ausprobiert.

## Prüfe deinen Download {#install-checksums}

`SHA256SUMS.txt` auf der Release-Seite hat eine Zeile für jedes Programm, `NyrexVJ.exe`, `NyrexVJ-linux-x64` und `NyrexVJ-macos.zip`: die SHA-256-Summe, zwei Leerzeichen und den Dateinamen. Berechne die Summe deines Downloads und vergleiche sie mit dieser Zeile.

1. Öffne unter Windows PowerShell im Ordner der Datei und führe `Get-FileHash .\NyrexVJ.exe -Algorithm SHA256` aus.
2. Führe unter Linux `sha256sum NyrexVJ-linux-x64` im Ordner der Datei aus.
3. Führe unter macOS im Terminal im Ordner der Datei `shasum -a 256 NyrexVJ-macos.zip` aus.
4. Sind die beiden Summen nicht gleich, lösche die Datei und lade sie neu herunter.

Der Updater macht dieselbe Prüfung von selbst, bevor er etwas installiert. Die Summe zeigt, dass die Datei vollständig und gegenüber der Liste auf derselben Release-Seite unverändert ist. Sie zeigt nicht, wer die Datei veröffentlicht hat. Nimm die Dateien deshalb nur von der Releases-Seite des Projekts.

## Wenn das Programm nicht startet {#install-no-start}

Die meisten Startprobleme kommen vom Grafiktreiber. NyrexVJ braucht ein Fenster mit einem OpenGL-3.3-Core-Kontext. Kann der Treiber keinen liefern, öffnet sich kein Fenster, die Zeile "Could not create a window with an OpenGL 3.3 core context" kommt ins Log und das Programm endet mit dem Exit-Code 1. Das Windows-Programm hat keine Konsole, lies unter Windows also das Log: `nyrexvj.log` im Datenordner, und `nyrexvj.previous.log` ist das vom Lauf davor. Unter Linux erscheinen dieselben Zeilen auch im Terminal, wenn du das Programm von dort startest.

- **Aktualisiere den Grafiktreiber** beim Hersteller deiner Karte. Ein sehr alter oder fehlender Treiber und eine Sitzung ohne 3D-Beschleunigung, zum Beispiel manche Remote-Desktops und virtuelle Maschinen, können OpenGL 3.3 vermissen lassen.
- **Keine Grafikkarte.** Unter Linux reicht der Software-Renderer von Mesa (llvmpipe), um NyrexVJ zu starten, und die automatischen Tests des Projekts laufen darauf. Er zeichnet mit dem Prozessor, nimm für eine Show also eine echte Grafikkarte. Bisher wurde keine echte Grafikkarte mit NyrexVJ ausprobiert.
- **Virenschutz.** Das Programm ist nicht signiert, und manche Virenschutzprogramme misstrauen solchen Dateien. Blockiert deines die Datei oder schiebt sie in Quarantäne, prüfe zuerst die Summe wie oben beschrieben. Stimmt sie, kannst du die Datei in deinem Virenschutz zulassen. Kein Virenschutzprodukt wurde mit NyrexVJ getestet.
- **Das Programm startet und scheitert dann.** Starte es mit `--fresh`, das die gespeicherte Sitzung ignoriert, oder mit `--reset-interface`, das auch das Fensterlayout zurücksetzt. Siehe [Startoptionen](#cli/cli-common).
- **Ein Absturz.** Der nächste Start bietet an, deine Arbeit wiederherzustellen, siehe [Der erste Start](#install/first-start).

## Der erste Start {#first-start}

Beim ersten Start lädt NyrexVJ einen Look namens Neon Club und zeigt das Fenster Willkommen bei NyrexVJ mit einem kurzen Schnellstart und der Liste dessen, was neu ist. Ein Feld oben rechts ändert die Sprache, und Hilfe, Sprache macht dasselbe später. Schließe das Fenster mit Los geht's. Nach jedem Update erscheint das Fenster wieder, jetzt mit dem Namen Was ist neu in NyrexVJ, und die Änderungen der neuen Version sind mit NEU markiert. Öffne es jederzeit über Hilfe, Was ist neu.

Jede Zeile der Liste beginnt mit ihrer Art in Farbe, und eine Legende über der Liste sagt, was jede bedeutet.

| Art | Farbe | Bedeutung |
| --- | --- | --- |
| Neu | Grün | Etwas Neues |
| Änderung | Gelb | Funktioniert jetzt anders |
| Fix | Blau | Ein behobener Fehler |
| Entfernt | Hellrot | Herausgenommen |
| Hinweis | Grau | Grenzen, Tests, Dokumente |

Innerhalb einer Version stehen die Zeilen in dieser Reihenfolge: Neu, Änderung, Fix, Entfernt, Hinweis. Bei deutscher Oberfläche zeigt das Willkommensfenster die deutschen Hinweise mit den deutschen Namen der Arten. Die Hinweise eines Updates unter Einstellungen, Updates nutzen immer die englischen Namen.

Wurde das Programm nicht sauber beendet, lädt der nächste Start die alte Sitzung nicht von selbst. Er öffnet das Fenster Arbeit wiederherstellen. Es sagt, ob ein Absturzbericht geschrieben wurde, und listet die automatischen Sicherungen mit ihrer Zeit. Wähle eine und drücke Auswahl wiederherstellen, oder drücke Neu beginnen, um mit der Standard-Show anzufangen. Gibt es eine ungespeicherte Creator-Szene, bietet es Ungespeicherte Creator-Szene öffnen an. Details kopieren unter Details für Fehlerberichte gibt dir das Ende des Logs, das du einem Fehlerbericht anhängen kannst.

> Tipp: Willst du ohne das Willkommensfenster starten, nutze `--no-welcome`. Willst du die gespeicherte Sitzung einmal ignorieren, nutze `--fresh`. Siehe [Startoptionen](#cli/cli-common).

## Wohin deine Dateien kommen {#install-data}

NyrexVJ legt beim ersten Start seinen Datenordner an. Unter Windows ist das `%APPDATA%\NyrexVJ`, unter macOS `~/Library/Application Support/NyrexVJ`, unter Linux `~/.config/NyrexVJ` oder `$XDG_CONFIG_HOME/NyrexVJ`. Die Variable `NYREXVJ_DATA_DIR` nennt einen anderen Ordner. Darin liegen deine Einstellungen, Presets, deine eigenen Shader und Modelle, Kopien der Bilder und Videos, die du hinzufügst, Aufnahmen und das Log. Datei, Datenordner öffnen öffnet ihn. Updates ersetzen keine Dateien darin. [Dateien und der Datenordner](#files) listet alles auf und zeigt, wie du ihn sicherst.

## FFmpeg für Video einrichten {#install-ffmpeg}

Unter macOS stecken die FFmpeg-Bibliotheken in der App, und dieser Abschnitt gilt dort nicht. Unter Windows und Linux enthält NyrexVJ kein FFmpeg. Es lädt die FFmpeg-Bibliotheken erst im Betrieb, startet und arbeitet also auch ohne sie. Ohne sie gibt es keine Video-Clips, keine Kameras, keine Netzwerk-Streams, keine Aufnahme und keine Umwandlung von DXV-Videos. Bilder, Generatoren, Shader und 3D-Modelle brauchen kein FFmpeg.

Es wird nichts heruntergeladen, bevor du es verlangst. Öffne Einstellungen, Leistung, geh zum Abschnitt FFmpeg und drücke FFmpeg herunterladen und einrichten. NyrexVJ macht dann diese Schritte, jeweils mit Fortschrittsbalken und einer Schaltfläche Abbrechen.

1. Es lädt die Prüfsummenliste des Releases und prüft, dass sie die Datei nennt, die es gleich herunterlädt.
2. Es lädt einen LGPL-Shared-Build von FFmpeg über HTTPS aus den BtbN-Builds auf GitHub herunter. Die Größe ist auf 400 MB begrenzt.
3. Es vergleicht die SHA-256-Summe des Downloads mit der veröffentlichten. Eine andere Summe stoppt die Einrichtung, und nichts wird installiert.
4. Es entpackt nur die fünf Bibliotheken und den Lizenztext in einen temporären Ordner.
5. Es lehnt einen Build ab, der nicht LGPL ist, einen, der als GPL oder Non-free gekennzeichnet ist, und einen, der nicht sagt, was er ist.
6. Es verschiebt die Bibliotheken in den Ordner `ffmpeg` des Datenordners und lädt sie. Einen Neustart brauchst du nicht.

Fehlt FFmpeg, kann im Fenster eine Karte namens FFmpeg fehlt erscheinen. FFmpeg einrichten öffnet den Abschnitt, und Jetzt nicht blendet die Karte dauerhaft aus. Der Abschnitt zeigt für FFmpeg-Bibliotheken, DXV-Decoder, HAP-Encoder und QuickTime-(MOV-)Schreiber, ob jedes Funktioniert oder Fehlt, dazu die Version, die Lizenz und woher es geladen wurde. Erneut prüfen schaut noch einmal nach, FFmpeg-Ordner öffnen öffnet den Ordner, und Von Hand einrichten erklärt, wie du einen selbst gewählten Build dorthin kopierst. Ein FFmpeg, das schon auf deinem Computer liegt, wird nie verändert. Lösche den Ordner `ffmpeg` im Datenordner, und NyrexVJ verhält sich, als wäre FFmpeg nie eingerichtet worden.

> Hinweis: Die Prüfsumme beweist, dass die Datei die ist, die auf dieser Release-Seite veröffentlicht wurde. Sie beweist nicht, dass der Herausgeber ehrlich ist, und die Builds sind nicht signiert. Ist dir das wichtig, nimm Von Hand einrichten mit einem Build, den du selbst geprüft hast. Der Download wurde nur unter Linux ausprobiert. Der Windows-Download und das Laden der DLLs unter Windows liefen nie. Mehr dazu in docs/FFMPEG.md und unter [FFmpeg](#video/ffmpeg) im Video-Kapitel.

## Updates {#updates-intro}

NyrexVJ prüft beim Start GitHub, weil Beim Start nach Updates suchen standardmäßig an ist, und Updates automatisch herunterladen ist es auch. Gibt es eine neuere Version, wird sie im Hintergrund geladen und vorbereitet, und oben rechts erscheint eine Karte: Update verfügbar für einen Moment, Update wird geladen mit einem Balken, dann Update installiert mit Jetzt neu starten und Später. Später verkleinert die Karte zu einem kleinen Abzeichen, Update bereit, das bis zum Neustart bleibt. Die Statusleiste zeigt rechts Update verfügbar oder Update bereit. Der Download wird nur installiert, wenn seine SHA-256-Summe zu der in `SHA256SUMS.txt` des Releases passt und die Datei wirklich ein Programm für dein System ist. Ein Release ohne diese Liste wird nicht installiert.

Einstellungen, Updates hat die Optionen. Kanal bietet Neuester Build (jeder Commit), das ist der Standard und folgt jedem Commit auf dem Hauptzweig, und Stabile Releases, das den veröffentlichten Releases folgt. Ist Updates automatisch herunterladen aus, bietet die Karte Herunterladen und installieren an. Jetzt prüfen und Hilfe, Nach Updates suchen starten sofort eine Prüfung. Gibt es ein Update, zeigt der Teil Status seine Hinweise in den farbigen Arten von oben, immer mit den englischen Namen. Schlägt der Download fehl, führt Download-Seite öffnen zur Release-Seite deines Kanals, und die Meldung sagt, warum.

Unter Linux ersetzt der Updater die laufende Datei `NyrexVJ-linux-x64` an Ort und Stelle und braucht `libcurl.so.4`. Ohne sie sagt die Seite, dass automatische Updates auf diesem System nicht verfügbar sind. Unter macOS lädt er `NyrexVJ-macos.zip`, entpackt sie neben der App und tauscht die ganze `NyrexVJ.app` aus; die App muss dafür in einem Ordner liegen, in den du schreiben darfst, etwa Programme. Die Updater von Windows und macOS wurden nicht ausprobiert.

Du kannst auf eine ältere Version zurückgehen und später wieder vor: Einstellungen, Updates, Versionen. Drücke Versionsliste laden. Die Liste beginnt mit dem neuesten Build, danach folgt jede fertige Version von der neuesten zur ältesten, und die Version, die gerade läuft, ist als aktuell markiert. Wähle eine aus und drücke den Knopf darunter: Zurück auf Version mit der Nummer, Auf Version mit der Nummer wechseln oder Neuesten Build installieren. NyrexVJ kopiert vorher `settings.json` nach `settings.before-<Version>.json` im Datenordner, damit du deine Einstellungen von Hand zurückholen kannst. Schlägt die Kopie fehl, wird nichts gewechselt. Danach wird die Programmdatei wie bei einem Update ausgetauscht, und Jetzt neu starten startet die gewählte Version. Gehst du zurück, wird die automatische Update-Suche ausgeschaltet, weil sich die ältere Version sonst sofort wieder auf die neueste aktualisieren würde. Um wieder die neueste Version zu bekommen, schalte die Suche unter Updates wieder ein, drücke Jetzt prüfen oder wähle in der Liste den neuesten Build. Ein Update berührt deinen Datenordner nicht, aber eine ältere Version liest Dateien einer neueren nur so weit, wie sie sie kennt. Jede Version hat ein Release auf der Releases-Seite von GitHub mit dem Programm, den Prüfsummen und dem Änderungsprotokoll; die Liste liest diese Releases und installiert eine Version nur, wenn ihre SHA-256-Summe stimmt.

> Tipp: Wähle für eine Show Stabile Releases und aktualisiere zu Hause, einen Tag vorher, nicht im Veranstaltungsort. Neuester Build ändert sich mit jedem Commit.

> Warnung: Starte für ein Update nicht mitten in einer Show neu. Die Karte wartet auf dich, und Später gibt es nicht ohne Grund.
# Das Fenster im Überblick {#tour}

Dieses Kapitel benennt jedes Fenster, jeden Tab und jedes Menü des Hauptfensters so, wie es beim ersten Start aussieht, damit sich der Rest des Handbuchs darauf beziehen kann. Am Ende steht eine Liste aller Menüeinträge und dessen, was sie tun.

## Die Menüleiste {#menu-bar}

Die Menüleiste oben hat neun Einträge. Die Tabelle gibt den Kern jedes Eintrags wieder. Jeder Eintrag einzeln steht unter [Jeder Menüeintrag](#tour/menu-reference).

| Menü | Was drin ist |
| --- | --- |
| Datei | Leer anfangen, einen Look als Preset speichern, Show-Pakete, der ResoPort-Import, Community-Pakete, der Datenordner und Beenden |
| Bearbeiten | Rückgängig, Wiederherstellen, Kopieren und Einfügen |
| Ansicht | Arbeitsbereiche, Fenster ein- und ausblenden, die Fensteranordnung zurücksetzen, Oberflächengröße, Hoher Kontrast, Tastaturbedienung und die Statusleiste |
| Ausgabe | Ausgabefenster und Vollbild, Mapping, Routing, Hot-Standby, Pixel-Mapping, die Bühnenwerkzeuge, Aufnahme, Netzwerk-Ausgabe, Offline-Render, Zusammenarbeit, Spout und NDI |
| Audio | Die Audioquelle |
| Zeitleiste | Die Show-Zeitleiste ausführen, anzeigen und platzieren, und die Fenster, die dazugehören |
| Einstellungen | Kein Menü: ein einzelner Eintrag, der das Einstellungsfenster öffnet |
| Creator | Der Clip Creator, 3D-Szenen, Vorlagen, der Shader-Editor, Text und Partikel, Effektketten und der Node-Effekt-Editor |
| Hilfe | Das Handbuch, Was ist neu, Links, Sprache und Nach Updates suchen |

![Das Hauptfenster von NyrexVJ mit dem Clip-Raster, den Deck-Knöpfen und der Transportleiste oben und Ausgabe, Vorschau, Master und Layer, Clip und Trigger und dem Browser darunter](main-window.webp)

## Jedes Fenster und wo es startet {#all-windows}

Alle sind normale Fenster. Du kannst sie ziehen, andocken und als Tabs stapeln. Die Tabelle zeigt die Anordnung, die du beim ersten Start und nach Ansicht, Fensteranordnung zurücksetzen bekommst.

| Fenster | Wo es startet | Was drin ist |
| --- | --- | --- |
| Deck | Oben, über die ganze Breite | Das Clip-Raster, die Deck-Tabs und die Transportleiste |
| Ausgabe | Unten links, über Vorschau | Das fertige Bild mit Größe, Bildrate und BPM |
| Vorschau | Unten links, unter Ausgabe | Die gewählte Zelle, bevor du sie abspielst |
| Master | Unten Mitte, Tab neben Ebene | Das ganze Bild: Pegel, Blackout, Auflösung und die Bereiche darunter |
| Ebene | Unten Mitte, Tab neben Master | Die Einstellungen des gewählten Layers |
| Clip | Unten Mitte, Tab neben Trigger | Der Clip der gewählten Zelle |
| Trigger | Unten Mitte, Tab neben Clip | Clip-Start, Übergang, Beat-Raster und Tempo |
| Browser | Rechts, mit den Tabs Presets und Bibliothek | Werks-Looks, deine Presets, Clips, Effekte und Dateien |
| Audio | Rechts, ein eigener Tab | Spektrum, Anzeigen, erkanntes Tempo und Analyse |
| Status | Rechts, ein eigener Tab | Fünf Abschnitte: Master-Pegel (der Pegel-Regler, der Pegel in dB und Blackout), Audio-Eingang (die Audioquelle und eine Pegelanzeige), Netzwerk (die Schalter für NDI und Spout und der Zustand des Netzwerk-Syncs), MIDI (das Gerät, sein Zustand und die letzte Nachricht) und OSC (der Schalter zum Empfangen, sein Zustand und die letzte Nachricht) |

## Die Transportleiste {#transport-bar}

Die zwei Zeilen direkt unter dem Clip-Raster enthalten, was du in jedem Moment brauchst. Die erste Zeile hat die Deck-Tabs. Jedes benutzte Deck hat einen Tab mit seinem Namen, mindestens 112 Punkte breit mit dem Namen in der Mitte, das gewählte Deck leuchtet, und ein Plus-Knopf legt das nächste freie Deck an. Ein leeres Deck hat keinen Tab. Die Knöpfe < und > wechseln zum vorherigen und zum nächsten benutzten Deck, und ein Rechtsklick auf einen Tab öffnet Umbenennen..., Aktuelles Deck hierher kopieren, Mit Werks-Look füllen, Deck leeren und Deck entfernen. Passen die Tabs nicht in die Breite des Fensters, werden sie zu einem Knopf, zum Beispiel Deck 3, der die Liste aller 16 Decks öffnet. Im Modus Hoher Kontrast werden die Tabs zu den nummerierten Knöpfen 1 bis 16 hinter dem Wort Decks. Siehe [Mit Decks arbeiten](#decks/deck-menu).

Die zweite Zeile hat das BPM-Feld, das von 40 bis 240 geht. Die Knöpfe - und + ändern das Tempo um 1, und /2 und x2 halbieren und verdoppeln es. Tap setzt das Tempo, wenn du im Takt der Musik drückst, und Leertaste macht dasselbe. Neu sync beginnt die Beat-Zählung wieder bei 1. Abspielen lässt die Tempo-Clock und alle Clip-Bewegung laufen, Pause friert sie ein, und Stopp hält an und beginnt die Beat-Zählung wieder bei 1. Die Beat-Anzeige zeigt Beat 3/4 für den Beat im Takt, ein Segment für jeden Beat des Takts und die Position innerhalb des Beats als Phase. In einem breiten Fenster hat die Zeile außerdem Übergang, Beat-Sync und Auto-Wechsel, dieselben Schalter wie im Trigger-Fenster. Eine dünne Linie am unteren Rand des Deck-Fensters zeigt, wie weit ein Deck-Übergang ist. In einem schmalen Fenster fallen diese Teile nacheinander weg: zuerst Übergang, Beat-Sync und Auto-Wechsel, dann die Beat-Anzeige, /2 und x2 und Neu sync. Siehe [Die Transportleiste](#decks/transport-bar).

![Die Transportleiste mit den Deck-Knöpfen, den Tempo-Reglern, Abspielen, Pause und Stopp und der Beat-Anzeige](transport-bar.webp)

## Das Deck-Fenster {#deck-window}

Das große Fenster oben quer ist das Deck-Fenster. Es hat keinen eigenen Reiterstreifen, das Raster beginnt also direkt unter der Menüleiste. Es enthält das Clip-Raster mit anfangs 8 Spalten und 4 Layern (bis zu 32 Spalten und 16 Layer, siehe [Größere Raster](#clip-grid/grid-size)) und direkt unter dem Raster die Deck-Tabs und die Transportleiste. Die oberste Zeile hat die Knöpfe Spalte 1 bis Spalte 8, und ein Klick auf einen spielt die ganze Spalte. Layer 4 ist die oberste Zeile des Rasters und Layer 1 die unterste. Vor jeder Layer-Zeile steht die Layer-Leiste: ein schmaler Block mit dem Layer-Kürzel (es wird mintgrün, wenn der Layer gewählt ist) und dem Mischmodus in einer Zeile, darunter den Knöpfen X (stoppt den Clip), B (Bypass) und S (Solo), den Knöpfen für den vorherigen und den nächsten Clip und drei senkrechten Fadern M, A und V mit einem farbigen Buchstabenfeld oben (grau, rosa, grün). Unter den Fadern setzen die zwei Knöpfe A und B den Crossfader-Bus; ein Klick auf den leuchtenden stellt wieder Neutral ein. Über dem obersten Layer sitzt die Kompositionszeile mit den Knöpfen und Fadern für das ganze Bild. Die Leiste zeigt kein Bild des Layers, so behält das Raster den Platz. Siehe [Die Layer-Leiste neben dem Raster](#clip-grid/layer-row).

Die grauen Bänder in den Fenstern (Audio-Reaktivität, Effekte, Farbkorrektur und die anderen) klappen mit einem Klick zu und auf, und die Tabs jedes Fensters sind mindestens 72 Punkte breit, der Name steht in der Mitte. Alles, was du live spielst, beginnt hier. Siehe [Das Clip-Raster](#clip-grid) und [Decks und Übergänge](#decks).

## Vorschau und Ausgabe {#preview-output}

In der Reihe unter dem Raster findest du links zwei Fenster mit einem Bild, Ausgabe oben und Vorschau unten. Das Fenster Ausgabe zeigt das fertige Bild genau so, wie es NyrexVJ verlässt, mit Größe, Bildrate und Tempo. Das Fenster Vorschau zeigt die gewählte Zelle. Ein Klick auf eine Zelle spielt sie ab und wählt sie. Strg+Klick wählt sie nur, dann zeigt die Vorschau sie, ohne sie abzuspielen, und der Knopf Jetzt abspielen spielt sie ab. Eine Zelle, die schon läuft, ist mit Live markiert. Die Liste daneben schaltet das Gizmo (Gizmo aus, Clip-Gizmo, Ebenen-Gizmo), mit dem du das Bild durch Ziehen bewegst.

## Layer, Clip und Master {#layer-clip-master}

Neben den beiden Bildern liegen die Fenster, die zusammengehören. Master und Ebene teilen sich eine Tab-Leiste, Clip und Trigger die nächste. Das Fenster Ebene enthält die Einstellungen des gewählten Layers, etwa Deckkraft, Mischmodus, Audio-Reaktivität und Effekte. Das Clip-Fenster zeigt den Clip der gewählten Zelle und seine Regler. Das Master-Fenster wirkt auf das fertige Bild: Pegel, Blackout, Auflösung und die Bereiche Mixer, Gruppen, Farbkorrektur, Audio-Reaktivität, Makros und LFOs, Effekte und Transformation. Sie sind in [Layer und Mischmodi](#layers), [Das Clip-Fenster](#clip-window) und [Das Master-Fenster](#master) beschrieben.

## Das Trigger-Fenster {#trigger-window}

Das Trigger-Fenster ist der zweite Tab neben Clip. Unter Clip-Start steht die Quantisierung, die bestimmt, wann ein Start passiert. Unter Übergang stehen Typ, Beat-Sync, Länge und Auto-Wechsel. Unter Beat-Raster stehen Schläge pro Takt, Verschieben, Auf Schlag einrasten und Takt beginnt hier. Läuft eine Audioquelle, steht dort auch Tempo mit BPM mit Audio synchronisieren. Siehe [Auf dem Beat starten](#clip-grid/quantize), [Übergänge](#decks/transitions) und [Das Beat-Raster](#modulation/beat-grid).

## Das Audio-Fenster {#audio-window}

Das Audio-Fenster ist ein Tab im rechten Block. Es zeigt das Live-Spektrum, die Anzeigen für Bass, Mitten, Höhen und Pegel, einen Punkt, der mit dem Kick aufleuchtet, das erkannte Tempo mit einem Knopf Verwenden, BPM mit Audio synchronisieren und die Analyse-Einstellungen Verstärkung, Glättung und Beat-Schwelle. Die Liste der Quellen enthält es nicht. Die Quelle wählst du im Tab Audio-Eingang, im Menü Audio oder unter Einstellungen, Audio. Siehe [Audio und Musik](#audio).

## Der Browser {#browser-window}

Der Browser unten rechts hat zwei eigene Tabs. Presets enthält die Werks-Looks und deine eigenen Looks, und Bibliothek enthält alle Clips, Effekte und Dateien, die du nutzen kannst. Siehe [Presets und Sitzungen](#presets) und [Die Bibliothek](#library).

## Das Status-Fenster {#status-window}

Die Reiterleiste der rechten Spalte hat drei Reiter: Browser, Audio und Status. Das Status-Fenster zeigt den Zustand auf einen Blick in fünf Abschnitten, die du wie die Bänder in anderen Bereichen einklappen kannst. Master-Pegel hat den Pegel-Regler, den Pegel in dB und Blackout. Audio-Eingang hat die Quelle, Geräte aktualisieren und eine Pegelanzeige. Netzwerk hat die Schalter für NDI und Spout und den Zustand des Netzwerk-Syncs, mit einem Knopf zu dessen Einstellungen; MIDI zeigt das Gerät, seinen Zustand und die letzte Nachricht; OSC hat den Schalter zum Empfangen und zeigt seinen Zustand und die letzte Nachricht. Das Fenster ist ein Fenster wie alle anderen, du kannst also seinen Reiter herausziehen und hinlegen, wohin du willst, zum Beispiel unter die Bilder. Alle Optionen stehen weiterhin unter Einstellungen. Vor 0.104.0 waren diese fünf Abschnitte fünf einzelne Reiter. Die Fensteranordnung wird in einer neuen Datei gespeichert, du siehst die neue Aufteilung also einmal nach dem Update; ein Arbeitsbereich, den du früher gespeichert hast, behält seine alte Aufteilung, und das Status-Fenster schwebt darin, bis du es platzierst.

![Das Status-Fenster mit den Abschnitten Master-Pegel, Audio-Eingang, Netzwerk, MIDI und OSC](status-window.webp)

## Die Statusleiste {#status-bar}

Die Leiste unten zeigt von links nach rechts:

- Die Bildrate, grün, solange sie das Budget hält, und orange, wenn sie darunter liegt.
- Ein Warn-Zeichen, wenn das Programm dir etwas zu sagen hat, falls Warnungen in der Statusleiste zeigen unter Einstellungen, Leistung an ist.
- Die Prozessor- und Grafikzeit in Millisekunden, falls Zeiten in der Statusleiste zeigen unter Einstellungen, Leistung an ist.
- Die Größe des Bildes, das Tempo, das aktuelle Deck mit seinem Namen und den Fortschritt eines Deck-Übergangs, solange einer läuft.
- Den Zustand des Audios: Aus, Kein Signal oder ein kleiner Pegelbalken mit dem Namen der Quelle.
- Während einer Aufnahme REC mit der Zeit und den verworfenen Bildern, und während eine Netzwerk-Ausgabe läuft ihren Zustand.
- Spout, wenn Spout sendet, und wie viele Ausgabefenster offen sind oder ob die Ausgabe im Vollbild ist. Fehlt der Bildschirm einer Ausgabe, erscheint eine Warnung.
- Rechts die Version und den Build von NyrexVJ und, wenn es eins gibt, Update verfügbar oder Update bereit.

Du kannst die Leiste mit Ansicht, Statusleiste anzeigen oder unter Einstellungen, Aussehen ausblenden.

## Fenster verschieben {#layout}

Alle Fenster lassen sich am Titel ziehen, nebeneinander andocken, als Tabs stapeln oder frei schwebend herausziehen. NyrexVJ merkt sich die Anordnung. Benannte Anordnungen kannst du als Arbeitsbereiche behalten und im Menü Ansicht wechseln. Wenn du ein Fenster verlierst oder die Anordnung durcheinander ist, nutze Ansicht, Fensteranordnung zurücksetzen. Die Zeitleiste öffnest du über Zeitleiste, Fenster der Show-Zeitleiste anzeigen, zuerst als Fenster, das über den anderen schwebt. Zeitleiste, Zeitleiste platzieren dockt sie unten oder rechts am Hauptfenster an oder lässt sie wieder frei schweben. Die Größe der ganzen Oberfläche, ihr Kontrast und ihre Farben stehen unter Einstellungen, Aussehen; alles ist erklärt unter [Oberfläche, Arbeitsbereiche und Barrierefreiheit](#interface).

## Jeder Menüeintrag {#menu-reference}

Das ist die vollständige Liste, Menü für Menü, in der Reihenfolge, in der du sie siehst. Ein Haken vor einem Eintrag heißt, dass sein Fenster offen oder sein Schalter an ist. Ein ausgegrauter Eintrag lässt sich im Moment nicht benutzen, zum Beispiel Vollbild, solange kein Ausgabefenster offen ist.

### Datei {#menu-file}

| Eintrag | Was er tut |
| --- | --- |
| Neue leere Komposition | Ersetzt die offene Komposition durch eine leere. Bearbeiten, Rückgängig holt die alte zurück. |
| Als Preset speichern... | Öffnet den Tab Presets des Browsers, wo du einen Namen eintippst und speicherst. Siehe [Eigene Presets](#presets/own-presets). |
| Show-Paket exportieren... | Öffnet das Fenster Show-Paket auf dem Tab Exportieren. Siehe [Show-Pakete](#presets/show-packages). |
| Show-Paket importieren... | Öffnet das Fenster Show-Paket auf dem Tab Importieren. |
| Resolume-Komposition importieren (ResoPort)... | Öffnet das Fenster Resolume-Import (ResoPort). Siehe [Import aus Resolume (ResoPort)](#presets/resoport). |
| Community-Paket installieren... | Öffnet das Fenster Community-Pakete auf dem Tab Installieren. Siehe [Community-Pakete](#presets/community-packages). |
| Community-Pakete... | Öffnet das Fenster Community-Pakete auf dem Tab Installiert. |
| Datenordner öffnen | Zeigt den Datenordner mit deinen Presets, Medien und Einstellungen im Dateimanager. Siehe [Wo er liegt](#files/data-where). |
| Beenden | Schließt NyrexVJ. |

### Bearbeiten {#menu-edit}

| Eintrag | Was er tut |
| --- | --- |
| Rückgängig | Nimmt die letzte Änderung an der Komposition zurück. Siehe [Rückgängig und Wiederherstellen](#presets/undo). |
| Wiederherstellen | Bringt zurück, was Rückgängig zurückgenommen hat. |
| Kopieren | Kopiert die gewählte Zelle, den gewählten Layer oder Effekt. Siehe [Kopieren, einfügen und die Reihenfolge ändern](#presets/clipboard). |
| Einfügen | Fügt ein, was du kopiert hast. Ausgegraut, wenn nichts einzufügen ist. |

### Ansicht {#menu-view}

| Eintrag | Was er tut |
| --- | --- |
| Arbeitsbereiche | Ein Untermenü mit deinen gespeicherten Anordnungen, Aktuelle Anordnung speichern unter... und Arbeitsbereiche verwalten.... Siehe [Arbeitsbereiche](#interface/workspaces). |
| Fenster | Ein Untermenü mit einem Haken für jedes der 10 Hauptfenster und Alle Fenster einblenden. Blende ein Fenster aus, um mit weniger Fenstern zu arbeiten. |
| Fensteranordnung zurücksetzen | Stellt jedes Fenster an den Standardplatz aus der Tabelle oben zurück und blendet jedes Fenster ein. |
| Hoher Kontrast | Schaltet auf den Look mit hohem Kontrast. |
| Tastaturbedienung | Lässt dich mit der Tastatur durch die Bedienelemente gehen. |
| Statusleiste anzeigen | Zeigt oder versteckt die Statusleiste unten. |

### Ausgabe {#menu-output}

| Eintrag | Was er tut |
| --- | --- |
| Ausgabefenster öffnen / Ausgabefenster schließen | Ein Eintrag, der seinen Namen wechselt. Er öffnet die Ausgabefenster oder schließt sie, wenn eins offen ist. Siehe [Ausgabefenster](#outputs/output-windows). |
| Vollbild | Schaltet die offenen Ausgabefenster auf Vollbild und zurück. Die Taste F11 tut dasselbe und öffnet die Fenster zuerst, wenn keins offen ist. |
| Ausgänge und Mapping... | Öffnet Einstellungen, Ausgabe mit den Ausgängen, Slices, Warp und Überblendung. Siehe [Ausgänge, Mapping und OBS](#outputs). |
| Video-Routing... | Öffnet das Fenster Video-Routing. Siehe [Video-Routing](#outputs/video-routing). |
| Hot-Standby... | Öffnet das Fenster Hot-Standby. Siehe [Hot-Standby: ein Reserve-PC, der übernimmt](#sync/sync-failover). |
| Pixel-Mapping... | Öffnet das Fenster Pixel-Mapping. Siehe [LED-Pixel-Mapping](#stage/pixelmap). |
| Bühnen-Simulator... | Öffnet den Bühnen-Simulator. Siehe [Bühnen-Simulator](#stage/stagesim). |
| VRChat-Bühnenwerkzeug ... | Öffnet das VRChat-Bühnenwerkzeug. Siehe [VRChat-Bühnenwerkzeug](#stage/vrchat-toolkit). |
| Aufnahme starten / Aufnahme beenden | Startet oder beendet eine Aufnahme des fertigen Bildes. `Strg+Umschalt+R` tut dasselbe. Siehe [Starten und beenden](#recording/record-start). |
| Aufnahme-Einstellungen... | Öffnet Einstellungen, Aufnahme. |
| Netzwerk-Ausgabe starten / Netzwerk-Ausgabe beenden | Startet oder beendet den Stream zu einem anderen Computer oder einem Server. Ausgegraut, bis eine Adresse eingetragen ist. Siehe [Netzwerk-Ausgabe: SRT und RTSP](#live-sources/network-output). |
| Einstellungen der Netzwerk-Ausgabe... | Öffnet Einstellungen, Ausgabe, wo die Adresse eingetragen wird. |
| Schnappschuss als Clip | Speichert das Bild, das hinausgeht, als Bild-Clip und legt es in den ausgewählten Layer. Siehe [Schnappschuss als Clip](#recording/snapshot). |
| Offline-Render ... | Öffnet das Fenster Offline-Render. Siehe [Offline-Render](#recording/record-offline). |
| Zusammenarbeit... | Öffnet das Fenster Zusammenarbeit. Siehe [Zusammenarbeit: gemeinsam an einem Projekt arbeiten](#sync/sync-collab). |
| Per Spout an OBS senden | Startet oder beendet Spout, mit dem Sender-Namen aus Einstellungen, Ausgabe. Ausgegraut, wo Spout nicht verfügbar ist. Siehe [Das Bild an OBS schicken](#outputs/obs). |
| Über NDI senden | Startet oder beendet den NDI-Sender. Er braucht die NDI-Runtime und sagt es, wenn sie fehlt. Siehe [NDI pro Ausgang](#outputs/ndi-output). |

### Audio {#menu-audio}

| Eintrag | Was er tut |
| --- | --- |
| Aus | Schaltet die Audio-Analyse aus. Clips und Effekte folgen dann der BPM-Clock. |
| Demo-Signal | Nutzt das eigene Signal des Programms, das sich mit dem Beat bewegt. |
| Systemaudio: und Eingang: mit einem Gerätenamen | Ein Eintrag pro gefundenem Gerät. Systemaudio hört mit, was dein PC abspielt, Eingang ist ein Mikrofon, ein Line-In oder ein Audio-Interface. |
| Geräte aktualisieren | Sucht noch einmal nach Audiogeräten. Siehe [Eine Quelle wählen](#audio/sources). |

### Zeitleiste {#menu-timeline}

| Eintrag | Was er tut |
| --- | --- |
| Zeitleiste ausführen | Der Hauptschalter der Show-Zeitleiste. Anfangs ist er aus. Siehe [Einschalten](#timeline/timeline-on). |
| Fenster der Show-Zeitleiste anzeigen | Zeigt oder versteckt das Zeitleisten-Fenster. |
| Zeitleiste platzieren | Ein Untermenü: Unten andocken, Rechts andocken und Als frei schwebendes Fenster. |
| Show-Notizen... | Öffnet ein Textfenster für Notizen, die mit der Komposition gespeichert werden. Siehe [Show-Notizen](#timeline/show-notes). |
| Clip-Uhr... | Öffnet eine große Uhr mit der Zeit des Clips auf einem Layer. Siehe [Clip-Uhr](#timeline/clip-clock). |
| Dashboard... | Öffnet das Dashboard, eine Reihe von Reglern mit Kurven. Siehe [Dashboard: Regler mit Kurven](#modulation/dashboard). |
| Clip-Ton... | Öffnet das Fenster Clip-Ton. Siehe [Clip-Ton](#video/clip-sound). |
| Medienverwaltung... | Öffnet die Medienverwaltung. Siehe [Medienverwaltung](#video/media-manager). |
| Ereignis-Automatik... | Öffnet das Fenster mit Regeln, die auf Ereignisse reagieren. Siehe [Ereignis-Automatik](#timeline/timeline-events). |
| DJ-Show-Automation... | Öffnet das Fenster DJ-Show-Automation. Siehe [DJ-Show-Automation](#timeline/timeline-dj-show). |
| Timecode... | Öffnet eine große Timecode-Anzeige. Siehe [Fenster für die Show](#new-131/new-131-windows). |
| Pegelanzeige... | Öffnet eine Anzeige für Pegel, Bass, Mitten und Höhen der Musik mit Spitzenwert. |
| Rückgängig-Schritte... | Öffnet einen Regler, der mehrere Schritte auf einmal zurück oder vor geht. |
| Check vor der Show... | Öffnet eine Liste, die vor der Show Mediendateien, Ausgaben, Audioeingang, Timecode, Speicherplatz und Bildrate prüft. |
| QR-Code erstellen... | Macht aus einem Link oder Text ein QR-Code-Bild im Medien-Ordner. Siehe [Fenster für die Show](#new-131/new-131-windows). |
| Multiview... | Zeigt Programm, Vorschau und jeden Layer nebeneinander. |
| Auf die Ausgabe zeichnen... | Öffnet eine Fläche, auf der du mit der Maus über die Ausgabe zeichnest. Siehe [Fenster für die Show](#new-131/new-131-windows). |
| Scopes... | Öffnet Histogramm, Vektorskop und Wellenform der Ausgabe oder eines Layers. |
| Showplan... | Öffnet den Plan der Spalten mit ihren geplanten Zeiten. Siehe [Raster, Zellen und Spalten](#new-131/new-131-grid). |
| Clip in allen Decks finden... | Durchsucht die Clips aller Decks. |
| Aktion finden... | Öffnet eine Suche nach Fenstern und Steuerungen (Strg+Umschalt+P). |
| Oberfläche sperren... | Sperrt Maus und Tastatur mit einer PIN, bis sie wieder eingegeben wird. |
| Showübersicht exportieren | Schreibt Decks, Clips und Notizen als HTML- und CSV-Datei. |
| Zeitleiste abspielen / Zeitleiste pausieren | Spielt die Zeitleiste ab oder pausiert sie, während sie läuft. Ausgegraut, wenn Zeitleiste ausführen nicht an ist. |
| Zeitleiste stoppen | Stoppt die Zeitleiste. Ausgegraut, wenn Zeitleiste ausführen nicht an ist. |
| Handeingriffe freigeben | Lässt die Zeitleiste die Werte wieder übernehmen, die du von Hand bewegt hast. Ausgegraut, wenn es keine gibt. Siehe [Position, Schleife und Handeingriffe](#timeline/timeline-position). |

### Einstellungen {#menu-settings}

Einstellungen ist ein einzelner Eintrag und hat keine Liste darunter. Er öffnet das Einstellungsfenster, so wie `Strg+,` es tut. Das Fenster hat 13 Seiten: Allgemein, Aussehen, Audio, Ausgabe, Aufnahme, Steuerung, Bühne, Sync, Updates, Tastenkürzel, Leistung, Plugins und Info. Siehe [Einstellungen im Überblick](#settings).

### Creator {#menu-creator}

| Eintrag | Was er tut |
| --- | --- |
| Clip Creator öffnen | Öffnet den Clip Creator. Siehe [Der Clip Creator](#creator). |
| Neue 3D-Szene | Öffnet den Clip Creator mit einer neuen, leeren Szene. |
| Mit einer Vorlage starten | Ein Untermenü mit den Vorlagen. Ein Klick öffnet den Clip Creator mit dieser Vorlage. |
| Shader-Editor... | Öffnet den Shader-Editor. Siehe [Der Shader-Editor](#shaders/shader-editor). |
| Text und Partikel... | Öffnet das Fenster für Text- und Partikel-Clips. Siehe [Das Fenster](#generators/generators-window). |
| Effektketten... | Öffnet das Fenster für Effektketten. Siehe [Effektketten](#generators/effect-chains). |
| Szenen-Ordner öffnen | Zeigt den Ordner mit deinen 3D-Szenen im Dateimanager. |
| Node-Effekt-Editor | Öffnet den Node-Effekt-Editor. Siehe [Der Node-Effekt-Editor](#nodes). |
| Ordner der Node-Effekte öffnen | Zeigt den Ordner mit deinen Node-Effekten im Dateimanager. |

### Hilfe {#menu-help}

| Eintrag | Was er tut |
| --- | --- |
| Handbuch | Öffnet oder schließt dieses Handbuch. Die Taste ist `F1`. |
| Was ist neu | Öffnet das Willkommensfenster mit allem, was neu ist. |
| NyrexVJ auf GitHub | Öffnet die Projektseite in deinem Browser. |
| Releases | Öffnet die Seite mit allen Releases in deinem Browser. |
| Sprache | Ein Untermenü mit den Sprachen der Oberfläche. Siehe [Sprachen](#languages). |
| Nach Updates suchen | Sucht jetzt nach einer neuen Version. Ausgegraut, solange das Programm schon mit einem Update beschäftigt ist. Siehe [Updates](#install/updates-intro). |
# Deine erste Show in fünf Minuten {#first-show}

Dieses Kapitel führt dich in neun kurzen Schritten vom ersten Start zu einem Bild, das deiner Musik folgt und an OBS oder in ein Vollbildfenster geht. Die späteren Kapitel erklären jeden Schritt genauer.

## Schritt für Schritt {#first-steps}

Jedes Fenster und jedes Menü in diesen Schritten ist in [Das Fenster im Überblick](#tour) benannt.

1. Starte NyrexVJ. Beim ersten Start ist ein Look namens Neon Club geladen, du siehst also sofort ein Bild. Ein Willkommensfenster öffnet sich darüber. Schließ es, wenn du die Neuigkeiten gelesen hast.
2. Klick auf eine Zelle im Clip-Raster. Der Clip läuft auf seinem Layer. Mit den Tasten `1` bis `8` startest du ganze Spalten.
3. Öffne im Block rechts den Tab Status und sieh dir den Abschnitt Audio-Eingang an. Öffne die Liste Audioquelle und wähle unter Systemaudio das Gerät, auf dem deine Musik läuft. Starte dein DJ-Programm oder einen Player, öffne dann den Tab Audio und sieh zu, wie sich die Anzeigen Bass, Mitten, Höhen und Pegel bewegen. Keine Musik zur Hand? Wähle in derselben Liste Demo-Signal.
4. Öffne den Tab Bibliothek des Browsers, wechsel zu Effekte und klick auf einen Effekt. Er kommt in den ersten freien Slot des gewählten Layers. Beweg seine Regler und sieh zu, wie sich das Bild verändert.
5. Öffne das Fenster Ebene. Öffne im Bereich Audio-Reaktivität die erste Liste einer Zeile und wähle Bass, öffne die zweite Liste und wähle Skalierung oder Helligkeit, und zieh dann den Regler nach rechts. Das Bild atmet jetzt mit deiner Kick.
6. Drück ein paar Mal `Leertaste` im Takt deiner Musik. Das ist das Tap-Tempo. Das BPM-Feld ändert sich, und alles, was dem Beat folgt, folgt jetzt deinem Tempo.
7. Öffne den Tab Presets des Browsers und klick auf einen anderen Werks-Look. Er wird ins aktuelle Deck geladen. Klick auf einen anderen Deck-Tab unter dem Raster, um in ein anderes Deck zu gleiten.
8. Schick das Bild raus. Unter Windows hakst du im Menü Ausgabe Per Spout an OBS senden an. Auf jedem anderen System wählst du Ausgabe, Ausgabefenster öffnen für ein Fenster, das du auf einen anderen Bildschirm ziehen kannst, oder drückst `F11` für eines im Vollbild.
9. Tipp im Tab Presets unter Aktuellen Look speichern einen Namen ein und drück auf Speichern, um zu behalten, was du gebaut hast.

> Hinweis: Spout ist in einem Test noch nie auf einem echten Windows-PC gelaufen. Zeigt OBS nichts, siehe [Das Bild an OBS schicken](#outputs/obs).

## Wie es weitergeht {#first-next}

Wenn du wegen der Musikreaktion gekommen bist, lies [Audio und Musik](#audio) und [Makros, LFOs und das Beat-Raster](#modulation). Für eigene Bilder und Videos lies [Video- und Bild-Clips](#video). Um das Bild auf einen Projektor zu bekommen, lies [Ausgänge, Mapping und OBS](#outputs). [Schritt für Schritt: häufige Aufgaben](#recipes) hat kurze Anleitungen für die Aufgaben, die die meisten machen. Eine Liste aller Tasten steht in [Tastenkürzel und Maus](#shortcuts).

> Tipp: Alles, was du änderst, wird mit der Sitzung gespeichert. Der nächste Start macht dort weiter, wo du aufgehört hast, außer du schaltest Letzte Sitzung beim Start wiederherstellen unter Einstellungen, Allgemein ab.
# Schritt für Schritt: häufige Aufgaben {#recipes}

Kurze Anleitungen für die Aufgaben, die die meisten machen, mit den genauen Menüs und Schaltflächen. Jedes Rezept hat ein Ziel, nummerierte Schritte und eine Zeile für den Fall, dass es nicht klappt, mit einem Link auf das Kapitel, das mehr erklärt.

## Dein eigenes Video abspielen {#recipe-own-video}

Ziel: ein eigenes Video oder Bild in eine Zelle bringen und abspielen.

1. Zieh die Datei aus deinem Dateimanager auf das NyrexVJ-Fenster. Sie wird in den Ordner media deines Datenordners kopiert, und eine Meldung sagt Hinzugefügt und den Namen der Datei.
2. Klick mit Strg auf eine Zelle im Clip-Raster. Das wählt die Zelle, ohne etwas abzuspielen.
3. Öffne den Tab Bibliothek des Browsers und bleib bei Clips. Klick auf den Filter Medien. Tipp einen Teil des Dateinamens in Suchen ein, wenn die Liste lang ist.
4. Klick auf den Clip. Er kommt in die gewählte Zelle und spielt.

Wenn es nicht klappt: Videos brauchen die FFmpeg-Bibliotheken, ohne sie sagt das Clip-Fenster Laden fehlgeschlagen. Bilder, Videos und 3D-Modelle über 256 MiB werden übersprungen, und eine Meldung sagt es. Mehr unter [Dateien hinzufügen](#video/add-media) und [FFmpeg für Video einrichten](#install/install-ffmpeg).

## Einen Effekt im Takt der Musik pulsieren lassen {#recipe-effect-music}

Ziel: einen Effekt der Kick deiner Musik folgen lassen.

1. Wähle eine Tonquelle. Für einen schnellen Test nimm in der Menüleiste Audio, Demo-Signal. Für deine eigene Musik siehe [Eine Quelle wählen](#audio/sources).
2. Klick auf eine Zelle mit einem Clip, damit sein Layer der gewählte ist.
3. Wechsel im Tab Bibliothek des Browsers zu Effekte und klick auf einen Effekt, zum Beispiel Glow. Er kommt in den ersten freien Slot des Layers.
4. Sieh unter die Regler des Slots. Die erste Liste der Reaktionszeile heißt Audio-Reaktion, solange sie aus ist. Wähle Kick.
5. Wähle in der Modus-Liste Parameter, such in der Liste daneben den Regler, der sich bewegen soll, und zieh den Regler Stärke hoch. Stell den gewählten Regler etwas unter seinen Höchstwert, damit er Platz zum Bewegen hat.
6. Für einen Blitz, der nur im Beat erscheint, wähl in der Modus-Liste stattdessen Gate. Der Regler Stärke heißt dann Empfindlichkeit.

Wenn es nicht klappt: Sieh dir den Audio-Teil der Statusleiste an. Audio: Aus heißt, dass keine Quelle gewählt ist, und Kein Signal heißt, dass vom Gerät nichts ankommt. Mehr unter [Auf die Musik reagieren](#effects/effect-react).

## Einen Text auf den Bildschirm bringen {#recipe-text}

Ziel: einen Text-Clip machen, zum Beispiel einen Namen oder einen Titel, und abspielen.

1. Öffne Creator, Text und Partikel.... Das Fenster öffnet sich auf dem Tab Text.
2. Tipp deinen Text in das große Feld. Wähl eine Schrift in der Liste und bewege Größe, Position X und Position Y, bis die Vorschau rechts gut aussieht.
3. Tipp unter Speichern einen Namen ins Feld und drück auf Als Clip speichern. Eine Zeile sagt Gespeichert. Der Clip erscheint in der Bibliothek als: Text: gefolgt von deinem Namen.
4. Klick mit Strg auf eine leere Zelle im Clip-Raster. Such dann den Clip im Tab Bibliothek (tipp seinen Namen in Suchen) und klick darauf.

Wenn es nicht klappt: Zeichen, die sich nicht zeigen lassen, werden übersprungen, und eine Zeile im Fenster sagt es dir. Eigene Schriften kommen in den Schriften-Ordner, den der Knopf Schriften-Ordner öffnen öffnet. Mehr unter [Text-Clips](#generators/text-clips) und [Schriften und Zeichen](#generators/text-fonts).

## Deinen Look speichern und zurückholen {#recipe-preset}

Ziel: behalten, was du gebaut hast, und es später wieder laden.

1. Bau das Bild, das dir gefällt.
2. Öffne den Tab Presets des Browsers. Datei, Als Preset speichern... bringt dich dorthin. Tipp unter Aktuellen Look speichern einen Namen ein und drück auf Speichern.
3. Dein Look steht jetzt unter Meine Presets. Klick jederzeit darauf, um ihn zu laden. Er lädt die ganze Komposition mit allen Decks, ein Werks-Look dagegen lädt nur ins aktuelle Deck.
4. Mit Rechtsklick auf ein Preset bekommst du Mit aktuellem Look überschreiben oder Löschen.

Wenn es nicht klappt: Sagt ein Preset, dass Dinge darin nicht geladen werden konnten, steht in der Log-Datei, welche. Mehr unter [Eigene Presets](#presets/own-presets).

## Das Bild sofort schwarz machen {#recipe-blackout}

Ziel: das ganze Bild mit einem Griff auf Schwarz bringen und wieder zurückholen.

1. Drück `B`. Das Bild wird schwarz, und das Programm läuft dahinter weiter.
2. Drück `B` noch einmal. Das Bild ist wieder da, wo du es gelassen hast.
3. Mit der Maus nimmst du den Knopf Blackout im Abschnitt Master-Pegel des Status-Fensters oder im Master-Fenster.
4. Für ein Pad am Controller ordnest du Blackout zu, wie in [Mit einem MIDI-Controller steuern](#recipes/recipe-midi) gezeigt.

Wenn es nicht klappt: Ein Master-Pegel von 0 ist auch schwarz, sieh also unter Pegel im Abschnitt Master-Pegel des Status-Fensters nach. Mehr unter [Pegel und Blackout](#master/level-blackout).

## Das Bild auf einen Projektor oder einen zweiten Bildschirm schicken {#recipe-projector}

Ziel: das fertige Bild im Vollbild auf einen anderen Bildschirm schicken.

1. Schließ den Projektor oder den Bildschirm an deinen Computer an.
2. Öffne Ausgabe, Ausgänge und Mapping.... Das öffnet Einstellungen, Ausgabe. Unter Ausgabefenster ist der Tab Ausgabe 1 gewählt.
3. Wähle den Bildschirm in der Liste unter den Knöpfen Öffnen und Vollbild und drück dann auf Öffnen. Neben dem Hauptfenster öffnet sich ein normales Fenster mit Titelleiste.
4. Drück Vollbild: Das Fenster geht auf den gewählten Bildschirm und füllt ihn. Du kannst das Fenster auch selbst auf diesen Bildschirm ziehen und darin `F11` drücken. Mit Esc verlässt du das Vollbild wieder.
5. Um einen Projektor auszurichten, hak Testbild an. Es zeigt ein Raster statt des Bildes.

Wenn es nicht klappt: Kein Bildschirm gefunden heißt, dass das System keinen Bildschirm meldet. Bildschirm fehlt mit einem Namen heißt, dass der für diesen Ausgang gespeicherte Bildschirm nicht angeschlossen ist. Der Ausgang wechselt nie von selbst auf einen anderen Bildschirm, schließ ihn also wieder an oder wähl einen anderen aus der Liste. Projektoren und echte Bildschirme wurden nie ausprobiert. Mehr unter [Ausgabefenster](#outputs/output-windows).

## Das Bild an OBS schicken {#recipe-obs}

Ziel: das NyrexVJ-Bild in OBS Studio als Quelle zeigen.

1. Installiere in OBS einmal das Spout-Plugin. Der Knopf OBS-Spout-Plugin unter Einstellungen, Ausgabe, Bereich Spout (OBS) öffnet seine Seite.
2. Hak in NyrexVJ Per Spout an OBS senden an, im Menü Ausgabe oder unter Einstellungen, Ausgabe. Die Seite sagt dann Sendet als und den Sendernamen, anfangs NyrexVJ. Um den Namen zu ändern, bearbeite Sendername und drück Enter.
3. Füge in OBS eine Quelle der Art Spout2 Capture hinzu und wähl diesen Sender.

Wenn es nicht klappt: Spout gibt es nur unter Windows, und es lief in einem Test noch nie auf einem echten Windows-PC. Auf anderen Systemen ist der Eintrag ausgegraut. Zeigt OBS nichts, siehe [OBS zeigt nichts](#troubleshooting/obs-nothing). Mehr unter [Das Bild an OBS schicken](#outputs/obs).

## Die Show in eine Videodatei aufnehmen {#recipe-record}

Ziel: das fertige Bild mit Ton als Videodatei speichern.

1. Öffne Ausgabe, Aufnahme-Einstellungen.... Prüfe, dass die Liste Format ein Format zeigt. Die ersten Einstellungen sind H.264, 60 Bilder pro Sekunde, Qualität 70 und Ton an.
2. Starte mit Ausgabe, Aufnahme starten oder mit `Strg+Umschalt+R`. Die Statusleiste zeigt REC und die Zeit.
3. Beende mit Ausgabe, Aufnahme beenden oder mit derselben Taste. Die Statusleiste sagt kurz Aufnahme wird gespeichert....
4. Die Datei liegt im Ordner Recordings des Datenordners. Datei, Datenordner öffnen zeigt ihn.

Wenn es nicht klappt: Die Meldung Für die Aufnahme wird FFmpeg gebraucht, es wurde aber nicht gefunden heißt, dass FFmpeg fehlt. Drück in den Aufnahme-Einstellungen auf Leistungseinstellungen öffnen und richte es ein. Das Demo-Signal wird nicht als Ton aufgenommen. Mehr unter [Starten und beenden](#recording/record-start).

## Mit einem MIDI-Controller steuern {#recipe-midi}

Ziel: einen Regler oder ein Pad deines Controllers etwas in NyrexVJ bewegen lassen.

1. Schließ den Controller an und öffne Einstellungen, Steuerung. Wähl ihn im Bereich MIDI in der Liste Gerät. Eine grüne Zeile sagt Empfängt von und den Namen.
2. Beweg einen Regler. Die Zeile Letzte Nachricht zeigt, was angekommen ist. Erscheint sie, funktioniert die Verbindung.
3. Drück im Bereich Zuordnungen auf Zuordnung hinzufügen. Tipp in der Liste Wähle, was gesteuert wird einen Teil eines Namens in Suchen ein, zum Beispiel Blackout, und klick auf den Eintrag.
4. Das Banner sagt Bewege einen Regler oder drücke eine Taste für und den Namen. Tu das an deinem Controller. Die neue Zeile der Tabelle zeigt seine Quelle, also Art, Nummer und Kanal des Reglers.
5. Invertieren kehrt die Richtung einer Zeile um, Lernen weist ihr einen anderen Regler zu und Entfernen löscht sie.

Wenn es nicht klappt: Keine MIDI-Geräte gefunden heißt, dass das System keins auflistet, prüfe also das Kabel und drück auf Geräte aktualisieren. Eine rote Zeile unter Gerät nennt einen Fehler. Ein echter Controller wurde in einem Test nie benutzt. Mehr unter [MIDI](#control/midi).

## NyrexVJ vom Handy steuern {#recipe-phone}

Ziel: die Show im Browser eines Handys oder Tablets im selben Netzwerk spielen.

1. Öffne Einstellungen, Steuerung. Hak im Bereich Web-Oberfläche Web-Oberfläche einschalten an. Eine grüne Zeile sagt Lauscht auf Port 9020.
2. Hak Andere Geräte im Netzwerk erlauben an. Lies die orange Warnung: Wer in deinem Netzwerk das Token hat, kann NyrexVJ steuern, und die Verbindung ist nicht verschlüsselt. Mach das nur in einem Netzwerk, dem du vertraust.
3. Öffne am Handy im Browser die Adresse dieses Computers mit dem Port, zum Beispiel `http://192.168.1.20:9020`. Die IP-Adresse ist die deines Computers.
4. Die Seite fragt nach dem Zugangstoken. Drück in NyrexVJ auf Anzeigen oder Token kopieren, tipp oder füg das Token in die Seite ein und drück Verbinden.
5. Die Seite hat Master-Pegel, Blackout, Tap-Tempo, die Decks, Spalten, Ebenen und Presets. Auf demselben Computer öffnet der Knopf Web-Oberfläche öffnen die Seite schon angemeldet.

Wenn es nicht klappt: Fehlt die grüne Zeile, sagt eine rote Meldung unter den Optionen warum, und Erneut versuchen startet die Oberfläche noch einmal. Ein echtes Handy wurde in einem Test nie benutzt. Mehr unter [Die Web-Oberfläche](#control/web).

## Die Show auf einen anderen Computer bringen {#recipe-package}

Ziel: eine Show mit allen ihren Dateien packen und woanders öffnen.

1. Öffne auf dem ersten Computer Datei, Show-Paket exportieren.... Das Fenster Show-Paket öffnet sich auf dem Tab Exportieren.
2. Tipp einen Namen ein. Tipp einen Pfad für die Datei ein oder drück auf Ort vorschlagen. Die Endung .nyxshow wird ergänzt, falls sie fehlt.
3. Drück auf Prüfen, was hineinkommt. Die Liste zeigt jede Datei, ihre Größe und was nicht gefunden wurde. Drück dann auf Paket erstellen. Eine Zeile sagt Show-Paket gespeichert: mit dem Pfad.
4. Öffne auf dem anderen Computer Datei, Show-Paket importieren... oder zieh die .nyxshow-Datei auf das Fenster. Drück auf Paket prüfen.
5. Wähl, was passieren soll, wenn schon eine Datei mit gleichem Namen da ist: Meine behalten, Beide behalten oder Meine ersetzen, vorher sichern.
6. Drück auf Importieren, dann auf Show öffnen.

Wenn es nicht klappt: Plugins werden nie mitgepackt, der andere Computer braucht sie also selbst installiert, und Live-Quellen kommen von diesem Computer. Dateien, die nicht gefunden wurden, stehen als fehlend in der Liste. Mehr unter [Show-Pakete](#presets/show-packages).

## Eine Resolume-Komposition übernehmen {#recipe-resolume}

Ziel: eine in Resolume gemachte Komposition als NyrexVJ-Show öffnen.

1. Öffne Datei, Resolume-Komposition importieren (ResoPort)... oder zieh die .avc-Datei auf das Fenster.
2. Tipp den Pfad in Pfad der .avc-Datei ein, und in das Feld darunter den Ordner mit den Medien, falls sie woanders liegen. Drück auf Datei prüfen.
3. Lies den Bericht. Er listet, was übernommen wird, etwa Medien-Clips, Clip-Namen, Mischmodi der Layer, Deckkraft der Layer, Deck-Namen und das Tempo, und was nicht gelesen wird, etwa Effekte und Generatoren.
4. Wähl einen Modus: Offene Komposition ersetzen, Decks zur offenen Komposition hinzufügen oder Als neues Preset speichern, offene Komposition behalten.
5. Drück auf Importieren. Die Mediendateien werden in die Bibliothek kopiert. Schlägt es fehl oder brichst du ab, werden die Kopien wieder entfernt und nichts wird geändert.
6. Gefällt dir das Ergebnis nicht, drück auf Komposition von vor dem Import wiederherstellen oder nimm Bearbeiten, Rückgängig.

Wenn es nicht klappt: Dateien der Arten .pack und .avc2 werden nicht unterstützt. Öffne die Komposition in Resolume, speichere sie als .avc-Datei und importiere die. ResoPort wurde nur mit zwei echten Resolume-Dateien geprüft. Mehr unter [Import aus Resolume (ResoPort)](#presets/resoport).
# Neu in 0.127 {#new-127}

Dieses Kapitel listet, was mit 0.127 gekommen ist und wo es zu finden ist. Die anderen Kapitel beschreiben die älteren Teile genauer.

## Raster, Clips und Decks {#new-127-grid}

- Eine Show kann auf 16 Layer, 32 Spalten und 8 Layer-Gruppen wachsen.
- Jeder Clip hat im Clip-Fenster eine eigene Effektkette und Deckkraft. Die Kette wandert mit dem Clip.
- Zieh einen Effekt aus der Bibliothek auf eine leere Zelle, um einen Effekt-Clip zu machen. Er wirkt, solange er läuft, auf alle Layer darunter. Mit Alt kommt er mit Deckkraft 0.
- Zieh einen Layer oder einen Deck-Tab am Namen, um ihn zu verschieben. Ein Clip am linken Rand einer belegten Zelle schiebt die anderen Clips der Zeile um eine Zelle nach rechts.
- Rechtsklick auf einen Spaltenknopf gibt der Spalte Namen und Farbe. Deck schließen im Deck-Menü blendet ein Deck aus, das Menü Geschlossen holt es zurück.
- Das Layer-Menü hat Fader-Stopp, Spalten-Auslöser ignorieren und Auflösung (100, 75, 50, 25 Prozent oder eigene Größe).
- Eine Tondatei auf einer Video-Zelle spielt mit dem Video zusammen. Das Video wird auf die Länge des Tons gedehnt. Das Zellenmenü entfernt den Ton wieder.
- Ein Ordner mit nummerierten Bildern (zum Beispiel shot_0001.png, shot_0002.png) im Medienordner erscheint als ein Video-Clip. Animierte GIFs laufen.

## Effekte, Text und Dashboard {#new-127-effects}

- Effektketten fassen bis zu 32 Effekte, und ein Effekt kann bis zu 16 Werte haben. Alle 23 Mischmodi gehen für Effekte.
- Die Bibliothek markiert Lieblingseffekte mit einem Stern und zeigt die Presets eines Effekts darunter, direkt ziehbar.
- Der Text-Effekt animiert pro Zeichen, Wort oder Zeile, vom Anfang, vom Ende, von der Mitte oder zufällig, mit Abstand zwischen den Teilen, und hat Hineindrehen, Hineinzoomen, Hineinfallen und Drehung.
- Das Dashboard hat 64 Regler in Seiten zu acht. + Regler im Layer-, Gruppen- und Clip-Fenster legt einen Regler an, der dorthin gehört. Dial Range lässt einen Regler mehrere Ziele nacheinander bewegen.
- Slice Transform wirkt auf eine Slice, auf mehrere Slices eines Ausgangs (mit B und S pro Slice) oder auf den ganzen Ausgang, und hat vier Spiegelungen und die Modi Maske und Umgekehrte Maske.

## Ausgänge {#new-127-outputs}

- Rückgängig und Wiederholen oben in den Ausgabe-Einstellungen, oder Strg+Z und Strg+Y, solange das Fenster vorne ist.
- Bild aus im Abschnitt Slices lässt eine Slice einen Layer oder eine Gruppe statt der Komposition zeigen.
- Wiederholen (Strg+D) kopiert eine Slice neben sich. Zentrieren, Links/rechts spiegeln, Oben/unten spiegeln und An Eingang anpassen setzen sie. Die Pfeile ändern die Zeichenreihenfolge. Slice-Raster füllt einen Ausgang mit gleichen Slices.
- Drehung dreht den Eingangsbereich einer Slice. Jedes Zahlenfeld nimmt Rechnungen wie 1920/3.
- Masken: Maske hinzufügen legt eine weitere Maske an, Weiter wechselt zu ihr, und Dreieck und Sechseck sind neue Formen.
- Hilfsbild und LED-Raster zeigt einen Bühnenplan und die Grenzen von LED-Panels nur im Editor.
- Die Kantenüberblendung hat Luminanz und Gamma R/G/B.
- Jeder Ausgang kann als Spout (Windows) und als NDI mit Transparenz gesendet werden. Bildschirm-Infos zeigt, was das System über die Bildschirme meldet.

## Steuerung {#new-127-control}

- Hilfe, Hilfe unter der Maus öffnet ein Fenster, das die Hilfe zum Regler unter der Maus sofort zeigt.
- Fenster, MIDI-, OSC- und DMX-Monitor zeigt, was hereinkommt und hinausgeht.
- Neue Steuerziele: layer/N/blend-select, blend-next, blend-previous, blend-random, loop-select, loop-next, reverse, clip-select, column-select und selected-clip/trigger, opacity und speed.
- Controller-Profile für Akai APC mini, APC40 mk2 und Korg nanoKONTROL2 stehen in Einstellungen, Steuerung.
- Der OSC-Ausgang kann Clip-Starts, die Abspielposition und jede Änderung eines Reglers senden. Im Netz ankündigen lässt NyrexVJ in Apps wie TouchOSC erscheinen.
- Der Spalten-Autopilot hat Regeln pro Spalte und kann dem Clip einer Leit-Ebene folgen.
- Einstellungen, Steuerung, Web-Oberfläche speichert ein Paket für Claude Desktop, kopiert einen Befehl für Codex und einen Einstellungsblock für andere MCP-Programme. API und MCP können Layer und Spalten anlegen und entfernen und Effekte auf Master, Gruppe oder Clip setzen.
- Bühne, Alle Geräte finden listet jedes Art-Net-Gerät im Netz.

## Creator, Shader, Nodes und Zeitleiste {#new-127-creator}

- Der Clip Creator arbeitet wie Blender: Strg und Umschalt wählen mehrere Objekte, Strg+C, Strg+V und Strg+D kopieren, fügen ein und duplizieren, A wählt alles, H blendet aus, Strg+P verknüpft, und Objekte lassen sich in der Gliederung aufeinander ziehen.
- Der Shader-Editor beginnt jeden neuen Shader mit einer Vorlage mit Info-Kopf. Siehe [Einen Shader Schritt für Schritt schreiben](#shaders/shader-writing).
- Nodes: Umschalt+A fügt hinzu, ein auf eine Verbindung gezogener Knoten wird hineingesetzt, der Monitor zeigt das Bild an einem Knoten, Rechtsklick gibt Farbe und Eingang als Regler, der Punkt im Titel zeigt die Kosten, und der Knoten Shader-Code führt eigenes GLSL aus. Der Makro-Knoten liest alle 64 Regler.
- Die Show-Zeitleiste hat Spur-Kennungen, Farbetiketten, eine Spurhöhe und ein Einstellungsfenster.

## Medien, Ton und Aufnahme {#new-127-media}

- Einstellungen, Video, Stapel-Konverter macht viele Videos zu HAP, mit einer Größe, Einpassen, Füllen oder Strecken, Anfang und Ende und Zielordner.
- Die Audio-Einstellungen bieten Ton der Clips für Steuert die Show und für die Aufnahme.
- Pfadfelder haben einen Knopf ..., der das Dateifenster des Systems öffnet. Das Bild läuft weiter, solange es offen ist.
- Mit Einstellungen, Farbe, 16 Bit pro Kanal ist auch das Bild für die Ausgänge 16 Bit.

## Clips, Effekte und Looks von 0.128 {#new-128-content}

0.128 bringt 73 Clips und 35 Effekte. Die meisten Clips sind 3D-Szenen, die per Ray Marching gezeichnet werden, mit Neonlicht: Fraktal-Flüge (Mandelbulb Pulse 3D, Menger Flight 3D, Apollonian Dream 3D), Räume und Städte (Neon Garage 3D, Neon Rain City 3D, Control Room Reactor 3D, Monumental Arches 3D), Bühnenlicht (Volumetric Stage Beams, Laser Cathedral, Lights Up Rig 3D) und Weltraum (Black Hole Lens, Orbital Mechanics 3D, Nebula Flight). Die meisten Effekte legen das Bild der Ebene auf einen 3D-Körper oder in einen Raum: Cube Screen 3D, Sphere Screen 3D, Torus Screen 3D, Voxel City 3D, Mirror Ball 3D, Hologram Stage 3D, Screen Tunnel 3D und Video Wall 3D. Andere zerlegen es (Shard Burst 3D, Pixel Explode 3D) oder biegen es (Vortex Funnel 3D, Tiny Planet, Droste Spiral).

**Neon Bloom** gibt das weiche, weite Leuchten von Neon-Footage. Schwellwert legt fest, welche Teile leuchten, Radius wie weit, Intensität wie stark, Tönung färbt das Leuchten (0 behält die Farben des Bildes) und Streifen fügt einen waagrechten Lichtstreif hinzu. Leg ihn als letzten Effekt in die Master-Kette oder auf eine einzelne Ebene.

Zehn neue Looks nutzen das neue Material: Fractal Overdrive, Reactor Control, Neon Underground, Orbit Station, Glitch Riot Club, Mirror Ball Party, Hologram Lab, Voxel Dreams, Infinite Mirrors und Storm Chaser. Alles Neue dieser Version trägt in der Bibliothek und der Look-Liste die kleine Markierung **neu**.

## Was nicht in 0.127 ist {#new-127-limits}

- Capture-Karten über die SDKs von Blackmagic, AJA und Datapath, DJ-Player mit Titeln und Clip-Kopplung, virtuelle Screens, ein zweiter Node-Graph-Typ für Quellen und Mixer, Spout- und NDI-Bild-Knoten und NDI in 16 Bit sind nicht gebaut. Ohne die Hardware lassen sie sich nicht ausprobieren.
- Der Knoten Shader-Code liest keine ISF-Köpfe. Eine eigene Layer-Größe wird über die Komposition gestreckt, Einpassen oder Füllen gibt es dafür nicht.
- Die Aufnahme nimmt Komposition, Layer und Gruppen, nicht einen Ausgang mit Mapping oder die Crossfader-Busse. Umgewandelte HAP-Dateien haben keinen Ton.
- NDI mit Transparenz trägt Alpha nur, wenn der Grafiktreiber dem Ausgabefenster einen Alpha-Kanal gibt.

# Neu in 0.129 {#new-129}

Dieses Kapitel listet, was mit 0.129 dazukam und wo du es findest.

## Clips, Effekte, Übergänge und Mischmodi {#new-129-content}

- 31 Effekte: Add Subtract, Bendoscope, Blow, Circles, Colorize, Colour Pass, Cube Tiles, Delay RGB, Drop Shadow, Fragment, Freeze, Goo, Heat, Iterate, Snow, Static, Stop Motion, Suckr, Pixel High Pass, Kuwahara, Dilate (Mode trägt ab), Grid Cloner, SearchLight, Warp Stars, UV Offset, Slice Delay, Depth Field (Ghost und Xray), Recolour (acht Paletten, durch die er läuft), Point Grid, Luma Waves und Pixels In Space.
- 6 Clips: Shape Circle, Shape Rectangle, Shape Polygon, Shape Star, Spectral Shape und Test Card.
- Der Mischmodus Video Bumper schattiert das Bild darunter mit der Helligkeit der Ebene wie ein Relief. Die Übergänge Cube, Twitch und MultiTask stehen in den Übergangslisten.

## Raster und Ebenen {#new-129-grid}

- Jeder Spaltenkopf hat einen Stopp-Knopf. Umschalt+Klick wählt mehrere Spalten; das Rechtsklick-Menü einer Spalte verdoppelt, verschiebt oder entfernt die gewählten Spalten, stoppt die Spalte und setzt ihr eigenes Quantize.
- Das Menü einer Zelle hat Hier eine leere Zelle einfügen.
- Laufende Videos zeigen die Restzeit als Ring auf ihrer Zelle, Clips, die auf jedem Deck bleiben, einen Punkt. Optionen im Ebenenstreifen schalten den Ring und die Tempo-Regler ein und aus.
- Bleibt auf jedem Deck hält einen Clip auf jedem Deck in seiner Zelle, wo diese leer ist, und er spielt beim Deckwechsel weiter.
- Eine Ebene mit eigener Größe kann Strecken, Einpassen oder Füllen.
- Clip, Alpha-Art: Gerade oder Vormultipliziert für Clips mit Transparenz.
- Übergang, Autopilot startet den nächsten Clip früher: Der nächste Clip startet eine Übergangslänge vor dem Ende.
- Farbe, Durch deine Farben laufen: Farbe A und B laufen im Takt durch deine gespeicherten Farben. Palette, Deine Farben speichern hält bis zu 16 Sets.
- Der Stopp-Knopf stoppt und wirft mit Rechtsklick alle Clips aus.
- Der Cue-Knopf einer Ebene schickt ihren Ton auf den Cue-Ausgang.

## Ausgänge {#new-129-outputs}

- Virtueller Screen (Ausgänge, ab Ausgang 2): ein Ausgang ohne Fenster mit eigener Größe. Andere Ausgänge nehmen sein fertiges Bild mit Bild von, Ausgang N. Jeder offene Ausgang kann das Bild eines Slices in einem anderen Ausgang sein; es kommt ein Bild später an, wenn er nach dem Slice gezeichnet wird, das ihn nutzt.
- Polygon-Slice: bis zu 32 Punkte mit den Vorlagen Dreieck, Fünfeck, Sechseck, Stern und Kreis, in Dreiecke zerlegt. Jeder Punkt hat eine Eingangs- und eine Ausgangsposition. Verzerrung und Kantenblende gelten nicht für Polygon-Slices.
- Auf Ausgang verschieben... verschiebt ein Slice mit seinem Mapping auf einen anderen Ausgang. Vorschau kann das Bild eines Slices sein.
- Ansicht, Neuer Vorschau-Monitor öffnet bis zu vier Monitore für die Ausgabe, die Vorschau, die gewählte Ebene oder eine Route.
- Der Video-Router hat Gewählte Ebene als Quelle.
- NDI kann in 16 Bit (P216) senden, und NDI-Eingänge können 16-Bit-Bilder nehmen. Die Feinheit entspricht dem Ausgabefenster: 8 Bit, oder 10 Bit mit 10-Bit-Ausgabe.
- Art-Net kann aus einer gewählten Netzwerkkarte gehen.

## Aufnahme, Ton und Steuerung {#new-129-media}

- Aufnahme, Bild von: ein Ausgang mit seinem Mapping (er muss offen sein) oder Crossfader-Bus A oder B. Die Aufnahme kann starten, wenn ein Clip startet, und enden, wenn die Clips einmal gelaufen sind.
- Umgewandelte HAP-Dateien behalten den Ton, wenn die MOV-Datei sein Format aufnehmen kann; sonst steht im Log, warum die Datei stumm ist.
- Einstellungen, Clip-Ton: Cue-Ausgang spielt die Ebenen mit Cue in voller Lautstärke auf einem zweiten Tongerät. Tonpuffer legt fest, wie viel Ton der Ausgang bereithält.
- Einstellungen, Audio, Spektrum-Skala: Logarithmisch, Linear oder Mel. Gruppe 1 bis 8 Ton sind Audioquellen.
- Animationen können Music sets the speed, Mouse X und Mouse Y folgen.
- Steuerziele Nächste Spalte, Vorige Spalte und ein Stopp für jede Spalte.
- Die REST-API hat Animationen von Reglern, Monitorbilder, Audio-Effekte, eine Dateiprüfung, die Medienliste und das Verschieben und Tauschen von Ebenen, Spalten und Zellen (docs/API.md).
- Der Steuer-Monitor kopiert seine Meldungen, und das Pixel-Mapping hat ein eigenes Rückgängig und Wiederholen.
- Weitere Plugin-Ordner, Lieblingsordner in der Bibliothek, CPU und Speicher in der Statusleiste und unter Windows Starke Grafikkarte auf Laptops nutzen.

## Node-Editor {#new-129-nodes}

- Neu, Neue Quelle legt einen Graph an, der ein eigenes Bild zeichnet. Er wird als Shader gespeichert und steht in der Bibliothek als Shader: Name.
- Neu, Neuer Mixer legt einen eigenen Mischmodus aus Layer Picture, Picture Below und Layer Opacity an. Er steht in der Mischliste jeder Ebene unter Deine Mixer. Der Mixer wendet die Deckkraft der Ebene auf das an, was er zurückgibt.
- Pass zeichnet, was ankommt, in einen eigenen Puffer (A bis D, mit Größe), Read Pass liest ihn überall, und wer den eigenen Pass liest, bekommt das letzte Bild. Delay Value gibt einen Wert von einigen Bildern vorher. Ein Effekt mit Passes läuft in seinem Slot als Shader-Filter.
- Rechtsklick auf eine Gruppe, In eine Sammlung verwandeln: Die Gruppe läuft bis zu 64 Mal. Copy Number sagt jeder Kopie, welche sie ist, und Copies darf sich jedes Bild ändern. Combine addiert, behält das Hellste, legt die Kopien übereinander oder mittelt sie.
- Spectrum Range, Read Spectrum Bin, Spectral Centroid, Spectral Flatness und Spectral Flux; Path und Stroke; Person und Depth; Image File (mit Schnappschuss der Ausgabe) und LUT, die ihr Fenster mit Doppelklick öffnen; NDI Picture und Spout Picture.
- Shader Code liest einen ISF-Kopf mit INPUTS oben: bis zu vier float- oder bool-Eingänge werden Wert 1 bis 4 des Knotens und sind mit Namen nutzbar. TIME, RENDERSIZE, isf_FragNormCoord und IMG_NORM_PIXEL(inputImage, uv) funktionieren.

## Was in 0.129 nicht drin ist {#new-129-limits}

- ASIO ist nicht gebaut: Das ASIO-SDK darf nicht mit einem MIT-Programm ausgeliefert werden, und es gab kein Gerät zum Testen. Die Abtastrate bleibt 48 kHz.
- Die Kopplung an DJ-Player, Capture-Karten über die SDKs von Blackmagic, AJA und Datapath und eine macOS-Version sind nicht gebaut. Ohne die Geräte oder einen Mac lassen sie sich nicht ausprobieren.
- Ein Depth-Mischmodus, Bezier-Griffe an Warp-Punkten und das Zurückspulen von Animationen beim Stopp sind nicht gebaut.
- Mixer beachten Einpassen und Füllen einer eigenen Ebenengröße und die Kanal-Schalter eines Clips nicht und werden im linearen Licht-Modus nicht genutzt. Quellen und Effekte mit Passes können Previous Picture, Macro, Person, Depth, Image File, LUT, NDI, Spout und Spectral Flux nicht nutzen; für Rückkopplung gibt es Read Pass.
- Ein Effekt kann eine Bilddatei, eine LUT und ein Live-Bild zeigen.
- Der Cue-Ausgang dekodiert den Ton ein zweites Mal und läuft mit eigener Uhr, er kann über lange Zeit leicht gegen den Hauptausgang wandern.

# Neu in 0.130 {#new-130}

Dieses Kapitel zeigt, was mit 0.130 dazukam und wo du es findest.

## macOS {#new-130-macos}

- NyrexVJ läuft unter macOS 11 oder neuer als eine App für Macs mit Apple Silicon und Intel, `NyrexVJ-macos.zip` auf der Release-Seite. [macOS](#install/macos) im Installationskapitel sagt, wie du sie das erste Mal startest und was wie funktioniert.
- Die FFmpeg-Bibliotheken stecken in der App, mit Hardware-Dekodierung über VideoToolbox.
- Ton rein und raus über Core Audio, MIDI über Core MIDI, Bilder zu und von anderen Programmen über Syphon statt Spout.
- Die Dateifenster von macOS, Bilder in der Zwischenablage und Updates, die die ganze App austauschen.

## Fehlerbericht {#new-130-report}

- Einstellungen, Fehlerbericht, unter Info: die Systemangaben, die Fehler aus dem Log und eine Berichtsdatei für einen Fehlerbericht auf GitHub, siehe [Einen Bericht sammeln](#troubleshooting/trouble-report).
- Das Fehlerbericht-Formular auf GitHub nimmt die Datei und bekommt Version und System eingetragen.

## Was nicht in 0.130 ist {#new-130-limits}

- Auf einem echten Mac hat die macOS-App noch niemand laufen lassen. Sie wird auf den Mac-Maschinen von GitHub gebaut und getestet, die keine echte Grafikkarte und keine Audio- oder MIDI-Geräte haben.
- Die App ist von Apple weder signiert noch beglaubigt, der erste Start braucht deshalb Trotzdem öffnen.
- Systemton braucht unter macOS ein Loopback-Gerät wie BlackHole. Die offiziellen Plugins haben noch keine macOS-Builds.

# Neu in 0.131 {#new-131}

Dieses Kapitel zeigt, was mit 0.131 dazugekommen ist und wo du es findest. Das meiste stammt aus einem Vergleich mit Resolume und seinem Forum.

## Clips und Effekte {#new-131-content}

- 45 Effekte, darunter Soft Crop, Shape Mask, Bokeh, Keystone, Datamosh, Radial Cloner, Lens Flare, Reeded Glass, Split Flap, Frame, Guide Grid, Watercolour, Crosshatch, Bounce, Flag Wave und Flash Guard, das rote Blitze begrenzt. Beat Stutter hält Bilder in einem Raster auf dem Beat fest. Displace Map, Colour Match und Image Mosaic lesen ein PNG oder JPEG aus dem Masken-Ordner.
- 24 Clips: 23 Generatoren wie Clock, Countdown, BPM Counter, Game Of Life, Reaction Diffusion und Plexus, dazu Swarm.
- Text-Clips haben die Animationen Ticker, Neon und Fly through und Live-Werte im Text: `{time}`, `{seconds}`, `{date}`, `{bpm}`, `{beat}`, `{bar}`, `{timecode}` und `{countdown 22:00}`. `{subtitle name.srt}` zeigt die Zeile einer Untertiteldatei aus dem Ordner subtitles im Datenordner, zur Clipzeit oder zum Timecode. `{web URL}` zeigt den Text der Webadresse URL und `{web URL schlüssel}` einen Wert ihrer JSON-Antwort; er wird alle 30 Sekunden neu gelesen.
- Übergänge dürfen bis zu 60 Sekunden lang sein.
- Motion Mask lernt den ruhigen Hintergrund und behält nur, was sich bewegt. Learn stellt ein, wie schnell es Änderungen folgt, Show mask zeigt die Maske schwarz-weiß.
- Effekt-Racks: Rechtsklick auf einen Effekt in einer Kette, Ab hier ein Rack bilden. Die Effekte ab dort werden ein Rack mit einer Kopfzeile, die eigene Deckkraft, eigenen Mischmodus, Bypass und einen Namen hat. Eine gespeicherte Kette kommt mit Als Rack hinzufügen als ein Rack dazu. Rack auflösen, Effekte behalten nimmt die Gruppe wieder auseinander.
- Clip-Listen: Clips in der Bibliothek wählen, Rechtsklick, Clip-Liste. Als ein Clip, der sie nacheinander spielt, ergibt eine Folge; jeder Clip spielt für seine Beats (0 spielt ein Video einmal bis zum Ende). Als ein Clip, der sie übereinander zeigt, ergibt einen Stapel, in dem jeder Clip eigene Deckkraft und eigenen Mischmodus hat. Die Liste ist ein Clip in der Bibliothek; Rechtsklick und Clip-Liste bearbeiten... ändert sie.
- Clip-Fenster, Loop-Überblendung: bis zu 10 Sekunden vom Ende eines laufenden Videos werden in seinen Anfang geblendet, damit die Schleife nicht springt. Das gilt für Videos, die vorwärts laufen.

## Raster, Zellen und Spalten {#new-131-grid}

- Zellenmenü: Diese Zelle sperren (eine gesperrte Zelle lässt sich nicht leeren, ersetzen oder verschieben, sie spielt trotzdem), eine Notiz, die beim Drüberfahren erscheint, 17 Farben für Beschriftungen, Effekte der Ebene auslassen und Diese Zelle speichern.
- Spaltenmenü: eine Notiz, Geplante Zeit (zum Beispiel 21:30), Diese Spalte speichern, Gespeicherte Spalte laden und Spalte aus den gewählten Zellen bauen. Gespeicherte Zellen und Spalten sind Dateien im Datenordner (saved_cells und saved_columns) und lassen sich in jede Show laden.
- Zeitleiste, Showplan...: die Uhr, wie früh oder spät die letzte Spalte gestartet ist, und ein Countdown zur nächsten geplanten Spalte mit Jetzt starten.
- Cue-Punkte, Rechtsklick, Hier pausieren: der Clip hält dort, wenn er vorwärts läuft, und wartet auf Fortsetzen im Clip-Fenster oder die Steuerung Ebene / Nach einer Pausenmarke fortsetzen.
- Layer-Leiste, Beim Deckwechsel behalten: der Layer bleibt mit Clips und Effekten, wenn das Deck wechselt, für ein Logo oder eine Kamera.
- Strg und das Mausrad zoomen das Raster. Clip in allen Decks finden durchsucht jedes Deck.
- Bibliothek: Zuletzt zeigt die zuletzt gespielten Clips, Beim Drüberfahren abspielen zeigt einen Clip laufend im Tooltip, In eine Reihe legen füllt leere Zellen, Als Diashow legt Bilder in eine Reihe, die nach einer Zahl an Beats weitergehen und ineinander überblenden. Ordner beobachten holt neue Dateien von selbst herein. Presets lassen sich nach Neueste zuerst sortieren.

## Modulation und Steuerung {#new-131-control}

- LFO-Formen Ramp down, Short pulse, Bounce, Exponential rise, Ease in and out und Steps mit einem Editor für 4, 8 oder 16 Schritte.
- Ein Modulations-Slot hat eine Verzögerung, einen Teil des LFO-Durchlaufs; Auf die Ebenen verteilen gibt jedem Layer eine gleichmäßige Verzögerung, so dass eine Welle über sie läuft.
- Die Audioquellen Pitch und Note folgen der Tonhöhe der Musik am Audioeingang.
- MIDI-Zuweisungen und Tastenkürzel können auf einer von 8 Seiten liegen. Die Steuerungen MIDI-Seite und Tastenseite wechseln die Seite; Zuweisungen auf Alle Seiten wirken immer.
- Eine MIDI-Zuweisung hat eine Kurve von 0,2 bis 5, die den Regler unten oder oben feiner macht.
- Gamepads und Joysticks werden zu MIDI-Nachrichten auf Kanal 16 (MIDI-, OSC- und DMX-Steuerung, Gamepad).
- Twitch-Chat (MIDI-, OSC- und DMX-Steuerung, Twitch-Chat): Nachrichten, die mit einem von dir festgelegten Befehl beginnen, lösen eine Aktion aus, mit einer Wartezeit zwischen zwei Aufrufen. NyrexVJ liest den Chat ohne Anmeldung und sendet nichts.
- OSCQuery auf Port 9012 zeigt jede Steuerung Apps wie TouchOSC, Chataigne oder Vezér. OSC kann die Live-Werte jedes Layers senden (`/nyrex/out/layer/N/live`), und OSC-Textwerte wie 5s, 1200ms, 40% und on wirken bei jeder Steuerung.
- Die Ereignis-Automatik hat die Aktion Webadresse aufrufen (eine GET-Anfrage).
- Show-Pakete können deine MIDI-, OSC- und DMX-Zuweisungen und Tastenkürzel mitnehmen (Meine Steuerung einpacken) und auf einem anderen Computer verwenden (Auch meine Steuerung ersetzen).
- Timeline, Gemeinsamer Abspielkopf...: eine führende Ebene wählen. Alle anderen Ebenen folgen dem Abspielkopf ihres Clips, also bewegt Verschieben, Anhalten oder Wiederholen der führenden Ebene die ganze Show. Verschieben geht, wenn der führende Clip ein Video ist.
- Einstellungen, Audio: bis zu 8 Audio-Eingänge statt 4, jeder mit eigenem Bass, Mid, High, Kick und Level als Audioquelle.
- Die Personen-Signale Körper links, Körper rechts und Körper oben geben die X- und Y-Position der Ränder der Personenmaske.
- Ebenen und Spalten können mit Beliebige Farbe jede Farbe aus einem Farbwähler bekommen, neben den festen Farben.

## Ausgaben {#new-131-outputs}

- Bis zu 16 Slices pro Ausgabe und 64 Geräte im Pixel-Mapping.
- Einfrieren hält das Bild einer Ausgabe, während du etwas änderst; die Helligkeitsgrenze hält jeden Farbkanal einer Ausgabe unter einem Wert.
- Nach links drehen und Nach rechts drehen drehen das Bild eines Slices um 90 Grad für einen hochkant hängenden Bildschirm.
- SVG-Dateien können Masken sein.
- sACN kann von einer eigenen Netzwerkkarte ausgehen, auch für Multicast, so dass Art-Net und sACN in zwei getrennten Netzen laufen können.
- Route-Clips in Zellen, Slices, die eine Ebene zeigen, und die Sender für Spout, NDI und Aufnahme folgen ihrer Ebene, wenn Ebenen eingefügt, entfernt oder verschoben werden.
- Slice-Gruppen: in der Slice-Liste einer Ausgabe eine Gruppe mit dem gewählten Slice anlegen, die ganze Gruppe ein- und ausschalten, allen Slices darin die Farbeinstellungen eines Slices geben und einen Slice-Transform-Effekt auf eine Gruppe wirken lassen.
- Warp, Bezier-Griffe: einen Warp-Punkt oder eine Ecke anklicken und an den blauen Griffen ziehen, um die Linien durch ihn zu biegen.
- Kantenüberblendung, Weiche Kante: blendet das Bild zum Umriss eines Slices jeder Form aus, auch bei Polygonen und Kreisen.
- 3D-Mapping, Kuppel: ein Fulldome-Bild (ein runder Domemaster mit dem Zenit in der Mitte) liegt auf einer Halbkugel. Mitte, Radius, Abdeckung, Neigung und Drehung einstellen und jedem Projektor seinen Platz geben; jede Ausgabe zeigt ihren Teil der Kuppel.
- Einstellungen, Ausgabe, Virtuelle Webcam (Linux): die Ausgabe erscheint über das Modul v4l2loopback als Webcam in anderen Programmen. Unter Windows und macOS geht das mit der OBS Virtual Camera über Spout, Syphon oder NDI.
- Kamera-Clips listen die Bildschirme und unter Windows offene Fenster, damit ein Bildschirm oder ein Fenster eine Quelle sein kann.

## Fenster für die Show {#new-131-windows}

- Im Menü Zeitleiste: Timecode, Pegelanzeige, Rückgängig-Schritte, Check vor der Show, Scopes (Histogramm, Vektorskop und Wellenform der Ausgabe oder eines Layers), Multiview, Showplan, Aktion finden (Strg+Umschalt+P), Oberfläche sperren mit einer PIN und Showübersicht exportieren (HTML und CSV im Ordner exports).
- QR-Code erstellen...: einen Link oder Text eingeben; der Code wird als Bild im Medien-Ordner gespeichert und erscheint als Clip.
- Auf die Ausgabe zeichnen...: mit der linken Maustaste über der Ausgabe zeichnen, mit Farbe, Linienbreite, Ausblenden (0 lässt jede Linie stehen), Linie zurück und Löschen. Die Zeichnung ist Teil der Ausgabe, der Aufnahme, von Spout und NDI, solange das Fenster offen ist.
- Einstellungen, Nach einem Absturz von selbst neu starten: NyrexVJ startet nach der Wartezeit neu und lädt die letzte automatische Sicherung. Nach 5 Abstürzen hintereinander hört es auf.
- Das Fenster, das vor dem Beenden fragt, ist größer.
- Einstellungen, Leistung, Proxy-Kopien: Proxy-Kopien aller Videos erstellen schreibt kleine HAP-Kopien in der gewählten Breite. Mit Proxy-Kopien abspielen laufen die Kopien statt der Originale, um eine Show auf einem schwachen Laptop vorzubereiten. Auf dem Show-Rechner ausschalten.
- Einstellungen, Sync, als Follower: Fehlende Medien vom Master zeigt die Dateien, die der Show auf diesem Rechner fehlen, und Fehlende Medien holen kopiert sie über die Web-API des Masters in den Medienordner und verknüpft sie. Auf dem Master muss die Web-API an und für das Netzwerk offen sein.

## Was nicht in 0.131 ist {#new-131-limits}

- Der Twitch-Chat wurde nur mit einem lokalen Testserver ausprobiert, der Gamepad-Eingang ohne echtes Gamepad. Der Neustart nach einem Absturz wurde nur unter Linux ausprobiert.
- Die virtuelle Webcam gibt es nur unter Linux, und sie wurde mit dem Schreiben in eine Datei geprüft, nicht mit einem echten v4l2loopback-Gerät. Bildschirmaufnahme und Fensterliste wurden unter Windows und macOS nicht ausprobiert. Proxy-Kopien wurden mit der Warteschlange und den Dateinamen geprüft, nicht mit einer langen echten Umwandlung.
- Körper links, rechts und oben kommen aus der Personenmaske; es gibt keine Hand- oder Posenerkennung.
- Bezier-Griffe biegen das Warp-Raster; es gibt keine zusätzlichen Warp-Punkte zwischen den Rasterpunkten, und Polygon-Slices haben keinen Warp.
- Laser-Ausgabe, OMT, Stream Deck und mehrere Tonkanäle pro Ebene sind nicht gebaut. Pausenmarken in der Cue-Liste und Notizen an Cue-Punkten auch nicht.
- Beat Stutter wiederholt einzelne Bilder, keinen Abschnitt des Videos.
- Die Vorschau beim Drüberfahren in der Bibliothek hat noch keinen automatischen Test.

# Das Clip-Raster {#clip-grid}

Das Clip-Raster ist der Ort, an dem du spielst: anfangs vier Layer mal acht Spalten Zellen, bis zu acht Layer mal sechzehn Spalten, jede Zelle mit einem Clip, links eine Leiste mit Reglern für jeden Layer und darunter die Transportleiste. Dieses Kapitel behandelt die Zellen, wie du sie füllst und auswählst, die Layer-Leiste und das Starten auf den Takt.

## Zellen, Zeilen und Spalten {#cells}

Jedes Deck hat anfangs ein Raster aus 4 Layern mal 8 Spalten; eine Show kann auf 16 Layer mal 32 Spalten wachsen. Eine Zelle enthält einen Clip. Ein Klick auf eine Zelle spielt ihren Clip auf ihrem Layer ab, und der Layer spielt ihn weiter, bis du eine andere Zelle desselben Layers abspielst oder den Layer stoppst. Layer 1 ist der unterste Layer und Layer 4 der oberste, höhere Layer werden also über niedrigere gezeichnet.

Eine Spalte ist ein Satz Zellen, eine pro Layer. Ein Klick auf den Spaltenkopf oder die Taste `1` bis `8` spielt alle Zellen dieser Spalte auf einmal ab. So wechselst du einen ganzen Look mit einer Taste: Bau Looks als Spalten. Eine Zelle, bei der im Clip-Fenster Spalten-Trigger ignorieren gesetzt ist, bleibt davon ausgenommen, siehe [Folgeaktionen und Transport](#clip-window/clip-transport). Die obere Zeile des Rasters mit den Spaltenköpfen und die Leiste links bleiben sichtbar, wenn du ein Raster scrollst, das größer ist als sein Fenster.

Die Zelle, die du anklickst, ist die gewählte Zelle. Ein kleines Dreieck in ihrer oberen linken Ecke zeigt sie, und das Clip-Fenster arbeitet an ihr. Das Raster zeigt die Layer vom obersten (4) bis zum untersten (1), wie einen Stapel.

![Das Clip-Raster mit vier Layern und acht Spalten](clip-grid.webp)

## Das Raster füllen {#filling}

- Zieh einen Clip aus der Bibliothek auf eine Zelle, oder auf einen Spaltenkopf, um ihn in den gewählten Layer dieser Spalte zu legen.
- Wähl eine Zelle und klick einen Clip in der Bibliothek an. Der Clip kommt in die gewählte Zelle und spielt.
- Klick mit rechts auf eine Zelle und wähle Clip zuweisen, um einen Clip aus einer Liste aller Clips zu holen.
- Zieh eine Zelle auf eine andere Zelle, um den Clip zu kopieren. Kopiert wird nur der Clip: Die Zielzelle startet mit Standardwerten für Wiedergabe, Transport und Clip-Transformation.
- Halte beim Ziehen einer Zelle auf eine andere Zelle Umschalt gedrückt, um sie mit ihren Einstellungen zu verschieben. Die Beschriftung beim Ziehen sagt Mit Einstellungen verschieben.
- Klick mit rechts auf eine Zelle und wähle Zelle kopieren und dann in einer anderen Zelle Zelle einfügen. Die Tasten sind anfangs `Strg+C` und `Strg+V`.
- Klick mit rechts auf eine Zelle und wähle Zelle leeren, um sie zu leeren.

Eine leere Zelle zeigt einen Hinweis, wenn du den Zeiger darüber hältst. Legst du einen anderen Clip in eine Zelle, gehen ihre Einstellungen auf die Standardwerte zurück, denn sie gehören zur Zelle. [Kopieren, einfügen und die Reihenfolge ändern](#presets/clipboard) erklärt, was eine kopierte Zelle mitnimmt, und [Rückgängig und Wiederherstellen](#presets/undo), wie du eine Änderung zurücknimmst.

## Was eine Zelle zeigt {#cell-look}

Eine Zelle zeigt ein kleines Bild ihres Clips mit dem Namen unten. Hat das Preset der Zelle eine eigene Beschriftung gegeben, steht sie stattdessen da. Das Bild ist ein kleines Vorschaubild des Clips (160 x 90 Pixel). Ein paar weitere Markierungen:

- Eine Zelle, die gerade spielt, hat einen Rahmen in der Akzentfarbe und zeigt das Live-Bild ihres Layers, solange der Layer einen Clip rendert. Sonst wird das Vorschaubild abgedunkelt gezeigt.
- Die Zelle unter dem Zeiger hat einen hellen Rahmen, und eine Zelle in der Auswahl hat einen blauen Rahmen und eine blaue Tönung.
- Ein rotes Band **Datei fehlt** quer über der Oberkante sagt, dass der Clip im Moment keine Datei hat, siehe [Fehlende Dateien und die Medienverwaltung](#library/library-media).
- Eine leere Zelle ist ein dunkles Feld.

Halte den Zeiger einen Moment über eine Zelle, dann siehst du einen Tooltip mit den Mausaktionen: Klick spielt ab, Strg+Klick zeigt die Vorschau, Umschalt+Klick wählt einen Bereich, Strg+Umschalt+Klick fügt eine Zelle hinzu, Ziehen kopiert, Umschalt+Ziehen verschiebt, Rechtsklick für mehr.

## Abspielen und Vorschau {#playing}

Ein normaler Klick spielt die Zelle ab. Strg+Klick zeigt sie nur im Fenster Vorschau, und Nur Vorschau, nicht abspielen im Zellmenü macht dasselbe. Damit siehst du dir den nächsten Clip an, bevor das Publikum ihn sieht, und drückst dann Jetzt abspielen. Beides wählt die Zelle, das Clip-Fenster zeigt sie also.

Wie sich der Klick verhält, hängt vom Auslösemodus des Clips ab. Bei Normal startet der Clip bei jedem Klick, bei Umschalter stoppt ihn der nächste Klick, und bei Piano spielt er nur, solange du die Maustaste hältst. Das Startverhalten legt fest, ob er neu startet oder weiterläuft. Beides stellst du im Clip-Fenster ein, siehe [Folgeaktionen und Transport](#clip-window/clip-transport). Ist das Start-Raster an, wartet ein Klick auf den Beat, siehe [Auf den Takt starten](#clip-grid/quantize).

## Viele Zellen auswählen und ändern {#cell-selection}

Umschalt+Klick auf eine Zelle wählt das Rechteck von der zuletzt angeklickten Zelle bis zu dieser aus. Strg+Umschalt+Klick fügt eine einzelne Zelle hinzu oder nimmt sie wieder heraus. Ein normaler Klick oder Strg+Klick geht zurück auf eine Zelle. Gewählte Zellen haben einen blauen Rahmen, und eine Leiste unter dem Raster zeigt, was du mit ihnen tun kannst.

Die Leiste zeigt, wie viele Zellen gewählt sind, zum Beispiel 4 Zellen ausgewählt, und drei Knöpfe: **Verschieben oder kopieren...**, **Gemeinsame Einstellungen...** und **Auswahl aufheben**.

**Verschieben oder kopieren.** Der Knopf öffnet ein kleines Fenster. Wähle Layer und Spalte für die Zelle oben links der Auswahl mit den beiden Reglern Zelle oben links: Ebene und Zelle oben links: Spalte, wähle dann Verschieben oder Kopieren und drücke Anwenden. Die Clips nehmen ihre Schleifen-, Tempo- und Transport-Einstellungen und ihre Clip-Transformation mit. Passen die Zellen nicht ins Raster, ändert sich nichts und das Fenster sagt, warum. Es sagt auch, wie viele Clips gesetzt werden, wie viele Clips in den Zielzellen ersetzt werden und ob ein laufender Clip stoppt. Danach sagt eine Meldung, wie viele Clips verschoben oder kopiert wurden. Das ganze Verschieben ist ein Rückgängig-Schritt.

**Einstellungen für alle gewählten Clips.** Der Knopf Gemeinsame Einstellungen... öffnet ein Fenster mit diesen Einstellungen: Schleifenmodus, Clip-Tempo, Clip-Länge in Beats, Auslösemodus, Startverhalten, Quantisierung und Spalten-Trigger ignorieren. Hak eine Einstellung an, stell den Wert ein und drücke Anwenden. Nur die angehakten Einstellungen ändern sich, leere Zellen werden übersprungen. Haben die Zellen verschiedene Werte, steht im Fenster Verschiedene Werte. Ein Rückgängig-Schritt nimmt die Änderung zurück.

Folgeaktionen speichern eine Spalte ihres Layers. Ein Verschieben ändert diese Zahlen nicht, prüf sie also nach dem Verschieben von Zellen mit Folgeaktion.

## Farben für Zellen {#cell-colors}

Du kannst einer Zelle eine Farbe geben, um deine Clips nach Stimmung, Songteil oder DJ zu ordnen. Klick mit rechts auf eine Zelle, öffne Farbe und wähl eine von acht Farben, oder Keine Farbe, um sie zu entfernen. Die Zelle zeigt dann einen farbigen Streifen. Die Farbe ändert das Bild nicht.

- Sind mehrere Zellen ausgewählt, bekommen alle die Farbe, und das Menü sagt das.
- Gleiche Farbe für die ganze Ebene und Gleiche Farbe für die ganze Spalte färben eine ganze Zeile oder Spalte auf einmal.
- Die Farben sind Rot, Orange, Gelb, Grün, Cyan, Blau, Lila und Pink. Sie werden mit der Komposition und dem Deck gespeichert und mit der Zelle kopiert und eingefügt.
- Kommt ein anderer Clip in die Zelle oder wird sie geleert, verschwindet die Farbe.

## Die Layer-Leiste neben dem Raster {#layer-row}

Links neben dem Clip-Raster sitzt eine schmale Leiste mit den Reglern jedes Layers, anfangs etwa 144 Punkte breit (größer mit der Oberflächengröße). Jeder Layer hat einen Block in derselben Zeile wie der Layer im Raster. Ein Bild des Layers gibt es darin nicht, denn das Raster zeigt schon, was läuft.

Ein Block besteht aus diesen Teilen:

- Drei senkrechte Fader rechts im Block. Das farbige Buchstabenfeld ist der Griff des Faders und fährt mit dem Wert mit: **M** (grau) bewegt Ton und Bild zusammen: er multipliziert die Deckkraft des Layers und die Lautstärke seines Tons, 1,0 ändert nichts. **A** (rosa) ist die Lautstärke des Tons des Layers, von stumm bis +12 dB, dieselbe Lautstärke wie im Audio-Fenster. **V** (grün) ist die Deckkraft des Layers. Doppelklick auf einen Fader setzt ihn zurück. Unter den drei Fadern sitzen zwei Knöpfe, **A** und **B**: sie legen den Layer auf Crossfader-Bus A oder Bus B. Ein Klick auf den leuchtenden Knopf geht zurück auf Neutral. Ein neutraler Layer ignoriert den Crossfader.
- Links von den Fadern: das Kürzel **L1** bis **L4** mit dem Mischmodus des Layers daneben, darunter die Knöpfe **X** (stoppt den Clip des Layers), **B** (Bypass, blendet den Layer aus und behält seinen Clip) und **S** (Solo, zeigt nur die Layer mit Solo). Ein Klick auf das Kürzel wählt den Layer, das Layer-Fenster arbeitet dann an ihm, und das Kürzel wird mintgrün.
- **<** und **>** in der untersten Zeile: der vorherige und der nächste Clip des Layers in seiner Zeile des Rasters. Spielt auf dem Layer kein Clip, startet **>** den ersten und **<** den letzten Clip. Leere Zellen werden übersprungen, und am Ende der Zeile springt der Schritt ans andere Ende. Die beiden Knöpfe leuchten, solange der Auto Pilot des Layers rückwärts oder vorwärts läuft.

Ein dünner farbiger Rand links am Block zeigt den Zustand: der Layer spielt, er ist im Bypass oder er hat Solo. Fahre über das Kürzel, um Mischmodus, Bus, Auto Pilot und Übergang zu sehen. **Rechtsklick** auf den Block, das Kürzel, einen Knopf oder einen Fader öffnet das Menü des Layers:

- **Clip stoppen**, **Vorheriger Clip** und **Nächster Clip**.
- **Crossfader-Bus** (Neutral, A, B).
- **Auto Pilot** (Aus, Nächster, Vorheriger, Zufall, Mischen, jeder Clip einmal). Es ist der Layer-Autopilot des Clip-Fensters, siehe [Follow-Aktionen und Transport](#clip-window/clip-transport).
- **Übergang**: Aus oder einer der Übergangstypen (dieselbe Liste wie bei den Deck-Übergängen) und ein Regler für die Dauer von 0 bis 10 Sekunden. Wählst du einen Typ bei Dauer 0, wird 1 Sekunde gesetzt. Bei 0 wechselt der Clip sofort, wie bisher. Bei einer Dauer über 0 blendet das alte Bild des Layers mit dem gewählten Typ ins neue. Während der Überblendung hält der Layer zwei zusätzliche Bilder und gibt sie nach 300 Bildern Ruhe wieder frei. Ein Deck-Wechsel behält seinen eigenen Übergang, siehe [Decks und Übergänge](#decks).
- **MIDI lernen** für die drei Fader, Stopp, Bypass, Solo, vorherigen und nächsten Clip, die beiden Busse, die drei Auto-Pilot-Arten und die Übergangsdauer. Der nächste Regler oder die nächste Taste, die du bewegst, wird zugewiesen.
- **Fader und Übergang zurücksetzen** setzt M, A und V und den Übergang zurück.
- Darunter das gewohnte Layer-Menü des Rasters.

### Der Composition-Block {#composition-strip}

Der Block über den Layern trägt das Kürzel **Komp** und enthält die Regler der ganzen Komposition: die Fader **M**, **A** und **V** mit ihren Buchstabenfeldern als Griff, einen Regler für den **Crossfader** zwischen Bus A und Bus B, die Knöpfe **A** und **B** unter den Fadern (Crossfader ganz auf Bus A oder auf Bus B), den Knopf **-** (Crossfader in die Mitte), den Knopf **X** (stoppt alle Clips), den Knopf **B** (alles umgehen: schwärzt den Ausgang und lässt jeden Clip weiterlaufen) und den Knopf **T** (die Übergangseinstellungen zwischen Decks: Typ, Beat-Sync, Schläge oder Sekunden). M skaliert die Deckkraft jedes Layers und die Lautstärke des ganzen Tons, A ist der Master-Pegel des Tons und V der Master-Pegel des Bilds. Rechtsklick auf das Kürzel oder einen Knopf öffnet ein Menü mit Alle Clips stoppen, Alles umgehen, Crossfader, Übergang, MIDI lernen und Fader zurücksetzen.

### Größe, Breite und Speichern {#layer-strip-settings}

Der Kopf der Leiste zeigt den Namen des Arbeits-Decks, einen kleinen Knopf, der die Leiste schmal macht (es bleiben nur das Kürzel, X, B, S und ein dünner Deckkraft-Balken, 58 Pixel), und einen Knopf mit drei Punkten. Sein Menü hat Schmale Leiste, Kompositionszeile zeigen, die Breite (100 bis 240 Pixel), die Größe (80 bis 125 Prozent) und Ebenenleiste zurücksetzen. Die Einstellungen der Leiste gehören zum Arbeitsbereich: sie werden mit dem Layout gespeichert und kommen mit ihm zurück, und ein Arbeitsbereich aus der Zeit vor der Leiste lädt mit der Standardleiste. Die Fader, der Bus, der Auto Pilot und der Übergang gehören zur Komposition: sie stehen in Presets, Decks und Shows, und eine ältere Datei lädt mit M auf 1,0 und ohne Layer-Übergang.

Jeder Regler hat eine ID, so erreichen ihn MIDI, OSC, die Weboberfläche, die REST-API, die Timeline und der Ereignisgraph: `layer/N/mix`, `layer/N/opacity`, `sound/layer/N/level`, `layer/N/bus-a`, `layer/N/bus-b`, `layer/N/previous`, `layer/N/next`, `layer/N/autopilot-next`, `layer/N/autopilot-previous`, `layer/N/autopilot-random`, `layer/N/transition-time`, `master/mix`, `master/level`, `sound/master/level`, `master/stop` und die Crossfader-Ziele aus [Busse, Gruppen und der Crossfader](#layers/crossfader-mixer).

> Tipp: Mit Rechtsklick auf einen Regler setzt du ihn auf seinen Standardwert zurück. Das geht bei den meisten Reglern im Programm. Die Felder Minus und Plus links vom Balken ändern den Wert um ein Prozent des Bereichs (ganze Zahlen um eins) und wiederholen sich, solange du sie hältst; um einen Wert einzutippen, doppelklicke die Zahl oder den Balken oder halte `Strg` und klicke den Balken; `Eingabe` bestätigt und `Esc` bricht ab. Felder, die du mit der Maus ziehst, nehmen eine getippte Zahl an, wenn du sie ohne Bewegung anklickst.

## Sperren, Fader-Start und der erste Clip {#layer-lock}

Drei Schalter im Rechtsklick-Menü eines Layers ändern, wie der Layer Clips startet und stoppt. Jeder zeigt eine kleine Markierung am Layer in der Leiste, und sein Tooltip sagt, was er tut.

- **Inhalt sperren.** Solange er an ist, behält der Layer den Clip, der spielt: Kein anderer Clip startet darauf, weder per Klick, Spalte, Taste, MIDI, OSC, Weboberfläche noch per Follow-Aktion, und der Clip lässt sich nicht stoppen. Zelle leeren ist für die spielende Zelle ausgegraut. Deckkraft, Effekte und alles andere wirken weiter. Nimm es für ein Logo oder einen Hintergrund, der die ganze Show über bleiben muss.
- **Fader-Start.** Jedes Mal, wenn der Fader des Layers von null hochkommt, startet der Clip wieder von vorn. Zieh den Fader runter, wähl den Moment, schieb ihn hoch, und der Clip läuft ab seinem ersten Bild.
- **Ersten Clip beim Laden starten.** Wird eine Komposition oder ein Deck geladen, startet der Layer den Clip in seiner ersten belegten Zelle von selbst. Ohne den Schalter beginnt eine geladene Komposition wie bisher mit leeren Layern.

Alle drei werden mit der Komposition gespeichert und sind anfangs aus. Eine Komposition, bei der keiner an ist, wird wie bisher gespeichert.

## Größere Raster {#grid-size}

Eine Show beginnt mit 4 Layern und 8 Spalten und kann auf 16 Layer und 32 Spalten wachsen. Das + nach dem letzten Spaltenknopf fügt eine Spalte hinzu, + Ebene über dem obersten Layer einen Layer. Das Rechtsklick-Menü eines Spaltenknopfs fügt davor oder dahinter eine Spalte ein, dupliziert sie, verschiebt sie nach links oder rechts oder entfernt sie; das Menü eines Layer-Namens macht dasselbe mit Layern (darüber oder darunter einfügen, duplizieren, verschieben, entfernen). Jedes Deck der Show ändert sich mit, ebenso die Ton-Kanalzüge, die Knöpfe und die Animationen, die auf einen Layer zeigen, Layer 2 ist also immer der zweite Layer von unten. In die Datei kommen nur die Layer und Spalten, die benutzt sind, eine Show mit 4 mal 8 bleibt also so klein wie vorher und öffnet sich auch in älteren Versionen. Eine Resolume-Komposition mit bis zu 16 Layern und 32 Spalten kommt ganz herein.

Auch die Deck-Tabs haben ein Menü: Farbe gibt dem Tab einen Farbstreifen, Hier ein leeres Deck einfügen schafft Platz, Nach links und Nach rechts ändern die Reihenfolge, und Deck aus einer gespeicherten Show holen kopiert ein Deck aus einer anderen Show-Datei in diese.

## Layer-Gruppen {#groups-four}

Es gibt acht Layer-Gruppen. Jede Gruppe im Layer-Fenster hat Bypass, Solo (nur Gruppen mit Solo werden gezeigt), Auswerfen (stoppt die Clips jedes Layers der Gruppe), Tempo (multipliziert das Tempo jedes Layers der Gruppe, 0,1- bis 4-fach) und eine Reihe Spalte spielen, die eine Spalte nur auf den Layern dieser Gruppe startet. Eine Gruppe kann auch ihren eigenen Spalten-Autopiloten haben, siehe [Der Spalten-Autopilot](#show-tools/column-pilot).

## Auf den Takt starten {#quantize}

Das Menü Quantisierung im Trigger-Fenster (Bereich Clip-Start) bestimmt, wann ein Start passiert. Aus startet alles sofort, wie bisher. Beat, Takt, 2 Takte und 4 Takte halten einen Start bis zum nächsten Beat, Takt, zweiten oder vierten Takt der Beat-Uhr zurück, sodass ein Clip oder eine ganze Spalte genau auf dem Raster einsetzt, auch wenn du ein bisschen zu früh oder zu spät drückst.

Es gilt für jeden Weg, etwas zu starten: Klick auf eine Zelle oder einen Spaltenkopf, die Tasten `1` bis `8`, einen Deck-Knopf, MIDI, OSC, die Weboberfläche, Cues und die Zeitleiste. Jetzt abspielen im Vorschaufenster, einen Clip aus der Bibliothek in eine Zelle legen und der Start von der Befehlszeile bleiben sofort, weil du dort den Clip ausdrücklich jetzt wolltest. Ein kleiner Zähler neben dem Menü zeigt, wie viele Starts warten. Startest du denselben Layer, dieselbe Spalte oder ein Deck vor dem Beat zweimal, zählt nur der letzte. Auch eine Folgeaktion oder der Layer-Autopilot, die den nächsten Clip starten, warten auf das Raster, und wer einen Layer von Hand startet oder leert, bricht einen wartenden Start ab.

Das Raster des Trigger-Fensters gilt für Spalten und Decks. Ein einzelner Clip kann ein eigenes Raster haben: Die Einstellung Quantisierung im Clip-Fenster bietet Wie im Deck, Aus, Beat, Takt, 2 Takte und 4 Takte. Wie im Deck nimmt das Raster des Trigger-Fensters. Bei einer anderen Wahl wartet dieser Clip auf sein eigenes Raster, ein Clip kann also auf dem Beat starten, während der Rest sofort startet, oder umgekehrt.

Geht die Beat-Uhr verloren oder ist die Show pausiert, wartet nichts auf einen Beat, der nicht kommt: Starts passieren sofort, und die Uhr rastet von selbst wieder ein, wenn der Beat zurückkehrt. Höchstens 32 Starts können warten, der 33. startet sofort. Ein Start wartet nie länger als 30 Sekunden. Die Einstellung wird mit deinen anderen Einstellungen gespeichert.

> Tipp: Nimm Takt, solange du mit einem Controller spielst, und Aus beim Proben. Du kannst sie jederzeit mit der Maus umschalten, ein Neustart ist nicht nötig.

# Decks und Übergänge {#decks}

Ein Deck ist ein vollständiger Satz aus Clips, Layern und Effekten, und du hast 16 davon. Dieses Kapitel zeigt, wie du zwischen ihnen wechselst, wie der Übergang zwischen zwei Decks funktioniert und wo die Transportleiste und das Trigger-Fenster ihn einrichten.

## Sechzehn Decks {#sixteen}

Die Deck-Leiste wechselt die Decks. Sie ist die erste Zeile der Transportleiste, die direkt unter dem Clip-Raster sitzt. Jedes Deck ist ein vollständiger Satz: alle Layer und Spalten der Show, Effekte, Farben. Ein neues Deck übernimmt mit einem Übergang statt mit einem harten Schnitt.

- **Reiter.** In der Standard-Optik ist jedes benutzte Deck ein Reiter mit seinem Namen. Das Deck, auf dem du bist, leuchtet in der Akzentfarbe, und ein Deck, das gerade ausblendet, bleibt in einer abgedunkelten Akzentfarbe, bis der Übergang endet. Leere Decks haben keinen Reiter. Der Knopf **+** am Ende der Reiter startet das nächste freie Deck.
- **Auswahl.** Passen die Reiter nicht in die Breite, klappen sie zu einem Knopf zusammen, Deck und die Nummer. Er öffnet eine Auswahl mit allen 16 Decks in zwei Reihen zu acht. Leere Decks sind dort abgedunkelt und starten leer, wenn du sie anklickst.
- **Hoher Kontrast.** Mit der Optik Hoher Kontrast zeigt die Leiste statt der Reiter 16 nummerierte Knöpfe und die Beschriftung Decks und klappt zur Auswahl zusammen, wenn das Fenster schmal ist.
- **Vorheriges und nächstes.** Die Knöpfe **<** und **>** gehen zum vorherigen und nächsten benutzten Deck. Hältst du den Zeiger über ein Deck, siehst du seinen Namen und den Hinweis, dass ein Klick weich dorthin wechselt.

Ein Deck enthält die Layer mit ihren Spalten voller Clips und allen Einstellungen der Layer, die acht Layer-Gruppen und den Master (Pegel, Farbkorrektur, Audio-Reaktionen, Effekte und Transformation). Das Tempo und das Beat-Raster, die Übergangs-Einstellungen, der Crossfader, die Makros und LFOs, die Auflösung und der Ton-Mixer gehören nicht zu einem Deck, sie sind in jedem Deck dieselben.

## Decks wechseln {#deck-switch}

Ein Deck-Wechsel ist ein Start wie jeder andere. Ist im Trigger-Fenster ein Quantisierungs-Raster an, wartet ein Klick auf ein Deck bis zum nächsten Beat oder Takt, und ein kleiner Zähler zeigt, dass ein Start wartet. Decks und Spalten benutzen immer dieses eine Raster, eine Einstellung pro Deck gibt es nicht. Siehe [Auf den Takt starten](#clip-grid/quantize).

Wenn der Wechsel passiert, spielt das alte Deck während des Übergangs weiter, und das neue Deck blendet darüber ein. Die Layer des neuen Decks starten ihre Uhren wieder bei null, der Layer-Autopilot beginnt von vorn, und Rückkopplungs-Effekte des neuen Decks starten mit einem sauberen Bild. Ein Übergang unter 0,05 Sekunden ist ein Schnitt.

Tasten: `Bild auf` und `Bild ab` springen zum vorherigen und nächsten benutzten Deck, `Strg+1` bis `Strg+8` zu den Decks 1 bis 8 und `Strg+Umschalt+1` bis `Strg+Umschalt+8` zu den Decks 9 bis 16. Auch MIDI, OSC und die anderen Steuerwege können Decks wechseln.

## Übergänge {#transitions}

| Übergang | Aussehen |
| --- | --- |
| Fade | Weiche Überblendung |
| Dissolve | Körniges Durchbrennen mit leuchtender Kante |
| Zoom | Zieht durch das alte Bild ins neue |
| Wipe | Weiche diagonale Wischblende |
| Radial | Ein Kreis, der sich von der Mitte aus öffnet |
| Spin | Beide Bilder drehen sich ineinander |
| Slide | Das neue Deck schiebt sich von der Seite herein |
| Pixelate (Pixel) | Das Bild zerfällt beim Wechsel in grobe Blöcke und setzt sich wieder zusammen |
| Glitch | Zerrissene Streifen mit Farbversatz, einige zeigen schon das neue Deck |
| Blinds (Jalousie) | Senkrechte Streifen, die sich wie eine Jalousie öffnen |
| Ripple (Wellen) | Eine Welle läuft von der Mitte nach außen und trägt das neue Bild herein |
| Flash (Blitz) | Ein weißer Blitz deckt den Schnitt |
| Blur (Weichzeichner) | Das alte Bild verwischt, das neue wird scharf |
| Checker (Schachbrett) | Ein Raster aus Kacheln kippt in einer diagonalen Welle vom alten ins neue Bild |
| Frost | Das Bild friert zu und taut ins neue auf |
| Shift RGB | Rot, Grün und Blau driften auseinander und finden im neuen Bild wieder zusammen |
| To White | Das alte Bild blendet nach Weiß, dann kommt das neue aus dem Weiß |

Wähl den Übergang und seine Länge im Trigger-Fenster. Stell die Länge in Sekunden ein (0 bis 10), oder hak Beat-Sync an, um in Beats zu zählen (1 bis 32), damit der Wechsel dem Tempo folgt. Anfangs ist der Übergang Fade und die Länge 1,5 Sekunden, oder 4 Beats mit Beat-Sync. Bei 128 BPM sind 4 Beats 1,875 Sekunden. Die Transportleiste hat dieselbe Liste Übergang und, wenn sie breit genug ist, Beat-Sync. Wenn du mitten in einem Übergang noch einmal wechselst, friert NyrexVJ das Bild ein, das du gerade siehst, und blendet von dort aus über, es gibt also nie einen Sprung.

Die Übergangs-Einstellungen werden mit dem Projekt gespeichert und gelten für jedes Deck. Ein einzelner Layer kann auch für sich von einem Clip zum nächsten überblenden, siehe [Der Layer-Übergang](#layers/layer-transition).

## Eigene Übergänge {#custom-transitions}

Eine Shader-Datei mit der Zeile `#pragma nyrexvj transition` ist ein eigener Übergang, ebenso eine ISF-Datei mit den Eingängen `startImage` und `endImage`. Leg sie in den Shader-Ordner (siehe [Eigene Shader](#shaders)), dann erscheint sie in der Übergangsliste, in der Transportleiste und im Trigger-Fenster, unter Deine Übergänge. Wähl sie wie einen eingebauten. Die 15 eingebauten Übergänge bleiben genau, wie sie waren.

Ein Übergang lässt sich auch ohne Code aus Nodes bauen, siehe [Übergänge aus Nodes](#nodes/nodes-transitions).

In der Datei ist `colFrom(vUv)` das Bild des ausgehenden Decks, `colTo(vUv)` das Bild des eingehenden Decks und `uProgress` läuft von 0 bis 1, solange der Übergang geht. Die `param`-Zeilen der Datei werden zu Reglern unter Shader-Regler im Trigger-Fenster, ihre Werte werden mit den Deck-Einstellungen gespeichert. Das Trigger-Fenster zeigt die Regler und die Vorschau.

![Das Trigger-Fenster mit einem eigenen Übergang, seinen Reglern und der Vorschau](trigger-window.webp)

Unter den Reglern stehen eine Vorschau mit einem Fortschritts-Regler (sie zeigt zwei Beispielbilder, nicht deine Show), der Knopf Beispiel-Übergang erstellen, der eine kleine funktionierende Datei in den Shader-Ordner schreibt, und Im Shader-Editor bearbeiten.

Ist die Datei gelöscht, hat einen Fehler oder lässt sich nicht kompilieren, benutzt der Deck-Wechsel den eingebauten Übergang, der daneben gewählt ist, das Trigger-Fenster sagt in Rot, warum, und die Show läuft weiter. Du reparierst die Datei, und der nächste Wechsel benutzt sie. Was die Datei benutzen kann und was nicht, steht im Dokument docs/SHADERS.md des Projekts, im Abschnitt Your own transitions.

## Auto-Wechsel {#auto-cycle}

Hak Auto-Wechsel an und wähl mit dem Regler alle eine Anzahl Beats von 4 bis 128 (anfangs 16). NyrexVJ geht dann von selbst durch die benutzten Decks und wechselt in diesem Abstand. Das ist gut für die ruhige Stunde einer Party, wenn du die Regler jemand anderem überlassen willst.

Auto-Wechsel zählt auf der Beat-Uhr, wechselt also bei Vielfachen dieser Beat-Zahl, und eine pausierte Show wechselt nicht. Er braucht mindestens zwei benutzte Decks und geht zum nächsten benutzten Deck, dann wieder rundherum. Läuft zur gegebenen Zeit noch ein Übergang, wird dieser Wechsel übersprungen.

## Mit Decks arbeiten {#deck-menu}

Klick mit rechts auf einen Deck-Knopf oder Reiter. Das Menü zeigt den Namen des Decks und hat diese Einträge:

- **Umbenennen...** öffnet ein kleines Feld für einen kurzen Namen (bis zu 47 Byte). Mit Enter übernimmst du ihn. Ein leerer Name geht zurück auf Deck und die Nummer.
- **Aktuelles Deck hierher kopieren** kopiert alles vom Deck, auf dem du bist, mit seinem Namen in dieses Deck. Beim aktuellen Deck ist der Eintrag ausgegraut.
- **Mit Werks-Look füllen** listet die Werks-Looks. Ein Klick legt diesen Look in dieses Deck. Ein Look, der mit der aktuellen Version gekommen ist, ist in der Liste mit neu markiert.
- **Deck leeren** leert das Deck, behält es aber. Ist es das Deck, auf dem du bist, wird es sofort und ohne Übergang geleert.
- **Deck entfernen** nimmt das Deck aus der Benutzung, sein Reiter verschwindet also. Beim letzten benutzten Deck ist der Eintrag ausgegraut. Entfernst du das Deck, auf dem du bist, wechselt NyrexVJ zuerst zum nächsten benutzten Deck.

Im Tab Presets lädt ein Klick auf einen Werks-Look ihn ins aktuelle Deck, und die Schaltfläche Decks mit Werks-Looks füllen legt 16 Looks auf einen Schlag in die 16 Decks. Bild auf und Bild ab springen zum vorherigen und nächsten benutzten Deck, und `Strg+1` bis `Strg+8` sowie `Strg+Umschalt+1` bis `Strg+Umschalt+8` springen zu den Decks 1 bis 16.

Decks werden mit einem Preset und mit der Sitzung gespeichert. [Presets und Sitzungen](#presets) erklärt, was genau abgelegt wird. Das Kopieren und Einfügen einer einzelnen Zelle, eines Layers oder eines Effekts und Rückgängig stehen unter [Kopieren, einfügen und die Reihenfolge ändern](#presets/clipboard) und [Rückgängig und Wiederherstellen](#presets/undo).

## Die Transportleiste {#transport-bar}

Unter dem Clip-Raster, und unter der Leiste für gewählte Zellen, sitzt die Transportleiste. Ihre erste Zeile ist die oben beschriebene Deck-Leiste. Die zweite Zeile hat von links:

- **BPM**: ein Feld, das du ziehst oder in das du tippst (40 bis 240, anfangs 128), **-** und **+** für ein BPM und, wenn Platz ist, **/2** und **x2**. Die Knöpfe halten den Wert zwischen 40 und 240.
- **Tap** stellt das Tempo aus deinen Taps ein, auch mit der Leertaste. **Neu sync** beginnt die Beat-Zählung wieder bei 1.
- **Abspielen** lässt den Tempo-Takt und alle Clip-Bewegung laufen. **Pause** hält beides an. **Stopp** hält an und beginnt die Beat-Zählung wieder bei 1.
- **Beat 2/4**, der Schlag im Takt, mit kleinen Strichen, die sich mit dem Schlag füllen, und **Phase**, die Position im Schlag von 0 bis 1.
- **Übergang**, **Beat-Sync** und **Auto-Wechsel**, wie im Trigger-Fenster.

Die Leiste passt sich der Breite des Fensters an. Ist das Fenster schmal, fallen Regler rechts weg, zuerst Beat-Sync und Auto-Wechsel und dann die Liste Übergang, und in einem sehr schmalen Fenster noch mehr. Im Trigger-Fenster ist immer alles da. Während ein Übergang läuft, zeigt eine dünne Linie am unteren Rand des Fensters seinen Fortschritt. Mehr zu Tempo und Beat-Uhr steht unter [Tempo und Beat-Clock](#modulation/tempo).

## Das Trigger-Fenster {#trigger-window}

Das Trigger-Fenster enthält die Einstellungen dafür, wie Dinge starten und wechseln. Von oben nach unten:

- **Clip-Start**: Quantisierung mit Aus, Beat, Takt, 2 Takte und 4 Takte. Eine Zahl neben der Liste sagt, wie viele Starts warten. Die Wahl wird mit deinen Einstellungen gespeichert.
- **Übergang**: Typ, der Haken Beat-Sync, Länge (Sekunden, oder Beats mit Beat-Sync), der Haken Auto-Wechsel und sein Regler alle. Darunter kommen die Regler und die Vorschau eines eigenen Übergangs, oben beschrieben.
- **Beat-Raster**: Schläge pro Takt (2 bis 8, anfangs 4), Verschieben mit den Knöpfen **<<** und **>>**, die das Raster um einen Sechzehntel-Schlag nach früher oder später schieben, **Auf Schlag einrasten**, das das Raster am nächsten Schlag ausrichtet, ohne die Zählung zu ändern, und **Takt beginnt hier**, das den nächsten Schlag zum ersten Schlag des Takts macht. Die beiden Knöpfe **-** und **+** daneben machen die Beat-Uhr um 8 Prozent langsamer oder schneller, solange du sie hältst, wie wenn man eine Platte bremst oder anschiebt. Siehe [Das Beat-Raster](#modulation/beat-grid).
- **Tempo**: der Haken BPM mit Audio synchronisieren, daneben das erkannte BPM. Dieser Teil erscheint nur, solange ein Audio-Eingang aktiv ist.

# Layer und Mischmodi {#layers}

Ein Deck hat vier bis sechzehn Layer, die übereinander gezeichnet werden. In diesem Kapitel geht es darum, was ein Layer kann: Deckkraft und Mischmodus, Bypass und Solo, die Busse und Gruppen mit dem Crossfader, den Layer-Übergang, das Verschieben und Drehen des Bildes und das Reagieren auf die Musik.

## Der Layer-Stapel {#stack}

Ein Deck hat anfangs vier Layer und bis zu acht. NyrexVJ zeichnet Layer 1 zuerst und jeden höheren Layer darüber. Jeder Layer hat seinen eigenen Clip, Deckkraft, Mischmodus, Geschwindigkeit, Skalierung, Farben, Farbkorrektur, Audio-Reaktionen und vier Effekt-Slots. Die Effekte eines Layers verändern nur diesen Layer, die Master-Effekte verändern alles.

Klick auf das Kürzel L1 bis L4 in der Layer-Leiste oder auf eine der Zahlen oben im Layer-Fenster, um einen Layer zu wählen. Die Fenster Layer und Clip zeigen dann seine Einstellungen. Das Master-Fenster ändert sich nicht mit dem Layer, es geht immer um das ganze Bild. In der deutschen Oberfläche heißt ein Layer Ebene, das Layer-Fenster also Ebene.

## Das Layer-Fenster {#layer-window}

Das Layer-Fenster arbeitet am gewählten Layer. Von oben nach unten hat es:

- Die Knöpfe **1** bis **4**, um den Layer zu wählen, und daneben den Namen des Clips, der auf ihm spielt, oder kein Clip.
- Den Bereich **Video** mit **Deckkraft** (0 bis 1, anfangs 1), der Liste **Mischen** (anfangs Normal), der Liste **Gruppe** (Keine Gruppe, Gruppe 1 oder Gruppe 2), der Liste **Bus** (Neutral, Bus A oder Bus B) und den beiden Knöpfen **B** für Bypass und **S** für Solo. Solange der Layer in einer Gruppe ist, ist Bus ausgegraut und zeigt den Bus der Gruppe.
- **Audio-Reaktivität**, siehe [Auf Musik reagieren](#layers/layer-mods).
- **Effekte**, die vier Effekt-Slots des Layers, siehe [Das Effekt-Rack eines Layers](#layers/layer-effects).
- **Transformation**, siehe [Bilder verschieben, skalieren und drehen](#layers/transform).

Audio-Reaktivität und Effekte sind offen, wenn du das Fenster zum ersten Mal siehst, Transformation ist zugeklappt. Geschwindigkeit, Skalierung, die Farben und die Farbkorrektur eines Layers stehen nicht hier, sie sind im [Clip-Fenster](#clip-window/look). Der Fader M, der Übergang und die anderen Regler der Leiste stehen unter [Die Layer-Leiste neben dem Raster](#clip-grid/layer-row).

## Deckkraft und Mischmodus {#opacity-blend}

Deckkraft blendet den Layer von unsichtbar bis voll sichtbar ein. Ein Layer mit Deckkraft null wird gar nicht gezeichnet, ein verborgener Layer kostet also nichts. Du stellst sie mit dem Regler Deckkraft im Layer-Fenster oder mit dem Fader V in der Layer-Leiste ein, es ist derselbe Wert. Der Fader M der Leiste multipliziert sie, ein Layer mit M auf 0 wird also auch nicht gezeichnet. Den Mischmodus wählst du im Layer-Fenster und in der Layer-Leiste. Er bestimmt, wie sich der Layer mit dem Bild darunter mischt. Das sind die 23 Modi:

| Modus | Was er macht |
| --- | --- |
| Normal | Der Layer deckt das Bild darunter ab, entsprechend seiner Deckkraft |
| Add | Addiert das Licht beider, ein Leuchten, das nie dunkler wird |
| Screen | Hellt auf wie zwei Projektoren auf derselben Leinwand |
| Multiply | Dunkelt ab, Schwarz bleibt Schwarz, Weiß ändert nichts |
| Subtract | Zieht die Helligkeit des Layers vom Bild darunter ab |
| Difference | Zeigt, wie stark sich die beiden Bilder unterscheiden, gut für Konturen |
| Exclusion | Eine weichere Difference mit weniger Kontrast |
| Overlay | Verstärkt den Kontrast des Bildes darunter, der Layer dient als Muster |
| Soft Light | Eine sanfte Version von Overlay |
| Hard Light | Eine kräftige Version von Overlay |
| Lighten | Behält an jeder Stelle das hellere von beiden |
| Darken | Behält an jeder Stelle das dunklere von beiden |
| Color Dodge | Hellt das Bild darunter stark auf, wo der Layer hell ist |
| Linear Burn | Dunkelt das Bild darunter stark ab, wo der Layer dunkel ist |
| Color Burn | Dunkelt das Bild darunter stark ab, wo der Layer dunkel ist, mit mehr Kontrast als Linear Burn |
| Difference I | Die umgekehrte Differenz: wo sich die beiden Bilder gleichen, wird es hell |
| Cut | Ein harter Wechsel: über halber Deckkraft deckt der Layer das Bild darunter, darunter ist er weg |
| Luma Key | Die Deckkraft ist eine Schwelle: Teile des Layers, die heller sind, zeigen sich voll, dunklere fallen weg |
| Luma Key I | Wie Luma Key, nur umgekehrt: dunkle Teile zeigen sich, helle fallen weg |
| Luma is Alpha | Die Helligkeit des Layers wird zu seiner Durchsichtigkeit, Schwarz ist durchsichtig, Weiß deckt |
| Displace | Verschiebt das Bild darunter zur Seite, je nach Helligkeit des Layers, statt ihn einzumischen |
| 50 Mask | Die erste Hälfte der Deckkraft nimmt die Helligkeit des Layers als Maske für das Bild darunter, die zweite Hälfte blendet den Layer selbst ein |
| RGB | Tauscht beim Hochziehen der Deckkraft erst den Rot-, dann den Grün-, dann den Blaukanal des Layers ein |

> Tipp: Schwarz zählt bei Add und Screen als nichts. Ein heller Clip auf schwarzem Hintergrund zeigt mit Add nur seine hellen Teile, und genau das willst du bei den meisten Neon-Looks.

Dieselben Modi und ein Deckkraft-Regler gibt es auch für jede der beiden Gruppen, und die ersten 16 davon (bis Difference I) für jeden Effekt in einem Slot (bei einem Layer, bei einer Gruppe und beim Master). Ein Clip kann seinen eigenen Mischmodus mitbringen, siehe [Clip-Mischung](#clip-window/clip-mixing). Ein Mischmodus wirkt innerhalb des Busses oder der Gruppe des Layers, siehe [Busse, Gruppen und der Crossfader](#layers/crossfader-mixer).

## Die Layer darunter maskieren {#layer-mask}

Ebenen darunter maskieren im Rechtsklick-Menü eines Layers macht aus dem Layer eine Maske. Der Layer selbst ist nicht zu sehen. Seine Helligkeit stanzt das Bild von allem darunter aus: Wo die Maske weiß ist, bleiben die Layer darunter, wo sie schwarz ist, werden sie schwarz, und Grau dunkelt sie ab. Ein Text-Clip, eine Form aus dem Clip Creator oder ein Schwarzweiß-Video sind gute Masken.

- Die Layer über der Maske bleiben unberührt, du kannst also einen Rahmen oder ein Logo über das ausgestanzte Bild legen.
- Die Deckkraft des Masken-Layers bestimmt, wie stark er stanzt: Bei null wird nichts ausgestanzt.
- Die Effekte des Masken-Layers verändern die Maske, ein Weichzeichner gibt ihr zum Beispiel weiche Kanten.
- Solange der Schalter an ist, wird der Mischmodus des Layers nicht benutzt. Schalte ihn aus, und der Layer wird wieder mit seinem Mischmodus gezeichnet.

Nur die Ebene darunter maskieren im selben Menü stanzt nur den Layer direkt unter dem Masken-Layer aus. Dieser Layer wird dort durchsichtig, wo die Maske dunkel ist, und behält seine eigene Deckkraft und seinen Mischmodus, und die Layer weiter unten bleiben, wie sie sind, und scheinen durch. So kannst du ein Video in die Form eines Textes stanzen und den Hintergrund darunter behalten. Auf Layer 1, dem untersten Layer, ist der Eintrag grau, weil darunter nichts zum Ausstanzen liegt.

Der Schalter wird mit der Komposition gespeichert. Eine Komposition ohne Maske wird wie bisher gespeichert. Ein Programm vor 0.123 kennt Nur die Ebene darunter maskieren nicht und zeichnet einen solchen Layer als normalen Layer.

## Bypass, Solo und Stopp {#bypass-solo}

Bypass überspringt einen Layer, als wäre er nicht da, samt allen Effekten, und behält seinen Clip. Solo zeigt nur die Layer mit Solo, und du kannst mehr als einen auf Solo setzen. Stopp nimmt den laufenden Clip vom Layer. Bypass und Solo sind die Knöpfe **B** und **S** im Layer-Fenster und in der Layer-Leiste, Stopp ist der Knopf **X** in der Leiste. Alle drei sind auch per OSC und MIDI erreichbar.

## Busse, Gruppen und der Crossfader {#crossfader-mixer}

Normalerweise liegen alle Ebenen in einem Stapel und du siehst alle. Wenn du zwei Seiten gegeneinander spielen willst, legst du Ebenen auf einen Bus. Wenn du mehrere Ebenen wie eine behandeln willst, legst du sie in eine Gruppe. Solange du das nicht benutzt, ändert sich nichts.

- **Bus.** Im Ebenen-Fenster legt Bus die gewählte Ebene auf Neutral (Voreinstellung), Bus A oder Bus B. Der Crossfader im Master-Fenster, Abschnitt Mixer, mischt A und B. Ganz links ist nur A zu sehen, ganz rechts nur B. Ebenen auf Neutral bleiben vom Crossfader unberührt und liegen über der Mischung, zum Beispiel ein Logo. Mit Neutrale Ebenen unter A und B liegen sie stattdessen darunter.
- **Verlauf.** Linear hält die Summe gleich. Konstante Leistung vermeidet den Einbruch in der Mitte, wenn A und B verschiedene Bilder sind. Beide in der Mitte zeigt beide Seiten voll, wenn der Fader in der Mitte steht. Harter Schnitt springt in der Mitte von A auf B. Die Zahlen stehen in der Tabelle unten.
- **Gruppe.** Im Ebenen-Fenster legt Gruppe die Ebene in Gruppe 1 oder Gruppe 2. Im Master-Fenster, Abschnitt Gruppen, hat jede Gruppe einen Bus, eine Deckkraft, einen Mischmodus, einen Bypass-Schalter und vier eigene Effekt-Plätze. Die Effekte wirken auf die Ebenen der Gruppe zusammen, nicht auf die Ebenen außerhalb. Eine Ebene in einer Gruppe nimmt den Bus der Gruppe. Eine Gruppe wird dort gezeichnet, wo ihre erste Ebene liegt.
- **Monitor.** Im Abschnitt Mixer zeigt der Haken Monitor kleine Bilder von A, B und der Mischung. Sie werden nur gezeichnet, solange der Haken gesetzt ist und die Mischung in Benutzung ist.
- **MIDI und OSC.** Die Ziele Crossfader, Crossfader auf A und Crossfader auf B stehen wie alle anderen Ziele in der Liste unter Einstellungen, Steuerung.

Ein Mischmodus wirkt innerhalb des Busses oder der Gruppe der Ebene. Lege eine Ebene mit Multiplizieren in denselben Bus wie die Ebenen, auf die sie wirken soll. Der Crossfader ändert den Deck-Übergang nicht: Ein Deck blendet weiter wie bisher in das nächste über, und während das läuft, gelten die Busse und Gruppen beider Decks. Position und Verlauf sind in jedem Deck gleich, die Gruppen gehören zum Deck.

Mit x als Position des Crossfaders von 0 (A) bis 1 (B) geben die vier Verläufe den Bussen diese Pegel:

| Verlauf | Pegel von A | Pegel von B | Gut für |
| --- | --- | --- | --- |
| Linear | 1 - x | x | Die Summe bleibt 1 |
| Konstante Leistung | cos(x pi/2) | sin(x pi/2) | Kein Einbruch in der Mitte, wenn A und B verschiedene Bilder sind |
| Beide in der Mitte | min(1, 2 (1 - x)) | min(1, 2 x) | Beide voll in der Mitte, eine Seite blendet aus, wenn sich der Fader entfernt |
| Harter Schnitt | 1 unter 0,5, sonst 0 | 0 unter 0,5, sonst 1 | Ein Schalter in der Mitte |

Das Bild eines Busses ist durchsichtig, wo kein Layer gezeichnet wurde, ein Layer allein auf seinem Bus sieht also genauso aus wie in der einfachen Mischung. Die Regler des Crossfaders stehen im Bereich Mixer des Master-Fensters, siehe [Mixer](#master/master-mixer). Der Monitor fügt nur kleine Bilder hinzu, solange er an ist.

## Die Tasten A, - und B {#crossfader-buttons}

Die Tasten A, - und B am Crossfader bringen ihn zu A, in die Mitte oder zu B. Wie sie das tun, stellst du im Rechtsklick-Menü der Komposition ein, unter Crossfader, Die Tasten A, - und B. Im selben Menü stehen auch Zu A, Mitte und Zu B.

| Wahl | Was ein Druck tut |
| --- | --- |
| Springen | Der Crossfader springt sofort zur Taste. So war es bisher. |
| Springen und zurück | Der Crossfader bleibt bei der Taste, solange du sie hältst, und geht beim Loslassen dahin zurück, wo er war. Gut für einen kurzen Blitz der anderen Seite. |
| Ausblenden | Der Crossfader gleitet in der Blendzeit zur Taste, 0,05 bis 30 Sekunden, anfangs 1 Sekunde. Bewegst du den Crossfader von Hand, hört das Gleiten auf. |

Die Tasten `Strg+Umschalt+Pfeil links`, `Strg+Umschalt+Pfeil runter` und `Strg+Umschalt+Pfeil rechts` drücken A, - und B von der Tastatur aus und folgen derselben Wahl. Wahl und Blendzeit werden mit der Komposition gespeichert.

## Der Layer-Übergang {#layer-transition}

Ein Layer kann von seinem alten Clip in den neuen überblenden, wenn der Clip wechselt. Das ist der Layer-Übergang, und er ist nicht der Deck-Übergang. Du stellst ihn pro Layer im Menü der Layer-Leiste ein (Rechtsklick auf den Block des Layers, dann Übergang). Du wählst Aus oder einen der 17 Übergangstypen der Decks oder Zufälliger Übergang, der bei jedem Clipwechsel zufällig einen davon nimmt und eine Dauer von 0 bis 10 Sekunden. Bei 0 wechselt der Clip sofort. Über 0 blendet das letzte Bild des Layers, nach seinen Effekten aufgenommen, mit dem gewählten Typ in den neuen Clip, so wie ein Deck in das nächste überblendet.

Solange ein Layer eine Dauer über 0 hat, hält er für die Überblendung zwei zusätzliche Bilder in der Größe der Komposition und gibt sie nach 300 Bildern ohne Überblendung wieder frei. Ein Layer mit Dauer 0 hält nichts und führt keinen zusätzlichen Durchlauf aus. Der Übergang wird mit dem Layer gespeichert, Presets, Decks und Shows tragen ihn also mit. Seine Dauer lässt sich per MIDI, OSC und die anderen Steuerwege als `layer/N/transition-time` spielen. Das Menü steht unter [Die Layer-Leiste neben dem Raster](#clip-grid/layer-row), die Typen unter [Decks und Übergänge](#decks/transitions).

## Das Effekt-Rack eines Layers {#layer-effects}

Jeder Layer hat vier Effekt-Slots, die von Slot 1 bis Slot 4 auf das Bild des Layers wirken, nach seiner Clip-Transformation und seiner Layer-Transformation. In jedem Slot wählst du einen Effekt, und jeder Effekt hat seine eigenen Regler, einen Regler Deckkraft und eine Liste Mischen und eine Zeile für die Reaktion auf die Musik. Ein Rechtsklick auf die Effektliste bietet Effekt kopieren, Effekt einfügen, Nach oben, Nach unten und Diesen Effekt entfernen. B umgeht einen Effekt und X leert den Slot. Du kannst auch einen Slot auf einen anderen ziehen, um die Reihenfolge zu ändern. Behält einer der Effekte sein letztes Bild (ein Rückkopplungs-Effekt), zeigt das Rack den Haken Rückkopplung einfrieren und den Knopf Rückkopplung zurücksetzen. Sie gelten für alle Rückkopplungs-Effekte, nicht nur für diesen Layer.

Das ist alles dasselbe Rack, das auch der Master und die beiden Gruppen haben. Die Einzelheiten zu den Reglern, zur Reaktion auf die Musik, zu den Rückkopplungs-Effekten und zu den einzelnen Effekten stehen unter [Effekte](#effects), die Zwischenablage unter [Kopieren, einfügen und die Reihenfolge ändern](#presets/clipboard).

## Effekte auf andere Layer {#effects-to-layers}

Das Rechtsklick-Menü eines Layers hat Effekte auf andere Ebenen. Damit wandern Effektketten zwischen Layern, ohne die Clips anzufassen.

- **Diese Effekte auf alle Ebenen kopieren.** Jeder Layer bekommt dieselben Effekte mit denselben Werten wie dieser Layer. Die Effekte, die die anderen Layer vorher hatten, werden ersetzt.
- **Nur die Effekte hier einfügen.** Nach Kopieren auf einem Layer nimmt das nur die Effekte des kopierten Layers. Die Clips dieses Layers bleiben.
- **Nur die Effekte in alle Ebenen einfügen.** Dasselbe für alle Layer auf einmal.

Jeder davon ist ein Schritt für Rückgängig. Liegt statt eines Layers eine Zelle oder ein Effekt in der Zwischenablage, sind die beiden Einfügen-Punkte ausgegraut.

## Bilder verschieben, skalieren und drehen {#transform}

Jeder Clip, jede Ebene, jede Gruppe und der Master lassen sich verschieben, skalieren und drehen. Solange du das nicht benutzt, ändert sich nichts.

- **Wo.** Im Clip-Fenster verschiebt Clip-Transformation den Clip der gewählten Zelle. Im Ebenen-Fenster verschiebt Transformation die ganze Ebene nach ihrem Clip, und im Master-Fenster tun Transformation und der Abschnitt Transformation jeder Gruppe dasselbe für den Master und für eine Gruppe. Die Werte sind Position X und Y (minus 200 bis 200 Prozent des Bildes, positives Y bewegt nach oben), Skalierung (0,05 bis 8, mit Skalierung koppeln für gleiche Proportionen), Drehung (minus 360 bis 360 Grad) und der Anker (0 bis 1, der Punkt, um den sich das Bild dreht und skaliert, 0,5 ist die Mitte). Ein Rechtsklick auf einen Regler setzt ihn zurück, und Transformation zurücksetzen setzt alle zurück.
- **Reihenfolge.** Zuerst kommt die Clip-Transformation, dann die Ebenen-Transformation, dann die Effekte der Ebene. Eine Gruppe und der Master machen es genauso vor ihren eigenen Effekten.
- **Transformation als Effekt.** Wähle Transform in einem beliebigen Effekt-Platz, um das Bild an dieser Stelle der Kette zu bewegen, zum Beispiel vor einem Feedback-Effekt oder nach einem Farb-Effekt.
- **Anpassung.** Nur die Clip-Transformation hat sie, die Transformationen von Layer, Gruppe und Master nicht. Anpassung bestimmt, wie ein Bild, ein Video oder ein Eingang in den Ausgang passt: Einpassen zeigt das ganze Bild, Füllen deckt alles ab und schneidet zu, Strecken ignoriert die Proportionen und Originalgröße zeigt die Pixel eins zu eins. Ein Shader-Clip wird in der Größe des Ausgangs gezeichnet, deshalb sehen die vier Modi bei ihm gleich aus.
- **Gizmo.** Im Vorschau-Fenster schaltet das Feld neben der Beschriftung ein Gizmo für den Clip oder die Ebene ein. Ziehe im Rahmen zum Verschieben, an einer Ecke zum Skalieren, am runden Griff zum Drehen (Umschalt rastet auf 15 Grad ein), am grünen Kreis zum Verschieben des Ankers, und ein Doppelklick setzt zurück.
- **Slice Transform.** Wähle Slice Transform in einem Effekt-Platz und such eine Slice eines Ausgangs aus. Das Bild an dieser Stelle der Kette wird mit der Anpassung des Effekts in die Slice gesetzt und von der Maske der Slice zugeschnitten. Der Effekt findet die Slice über eine Nummer, die sich nie ändert, er funktioniert also weiter, wenn du Slices verschiebst, umbenennst oder umsortierst, und das Bild folgt, wenn du die Slice verschiebst. Wird die Slice gelöscht, zeigt der Effekt eine Warnung und das Bild läuft unverändert durch.
- **Smooth Transform.** Wähle Smooth Transform in einem Effekt-Platz, um das Bild wie mit Transform zu verschieben, zu skalieren und zu drehen, aber mit Verzögerung: das Bild gleitet zu neuen Werten, statt zu springen. Gleiten ist die Zeit, die das Bild für den halben Weg zu den Werten darunter braucht (0 folgt sofort, 1 sind vier Sekunden; der Regler ist eine Kurve, kurze Zeiten lassen sich also leicht einstellen). Es zählt echte Sekunden, ein Gleiten sieht also bei 30, 60 oder 144 Bildern pro Sekunde gleich aus, es bleibt stehen, solange die Show pausiert, und es springt sofort auf die Werte, wenn der Effekt wieder eingeschaltet wird, nach Rückkopplung zurücksetzen oder wenn der Platz einige Bilder nicht benutzt wurde. Position und Drehung bewegen sich geradlinig, die Skalierung wächst oder schrumpft in gleichen Verhältnissen. Anker und Anpassung werden nicht geglättet. Die Werte selbst stellst du weiterhin von Hand ein: es gibt dafür keine MIDI- oder OSC-Ziele.

Jede Transformation, die nicht neutral ist, kostet einen weiteren Bilddurchlauf, etwa so viel wie ein einfacher Effekt. Starke Verkleinerungen können rau aussehen, weil keine kleineren Kopien des Bildes erzeugt werden. Für diese Werte gibt es keine MIDI- oder OSC-Ziele und keine Reaktion auf Ton.

## Auf Musik reagieren {#layer-mods}

Das Layer-Fenster hat unter Audio-Reaktivität zwei Modulations-Slots. Ein Slot nimmt eine Quelle (ein Frequenzband der Musik, ein Makro, einen LFO, den Beat), ein Ziel (Deckkraft, Skalierung, Geschwindigkeit, Farbton, Helligkeit oder Sättigung) und eine Stärke. [Audio und Musik](#audio) und [Makros, LFOs und das Beat-Raster](#modulation) erklären die Quellen.

Die Quelle steht anfangs auf Aus, dann tut der Slot nichts. Die Stärke geht von 0 bis 1 und startet bei 0,5. Die beiden Slots wirken auf den Layer, zu dem sie gehören, jeder Layer kann also auf seine eigene Weise reagieren. Der Master hat zwei Slots derselben Art mit den Zielen Pegel, Farbton, Helligkeit und Sättigung, siehe [Reaktionen, Makros und LFOs](#master/master-react). Auch jeder Effekt in einem Slot hat seine eigene Reaktion auf die Musik, siehe [Auf die Musik reagieren](#effects/effect-react).

## Grenzen und Kosten {#layer-limits}

- Es gibt acht Gruppen, und eine Gruppe kann keine andere Gruppe enthalten. Ein Layer ist höchstens in einer Gruppe. Jede Gruppe hat Solo, Auswerfen, Tempo und Spalte spielen, siehe [Layer-Gruppen](#clip-grid/groups-four).
- Der Crossfader ist global, und die Gruppen gehören zum Deck. Decks haben kein eigenes A und B, der Deck-Übergang und der Crossfader sind getrennte Dinge.
- Der Netzwerk-Sync sendet die Position des Crossfaders, aber nicht den Bus oder die Gruppe eines Layers. Ein Follower muss dieselbe Show laden, um dieselben Busse zu haben, siehe [Show-Sync und Timecode](#sync).
- Ein Bus, eine Gruppe und ein Layer-Übergang brauchen je zusätzliche Bilder in der Größe der Komposition. Sie werden angelegt, wenn du sie zum ersten Mal benutzt, und nach 300 Bildern ohne Benutzung wieder freigegeben. Der Monitor fügt nur kleine Bilder hinzu, solange er an ist.
- Gemessen unter Linux mit Software-OpenGL (ein Prozessor, der jedes Pixel zeichnet, 960 x 540, vier Layer, 95. Perzentil der Bildzeit): 23,4 ms ohne Busse, 29,7 ms mit zwei Layern auf A und zwei auf B, 37,9 ms mit zwei Gruppen aus je zwei Layern und 32,6 ms mit offenem Monitor auf den Bussen. Diese Zahlen zeigen, wie viele Durchläufe über das ganze Bild es gibt, nicht wie lange eine Grafikkarte braucht. Eine Grafikkarte wurde nicht gemessen.
- Ein transparenter Offline-Render mit Bussen und Gruppen nutzt dieselbe Mischung auf einem durchsichtigen Hintergrund. Er wurde in keinem Test ausprobiert.

# Das Clip-Fenster {#clip-window}

Im Clip-Fenster richtest du einen Clip in einer Zelle ein: wie er platziert ist, wie und wann er startet, was danach folgt und welche Farben und welchen Look sein Layer hat. Manche Clips bringen eigene Regler mit.

## Der gewählte Clip {#selected-clip}

Das Clip-Fenster zeigt den Clip der gewählten Zelle. Ist die Zelle leer, aber der Layer spielt etwas, zeigt es, was der Layer spielt. Oben siehst du ein Bild des Clips, seinen Namen und seine Art: Video, Bild, Shader-Datei, 3D-Modell, 3D-Szene, Spout-Eingang, NDI-Eingang, Kamera oder Plugin-Quelle. Ist kein Clip gewählt, bittet dich das Fenster, einen im Deck zu wählen oder einen Clip in der Bibliothek anzuklicken.

Unter dem Namen steht der Ort der Zelle, zum Beispiel Ebene 2, Spalte 5, und danach die Art des Clips in der Akzentfarbe. Diese Arten kennt das Fenster: Videodatei, Bilddatei, Shader-Datei (der Shadertoy-Stil und der mehrstufige Stil stehen dabei), 3D-Modelldatei, 3D-Szene, Text-Clip, Partikel-Clip, Spout-Eingang, NDI-Eingang, Netzwerk-Stream-Eingang, Kamera oder Capture-Karte und Plugin-Quelle. Ein mehrstufiger Shader zeigt auch die Zahl seiner Puffer, und ein Shader, der Alpha schreibt, zeigt Alpha-Ausgabe.

![Das Clip-Fenster mit Geschwindigkeit, Skalierung, Farben und Farbkorrektur](clip-window.webp)

## Was das Fenster zeigt {#clip-order}

Das Fenster ist eine Spalte aus Bereichen. Welche du siehst, hängt von der Art des Clips ab. Von oben nach unten:

| Teil | Zu sehen bei |
| --- | --- |
| Video oder Bild, mit den Angaben zur Datei | Video- und Bilddateien |
| Wiedergabe | Videodateien |
| Clip-Transformation | jedem Clip |
| Transport, Folgeaktion und Ebenen-Autopilot | jedem Clip |
| Bearbeiten... und Ordner öffnen | Text- und Partikel-Clips |
| Ein Hinweis, dass die Datei fehlt | einem Clip, dessen Datei weg ist |
| Shader-Meldungen und Shader-Regler | Shader-Dateien |
| Spout-Eingang, NDI-Eingang, Kamera oder Capture-Karte, Netzwerk-Stream-Eingang, Plugin-Quelle | den passenden Live-Quellen |
| Kamera und Gemeinsame 3D-Welt | 3D-Modellen und 3D-Szenen |
| Look, Farbe und Farbkorrektur | jedem Clip |

Einiges davon gehört zur Zelle, einiges zum Layer. Das ist wichtig, wenn du Dinge kopierst oder ersetzt.

- **Die Zelle** behält Wiedergabe (mit den Werten der Shader-Regler), Clip-Transformation, Transport und Folgeaktion. Derselbe Clip in zwei Zellen kann verschiedene Werte haben. Legst du einen anderen Clip in eine Zelle, gehen diese Werte auf ihre Standardwerte zurück. Ein Ziehen von einer Zelle auf eine andere kopiert nur den Clip, die Zielzelle startet also mit Standardwerten. Umschalt+Ziehen oder der Knopf Verschieben der Leiste unter dem Raster nehmen die Einstellungen mit, siehe [Viele Zellen auswählen und ändern](#clip-grid/cell-selection).
- **Der Layer** behält Ebenen-Autopilot, Kamera, Gemeinsame 3D-Welt, Look, Farbe und Farbkorrektur. Sie bleiben, wenn du den Clip auf diesem Layer wechselst. Der Zufallswert gehört zur ganzen Komposition.

## Clip-Transformation {#clip-transform}

Die Clip-Transformation verschiebt, skaliert und dreht das Bild dieses Clips, bevor etwas anderes damit passiert. Die Reihenfolge ist die Clip-Transformation, dann die Layer-Transformation, dann die Effekte des Layers.

- **Position X** und **Position Y** gehen von minus 200 bis 200 Prozent der Bildgröße. Ein positives Y bewegt nach oben. Ein Rechtsklick auf den Regler setzt ihn auf 0 zurück.
- **Skalierung** geht von 0,05 bis 8 und startet bei 1. Solange **Skalierung koppeln** angehakt ist, skaliert ein Regler beide Richtungen. Nimm den Haken weg, um Skalierung X und Skalierung Y zu bekommen. Der Haken ist eine Einstellung des Programmfensters und nicht des Clips.
- **Drehung** geht von minus 360 bis 360 Grad. **Drehung X** und **Drehung Y** (ebenfalls minus 360 bis 360) kippen das Bild nach hinten und drehen es zur Seite, mit Perspektive, als stünde es auf einer Karte im Raum. Ein Rechtsklick auf einen Regler setzt ihn auf 0 zurück.
- **Anker X** und **Anker Y** gehen von 0 bis 1 und starten bei 0,5, der Mitte. Um diesen Punkt dreht und skaliert sich das Bild.
- **Anpassung** legt fest, wie der Clip in die Ausgabe eingepasst wird: Originalgröße, Einpassen, Füllen oder Strecken. Einpassen ist der Standard. Ein Shader-Clip wird in der Größe der Ausgabe gezeichnet, die vier Modi sehen für ihn also gleich aus.
- **Transformation zurücksetzen** setzt alles zurück, auch die Anpassung.

Die Auswahl im Vorschaufenster neben der Beschriftung schaltet ein Gizmo ein: Gizmo aus, Clip-Gizmo oder Ebenen-Gizmo. Mit dem Clip-Gizmo ziehst du das Bild, seine Ecken, den runden Griff und den Anker direkt. Mehr zu Transformationen, zum Effekt Slice Transform und zu Smooth Transform steht unter [Bilder verschieben, skalieren und drehen](#layers/transform).

## Folgeaktionen und Transport {#clip-transport}

Unter Transport legt das Clip-Fenster fest, wie der gewählte Clip gestartet wird und was danach passiert.

- **Auslösemodus.** Normal startet den Clip bei jedem Klick. Umschalter stoppt ihn mit dem nächsten Klick auf denselben Clip. Piano spielt ihn nur, solange du das Pad, die Taste oder die Maustaste hältst; ein MIDI Note Off oder ein OSC-Wert unter 0,5 zählt als Loslassen. Die Weboberfläche und Cues starten einen Clip nur.
- **Startverhalten.** Neustart spielt den Clip bei jedem Trigger ab dem In-Punkt. Fortsetzen lässt einen Clip in Ruhe, der schon auf dem Layer läuft. Weiterspielen macht dort weiter, wo der Clip war, als ein anderer Clip des Layers übernommen hat, und Weiterspielen wie im Hintergrund macht dort weiter, wo er wäre, wenn er im Hintergrund weitergelaufen wäre. Beide lassen einen Clip, der schon läuft, ebenfalls in Ruhe.
- **Quantisierung.** Wie im Deck nimmt das Raster, das du im Trigger-Fenster gewählt hast. Wähle Aus, Beat, Takt, 2 Takte oder 4 Takte, dann wartet nur dieser Clip auf dieses Raster, oder Aus, damit er sofort startet, auch wenn das Deck auf den Takt wartet. Siehe [Auf den Takt starten](#clip-grid/quantize).
- **Spalten-Trigger ignorieren.** Der Clip bleibt bei einem Spalten-Trigger draußen. Ein Klick auf den Clip selbst startet ihn trotzdem.

Unter Folgeaktion legst du fest, was der Layer als Nächstes spielt und wann. Danach spielen bietet Wie die Ebene, Nichts tun, Nächster Clip, Vorheriger Clip, Zufälliger Clip, Erster Clip, Letzter Clip und Clip-Nummer (ein Regler von 1 bis 8, die Spalte). Nach legt die Zeit fest: Ende des Clips, Beats (1 bis 128) oder Clip-Frames (1 bis 512), und Wiederholungen wiederholt sie von 1 bis zu 64 Mal, bevor die Aktion auslöst. Leere Zellen werden übersprungen. Ein Ende gibt es nur bei Videoclips, weil andere Clips nie fertig werden. Das Ende ist ein voller Durchlauf durch den Teil zwischen Startpunkt und Endpunkt, und bei Ping-Pong zählt jede Richtung als ein Durchlauf. Clip-Frames zählen mit der Bildrate eines Videos und mit 30 pro Sekunde bei anderen Clips.

Der Ebenen-Autopilot bietet dieselbe Liste mit Aus statt Wie die Ebene und Nichts tun und gilt für jeden Clip des Layers, dessen Folgeaktion auf Wie die Ebene steht. Ein Start von Hand, das Leeren des Layers oder der Wechsel des Decks starten die Zeit neu. Der Zufallswert wird im Preset gespeichert, derselbe Wert ergibt also nach demselben Start dieselbe Reihenfolge. Der Zufallswert ist ein Zahlenfeld unter dem Autopilot. Transport zurücksetzen erscheint, wenn etwas von den Standardwerten abweicht, und setzt Auslösemodus, Startverhalten, Quantisierung, Spalten-Trigger ignorieren und Folgeaktion dieses Clips zurück.

## Clip-Mischung {#clip-mixing}

Der Abschnitt Clip-Mischung ändert, wie der Layer mischt, solange dieser Clip spielt. Blendmodus des Clips ersetzt den Mischmodus des Layers, Wie die Ebene behält ihn. Übergang des Clips wählt den Übergang in diesen Clip, und Eigene Übergangszeit stellt seine Länge ein, so kann ein einzelner Clip hart schneiden, während die anderen überblenden. Ton dieses Clips stummschalten behält sein Bild, stoppt aber seinen Ton im Clip-Ton, und Bild dieses Clips ausblenden macht es umgekehrt: Der Clip läuft weiter, sein Ton auch, aber sein Bild wird nicht in den Layer gemischt.

## Beat-Schleife {#beat-loop}

Beat-Schleife erscheint, solange der gewählte Clip spielt. Die Knöpfe 1/4, 1/2, 1, 2, 4 und 8 wiederholen so viele Beats des Clips ab dem Moment des Drückens, solange der Knopf leuchtet, im Takt der Beat-Uhr. Drück den leuchtenden Knopf noch einmal oder Schleife beenden, um loszulassen. Mit Aufholen macht der Clip danach dort weiter, wo er ohne die Schleife wäre, er bleibt also im Takt der Musik; ohne geht er ab der Schleife weiter. Ein neuer Clip auf dem Layer, ein Deckwechsel oder das Laden einer Show beendet die Schleife.

## Mischen, jeder Clip einmal {#follow-bag}

Der Layer-Autopilot und die Follow-Aktionen haben neben Nächster, Vorheriger und Zufall die Wahl Mischen, jeder Clip einmal. Zufall kann denselben Clip zweimal hintereinander wählen und einen Clip lange auslassen. Mischen spielt jede belegte Zelle des Layers einmal in gemischter Reihenfolge, und erst wenn alle gespielt haben, mischt es neu. Der Clip, der gerade gespielt hat, ist nie der erste der neuen Runde, an der Nahtstelle wiederholt sich also nichts.

Die Runde gilt pro Layer, solange das Programm läuft. Versionen vor 0.122.0 kennen diese Wahl nicht und übergehen sie.

## Tempo und Richtung aller Clips {#all-clips-speed}

Klick mit rechts auf die Kompositionszeile und öffne Tempo aller Clips. Die Einstellung wirkt zusätzlich zum Tempo jedes Layers und Clips, die Clips behalten also ihr Tempo im Verhältnis zueinander.

- **<<** spielt alle Clips rückwärts, **||** hält alle an und **>>** spielt sie wieder vorwärts.
- **Geschwindigkeit** geht von 0 bis zum Vierfachen. Normal setzt sie auf 1 zurück.
- Solange das Tempo nicht normal ist, sagt das der Tooltip der Kompositionszeile, und sie zeigt eine kleine Markierung.

Es wirkt auf Videos, Bildfolgen und jeden Clip, der auf der Uhr des Layers läuft, etwa Shader, Text und 3D-Szenen. Live-Quellen wie Kameras und NDI werden nicht gebremst. Die Einstellung wird mit der Komposition gespeichert, eine mit normalem Tempo wie bisher.

## Look und Farbe {#look}

Der Bereich Look hat Geschwindigkeit und Skalierung. Geschwindigkeit reicht vom 0,1- bis zum 4-Fachen und ändert, wie schnell sich der Clip bewegt, Skalierung zoomt den Clip vom 0,25- bis zum 4-Fachen. Beide starten bei 1, beide sind Reglerkurven, die kleine Werte leicht einstellbar machen, und beide gehören zum Layer, sie bleiben also erhalten, wenn du den Clip auf diesem Layer wechselst.

Der Bereich Farbe hat zwei Farben, A und B (anfangs Orange und Cyan), eine Schaltfläche Tauschen, einen Schalter Regenbogen und eine Palette-Liste. Generative Clips nutzen diese beiden Farben, ein Klick auf eine Palette färbt also einen ganzen Look um. Eine Palette zu wählen setzt beide Farben und schaltet Regenbogen aus. Die zehn Paletten heißen Orange / Cyan, Neon Pink / Blue, Synthwave, Toxic, Ice, Sunset, Acid, Gold, Violet und Mono.

Neben jedem Farbfeld in NyrexVJ sitzen zwei kleine Knöpfe. Pipette nimmt eine Farbe aus dem Fenster: Drück sie, dann klick irgendwohin, zum Beispiel in die Ausgabe-Vorschau, und diese Farbe kommt ins Feld. Esc oder ein Rechtsklick bricht ab. Palette öffnet deine eigenen Farben, bis zu 32, die du mit Diese Farbe hinzufügen dazunimmst und mit Rechtsklick entfernst, und fünf fertige Reihen, Neon, Feuer, Eis, Pastell und Grau. Ein Klick auf eine Farbe legt sie ins Feld. Deine Farben werden mit den Einstellungen gespeichert.

Unter Farbkorrektur findest du Farbton (minus 0,5 bis 0,5), Sättigung (0 bis 2), Helligkeit (minus 0,5 bis 0,5) und Kontrast (0,5 bis 2) für den Layer, daneben Farbkorrektur zurücksetzen, sobald etwas geändert ist. Die Farbkorrektur ist offen, wenn du das Fenster zum ersten Mal siehst. Dieselben vier Regler gibt es für das ganze Bild im [Master-Fenster](#master).

## Regler besonderer Clips {#special-controls}

Manche Clips bringen eigene Regler ins Clip-Fenster mit.

- Videoclips zeigen die Wiedergabe-Regler aus [Video- und Bild-Clips](#video).
- Shader-Dateien zeigen ihre Fehlermeldungen und ihre eigenen Regler, siehe [Deine eigenen Shader](#shaders).
- 3D-Modelle und -Szenen zeigen ihren Ladezustand und Angaben zum Modell, siehe [3D-Modelle](#models).
- Spout-, NDI- und Kamera-Clips zeigen die Quellenwahl und den Verbindungszustand, siehe [Live-Quellen: Spout, NDI und Kameras](#live-sources).
- Plugin-Quellen zeigen die Parameter des Plugins, siehe [Plugins](#plugins).
- Text- und Partikel-Clips zeigen einen kurzen Hinweis darauf, was sie brauchen (Buchstaben und Grafikspeicher bei Text, die Partikelgrenze bei Partikeln) und die Knöpfe Bearbeiten... und Ordner öffnen. Bearbeiten... öffnet den Clip im Fenster Text und Partikel, siehe [Text, Partikel und Effektketten](#generators).

## Wenn die Datei fehlt {#clip-missing}

Ein Clip, dessen Datei weg ist, zeigt in seiner Zelle Datei fehlt. Im Clip-Fenster sagt ein orangefarbener Hinweis, dass der Clip im Projekt bleibt und wieder spielt, sobald die Datei zurück ist. Darunter siehst du den gespeicherten Pfad und den Knopf Medienverwaltung öffnen, der die Medienverwaltung auf ihrem ersten Reiter mit diesem Clip öffnet. Neu verknüpfen und die anderen Reparaturen stehen unter [Fehlende Dateien und die Medienverwaltung](#library/library-media).

## 3D-Szenen: Kamera und gemeinsame Welten {#clip-scene}

Ein 3D-Modell oder eine 3D-Szene zeigt seinen Ladezustand mit der Beschreibung und dem Urheberhinweis, die die Datei mitbringt, und einer eingeklappten Liste Hinweise zu dieser Datei. Während sie lädt, kannst du Laden abbrechen drücken, und ist das Laden fehlgeschlagen, erscheint der Knopf Erneut versuchen.

Kamera verschiebt die Kamera der Szene zusätzlich zu ihrer eigenen. Alle drei Regler starten bei 0, das lässt die Kamera in Ruhe:

- **Kamera kreisen** von minus 180 bis 180 Grad.
- **Kamera neigen** von minus 60 bis 60 Grad.
- **Kamera-Sichtfeld** von minus 30 bis 30 Grad.

Schalte Kamerabewegung in 3D-Szenen in den Einstellungen aus, um diese drei Werte zu ignorieren.

Gemeinsame 3D-Welt legt mehrere Layer in einen Raum. Die Liste 3D-Welt startet bei Eigene Szene und bietet außerdem Welt 1 bis Welt 4. Layer, die auf dieselbe Welt gestellt sind, werden gemeinsam mit einem Tiefenpuffer gezeichnet, sodass sich ihre Objekte dort verdecken, wo sie sich überlappen. Der unterste sichtbare Layer der Welt bestimmt Kamera, Lichter und Himmel, die anderen Layer werden relativ dazu platziert. Alle Layer einer Welt müssen dieselbe Auflösung haben. Sobald eine Welt gewählt ist, platzieren fünf Regler diesen Layer darin: Weltposition X, Y und Z (minus 4 bis 4, in Einheiten der Größe des untersten Layers), Weltdrehung (minus 180 bis 180 Grad) und Weltgröße (0,1 bis 4, Start bei 1). Der unterste Layer bewegt sich ebenfalls, relativ zur Kamera. Kamera- und Weltwerte gehören zum Layer und werden mit ihm gespeichert.

## Was nicht in diesem Fenster ist {#clip-elsewhere}

Einiges, das nach Clip-Einstellung klingt, liegt woanders:

- Der Ton eines Videos oder Audio-Clips wird im Fenster Zeitleiste, Clip-Ton... gemischt, siehe [Clip-Ton](#video/clip-sound).
- Der optische Fluss, die glattere Bewegung zwischen Videobildern, ist ein Schalter unter Einstellungen, Leistung, siehe [Flüssigere Bewegung mit optischem Fluss](#video/video-flow).
- Deckkraft, Mischmodus, Bus, Gruppe, Bypass, Solo und die Effekte des Layers sind im Layer-Fenster und in der Layer-Leiste, siehe [Layer und Mischmodi](#layers).
- Person Key und Person Cutout sind Effekte, die du in einen Effekt-Slot legst, siehe [Personen im Kamerabild finden](#live-sources/person-detection).
- Die Audio-Reaktion des Layers steht unter Audio-Reaktivität im Layer-Fenster, siehe [Auf Musik reagieren](#layers/layer-mods).

# Effekte {#effects}

Effekte verändern das Bild eines Layers oder des Masters. Jeder Layer und der Master haben vier Effekt-Slots. NyrexVJ hat 92 eingebaute Effekte, und du kannst eigene hinzufügen. Dieses Kapitel zeigt, wie die Slots funktionieren, wie ein Effekt auf die Musik reagiert und was mit transparenten Flächen passiert. Danach listet es jeden Effekt mit seinen Reglern auf, Gruppe für Gruppe.

## Effekt-Slots {#slots}

Jeder Layer hat vier Effekt-Slots, und der Master auch. Die Effekte laufen von Slot 1 bis Slot 4, die Reihenfolge ist also wichtig: Ein Blur vor einer Farbänderung sieht anders aus als eine Farbänderung vor einem Blur. Die Effekte eines Layers verändern nur diesen Layer, die Effekte des Masters verändern das fertige Bild.

Jeder Slot ist wie bei Resolume ein farbiges Band mit einem kleinen Dreieck, der Liste zur Wahl des Effekts (tipp in die Liste, um zu suchen), dem Knopf B und dem Knopf X. Das Dreieck klappt den Slot zu und auf, B überbrückt den Effekt (der Knopf leuchtet und die Regler werden grau) und X leert den Slot. Unter dem Band stehen bis zu vier Regler und eine Zeile für die Musikreaktion. Bei eingeschaltetem hohen Kontrast tritt das alte Häkchen an die Stelle von B und X. Effekte, die dreidimensional zeichnen, tragen in der Liste die Markierung [3D].

Klick mit rechts auf die Effektliste eines Slots für **Effekt kopieren**, **Effekt einfügen**, **Nach oben**, **Nach unten** und **Diesen Effekt entfernen**. Die Reihenfolge änderst du auch, indem du das kleine Dreieck eines Slots (bei hohem Kontrast das Häkchen) auf einen anderen Slot ziehst, die Slots dazwischen rücken mit. Die Einzelheiten stehen in [Kopieren, einfügen und die Reihenfolge ändern](#presets/clipboard).

Unter den Reglern eines Effekts stehen **Deckkraft** und **Mischen**. Deckkraft sagt, wie viel vom Effekt über dem Bild davor zu sehen ist: bei 0 ändert der Effekt nichts, bei 1 ist er voll zu sehen. Mischen sagt, wie der Effekt über dieses Bild gelegt wird, bevor die Deckkraft wirkt. Normal zeigt nur den Effekt, Add hellt das Bild damit auf, Multiply dunkelt ab, Difference zeigt, wo die beiden sich unterscheiden, und so weiter: es ist die Liste der Mischmodi eines Layers bis Difference I, 16 insgesamt. Die Deckkraft lässt sich wie ein Regler über MIDI, OSC und die API als `fx/N/opacity` spielen, N ist der Slot. Die drei Transform-Effekte (siehe [Transform-Effekte](#effects/transform-effects)) haben keins von beiden, und ein Effekt im Gate-Modus zeigt so viel, wie Musik und Deckkraft zusammen erlauben.

## Effekte hinzufügen {#adding-effects}

- Öffne die Bibliothek, wechsel zu Effekte und klick einen Effekt an: Er kommt in den ersten freien Slot des gewählten Layers.
- Zieh einen Effekt aus der Bibliothek auf einen Slot, um ihn genau dort abzulegen.
- Klick mit rechts auf einen Effekt in der Bibliothek, um ihn zu einem gewählten Layer oder zum Master hinzuzufügen.
- Wähl einen Effekt aus der Liste im Slot selbst.

![Der Tab Bibliothek in der Ansicht Effekte](effects-library.webp)

## Presets eines Effekts {#effect-presets}

Eine Einstellung eines Effekts, die dir gefällt, kannst du als Preset dieses Effekts behalten und auf jedem Layer, jedem Clip oder dem Master wieder benutzen. Klick mit rechts auf den Effekt-Slot und öffne Presets dieses Effekts.

- Tipp unter Aktuelle Werte als Preset speichern einen Namen ein und drück Speichern oder `Eingabe`. Das Preset behält alles, was Effekt kopieren kopieren würde: die Werte, die Musikreaktionen und den Bypass.
- Darüber stehen die Presets des Effekts. Ein Klick lädt eines in den Slot, als ein Schritt für Rückgängig.
- Klick mit rechts auf ein Preset in der Liste und wähl Dieses Preset löschen, um seine Datei zu entfernen.

Ein Name hat bis zu 40 Buchstaben, Zahlen, Leerzeichen, - oder _. Speichern unter einem vorhandenen Namen ersetzt dieses Preset. Jeder Effekt hat seine eigene Liste mit bis zu 200 Presets, ein Preset von Blur erscheint also nur bei Blur. Die Dateien liegen im Ordner `effect_presets` des Datenordners, ein Ordner pro Effekt, mit der Endung `.nyxfxp`, und lassen sich auf einen anderen Rechner kopieren.

## Auf die Musik reagieren {#effect-react}

Unter den Reglern eines Slots findest du eine Band-Liste, einen Modus und ein Ziel. Wähl Bass, Mitten, Höhen, Pegel oder Kick (oder ein Makro, einen LFO, Beat oder Bar) als Band. [Alle Quellen in den Listen](#modulation/all-sources) nennt alle Möglichkeiten. Solange das Band aus ist, zeigt die Zeile nur die Worte Audio-Reaktion. Dann bestimmst du, wie es wirkt:

- **Parameter** bewegt einen Wert des Effekts, den du als Ziel wählst. Der Regler Stärke sagt, wie viel: Der Pegel des Bandes mal Stärke wird zum Regler addiert, und das Ergebnis bleibt zwischen 0 und 1. Ein Regler, der schon auf 1 steht, kann nicht weiter nach oben, stell ihn also etwas tiefer, um Platz zu lassen.
- **Gate** zeigt den Effekt nur, solange das Band laut ist, und blendet ihn in der Stille aus. Der Regler Empfindlichkeit bestimmt, wie empfindlich das Gate ist. Es ist eine Überblendung und kein harter Schalter: Bei Empfindlichkeit 0 zeigt selbst ein voller Pegel nur 40 % des Effekts, und ab etwa 0,23 zeigt ein voller Pegel den ganzen Effekt.

> Tipp: Leg einen langsamen LFO auf einen Parameter und Kick auf einen zweiten Effekt. Das Bild hat dann eine ruhige Bewegung und einen Puls zugleich.

## Einen Wert animieren {#effect-animation}

Jeder Wert eines Effekts kann sich auch von selbst bewegen. Öffne Animation unter den Reglern eines Slots. Dort stehen die Werte des Effekts, jeder mit einer Liste, die auf Aus steht. Wähl, was den Wert antreibt:

| Quelle | Was den Wert bewegt |
| --- | --- |
| Zeit | Eine Uhr. Sekunden pro Durchlauf legt fest, wie lange ein Durchlauf dauert, von 0,05 bis 60 Sekunden |
| Beats | Das Beat-Raster. Beats pro Durchlauf legt fest, wie viele Beats ein Durchlauf dauert, der Wert bleibt also im Takt der Musik |
| Clip-Position | Der Abspielkopf des Videos auf dem Layer, von seinem In- bis zu seinem Out-Punkt. Ein Clip ohne Abspielkopf hält den Wert dort, wo die Kurve beginnt |
| Musik | Ein Band wie Bass oder Kick, aus derselben Liste wie die Musik-Reaktion. Verstärkung lässt ein leises Band den Wert weiter bewegen |
| Crossfader | Der Crossfader, von A nach B |

- Bereich legt die beiden Zahlen fest, zwischen denen sich der Wert bewegt. Der Regler eines animierten Werts ist grau und zeigt ~, weil die Animation ihn setzt.
- Bei Zeit und Beats wählst du, wie sich ein Durchlauf wiederholt: Schleife beginnt wieder von vorn, Hin und her läuft andersherum zurück, Einmal bleibt am Ende stehen, und Zufall springt bei jedem Durchlauf auf einen neuen Wert. Rückwärts lässt die Animation andersherum laufen.
- Die Kurve darunter formt den Durchlauf von links nach rechts. Ohne Punkte ist sie eine gerade Linie. Klick in die Kurve, um einen Punkt hinzuzufügen (bis zu 16), zieh einen Punkt, um ihn zu verschieben, und klick einen Punkt mit rechts an, um die Kurve zu ihm zu wählen (Linear, Weich, Sinus, Elastisch, Hüpfen oder Halten) oder ihn zu löschen. Gerade Linie entfernt alle Punkte.
- Presets bewahrt eine Animation unter einem Namen auf und legt sie auf jeden anderen Wert, auch eines anderen Effekts. Die Dateien liegen im Ordner `animation_presets` des Datenordners, bis zu 200.
- Aus beendet die Animation, und der Regler übernimmt wieder mit dem Wert, den er hatte.
- Bei Zeit und Beats sagt eine zweite Liste, ab wann die Animation zählt. Läuft die ganze Zeit folgt der Uhr des Layers oder des Programms, wie unten beschrieben. Startet mit dem Clip beginnt jedes Mal neu, wenn ein Clip dieses Layers startet, auch bei Beats. Startet beim Laden der Show beginnt neu, wenn eine Show, ein Preset oder ein Deck geladen wird.

In den Effekten eines Layers zählt Zeit ab dem Moment, in dem der Clip gestartet wurde, ein Durchlauf mit Einmal beginnt also mit jedem neuen Clip von vorn. Überall sonst, zum Beispiel auf dem Master, zählt sie die Laufzeit des Programms. Eine Animation setzt ihren Wert nach der Musik-Reaktion, ein Wert mit Animation reagiert also nicht zusätzlich auf die Musik. Die Animationen werden mit dem Effekt gespeichert, in den Presets des Effekts und in der Komposition. Ein Programm vor 0.123 übergeht sie und nimmt den Wert des Reglers.

## Transparente Flächen {#effect-alpha}

Ein Layer kann transparente Flächen haben, zum Beispiel eine 3D-Szene mit Transparenter Hintergrund oder ein Bild mit Alphakanal. Die meisten Effekte wissen nichts von Transparenz, und das zählt, wenn du einen auf so einen Layer legst.

> Hinweis: Auf einem Layer, dessen Quelle Alpha hat (eine 3D-Szene mit Transparenter Hintergrund, ein Video mit Alpha), halten die Effekte die transparente Fläche transparent, wo sie können: Verzerrungen, Spiegel, Tunnel und Unschärfen bewegen das Objekt mitsamt seinem Alpha, Farbeffekte wie Invert oder Duotone ändern nur das Objekt. 17 der 92 Effekte bringen weiter etwas in die leere Fläche: die Licht-Effekte Glow, Light Rays, Anamorphic Streak, Star Burst, Oscilloscope, Line Art und Hyperspace mit Absicht, und Radial Blur, Shockwave, Infinite Zoom, Color Echo, Prism, Glass Orb, Shatter, Time Echo, Feedback Transform und Slit Scan, die das Objekt dort wiederholen oder verschmieren. Drei Effekte schneiden mit ihrem eigenen Alpha. Auf einem deckenden Layer hat sich nichts geändert.

Das Ende jedes Effekts arbeitet so: Wo der Layer voll deckend ist, ist das Ergebnis deckend. Wo nicht, behält das Ergebnis den größeren Wert aus dem alten Alpha und dem hellsten Farbkanal dessen, was der Effekt gezeichnet hat. Ein Effekt, der Farbe erzeugt, wo der Layer leer ist, macht diese Stelle also auch sichtbar, und ein Effekt, der dort Schwarz lässt, lässt sie transparent.

| Was der Effekt mit einer transparenten Fläche macht | Effekte |
| --- | --- |
| Behält sie (41) | Mirror, Pixelate, RGB Split, Blur, Zoom Pulse, Rotate, Glitch, Scanlines, Vignette, Edge Detect, Posterize, Trails, Strobe, Fisheye, Hue Cycle, Chromatic Aberration, CRT, Halftone, Hex Mosaic, Ripple, Solarize, Neon Edge, Sharpen, Camera Shake, Threshold, Spectrum Warp, Dither, Block Glitch, Cylinder Wrap, Plane 3D, Mirror Corridor, Relief Light, Tilt Shift, Hue Feedback, Person Key, Accumulate, Transform, Slice Transform, Vibrance, Smooth Transform, Person Cutout |
| Füllt sie mit Farbe (48) | Alle übrigen Effekte, außer den dreien darunter |
| Schneidet mit eigenem Alpha (3) | Channel Mask, Chroma Key, Edge Mask |

Die Listen stammen aus einem Test, der jeden Effekt nacheinander auf einen 3D-Szenen-Layer mit transparentem Hintergrund gelegt und die Pixel gezählt hat. Die Regel ist auf jedem Layer dieselbe, aber auf anderen Layern wurden die Listen nicht gemessen. Einige Effekte der ersten Zeile füllen am Rand trotzdem ein wenig: Blur und Trails füllen etwa 1,5 % der leeren Pixel. Invert, Duotone, Chrome Liquid, Frosted Glass, Image Terrain, Infinite Zoom und Kaleido Neon füllen alles. Channel Mask, Chroma Key und Edge Mask sind Keyer: Teile des Bildes transparent zu machen ist ihr Zweck, und wie viel das ist, hängt vom Bild ab. Die Live-Ausgaben (das Ausgabefenster, Spout, NDI und eine Live-Aufnahme) zeigen eine transparente Fläche schwarz, egal was die Effekte tun. Der Test lief auf einem Software-Renderer und nicht auf einer Grafikkarte.

Die Listen wurden mit den 92 Effekten gemessen, die NyrexVJ damals hatte. Die Effekte, die seitdem dazukamen (LUT, Strokes, Mask Blend, Auto Mask und die sieben Tiefen-Effekte), wurden nicht gemessen. Mask Blend, Depth Mask und Auto Mask sind dafür gemacht, mit ihrem eigenen Alpha auszustanzen.

## Effekt-Referenz {#effect-ref}

Die nächsten Abschnitte listen jeden eingebauten Effekt in Gruppen auf. Effektnamen bleiben in jeder Sprache englisch. Jeder Effekt hat bis zu vier Regler. Jeder Regler geht von 0 bis 1, und die Tabellen sagen, was der echte Bereich ist, zum Beispiel „von 2 bis 16“. Viele Effekte haben einen Regler Beat-Puls oder Beat-Blitz, der mit jedem Beat eine kurze Bewegung hinzufügt, und der Beat kommt von der Beat-Clock, siehe [Tempo und Beat-Clock](#modulation/tempo). Deckkraft, Mischen und die Musikreaktion sind für jeden Effekt gleich und stehen nicht in den Tabellen.

Alles in den Tabellen wurde aus dem Programmcode gelesen. Kein Effekt wurde mit einem ähnlichen Effekt eines anderen Programms verglichen, und das Aussehen der Effekte wurde nicht auf einer Grafikkarte geprüft.

## Farbe und Ton {#ref-colour}

Diese Effekte verändern Farben und Töne und lassen die Form des Bildes in Ruhe. Vibrance gehört auch hierher und steht in [Vibrance, Channel Mask und Slit Scan](#effects/vibrance-mask-slit).

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Invert | Wandelt die Farben in ihr Gegenteil um. | **Stärke:** 0 lässt das Bild, 1 invertiert es ganz. **Beat-Blitz:** Invertiert das Bild mit jedem Beat kurz. Je höher der Wert, desto stärker der Blitz. |
| Posterize | Verringert die Zahl der Farbstufen, sodass das Bild wie ein Plakat aussieht. | **Stufen:** Anzahl der Stufen pro Farbe, von 2 bis 12. |
| Hue Cycle | Dreht alle Farben um den Farbkreis. | **Geschwindigkeit:** Geschwindigkeit des Drehens. 0,5 steht still, darunter dreht es rückwärts, höchstens eine halbe Drehung pro Sekunde. **Versatz:** Fester Farbtonversatz, eine volle Drehung über den Regler. **Beat-Schritt:** Springt mit jedem Beat im Farbton weiter, bis zu einem Achtel einer Drehung pro Beat. |
| Duotone | Malt das Bild in zwei Farben, eine für die dunklen und eine für die hellen Teile. | **Schatten:** Farbe der dunklen Teile, gewählt rund um den Farbkreis. Sie wird auf 30 % abgedunkelt gezeigt. **Lichter:** Farbe der hellen Teile, gewählt rund um den Farbkreis. **Kontrast:** Wie hart der Wechsel von dunkel zu hell ist. **Mischung:** 0 zeigt das Originalbild, 1 zeigt nur die beiden Farben. |
| Solarize | Invertiert die Farben, die heller als eine Grenze sind, wie bei einem überbelichteten Foto. | **Schwellwert:** Farbwerte über diesem Wert werden invertiert. **Mischung:** 0 zeigt das Originalbild, 1 zeigt nur das solarisierte. **Farbtonverschiebung:** Dreht die Farben um den Farbkreis, bis zu einer halben Drehung. |
| Threshold | Macht aus dem Bild helle und dunkle Flächen ohne etwas dazwischen. | **Pegel:** Helligkeit, bei der das Bild von dunkel auf hell umschaltet. **Weichheit:** Wie weich der Wechsel ist. **Invertieren:** Ab 0,5 tauschen Hell und Dunkel die Plätze. **Farbe:** 0 gibt reines Schwarz und Weiß, 1 lässt die hellen Teile ihre Farben behalten. |
| Dither | Verringert die Zahl der Farbstufen und versteckt die Stufen hinter einem festen Punktmuster. | **Stufen:** Anzahl der Stufen pro Farbe, von 2 bis 8. **Größe:** Größe des Punktmusters, von 1 bis 4 Pixeln. **Mono:** Ab 0,5 wird das Bild zuerst in Grauwerte umgewandelt. **Mischung:** 0 zeigt das Originalbild, 1 zeigt nur das gerasterte. |

## Blur, Glühen und Licht {#ref-blur}

Diese Effekte machen das Bild weich oder fügen den hellen Teilen Licht hinzu.

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Blur | Macht das Bild weich. | **Radius:** Radius der Unschärfe, bis zu 3 % der Bildhöhe. |
| Glow | Lässt die hellen Teile des Bildes in ihre Umgebung leuchten. | **Intensität:** Wie viel Glühen dazukommt. **Radius:** Wie weit sich das Glühen ausbreitet, von 1 % bis 12 % der Bildhöhe. **Schwellwert:** Nur Teile, die heller sind als dieser Wert, glühen. |
| Radial Blur | Verwischt das Bild entlang von Linien, die zu einem Mittelpunkt laufen, wie bei einer Zoom-Unschärfe. | **Stärke:** Länge der Unschärfe, bis zu 35 % des Weges zum Mittelpunkt. **Mitte X:** Waagerechte Lage des Mittelpunkts, vom linken Rand (0) bis zum rechten Rand (1). **Mitte Y:** Senkrechte Lage des Mittelpunkts, von unten (0) bis oben (1). **Beat-Puls:** Mit jedem Beat wächst die Unschärfe bis auf das Dreifache und fällt dann zurück. |
| Light Rays | Wirft Lichtstrahlen von den hellen Teilen des Bildes von der Mitte weg. | **Intensität:** Wie hell die Strahlen sind. **Länge:** Wie weit die Strahlen reichen, von 10 % bis 90 % des Weges zur Mitte. **Schwellwert:** Nur Teile, die heller sind als dieser Wert, machen Strahlen. **Abklingen:** Wie langsam die Strahlen entlang ihrer Länge verblassen. Hohe Werte geben lange Strahlen. |
| Anamorphic Streak | Zieht die hellen Teile zu langen waagerechten Lichtstreifen, wie bei einem anamorphotischen Objektiv. | **Intensität:** Wie hell die Streifen sind. **Länge:** Länge der Streifen, von 5 % bis 50 % der Bildbreite. **Schwellwert:** Nur Teile, die heller sind als dieser Wert, machen Streifen. **Tönung:** Farbe der Streifen, gewählt rund um den Farbkreis. |
| Star Burst | Fügt den hellen Teilen des Bildes sternförmige Lichtstrahlen hinzu. | **Strahlen:** Anzahl der Strahlen, von 3 bis 8. Jeder Strahl läuft in beide Richtungen. **Länge:** Länge der Strahlen, von 5 % bis 40 % des Bildes. Ein Kick macht sie länger. **Schwellwert:** Nur Teile, die heller sind als dieser Wert, machen Strahlen. **Tönung:** 0 gibt weiße Strahlen, 1 gibt Strahlen in wechselnden Farben. |
| Sharpen | Macht Kanten und feine Details schärfer. | **Stärke:** Wie viel Detail wieder hinzugefügt wird, bis zum Vierfachen. **Radius:** Wie breit die Details sind, die geschärft werden, von 0,7 bis 2,5 Pixeln. |
| Vignette | Dunkelt die Ränder des Bildes ab. | **Stärke:** Wie weit der dunkle Rand zur Mitte reicht. Bei 0 bleibt das Bild fast frei. **Weichheit:** Breite des weichen Übergangs. **Beat-Puls:** Mit jedem Beat rückt der dunkle Rand kurz nach außen. |
| Pixel Smear | Zieht die hellen Teile des Bildes in einer Richtung zu Streifen. | **Länge:** Länge der Streifen, bis zu 25 % des Bildes. **Winkel:** Richtung der Streifen, eine volle Drehung über den Regler. **Schwellwert:** Nur Teile, die heller sind als dieser Wert, werden gezogen. **Beat-Puls:** Mit jedem Beat wachsen die Streifen bis auf das Zweieinhalbfache und fallen dann zurück. |

## Spiegel, Kaleidoskope und Muster {#ref-patterns}

Diese Effekte wiederholen oder spiegeln das Bild oder zerlegen es in Kacheln und Punkte.

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Mirror | Faltet das Bild, sodass eine Seite das Spiegelbild der anderen ist. | **Achse:** Bis etwa ein Drittel wird seitlich gespiegelt (links und rechts), in der Mitte in beide Richtungen, ab etwa zwei Dritteln oben und unten. **Mitte:** Verschiebt die Spiegellinie zwischen 30 % und 70 % des Bildes. |
| Kaleidoscope | Wiederholt einen Ausschnitt des Bildes um die Mitte wie ein Kaleidoskop. | **Segmente:** Anzahl der Segmente, von 2 bis 16. **Drehung:** Dreht das Bild in den Segmenten, eine volle Drehung über den Regler. **Zoom:** 0,5 ist neutral. Der Maßstab ändert sich um einen Faktor zwischen 1/2 und 2. **Rotation:** Dreht das Bild dauernd. 0,5 steht still, darunter dreht es in die eine Richtung, darüber in die andere. |
| Tile | Wiederholt das Bild als Raster kleinerer Kopien. | **Anzahl:** Kopien pro Zeile und Spalte, von 1 bis 6. **Spiegeln:** Ab 0,5 wird jede zweite Kopie gespiegelt. Darunter sind die Kopien einfach. **Scrollen:** Bewegt die Kopien seitlich. 0,5 steht still. |
| Mirror Fold | Faltet das Bild immer wieder über sich selbst und macht so ein symmetrisches Muster. | **Faltungen:** Anzahl der Faltungen, von 1 bis 6. **Winkel:** Winkel der Faltungen, bis zu einer halben Drehung. **Zoom:** Maßstab des Musters, von 0,7 bis 3. Höhere Werte bringen mehr vom Bild in das Muster. **Drift:** Dreht die Faltungen über die Zeit. 0,5 steht still. |
| Prism | Legt mehrere Kopien des Bildes in einem Ring übereinander, jede in einer anderen Farbe. | **Kopien:** Anzahl der Kopien, von 3 bis 8. **Streuung:** Größe des Rings, von 1 % bis 8 % des Bildes. **Rotation:** Wie schnell die Kopien kreisen. 0,5 steht still. **Beat-Puls:** Mit jedem Beat öffnet sich der Ring bis auf die doppelte Breite und fällt dann zurück. |
| Color Echo | Legt verschobene Kopien des Bildes hinter das Bild, jede in einer anderen Farbe. | **Echos:** Anzahl der Kopien, von 2 bis 6. **Abstand:** Abstand zwischen den Kopien, von 0,5 % bis 5 % des Bildes. **Winkel:** Richtung der Verschiebung, eine volle Drehung über den Regler. **Farbton-Schritt:** Wie weit sich die Farbe von einer Kopie zur nächsten dreht, bis zu einer Viertel-Drehung. |
| Polar Coordinates | Wandelt das Bild in Polarkoordinaten um, sodass aus Zeilen Ringe und aus Spalten Strahlen werden. | **Mischung:** 0 zeigt das normale Bild, 1 zeigt es ganz in Polarkoordinaten. **Zoom:** 0,5 ist neutral. Der Maßstab ändert sich um einen Faktor zwischen 1/2 und 2. **Drehung:** Dreht das Bild um die Mitte, eine volle Drehung über den Regler. **Wiederholen:** Wie oft sich das Bild rund um die Mitte wiederholt, von 1 bis 6. |
| Kaleido Neon | Ein Kaleidoskop, das das Bild als leuchtende Neon-Höhenlinien auf dunklem Grund zeichnet. | **Segmente:** Anzahl der Segmente, von 3 bis 12. **Kantenglühen:** Wie stark Kanten als Neonlinien aufleuchten. **Farbton:** Startfarbe der Neonlinien, gewählt rund um den Farbkreis. **Zoom:** 0,5 ist neutral. Der Maßstab ändert sich um einen Faktor zwischen 1/2 und 2. |
| Mandala Fold | Faltet und dreht das Bild viele Male und macht so ein Mandala aus leuchtenden Farblinien. | **Faltungen:** Anzahl der Faltschritte, von 3 bis 9. **Versatz:** Größe der Verschiebung bei jeder Faltung, von 0,12 bis 0,7. **Drehen:** Wie weit sich jeder Schritt dreht. **Glühen:** Stärke der leuchtenden Farben. |
| Pixelate | Zerlegt das Bild in quadratische Blöcke. | **Größe:** Blockgröße. Das Bild ist bei 0 300 Blöcke hoch und bei 1 12 Blöcke hoch. **Beat-Puls:** Mit jedem Beat werden die Blöcke größer (bis zu 60 % weniger Blöcke) und entspannen sich dann. |
| Hex Mosaic | Zerlegt das Bild in Sechseck-Kacheln mit je einer Farbe. | **Größe:** Kachelgröße. Das Bild ist bei 0 etwa 60 Kacheln hoch und bei 1 8 Kacheln hoch. **Lücke:** Breite der dunklen Lücke zwischen den Kacheln. **Beat-Puls:** Mit jedem Beat werden die Kacheln bis zu 30 % größer und entspannen sich dann. |
| Halftone | Zeichnet das Bild als gedruckte Punkte auf Schwarz neu, helle Flächen bekommen große Punkte. | **Größe:** Punktraster. Das Bild ist bei 0 160 Punkte hoch und bei 1 30 Punkte hoch. **Winkel:** Winkel des Rasters, von 0 bis 180 Grad. **Weichheit:** Wie weich der Rand jedes Punkts ist. **Farbe:** 0 zeichnet weiße Punkte, 1 zeichnet die Punkte in den Farben des Bildes. |

## Verzerrungen, Wellen und Bewegung {#ref-warps}

Diese Effekte verbiegen, drehen, schieben oder schütteln das Bild.

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Rotate | Dreht und skaliert das ganze Bild. | **Winkel:** Fester Winkel, eine volle Drehung über den Regler. **Rotation:** Dreht das Bild dauernd. 0,5 steht still, darunter dreht es in die eine Richtung, darüber in die andere. Der Startwert 0,6 dreht langsam. **Zoom:** 0,5 ist neutral. Der Maßstab ändert sich um einen Faktor zwischen 1/2 und 2. |
| Zoom Pulse | Lässt das Bild mit jedem Beat näher heranspringen und wieder zurückfallen. | **Stärke:** Wie weit das Bild im Beat heranzoomt, bis zur doppelten Größe. **Abklingen:** Wie schnell es zurückfällt. Niedrige Werte sind langsam, hohe schnell. |
| Wave Warp | Verbiegt das Bild in laufenden Wellen. | **Stärke:** Wie weit das Bild verschoben wird, bis zu 8 % des Bildes. **Frequenz:** Anzahl der Wellen, von 2 bis 30. **Geschwindigkeit:** Wie schnell die Wellen laufen. **Richtung:** 0 verschiebt das Bild nur seitlich, 0,5 in beide Richtungen, 1 nur nach oben und unten. |
| Swirl | Verdreht das Bild um die Mitte. | **Stärke:** 0,5 ist neutral. Darunter verdreht es in die eine Richtung, darüber in die andere, in der Mitte bis etwas mehr als eine volle Drehung. **Radius:** Größe des Wirbels, von 0,15 bis 1 Bildhöhe. **Geschwindigkeit:** Zusätzliches Drehen über die Zeit. 0,5 steht still. |
| Slice Shift | Schneidet das Bild in Streifen und schiebt sie im Beat zur Seite. | **Streifen:** Anzahl der Streifen, von 3 bis 40. **Stärke:** Wie weit die Streifen rutschen, bis zu 40 % des Bildes. **Geschwindigkeit:** Wie oft das Muster wechselt, von jedem zweiten Beat bis zu viermal pro Beat. **Richtung:** Unter 0,5 sind die Streifen Zeilen, die zur Seite rutschen. Ab 0,5 sind es Spalten, die nach oben und unten rutschen. |
| Shockwave | Schickt einen Ring über das Bild, der das Bild nach außen drückt und aufhellt. | **Stärke:** Wie stark der Ring drückt und aufhellt. **Breite:** Breite des Rings, von 0,03 bis 0,25 Bildhöhen. **Geschwindigkeit:** Geschwindigkeit des Rings bei ausgeschaltetem Beat-Sync, von einem Ring alle 10 Sekunden bis zu einem pro Sekunde. **Beat-Sync:** Ab 0,5 startet auf jeden zweiten Beat ein neuer Ring. Darunter läuft der Ring nach der Zeit und nutzt Geschwindigkeit. |
| Ripple | Schickt runde Wellen von der Bildmitte nach außen. Ein Kick macht sie stärker. | **Stärke:** Wie weit die Wellen das Bild verschieben, bis zu 3 % des Bildes. **Frequenz:** Anzahl der Ringe, von 6 bis 60. **Geschwindigkeit:** Geschwindigkeit der Wellen, von 0 bis 8. **Abklingen:** Wie schnell die Wellen mit dem Abstand von der Mitte abklingen. Bei 0 erreichen sie das ganze Bild. |
| Infinite Zoom | Zoomt endlos in das Bild, indem mehrere Kopien überblendet werden, die nacheinander wachsen. | **Geschwindigkeit:** Zoomgeschwindigkeit. 0 steht still, 1 sind 0,6 Zyklen pro Sekunde. **Ebenen:** Anzahl der Kopien, von 2 bis 5. **Drehen:** Dreht die Kopien, während sie wachsen. 0,5 ist neutral. **Überlappung:** Wie die Kopien überblendet werden. Niedrige Werte blenden breit über. Hohe Werte lassen jeweils eine Kopie vorherrschen. |
| Flow Displace | Schiebt das Bild mit einem langsam bewegten Rauschfeld herum, wie Rauch oder Wasser. Es folgt nicht der Bewegung im Video. | **Stärke:** Wie weit das Bild geschoben wird, bis zu 30 % des Bildes. **Skalierung:** Größe des Rauschmusters. Hohe Werte geben ein feineres Muster. **Geschwindigkeit:** Wie schnell sich das Rauschen bewegt. 0 friert es ein. **Detail:** Anzahl der Rauschebenen, von 1 bis 4. |
| Camera Shake | Wackelt das Bild wie eine Handkamera und stößt es mit jedem Beat an. | **Stärke:** Größe des dauernden Wackelns. **Geschwindigkeit:** Geschwindigkeit des Wackelns. **Beat-Kick:** Wie hart jeder Beat das Bild anstößt, bis zu 2 % des Bildes. **Rollen:** Wie stark sich das Bild beim Wackeln neigt. |
| Shatter | Zerbricht das Bild in Glasscherben, die im Beat auseinanderfliegen. | **Splitter:** Anzahl der Scherben über die Bildhöhe, von 3 bis 11. **Explosion:** Wie weit die Scherben auseinanderfliegen. Der Beat und ein Kick drücken sie nach außen. **Kante:** Helligkeit der Neonlinien entlang der Risse. **Rotation:** Wie stark sich die Scherben beim Auseinanderfliegen drehen. |

## Glitch, Retro und Textur {#ref-retro}

Diese Effekte fügen die Fehler und die Textur von altem oder kaputtem Video hinzu.

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Glitch | Verschiebt Zeilen des Bildes zufällig seitlich, wie bei einem gestörten Signal. | **Stärke:** Wie viele Zeilen getroffen werden und wie weit sie verschoben werden. **Blockgröße:** Anzahl der Zeilen, in die das Bild geschnitten wird, von 6 bis 60. Ein höherer Wert gibt mehr und dünnere Streifen. **Rate:** Wie oft das Muster wechselt, von 2 bis 24 Mal pro Sekunde. **Farbtrennung:** Schiebt Rot und Blau auf den verschobenen Zeilen auseinander, bis zu 3 % des Bildes. |
| Block Glitch | Lässt quadratische Blöcke des Bildes an andere Stellen springen und tauscht ihre Farben, wie bei einem beschädigten digitalen Bild. | **Stärke:** Anteil der Blöcke, die getroffen werden, bis zu 60 %. **Blockgröße:** Blockgröße. Das Bild ist bei 0 40 Blöcke hoch und bei 1 6 Blöcke hoch. **Rate:** Wie oft das Muster wechselt, von 2 bis 20 Mal pro Sekunde. |
| RGB Split | Zieht den roten und den blauen Anteil des Bildes auseinander. | **Stärke:** Wie weit Rot und Blau auseinanderrücken, bis zu 5 % des Bildes. **Winkel:** Richtung der Verschiebung, eine volle Drehung über den Regler. **Beat-Puls:** Mit jedem Beat wächst die Verschiebung bis auf das Vierfache und fällt dann zurück. |
| Chromatic Aberration | Trennt die Farben zum Bildrand hin wie bei einem billigen Objektiv. | **Stärke:** Wie weit Rot und Blau auseinandergezogen werden. Die Trennung wächst mit dem Abstand von der Mitte. **Abfall:** Niedrige Werte trennen gleichmäßig mit dem Abstand. Hohe Werte halten die Mitte sauber und schieben die Trennung an die Ränder. **Beat-Puls:** Mit jedem Beat wächst die Trennung bis auf das Vierfache und fällt dann zurück. |
| Scanlines | Zeichnet dunkle waagerechte Linien über das Bild wie bei einem Monitor. | **Dichte:** Anzahl der Linien, von 80 bis 600. **Stärke:** Wie dunkel die Lücken zwischen den Linien sind. **Scrollen:** Bewegt die Linien. 0,5 steht still. |
| VHS | Lässt das Bild wie ein abgenutztes Videoband aussehen. | **Verzerrung:** Wie stark die Zeilen wackeln und wie weit das wandernde Tracking-Band sie zur Seite schiebt. **Rauschen:** Wie viel Rauschen dazukommt. Im Tracking-Band ist es am stärksten. **Verlauf:** Wie weit Rot und Blau zur Seite verlaufen, bis zu 1,2 % des Bildes. **Tracking:** Wie schnell das Tracking-Band durch das Bild wandert. |
| CRT | Lässt das Bild wie einen alten Röhrenmonitor aussehen. Außerhalb des gewölbten Schirms ist es schwarz. | **Krümmung:** Wie stark sich der Schirm wölbt. Dabei werden auch die Ecken dunkler. **Maske:** Stärke des Streifenmusters aus Rot, Grün und Blau. **Zeilen:** Stärke der dunklen Linien. **Flackern:** Flackern der Helligkeit, bis zu 12 %. |
| Film Grain | Fügt Filmkorn hinzu. | **Stärke:** Wie stark das Korn ist. **Größe:** Korngröße, von 1 bis 4 Pixeln. **Farbe:** 0 gibt graues Korn, 1 gibt farbiges Korn. **Flackern:** Flackern der Helligkeit 24 Mal pro Sekunde, bis zu 15 % nach oben oder unten. |
| Strobe | Lässt das Bild im Takt des Beats aufblitzen. | **Rate:** Blitze pro Beat. Der Regler hat fünf Stufen: jeden zweiten Beat, einmal, 2, 4 oder 8 Mal pro Beat. **Tastgrad:** Wie lange jeder Blitz dauert, von 5 % bis 50 % seines Zyklus. **Modus:** Unter 0,5 ist der Blitz weiß, ab 0,5 ist er schwarz. |

## Kanten und Umrisse {#ref-edges}

Diese Effekte finden die Kanten des Bildes und zeichnen sie. Um das Bild nach seinen Kanten zu behalten oder abzuschneiden, siehe Edge Mask in [Chroma Key und Edge Mask](#effects/chroma-key-edge-mask).

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Edge Detect | Zeichnet die Kanten des Bildes und blendet flache Flächen aus. | **Stärke:** Wie stark Kanten verstärkt werden, vom 1- bis zum 16-Fachen. **Bild behalten:** Mischt das Originalbild wieder dazu. Bei 0 sind nur die Kanten zu sehen. **Quellfarbe:** 0 zeichnet weiße Kanten, 1 zeichnet die Kanten in den Farben des Bildes. |
| Neon Edge | Zeichnet die Kanten des Bildes als leuchtende Neonlinien auf einer dunklen Kopie des Bildes. | **Stärke:** Wie stark Kanten erfasst werden, vom 2- bis zum 20-Fachen. **Glühen:** Breite und Helligkeit des Glühens um die Linien. **Farbton:** Farbe der Linien, gewählt rund um den Farbkreis. **Regenbogen:** Mischt Farben bei, die der Helligkeit des Bildes folgen und sich mit der Zeit bewegen. |
| Line Art | Zeichnet nur die Kanten des Bildes als weiße Linien auf Schwarz, wie eine Federzeichnung. | **Empfindlichkeit:** Wie viele Kanten zu Linien werden. Höhere Werte finden schwächere Kanten. **Dicke:** Linienbreite, von etwa 1 bis 4 Pixeln. **Glühen:** Ein weiches Glühen um die Linien. **Quellfarbe:** 0 zeichnet weiße Linien, 1 zeichnet die Linien in den Farben des Bildes. |

## Effekte, die die Musik zeichnet {#ref-audio}

Diese beiden Effekte nutzen das Spektrum oder die Wellenform der Musik selbst, nicht nur ihren Beat. Sie brauchen eingehende Musik, siehe [Audio und Musik](#audio).

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Oscilloscope | Zeichnet die Wellenform der Musik als leuchtende Linie über das Bild. | **Höhe:** Wie hoch die Welle ist, von 10 % bis 45 % der Bildhöhe. **Dicke:** Dicke der Linie. **Glühen:** Wie weit sich das Glühen um die Linie ausbreitet. **Farbton:** Farbe der Linie, gewählt rund um den Farbkreis. |
| Spectrum Warp | Schiebt das Bild mit dem Spektrum der Musik nach oben und unten oder zur Seite. | **Stärke:** Wie weit das Spektrum das Bild schiebt, bis zu 15 % des Bildes. **Bereich:** Wie viel vom Spektrum über das Bild verteilt wird, von 40 % bis 100 %. **Richtung:** Unter 0,5 wird das Bild entlang seiner Breite nach oben und unten geschoben. Ab 0,5 wird es entlang seiner Höhe zur Seite geschoben. **Spiegeln:** Ab 0,5 wird das Spektrum um die Mitte gespiegelt. |

## Effekte mit 3D-Look {#ref-3d}

Diese Effekte bauen aus dem flachen Bild einen dreidimensionalen Look. Sie tragen in der Effektliste die Markierung [3D]. Sie laden kein Modell und keine 3D-Szene: Jeder von ihnen ist ein Shader, der auf das Bild seines Slots zeichnet. Viele zeigen außerhalb der Form, die sie zeichnen, Schwarz. Leg sie also dorthin, wo Schwarz in Ordnung ist, zum Beispiel auf den untersten Layer.

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Perspective Plane | Legt das Bild auf einen Boden, der zu einem Horizont davonläuft und auf dich zu scrollt. Über dem Horizont ist das Bild schwarz. | **Horizont:** Höhe der Horizontlinie. **Zoom:** Maßstab des Bodenmusters, vom 1/2- bis zum etwa 2,8-Fachen. **Scrollen:** Wie schnell sich der Boden auf dich zu bewegt. 0,5 steht still, darunter bewegt er sich weg. **Nebel:** Wie weit das Bild nahe dem Horizont ins Schwarz ausblendet. |
| Tunnel Map | Legt das Bild um die Wände eines Tunnels, durch den du fliegst. | **Segmente:** Anzahl der Bildkopien rund um den Tunnel: 2, 4, 6 oder 8. **Tiefe:** Maßstab des Bildes entlang des Tunnels, zwischen 1/2 und 2. **Geschwindigkeit:** Fluggeschwindigkeit. 0,5 steht still, darunter fliegt es rückwärts. **Verdrehung:** Verdrehung der Tunnelwände. 0,5 ist neutral. |
| Fisheye | Krümmt das Bild wie ein Fischaugenobjektiv. Außerhalb der Linse ist es schwarz. | **Stärke:** 0,5 ist neutral. Darüber wölbt sich das Bild wie bei einem Fischauge, darunter wird es zusammengezogen. **Zoom:** 0,5 ist neutral. Der Maßstab ändert sich um einen Faktor zwischen 1/2 und 2. **Chromatisch:** Farbsäume am Rand, bis zu 4 %. |
| Sphere Map | Legt das Bild um eine Kugel, die du ansiehst. Außerhalb der Kugel ist es schwarz. | **Radius:** Größe der Kugel, von 0,6 bis 1,4. **Drehung:** Dreht die Kugel um einen festen Winkel, eine volle Drehung über den Regler. **Rotation:** Dreht die Kugel dauernd. 0,5 steht still, darunter dreht sie in die eine Richtung, darüber in die andere. **Licht:** Stärke von Schattierung und Lichtrand. 0 zeigt das Bild flach. |
| Cube Spin | Zeigt das Bild auf den sechs Seiten eines sich drehenden Würfels. Außerhalb des Würfels ist es schwarz. | **Größe:** Größe des Würfels, von 0,6 bis 1,4. **Rotation:** Wie schnell sich der Würfel um seine senkrechte Achse dreht. 0 steht still. **Neigung:** Neigung des Würfels. **Kanten:** Wie stark die Kanten der Seiten gefärbt sind. |
| Cylinder Wrap | Legt das Bild um einen sich drehenden Zylinder. Außerhalb des Zylinders ist es schwarz. | **Radius:** Radius des Zylinders, von 0,6 bis 1,5. **Rotation:** Wie schnell sich der Zylinder dreht. 0,5 steht still, darunter dreht er in die eine Richtung, darüber in die andere. **Neigung:** Neigung des Zylinders. 0,5 steht aufrecht. **Höhe:** Höhe des Zylinders, von 0,9 bis 1,6. |
| Floor Reflect | Quetscht das Bild in den oberen Teil des Bildschirms und spiegelt es in einem wellenden Boden darunter. | **Horizont:** Höhe des Horizonts, von 35 % bis 75 % der Bildhöhe. **Ausblenden:** Wie weit die Spiegelung nach unten reicht, bevor sie ausblendet. Höhere Werte reichen weiter. **Wellen:** Stärke der Wellen in der Spiegelung. **Weichzeichner:** Wie stark die Spiegelung mit dem Abstand verwischt. |
| Plane 3D | Kippt das Bild wie eine flache Karte im Raum. Außerhalb der Karte ist es schwarz. | **Neigung X:** Kippen nach vorn und hinten. 0,5 steht aufrecht, der Bereich ist in jede Richtung etwa 70 Grad. **Neigung Y:** Drehen nach links und rechts. 0,5 zeigt zu dir, der Bereich ist in jede Richtung etwa 70 Grad. **Perspektive:** Abstand der Kamera. Höhere Werte rücken die Kamera weg und flachen die Perspektive ab. **Schwung:** Wie stark die Karte von selbst schwingt. 0 hält sie still. |
| Crystal Tunnel | Lässt dich durch einen Tunnel mit flachen Kristallwänden fliegen, die das Bild zeigen. | **Facetten:** Anzahl der Seiten des Tunnels, von 3 bis 12. **Tiefe:** Länge des Bildes entlang des Tunnels, von 0,5 bis 1,8. **Geschwindigkeit:** Fluggeschwindigkeit. 0,5 steht still, darunter fliegt es rückwärts. Ein Kick schiebt den Tunnel ein Stück vor. **Glanz:** Helligkeit der Kanten zwischen den Wänden. |
| Mirror Corridor | Zeigt das Bild auf Boden, Decke und Wänden eines langen Korridors, durch den du dich bewegst. | **Breite:** Breite des Korridors, von 0,5 bis 1,6. **Höhe:** Höhe des Korridors, von 0,4 bis 1,4. **Geschwindigkeit:** Geschwindigkeit durch den Korridor. 0,5 steht still, darunter bewegt es sich rückwärts. Ein Kick schiebt ein Stück vor. **Nebel:** Wie weit das Bild in der Ferne ins Schwarz ausblendet. Höhere Werte zeigen weiter. |
| Frame Tunnel | Zeigt eine Reihe ineinandergeschachtelter Bildrahmen, die in der Ferne kleiner werden. | **Rahmen:** Anzahl der Rahmen, von 4 bis 10. **Geschwindigkeit:** Wie schnell sich die Rahmen auf dich zu bewegen. 0 steht still. **Verdrehung:** Dreht jeden Rahmen etwas weiter als den davor. 0,5 ist neutral. **Glühen:** Helligkeit der weißen Umrandung jedes Rahmens. |
| Crystal Facets | Zerlegt das Bild in bewegte Kristallzellen, die das Bild jeweils etwas anders brechen. | **Zellen:** Anzahl der Zellen über die Bildhöhe, von 3 bis 12. **Brechung:** Wie weit jede Zelle das Bild verschiebt, bis zu 12 % des Bildes. **Kante:** Helligkeit der Linien zwischen den Zellen. **Rotation:** Wie schnell sich das Zellenraster dreht. 0,5 steht still. |
| Relief Light | Behandelt die Helligkeit des Bildes als Höhe und beleuchtet das Relief mit einer wandernden Lampe. | **Höhe:** Wie hoch das Relief ist. **Lichtwinkel:** Richtung des Lichts, eine volle Drehung über den Regler. **Glanz:** Helligkeit der glänzenden Lichter. **Rotation:** Wie schnell das Licht kreist. 0,5 steht still. |
| Glass Orb | Lässt eine Glaskugel über dem Bild schweben. In der Kugel ist das Bild gebrochen. | **Größe:** Größe der Kugel, Radius von 0,12 bis 0,46 Bildhöhen. **Brechung:** Wie das Bild gebrochen wird. Bei 0 ist es vergrößert, bei 1 steht es wie in einer echten Glaskugel auf dem Kopf, und nahe 0,5 zeigt die Kugel nur eine Farbe. **Bewegung:** Wie weit die Kugel über das Bild wandert. 0 hält sie in der Mitte. **Glanz:** Helligkeit der Lichter und des Randes. |
| Wormhole | Zieht das Bild in einen spiralförmigen Tunnel mit einem leuchtenden Schlund in der Mitte. | **Verdrehung:** Wie stark sich der Tunnel verdreht. 0,5 ist neutral. **Tiefe:** Länge des Bildes entlang des Tunnels. **Geschwindigkeit:** Fluggeschwindigkeit. 0,5 steht still, darunter fliegt es rückwärts. Ein Kick schiebt ein Stück vor. **Glühen:** Helligkeit des Glühens in der Mitte. |
| Carousel | Stellt Kopien des Bildes als Karten auf einen Ring, der sich um dich dreht. | **Karten:** Anzahl der Karten, von 3 bis 10. **Rotation:** Wie schnell sich der Ring dreht. 0,5 steht still, darunter dreht er in die eine Richtung, darüber in die andere. **Radius:** Radius des Rings, von 0,8 bis 1,7. **Neigung:** Neigung der Ansicht. 0,5 schaut gerade auf den Ring. |
| Tilt Shift | Hält einen Streifen des Bildes scharf und verwischt den Rest, wie bei einem Miniaturfoto. | **Fokus:** Höhe des scharfen Streifens, von 20 % bis 80 % der Bildhöhe. **Weichzeichner:** Wie stark das Bild außerhalb des Streifens verwischt. **Bereich:** Breite des scharfen Streifens, von 2 % bis 35 % der Bildhöhe. **Farbkraft:** Fügt Farbe und etwas Kontrast hinzu. |
| Parallax Stack | Stapelt Kopien des Bildes in der Tiefe, jede etwas kleiner, und lässt sie gegeneinander schwanken. | **Ebenen:** Anzahl der Kopien, von 3 bis 8. **Streuung:** Wie viel kleiner die tiefste Kopie ist, von 5 % bis 55 %. **Schwanken:** Wie weit der Stapel schwankt, bis zu 8 % des Bildes. Ein Kick verstärkt es. **Ausblenden:** Wie viel dunkler die tieferen Kopien sind. |
| Chrome Liquid | Macht das Bild zu einer flüssigen Chromfläche, die einen Studiohimmel spiegelt. | **Höhe:** Wie stark die Helligkeit des Bildes die Fläche formt. **Umgebung:** Wie stark die Spiegelungen gefärbt sind. **Glanz:** Helligkeit und Schärfe der Spiegelungen. **Fluss:** Wie stark und wie schnell die Fläche wellt. |
| Image Terrain | Macht das Bild zu einer Hügellandschaft, in der helle Teile hoch sind, und fliegt darüber. | **Höhe:** Wie hoch die Hügel sind. **Neigung:** Neigung der Ansicht, von etwa 3 bis 26 Grad. **Flug:** Fluggeschwindigkeit. 0,5 steht still, darunter fliegt es rückwärts. Ein Kick schiebt ein Stück vor. **Nebel:** Wie weit du sehen kannst. Höhere Werte schieben den Nebel weiter weg, du siehst also weiter. |
| Hyperspace | Zieht das Bild zu einer Zoom-Unschärfe mit vorbeifliegenden Sternstreifen, wie ein Sprung in Lichtgeschwindigkeit. | **Geschwindigkeit:** Geschwindigkeit der Zoom-Unschärfe und der Streifen. Ein Kick macht die Unschärfe stärker. **Streifen:** Länge und Helligkeit der Sternstreifen. **Farbsaum:** Farbsaum in der Zoom-Unschärfe, bis zu 3 %. **Blitz:** Blitz in der Mitte bei einem Kick. |

## Glas-Effekte {#glass-effects}

Die zwei Glas-Effekte füllen transparente Flächen, siehe [Transparente Flächen](#effects/effect-alpha).

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Frosted Glass | Verwischt das Bild wie Milchglas mit feiner Körnung und einem milchigen Schleier. | **Frost:** Unschärfe, von 0,2 % bis 3 % der Bildhöhe. **Körnung:** Feine Körnung und eine kleine zufällige Verschiebung des Bildes. **Milchigkeit:** Ein heller Schleier, der das Bild aufhellt. **Beat-Puls:** Mit jedem Beat schwillt die Unschärfe bis auf das Zweieinhalbfache an und fällt dann zurück. |
| Prism Glass | Bricht das Bild in Prismenfacetten, die es ablenken und seine Farben trennen. | **Facetten:** Anzahl der Facetten über die Bildhöhe, von 3 bis 14. **Brechung:** Wie weit jede Facette das Bild ablenkt, von 0,4 % bis 6 %. **Streuung:** Wie stark sich Rot und Blau an der Brechung trennen. **Glanz:** Helligkeit der Facettenkanten und Lichter. Die Kanten blitzen im Beat auf. |

## Rückkopplungs-Effekte {#feedback-effects}

Ein Rückkopplungs-Effekt merkt sich das Bild, das er einen Moment vorher gemacht hat, und mischt es in das nächste. So entstehen Schweife, Echos und Tunnel. Trails und Hue Feedback sind die älteren, Time Echo, Motion Smear, Feedback Transform und Accumulate kamen später.

Die Halbwertszeiten der neueren Effekte sind echte Sekunden, aus der Zeit zwischen zwei Bildern gerechnet. Ein Schweif hält bei 30, 60 oder 144 Bildern pro Sekunde gleich lang und bleibt stehen, solange die Show pausiert. Trails und Hue Feedback verblassen auf die alte Art, solange unter Einstellungen, Leistung, Rückkopplung nicht **Trails und Hue Feedback verblassen nach Zeit** eingeschaltet ist (standardmäßig aus). Rückkopplungsbilder halten 8 Bit Farbe, ein langsames Trails kann also ein paar Stufen über Schwarz stehen bleiben und ein schwaches Grau hinterlassen. Die neueren Effekte runden zufällig und verblassen ganz bis Schwarz.

Das Verblassen nach Zeit hat zwei Grenzen. Ein Bild, das länger als 0,1 Sekunden dauert, zählt als 0,1 Sekunden, nach einem Ruckler bleibt ein Schweif also heller, als die Uhr sagt. Und bei 60 Bildern pro Sekunde und darunter bleiben Trails und Hue Feedback bei einem schwachen Grau stehen. **Genaue Abnahme nach Zeit** an derselben Stelle (standardmäßig aus, ausgegraut, solange das Verblassen nach Zeit aus ist) nimmt beides für diese beiden Effekte weg, aber das Bild unterscheidet sich dann etwas von dem ohne, deshalb ist der Schalter aus. Das wurde mit einem Software-Renderer gemessen, nicht auf einer Grafikkarte.

**Einfrieren und Zurücksetzen.** Hat eine Ebene oder der Master einen Rückkopplungs-Effekt, zeigt das Effektfeld **Rückkopplung einfrieren** und **Rückkopplung zurücksetzen**. Einfrieren hält jedes Rückkopplungsbild, wo es ist, während das Live-Bild weiter darübergezeichnet wird. Zurücksetzen löscht sie sofort. Einfrieren wird nicht mit der Show gespeichert. Beides lässt sich auf MIDI und OSC legen (`master/feedback-freeze` und `master/feedback-reset`) und erscheint in der Weboberfläche. Einfrieren hält die Puffer von Shader-Clips und Shader-Filtern nicht fest, Zurücksetzen löscht auch diese.

**Speicher.** Jeder Rückkopplungs-Effekt hält ein Bild in der Größe seiner Ebene. Einstellungen, Leistung, Rückkopplung zeigt, wie viele Puffer in Benutzung sind und wie viel Speicher sie brauchen. Das **Rückkopplungs-Budget** (zu Beginn 256 MB, mindestens 64 MB, 0 schaltet es ab) ist das Meiste, das sie zusammen verbrauchen dürfen. Ist es aufgebraucht, wird ein neuer Puffer kleiner angelegt (drei Viertel, die Hälfte, bis zu einem Viertel des Bildes) und der Effekt funktioniert weiter. Passt selbst das nicht, zeigt der Effekt das Live-Bild ohne Schweife, bis wieder Speicher frei ist, und die Seite zählt die abgelehnten Puffer. **Rückkopplungs-Puffer wiederverwenden** hält einen freigegebenen Puffer ein paar Sekunden vor, damit das Aus- und Einschalten eines Effekts nicht jedes Mal neuen Speicher bei der Grafikkarte anfordert.

> Warnung: Mit dem Standardbudget können bei einer Show mit vier Ebenen und 4K-Ausgabe Rückkopplungspuffer kleiner als das Bild laufen. Erhöhe das Budget, wenn du den Speicher hast, oder senke die Ebenenauflösung.

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Trails | Behält die hellsten Teile der früheren Bilder, sodass bewegte Dinge einen Schweif hinterlassen. | **Rückkopplung:** Wie viel vom alten Bild bleibt. 0 heißt kein Schweif. **Zoom:** 0,5 ist neutral. Darüber wächst der Schweif mit jedem Bild nach außen, darunter schrumpft er zur Mitte. Höchstens 6 % pro Bild. **Drehen:** 0,5 ist neutral. Dreht den Schweif mit jedem Bild, bis zu etwa 3 Grad. |
| Hue Feedback | Ein Rückkopplungs-Effekt: Er behält die früheren Bilder und dreht ihre Farben bei jedem Bild ein wenig, sodass Schweife die Farbe wechseln. | **Rückkopplung:** Wie viel vom alten Bild bleibt. 0 heißt kein Schweif. **Zoom:** 0,5 ist neutral. Darüber wächst der Schweif nach außen, darunter schrumpft er zur Mitte. **Verdrehung:** 0,5 ist neutral. Dreht den Schweif und verbiegt ihn mit einem langsamen Wackeln. **Farbdrift:** 0,5 ist neutral. Dreht die Farbe des Schweifs bei jedem Bild, bis zu etwa 10 Grad Farbton. |
| Time Echo | Ein Rückkopplungs-Effekt: Er lässt von allem, was sich bewegt hat, eine verblassende Kopie zurück. | **Halbwertszeit:** Zeit, in der die Kopie auf die Hälfte verblasst, von 0,04 bis 3 Sekunden. **Abstand:** Wie weit die Kopie weggeschoben wird, bis zu 10 % des Bildes. **Winkel:** Richtung der Verschiebung, eine volle Drehung über den Regler. **Weichheit:** Verwischt die Kopie ein wenig. |
| Motion Smear | Ein Rückkopplungs-Effekt: Er mischt das Bild langsam zum neuen hin, sodass schnelle Bewegung verschmiert. | **Verschmieren:** Halbwertszeit des Verschmierens, von 0,01 bis 1,2 Sekunden. **Schieben:** Wie weit das alte Bild rutscht, bis zu 3 % des Bildes pro Bild bei 60 Bildern pro Sekunde. **Winkel:** Richtung des Rutschens, eine volle Drehung über den Regler. **Detail:** Lässt mehr vom scharfen Live-Bild durch. |
| Feedback Transform | Ein Rückkopplungs-Effekt, der einen Tunnel macht: Das alte Bild wird bei jedem Bild gezoomt, gedreht und verschoben. | **Halbwertszeit:** Zeit, in der die Schweife auf die Hälfte verblassen, von 0,05 bis 4 Sekunden. **Zoom:** 0,5 ist neutral. Darüber wachsen die Schweife nach außen, darunter schrumpfen sie zur Mitte. Ein Kick gibt einen kleinen Zoom dazu. **Drehen:** 0,5 ist neutral. Dreht die Schweife. **Drift:** 0,5 ist neutral. Schiebt die Schweife in eine Richtung, die sich langsam dreht. |
| Accumulate | Ein Rückkopplungs-Effekt, der Licht über die Zeit sammelt, wie bei einer langen Belichtung. | **Belichtung:** Länge des Zeitfensters, von 0,1 bis 10 Sekunden. **Modus:** Drei gleiche Teile: mitteln, das Hellste halten und belichten (baut sich auf und kann Weiß erreichen). **Verstärkung:** Macht das Bild bis zu dreimal heller, bevor es gesammelt wird. **Kick-Leeren:** Wie stark ein Kick das Gesammelte wegwischt. 0 heißt nie. |

## Vibrance, Channel Mask und Slit Scan {#vibrance-mask-slit}

Drei Effekte am Ende der Effektliste in der Bibliothek arbeiten etwas anders als die übrigen.

Vibrance fügt Farbe hinzu, wo wenig ist, und lässt kräftige Farben in Ruhe, das Bild wird also lebendiger, ohne grell zu werden. Die Sättigung des Masters ändert alle Farben um denselben Betrag, Vibrance nicht. Channel Mask schneidet das Bild nach seinen eigenen Werten zu. Was abgeschnitten ist, wird transparent: die Ebenen darunter scheinen durch, und auf der untersten Ebene oder in der Master-Kette erscheint es schwarz. Der Effekt schneidet mit dem Bild, auf dem er sitzt, und lädt kein zweites Bild, er ist also nicht der Mask-Effekt von Resolume.

Slit Scan bewegt ganze Pixel, das Bild bleibt also scharf, und die Strecke nach einer Sekunde ist bei 30, 60 oder 144 Bildern pro Sekunde gleich. Er bleibt stehen, solange die Show pausiert, beginnt schwarz und füllt sich mit den ersten Sekunden der Show. Wie die Rückkopplungs-Effekte hält er ein Bild pro Platz, folgt dem Rückkopplungs-Budget, hält mit Rückkopplung einfrieren an und beginnt mit Rückkopplung zurücksetzen von vorn. Hat das Budget keinen Platz für das Bild, zeigt der Effekt stattdessen das Live-Bild. Macht das Budget das Bild kleiner, ist der Lauf nicht mehr genau und die Streifen verwischen schnell: erhöhe das Budget oder senke die Ebenenauflösung. Beim Start-Budget hat das Bild bei 1080p und bei 4K die volle Größe (bei 4K braucht ein Bild 31,6 MiB). Das wurde auf einem Software-Renderer geprüft, nicht auf einer Grafikkarte.

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Vibrance | Fügt Farbe hinzu, wo wenig ist, und lässt kräftige Farben in Ruhe. | **Dynamik:** 0,5 ändert nichts, höher fügt Farbe hinzu, niedriger nimmt sie weg. **Hauttöne schützen:** 0 behandelt Hauttöne wie jede andere Farbe, 1 lässt sie, wie sie sind. **Mischung:** Mischt das Ergebnis mit dem Bild davor. |
| Channel Mask | Schneidet das Bild nach einem seiner eigenen Werte zu. Was abgeschnitten ist, wird transparent. | **Kanal:** Fünf gleiche Teile: Helligkeit, Rot, Grün, Blau und Alpha. **Schwellwert:** Wo der Schnitt liegt. **Weichheit:** Wie weich die Kante des Schnitts ist. **Invertieren:** Ab 0,5 tauschen der behaltene und der abgeschnittene Teil die Plätze. |
| Slit Scan | Liest eine Spalte des Bildes und schiebt sie über den Bildschirm, sodass Bewegung als Streifen gezeichnet wird. | **Schlitz:** Wo die Spalte (oder die Zeile) gelesen wird. **Geschwindigkeit:** Geschwindigkeit des Laufs, von 0,02 bis 2 Bildbreiten pro Sekunde. **Richtung:** Vier gleiche Teile: links, rechts, oben und unten. |

## Chroma Key und Edge Mask {#chroma-key-edge-mask}

Zwei weitere Effekte stehen am Ende der Effektliste in der Bibliothek. Beide schneiden das Bild zu, auf dem sie sitzen, und machen das Abgeschnittene transparent: die Ebenen darunter scheinen durch, und auf der untersten Ebene oder in der Master-Kette erscheint es schwarz. Chroma Key beurteilt eine Farbe ohne ihre Helligkeit, ein dunkles und ein helles Grün werden also gleich geschnitten, und ein halbtransparentes Bild behält seine Transparenz. Es gibt keine Spill-Entfernung und keine Kantenbereinigung, eine Person vor einem Greenscreen kann also einen grünen Saum behalten. Beide Effekte arbeiten wie jeder Effekt mit Deckkraft und Mischen und sehen bei jeder Bildrate gleich aus. Sie wurden auf einem Software-Renderer mit einer Rechnung derselben Formeln verglichen (höchstens 1 Stufe von 255 Unterschied), nicht auf einer Grafikkarte.

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Chroma Key | Schneidet eine Farbe aus dem Bild aus. Was abgeschnitten ist, wird transparent. | **Farbton:** Die Farbe, die ausgeschnitten wird, rund um den Farbkreis. 0,33 ist Grün, 0,66 ist Blau, 0 ist Rot. **Toleranz:** Wie weit ein Teil von dieser Farbe entfernt sein darf, bevor er stehen bleibt. **Weichheit:** Wie weich die Kante zwischen Abgeschnittenem und Behaltenem ist. **Invertieren:** Behält nur diese Farbe und schneidet den Rest ab. |
| Edge Mask | Behält das Bild nur dort, wo es Kanten hat. Flache Flächen werden transparent. | **Schwellwert:** Wie stark eine Kante sein muss, um zu bleiben. **Weichheit:** Wie weich die Grenze ist. **Breite:** Wie weit die verglichenen Punkte auseinanderliegen, von 1 bis 6 Pixeln bei 1080p. Die Breite sieht bei anderen Größen gleich aus. **Invertieren:** Behält alles außer den Kanten. |

## Person Key und Person Cutout {#person-effects}

Zwei Effekte nutzen die Personenmaske der Personenerkennung, siehe [Personen im Kamerabild finden](#live-sources/person-detection). **Person Key** setzt die Person auf einen Hintergrund oder den Hintergrund auf die Person. Die Fläche außerhalb ist nicht transparent, sie ist der Hintergrund. **Person Cutout** macht echte Transparenz: Der Layer ist nur dort sichtbar, wo die Person ist, und die Ebenen darunter scheinen überall sonst durch. Die Personenerkennung ist experimentell und standardmäßig aus. Solange sie aus ist, lassen beide Effekte das Bild unverändert durch. Die Maske folgt dem Kamerabild, nutze sie also auf einem Kamera-Layer ohne Skalierung, und rechne damit, dass die Maske bis zu etwa eine Fünftelsekunde alt ist.

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Person Key | Nutzt die Personenmaske der Personenerkennung, um die Person zu behalten, zu ersetzen oder zu umranden. Er braucht die eingeschaltete Personenerkennung, sonst läuft das Bild unverändert durch. | **Modus:** Vier gleiche Teile: das Bild nur dort, wo die Person ist, das Bild nur dort, wo die Person nicht ist, die Person als flache Farbe und der Umriss der Person. **Weichheit:** Weichheit der Maskenkante. Im Umrissmodus legt sie auch die Breite der Linie fest. **Hintergrundfarbe:** Von Schwarz (0) bis zu einem dunklen Farbton (1) für die Fläche, die nicht gezeigt wird. Die Fläche ist nicht transparent. **Farbe:** Der Farbton, gewählt rund um den Farbkreis. Er färbt den Hintergrund, die flache Person und den Umriss. |
| Person Cutout | Behält die Ebene nur dort, wo die Person ist. Überall sonst wird sie transparent, sodass die Ebenen darunter durchscheinen. Er braucht die eingeschaltete Personenerkennung. | **Weichheit:** Weichheit der Kante des Schnitts. **Invertieren:** Zeigt die Ebene überall außer dort, wo die Person ist. |

> Hinweis: Beide Effekte wurden nur mit am Computer erzeugten Bildern und Software-Rendering ausprobiert, nicht mit einer echten Kamera, echten Bühnenlichtern oder einer Grafikkarte.

## Transform-Effekte {#transform-effects}

Transform, Slice Transform und Smooth Transform bewegen das Bild, statt es umzufärben. Es ist dieselbe Transformation, die ein Clip, ein Layer, eine Gruppe und der Master haben, in einen Effekt-Slot gelegt, du kannst sie also an jede Stelle der Kette setzen, zum Beispiel vor einen Rückkopplungs-Effekt. [Bilder verschieben, skalieren und drehen](#layers/transform) beschreibt die Werte, die Anpassungsmodi und den Gizmo, und die Datei docs/TRANSFORM.md des Projekts hat die Einzelheiten.

Sie zeigen Felder mit echten Werten statt Reglern von 0 bis 1, und sie haben weder Deckkraft noch Mischen noch eine Zeile für die Musikreaktion. Die Werte haben keine MIDI- oder OSC-Ziele. Eine Transformation, die auf ihren neutralen Werten steht, zeichnet nichts und kostet nichts. Jeder Wert, der nicht neutral ist, kostet einen weiteren Bilddurchlauf.

| Effekt | Was er tut | Werte |
| --- | --- | --- |
| Transform | Verschiebt, skaliert und dreht das Bild an dieser Stelle der Kette. | **Position X** und **Position Y** gehen von -200 % bis 200 % des Bildes, positives Y bewegt nach oben. **Skalierung** geht von 0,05 bis 8 (bei ausgeschalteter Skalierung koppeln gibt es Skalierung X und Skalierung Y). **Drehung** geht von -360 bis 360 Grad. **Anker X** und **Anker Y** (0 bis 1) legen den Punkt fest, um den gedreht und skaliert wird. Das sind Felder mit echten Werten, keine Regler von 0 bis 1. |
| Slice Transform | Setzt das Bild an dieser Stelle der Kette in das Rechteck einer Slice einer Ausgabe. | **Slice** wählt die Slice, aufgeführt als Ausgabe 1 / Name der Slice. **Anpassung** ist Einpassen, Füllen, Strecken oder Originalgröße. Darunter stehen dieselben Felder wie bei Transform. |
| Smooth Transform | Der Transform-Effekt mit Verzögerung: Das Bild gleitet zu den Werten, statt zu springen. | **Gleiten:** **Gleiten** ist die Halbwertszeit des Gleitens, von 0 bis 4 Sekunden (4 Sekunden mal das Quadrat des Reglers): 0 folgt sofort, 0,25 sind 0,25 Sekunden, 0,5 ist 1 Sekunde und 1 sind 4 Sekunden. Darunter stehen dieselben Felder wie bei Transform. |

## Strokes {#strokes-effect}

Strokes malt das Bild mit kurzen Pinselstrichen neu, wie ein schnelles Gemälde. Die Striche folgen den Kanten des Bildes, Umrisse bleiben also erkennbar.

| Regler | Was er tut |
| --- | --- |
| Pinselgröße | Wie breit ein Strich ist |
| Strichlänge | Wie lang ein Strich entlang der Kanten gezogen wird |
| Richtung | Der Winkel der Striche in flachen Flächen, wo das Bild keine Kante hat, der sie folgen könnten |
| Detail | Wie viel von der feinen Struktur des Bildes durch die Striche scheint |

Unter den Reglern wählt eine Liste den Pinsel. Eingebauter Pinsel malt weiche Borsten. Ein schwarz-weißes PNG oder JPEG aus dem Masken-Ordner malt stattdessen mit seinen weißen Teilen, entlang jedes Strichs gestreckt: ein runder Punkt gibt Tupfer, eine ausgefranste Linie trockene Striche. Masken-Ordner öffnet diesen Ordner.

## Auto Mask {#auto-mask}

Auto Mask macht die dunklen Teile eines Bildes von selbst durchsichtig, so liegt ein Clip auf Schwarz ohne Key über den Layern darunter. Threshold stellt ein, wie hell ein Teil sein muss, um zu bleiben, Softness, wie weich die Kante ist, Invert behält stattdessen die dunklen Teile, und Keep Colour auf 0 macht das, was bleibt, weiß, als Maske für den nächsten Layer.

Wie jeder Effekt kann er auf die Musik reagieren, siehe [Auf die Musik reagieren](#effects/effect-react). Er wird in einem Durchgang gezeichnet.

## Mask Blend {#mask-blend-effect}

Mask Blend stanzt das Bild mit einem Schwarzweiß-Bild aus. Weiß lässt das Bild stehen, Schwarz macht es durchsichtig, und Grau lässt es teilweise durchscheinen. Leg die Bilder in den Ordner `masks` des Datenordners (PNG oder JPEG, je bis zu 16 MB). Die Schaltfläche Masken-Ordner unter den Reglern öffnet ihn, und die Liste daneben wählt das Bild.

| Regler | Was er tut |
| --- | --- |
| Stärke | Wie stark das Bild ausstanzt. Bei null wird nichts ausgestanzt |
| Invertieren | Tauscht Schwarz und Weiß |
| Weichheit | Macht den Rand der Maske weich |
| Skalierung | Macht die Maske um die Bildmitte kleiner oder größer. Bei 0,50 füllt sie das Bild, und außerhalb einer kleineren Maske wird das Bild weggestanzt |

Das Bild wird mit seinem Dateinamen gespeichert. Auf einem anderen Computer muss die Datei auch dort im Masken-Ordner liegen. Bis dahin zeigt der Effekt Dieses Bild liegt nicht im Masken-Ordner und lässt das Bild durch. Wie du einen anderen Layer statt eines Bildes als Maske nimmst, steht unter [Die Layer darunter maskieren](#layers/layer-mask).

## Tiefen-Effekte {#depth-effects}

Depth Blur, Depth Fog, Depth Displace, Depth Mask und Depth View nutzen, wie weit jeder Teil des Bildes entfernt ist. NyrexVJ berechnet das aus dem flachen Bild mit einem kleinen KI-Modell, MiDaS v2.1 small. Das ist experimentell und anfangs aus. Solange es aus ist, lassen die fünf Effekte das Bild unverändert durch.

Zum Einschalten öffne Einstellungen, Leistung, Tiefe für Effekte und hak Tiefe für die Tiefen-Effekte berechnen (experimentell) an. Die Modelldatei ist nicht Teil von NyrexVJ. Sie ist 64 MB groß und hat die MIT-Lizenz. Die Seite zeigt ihre Quelle, Lizenz und Größe, und nichts wird heruntergeladen, bis du Ich bin einverstanden, dass NyrexVJ sich einmal mit github.com verbindet, um diese Datei herunterzuladen anhakst und Modell herunterladen drückst. NyrexVJ prüft dann die Größe und eine feste Prüfsumme und nutzt keine Datei, die nicht passt. Nichts von deinem Computer wird gesendet.

| Effekt | Was er tut |
| --- | --- |
| Depth Blur | Hält einen Abstand scharf und macht unscharf, was davor oder dahinter liegt. Fokus ist der scharfe Abstand, Bereich, wie tief die scharfe Zone ist, Stärke, wie stark die Unschärfe wird, Qualität, wie glatt sie ist |
| Depth Fog | Legt einen Nebel über die Teile, die weit weg sind. Abstand legt fest, wo der Nebel beginnt, Dichte, wie dicht er wird, Farbton und Helligkeit seine Farbe |
| Depth Displace | Verschiebt nahe und ferne Teile in verschiedene Richtungen, was einem flachen Bild etwas Raum gibt. Stärke ist die Kraft, Richtung der Winkel, Mitte der Abstand, der an seinem Platz bleibt, Weich, wie sanft die Verschiebung ist |
| Depth Mask | Behält nur die Teile zwischen zwei Abständen und macht den Rest durchsichtig. Nah und Fern legen die beiden Abstände fest, Weichheit den Rand, Invertieren tauscht innen und außen |
| Depth View | Zeigt die Tiefe selbst, nah hell und fern dunkel. Kontrast spreizt sie, Farben macht aus dem Grau eine Farbskala, Mischung mischt sie mit dem Bild |
| Depth Pixelation | Pixelt nahe und ferne Teile mit verschieden großen Zellen. Cells Near und Cells Far stellen die beiden Größen ein, Center, wo nah in fern übergeht, Smooth, wie weich die Tiefe genommen wird |
| Depth Shift | Verschiebt das Bild nach seiner Tiefe, auf Wunsch mit Farbversatz. Amount ist die Stärke, Direction der Winkel, Split der Abstand, der stillsteht, Colour Split zieht Rot und Blau auseinander |

- Die Tiefe ist relativ. Der nächste Teil jedes Bildes ist 1 und der fernste 0, derselbe Abstand kann also einen anderen Wert bekommen, wenn etwas näher an die Kamera kommt.
- Das Modell läuft auf dem Prozessor in einem eigenen Thread, auf einer Kopie von 256 x 256 Pixeln. Auf dem Test-Computer mit 2 Kernen dauerte ein Tiefenbild etwa 0,46 Sekunden. Tiefenbilder pro Sekunde (1 bis 30, anfangs 5) legt fest, wie oft es das versucht; zwischen zwei Tiefenbildern bleibt das letzte stehen, ein schnelles Objekt hängt also nach. Die Seite zeigt, wie lange das letzte Tiefenbild dauerte.
- Es gibt immer ein Tiefenbild. Mit Tiefen-Effekten auf mehreren Layern wird das Bild des ersten, der gezeichnet wird, für alle genutzt, leg sie also auf einen Layer oder auf den Master.

> Hinweis: Die Tiefen-Effekte wurden nur mit computererzeugten Bildern und einem Software-Renderer auf einem Linux-Computer ausprobiert. Sie wurden nicht auf einer Grafikkarte, unter Windows, mit einer Kamera oder in einem Offline-Rendering ausprobiert, und wie gut die Tiefe in einer Show aussieht, ist nicht bekannt.

## Optischer Fluss und Fluss-Effekte {#effect-flow}

Kein Effekt in der Liste misst die Bewegung eines Videos. **Flow Displace** schiebt das Bild mit einem Rauschfeld herum, das sich von selbst bewegt und der Bewegung im Bild nicht folgt. Der optische Fluss, der misst, wie sich ein Video zwischen zwei Bildern bewegt, ist eine Einstellung für Videos und kein Effekt. Er kann die Bilder dazwischen zeichnen, Bewegungsunschärfe hinzufügen oder die gemessene Bewegung zeigen, er ist experimentell und standardmäßig aus, und er ist in [Flüssigere Bewegung mit optischem Fluss](#video/video-flow) beschrieben.

## Eigene Effekte {#own-effects}

Neben den eingebauten Effekten gibt es Effekte, die du selbst baust oder installierst: Node-Effekte aus dem Node-Editor (angezeigt als Node: Name) und ISF-Filter aus deinem Shader-Ordner (angezeigt als ISF: Name). Siehe [Der Node-Effekt-Editor](#nodes) und [Deine eigenen Shader](#shaders). Ein Plugin kann auch Video-Effekte hinzufügen, siehe [Video-Effekte](#plugins/plugin-effects). Um vier Effekte zusammenzuhalten, speichere sie als Kette, siehe [Effektketten](#generators/effect-chains).

# Die Bibliothek {#library}

Die Bibliothek ist der Tab des Browsers, in dem du alles findest, was du abspielen kannst: Clips für die Zellen, Effekte für die Effekt-Slots und die Dateien, die deine eigenen Szenen nutzen. Du durchsuchst und filterst sie, markierst Favoriten, versiehst Clips mit Tags und ersetzt einen Clip in allen Zellen auf einmal.

## Clips, Effekte und Dateien {#library-modes}

Der Tab Bibliothek im Browser hat drei Ansichten. Clips listet alles auf, was du in eine Zelle legen kannst, Effekte listet alles auf, was du in einen Effekt-Slot legen kannst, und Dateien zeigt die Dateien, die deine eigenen Szenen nutzen können. Die drei Knöpfe oben wechseln die Ansicht. Das Suchfeld daneben findet Einträge über ihren Namen, in der Ansicht Clips auch über Tags. Halte den Zeiger über das Feld, um einen Hinweis zu den Suchwörtern zu sehen. In den Ansichten Clips und Effekte sagt eine Zeile unten, wie viele Einträge gezeigt werden, zum Beispiel 12 / 140 Clips.

![Der Tab Bibliothek in der Ansicht Clips](library.webp)

## Clips filtern {#filters}

In der Ansicht Clips grenzt eine Reihe von 12 Filter-Knöpfen die Liste ein: Alle, 2D, 3D, Modelle, Szenen, Spout, Medien, Shader, Live, Generatoren, Favoriten und Routing. Die Reihe bricht um, wenn der Tab schmal ist. Das Suchfeld arbeitet zusätzlich zum Filter, ein Filter und ein Suchwort zusammen zeigen also nur Clips, die zu beidem passen.

| Filter | Was er zeigt |
| --- | --- |
| Alle | Jeden Clip, der in der Liste steht, auch Audiodateien |
| 2D | Jeden Clip, der kein 3D-Clip ist, also generative Clips, Bilder, Videos und Shader |
| 3D | Clips mit echtem 3D-Inhalt, etwa die eingebauten Meshes, Modelle und Szenen |
| Modelle | Deine eigenen .glb- und .gltf-Dateien |
| Szenen | Szenen, die du mit dem Clip Creator gemacht hast |
| Spout | Die vier Spout-Eingangs-Clips |
| Medien | Deine Bilder und Videos |
| Shader | Deine eigenen Shader-Dateien und ISF-Generatoren |
| Live | NDI-Eingangs-, Kamera-, Stream- und Plugin-Quellen-Clips |
| Generatoren | Text-Clips und Partikel-Clips, auch die eingebauten Partikel-Clips |
| Favoriten | Die Clips, die du mit einem Stern markiert hast, aus allen oben genannten |
| Routing | Die Clips, die ein Bild aus dem Programm selbst nehmen, siehe [Video-Routing](#outputs/video-routing) |

Audiodateien aus dem Medienordner erscheinen in Alle und 2D, und in Favoriten, wenn du sie markiert hast. Medien zeigt nur Bilder und Videos.

## Was eine Kachel zeigt {#library-tiles}

Jeder Clip ist eine Kachel mit seinem Bild und seinem Namen. Es sind so viele Kacheln pro Zeile, wie in den Tab passen. Auf der Kachel siehst du vielleicht:

- Eine kleine Markierung **neu** neben dem Namen, oder bei langem Namen in einer Ecke, bei Clips, die mit der aktuellen Version gekommen sind. Sie verschwindet mit der nächsten Nebenversion.
- Ein **Abzeichen** oben rechts, das die Art nennt: Spout, NDI, Kamera, Plugin, Stream, Audio, Video, Bild, Text, Partikel, Routing oder Rückkopplung, oder 3D bei 3D-Clips.
- Eine kleine **Raute** oben links bei einem Favoriten.
- Ein rotes Band **Datei fehlt**, wenn der Clip einen Pfad hat, die Datei aber weg ist.
- Einen blauen Rahmen, wenn die Kachel zu einer Auswahl gehört, siehe [Mehrere Clips auswählen](#library/library-select).

Halte den Zeiger einen Moment über eine Kachel, dann siehst du einen Tooltip mit dem Namen, den Tags, den Angaben zur Datei oder Szene (Größe, Bildrate, Dauer, Codec) und vier Erinnerungen: Ein Klick legt den Clip in die gewählte Zelle und spielt ihn ab, Strg+Klick oder Umschalt+Klick wählt mehrere Clips aus, du kannst ihn in eine beliebige Zelle oder Spalte ziehen, und ein Rechtsklick bietet mehr.

## Einen Clip benutzen {#using-clips}

Ein Klick auf einen Clip legt ihn in die gewählte Zelle und spielt ihn ab. Dieser Start ist immer sofort: das Start-Raster des Trigger-Fensters hält ihn nicht zurück, denn du wolltest den Clip ausdrücklich jetzt. Du kannst ihn auch auf eine beliebige Zelle ziehen oder auf einen Spaltenkopf, um ihn in den gewählten Layer dieser Spalte zu legen. Eine Zelle, die auf diese Weise einen anderen Clip bekommt, startet mit den Standardwerten für Wiedergabe, Transport und Transformation.

Ein Rechtsklick auf eine Kachel öffnet ein Menü:

- **In die gewählte Zelle legen** nennt die Zelle, zum Beispiel Ebene 2, Spalte 5.
- **In die nächste freie Zelle legen von** listet Ebene 4 bis Ebene 1 und nimmt die erste leere Zelle dieses Layers von links. Hat der Layer keine freie Zelle, bekommst du eine Meldung.
- **Zu Favoriten hinzufügen** oder **Aus Favoriten entfernen**, **Tags bearbeiten** und **Diesen Clip überall ersetzen**, unten beschrieben.
- **Im Clip Creator bearbeiten** bei Szenen, die du selbst gemacht hast.

## Favoriten und Tags {#favorites-tags}

Klick mit rechts auf einen Clip und wähl Zu Favoriten hinzufügen. Favoriten zeigen eine kleine Raute in der Liste und stehen alle im Filter Favoriten. Tags bearbeiten öffnet ein kleines Fenster, in dem du im Feld Neuer Tag ein Wort tippst und mit Enter oder Addieren hinzufügst, zum Beispiel `intro` oder `rot`. Ein Clip kann 8 Tags mit bis zu 24 Zeichen haben. Passt ein Tag nicht, bekommst du eine Meldung. Das Fenster zeigt die Tags des Clips als Knöpfe, ein Klick auf einen entfernt ihn. Darunter listet es unter Tags in deiner Bibliothek bis zu 16 Tags auf, die andere Clips schon benutzen, damit du einen anklicken kannst, statt ihn noch einmal zu tippen.

Ein Tag wird in Kleinbuchstaben gespeichert, Leerzeichen werden zu Bindestrichen, ein führendes `#` fällt weg, und Anführungszeichen und Backslashes werden entfernt. Aus `Rotes Glühen` wird also `rotes-glühen`.

Das Suchfeld versteht Tags. Jedes Wort, das du tippst, muss passen, und ein Wort passt, wenn es Teil des Namens des Clips oder Teil eines seiner Tags ist. Groß- und Kleinschreibung spielt keine Rolle. `tag:rot` findet nur Clips mit einem Tag, das mit `rot` beginnt, und `is:fav` (auch `is:favorite`) findet nur Favoriten. Du kannst sie verbinden, zum Beispiel `is:fav tag:intro glow`.

Favoriten und Tags stehen in `library_meta.json` im Datenordner, neben deinen eigenen Dateien, und nicht in Presets. Sie gehören zum Namen des Clips. Benennst du eine Datei um, beginnt der neue Name ohne Stern und ohne Tags. Eine Datei, die sich nicht lesen lässt, bleibt als `library_meta.json.damaged` erhalten, und du beginnst mit einer leeren Liste. Höchstens 4.096 Clips können einen Stern oder Tags tragen. Schlägt das Speichern fehl, sagt dir eine Meldung Bescheid, und das Log nennt den Grund.

## Mehrere Clips auswählen {#library-select}

Strg+Klick fügt in der Bibliothek einen Clip hinzu oder nimmt ihn heraus, Umschalt+Klick wählt den Bereich ab dem zuletzt angeklickten Clip, in der Reihenfolge der Liste, wie sie gerade gefiltert ist. Gewählte Kacheln bekommen einen blauen Rahmen. Eine Leiste unter der Liste sagt, wie viele Clips gewählt sind, zum Beispiel 3 Clips ausgewählt, und bietet diese Knöpfe:

- **Als Favorit markieren** und **Favorit entfernen** für alle gewählten Clips.
- **Auswahl aufheben**.
- Ein Feld **Tag** mit dem Knopf **Tag allen hinzufügen**. Eine Meldung sagt, wie viele Clips ein Tag bekommen haben.

Ein normaler Klick hebt die Auswahl auf und legt den Clip wie bisher in die gewählte Zelle. Ein Clip, den das Projekt nennt, der aber weder Pfad noch Datei hat, steht hier nicht, du findest ihn in der [Medienverwaltung](#video/media-manager).

## Einen Clip überall ersetzen {#replace-clip}

Tauschst du ein Video gegen eine bessere Fassung, musst du nicht jede Zelle anfassen. Klick mit rechts auf den Clip in der Bibliothek, wähl Diesen Clip überall ersetzen und such den neuen Clip aus. Jede Zelle in jedem Deck, die den alten Clip spielt, spielt dann den neuen. Layer-, Effekt- und Mischeinstellungen bleiben.

Der Menüpunkt öffnet ein kleines Fenster mit einer kurzen Erklärung, dem Haken Wiedergabe-Einstellungen der Zellen behalten, einem Suchfeld und einer Liste der anderen Clips. Das Suchfeld versteht dieselben Wörter, `tag:` und `is:fav` wie die Bibliothek, und die Liste zeigt alle Clips, welcher Filter-Knopf auch an ist. Ein Klick auf einen Clip führt den Austausch aus und schließt das Fenster.

Hak Wiedergabe-Einstellungen der Zellen behalten an, wenn Tempo, Schleife und Start jeder Zelle so bleiben sollen, wie sie sind. Ohne Haken starten die Zellen, die sich ändern, mit den Standardwerten für Wiedergabe, Transport und Transformation. Die Meldung danach sagt, wie viele Zellen jetzt den neuen Clip spielen. Rückgängig (`Strg+Z`) nimmt den ganzen Austausch in einem Schritt zurück.

Das Ersetzen ist für einen Clip gedacht, den du noch hast. Ist eine Datei weg, kann die Medienverwaltung dem Clip eine neue Datei zuordnen, siehe [Fehlende Dateien und die Medienverwaltung](#library/library-media).

## Die Ansicht Effekte {#library-effects}

Die Ansicht Effekte listet jeden Effekt, der in einen Effekt-Slot passt, in einer Spalte. Ein Klick fügt den Effekt in den ersten freien Slot des gewählten Layers ein. Sind alle vier Slots belegt, bekommst du eine Meldung. Du kannst einen Effekt auch auf einen Slot eines beliebigen Layers, einer Gruppe oder des Masters ziehen. Weiteres, was du siehst:

- Ein Effekt, der sich nicht kompilieren lässt, steht in Rot, und sein Tooltip sagt, warum.
- Effekte, die mit der aktuellen Version gekommen sind, tragen die kleine Markierung **neu**, 3D-Effekte ein **3D**-Abzeichen rechts.
- Das Suchfeld filtert hier nach dem Namen.
- Ein Rechtsklick bietet **Zu Layer hinzufügen 4** bis **Zu Layer hinzufügen 1** und **Zum Master hinzufügen**. Bei einem Effekt aus Nodes bietet er außerdem **Im Node-Editor bearbeiten**.
- Die Zeile unten sagt, wie viele Effekte gezeigt werden, zum Beispiel 40 / 120 Effekte.

Was die Effekte tun, steht unter [Effekte](#effects).

## Die Ansicht Dateien {#library-assets}

Dateien zeigt die Dateien, die deine eigenen Szenen und Clips nutzen können, in vier Listen mit der Größe jeder Datei rechts:

- **Modelle**: die Modelldateien. Dateien, die keine .glb sind, sind ausgegraut, weil sich nur .glb-Dateien in eigenen Szenen nutzen lassen.
- **Texturen**: die Dateien des Textur-Ordners.
- **Bilder und Videos**: deine Mediendateien. Ein Klick legt den Clip dieser Datei in die gewählte Zelle. Hat das Programm die Datei noch nicht gesehen, bittet dich eine Meldung, zuerst neu einzulesen.
- **Deine Szenen**: Szenen, die du im Clip Creator gespeichert hast. Ein Klick öffnet die Szene im Clip Creator.

Oben stehen die Knöpfe **Modell-Ordner**, **Textur-Ordner**, **Szenen-Ordner** und **Medien-Ordner**, die diese Ordner öffnen, dann **Neu einlesen** und **Clip Creator öffnen**. Eine leere Liste sagt Nichts gefunden.

## Dateien und Ordner {#library-files}

Unten in der Ansicht Clips steht, wohin deine eigenen Dateien gehören, mit dem Pfad jedes Ordners: 3D-Modelle (`.glb` oder `.gltf`), Bilder und Videos (zieh sie auf das Fenster oder leg sie in den Ordner) und deine eigenen Shader (`.glsl`, `.frag` oder `.fs`, Änderungen werden beim Speichern übernommen). Die Knöpfe sind:

- **Modellordner öffnen**, **Medien-Ordner öffnen** und **Shader-Ordner öffnen**.
- **Beispiel-Shader erstellen**, das einen kleinen Shader schreibt, den du in jedem Texteditor öffnen kannst.
- **Neu einlesen**, das ohne Neustart nach neuen Modelldateien sucht. Entfernte Dateien bleiben bis zum nächsten Start in der Liste.
- **Clip Creator öffnen**, womit du eigene 3D-Szenen aus Formen, Modellen, Lichtern und Audio-Reaktionen baust.

[Dateien und der Datenordner](#files) zeigt, wo diese Ordner auf deinem Computer liegen.

## Fehlende Dateien und die Medienverwaltung {#library-media}

Ein Clip behält seinen Platz im Projekt, wenn seine Datei weg ist. In der Bibliothek zeigt seine Kachel Datei fehlt, und im Clip-Fenster sagt es ein orangefarbener Hinweis. Die Zelle behält ihre Einstellungen und spielt wieder, sobald eine Datei mit diesem Namen zurück im Medienordner ist. Ein Clip, den das Projekt nennt, der aber nie einen Pfad hatte, steht in der Bibliothek gar nicht.

Die Medienverwaltung findest du unter Zeitleiste, Medienverwaltung.... Sie hat vier Reiter:

| Reiter | Was er tut |
| --- | --- |
| Fehlt | Listet Clips ohne Datei mit ihren Einsatzorten und ordnet ihnen eine Datei oder einen ganzen Ordner voller Dateien zu |
| Duplikate | Findet Dateien, die gleich sind, und lässt dich einen Clip überall verwenden |
| Sammeln | Prüft und kopiert die Medien des Projekts in einen Ordner, zum Beispiel für einen USB-Stick |
| Ordner | Fügt bis zu 8 zusätzliche Ordner hinzu, in denen nach Bildern, Videos und Audiodateien gesucht wird |

Die Reiter, die Grenzen und die Sicherheitsregeln (nichts wird je gelöscht, verschoben oder überschrieben) stehen unter [Medienverwaltung](#video/media-manager). Die beiden Leisten für viele Clips und viele Zellen sind unter [Mehrere Clips auswählen](#library/library-select) und unter [Viele Zellen auswählen und ändern](#clip-grid/cell-selection) beschrieben.

## Pakete und Shows {#library-packs}

Ein Community-Paket bringt Presets, Shader, Node-Effekte, Masken, Venue-Setups oder ein Plugin mit, das jemand für andere gemacht hat, und ein Show-Paket bringt deine ganze Show mit ihren Medien mit. Wie du sie installierst, exportierst und importierst, steht unter [Community-Pakete](#presets/community-packages) und [Show-Pakete](#presets/show-packages).

# Presets und Sitzungen {#presets}

Ein Preset speichert, wie deine Decks aussehen, und die Sitzung ist das, was NyrexVJ dir zwischen zwei Starts aufhebt. Dieses Kapitel behandelt auch die Pakete, die eine Show oder die Arbeit anderer auf deinen Computer bringen: Show-Pakete, Community-Pakete und den Import einer Resolume-Komposition (ResoPort). Am Ende stehen Rückgängig, Kopieren und Einfügen.

## Werks-Looks {#factory-looks}

Der Tab Presets beginnt mit den Werks-Looks. Es gibt 26, und jeder ist ein einzelnes Deck: Neon Club, Hyperdrive, Neon Cathedral, Chrome Meltdown, Shatter Storm, Mandala Machine, Terrain Flight, Tesseract Club, Feedback Galaxy, Milky Red, Crystal Cavern, Crystal Lines, Acid Rainbow, Deep Space, Synthwave Night, Laser Show, Minimal Mono, 3D Showcase, Warp Tunnel, Audio Reactor, Fractal Dream, Cyber Rain, Inferno, 3D Worlds, Crystal Cube und Pop Art. Ein Klick lädt den Look ins aktuelle Deck und stellt das Tempo auf das Tempo des Looks. Ein Rechtsklick bietet In aktuelles Deck laden und In Deck laden, das ändert nur dieses Deck und lässt das Tempo in Ruhe. Rückgängig nimmt einen Look zurück, aber nicht das Tempo.

Die Schaltfläche Decks mit Werks-Looks füllen legt 16 davon in die 16 Decks, von Hyperdrive in Deck 1 bis Cyber Rain in Deck 16, ein schneller Weg, für jede Stimmung etwas bereit zu haben.

> Warnung: Decks mit Werks-Looks füllen ersetzt alle 16 Decks der offenen Komposition und fragt vorher nicht. Sichere deine eigene Arbeit als Preset, bevor du es benutzt.

![Der Tab Presets mit den Werks-Looks](presets.webp)

## Eigene Presets {#own-presets}

Gib unter Aktuellen Look speichern einen Namen ein und drück Speichern. Die Liste Meine Presets zeigt, was du gespeichert hast. Ein Klick lädt ein Preset, und ein Rechtsklick bietet Mit aktuellem Look überschreiben und Löschen. Datei, Als Preset speichern bringt dich nur in diesen Tab. Ein Preset ist eine kleine Datei im Ordner `presets`, du kannst sie also auf einen anderen Computer kopieren. Ein Name darf bis zu 64 Bytes haben. Die Zeichen `\ / : * ? " < >` werden zu einem Unterstrich, und wer unter einem vorhandenen Namen speichert, ersetzt dieses Preset ohne Nachfrage.

Ein Preset enthält jedes benutzte Deck mit Name, Ebenen, Zellen, Clips, Effekten, Farben, Gruppen und Master, die Makros und LFOs, den Crossfader und den Clip-Sound-Mixer, das Tempo, die Schläge pro Takt und die Bildgröße. Es enthält keine Dateien, nicht die Bibliothek, die Zeitleiste, die Cue-Liste oder den Ausgabe-Aufbau. Es kennt einen Clip nur über seinen Namen. Eine Mediendatei, die nicht in deiner Bibliothek ist, hinterlässt in ihrer Zelle einen fehlenden Clip, der wieder spielt, sobald du die Datei verknüpfst, und jeder andere unbekannte Clip lässt die Zelle leer. Die Meldung nach dem Laden sagt, wie viele Dinge nicht geladen werden konnten, und das Protokoll nennt sie. Ein Preset aus einer neueren Version von NyrexVJ wird abgelehnt. Das Laden ersetzt die offene Komposition, und Rückgängig bringt Decks und Ebenen zurück, aber nicht Name, Tempo oder Bildgröße.

## Die Sitzung {#session}

Neben Presets führt NyrexVJ eine Sitzung: den Zustand des Programms, wie du ihn verlassen hast, in `autosave.json`. Beim nächsten Start öffnet es sich genau so, außer du schaltest Letzte Sitzung beim Start wiederherstellen unter Einstellungen, Allgemein aus oder startest mit `--fresh`. Nach einem Absturz wird die alte Sitzung nicht von selbst geladen. Stattdessen öffnet sich das Fenster Arbeit wiederherstellen, siehe [Autosave und Wiederherstellung](#files/data-autosave).

Die Sitzung wird beim Schließen des Programms und alle 30 Sekunden gespeichert, solange sich etwas geändert hat, aber nicht während eines Offline-Renders und nicht in einem zweiten NyrexVJ, das gestartet wurde, während ein anderes lief. Eine rotierende Reihe der letzten zehn Autosaves liegt im Ordner `recovery`, mit einem neuen höchstens alle zwei Minuten. Eine Clip-Creator-Szene, die du nicht gespeichert hast, wird dort ebenfalls aufgehoben.

## Show-Pakete {#show-packages}

Ein Show-Paket ist eine einzelne Datei, in der deine aktuelle Show und alle Dateien stecken, die sie nutzt, damit du sie auf einem USB-Stick zu einem anderen Computer mitnehmen kannst. Sie endet auf `.nyxshow`. Nutze sie, wenn du in einer Location spielst, auf einen neuen Computer umziehst oder ein Freund dieselbe Show öffnen soll. Presets und Sitzungen merken sich Clips nur über ihren Namen, ein Paket bringt die Clips selbst mit.

**Ein Paket erstellen.** Datei, Show-Paket exportieren öffnet das Fenster Show-Paket im Tab Exportieren.

1. Gib der Show einen Namen und, wenn du magst, Hinweise für alle, die das Paket öffnen.
2. Wähle, wohin gespeichert wird. Die Schaltfläche Ort vorschlagen trägt eine Datei im Ordner shows des Datenordners ein. Die Endung `.nyxshow` wird ergänzt, falls sie fehlt.
3. Öffne Presets, die mitgepackt werden und Venue-Setups, die mitgepackt werden und hake an, was mit der Show reisen soll. Cue-Liste mitpacken und Zeitleiste mitpacken nehmen diese beiden Dateien dazu.
4. Drück Prüfen, was hineinkommt. NyrexVJ geht die Show durch, findet jeden Clip und Effekt, den sie nutzt, und listet die Dateien auf: die Art, die Größe, was die Datei braucht und ein Feld für einen Hinweis.
5. Drück Paket erstellen. Ein Fortschrittsbalken zeigt die Arbeit, und Abbrechen stoppt sie, ohne eine halb geschriebene Datei zu hinterlassen.

Dateien, die fehlen, für ein Paket zu groß sind oder einen unbrauchbaren Namen haben, werden aufgelistet und weggelassen, und du siehst, warum. Nichts wird heimlich ersetzt, und eingebaute Clips und Effekte werden nicht eingepackt, weil jedes NyrexVJ sie hat.

**Quelle und Lizenz.** NyrexVJ kann nicht wissen, ob du eine Datei weitergeben darfst. Schreib in die letzte Spalte, woher eine Datei stammt oder welche Lizenz sie hat. Der Hinweis wird im Paket gespeichert und beim Import angezeigt, und das Fenster sagt dir, wie viele Mediendateien keinen haben.

**Was nie in einem Paket steckt.** Plugins kommen nie in ein Paket. Das Paket listet nur ihre Namen, und der andere Computer muss sie selbst installiert haben. So kann das Öffnen eines Pakets nie Code starten, der aus dem Paket kam. Live-Quellen wie Spout, NDI und Kameras werden ebenfalls nur aufgelistet, sie kommen vom anderen Computer.

**Ein Paket öffnen.** Nimm Datei, Show-Paket importieren, tippe den Pfad ein und drück Paket prüfen, oder zieh eine `.nyxshow`-Datei auf das NyrexVJ-Fenster, das sie sofort prüft. Die Prüfung ist ein Probelauf. Sie sagt dir Datei für Datei, was passieren würde: wird hinzugefügt, schon da und gleich, du hast eine andere Datei, nicht im Paket oder der Name kann nicht verwendet werden. Außerdem vergleicht sie den nötigen mit dem freien Platz, und Importieren bleibt aus, wenn er nicht reicht. Geändert wird nichts, bevor du auf Importieren drückst.

Wenn auf deinem Computer schon eine Datei mit gleichem Namen liegt, wählst du, was passiert:

- Meine behalten lässt deine Datei in Ruhe. Das ist die Voreinstellung.
- Beide behalten kopiert die neue Datei unter einem Namen wie `loop (2).mp4` und stellt die Show auf diese Datei um. Ein Shader, der auf einen umbenannten Clip zeigt, bekommt nur eine Warnung.
- Meine ersetzen, vorher sichern kopiert deine Datei in den Ordner `show_backups` und ersetzt sie dann.

Zwei weitere Haken, Auch meine Cue-Liste ersetzen und Auch meine Zeitleiste ersetzen, sind standardmäßig aus. Eine ersetzte Cue-Liste oder Zeitleiste gilt nach dem nächsten Start von NyrexVJ.

Ist der Import fertig, siehst du, wie viele Dateien hinzugefügt, umbenannt, ersetzt und behalten wurden. Show öffnen macht sie zur aktuellen Show, und Ordner mit den gesicherten Dateien öffnen zeigt deine alten Dateien, falls du Ersetzen gewählt hast. Geht unterwegs etwas schief, wird alles wieder so hergestellt, wie es war, und das Fenster sagt es dir.

**Fehlende Clips.** Fehlt ein Clip oder Effekt der Show im Paket und auf deinem Computer, bleibt seine Zelle leer und das Fenster listet ihn auf. NyrexVJ setzt nie einen anderen Clip an seine Stelle. Liegen die Dateien auf einem Laufwerk, das du hast, nimm Fehlende Dateien suchen: Gib einen Ordner an, zum Beispiel das ursprüngliche Medienlaufwerk, und NyrexVJ durchsucht ihn. NyrexVJ sucht höchstens 6 Ordnerebenen tief und in 20.000 Einträgen. Nur Dateien, die genau denen entsprechen, die das Paket kannte, sind angehakt. Eine Datei, die nur den gleichen Namen hat, wird angezeigt, aber nicht angehakt und mit dem Hinweis versehen, dass ihr Inhalt nicht geprüft werden kann, du entscheidest also selbst. Mit Markierte Dateien kopieren holst du sie herein.

**Sicherheit.** Ein Paket besteht nur aus Daten. Jede Datei darin hat eine Prüfsumme, die geprüft wird, bevor etwas an seinen Platz kommt. Dateinamen müssen einfache Namen ohne Ordner sein, und den Ordner bestimmt die Art der Datei, ein Paket kann also nicht außerhalb des Datenordners schreiben. Nur die üblichen Endungen jeder Art werden angenommen, jede Art hat ein Größenlimit (ein Paket enthält höchstens 4.096 Dateien und 16 GiB), und die Dateien liegen ohne Kompression im Paket, ein kleines Paket kann sich also nicht zu etwas Riesigem entpacken. Ein Paket aus einer neueren NyrexVJ-Version, ein abgeschnittenes oder beschädigtes Paket (Das Paket ist abgeschnitten) und ein Paket mit irgendetwas, das nicht zusammenpasst, wird abgelehnt, und auf deinem Computer ändert sich nichts.

![Das Fenster Show-Paket](show-packages.webp)

## Community-Pakete {#community-packages}

Ein Community-Paket ist eine einzelne Datei, die auf `.nyxpack` endet. Jemand hat Presets, Shader, Node-Effekte, Masken, Venue-Setups oder ein Plugin gemacht und in diese Datei gepackt, damit du sie in einem Schritt installieren, später aktualisieren und wieder entfernen kannst. Es ist nicht dasselbe wie ein Show-Paket: Ein Show-Paket bringt deine eigene Show auf einen anderen Computer, ein Community-Paket installierst du von jemand anderem.

**Ein Paket installieren.** Datei, Community-Paket installieren öffnet das Fenster Community-Pakete im Tab Installieren. Du kannst auch eine `.nyxpack`-Datei auf das NyrexVJ-Fenster ziehen.

1. Tipp oder füge den Pfad der Datei ein und drück Paket prüfen.
2. Lies den oberen Teil der Seite: Name und Version, das Bild, das der Autor dazugelegt hat, wer es gemacht hat, die Lizenz, für welche NyrexVJ-Versionen es gemacht wurde und den Fingerabdruck der Datei. Wenn der Autor einen Fingerabdruck veröffentlicht hat, vergleiche ihn. Ein anderer Wert heißt: Die Datei ist nicht die, die der Autor gemacht hat.
3. Öffne Lizenztext, um die Lizenz zu lesen, die der Autor aufgeschrieben hat.
4. Unter Was passieren wird siehst du jede Datei und was damit geschehen würde: wird hinzugefügt, wird aktualisiert, schon installiert und unverändert, du hast diese Datei schon oder eine andere Datei mit demselben Namen. Noch wird nichts geändert.
5. Lies die Hinweise über der Tabelle. Rote Hinweise stoppen die Installation und sagen, was zu tun ist. Gelbe Hinweise brauchen deine Zustimmung oder sind gut zu wissen.
6. Drück Paket installieren. Ein Fortschrittsbalken zeigt die Arbeit, und Abbrechen stoppt sie.

**Was eine Installation stoppen kann.** Ein Paket, das für andere NyrexVJ-Versionen gemacht wurde, ein Paket, das ein anderes Paket braucht, das du nicht installiert hast, ein Paket, das eine neuere Version eines anderen Pakets braucht, als du hast, ein Paket, das ein schon installiertes Paket kaputt machen würde, eine Datei, die einem anderen Paket gehört, ein Ordner, der dort liegt, wo eine Datei hin soll, und ein Plugin, das den Namen eines vorhandenen hat, noch eingeschaltet ist oder nicht passt, weil der Plugin-Ordner voll ist (höchstens 16). Jedes davon wird im Fenster in einfachen Worten erklärt, und installiert wird erst, wenn es gelöst ist.

**Dateien, die sich unterscheiden.** Hast du schon eine Datei mit demselben Namen, aber anderem Inhalt, geht die Installation nicht weiter, bis du dich entscheidest. Meine Dateien behalten, den Rest installieren lässt deine in Ruhe und installiert die Kopie aus dem Paket nicht. Meine Dateien ersetzen, meine werden vorher gesichert verschiebt deine in den Ordner `package_backups` und legt dann die neue an ihren Platz. Eine Datei, die genau gleich ist, bleibt unberührt.

**Ältere Versionen und Updates.** Ist schon eine neuere Version des Pakets installiert, sagt das Fenster es und bittet dich, Die ältere Version trotzdem installieren anzuhaken. Installierst du eine neuere Version, ist das ein Update: Die alten Dateien des Pakets, die die neue Version nicht mehr hat, wandern in die Sicherung, und Dateien, die du selbst geändert hast, bleiben, wo sie sind. Geht mittendrin etwas schief, wird alles so zurückgelegt, wie es war, und das Fenster sagt es.

**Shader.** Ein Shader ist ein kleines Programm, das auf deiner Grafikkarte läuft. Ein fehlerhafter kann das Bild ruckeln oder einfrieren lassen. Das Fenster sagt dir, wie viele Shader-Dateien ein Paket hat. Installiere Shader nur von Autoren, denen du vertraust.

**Plugins.** Ein Paket kann ein Plugin enthalten. Ein Plugin ist ein Programm, das innerhalb von NyrexVJ mit denselben Rechten wie NyrexVJ läuft, deshalb bittet dich das Fenster, Ich vertraue dem Autor und will dieses Plugin installieren anzuhaken, und geht ohne das nicht weiter. Selbst dann wird das Plugin nur kopiert. Es bleibt ausgeschaltet, bis du es selbst in Einstellungen, Plugins einschaltest, wo die üblichen Schutzregeln gelten: das Zeitbudget, die Absturzmarkierung und der abgesicherte Modus. Ein Paket kann ein Plugin nie einschalten, und ein Plugin, das wegen eines Absturzes gestoppt wurde, bleibt gestoppt. Ein Plugin muss ausgeschaltet sein, bevor du es aktualisierst oder entfernst. `--no-plugins` schaltet für einen Start weiterhin alle Plugins aus.

**Sehen und entfernen, was installiert ist.** Der Tab Installiert (Datei, Community-Pakete...) listet die Pakete mit Version, Autor und Lizenz und den Dateien, die zu jedem gehören. Entfernen... verschiebt die Dateien eines Pakets in den Ordner `package_backups`, statt sie zu löschen. Eine Datei, die du nach der Installation geändert hast, bleibt. Ein Paket, das ein anderes Paket braucht, lässt sich nicht entfernen. Sicherungsordner öffnen zeigt, was verschoben wurde.

**Ein Paket erstellen.** Der Tab Erstellen packt einen Ordner. Der Ordner braucht eine `pack.json` mit Kennung, Name, Version und Lizenz und kann die Ordner `presets`, `shaders`, `nodes`, `masks`, `venues` und `plugin`, eine `preview.png` und eine `LICENSE.txt` haben. Die Kennung besteht aus Kleinbuchstaben, Ziffern und `-`, `_` oder `.`, die Version hat bis zu vier Zahlen wie `1.2`. Bei den Abhängigkeiten stehen die Kennungen und die älteste Version anderer Pakete, die das Paket braucht. Trag den Ordner ein und wohin das Paket gespeichert werden soll, hak Datei ersetzen, falls sie existiert an, wenn schon ein Paket mit diesem Namen da ist, und drück Paket erstellen. Probleme im Ordner werden aufgelistet, und geschrieben wird erst, wenn sie behoben sind. Ein Paket enthält höchstens 256 Dateien und 256 MiB. Videos, Modelle und Szenenpakete kommen nicht in ein Community-Paket, nimm dafür ein Show-Paket.

```json
{
  "id": "neon-starter",
  "version": "1.2",
  "name": "Neon Starter Pack",
  "author": "Dein Name",
  "description": "Ein paar Presets und ein Glow-Shader.",
  "license": "MIT",
  "nyrexvj": { "min": "0.40", "max": "" },
  "dependencies": []
}
```

**Sicherheit.** Ein Paket sind nur Daten. Jede Datei hat eine Prüfsumme, die geprüft wird, bevor etwas an seinen Platz kommt. Dateinamen müssen einfache Namen ohne Ordner sein und der Ordner richtet sich nach der Art der Datei, ein Paket kann also nicht außerhalb des Datenordners schreiben. Dateien werden ohne Kompression gespeichert und jede Art hat eine Größengrenze, ein kleines Paket kann sich also nicht zu etwas Riesigem entpacken. Ein Paket, das abgeschnitten, verändert, zu groß, in einem neueren Format oder im falschen Format ist, wird abgelehnt und auf deinem Computer ändert sich nichts. Pakete sind nicht signiert: Der Fingerabdruck zeigt, dass eine Datei die ist, die jemand veröffentlicht hat, nicht, dass ihr Inhalt sicher ist. Einen Online-Katalog gibt es nicht, du bekommst ein Paket von jemandem und installierst es selbst.

![Das Fenster Community-Pakete](community-packages.webp)

## Import aus Resolume (ResoPort) {#resoport}

ResoPort liest eine Komposition, die Resolume gespeichert hat (eine Datei mit der Endung `.avc`), und baut daraus eine NyrexVJ-Komposition. Öffne es mit Datei, Resolume-Komposition importieren (ResoPort)... oder zieh eine `.avc`-Datei auf das NyrexVJ-Fenster. Die Datei und die Medien werden nur gelesen, nie geschrieben.

1. Tippe oder füge den Pfad der `.avc`-Datei ein. Liegen die Medien der Komposition woanders, gib diesen Ordner im zweiten Feld an. Drück Datei prüfen. Noch ändert sich nichts.
2. Lies den Bericht. Er sagt, mit welcher Resolume-Version die Datei gemacht wurde, wie viele Clips importiert werden und was nicht: Medien, die nicht gefunden wurden, Dateien, die NyrexVJ nicht abspielen kann, Generatoren, Clips aus anderen Quellen, Effekte, Ebenen nach der vierten, Decks nach dem sechzehnten, Clips außerhalb der vier Ebenen und acht Spalten und eine Bildgröße, die NyrexVJ nicht hat. Die Liste Konflikte, nicht gesetzte Zellen und Werte, die nur über den Namen übernommen werden nennt jeden Blendmodus, der nur über seinen Namen übernommen wird, jede Zelle, die nicht gesetzt werden kann (bis zu 64 Zeilen, der Rest wird gezählt), ein Tempo außerhalb von 40 bis 240 BPM und Deck-Namen, die auf 40 Bytes gekürzt werden, damit nichts ohne Zeile angenähert wird. Mit Decks zum Importieren kannst du Decks abwählen, Alles in der Datei, was nicht importiert wird listet jeden Effekt mit seinen Werten und jede Art von Element, die nicht gelesen wurde, und Bericht speichern schreibt alles ohne Import in eine Datei.
3. Wähle den Modus. Offene Komposition ersetzen ist die Voreinstellung. Decks zur offenen Komposition hinzufügen legt die gewählten Decks in freie Deck-Plätze und behält Tempo und Bildgröße der offenen Komposition. Gibt es nicht genug freie Decks, wird nichts hinzugefügt. Als neues Preset speichern, offene Komposition behalten lässt die offene Komposition in Ruhe.
4. Drück Importieren. Die gefundenen Medien werden in die Bibliothek kopiert, Dateien mit gleichem Inhalt nur einmal. Ist Die offene Komposition als Preset sichern angehakt (standardmäßig ja, für Ersetzen und Hinzufügen), wird die Komposition, wie sie war, danach als Preset `ResoPort backup <Datum Zeit>` gesichert, und schlägt das fehl, wird das Kopieren rückgängig gemacht und sonst nichts verändert. Dann wird die Komposition gebaut und ein Bericht gespeichert. Abbrechen stoppt das Kopieren und entfernt nur die Dateien, die dieser Import angelegt hat. Die neuesten fünf Sicherungen bleiben erhalten.

**Übernommen wird:** Medien-Clips (Videos und Bilder) an derselben Ebene und Spalte, mit ihren Namen als Beschriftung der Zellen, Deckkraft und Blendmodus jeder Ebene, bis zu zwei Ebenen-Gruppen der ersten vier Ebenen mit Deckkraft und Blendmodus, die Namen der Decks, der Name der Komposition, das Tempo (nur wenn die Datei eins zwischen 40 und 240 BPM hat, was die gelesenen Dateien nicht tun, dann bleibt das Tempo der offenen Komposition) und die Bildgröße (wenn NyrexVJ dieselbe Größe hat). Ein Clip, dessen Datei nicht gefunden wurde, behält einen fehlenden Clip mit seinem Dateinamen, der wieder spielt, wenn du die Datei im Medien-Manager verknüpfst. **Angenähert ist:** Nur Alpha und Add sind aus echten Dateien bekannt. Die anderen vierzehn Blendmodi, die NyrexVJ kennt (Normal, Over, Screen, Multiply, Subtract, Difference, Exclusion, Overlay, Soft Light, Hard Light, Lighten, Darken, Color Dodge und Linear Burn), werden über ihren Namen übernommen und als angenähert markiert, und ein Name, den NyrexVJ nicht kennt, wird zu Normal und genannt. Position X und Skalierung der Transformationen werden nur aufgelistet, außer du hakst Auch Werte übernehmen, die nur angenähert sind (Position, Skalierung, Text-Clips) an (anfangs aus). Auch dann werden sie nur übernommen, wo dieselbe Transformation keine Position Y, Drehung oder keinen Anker setzt, weil nichts in den Dateien zeigt, was diese bedeuten. Dieselbe Option macht aus einem Resolume-Textgenerator (Text Block, Text Animator) einen NyrexVJ-Text-Clip mit demselben Text. Übernommen wird nur der Text: Schrift, Größe, Position, Drehung, Farben und Umriss sind die Standardwerte eines Text-Clips und stehen im Bericht. Der Text-Clip ist eine neue Datei im Text-Ordner deiner Bibliothek und bleibt dort auch nach Rückgängig. **Nicht übernommen wird:** Effekte (auch auf einer Ebenen-Gruppe, und ein FFGL-Plugin-Effekt wird nur genannt, und du kannst ihn selbst über die [FFGL-Plugins](#shaders/ffgl-plugins) wieder hinzufügen), Generatoren außer Text, Clips aus anderen Quellen, Parameter-Hüllkurven, Gruppen ab der dritten, Position Y, Drehung, Anker, der Clip-Transport, Schleife, Geschwindigkeit, Rückwärts, Quantisierung, Trigger, Einpassen und jede andere Resolume-Einstellung, etwa Ausgänge, Slices, MIDI, OSC und DMX. Sie werden im Bericht gezählt, damit du weißt, was fehlt, und nichts wird geraten.

ResoPort sucht jedes Medium neben der `.avc`-Datei, am Pfad, den Resolume aufgezeichnet hat, und im zusätzlichen Ordner. Ein Medium, das nicht gefunden wird, lässt einen fehlenden Clip in seiner Zelle; leg die Medien neben die Datei und prüfe noch einmal. Haben mehrere Dateien denselben Namen, zeigt das Fenster bis zu 16 Kandidaten und du wählst, und nichts wird geraten. Ein Medium außerhalb dieser Ordner wird nicht kopiert, außer du hakst Auch Medien von außerhalb des Kompositionsordners kopieren an. Ein Link mit dem Namen einer Mediendatei wird nicht benutzt, kopiere also die Datei selbst. DXV-Filme werden wie jede andere Datei kopiert und dann von der Einstellung DXV-Videos in HAP umwandeln behandelt, siehe [DXV-Videos](#video/dxv). Das wurde mit keiner echten DXV-Datei aus Resolume ausprobiert. Nach dem Import wandelt die Bibliothek Medien, die einen anderen Codec brauchen, im Hintergrund um. ResoPort wartet darauf nicht, Importiert heißt also, dass ein Clip in der Bibliothek ist, nicht, dass er abspielbereit ist.

> **Der Import ersetzt die offene Komposition**, wie das Laden eines Presets. Ein Rückgängig bringt Clips, Ebenen, Gruppen und Deck-Namen zurück, und beim Ersetzen auch Name, Tempo und Bildgröße. Nach dem Import bietet das Fenster Komposition von vor dem Import wiederherstellen an, das ist ein Schritt, den Rückgängig zurücknimmt, und er bleibt nur bis zum nächsten Import im Speicher. Das Preset `ResoPort backup ...` ist die Kopie auf der Platte, und ein geladenes Preset bekommt den Namen des Presets. Medien, die in die Bibliothek kopiert wurden, bleiben nach einem Rückgängig.

Nach jedem Import und mit Bericht speichern wird ein Bericht gespeichert. Die Berichte sind Dateien namens `<Datum Zeit> <Name>.json` und `.txt` im Ordner `resoport-reports` des Datenordners (Datei, Datenordner öffnen), und die neuesten 20 bleiben erhalten. Sie nennen die Version der Resolume-Datei, wie jede Art von Objekt behandelt wurde (exakt, angenähert oder nicht unterstützt, mit Grund), das Ergebnis für jede Zelle, die Effekte mit ihren Werten und die Arten von Elementen, die nicht gelesen wurden. Sie enthalten auch die Pfade deiner Medien, wie Resolume sie aufgezeichnet hat, und die können deinen Benutzernamen enthalten, lies einen Bericht also, bevor du ihn weitergibst. Nichts darin wird ausgeführt. Was aus einer Resolume-Datei wird, steht in docs/RESOPORT.md, und docs/RESOPORT_MAPPING.md und docs/RESOPORT_EFFECTS.md listen jedes Feld auf.

**Eine Datei auf der Kommandozeile prüfen.** `NyrexVJ --resoport-check "show.avc"` liest die Datei, sucht ihre Medien daneben (gib mit `--resoport-media "Ordner"` jeden weiteren Ordner an), schreibt dieselben zwei Berichtsdateien wie ein Import (nach `--resoport-out "Ordner"`, wenn du einen angibst) und gibt die Zählungen und die Liste der Konflikte aus. Es importiert nichts. Der Exitcode 0 heißt, dass der Bericht geschrieben wurde, 1, dass die Datei nicht gelesen werden konnte. Der Befehl wurde unter Linux ausgeführt, und unter Windows zeigt eine Eingabeaufforderung womöglich nichts, die Berichtsdateien werden aber in jedem Fall geschrieben. docs/RESOPORT_MEASUREMENT.md hat die Schritte und einen Berichtsbogen, um die eigene Show hindurchzuschicken.

**Pack-Dateien, avc2-Dateien und Archive.** ResoPort liest `.avc`-Dateien bis zu 192 MiB und seit 0.121.0 auch ein Archiv mit der Endung `.zip`, `.tar`, `.tar.xz` oder `.txz`, dessen Inhalt zum Namen passt und das genau eine `.avc` enthält. So ein Archiv wird in einen vorübergehenden Ordner im Datenordner entpackt (`resoport-import-staging`), mit denselben Regeln wie beim Auflisten: Ein Pfad, der den Ordner verlässt, ein Link, ein Gerätename, mehr als 20.000 Einträge, mehr als 1 GiB entpackt, eine Datei, die mehr als 200 zu 1 gepackt ist, oder zu wenig freier Platz stoppt das ganze Archiv, und nichts wird entpackt. Die `.avc` darin wird dann wie eine eigene Datei geprüft, und die Medien werden zuerst im ganzen Archiv gesucht. Beim Import werden die Medien wie immer in die Bibliothek kopiert, nichts zeigt also in den vorübergehenden Ordner; der Ordner wird entfernt, wenn du eine andere Datei prüfst oder NyrexVJ schließt, und einer, der von einem Absturz übrig ist, nach einer Stunde. Ein Archiv ohne `.avc` oder mit mehreren wird mit diesem Grund abgelehnt. Eine Datei mit der Endung `.pack` oder `.avc2` wird nie entpackt, auch wenn sie ein Zip ist, weil das Format nicht dokumentiert ist und niemand es an einer echten Datei geprüft hat; ebenso wenig ein Archiv einer anderen Art (7z, rar, gzip allein) oder ein Archiv mit einem anderen Namen. Das ResoPort-Fenster sagt es dir dann, zeigt, welche Art Behälter die ersten Bytes der Datei zeigen und was du tun kannst, und ändert nichts. Um so eine Datei zu nutzen, speichere die Komposition in Resolume als `.avc`-Datei oder entpacke sie mit einem anderen Programm. Inhalt auflisten (es wird nichts importiert) oder `NyrexVJ --resoport-inspect DATEI` gibt die Dateien darin mit ihren Größen aus. Lies die Liste, bevor du sie weitergibst, denn Ordnernamen können einen Kunden oder eine Location verraten.

> Hinweis: ResoPort wurde nach zwei echten Resolume-Dateien (Arena 7.22.4 und eine von einem Skript erzeugte Datei, die 7.29.0 nennt), einigen Beispieldateien von Arena 7.22 und nach Testdateien geschrieben. Es wurde an keiner großen Show-Komposition, an keiner anderen Resolume-Version und unter Windows nicht ausprobiert. Prüfe das Ergebnis, bevor du dich darauf verlässt, und sag den Maintainern, was es falsch gemacht hat.

## Rückgängig und Wiederherstellen {#undo}

Bearbeiten, Rückgängig und Wiederherstellen, oder `Strg+Z` und `Strg+Y` (auch `Strg+Umschalt+Z` stellt wieder her), gehen durch deine Änderungen an Reglern, Clips, Effekten, Gruppen, LFOs, Deck-Einstellungen und Decks. In der Zeitleiste und im Node-Editor wirken dieselben Tasten auf ihren eigenen Verlauf, solange diese Fenster den Fokus haben.

- **Was ein Schritt enthält.** Ein Schritt sind die Änderungen zwischen zwei Pausen von 0,35 Sekunden, oder eine Aktion, die viele Dinge auf einmal ändert: Verschieben oder Kopieren markierter Zellen, Einstellungen für alle markierten Clips, Den markierten Clip überall verwenden, Einen Clip überall ersetzen, Anwenden einer Effektkette, ein Einfügen und eine neue Reihenfolge der Effekte. Ein Strg+Z nimmt so eine Aktion als Ganzes zurück.
- **Nur, was du geändert hast.** Rückgängig stellt die Teile wieder her, die der Schritt geändert hat (eine Ebene, eine Gruppe, den Master, einen LFO, die Deck-Einstellungen, einen Deck-Namen), und zwar nur dort, wo der Teil noch den Wert hat, den der Schritt hinterlassen hat. Ein Teil, der später noch einmal geändert wurde, von dir in einem späteren Schritt oder von jemand anderem in einer gemeinsamen Sitzung, bleibt, wie er ist, und die Meldung nennt, wie viele Teile erhalten blieben. Lässt sich in einem Schritt nichts zurücksetzen, wird der Schritt verworfen, und das nächste Strg+Z geht einen Schritt weiter.
- **Nicht Teil von Rückgängig.** Einen Clip abspielen, eine Spalte starten, eine Ebene leeren, der Crossfader, die Makro-Regler, die Kanäle des Clip-Sound-Mixers und das Tempo sind Performance-Aktionen. Änderungen an Einstellungen, Zuordnungen und gespeicherten Presets sind ebenfalls keine Schritte. Rückgängig und Wiederherstellen starten oder stoppen nie einen Clip und nehmen nie den Clip zurück, der gerade läuft: Die laufende Spalte jeder Ebene bleibt, wie sie ist.
- **Dateien bleiben unberührt.** Ein Schritt verschiebt nur Verweise im Projekt. Rückgängig löscht, verschiebt oder benennt keine Mediendatei um und fügt keinen Eintrag der Bibliothek hinzu oder entfernt ihn. Würde ein Schritt einen Clip zurückbringen, der nicht mehr in der Bibliothek steht, bleibt diese Zelle leer.
- **Wie weit zurück.** Bis zu 64 Schritte und etwa 16 MB Speicher. Der Verlauf wird nicht gespeichert: Beim Schließen des Programms ist er weg, und ein gespeichertes Projekt ändert sich dadurch nicht. Ein Preset, ein Projekt, einen Look, die Werks-Bank oder eine Show zu laden ist ein Schritt, den du zurücknehmen kannst, nicht aber Name, Tempo oder Bildgröße.
- **Nur im Hauptfenster.** Rückgängig, Wiederherstellen, Kopieren und Einfügen wirken, solange die Fenster Deck, Layer, Master und Bibliothek den Fokus haben. Sie sind aus, solange ein Textfeld aktiv ist, solange der Clip Creator, der Node-Editor oder die Zeitleiste den Fokus hat und solange das Programm auf ein neues Tastenkürzel wartet. MIDI, OSC, DMX und die Steuer-Schnittstelle haben kein Ziel für Rückgängig, Wiederherstellen, Kopieren oder Einfügen, deshalb kann ein Controller deine Arbeit nie aus Versehen zurücknehmen.

## Kopieren, einfügen und die Reihenfolge ändern {#clipboard}

- **Zelle.** Rechtsklick auf eine Zelle, Zelle kopieren, oder die Zelle wählen und `Strg+C` drücken. Die Zelle kommt mit Clip, Loop, Tempo, Trigger-Einstellungen und Clip-Transformation in die Zwischenablage. Rechtsklick auf eine andere Zelle, Zelle einfügen, oder die Zelle wählen und `Strg+V` drücken.
- **Ebene.** Rechtsklick auf den Namen einer Ebene im Deck, Ebene kopieren oder Ebene einfügen. Die ganze Ebene wird mit Clips, Einstellungen und Effekten kopiert, und ein Einfügen ersetzt die gewählte Ebene. Die laufende Spalte der Ziel-Ebene bleibt, wenn dort noch ein Clip liegt, und stoppt sonst.
- **Effekt.** Rechtsklick auf die Effektliste eines Slots, Effekt kopieren oder Effekt einfügen. Effekt einfügen ersetzt diesen Slot. `Strg+V` legt einen kopierten Effekt in den ersten leeren Slot der gewählten Ebene und sagt es, wenn alle vier Slots belegt sind.
- **Reihenfolge der Effekte.** Ziehe das Häkchen eines Slots (im flachen Look den kleinen Pfeil links) auf einen anderen Slot, oder nimm Nach oben und Nach unten im Rechtsklick-Menü. Die Effekte davor und danach rücken mit, und Strg+Z stellt sie zurück.
- **Eine Zelle verschieben.** Eine Zelle auf eine andere ziehen kopiert wie bisher nur den Clip. Mit gehaltener `Umschalt`-Taste beim Loslassen wird die Zelle mit ihren Einstellungen verschoben; was in der Zielzelle war, wird ersetzt. Eine Zelle, die gerade läuft, stoppt beim Verschieben.
- **Was in der Zwischenablage liegt.** Reiner Text, der mit `nyrexvj-clipboard` beginnt, du kannst ihn also auch in einen Texteditor einfügen, um ihn anzusehen oder aufzuheben. Er enthält Clip-Namen, keine Dateien. Ein Einfügen in ein anderes Projekt lässt eine Zelle leer, wenn ihr Clip nicht in dieser Bibliothek ist, und sagt, wie viele; eine einzelne Zelle, deren Clip nicht in der Bibliothek ist, wird abgelehnt. Das Einfügen legt nie einen Clip in der Bibliothek an, kopiert nie eine Datei und prüft jeden Wert gegen seinen Bereich. Text, der nicht von NyrexVJ stammt, aus einer neueren Version kommt oder größer als 1 MiB ist, wird mit einer Meldung abgelehnt und ändert nichts.
# Das Master-Fenster {#master}

Das Master-Fenster enthält die Regler, die auf das ganze Bild eines Decks wirken: den Pegel und Blackout, die Größe des Bildes, den Crossfader und die Layer-Gruppen, eine Farbkorrektur, Audio-Reaktionen, Makros und LFOs, die Master-Effekte und eine Transformation.

## Pegel und Blackout {#level-blackout}

Pegel oben ist die Helligkeit des fertigen Bildes von 0 bis 1, ein Master-Fader. Blackout macht das ganze Bild auf einen Schlag schwarz und wieder zurück, auch mit der Taste `B`. Er ist die Notbremse deiner Show und auch per MIDI und OSC erreichbar.

Pegel, Farbkorrektur und Blackout wirken zuletzt, nach den Master-Effekten. Das Programm zeichnet weiter, solange Blackout an ist, Clips und Rückkopplungsspuren laufen also weiter, und das Bild ist wieder da, wo du es verlassen hast, wenn du Blackout ausschaltest.

Dieselben beiden Regler gibt es an weiteren Stellen, und es sind dieselben Werte:

- Der Fader **V** und der Knopf **B** im Block **Komp** der Layer-Leiste, siehe [Der Composition-Block](#clip-grid/composition-strip). Im Menü dieses Blocks heißt der Knopf Alles umgehen.
- Der Abschnitt **Master-Pegel** des Status-Fensters: ein Regler Pegel, der Wert in dB (das Wort -inf bei Pegel 0) und ein Knopf Blackout.
- Die Regler-IDs `master/level` und `master/blackout`, für MIDI, OSC, die Weboberfläche, die Zeitleiste und den Ereignisgraph.

Auch der Fader **M** im Block Komp wird mit dem Master gespeichert. Er multipliziert die Deckkraft jedes Layers und die Lautstärke des ganzen Tons, 1,0 ändert nichts.

![Das Master-Fenster mit Pegel, Blackout, Auflösung und der Farbkorrektur](master-window.webp)

## Auflösung {#resolution}

Die Liste Auflösung legt die Größe des fertigen Bildes fest: 960 x 540, 1280 x 720, 1920 x 1080 (der Standard), 2560 x 1440 oder 3840 x 2160. Eine kleinere Größe schont die Grafikkarte; 3840 x 2160 hat viermal so viele Pixel wie 1920 x 1080 und braucht etwa viermal so viel Grafikspeicher und Füllrate, probiere es also vor einer Show auf deiner Grafikkarte aus. Ein Projekt, das mit 3840 x 2160 gespeichert wurde, öffnet sich in einer älteren Version als 1920 x 1080. Die Ausgabefenster skalieren das Bild auf ihre eigene Größe, die Auflösung hier ist also die Qualität dessen, was gerendert wird.

## Farbkorrektur, Reaktionen und Effekte {#master-sections}

Unter Pegel, Blackout und Auflösung hat das Fenster sieben Bereiche. Klick auf eine Überschrift, um sie zu öffnen oder zu schließen. Audio-Reaktivität und Effekte sind offen, wenn du das Fenster zum ersten Mal siehst.

| Bereich | Anfangs offen | Was drin ist |
| --- | --- | --- |
| Mixer | nein | Der Crossfader zwischen Bus A und Bus B, sein Verlauf und der Monitor |
| Gruppen | nein | Gruppe 1 und Gruppe 2 mit je einem Bus, Deckkraft, Mischmodus, Bypass und vier Effekt-Slots |
| Farbkorrektur | nein | Farbton, Sättigung, Helligkeit und Kontrast für das ganze Bild und Farbkorrektur zurücksetzen |
| Audio-Reaktivität | ja | Zwei Slots, die den Master-Pegel oder die Farbkorrektur mit der Musik bewegen |
| Makros und LFOs | nein | Die acht Makro-Regler und die vier LFOs |
| Effekte | ja | Die vier Master-Effekt-Slots |
| Transformation | nein | Das ganze Bild verschieben, skalieren und drehen |

Pegel, Farbkorrektur, Audio-Reaktivität, Effekte, Transformation und die Gruppen werden mit dem Deck gespeichert, jedes Deck hat also seine eigenen. Die Auflösung, der Crossfader sowie Makros und LFOs sind in jedem Deck dieselben.

Die Bereiche, die mehr Platz brauchen, werden unten einzeln beschrieben.

## Mixer {#master-mixer}

Der Bereich Mixer blendet zwei Gruppen von Layern gegeneinander. Lege Layer im Layer-Fenster auf Bus A oder Bus B, siehe [Busse, Gruppen und der Crossfader](#layers/crossfader-mixer).

- **Crossfader** ist ein Regler von 0 bis 1 und startet bei 0,5. Links ist nur Bus A zu sehen, rechts nur Bus B. Layer auf dem neutralen Bus bleiben unberührt. Die Knöpfe **Zu A** und **Zu B** setzen ihn sofort auf 0 oder auf 1.
- **Verlauf** hat vier Möglichkeiten: Linear, Konstante Leistung, Beide in der Mitte und Harter Schnitt. Linear steht an erster Stelle und ist der Standard.
- **Neutrale Ebenen unter A und B** schiebt die neutralen Layer von über der Mischung unter sie.
- **Monitor** zeigt drei kleine Bilder, A, B und Mischung. Sie werden nur gezeichnet, solange der Haken gesetzt ist. Solange die Mischung nicht gebraucht wird, weil kein Layer auf Bus A oder B liegt, fordert dich der Bereich stattdessen auf, Ebenen zuzuweisen.

Die Position und der Verlauf gehören zur ganzen Komposition und ändern sich nicht, wenn du das Deck wechselst. Ein Deck-Übergang und der Crossfader sind getrennte Dinge.

## Gruppen {#master-groups}

Gruppe 1 und Gruppe 2 sind eingeklappte Überschriften. Jede Gruppe enthält:

- **Bus**: Neutral (der Standard), Bus A oder Bus B. Ein Layer in der Gruppe übernimmt diesen Bus.
- **Deckkraft** von 0 bis 1 (Standard 1) und **Mischen**, dieselben 23 Modi wie bei einem Layer, anfangs Normal.
- **B**, der Bypass-Knopf. Eine umgangene Gruppe wird übersprungen.
- Vier Effekt-Slots, dasselbe Rack wie im Bereich Effekte. Sie wirken auf die Layer der Gruppe gemeinsam.
- Einen Bereich **Transformation**, derselbe wie unten.

Ein Layer tritt im Layer-Fenster einer Gruppe bei. Die Gruppen gehören zum Deck, anders als der Crossfader.

## Reaktionen, Makros und LFOs {#master-react}

**Audio-Reaktivität** hat zwei Slots. Jeder Slot nimmt eine Quelle, ein Ziel und eine Stärke. Die Quellenliste beginnt mit Aus, dann folgen die Bänder der Musik, die LFOs, die Makros, Beat, Takt und die anderen Quellen, die eingeschaltet sind. Die Stärke geht von 0 bis 1 und startet bei 0,5. Beim Master sind die Ziele **Pegel**, Farbton, Helligkeit und Sättigung. Skalierung und Geschwindigkeit werden hier nicht angeboten. Die Quellen und ihre Bedeutung stehen in [Audio und Musik](#audio) und [Makros, LFOs und das Beat-Raster](#modulation).

**Makros und LFOs** hat zwei Teile. Die acht Makros, Makro 1 bis Makro 8, sind Regler von 0 bis 1, und Makros zurücksetzen setzt sie auf 0. Ein Makro tut nichts, bis du es als Quelle eines Reaktions-Slots wählst, beim Master, bei einem Layer oder in einem Effekt. Die vier LFOs haben je eine Form (Sinus, Dreieck, Sägezahn, Rechteck, Zufall oder Weicher Zufall), eine Rate (von 1/4 Schlag bis 32 Schläge, anfangs 4 Schläge), eine Phase von 0 bis 1 und einen kleinen Balken, der den Wert im Moment zeigt. Die Zeile darunter erinnert daran, dass die Quellen Beat und Takt innerhalb eines Schlags bzw. eines Takts von 0 auf 1 steigen. Makros und LFOs sind in jedem Deck dieselben.

## Master-Effekte und Transformation {#master-fx-transform}

Die vier Master-Effekt-Slots wirken auf die fertige Mischung des Decks, nach den Layern und vor Pegel und Farbkorrektur. Es ist dasselbe Rack wie bei den Layer-Effekten, mit denselben Reglern für Deckkraft, Mischen und Tonreaktion je Effekt, siehe [Effekt-Slots](#effects/slots).

Der Bereich Transformation verschiebt, skaliert und dreht das ganze Bild vor den Master-Effekten. Er hat Position X und Y (minus 200 bis 200 Prozent des Bildes), Skalierung (0,05 bis 8, mit Skalierung koppeln, um die Proportionen zu halten), Drehung (minus 360 bis 360 Grad), Anker X und Y (0 bis 1, der Punkt, um den sich das Bild dreht) und Transformation zurücksetzen. Eine Anpassung gibt es hier nicht, die gehört zur Clip-Transformation. Mehr unter [Bilder verschieben, skalieren und drehen](#layers/transform).

> Tipp: Nutze die Master-Effekte für Dinge, die immer an sein sollen, wie einen leichten Bloom oder eine Vignette, und die Layer-Effekte für die Looks, die du während der Show wechselst.

# Audio und Musik {#audio}

## Eine Quelle wählen {#sources}

Wähle die Quelle im Abschnitt Audio-Eingang des Status-Fensters, oder unter Einstellungen, Audio, oder im Menü Audio.

| Quelle | Worauf sie hört |
| --- | --- |
| Systemaudio | Alles, was dein Computer abspielt, zum Beispiel Rekordbox, Serato, Spotify oder ein Browser. Unter Linux ist das Systemaudio (Standardausgabe) und jede Monitor-Quelle von PulseAudio oder PipeWire |
| Eingang | Ein Mikrofon oder ein Line-In. Unter Linux der Standardeingang und jede andere PulseAudio- oder PipeWire-Quelle |
| Demo-Signal | Ein eingebauter Beat, damit du Looks ohne Musik bauen kannst |
| Aus | Nichts. Clips und Effekte folgen stattdessen dem BPM-Takt |

Das Audio-Fenster ist ein Reiter in der Reiterleiste des Browsers. Es zeigt das Live-Spektrum, die Anzeigen für Bass, Mitten, Höhen und Pegel, die Beat-Erkennung und ein erkanntes Tempo. Liefert das gewählte Gerät einige Sekunden lang keinen Ton, sagen das das Status-Fenster und die Statusleiste und schlagen vor, etwas abzuspielen oder eine andere Quelle zu wählen.

![Das Audio-Fenster mit Spektrum und den Anzeigen für Bass, Mitten, Höhen und Pegel](audio-tab.webp)

## Geräte auf jedem System {#devices}

Dieselbe Liste erscheint im Abschnitt Audio-Eingang des Status-Fensters, unter Einstellungen, Audio und im Menü Audio. Ein Eintrag heißt Systemaudio: Name für das, was ein Gerät abspielt, und Eingang: Name für das, was es aufnimmt. Geräte aktualisieren im Menü Audio sucht neu, zum Beispiel nachdem du ein Interface angesteckt hast. Ein Gerät, das du gewählt hast, kommt beim nächsten Start wieder; ist es dann nicht da, schreibt NyrexVJ das ins Log und verbindet es nicht. Das Demo-Signal ist ein eingebauter Beat, der dem Tempo im BPM-Feld folgt. Es macht keinen Ton und wird nicht gemerkt. Starte mit `--audio-demo`, wenn du es jedes Mal haben willst, siehe [Die Befehlszeile](#cli/cli-common).

- **Windows.** Jedes Wiedergabegerät steht als Systemaudio in der Liste und wird mit WASAPI-Loopback aufgenommen, du kannst also hören, was dieses Gerät abspielt, ohne ein Kabel. Jedes Aufnahmegerät steht als Eingang in der Liste.
- **Linux.** NyrexVJ nimmt über PulseAudio oder PipeWire auf. Die Bibliotheken `libpulse-simple.so.0` und `libpulse.so.0` lädt es erst zur Laufzeit, das Programm startet also auch ohne sie. Die Liste beginnt mit Default input und System audio (default output), danach kommen die anderen Quellen des Systems. Eine Quelle, deren Name auf `.monitor` endet, zählt als Systemaudio, jede andere als Eingang. Diese Namen bleiben auch in einer deutschen Oberfläche englisch. Fehlt eine Bibliothek oder läuft kein Sound-Server, lautet die Meldung: "PulseAudio is not available (libpulse-simple.so.0 not found). Install PulseAudio or PipeWire with its PulseAudio server." Die Umgebungsvariable `NYREXVJ_PULSE_LIB` kann die Bibliotheksdatei nennen, die stattdessen benutzt wird.
- **Andere Systeme.** Die Aufnahme von einem Gerät ist nicht gebaut. Wer eines wählt, bekommt gesagt, dass es Audioaufnahme nur unter Windows gibt. Aus und das Demo-Signal gehen weiterhin.

> Hinweis: Unter Linux endet das Audio-Fenster noch immer mit einer Zeile, die sagt, die Aufnahme von Geräten gebe es nur unter Windows. Diese Zeile ist dort veraltet, die Aufnahme läuft über PulseAudio oder PipeWire. Die Wahl von Links oder Rechts auf einem echten PulseAudio- oder Windows-Gerät wurde noch nicht gemessen.

## Analyse-Einstellungen {#analysis}

Verstärkung hebt oder senkt den Pegel, den die Analyse sieht, Glättung macht die Bänder ruhiger, und Beat-Schwelle bestimmt, wie leicht ein Beat gefunden wird. Du findest sie im Audio-Fenster und unter Einstellungen, Audio. Wenn die Anzeigen dauernd oben anschlagen, senk die Verstärkung, und wenn in jedem Geräusch ein Beat gefunden wird, senk die Empfindlichkeit.

Erkanntes Tempo zeigt die Schätzung, und Verwenden übernimmt sie als Tempo. BPM mit Audio synchronisieren hält das Tempo dauerhaft am erkannten Beat. Das klappt am besten mit Musik mit klarer Kick. Für eine gleichmäßige Show mit einem DJ ist es oft besser, das Tempo selbst zu tappen oder einer Clock zu folgen, siehe [Show-Sync und Timecode](#sync).

Auf derselben Seite gibt es einen Abschnitt **Beat-Verfolgung** mit drei weiteren Dingen. Das Feld **Beat-Verfolgung** wählt das Verfahren: **Klassisch** ist der Erkenner, der immer da war, **Verbessert** ergänzt einen Tracker, der das Tempo aus jedem Schlag der letzten zehn Sekunden findet, sodass eine fehlende Kick ihn nicht aus dem Takt bringt. Er zeigt, ob er eingerastet ist, die Tempo-Sicherheit und die Beat-Sicherheit, und solange er eingerastet ist, kommen die Beats auf einem gleichmäßigen Raster, das eine kurze Pause überbrückt und nach anderthalb Sekunden Stille anhält. Klassisch bleibt die Vorgabe, und damit ist nichts anders als in der Version davor.

Bei Verbessert verschiebt **Audio-Latenz** (-250 bis +250 ms) die Beats mit einem positiven Wert früher und mit einem negativen später. Nimm sie, wenn dein Audio-Interface oder ein Loopback hinterherhinkt, und schau auf Bild und Ton, bis beides zusammenpasst. **Trennung Bass und Mitten** und **Trennung Mitten und Höhen** verschieben die Grenzen der drei Bänder, am Anfang 150 Hz und 2000 Hz, für beide Verfahren. **Kanal** wählt Mischung, Links oder Rechts bei Geräten mit zwei Kanälen; das Feld ist beim Demo-Signal und bei Eingängen, die das nicht können, grau, und eine Änderung startet die Aufnahme des Geräts neu.

> Hinweis: Der Tracker wurde mit synthetischen Stücken getestet, noch nicht mit echten DJ-Mixen und nicht unter Windows. Ein Stück ohne gleichmäßigen Beat bekommt eine niedrige Sicherheit, und unter einem Viertel davon kommen die Beats wieder vom klassischen Erkenner.

![Die Seite Audio in den Einstellungen](settings-audio.webp)

## Was die Analyse misst {#how-it-hears}

NyrexVJ zerlegt den Ton in Blöcke von 2048 Samples und sieht sich das Spektrum jedes Blocks an. Das sind die Werte, die dabei herauskommen. Alle liegen zwischen 0 und 1 und sind das, was jede Audio-Zeile und jede Audioquelle im Programm benutzt.

| Wert | Was es ist |
| --- | --- |
| Spektrum | 128 Balken von etwa 30 Hz bis 16 kHz, gezeichnet im Audio-Fenster |
| Bass, Mitten, Höhen | Der lauteste Balken des Spektrums in jedem der drei Bänder, betrachtet bis 10 kHz. Die Bänder treffen sich am Anfang bei 150 Hz und 2000 Hz |
| Pegel | Die Lautstärke der letzten Momente (RMS) nach der Verstärkung. 0 sind etwa minus 60 dB, 1 sind etwa minus 5 dB |
| Kick | Ein Puls, der auf 1 springt, wenn im tiefen Bass (unter 200 Hz) ein Schlag gefunden wird, und von selbst abfällt, nach 0,2 Sekunden auf etwa ein Drittel |
| Tempo | Das erkannte Tempo in BPM mit seiner Sicherheit in Prozent und ein Beat-Signal für die Beat-Clock |

Das Spektrum und die drei Bänder passen sich der Lautstärke der Musik an. Einem lauteren Ton folgen sie binnen eines Bruchteils einer Sekunde, einem leiseren über mehrere Sekunden, und ein sehr leiser Ton wird höchstens etwa 2,2-fach angehoben. Die Bänder füllen also bei einem leisen und bei einem lauten Stück denselben Bereich, und die Verstärkung wirkt auf sie weniger als auf den Pegel, der ihr direkt folgt. Ein Band steigt binnen etwa 12 ms und fällt langsamer zurück: Die Zeitkonstante ist 0,04 Sekunden plus 0,3 Sekunden mal Glättung, beim Startwert 0,5 also 0,19 Sekunden.

Bei Klassisch zählen zwei Kicks, die weniger als etwa eine Viertelsekunde auseinanderliegen, als einer. Bei Verbessert feuert Kick, solange der Tracker eingerastet ist, auf seinem gleichmäßigen Raster und nicht auf einzelne Schläge und behält so durch eine kurze Pause seinen Takt.

Beide Verfahren suchen ein Tempo zwischen etwa 80 und 180 BPM. Langsamere oder schnellere Musik erscheint mit halbem oder doppeltem Tempo. Will die Show das andere, drück /2 oder x2 neben dem BPM-Feld. Klassisch braucht mindestens sieben Kicks und zeigt ein Tempo erst, wenn es sich zu mindestens 50 Prozent sicher ist. Verbessert rastet bei 40 Prozent Sicherheit ein und lässt unter 25 Prozent los. Bei Verbessert übernimmt die Beat-Clock das Tempo des Audios nur, solange die Tempo-Sicherheit über 55 Prozent liegt.

## Alle Audio-Einstellungen auf einen Blick {#audio-reference}

Diese Einstellungen gehören zum Programm und nicht zu einem Projekt, sie bleiben also gleich, wenn du ein anderes Projekt öffnest.

| Einstellung | Auswahl | Am Anfang |
| --- | --- | --- |
| Audioquelle | Aus, Demo-Signal oder ein Gerät | Aus, oder das Gerät der letzten Sitzung |
| Verstärkung | 0,1 bis 8, logarithmischer Regler | 1,00 |
| Glättung | 0 bis 1 | 0,50 |
| Beat-Schwelle | 0 bis 1 | 0,50 |
| BPM mit Audio synchronisieren | an oder aus | aus |
| Beat-Verfolgung | Klassisch, Verbessert | Klassisch |
| Audio-Latenz | minus 250 bis plus 250 ms, nur bei Verbessert | 0 ms |
| Kanal | Mischung, Links, Rechts | Mischung |
| Trennung Bass und Mitten | 60 bis 400 Hz | 150 Hz |
| Trennung Mitten und Höhen | 800 bis 6000 Hz, bleibt mindestens 200 Hz über der anderen Trennung | 2000 Hz |
| Verstärkung eines weiteren Eingangs | 0,1 bis 8, logarithmischer Regler | 1,00 |
| Im Mix | an oder aus, für jeden Eingang | an |
| Steuert die Show | Eingang 1 bis 4 oder Mix aller Eingänge | Eingang 1 |
| Quelle der Aufnahme | Eingang 1 bis 4 oder Mix aller Eingänge | Eingang 1 |
| Verlorene Geräte wieder verbinden | an oder aus | an |

## Mehrere Eingänge und ein Mix {#multi-input}

Bis zu vier Audio-Eingänge können gleichzeitig laufen, zum Beispiel das Mischpult des DJs, ein Mikrofon und das Systemaudio. Eingang 1 ist der, den du schon benutzt, und behält seine Einstellungen. Öffne **Weitere Eingänge und Mix** im Audio-Fenster oder unter Einstellungen, Audio, wähle ein Gerät für Eingang 2, 3 oder 4 und stell seine **Verstärkung** ein. Mit Aus schaltest du einen Eingang ab. Die Auswahl bleibt für den nächsten Start erhalten.

Zwei Felder sagen, was jeder Eingang tut:

- **Steuert die Show** ist der Eingang, oder der Mix aller Eingänge, dem die Zeilen Bass, Mitten, Höhen, Pegel und Kick folgen. Auch Tempo und Beats der Show kommen von ihm (Erkanntes Tempo und BPM mit Audio synchronisieren).
- **Quelle der Aufnahme** ist der Eingang, der in eine Aufnahme geht. Sie lässt sich nicht ändern, solange eine Aufnahme läuft.

Jeder Eingang hat außerdem fünf eigene Quellen, **Audio 1 Bass** bis **Audio 4 Kick** (Bass, Mitten, Höhen, Pegel und Kick für jeden der vier Eingänge). Sie stehen in jeder Quellenliste nach Personenanzahl und folgen immer ihrem eigenen Eingang, egal was bei Steuert die Show steht. So kann ein Mikrofon einen Effekt bewegen, während die Musik einen anderen bewegt. Ein Eingang, der aus oder verloren ist, liefert 0. Ein Offline-Render nutzt sie nie, weil er kein Live-Gerät abhört.

**Im Mix** bestimmt, ob ein Eingang in den Mix geht. Der Mix legt die Eingänge bei 48 kHz zusammen. Zwei Geräte laufen nie auf genau demselben Takt, deshalb beschleunigt oder verlangsamt das Programm eines davon um bis zu 2 Prozent, damit ein kleiner Puffer von etwa 60 Millisekunden gefüllt bleibt, und rechnet mit einem einfachen Verfahren um. Für die Analyse ist das gut. Für den besten Klang in einer Aufnahme wähle einen Eingang als Quelle der Aufnahme: Er wird mit der Abtastrate des Geräts geschrieben, während eine Aufnahme des Mixes mit 48 kHz geschrieben wird.

Ist **Verlorene Geräte wieder verbinden** an (Standard), sucht das Programm ein verlorenes oder nicht angeschlossenes Gerät, während die Show weiterläuft, und verbindet es, sobald es da ist, nach 1, 2, 4 und 8 Sekunden und danach alle 15 Sekunden. Das Bild wartet nie darauf. Eine halbe Sekunde nach dem Verlust eines Eingangs gehen seine Bänder auf 0, und war es der Eingang, der die Show steuert, folgt die Show dem BPM-Takt, bis das Gerät zurück ist. Ein Gerät, das du in der letzten Sitzung gewählt hast und das jetzt nicht angeschlossen ist, bleibt gewählt und verbindet sich, sobald es auftaucht.

> Hinweis: Mehrere Eingänge wurden mit simulierten Geräten und dem Demo-Signal getestet, noch nicht mit mehreren echten Geräten, einem echten USB-Interface, das abgezogen wird, oder unter Windows.

## Woher das Tempo kommt {#beat-sources}

Die Audio-Analyse ist eine von mehreren Möglichkeiten, an ein Tempo zu kommen. Alles, was dem Beat folgt, liest eine Beat-Clock, und Einstellungen, Sync bestimmt, welche Quelle sie speist, siehe [Eine Beat-Clock](#sync/sync-clock). Hast du ein DJ-Programm oder einen Controller in der Kette, ist oft eine der anderen Quellen ruhiger als die Analyse.

| Quelle | Was sie liefert | Erklärt in |
| --- | --- | --- |
| Tap-Tempo | Das Tempo und den Beat aus deiner Hand | [Tap, Neu sync und die Tempo-Grenzen](#modulation/tempo-details) |
| Audio-Analyse | Das erkannte Tempo und bei Verbessert ein gleichmäßiges Beat-Raster | Dieses Kapitel |
| MIDI-Clock | Tempo, Start, Stopp und Song-Position von einem DJ-Programm, einer Drum-Machine oder einer DAW | [MIDI-Clock](#sync/midi-clock) |
| Timecode | Eine Position aus LTC oder MTC | [Timecode](#sync/timecode) |
| Pro DJ Link | Die Beats von DJ-Playern in deinem Netzwerk, nur zuhören | [Pro DJ Link](#sync/prodjlink) |
| Mixxx | Tempo und Beat eines Mixxx-Decks, über ein kleines Skript und einen virtuellen MIDI-Port | [Mixxx](#sync/mixxx) |
| Ableton Link | Tempo und die Position im Takt jedes Link-Programms im Netzwerk. Der offizielle Download enthält kein Link | [Ableton Link](#sync/ableton-link) und [Die Link-Brücke](#sync/link-bridge) |
| Sync-Plugin | Was ein Plugin der Kategorie sync.provider meldet | [Plugin-Sync](#sync/plugin-sync) |
| StageLinq | Nichts. NyrexVJ listet Denon-DJ-Geräte nur auf und liest ihren Beat nicht | [StageLinq](#sync/stagelinq) |
| Ein anderes NyrexVJ | Beat, Tempo und Show-Zustand eines Master-PCs | [Netzwerk-Sync](#sync/sync-network) |

Der Knopf Verwenden neben Erkanntes Tempo übernimmt das Tempo einmal, und BPM mit Audio synchronisieren übernimmt es dauernd. Beide halten es im selben Bereich, 40 bis 240 BPM.

## Ton von Clips {#clip-audio}

Videoclips und Audiodateien können ihren eigenen Ton über deine Soundkarte abspielen. Das ist etwas anderes als der Audio-Eingang. Es ist ein Ausgang, er ist standardmäßig aus, und die Analyse hört ihn nie. Er hat einen Mixer für die vier Layer, zwei Gruppen und den Master, mit Pegel, Mute, Solo, einem Equalizer mit drei Bändern, einem Filter und, bei den Gruppen und dem Master, einem Kompressor, einer Verzögerung und einem Hall. Öffne ihn mit Zeitleiste, Clip-Ton.... Alles dazu steht in [Clip-Ton](#video/clip-sound), und die technischen Einzelheiten stehen in docs/CLIP_AUDIO.md.

Damit die Visuals auf den Ton eines Clips reagieren, wähle Systemaudio desselben Ausgangs als Eingang. Das Fenster Clip-Ton warnt, wenn ein Audio-Eingang auf den Ausgang hört, auf dem der Clip-Ton läuft, denn ein Regler, der einen Tonpegel aus einem Audioband bewegt, könnte dann rückkoppeln.

## Visuals reagieren lassen {#making-react}

Die Reaktivität stellst du an drei Stellen ein:

- Das Layer-Fenster hat zwei Slots, die Deckkraft, Skalierung, Geschwindigkeit, Farbton, Helligkeit oder Sättigung mit einem Band bewegen.
- Das Master-Fenster hat dieselben Slots für das fertige Bild.
- Jeder Effekt-Slot hat ein Band und einen Modus, siehe [Effekte](#effects/effect-react).

Bass, Mitten, Höhen und Pegel sind die Stärke dieser Teile des Spektrums von 0 bis 1, Kick ist ein kurzer Puls auf den Bass-Beats. Nimm Bass für langsames Atmen, Kick für Schläge, Höhen für Funkeln.

Manche Clips zeichnen den echten Ton: Bars, Equalizer, Spectrum Circle, Oscilloscope, Spectrum Warp und der Effekt Oscilloscope zeigen das echte Spektrum oder die echte Wellenform. Ohne Audioquelle laufen sie auf einem virtuellen Beat, der dem BPM folgt.

> Warnung: Die Aufnahme von Systemaudio hört alles, was dein Computer abspielt, auch Benachrichtigungen. Schließ Chat-Programme und schalte Systemklänge stumm, bevor eine Show beginnt.

## Wenn etwas nicht geht {#audio-problems}

- **Die Anzeigen bewegen sich nicht.** Nach etwa drei Sekunden Stille auf einem Gerät sagt der Abschnitt Audio-Eingang des Status-Fensters: "Auf diesem Gerät kommt kein Ton an. Spiele etwas über diesen Ausgang ab oder wähle eine andere Quelle." und die Statusleiste zeigt in Orange Audio: Kein Signal. Bei Systemaudio spiel etwas genau über diesen Ausgang ab, nicht über einen anderen. Bei einem Eingang prüf den Pegel des Eingangs im System und ob er stummgeschaltet ist. Wähl dann Demo-Signal: Bewegen sich die Anzeigen dort, ist das Programm in Ordnung und das Gerät die Ursache.
- **Das Gerät ist weg.** Der Abschnitt Audio-Eingang des Status-Fensters sagt "Das Audiogerät ist nicht mehr verfügbar." für Eingang 1 und "Warte auf das Gerät. Es verbindet sich von selbst wieder." für die anderen. Ist Verlorene Geräte wieder verbinden an, versucht NyrexVJ es erneut, siehe [Mehrere Eingänge und ein Mix](#audio/multi-input).
- **Beim Tempo steht Warte auf den Beat....** Klassisch braucht mindestens sieben Kicks, bevor es ein Tempo nennt, und nur, wenn es sich zur Hälfte sicher ist. Musik ohne klare Kick im tiefen Bass oder nur mit einem weichen Pad bekommt vielleicht nie eines. Probier Verbessert, heb die Beat-Schwelle an oder tappe das Tempo.
- **Das Tempo ist halb oder doppelt.** Die Analyse sucht zwischen etwa 80 und 180 BPM. Drück /2 oder x2 neben dem BPM-Feld.
- **In jedem Geräusch wird ein Beat gefunden.** Senk die Beat-Schwelle.
- **Der Beat kommt zu früh oder zu spät.** Ändere bei Verbessert die Audio-Latenz. Um die ganze Beat-Clock zu verschieben, egal woher sie kommt, nimm Latenz unter Einstellungen, Sync.
- **Die Wahl von Links oder Rechts ändert nichts.** Das Feld ist beim Demo-Signal und bei Eingängen, die Kanäle nicht trennen können, grau. Nach einer Änderung startet die Aufnahme des Geräts neu.
- **Alles reagiert auf einen Benachrichtigungston.** Systemaudio hört alles. Wähl stattdessen einen Eingang oder schalte die Systemklänge stumm.

> Tipp: Wenn ein Look nicht reagiert, prüf zuerst eine Quelle im Slot, dann die Menge, dann das Audio, siehe [Was ein Slot tut](#modulation/slots). Ein Slot mit der Menge 0 oder der Quelle Aus tut nichts.

# Makros, LFOs und das Beat-Raster {#modulation}

## Quellen außer der Musik {#more-sources}

Jede Stelle, die Bass, Mitten, Höhen, Pegel oder Kick folgen kann, also die zwei Slots eines Layers, der Master und jeder Effekt-Slot, kann drei weiteren Arten von Quellen folgen.

| Quelle | Wert |
| --- | --- |
| Makro 1 bis 8 | Die Stellung eines Reglers, den du von Hand drehst |
| LFO 1 bis 4 | Ein Oszillator, der am Tempo hängt |
| Beat | Eine Rampe von 0 bis 1 über einen Beat |
| Takt | Eine Rampe von 0 bis 1 über einen Takt |

## Alle Quellen in den Listen {#all-sources}

Eine Quelle ist ein Wert von 0 bis 1, dem ein Slot, ein Dashboard-Regler oder ein Effekt folgen kann. Die Auswahlfelder listen die Quellen in Gruppen mit einer Linie dazwischen. Manche Gruppen erscheinen nur, wenn sie einen Wert liefern können. Ein Slot, der schon eine versteckte Quelle benutzt, behält sie.

| Gruppe | Quellen | Was sie liefern | Sichtbar |
| --- | --- | --- | --- |
| Musik | Bass, Mitten, Höhen, Pegel, Kick | Die Analyse des Eingangs, der die Show steuert, siehe [Was die Analyse misst](#audio/how-it-hears). Ist kein Audio an, springt ein virtueller Beat ein, der dem BPM folgt | Immer |
| Audio-Eingänge | Audio 1 Bass bis Audio 4 Kick | Dieselben fünf Werte für jeden der vier Eingänge, siehe [Mehrere Eingänge und ein Mix](#audio/multi-input) | Bei einem Eingang, der eingeschaltet ist |
| Bewegung | LFO 1 bis 4, Makro 1 bis 8 | Die LFOs und die Makros weiter unten | Immer |
| Beat | Beat, Takt | Eine Rampe von 0 bis 1 über einen Beat und über einen Takt. Der Takt ist so lang wie Schläge pro Takt im Trigger-Fenster | Immer |
| Timecode | TC-Sekunde, TC-Minute | Eine Rampe von 0 bis 1 über jede Sekunde und über jede Minute des Timecodes. 0, solange kein Timecode läuft | Immer |
| Plugins | Plugin 1 bis 8 | Eine Zahl von 0 bis 1, die ein Plugin liefert, siehe [Plugins](#plugins) | Bei einem Slot, dem unter Einstellungen, Plugins eine Quelle zugeordnet ist |
| Personen | Person anwesend, Person X, Person Y, Personengröße, Personenbewegung, Personenanzahl | Die sechs Zahlen der Personenerkennung, siehe [Personen im Kamerabild finden](#live-sources/person-detection) | Solange die Personenerkennung an ist |
| Mixxx | Mixxx-Crossfader, Mixxx spielt, Mixxx-Cue | Werte eines Mixxx-Decks, siehe [Mixxx](#sync/mixxx) | Solange Mixxx folgen an ist |

## Was ein Slot tut {#slots}

Jeder Layer hat in seinem Fenster zwei Slots für die Audio-Reaktivität, und das Master-Fenster hat zwei für das fertige Bild. Ein Slot hat eine Quelle, ein Ziel und einen Mengen-Regler von 0 bis 1. Die Quelle wird mit der Menge multipliziert, und das Ergebnis wird zum Wert des Reglers addiert, den du von Hand einstellst. Der Regler ist die Basis. Ein Slot schiebt den Wert nur nach oben, nie nach unten. Steht die Quelle auf Aus oder die Menge auf 0, tut der Slot nichts.

| Ziel | Was addiert wird | Das Ergebnis bleibt zwischen |
| --- | --- | --- |
| Deckkraft (am Master Pegel genannt) | der Wert | 0 und 1 |
| Skalierung | das 1,5-Fache des Werts | 0,25 und 4 |
| Geschwindigkeit | das 3-Fache des Werts | 0,1 und 6 |
| Farbton | das 0,5-Fache des Werts | minus 0,5 und plus 0,5 |
| Helligkeit | das 0,4-Fache des Werts | minus 0,5 und plus 0,5 |
| Sättigung | der Wert | 0 und 2 |

Der Master hat weder Skalierung noch Geschwindigkeit. Ein Beispiel: Der Deckkraft-Regler eines Layers steht auf 0,6, der Slot sagt Kick, Deckkraft und eine Menge von 0,4. Bei jedem Kick springt die Deckkraft auf 1,0 (0,6 plus 0,4) und fällt auf 0,6 zurück. Effekte haben ein eigenes Band und einen eigenen Modus, siehe [Effekte](#effects/effect-react).

## Makros {#macros}

Das Master-Fenster hat einen Bereich Makros und LFOs mit acht Makro-Reglern. Ein Makro kann viele Werte auf einmal steuern: Wähl Makro 1 an mehreren Stellen als Quelle, dann bewegt ein Regler sie alle. Jedes Makro lässt sich unter Einstellungen, Steuerung einem MIDI-Controller zuordnen oder per OSC unter `/nyrex/macro/1` bis `/nyrex/macro/8` setzen. Makros zurücksetzen stellt alle Regler zurück.

## Dashboard: Regler mit Kurven {#dashboard}

Das Dashboard macht aus den acht Makros benannte Regler. Ein Regler bewegt bis zu 16 Steuerungen auf einmal, jede mit eigenem Bereich, eigener Richtung und eigenem Verlauf. Öffne es mit Zeitleiste, Dashboard.... Die Regler sind dieselben acht Makros wie im Master-Fenster, also gehen Makro 1 bis 8 als Quelle und `/nyrex/macro/1` bis `/nyrex/macro/8` per OSC wie vorher.

**Ein Regler.** Jeder Regler hat einen Namen (bis zu 24 Zeichen), einen Schieber Wert, einen Bereich, eine Quelle und die Steuerungen, die er bewegt. Der Wert des Reglers ist das Makro. MIDI, OSC, die Show-Zeitleiste und deine Hand bewegen ihn über die Steuerung `macro/1` bis `macro/8`.

**Quelle.** Hand, MIDI, OSC oder Zeitleiste heißt: Der Regler bleibt dort, wo du oder ein Controller ihn hinstellt. Du kannst auch ein Band der Musik oder einen LFO wählen, dann folgt der Regler diesem. Eingang von und Eingang bis legen den Teil des Reglers fest, der zählt: Unter dem ersten Wert bleiben die Steuerungen am Anfang, über dem zweiten am Ende. Die beiden Werte halten mindestens 0,01 Abstand.

**Bereich.** Projekt wirkt immer auf jede Steuerung. Deck wirkt auf jede Steuerung, aber nur solange dieses Deck gezeigt wird. Ebene bewegt nur die Steuerungen dieser Ebene und Master nur den Master und den Mixer. Eine Steuerung außerhalb des Bereichs wird abgelehnt und als Außerhalb des Bereichs angezeigt.

**Die Steuerungen eines Reglers.** Steuerung hinzufügen... öffnet eine Liste mit Suchfeld. Jede Steuerung hat Ausgang von und Ausgang bis (der Bereich, durch den sie bewegt wird), Invertieren und einen Verlauf. Der Verlauf beginnt als gerade Linie. Zieh einen Punkt, um ihn zu biegen, klick doppelt, um einen Punkt hinzuzufügen, klick mit rechts auf einen Punkt, um ihn zu entfernen, und wähl, wie er zum nächsten Punkt läuft (Halten, Linear oder Weich). Der erste und der letzte Punkt bleiben an den Enden, ein Verlauf hat höchstens 8 Punkte, und ein Stern neben Verlauf heißt: Er ist keine gerade Linie. Das Ergebnis ist der Wert des Reglers, durch den Verlauf geschickt, bei Invertieren umgedreht und in Ausgang von und Ausgang bis abgebildet. Schalter gehen über der Hälfte an.

**Wer gewinnt.** Was du von Hand bewegst, gewinnt vor allem. Eine Steuerung, die du von Hand bewegst, wird als Von Hand bewegt angezeigt und bleibt bei dir, bis du Zurückgeben (oder Alle zurückgeben) drückst. Danach kommt die Show-Zeitleiste, eine Steuerung, die eine Spur hält, wird als Die Zeitleiste bewegt sie angezeigt. Die Regler kommen zuletzt. Ein Wechsel des Decks oder eine Änderung am Regler gibt alle Steuerungen zurück.

**Was ein Regler ablehnt.** Ein Regler kann sich nicht selbst, kein anderes Makro und keinen Regler bewegen, der ihn zurückbewegt, denn das wäre eine Schleife (Würde eine Schleife bilden). Zwei Regler können nicht dieselbe Steuerung bewegen (Ein anderer Regler bewegt sie), dieselbe Steuerung lässt sich nicht zweimal hinzufügen, und Trigger und das Tempo kann ein Regler nicht bewegen. Eine Steuerung eines Decks, das nicht gezeigt wird, wartet (Wartet auf ihr Deck). Ein PC, der über den Netzwerk-Sync einem anderen PC folgt, bewegt keine Steuerungen mit Reglern.

**Speichern.** Die Regler werden zusammen mit den Makros in Presets und im Projekt gespeichert und gelten für alle Decks. Ein Preset aus einer früheren Version hat keine Regler und lädt wie vorher. Die Regler gehören nicht zum Rückgängig-Verlauf und werden in einer Zusammenarbeit nicht geteilt, nur die LFOs.

## Steuerziele {#control-targets}

Ein Steuerziel ist etwas, das von außen bewegt werden kann: ein Regler, ein Schalter oder ein Trigger. Jedes hat einen Namen aus Teilen mit Schrägstrichen, etwa `master/level` oder `layer/2/opacity`. MIDI, OSC, die Webseite, die Show-Zeitleiste, die Cue-Liste, die Ereignis-Automatik, die DJ-Show-Automation und das Dashboard bewegen alle dieselben Steuerziele, eine Steuerung mit Steuerziel funktioniert also in allen. Die OSC-Adresse eines Steuerziels ist sein Name mit `/nyrex/` davor, zum Beispiel `/nyrex/layer/2/opacity`, und Einstellungen, Steuerung listet sie alle auf, siehe [Steuerung](#control).

Es gibt drei Arten. Ein **Regler** nimmt einen Wert von 0 bis 1. Ein **Schalter** ist ab der Hälfte an. Ein **Trigger** löst einmal aus und hat keinen Wert.

| Familie | Namen | Art |
| --- | --- | --- |
| Master | `master/level`, `master/mix`, `master/bpm`, `master/hue`, `master/saturation`, `master/brightness`, `master/contrast` | Regler |
| Master-Schalter | `master/blackout`, `master/feedback-freeze` | Schalter |
| Master-Trigger | `master/tap`, `master/resync`, `master/stop`, `master/feedback-reset` | Trigger |
| Makros | `macro/1` bis `macro/8` | Regler |
| Decks und Spalten | `deck/1` bis `deck/16`, `deck/next`, `deck/previous`, `column/1` bis `column/8` | Trigger |
| Layer-Regler | `layer/1/opacity` bis `layer/4/opacity`, und dasselbe für `speed`, `scale`, `mix`, `transition-time`, `hue`, `saturation`, `brightness`, `contrast`, `camera-orbit`, `camera-tilt`, `camera-fov`, `world-x`, `world-y`, `world-z` und `world-yaw` | Regler |
| Layer-Schalter | `layer/L/bypass`, `solo`, `bus-a`, `bus-b`, `autopilot-next`, `autopilot-previous`, `autopilot-random` | Schalter |
| Layer-Trigger | `layer/L/clear`, `layer/L/previous`, `layer/L/next`, `layer/L/clip/1` bis `layer/L/clip/8` | Trigger |
| Effekte | `layer/L/fx/S/enable` (Schalter), `layer/L/fx/S/opacity` und `layer/L/fx/S/param/P` (Regler), dasselbe unter `master/fx/S/` | Schalter und Regler |
| Mixer | `mixer/crossfader` (Regler), `mixer/to-a` und `mixer/to-b` (Trigger) | Regler und Trigger |
| Clip-Ton | `sound/layer/1` bis `4`, `sound/group/1` und `2` und `sound/master`, jeweils mit `level`, `mute` und (nicht am Master) `solo`, dazu die Effekt-Einstellungen, siehe [Clip-Ton](#video/clip-sound) | Regler und Schalter |

L ist der Layer von 1 bis 4, S der Effekt-Slot von 1 bis 4 und P der Parameter von 1 bis 4. Ein Regler des Dashboards und eine Spur der Show-Zeitleiste können keinen Trigger bewegen, und keine Spur und keine Regel kann `master/bpm` bewegen.

## LFOs {#lfos}

Ein LFO ist eine sich wiederholende Bewegung. NyrexVJ hat vier, mit den Formen Sinus, Dreieck, Sägezahn, Rechteck, Zufall und Weicher Zufall. Der Zyklus reicht von einem Viertel Beat bis 32 Beats, und die Phase legt fest, wo im Zyklus der LFO startet. Weil ein LFO Beats zählt, bewegen Tap, Neu sync, Pause und das Tempo ihn mit, und ein Sweep läuft nie vom Beat weg.

## LFO-Formen und -Raten {#lfo-details}

Die LFOs stehen im Master-Fenster unter Makros und LFOs, was am Anfang zugeklappt ist. Jeder der vier hat eine Form, eine Rate, einen Schieber Phase und einen Balken, der seinen Wert gerade jetzt zeigt. Der Wert läuft immer von 0 bis 1.

| Form | Ein Zyklus |
| --- | --- |
| Sinus | Weich, von 0 hoch auf 1 und zurück auf 0. Er beginnt bei 0 |
| Dreieck | Gerade hoch auf 1 und gerade wieder herunter |
| Sägezahn | Gerade hoch von 0 auf 1, dann sofort zurück auf 0 |
| Rechteck | 1 in der ersten Hälfte des Zyklus, dann 0 |
| Zufall | Ein neuer Zufallswert am Anfang jedes Zyklus, gehalten bis zum nächsten |
| Weicher Zufall | Gleitet über den Zyklus von einem Zufallswert zum nächsten |

Die Rate ist die Länge eines Zyklus in Beats: 1/4, 1/2, 1, 2, 4 (der Startwert), 8, 16 oder 32 Schläge. Phase von 0 bis 1 verschiebt den Start im Zyklus, 0,25 beginnt also ein Viertel weit drin. Jeder LFO hat seine eigene Zufallsfolge, LFO 1 und LFO 2 kopieren sich also nie. Die Zufallswerte sind durch die Zyklusnummer festgelegt und nicht dem Zufall überlassen, nach Neu sync beginnt die Folge also wieder mit ihrem ersten Wert. Die LFOs mit Form, Rate und Phase werden in einer Zusammenarbeit geteilt.

## Tempo und Beat-Clock {#tempo}

In der Transportleiste findest du das BPM-Feld mit den Knöpfen Minus, Plus, /2 und x2, dann Tap und Neu sync, dann Abspielen, Pause und Stopp. Tap setzt das Tempo aus deinen Taps, auch mit der `Leertaste`. Neu sync startet die Beat-Zählung wieder bei 1, das hilft, wenn das Bild um einen Beat daneben liegt. Abspielen lässt die Clock wieder laufen, Pause friert die Tempo-Clock und alle Clip-Bewegung ein, und Stopp hält an und beginnt die Beat-Zählung wieder bei 1. Das Tempo kann auch vom Audio, von MIDI-Clock, von Timecode, von Pro DJ Link oder von Ableton Link kommen, siehe [Show-Sync und Timecode](#sync).

## Tap, Neu sync und die Tempo-Grenzen {#tempo-details}

Das Tempo liegt immer zwischen 40 und 240 BPM. Das gilt für das BPM-Feld, für die Knöpfe Minus und Plus (ein BPM pro Klick), für /2 und x2 (sie bleiben an den Grenzen stehen) und für jede Sync-Quelle. Meldet eine Quelle ein Tempo außerhalb dieses Bereichs, wird ihrem Tempo nicht gefolgt.

Tap benutzt deine letzten Taps, höchstens fünf, und nimmt den mittleren Abstand zwischen ihnen. Zwei Taps geben ein erstes Tempo, mehr Taps machen es ruhiger. Eine Pause von mehr als 2 Sekunden beginnt eine neue Reihe. Jeder Tap setzt außerdem die Beat-Zählung auf den nächsten ganzen Beat. Neu sync setzt die Zählung auf den ersten Schlag eines Takts zurück. Neben den Knöpfen zeigt die Leiste zum Beispiel Beat 3/4 (der Schlag im Takt und die Schläge pro Takt), einen Balken pro Schlag des Takts, der sich füllt, während der Beat vergeht, und Phase, die Position im Beat von 0 bis 1. In einem schmalen Fenster verschwinden Teile der Leiste: /2 und x2, Neu sync, der Beat-Zähler und die Felder Übergang erscheinen nur, wenn Platz ist.

## Das Beat-Raster {#beat-grid}

Das Beat-Raster steht im Trigger-Fenster unter Beat-Raster.

- Schläge pro Takt, von 2 bis 8, legt fest, wie lang ein Takt ist.
- Verschieben mit den Knöpfen für früher und später bewegt das Raster um eine Sechzehntel-Note eines Beats. Nutze sie, wenn dein Beat leicht neben der Musik liegt.
- Auf Schlag einrasten richtet das Raster am nächsten Beat aus, ohne die Zählung zu ändern.
- Takt beginnt hier macht den nächsten Beat zum ersten Beat eines Takts.

> Tipp: Wenn die Visuals an der falschen Stelle des Takts treffen, drück Takt beginnt hier genau auf der Eins deiner Musik.

## Mehr im Trigger-Fenster {#trigger-more}

Schläge pro Takt gehört zum Projekt und wird in einer Zusammenarbeit geteilt. Quantisierung unter Clip-Start hält einen Clip, eine Spalte oder ein Deck bis zum nächsten Beat, Takt, zu 2 Takten oder zu 4 Takten zurück, und Aus startet sofort, siehe [Auf den Takt starten](#clip-grid/quantize). Solange eine Audioquelle an ist, zeigt ein Bereich Tempo die Option BPM mit Audio synchronisieren und das erkannte Tempo. Woher das Tempo kommen kann, steht in [Woher das Tempo kommt](#audio/beat-sources).

## Regeln, die auf Ereignisse reagieren {#event-rules}

Eine Quelle folgt die ganze Zeit einem Wert. Eine Regel wartet erst auf ein Ereignis und bewegt dann eine Steuerung. Die Ereignis-Automatik (Zeitleiste, Ereignis-Automatik...) beobachtet Ereignisse wie jeden Beat, jeden Takt, einen Regler, der sich ändert, einen Beat aus dem Audio oder einen verlorenen Timecode und bewegt dann eine Steuerung, nach einer Verzögerung, einer Bedingung, einem Gate oder einem Zähler. Sie bewegt dieselben Steuerziele wie das Dashboard und die Show-Zeitleiste, siehe [Steuerziele](#modulation/control-targets). Die Regeln sind aus, bis du den Modus auf Probelauf oder Live stellst. Die Nodes, die Grenzen und wer gewinnt stehen in [Ereignis-Automatik](#timeline/timeline-events).

Nimm eine Quelle in einem Slot, wenn ein Wert einem Signal folgen soll, etwa ein Layer, der mit dem Bass atmet. Nimm eine Regel, wenn zu einem Zeitpunkt etwas passieren soll, etwa das nächste Deck in jedem vierten Takt.

# Video- und Bild-Clips {#video}

Bilder und Videos sind Clips wie alle anderen: Sie passen in jede Zelle, nehmen Effekte und Mischmodi an und reagieren auf die Musik. Dieses Kapitel sagt, welche Dateien funktionieren, was FFmpeg damit zu tun hat, was die Wiedergabe-Regler machen, wie ein Video auf den Bildschirm kommt, wie viel Videospeicher es braucht und was du prüfst, wenn eine Datei nicht abspielt.

## Dateien hinzufügen {#add-media}

Leg Bilder und Videos in den Medienordner oder zieh sie auf das NyrexVJ-Fenster. Die Bibliothek hat eine Schaltfläche, die den Medienordner öffnet, und Neu einlesen schaut noch einmal hinein, nachdem du Dateien von Hand hineinkopiert hast. Gezogene Dateien werden im Hintergrund in den Ordner kopiert, bis zu 256 MiB je Datei, und erscheinen in der Bibliothek unter Medien. Eine zweite Datei mit demselben Namen, aber anderem Inhalt bekommt eine Nummer, etwa `name (2).png`. Dieselbe Datei zweimal wird nur einmal hinzugefügt.

| Art | Dateitypen | Clip-Name |
| --- | --- | --- |
| Bild | PNG, JPG, JPEG, BMP, TGA, GIF (nur das erste Bild) | `Image: ` und der Dateiname ohne Endung |
| Video | MP4, MOV, M4V, MKV, AVI, WEBM | `Video: ` und der Dateiname ohne Endung |
| Audio | WAV, MP3, FLAC, OGG, Opus, M4A, AAC | `Audio: ` und der Dateiname ohne Endung |

Die Endung des Dateinamens entscheidet über die Art, Groß- und Kleinschreibung spielt keine Rolle. Es werden höchstens 128 Medien-Clips aufgelistet und davon getrennt 128 Audio-Clips. Ein Preset merkt sich den Namen des Clips, es funktioniert also wieder, sobald eine Datei mit diesem Namen im Medienordner liegt. Audio-Clips haben einen Ton und kein Bild, siehe [Clip-Ton](#video/clip-sound).

Bilder mit Transparenz behalten sie, ein Logo mit weichen Kanten liegt also ohne Rand über den Layern darunter. Das Bild wird mit seinen eigenen Proportionen in den Layer eingepasst, nichts wird gestreckt. Der Regler Skalierung zoomt es. Der Ton von Videos spielt nur, wenn du [Clip-Ton](#video/clip-sound) einschaltest.

## Formate und Codecs {#formats}

Die Endung eines Dateinamens sagt nur, dass eine Datei ein Video ist. Ob es abspielt, hängt davon ab, was darin steckt. NyrexVJ spielt, was die FFmpeg-Bibliotheken auf deinem Computer decodieren können, die Liste der Codecs hängt also vom FFmpeg-Build ab, den du benutzt. Das fertige Build, das NyrexVJ für dich herunterladen kann, ist ein LGPL-Build, siehe [FFmpeg](#video/ffmpeg).

| Codec | So läuft er | Gut zu wissen |
| --- | --- | --- |
| HAP, HAP Alpha, HAP Q | Die komprimierten Bilder gehen unverändert an die Grafikkarte | Der günstigste Weg: fast keine Prozessorzeit und wenig Videospeicher. Er braucht eine Grafikkarte mit S3TC-Texturen, was NyrexVJ beim Start prüft. HAP Q mit Transparenz wird nicht unterstützt |
| H.264, HEVC (auch 10 Bit), AV1 | Die Grafikkarte oder der Prozessor decodiert, siehe [Den Video-Decoder wählen](#video/decoder) | Mit Testclips ausprobiert, 8 bis 16 Bit und die Chroma-Formate 4:2:0, 4:2:2 und 4:4:4 werden verarbeitet |
| VP9 | Wie H.264 | Spielt, wenn dein FFmpeg-Build es decodiert. Ein VP9-Clip war nicht unter den Testclips |
| ProRes (auch 4444 mit Alpha) | Der Prozessor decodiert | Die Grafikkarte wird nie gefragt. Mit einem Clip mit Alpha ausprobiert |
| DXV (Resolume) | Der Prozessor decodiert | Kostet viel Prozessorzeit, mach also eine HAP-Kopie, siehe [DXV-Videos](#video/dxv) |
| DNxHD, DNxHR, CineForm | Der Prozessor decodiert | Die Grafikkarte wird nie gefragt. Ob sie spielen, hängt von deinem FFmpeg-Build ab |

Das Bild, das in die Effekte geht, ist an seiner längeren Seite höchstens 1920 Pixel breit. Ein größeres Video wird vollständig decodiert und herunterskaliert, auf der Grafikkarte, wenn dort auch die Farbumrechnung läuft. Ein Video, das an einer Seite größer als 16384 Pixel ist, wird mit der Meldung "the video size is not supported" abgelehnt.

NyrexVJ liest die Farbmatrix (601, 709 oder 2020), den Bereich (limited oder full) und die Bittiefe aus der Datei. Ohne Matrix-Kennzeichnung gilt ein Bild ab 720 Zeilen als 709 und ein kleineres als 601. Die Lage der Farbabtastpunkte (Chroma-Siting) wird nicht gelesen. HDR-Dateien (PQ oder HLG) werden erkannt, und was mit ihnen passiert, steht unter [HDR-Videos](#color/color-hdr).

Die Bildrate kann konstant oder wechselnd sein, und jedes Bild wird zu seiner eigenen Zeit gezeigt. Ein Video mit 30 Bildern pro Sekunde zeigt auf einem 60-Hz-Ausgang jedes Bild zweimal. Der optische Fluss kann die Bilder dazwischen zeichnen, siehe [Flüssigere Bewegung mit optischem Fluss](#video/video-flow).

> Tipp: Für Shows ist HAP die sicherste Wahl. Es braucht am wenigsten Prozessorzeit und läuft günstig rückwärts. Wenn du H.264 oder HEVC benutzt, exportiere in der Größe deines Ausgangs. Für Rückwärtswiedergabe und Scrubben exportiere mit einem Keyframe mindestens alle 12 Bilder, zum Beispiel `ffmpeg -i in.mp4 -c:v libx264 -g 12 out.mp4`. Die Datei wird etwas größer, und das Rückwärtsspielen wird viel günstiger.

## FFmpeg {#ffmpeg}

Videoclips brauchen die FFmpeg-Bibliotheken. NyrexVJ enthält FFmpeg nicht und bindet es nicht fest ein. Es lädt die Bibliotheken, wenn es läuft, das Programm startet und arbeitet also auch ohne sie. Ohne FFmpeg fehlen Videoclips, die Umwandlung von DXV-Videos, die Aufnahme und Kameras, und alles andere funktioniert.

Fehlen die Bibliotheken, zeigt eine Video-Zelle im Clip-Fenster "Laden fehlgeschlagen", und das Fenster sagt "Video-Clips brauchen die FFmpeg-Bibliotheken". Es listet die genauen Dateinamen auf, die dieses NyrexVJ braucht, und den Ordner, in den sie gehören, und hat drei Schaltflächen: FFmpeg einrichten öffnet Einstellungen, Leistung, FFmpeg-Ordner öffnen öffnet den Ordner, und Erneut prüfen schaut noch einmal nach. Du musst nicht neu starten. Unter Einstellungen, Leistung hat der Bereich FFmpeg eine Tabelle mit FFmpeg-Bibliotheken, DXV-Decoder, HAP-Encoder und QuickTime-(MOV-)Schreiber. Jeder Eintrag sagt Funktioniert oder Fehlt, dazu die Version, die Lizenz und woher er geladen wurde.

Die Schaltfläche FFmpeg herunterladen und einrichten lädt ein fertiges LGPL-Build herunter. Ohne Druck auf die Schaltfläche wird nichts heruntergeladen, nicht nach einem Update und nicht, wenn NyrexVJ ein DXV-Video findet. Jeder Schritt zeigt einen Fortschrittsbalken, und du kannst abbrechen:

1. Die Prüfsummenliste des Releases wird geladen und muss die Datei enthalten, die gleich kommt.
2. Das Build wird über HTTPS aus dem Release des Projekts [BtbN FFmpeg-Builds](https://github.com/BtbN/FFmpeg-Builds) auf GitHub heruntergeladen. Nur Adressen dieses Releases werden angenommen, und der Download darf höchstens 400 MB groß sein.
3. Der SHA-256 des Downloads wird mit dem veröffentlichten Wert verglichen. Ein anderer Wert stoppt die Einrichtung, und es wird nichts installiert.
4. Das Archiv wird in einen temporären Ordner entpackt. Nur die fünf Bibliotheken und die Lizenzdatei werden herausgenommen. Unsichere Pfade, Links und verschlüsselte Einträge werden abgelehnt.
5. Die Lizenzdatei muss der LGPL-Text sein, und das Build darf nicht angeben, dass es mit GPL- oder Non-free-Teilen konfiguriert wurde. Sonst wird nichts installiert.
6. Der Ordner kommt als `ffmpeg` in den NyrexVJ-Datenordner. Ein Ordner mit diesem Namen, der schon da war, bleibt als `ffmpeg.previous` erhalten.
7. Die Bibliotheken werden geladen und erneut geprüft, die Videoclips funktionieren also ohne Neustart.

Ein bereits installiertes FFmpeg wird nie angefasst. Die Einrichtung schreibt nur in den Datenordner, und NyrexVJ schaut zuerst in diesen Ordner. Um die Bibliotheken zu entfernen, lösche dort den Ordner `ffmpeg`.

Von Hand einrichten geht auch: Drücke Von Hand einrichten unter Einstellungen, Leistung, FFmpeg, besorge ein Shared-LGPL-Build von FFmpeg 8.1, kopiere seine Bibliotheken in den Ordner `ffmpeg` im Datenordner (FFmpeg-Ordner öffnen zeigt ihn) oder neben das Programm, und drücke Erneut prüfen. Unter Windows werden diese fünf Dateien gebraucht. Die Versionen in den Namen müssen zu dem passen, womit NyrexVJ gebaut wurde, deshalb listet das Clip-Fenster immer die genauen Namen.

```
avutil-60.dll  swscale-9.dll  avcodec-62.dll  avformat-62.dll  swresample-6.dll
```

Unter Linux werden die Bibliotheken in dem Ordner gesucht, den `NYREXVJ_FFMPEG_DIR` nennt (wenn gesetzt), im Ordner `ffmpeg` des Datenordners, in einem Ordner `ffmpeg` neben dem Programm, im Ordner des Programms und zuletzt im Bibliothekspfad des Systems. Die FFmpeg-Pakete deiner Distribution funktionieren, wenn ihre Versionsnummern zur Liste im Clip-Fenster passen.

Der fertige Download existiert für FFmpeg 8.1, für Windows und Linux auf x64 und ARM64. Ein NyrexVJ, das jemand gegen ein älteres FFmpeg gebaut hat, bekommt die Meldung, dass kein fertiges Build passt, und der manuelle Weg ist der richtige. Bisher ist es nur unter Linux x64 ausprobiert: Der Windows-Download, das Laden der Bibliotheken unter Windows, die ARM64-Pakete und das Paket für FFmpeg 9.0 wurden nie ausgeführt.

> Hinweis: Die Prüfsumme zeigt, dass die Datei die ist, die das Release aufführt. Sie beweist nicht, dass der Herausgeber ehrlich ist, und die Builds sind nicht signiert. Wenn dir das wichtig ist, nimm die manuelle Einrichtung mit einem Build, das du selbst geprüft hast. Die Einzelheiten stehen in docs/FFMPEG.md.

## Wiedergabe-Regler {#playback}

Jede Video-Zelle hat ihren eigenen Abspielkopf. Die Einstellungen gehören zur Zelle, also zum Clip in einer Spalte eines Layers, und werden im Preset gespeichert. Dasselbe Video kann so in einer Spalte vorwärts und in einer anderen rückwärts laufen. Ein Preset ohne diese Einstellungen spielt wie vorher: vorwärts, das ganze Video, Schleife. Im Clip-Fenster findest du diese Regler im Bereich Wiedergabe:

| Regler | Was er macht |
| --- | --- |
| Abspielen und Pause | Startet und stoppt das Video. Pause setzt das Clip-Tempo auf 0 und behält das Bild, Abspielen setzt es auf 1 |
| Ein Bild zurück und Ein Bild vor | Springt um ein Bild |
| Der Positionsregler | Zeigt die Position als Zeit und Bildnummer. Ziehen springt genau zu diesem Bild: Der Decoder geht zum Keyframe davor und decodiert bis dorthin, du bekommst also das richtige Bild, nicht den nächsten Keyframe |
| Startpunkt und Endpunkt | Begrenzen den Teil des Videos, der spielt. Zieh die Werte, oder drücke Hier setzen, um die aktuelle Position zu übernehmen. Ein Endpunkt am Ende des Videos heißt: bis zum Ende |
| Schleifenmodus | Schleife, Ping-Pong (vorwärts, dann rückwärts), Einmal, letztes Bild halten oder Einmal, danach ausblenden (der Layer zeigt nach dem Ende nichts) oder Zufällige Sprünge (siehe unter der Tabelle) |
| Clip-Tempo und Rückwärts | Von minus 4 bis plus 4. Negative Werte spielen rückwärts, Rückwärts dreht das Vorzeichen um |
| Clip-Länge in Beats | Aus oder 0,25, 0,5, 1, 2, 4, 8, 16, 32, 64 oder 128 Beats. Der Bereich von Start bis Ende spielt dann in genau dieser Zahl Beats ab und folgt dem Tempo des Decks |
| Wiedergabe zurücksetzen | Zurück zu den Standardwerten für diese Zelle. Es erscheint nur, wenn etwas geändert wurde |

Mit Zufällige Sprünge spielt der Abspielkopf im Clip-Tempo weiter und springt ab und zu an eine zufällige Stelle. Springen alle stellt ein, wie oft, von einem Viertel-Beat bis 64 Beats, und Sprungweite, wie weit ein Sprung gehen darf, als Anteil des Bereichs von In bis Out; bei 100 Prozent kann er überall landen. Dauer, unter Clip-Länge in Beats, solange das aus ist, zeigt, wie lange ein Durchlauf von In bis Out im Clip-Tempo dauert. Eine eingetippte Zeit stellt das Clip-Tempo passend ein.

Die Layer-Uhr entscheidet weiterhin, wann ein Clip startet. Ein Clip beginnt wieder an seinem Startpunkt, wenn du ihn auslöst, und die Layer-Geschwindigkeit, Tap und Pause bewegen ihn weiterhin. Das Clip-Tempo wird mit der Layer-Geschwindigkeit multipliziert. Mit der Clip-Länge in Beats bleibt das Video im Takt, wenn du die BPM änderst, tippst oder schiebst.

Rückwärtswiedergabe braucht mehr Arbeit. HAP und andere Formate mit einem Keyframe bei jedem Bild gehen Bild für Bild rückwärts. H.264, HEVC, AV1 und VP9 speichern ein ganzes Bild nur an ihren Keyframes, deshalb geht der Decoder für rückwärts zu einem Keyframe vor der Zeit, die er braucht, decodiert vorwärts in einen Ring aus 6 bis 16 Bildern und zeigt sie in umgekehrter Reihenfolge. Ein Video mit einem Keyframe alle 10 Sekunden kann für jedes Stück von 6 bis 16 Bildern bis zu 10 Sekunden Decodierung brauchen. Das hält nur auf einem Computer mit, der viel schneller als in Echtzeit decodiert. Kommt er nicht mit, bleibt das nächste Bild stehen, das nicht neuer als die gewünschte Zeit ist, und das Bild wartet nie. Der Video-Monitor zeigt, wann ein Clip rückwärts läuft und wie viele Bilder gepuffert sind.

- Ein Clip, der in mehreren Layern gleichzeitig läuft, teilt sich einen Decoder. Bei gleichen Einstellungen und gleicher Startzeit schadet das nicht. Bei verschiedenen Positionen oder Richtungen können die Bilder der Layer springen. Für zwei Positionen desselben Videos gleichzeitig leg zwei Kopien der Datei mit verschiedenen Namen in den Medienordner.
- Ping-Pong und rückwärts laufende Schleifen beginnen das Rückwärtsstück am Wendepunkt neu. Ein langsamer Decoder kann dort kurz ruckeln.
- Nur Videoclips haben diese Regler. Bilder, Shader-Clips und 3D-Szenen haben keinen Abspielkopf.

## Clip-Ton {#clip-sound}

Videoclips und Audiodateien können ihren Ton über NyrexVJ abspielen. Das ist standardmäßig aus und ändert weder das Bild noch die Analyse deiner Musik. Öffne es mit Zeitleiste, Clip-Ton....

**Einschalten.** Hake Ton von Clips abspielen an und wähle die Tonausgabe. Standardausgabe folgt der Wahl deines Systems. Ein Video spielt dann seinen Ton, sobald es auf einer Ebene läuft. Eine Audiodatei im Medienordner (WAV, MP3, FLAC, OGG, Opus, M4A oder AAC) erscheint in der Bibliothek als `Audio: Name`. Leg sie in eine Zelle wie jeden anderen Clip: Sie spielt ihren Ton und zeigt kein Bild. Ohne Soundkarte kannst du mit dem Eintrag Simulierte Ausgabe (kein Tongerät) alles ausprobieren.

**Der Ton folgt dem Clip.** Position, Tempo, Loop, In- und Out-Punkt und Pause des Clips bestimmen, wo der Ton ist. Nach einem Scrub, einem Loop oder einem Sprung beginnt der Ton wieder an der richtigen Stelle, und kleine Abweichungen holt er auf, indem er etwas schneller oder langsamer läuft, was man nicht hört. Ein Clip mit doppeltem Tempo klingt eine Oktave höher. Ein Clip, der rückwärts läuft, pausiert, zu Ende ist oder auf einer verdeckten Ebene liegt, ist stumm. Wenn du nur den Ton eines Clips willst, nimm einen Audioclip.

**Der Mixer.** Das Fenster hat einen Kanalzug für jede der acht Ebenen, für die vier Gruppen und für den Master. Jeder Kanalzug hat Pegel (von stumm bis +12 dB), Mute, Solo (nicht beim Master), Tiefen, Mitten und Höhen (plus oder minus 12 dB) und einen Filter, entweder Tiefpass oder Hochpass mit einer Grenzfrequenz. Solo auf einer Ebene macht die anderen Ebenen stumm, Solo auf einer Gruppe die Ebenen außerhalb davon. Der Master hat einen Limiter, der die Summe unter seiner Obergrenze hält, damit ein lauter Mix nicht übersteuert. Die Anzeige neben jedem Kanalzug zeigt seinen Pegel. Unter Details siehst du für jede Ebene, wie weit der Ton vom Bild abweicht, wie oft er springen musste, wie viele Aussetzer es gab, die Last des Mixers und wie viele Samples der Limiter heruntergeregelt hat oder, bei ausgeschaltetem Limiter, abschneiden musste.

**Ausgangsverzögerung ausgleichen.** NyrexVJ schickt den Ton um die Verzögerung früher, die die Ausgabe meldet. Bei einer Verzögerung, die es nicht kennen kann, etwa bei Bluetooth-Lautsprechern, erhöhst du Ausgangsverzögerung ausgleichen, bis Ton und Bild zusammenpassen: Erhöhe den Wert, wenn der Ton zu spät kommt, und senke ihn, wenn er zu früh kommt.

**Metronom.** Ist es angehakt, spielt die Ausgabe des Clip-Tons auf jedem Beat der Beat-Uhr einen Klick, auf dem ersten Beat jedes Takts einen höheren, und der Regler daneben stellt die Lautstärke ein. Der Klick geht nach dem Limiter hinaus und wird nicht aufgenommen. Die Ausgabe des Clip-Tons muss dafür an sein, und Ausgleich für Ausgabeverzögerung wird berücksichtigt.

**Effekte.** Jede der acht Ebenen, die vier Gruppen und der Master hat einen Bereich Effekte mit Kompressor, Verzögerung und Hall. Reihenfolge legt fest, in welcher Reihenfolge sie laufen (anfangs Kompressor, Verzögerung, Hall); eine Änderung blendet die Effekte aus und wieder ein, damit es nicht knackt. Jeder Effekt ist standardmäßig aus. Eine Spur der Show-Timeline auf einer Ton-Steuerung wird um die Verzögerung bis zum Hören vorausgelesen, ihre Keys sind also passend zum Bild zu hören; eine Änderung von Hand (Regler, MIDI oder OSC) ist diese Verzögerung später zu hören. Bypass schaltet die ganze Kette ohne Knacken auf den unveränderten Ton, und Dry/Wet eines Effekts auf 0 spielt den Ton, wie er ist. Die Effekte einer Ebene bearbeiten ihren Ton nach Pegel, Equalizer und Filter, und eine Verzögerung oder ein Hall klingt nach dem Ende des Clips aus.

**Audio-Plugins.** Jede Ebene, jede Gruppe und der Master können außerdem einen CLAP-Audioeffekt eines anderen Herstellers laufen lassen, nach ihren eigenen Effekten. Das ist experimentell und anfangs aus: Schalte CLAP-Audio-Plugins laden auf der Seite Plugins der Einstellungen ein, leg die `.clap`-Dateien in den Ordner `clap` des Datenordners (CLAP-Ordner öffnen) und drück Neu einlesen. Dann wählst du das Plugin unter Audio-Plugin in einem Streifen. Die ersten 24 Regler des Plugins erscheinen darunter als Schieberegler, und Bypass lässt den Ton durch. NyrexVJ öffnet nicht das eigene Fenster eines Plugins. Die Einstellungen des Plugins werden mit der Komposition gespeichert. Ein Plugin läuft im Ton von NyrexVJ, ein fehlerhaftes kann das Programm also abstürzen lassen, und ein Plugin, das einen Fehler meldet, wird übersprungen, bis du es neu wählst. Noch kein echtes CLAP-Plugin wurde ausprobiert.

**VST3-Plugins.** VST3-Audioeffekte funktionieren genauso. Leg ganze `.vst3`-Bundles (die Ordner, wie sie vom Hersteller kommen) oder einzelne `.vst3`-Dateien in den Ordner `vst3` des Datenordners (VST3-Ordner öffnen) und drück Neu einlesen; sie erscheinen in derselben Liste wie CLAP, mit VST3 neben dem Namen. Genommen werden nur 64-Bit-Effekte mit einem Stereo- oder Mono-Ein- und -Ausgang, Instrumente werden gelistet, lassen sich aber nicht wählen. Die Werte eines VST3-Plugins werden von 0 bis 1 gezeigt, so wie das Plugin sie meldet. Die Einstellungen des Plugins und seines Editor-Teils werden zusammen mit der Komposition gespeichert. Die VST3-Schnittstellendateien stammen aus dem Steinberg VST3 SDK unter der MIT-Lizenz.

**Steuerungen.** Jeder Pegel, jedes Mute und jedes Solo hat eine Steuer-ID, `sound/layer/1/level` und so weiter, damit MIDI, OSC, die Show-Zeitleiste und das Dashboard sie bewegen können. Dasselbe gilt für jede Effekt-Einstellung: `sound/group/1/fx/delay/mix`, `sound/group/2/fx/reverb/size`, `sound/master/fx/compressor/threshold`, `sound/layer/1/fx/reverb/mix` und so weiter, 20 pro Kette. Mit einem Rechtsklick auf einen Regler oder Schalter im Bereich Effekte lernst du einen MIDI-Regler an und siehst die OSC-Adresse. Eine Änderung von Hand ist ein Schritt im Rückgängig-Verlauf, ein Wert, den die Show-Zeitleiste schreibt, nicht. Die Effekt-Einstellungen werden in einer Zusammenarbeit nicht geteilt. Ein Projekt, das du mit Effekten speicherst, bringst du nur mit einer Kopie in ein Programm vor 0.108: Das verwirft sie. Ein Projekt mit Effekten aus einem neueren Programm öffnet sich in diesem mit ausgeschalteten Effekten und einem Hinweis. Ein Programm vor 0.123 verwirft die Effekte der Ebenen.

**Ton und die Analyse deiner Musik.** Der Ton der Clips geht nicht in die Analyse. Damit die Visuals darauf reagieren, wähle Systemaudio als Eingang, siehe [Mehrere Eingänge und ein Mix](#audio/multi-input). Das Fenster warnt dich, wenn ein Audioeingang die Ausgabe abhört, auf der der Clip-Ton läuft, weil ein Regler, der einen Tonpegel aus einem Audioband bewegt, dann eine Rückkopplung auslösen könnte.

**Gut zu wissen.** Ohne die FFmpeg-Bibliotheken spielen nur WAV-Dateien, gemischt auf Mono. Der Ton ist nicht Teil von Aufnahmen und Offline-Renderings. Der Mixer wird im Projekt gespeichert. Nur die Effekt-Einstellungen sind im Rückgängig-Verlauf, und nur bei Änderungen von Hand; der Mixer wird in einer Zusammenarbeit nicht geteilt. Die Effekte sind auch nicht Teil von Aufnahmen und Offline-Renderings, und niemand hat sie bisher auf einem echten Tongerät gehört. Die Einzelheiten stehen auf der Seite Clip-Ton der Dokumentation.

## Medienverwaltung {#media-manager}

Die Medienverwaltung (Zeitleiste, Medienverwaltung...) hält die Bilder, Videos und Audiodateien deines Projekts in Ordnung. Sie löscht nie eine Datei und verschiebt nie eine. Kopien gehen erst in eine temporäre Datei und werden umbenannt, wenn sie vollständig sind, eine vorhandene Datei wird nie überschrieben, und jeder Auftrag hat eine Abbrechen-Schaltfläche. Die Dateien werden im Hintergrund bearbeitet, das Bild wartet also nicht auf ein langsames Laufwerk.

**Ein Clip ohne Datei.** Ein Projekt merkt sich einen Clip über seinen Namen. Liegt die Datei beim Laden des Projekts nicht im Medienordner, bleibt der Clip erhalten. Seine Zellen behalten ihre Einstellungen und zeigen Datei fehlt, und das Abspielen einer solchen Zelle tut nichts. Sobald eine Datei mit diesem Namen im Medienordner liegt, funktioniert der Clip wieder, auch während das Programm läuft. NyrexVJ schaut alle 10 Sekunden nach, Jetzt prüfen schaut sofort nach.

**Fehlt.** Dieser Reiter listet jeden Clip ohne Datei mit seiner Art, wie oft er benutzt wird und wo (Deck, Layer und Spalte). Um einen Clip zu verknüpfen, wähle ihn, tippe oder füge den Pfad einer Datei ein und drücke Verknüpfen. Für viele tippst du einen Ordner ein und drückst Suchen. NyrexVJ sucht im Ordner und seinen Unterordnern (6 Ebenen, 20.000 Einträge) nach Dateien mit den Namen der fehlenden Clips, ohne auf Groß- und Kleinschreibung zu achten, und hakt die Treffer an. Ausgewählte verknüpfen verknüpft sie. Die Datei wird unter dem Namen, den der Clip erwartet, in den Medienordner kopiert. Nichts wird überschrieben und das Original bleibt, wo es ist. NyrexVJ hat noch keinen Dateidialog, du tippst oder fügst den Pfad also ein.

**Duplikate.** Duplikate suchen vergleicht Dateien nach Größe, dann nach ihrem Anfang und Ende, dann über einen SHA-256-Hash der ganzen Datei. Wähle in einer Gruppe den Clip, der bleiben soll, und drücke Markierten Clip überall benutzen: Jede Zelle in jedem Deck, die einen der anderen benutzt hat, benutzt dann den markierten Clip. Rückgängig nimmt es zurück, und keine Datei wird gelöscht.

**Sammeln.** Tippe einen Ordner ein und drücke Prüfen. Die Liste zeigt, was kopiert wird, was schon da ist, was fehlt oder gesperrt ist, die Größe und den freien Platz. Dateien kopieren kopiert die Medien des Projekts in diesen Ordner, zum Beispiel für einen USB-Stick. Modelle, Szenen-Pakete und Shader gehören nicht dazu, dafür nimmst du ein [Show-Paket](#presets/show-packages).

**Ordner.** Bis zu 8 zusätzliche Ordner, zum Beispiel auf einem anderen Laufwerk, werden nach Bildern, Videos und Audiodateien durchsucht. Ihre Dateien erscheinen als Clips und werden nur gelesen, nie verändert. Liegt derselbe Name im Medienordner, wird diese Datei benutzt. Ist ein Laufwerk beim Start des Programms nicht angeschlossen, drücke Ordner neu durchsuchen, sobald es da ist.

Viele Zellen und Clips auszuwählen steht unter [Viele Zellen auswählen und ändern](#clip-grid/cell-selection) und [Mehrere Clips auswählen](#library/library-select). Die Einzelheiten und Grenzen stehen auf der Seite Media manager der Dokumentation.

## Saubere Clip-Wechsel {#prewarm}

Der nächste Clip jedes Layers wird im Hintergrund vorbereitet, ein Clip-Wechsel zeigt also kein leeres Bild. Solange sich nichts ändert, öffnet NyrexVJ die nächste gefüllte Spalte jedes Layers und decodiert das Video bis zu seinem ersten Bild, am Startpunkt oder, wenn der Clip rückwärts läuft, am Endpunkt. Wenn du den Clip auslöst, ist das erste Bild schon da. In einem Test mit acht 1080p-H.264-Clips und 16 Wechseln zeigten 11 Wechsel ohne das ein leeres Bild und keiner mit dem Vorbereiten. Dieser Test lief mit Software-Decodierung und Software-Rendering.

Es kostet einen weiteren Decoder und etwa 14,5 MB Videospeicher für jeden vorbereiteten 1080p-Clip, und es gibt höchstens einen vorbereiteten Clip pro Layer. Es ist standardmäßig an. Unter Einstellungen, Leistung, Videowiedergabe schaltet Nächsten Clip jedes Layers vorbereiten es aus. Ist ein Speicherbudget gesetzt, sind vorbereitete Videos die ersten Clips, die NyrexVJ entlädt, wenn die Schätzung über dem Budget liegt, siehe [Grafikspeicher und Warnungen](#performance/perf-memory).

Ein Video, das 6 Sekunden auf keinem Layer liegt, wird freigegeben und bei Bedarf wieder geladen. Ein Bild wird nach zwei Minuten freigegeben.

## Bild-Clips und Bildsequenzen {#image-clips}

Ein Bild-Clip ist ein Standbild. Es wird einmal geladen, hat keinen Abspielkopf und nimmt Effekte, Mischmodi und den Regler Skalierung an wie jeder andere Clip. Es wird mit seinen eigenen Proportionen in den Layer eingepasst, leere Bereiche sind transparent, und PNG- und TGA-Dateien behalten ihre Transparenz. In der Bibliothek erscheinen transparente Bereiche der Vorschau als Schachbrett.

- NyrexVJ liest PNG, JPEG, BMP, TGA, GIF und TIFF, indem es den Inhalt der Datei ansieht, nicht ihre Endung. Ein TIFF kann unkomprimiert oder mit LZW, Deflate oder PackBits gepackt sein, in Grau, RGB, RGBA oder mit Palette, mit 1 bis 16 Bit, in Streifen oder Kacheln; CMYK-, YCbCr- und Gleitkomma-TIFFs werden abgelehnt. Eine Datei mit einer anderen Endung, etwa WebP oder SVG, wird nicht als Bild aufgelistet. Wandle sie zuerst in PNG um.
- Ein animiertes GIF zeigt nur sein erstes Bild.
- Eine Datei darf höchstens 256 MiB groß sein, und ein Bild darf höchstens 8192 Pixel an einer Seite haben. Ein größeres bleibt mit "Laden fehlgeschlagen" und dem Text "image dimensions exceed the limit" stehen.
- Weitere Texte, die du sehen kannst, sind "the file is empty", "the file is larger than 256 MiB", "unsupported image format (PNG, JPEG, BMP, TGA, GIF and TIFF are read)" und "image could not be decoded". Sie erscheinen im Clip-Fenster und im Tooltip des Bibliothekseintrags, in beiden Oberflächensprachen auf Englisch. Erneut versuchen lädt die Datei noch einmal.

Einen Bildsequenz-Clip gibt es nicht. Ein Ordner mit nummerierten Bildern öffnet sich nicht als eine Animation. Jede Datei würde ein eigener Clip, und die Bibliothek listet höchstens 128 Medien-Clips, zieh also nicht Hunderte Einzelbilder auf das Fenster. Mach aus den Einzelbildern in deinem Schnittprogramm oder mit dem Programm `ffmpeg` ein Video und nimm HAP, oder HAP Alpha, wenn die Bilder Transparenz haben.

> Tipp: Ein Video ist das bessere Format für alles, was sich bewegt. Ein HAP-Video spielt mit fast keiner Prozessorzeit, und Clip-Länge in Beats lässt es dem Tempo des Decks folgen, was ein Haufen Einzelbilder nicht kann.

## Videos mit Transparenz {#video-alpha}

Ein Video kann einen Alphakanal haben, der sagt, wie durchsichtig jeder Pixel ist. NyrexVJ behält ihn: HAP Alpha, ProRes 4444 und andere Formate, deren Bilder eine Alphaebene haben, funktionieren. Jeder Layer wird mit vormultipliziertem Alpha gemischt, ein Clip mit weichen Kanten liegt also ohne Rand über den Layern darunter. Das Clip-Fenster sagt "Hat Transparenz" für ein solches Video.

- H.264- und HEVC-Dateien haben keinen Alphakanal. Für Transparenz nimm HAP Alpha, das auch am günstigsten zu spielen ist, oder ProRes 4444.
- HAP Q hat keine Transparenz, und HAP Q mit Transparenz wird nicht unterstützt, weder zum Abspielen noch für die Umwandlung von DXV-Videos. Ein DXV-Video mit Alpha wird zu HAP Alpha.
- Ein Video mit Alphaebene decodiert immer der Prozessor, auch mit Hardware bevorzugen. Die Bilder eines Hardware-Decoders haben keine Alphaebene. Der Bericht über den Videoweg nennt diesen Grund `alpha-plane`, siehe [Der Bericht über den Videoweg](#video/video-path).
- Ob die Transparenz in einer Aufnahme ankommt, hängt vom Aufnahmeformat ab, siehe [Offline-Render](#recording/record-offline).

> Hinweis: Transparenz wurde mit Testclips (HAP Alpha, ProRes 4444 und ein FFV1-Clip mit Alpha) mit Software-Rendering ausprobiert, nicht auf einer echten Grafikkarte. Probiere jede neue Datei vor der Show mit ihrem echten Hintergrund aus.

## DXV-Videos {#dxv}

DXV-Videos aus Resolume brauchen viel Prozessorzeit. Der DXV-Decoder von FFmpeg decodiert sie auf dem Prozessor. Die Grafikkarte decodiert DXV nie, und DXV wird nicht komprimiert hochgeladen wie HAP. NyrexVJ kann im Hintergrund HAP-Kopien davon erstellen und spielt die Kopie über den komprimierten HAP-Weg ab. Der braucht fast keine Prozessorzeit und nur einen Bruchteil des Videospeichers: 0,5 Byte pro Pixel bei HAP und 1 Byte bei HAP Alpha und HAP Q, gegen 4 Byte bei einem unkomprimierten Bild. Die Einstellungen stehen unter Einstellungen, Leistung, DXV-Videos in HAP umwandeln:

- Importmodus: Aus wandelt nie um. Nachfragen ist der Standard und zeigt eine Hinweiskarte mit den DXV-Videos, die NyrexVJ in deiner Bibliothek gefunden hat. Es wandelt sie um, nachdem du geantwortet hast, und Jetzt nicht wird gemerkt. Automatisch wandelt jedes DXV-Video um, das es findet. Es werden nur `.mov`-Dateien angesehen. Bibliothek jetzt umwandeln sieht noch einmal die ganze Bibliothek an, egal welcher Modus gilt.
- HAP-Format: Automatisch (empfohlen) wählt die HAP-Variante nach der DXV-Variante. Normal Quality wird zu HAP, Normal Quality mit Alpha zu HAP Alpha, High Quality zu HAP Q und High Quality mit Alpha zu HAP Alpha. Du kannst auch selbst HAP, HAP Alpha oder HAP Q wählen, aber deine Wahl wird nur benutzt, wenn sie das Bild so erhält, wie es ist. Ein Video mit Transparenz wird nie zu HAP oder HAP Q. HAP Q mit Transparenz wird nicht unterstützt.
- Größenlimit des Zwischenspeichers: Die Kopien liegen in einem Zwischenspeicher, standardmäßig 4 GB. Brauchen die Kopien mehr Platz, werden die am längsten nicht benutzten zuerst gelöscht, und eine Kopie, die gerade spielt, wird nie gelöscht. Zwischenspeicher-Ordner öffnen zeigt den Ordner (`cache/hap` im Datenordner), und Zwischenspeicher leeren löscht alle Kopien.
- Was die Kopie behält: Breite und Höhe, jedes Bild mit seiner Zeit (also auch eine wechselnde Bildrate), den Alphakanal und die Farben. NyrexVJ liest die Kopie zurück und prüft sie gegen die Quelle, bevor es sie benutzt. Eine Kopie ist ein zweiter verlustbehafteter Schritt. Bei der einen Testdatei lag der mittlere Unterschied bei 0,19 von 255 für HAP und bei 1,05 für HAP Q.
- So läuft es: ein Video nach dem anderen in einem Thread mit niedriger Priorität, mit Fortschrittsanzeige und einer Schaltfläche Abbrechen. Das Original spielt weiter, bis die Kopie fertig ist, und wechselt dann ohne Lücke. Lässt sich die Kopie nicht öffnen oder abspielen, wird sie als schlecht markiert, und das Original spielt weiter. Eine Umwandlung, die scheitert, hinterlässt keine halbe Datei.
- Originale werden nie verändert. Sie werden nur zum Lesen geöffnet. Eine verschobene oder umbenannte Datei findet ihre Kopie wieder, weil der Name einer Kopie aus der Größe, dem Anfang und dem Ende der Datei und den Einstellungen entsteht. Eine geänderte Datei findet sie nicht.
- FFmpeg: Die Umwandlung braucht ein FFmpeg mit einem DXV-Decoder, einem HAP-Encoder und dem MOV-Schreiber. NyrexVJ prüft das beim Start still und zeigt das Ergebnis unter Einstellungen, Leistung, FFmpeg, siehe [FFmpeg](#video/ffmpeg). Ohne es spielen die DXV-Videos wie vorher.

Nur eine echte DXV-Datei wurde ausprobiert: Normal Quality, ohne Alpha, winzig. High Quality und Alpha wurden nur mit Ersatzdateien ausprobiert. Es gab keine DXV-Datei in 1080p oder 4K, die Prozessor-Ersparnis bei einer großen Datei wurde also nicht gemessen. Zeigt eine DXV-Datei falsche Farben oder verliert sie ihren Alphakanal, wandle sie in deinem Schnittprogramm von Hand in HAP um.

> Warnung: Wandle vor der Show um, nicht währenddessen. Die Umwandlung kostet für jedes Video einmal Prozessorzeit, und auf einem schwachen Computer kann man das im Bild sehen.

## Den Video-Decoder wählen {#decoder}

Ein Video kann der Prozessor oder die Grafikkarte decodieren. Unter Einstellungen, Leistung, Videowiedergabe hast du diese Wahl:

- Video-Decoder: Automatisch ist der Standard. Die Grafikkarte decodiert dann H.264-, HEVC-, AV1- und VP9-Videos, die mindestens so viele Pixel haben wie 1280 x 720, und kleine Videos und leichte Codecs bleiben auf dem Prozessor, weil das Zurückkopieren mehr kosten würde, als der Decoder spart. Hardware bevorzugen versucht immer zuerst die Grafikkarte. Software erzwingen benutzt die Grafikkarte nie zum Decodieren, gut zum Vergleichen oder wenn ein Treiber Probleme macht.
- Grafikkarte für die Decodierung: Automatisch probiert jede Karte, die mit dem meisten Speicher zuerst, und der erste Versuch, der den Anfang der echten Datei decodiert, gewinnt. Oder du wählst eine Karte deines Computers. Eine gewählte Karte ist die einzige, die benutzt wird, und der Prozessor übernimmt, wenn sie ein Video nicht decodieren kann. Die Wahl wird unter dem Namen gespeichert, den das System meldet. Ist diese Karte nicht mehr im Computer, wird Automatisch benutzt, und die Seite sagt das. Das legt nur den Decoder fest. Es ändert nicht die Karte, die das Bild zeichnet.
- Videofarben auf der Grafikkarte umrechnen: standardmäßig an. Der Prozessor gibt das rohe Bild weiter, und die Grafikkarte macht daraus Farben, was viel Prozessorzeit spart. Schalte es nur aus, wenn ein Video falsche Farben zeigt. FFmpeg rechnet dann auf dem Prozessor nach RGBA um.
- HAP-Videos komprimiert hochladen: standardmäßig an. HAP, HAP Alpha und HAP Q gehen unverändert an die Grafikkarte, der günstigste Weg, Video abzuspielen. Unter den Auswahlmöglichkeiten sagt die Seite, ob Farbumrechnung, komprimierte Texturen und Pixelpuffer auf dieser Grafikkarte verfügbar sind. Kann sie keine komprimierten Texturen nehmen, laufen HAP-Videos über den Prozessor.
- Hardware-Decodierung testen: probiert ein winziges eingebautes Testvideo mit H.264, HEVC und AV1 auf jeder Oberfläche jeder Grafikkarte, was einen Moment dauert. Die Tabelle sagt für jede Funktioniert, Nicht unterstützt oder Fehlgeschlagen, und über einem Eintrag siehst du, warum. VP9 hat kein Testvideo und wird nur probiert, wenn ein VP9-Video spielt.

Die Schnittstellen werden in dieser Reihenfolge probiert. Unter Windows: Direct3D 11 (D3D11VA), DXVA2, NVIDIA CUDA, Intel QSV. Unter Linux: NVIDIA CUDA (NVDEC), VA-API, Intel QSV, VDPAU. Mit einer gewählten Karte werden nur die Schnittstellen benutzt, die auf ihr laufen können: Direct3D 11 und VA-API auf jeder Karte, CUDA und VDPAU auf einer NVIDIA-Karte, QSV auf einer Intel-Karte. DXVA2 wird übersprungen, weil es keine Karte benennen kann.

Manche Videos gehen nie zur Grafikkarte, auch nicht mit Hardware bevorzugen: DXV, ProRes, DNxHD, DNxHR und CineForm, die keine Grafikkarte decodiert, und Videos mit Alphakanal, weil die Bilder eines Hardware-Decoders keinen haben. Der Clip sagt das und listet nicht für jede Schnittstelle einen Fehler auf.

Fällt ein Hardware-Decoder für ein Video aus, übernimmt der Prozessor, und das Clip-Fenster nennt das Videoformat (Codec, Größe, Bildformat) und listet jede Schnittstelle und Karte auf, die probiert wurde, mit dem Grund, warum sie ausfiel. Die Tabelle des Tests benutzt winzige 8-Bit-4:2:0-Videos, ein echtes Video kann also scheitern, wo die Tabelle Funktioniert sagt, zum Beispiel ein 10-Bit-Video, ein 4:2:2-Video, ein sehr großes oder ein Profil, das die Karte nicht nimmt. Die Zeilen im Clip-Fenster sagen, warum. Fällt der Decoder während der Wiedergabe aus, startet das Video nach einer kurzen Lücke auf dem Prozessor neu.

Welche Grafikkarte welchen Codec decodiert, entscheiden Karte und Treiber, eine feste Liste gibt es also nicht. Die Tabelle des Tests ist die Kompatibilitätsliste deines Computers.

> Warnung: Die Hardware-Decodierung wurde auf keiner echten Grafikkarte ausprobiert. Der Code ist gegen die FFmpeg-Schnittstellen geschrieben und fällt auf den Prozessor zurück, wenn etwas scheitert, aber rechne mit einer Korrektur nach dem ersten Lauf auf deinem Computer. Ein Decoder, der während der Wiedergabe ausfällt, ließ sich ebenfalls nicht ausprobieren. Teste deine eigenen Dateien auf deinem eigenen Computer, im Video-Monitor und mit Hardware-Decodierung testen, vor einer Show.

## Der Bericht über den Videoweg {#video-path}

Jedes Video sagt, welchen Weg es zum Bildschirm nimmt und warum, auch wenn nichts schiefgegangen ist. Du findest es an drei Stellen: im Clip-Fenster (Weg und Grund), im Tooltip eines Videos unter Einstellungen, Leistung, Videos (Weg, Grund, Latenz entlang des Wegs, Decodierende und zeichnende Grafikkarte und die Kopierzähler) und in dem Text, den die Schaltfläche Bericht über den Videoweg kopieren unter dieser Tabelle in die Zwischenablage legt. Der Text ist auf Englisch und für einen Fehlerbericht gedacht.

| Weg | Was mit einem Bild passiert | Kopien eines Bildes |
| --- | --- | --- |
| Der Prozessor decodiert, das Bild wird aus dem Speicher hochgeladen | Der Prozessor decodiert. Die Farbebenen gehen an die Grafikkarte, die sie umrechnet. Ein Video, das die Shader nicht kennen, oder mit ausgeschalteter Farbumrechnung, rechnet der Prozessor nach RGBA um | 2 |
| Die Grafikkarte decodiert, das Bild wird in den Arbeitsspeicher kopiert und erneut hochgeladen | Die Grafikkarte decodiert, das Bild wird als NV12 oder P010 in den Arbeitsspeicher kopiert, erneut hochgeladen und auf der Grafikkarte umgerechnet | 3 |
| Komprimierte HAP-Bilder werden unverändert hochgeladen | Die komprimierten Blöcke gehen an die Grafikkarte, ohne entpackt zu werden | 2, aus komprimierten Daten |

Die Zeile Grund nennt die Ursache für den Weg, zum Beispiel:

- Software erzwingen ist gewählt, die Grafikkarte decodiert nicht.
- Automatisch lässt Bilder unter 1280 x 720 auf dem Prozessor oder hält einen leichten Codec dort, weil das Zurückkopieren mehr kosten würde, als der Decoder spart.
- Der Codec ist einer, den keine Grafikkarte decodiert, zum Beispiel DXV oder ProRes.
- Das Video hat einen Alphakanal, und die Bilder eines Hardware-Decoders (NV12, P010) haben keinen.
- Ein HAP-Video geht über den Prozessor, weil HAP-Videos komprimiert hochladen aus ist, die Grafikkarte keine komprimierten Texturen anzeigen kann oder die Datei eine Variante oder Bilder hat, die der direkte Weg nicht nimmt.
- Auf diesem Computer hat kein Hardware-Decoder funktioniert, oder er ist während der Wiedergabe ausgefallen. Die Zeilen der probierten Schnittstellen stehen im Clip-Fenster.

Latenz entlang des Wegs ist die Decodierzeit pro Bild, die das Zurückkopieren in den Arbeitsspeicher und eine Umrechnung durch den Prozessor enthält, plus die Upload-Zeit pro Bild. Es ist Prozessorzeit. Es ist nicht die Zeit vom Decoder bis zum Bildschirm, weil der Umwandlungsdurchgang auf der Grafikkarte nicht gemessen wird. Decodierende und zeichnende Grafikkarte vergleicht die Karte, die decodiert, mit der Karte, die zeichnet, und sagt dieselbe Karte, verschiedene Karten oder nicht feststellbar. Bei zwei Karten desselben Herstellers lautet die Antwort oft nicht feststellbar. Bilder auf der Grafikkarte halten (unten) braucht die Antwort dieselbe Karte.

Der Tooltip zeigt auch die Zähler der Kopien: die Kopien in den Arbeitsspeicher und die Zeit einer Kopie (nur mit einem Hardware-Decoder), die Kopien in den Upload-Puffer, die Uploads zur Grafikkarte, die Umwandlungsdurchgänge auf der Grafikkarte, die Bilder, die der Prozessor umgewandelt hat, und die Änderung des Videospeichers beim Öffnen des Videos. Die Änderung des Videospeichers wird nur bei NVIDIA- und AMD-Treibern gefüllt, sonst steht dort nicht gemessen. Upload-Zeiten erscheinen als Median, 95. und 99. Perzentil und schlechtester Wert der letzten 120 Bilder.

Zero Copy ist nicht gebaut. Normalerweise wird ein Bild eines Hardware-Decoders über den Arbeitsspeicher kopiert. Die Oberfläche sagt das ("Jedes Bild wird über den Arbeitsspeicher kopiert, einen Zero-Copy-Weg gibt es nicht."), und keine Zahl darin heißt Zero Copy. Mit einem Hardware-Decoder kostet das eine Kopie des NV12- oder P010-Bildes, etwa 3 MB bei 1080p und 12 MB bei 4K mit 8 Bit, und einen Upload.

Unter Windows gibt es eine experimentelle Option in Einstellungen, Leistung, Videowiedergabe: **Hardware-Bilder auf der Grafikkarte halten (experimentell)**. Sie ist anfangs aus. Ist sie an, wird ein 8-Bit-Bild, das der Direct3D-11-Decoder einer NVIDIA-Karte decodiert, auf der Karte in Farben umgerechnet und dort in OpenGL kopiert, ohne den Weg über den Arbeitsspeicher. Dafür muss die decodierende Karte auch die zeichnende sein. Eine Kopie innerhalb der Karte bleibt, deshalb zeigt der Tooltip Kopierweg gpu-interop, Kopien pro Bild 1.0, Kopien innerhalb der Grafikkarte und Bilder, die auf der Grafikkarte geblieben sind, und sagt, dass das kein Zero Copy ist. 10-Bit-Videos, AMD- und Intel-Karten, Linux, Videos mit Alphakanal und Videos mit Optical Flow bleiben bei der Kopie über den Arbeitsspeicher. Geht etwas schief, kehrt das Video zur Kopie über den Arbeitsspeicher zurück, und der Tooltip nennt den Grund unter Warum wieder über den Arbeitsspeicher kopiert wird. Wenn du die Option umschaltest, werden die laufenden Videos neu geöffnet.

> Hinweis: Das Halten der Bilder auf der Grafikkarte wurde ohne Windows-Computer und ohne NVIDIA-Karte gebaut. Es ist nie gelaufen. Spiele deine Videos vor einer Show einmal mit und einmal ohne die Option und vergleiche die Bilder.

> Hinweis: Die Zähler und die Wege wurden unter Linux mit Software-Rendering und ohne Hardware-Decoder geprüft. Die Zahlen eines Hardware-Decoders, der Abgleich zweier echter Karten und die Änderung des Videospeichers wurden nie an einer echten Grafikkarte genommen. Wenn du ein Problem mit einem Video meldest, füge den Text von Bericht über den Videoweg kopieren bei.

## Videospeicher und das Budget {#video-memory}

Jedes Video braucht Videospeicher (VRAM) auf der Grafikkarte, und eine Show mit vielen Layern kann ihn aufbrauchen. Wie viel ein Video belegt, hängt davon ab, wie es auf den Bildschirm kommt. Ein Bild mit 1920 x 1080 belegt als einfaches RGBA 8,3 MB (4 Byte pro Pixel), als HAP etwa 1,0 MB (0,5 Byte pro Pixel) und als HAP Alpha oder HAP Q etwa 2,1 MB (1 Byte pro Pixel). Der Video-Monitor unter Einstellungen, Leistung, Videos rechnet die Farbebenen und den Upload-Puffer dazu, die neben dem Bild existieren. Das sind die Schätzungen, die er in der Testumgebung zeigte (Software-Rendering, die Schätzung wird aus den Größen der Texturen gezählt, die NyrexVJ anlegt):

| Video | Geschätzter Videospeicher |
| --- | --- |
| H.264, 1080p | 13,8 MB |
| 4 Videos H.264, 1080p | 55,4 MB |
| H.264, 4K | 31,6 MB |
| HAP, 1080p | 2,0 MB |
| HAP Alpha oder HAP Q, 1080p | 4,0 MB |
| HAP, 4K | 7,9 MB |

Der Monitor teilt den Speicher jedes Videos in Bilder, Farbebenen, Komprimiert (HAP) und Upload-Puffer auf. Die Zahl ist eine Schätzung. Sie enthält nicht, was der Treiber von sich aus dazurechnet, und nicht die Bilder in einem Hardware-Decoder, und sie zählt die Upload-Puffer als Videospeicher, obwohl Treiber sie oft im normalen Arbeitsspeicher halten.

Unter Einstellungen, Leistung gibt es Speicherbudget (0 = aus), das am Anfang aus ist. Mit einem Budget werden Clips, die nicht spielen, entladen, wenn die Schätzung darüber liegt: zuerst vorbereitete Videos, dann Bilder, dann 3D-Szenen. Ein Clip, der spielt, wird nie entladen. Das Budget zählt nur, was NyrexVJ belegt hat, und sieht andere Programme wie VRChat nicht. Wie es funktioniert und was die Warnungen bedeuten, steht unter [Grafikspeicher und Warnungen](#performance/perf-memory).

Wenn der Videospeicher knapp ist, helfen diese Dinge:

- Nimm HAP. Es braucht einen Bruchteil des Speichers, und vier HAP-Videos in 1080p brauchen weniger als ein H.264-Video.
- Schalte Nächsten Clip jedes Layers vorbereiten aus. Es hält etwa 14,5 MB für jeden vorbereiteten 1080p-Clip.
- Schalte Videofarben auf der Grafikkarte umrechnen aus. Dann rechnet der Prozessor um, und die Grafikkarte hält nur das Bild. Das spart Speicher und kostet Prozessorzeit.
- Senke die Layer-Auflösung, siehe [Renderqualität](#performance/perf-quality).

> Hinweis: Die Zahlen oben stammen von einem Testcomputer mit Software-Rendering. Auf einer echten Grafikkarte entscheidet der Treiber, wie viel Speicher wirklich belegt wird. Nur NVIDIA- und AMD-Treiber melden eigene Zahlen, und die Seite Leistung zeigt sie, wenn es sie gibt.

## Wenn eine Datei nicht lädt oder beschädigt ist {#video-failures}

Eine schlechte Datei stoppt nie die Show. Ein Clip, der nicht spielen kann, zeigt nichts, und das Programm sagt, warum. Das Clip-Fenster zeigt "Laden fehlgeschlagen" mit einem Text, und der Tooltip des Bibliothekseintrags zeigt dasselbe. Erneut versuchen lädt die Datei noch einmal. Die Texte von Laden fehlgeschlagen sind in beiden Oberflächensprachen auf Englisch.

| Was du siehst | Was es bedeutet | Was du tun kannst |
| --- | --- | --- |
| Die Zelle zeigt Datei fehlt | Die Datei des Clips liegt nicht im Medienordner. Der Clip und die Einstellungen seiner Zellen bleiben erhalten, und das Abspielen der Zelle tut nichts | Leg eine Datei mit demselben Namen zurück. NyrexVJ schaut alle 10 Sekunden nach. Oder verknüpfe eine Datei in der Medienverwaltung, siehe [Medienverwaltung](#video/media-manager) |
| "FFmpeg is not available" | Die FFmpeg-Bibliotheken fehlen | Richte FFmpeg ein, siehe [FFmpeg](#video/ffmpeg) |
| "the video file cannot be opened" oder "the video has no readable streams" | Die Datei ist leer, hat ihren Index verloren oder ist keine Datei, die FFmpeg öffnen kann | Kopiere oder exportiere die Datei neu |
| "the file contains no video picture" | Die Datei hat keine Videospur, sie hat zum Beispiel nur Ton | Nimm einen Audioclip oder exportiere das Video neu |
| "this FFmpeg has no decoder for" und ein Codec-Name | Dein FFmpeg-Build kann diesen Codec nicht decodieren | Exportiere das Video als HAP oder H.264, oder nimm ein FFmpeg-Build mit dem Decoder |
| "the video size is not supported" | Das Video ist an einer Seite größer als 16384 Pixel | Exportiere es kleiner |
| "the file is cut short or damaged, no picture could be read" | Die Datei endet vor ihrem ersten Bild, zum Beispiel eine Kopie, die auf halbem Weg stehen blieb, oder ein Download, der nicht fertig wurde. Bei Hardware-Decodierung wird zuerst der Prozessor-Decoder gefragt und sagt dasselbe | Kopiere die Datei noch einmal vollständig |
| Der Video-Monitor sagt "die Datei ist abgeschnitten oder beschädigt, nur ein Teil lässt sich lesen" | Die Datei gibt einige Bilder und endet dann zu früh. Der Clip spielt, was da ist, und läuft darüber in einer Schleife | Kopiere die Datei noch einmal vollständig |

So beurteilt NyrexVJ eine Datei: Eine Datei, die gar kein Bild gibt, stoppt den Clip sofort, der Layer zeigt nichts, und das Protokoll hat eine Zeile mit der Datei und dem letzten Lesefehler von FFmpeg. Eine Datei, die einige Bilder gibt, gilt als abgeschnitten, wenn ihr letztes Bild mehr als 0,15 Sekunden, drei Bilder oder 5 Prozent des Videos hinter der Länge liegt, die die Datei angibt. Gibt ein ganzer Durchlauf durch die Datei kein Bild, zum Beispiel weil ein Laufwerk verschwunden ist, wird der Clip nicht gestoppt. Der Hinweis erscheint, und der Decoder schaut etwa alle 50 Millisekunden noch einmal nach, der Clip läuft also weiter, wenn die Datei wieder lesbar ist. Während ein Clip rückwärts spielt oder an seinem Endpunkt endet, wird nichts beurteilt. Eine vollständige Datei wird nie gemeldet.

Spielt ein Video, ruckelt aber, schau in den Video-Monitor unter Einstellungen, Leistung, Videos. Verworfen zählt Bilder, die übersprungen wurden, um mitzuhalten, und Zu spät zählt Bilder, die nicht rechtzeitig fertig waren. Die üblichen Abhilfen sind eine HAP-Version der Datei, eine Grafikkarte, die decodiert, siehe [Den Video-Decoder wählen](#video/decoder), oder ein kleineres Video.

> Tipp: Spiele vor einer Show jedes Video einmal ganz auf dem Computer ab, der die Show fährt. Eine Datei auf einem USB-Stick oder einem Netzlaufwerk kann erst scheitern, wenn das Laufwerk langsam oder getrennt ist. Kopiere die Dateien auf den Computer oder benutze Sammeln in der Medienverwaltung.

## Flüssigere Bewegung mit optischem Fluss {#video-flow}

Ein Video mit 30 Bildern pro Sekunde zeigt auf einem 60-Hz-Ausgang jedes Bild zweimal, und Zeitlupe zeigt jedes Bild viele Frames lang. Der optische Fluss misst, wie sich das Bild zwischen zwei Videobildern bewegt, und kann damit die Bilder dazwischen zeichnen. Er ist experimentell und standardmäßig aus. Solange er aus ist, laufen die Videos genau wie vorher, und es wird nichts Zusätzliches angelegt.

Öffne Einstellungen, Leistung, Optischer Fluss (experimentell) und wähle einen Modus:

- Bilder dazwischenrechnen erzeugt ein neues Bild für die Zeit zwischen zwei echten Bildern. Ein Clip mit 30 Bildern pro Sekunde läuft dann auf einem 60-Hz-Ausgang flüssig, und ein Clip mit Tempo 0,5 zeigt neue Bilder, statt jedes zu wiederholen.
- Bewegungsunschärfe zieht das Bild entlang seiner Bewegung. Verschluss (%) sagt, wie lange der virtuelle Verschluss offen ist: 0 gibt keine Unschärfe, 100 verschmiert über die ganze Zeit zwischen zwei Bildern. Der Standard ist 50.
- Bewegungsvektoren anzeigen zeichnet die gemessene Bewegung als Farbe. Das ist nur zum Prüfen gedacht, was die Analyse sieht.

Qualität wählt Schnell, Ausgewogen (der Standard) oder Fein. Der Prozessor betrachtet in einem eigenen Thread eine kleine Kopie des Bildes: bei Schnell etwa 160 Pixel breit, bei Ausgewogen 240 und bei Fein 360. Feinere Stufen finden kleine und schnelle Bewegungen besser, brauchen aber mehr Zeit. Kommt die Analyse nicht hinterher, wechselt sie von selbst auf die nächstniedrigere Stufe und schaltet sich auf der niedrigsten für dieses Video ab. Grafikspeicher-Grenze (MB) ist, wie viel Grafikspeicher alle Videos zusammen dafür belegen dürfen. Sie ist standardmäßig 256 und lässt sich von 32 bis 2048 einstellen. Ein Video, das mehr bräuchte, wird ohne optischen Fluss gezeigt und nennt den Grund.

Die Liste unter den Einstellungen zeigt jedes laufende Video mit seinem Zustand, seiner Qualitätsstufe, der Analysezeit, den erzeugten und gehaltenen Bildern und seinem Speicher, und darüber, wie viel von der Grenze belegt ist. Wird ein Video normal gezeigt, nennt die Zeile Grund den Grund, zum Beispiel dass es rückwärts läuft oder dass die Speichergrenze zu klein ist.

Was du erwarten kannst:

- Ein Bild, das genau auf einem echten Bild liegt, ist dieses Bild, unverändert. Nur die Bilder dazwischen sind neu.
- Ein harter Schnitt bleibt ein Schnitt: Das aktuelle Bild wird über ihn hinweg gehalten. Eine schnelle Abblende auf Schwarz kann als Schnitt gelesen werden und hält dann das Bild ebenfalls. Das Kästchen Schnelle Blenden und Belichtungswechsel nicht als Szenenschnitt werten (standardmäßig aus) lässt die Analyse ein zweites Mal mit angeglichener Helligkeit der beiden Bilder schauen, sodass eine Blende, ein Blitz oder ein Belichtungssprung die Bewegung behält. Ein echter Schnitt auf ein anderes Bild bleibt ein Schnitt. Das wurde nur mit erzeugten Bildern ausprobiert.
- Wo sich die Bewegung nicht gut messen lässt, zum Beispiel am Rand eines bewegten Objekts vor anderem Hintergrund, fällt das Ergebnis auf das näherliegende echte Bild zurück, und ein weicher Hof kann zu sehen sein.
- Rückwärtswiedergabe, komprimierte Quellen wie direkt hochgeladene HAP-Videos und Lücken in den Bildzeiten eines Videos mit wechselnder Bildrate werden wie vorher gezeigt.
- Der optische Fluss wurde nur mit erzeugten Clips und Software-Rendering getestet. Probiere ihn mit deinen eigenen Clips und deiner eigenen Grafikkarte aus, bevor du dich in einer Show darauf verlässt, und behalte den Video-Monitor daneben im Auge.

## Eine Person ausschneiden {#person-cutout}

NyrexVJ kann Personen in einem Live-Kamerabild finden und daraus ausschneiden. Das ist experimentell und standardmäßig aus. Solange es aus ist, läuft nichts und wird nichts angelegt: kein Thread, kein Modell, kein Download. Du schaltest es unter Einstellungen, Leistung, Personenerkennung (experimentell) ein. Die Maske entsteht aus einem Live-Eingang, also einer Kamera, einer NDI-Quelle oder einem Netzwerk-Stream. Eine Videodatei oder ein Bild-Clip kann nicht die Quelle sein. Alle Einstellungen stehen unter [Personen im Kamerabild finden](#live-sources/person-detection). Das ist wichtig für das Bild:

- Hintergrund-Differenz (ohne Modell) ist das Verfahren, das benutzt wird, sobald die Erkennung an ist. Es lernt in den ersten Momenten, wie die leere Szene aussieht, und nennt alles, was abweicht, eine Person. Es braucht eine Kamera, die sich nicht bewegt. Nichts wird heruntergeladen.
- KI-Modell (einmaliger Download nötig) benutzt das kleine Netz U2-Net-P. Es braucht keine leere Szene und funktioniert auch, wenn sich jemand vor einem wechselnden Hintergrund bewegt. Es markiert aber die auffälligsten Objekte, nicht nur Personen. Ein Stuhl oder eine Pflanze vor der Kamera kann markiert werden, eine kleine oder entfernte Person kann übersehen werden, und Haare und feine Kanten sind grob.
- Die Datei des Modells gehört nicht zu NyrexVJ. Sie ist 4,4 MB groß und hat die Lizenz Apache-2.0. Die Seite zeigt ihre Quelle, Lizenz und Größe, und nichts wird heruntergeladen, bis du Ich bin einverstanden, dass NyrexVJ sich einmal mit github.com verbindet, um diese Datei herunterzuladen ankreuzt und Modell herunterladen drückst. NyrexVJ prüft dann die Größe und eine feste Prüfsumme und entfernt eine Datei, die nicht passt. Von deinem Computer wird nichts gesendet. Du kannst die Datei auch selbst in den Modellordner legen, Modellordner anzeigen öffnet ihn.
- Der Effekt Person Key legt die Person auf einen Hintergrund. Der Bereich außerhalb ist ein Hintergrund und nicht transparent. Der Effekt Person Cutout schreibt die Maske in das Alpha des Layers: Der Layer ist nur dort sichtbar, wo die Person ist, und die Layer darunter scheinen überall sonst durch. Weichheit verbreitert die Kante, und Invertieren zeigt den Layer überall außer dort, wo die Person ist.

Die Analyse läuft auf dem Prozessor in einem eigenen Thread. Mit Hintergrund-Differenz dauerte eine Analyse auf dem Testcomputer zwischen 0,16 ms (Schnell) und 1,96 ms (Fein). Das KI-Modell braucht dort etwa 150 ms pro Analyse, es läuft also höchstens 5-mal pro Sekunde, und die Maske ist bis zu etwa eine Fünftelsekunde alt. Eine schnell bewegte Person zieht einen Schweif hinter sich her. Ist der Computer zu langsam, senkt NyrexVJ Qualität und Rate, und mit dem KI-Modell fällt es auf Hintergrund-Differenz zurück und sagt das auf der Seite. Die Maske bleibt klein und braucht ein paar Kilobyte Grafikspeicher.

> Warnung: Die Maske folgt dem Kamerabild, so wie es hereinkommt. Skaliert, verschiebt oder dreht ein Layer den Kamera-Clip, folgt die Maske nicht, benutze Person Cutout also auf einem unskalierten Kamera-Layer. Die Personenerkennung wurde mit computererzeugten Bildern und Software-Rendering auf einem Linux-Computer ausprobiert. Mit einer echten Kamera, unter Windows, auf einer echten Grafikkarte oder neben VRChat wurde sie nicht ausprobiert.

## Kameras, Capture-Karten und Streams {#capture-clips}

Kameras, Capture-Karten, NDI, Spout und Netzwerk-Streams sind keine Dateien und werden hier deshalb nicht beschrieben. Es sind Clips, die ein Live-Bild zeigen, und sie haben ein eigenes Kapitel: [Kameras und Capture-Karten](#live-sources/cameras), [Netzwerk-Streams: RTSP, SRT und UDP](#live-sources/network-streams), [NDI-Eingang](#live-sources/ndi-input) und [Spout-Eingang](#live-sources/spout-input). Kameras und Streams brauchen ebenfalls die FFmpeg-Bibliotheken, siehe [FFmpeg](#video/ffmpeg). Der Bericht über den Videoweg und die Zahlen zum Videospeicher in diesem Kapitel gelten nur für Videodateien.
# Deine eigenen Shader {#shaders}

Ein Shader ist ein kleines Programm, das die Grafikkarte für jeden Pixel des Bildes ausführt. In NyrexVJ kann eine Shader-Datei ein Clip, ein Effekt oder ein Deck-Übergang werden. Dieses Kapitel zeigt, wohin die Dateien gehören, welche Namen ein Shader benutzen kann, was die zusätzlichen Zeilen tun, wie ISF-Dateien gelesen werden, wie der Shader-Editor arbeitet und was schiefgehen kann.

## Einen Shader-Clip machen {#shader-clip}

Jeder Fragment-Shader kann ein Clip werden. Leg eine `.glsl`-, `.frag`- oder `.fs`-Datei in den Ordner shaders oder zieh die Datei auf das Fenster. Sie erscheint in der Bibliothek als Shader: Dateiname unter dem Filter Shader.

NyrexVJ sieht einmal pro Sekunde in den Ordner. Eine gespeicherte Änderung lädt den Shader neu, während er läuft, du kannst die Datei also in jedem Texteditor bearbeiten. Lässt sich der Shader nicht kompilieren, bleibt der Clip dunkel, und das Clip-Fenster zeigt die Meldung in Rot, mit der Zeilennummer ab der ersten Zeile deiner Datei. Nur der Shader-Editor behält ein letztes funktionierendes Bild, siehe unten. Bibliothek, Beispiel-Shader erstellen schreibt einen kleinen Shader als Ausgangspunkt.

## Einen Shader Schritt für Schritt schreiben {#shader-writing}

Dieser Abschnitt führt dich durch einen ersten eigenen Shader. Du brauchst keine Programmiererfahrung, nur etwas Geduld mit Klammern und Semikolons.

1. Öffne Creator, Shader-Editor und drücke Neu. Wähle die Vorlage Starter mit Reglern. Jeder neue Shader beginnt mit einem Kopf wie diesem:

   ```glsl
   #pragma nyrexvj name "Mein erster Shader"
   #pragma nyrexvj author "NyrexFur"
   #pragma nyrexvj info "Ringe, die mit dem Beat pulsieren"
   #pragma nyrexvj category "Abstrakt"
   ```

   Autor und Info stehen im Clip-Fenster des Clips, und der Shader-Editor zeigt alle vier über dem Text. Alle vier Zeilen sind freiwillig. Info-Kopf hinzufügen im Editor setzt sie über eine ältere Datei.

2. Unter dem Kopf kommt das Programm. Ein Shader im NyrexVJ-Stil hat eine Funktion `void main()`, die für jeden Bildpunkt einmal läuft und `fragColor` setzen muss, die Farbe dieses Punkts als Rot, Grün, Blau und Alpha von 0 bis 1:

   ```glsl
   void main() {
       vec2 p = centered();
       float ring = ss(0.02, 0.0, abs(length(p) - 0.5));
       fragColor = vec4(vec3(ring), 1.0);
   }
   ```

   `centered()` gibt die Position des Punkts mit 0 in der Mitte, `length(p)` seinen Abstand von der Mitte und `ss` eine weiche Kante. Das Ergebnis ist ein weißer Ring.

3. Lass ihn mit der Musik gehen. `uBeat` zählt die Schläge, `fract(uBeat)` geht innerhalb eines Schlags von 0 bis 1, und `uAudio.x` ist der Bass:

   ```glsl
       float radius = 0.3 + 0.2 * fract(uBeat) + 0.2 * uAudio.x;
       float ring = ss(0.02, 0.0, abs(length(p) - radius));
   ```

4. Gib ihm Farbe. `pal(t)` gibt eine Farbe aus der Palette des Layers, der Clip folgt also Farbe A, Farbe B und Regenbogen des Layers:

   ```glsl
       fragColor = vec4(pal(length(p) + uTime * 0.1) * ring, 1.0);
   ```

5. Füge Regler hinzu. Eine Zeile `#pragma nyrexvj param width float "Width" 0.005 0.1 0.02` macht einen Schieber namens Width von 0.005 bis 0.1, der bei 0.02 beginnt; im Code schreibst du einfach `width`. Die Regler stehen im Clip-Fenster und lassen sich per MIDI, OSC, Zeitleiste und Dashboard bewegen. Siehe [Regler für deinen Shader](#shaders/shader-controls).

6. Speichere. Die Datei kommt in den Shader-Ordner, und der Clip erscheint unter seinem Namen in der Bibliothek. Zieh ihn auf eine Zelle und spiele ihn ab.

Der Editor markiert jeden Fehler in seiner Zeile. Die häufigsten sind ein fehlendes Semikolon am Zeilenende, `1`, wo eine Kommazahl gebraucht wird (schreib `1.0`), und ein `vec2`, das mit einem `vec3` gemischt wird. Das Menü Referenz listet jeden Namen, den du benutzen kannst, mit einer kurzen Erklärung, und ein Klick setzt den Namen in deinen Code.

Die Vorlagen sind ein guter zweiter Schritt: Neon-Tunnel (3D) und Raymarching-Formen (3D) zeigen 3D mit Ray Marching, Transparenter Hintergrund zeigt, wie man Alpha schreibt, Zwei Durchgänge mit Puffer zeigt einen Puffer, der das letzte Bild behält, und Shadertoy-Stil zeigt, wie man einen Shader von Shadertoy einfügt.

## Der Shader-Ordner {#shader-folder}

- Bibliothek, Shader-Ordner öffnen öffnet ihn. Es ist der Ordner `shaders` im Datenordner von NyrexVJ, siehe [Dateien und der Datenordner](#files/data-where). Benutzt werden Dateien mit der Endung `.glsl`, `.frag` oder `.fs`, bis zu 128 Stück und je bis zu 256 KiB. Eine ISF-Datei wird an ihrem Kopf erkannt und funktioniert aus demselben Ordner.
- Eine Datei, die du auf das NyrexVJ-Fenster ziehst, wird in den Ordner kopiert.
- Eine neue Datei erscheint in der Bibliothek, eine gespeicherte Änderung lädt den Shader und sein Vorschaubild neu, und eine gelöschte Datei bleibt in der Liste mit dem Hinweis, dass die Datei fehlt.
- Presets und Sessions merken sich einen Shader-Clip über seinen Dateinamen.
- Zeilen, die mit `#version` beginnen, werden entfernt, eine Datei darf also ihre eigene behalten. Zeichen außerhalb von einfachem ASCII werden vor dem Kompilieren durch Leerzeichen ersetzt, Umlaute in Kommentaren sind also in Ordnung.

Eine Datei, die weder `void main()` noch `mainImage` hat, größer als 256 KiB ist oder keine Textdatei ist, steht mit einer Meldung in der Liste, die das sagt.

## Zwei Stile {#shader-styles}

Eine Datei mit `void main()` ist ein Shader im NyrexVJ-Stil, eine Datei mit einer `mainImage`-Funktion und ohne `void main()` ist ein Shader im Shadertoy-Stil. NyrexVJ erkennt das selbst. Im NyrexVJ-Stil schreibst du `void main()` und setzt `fragColor`. Diese Namen sind sofort nutzbar, du musst nichts deklarieren:

| Name | Was es ist |
| --- | --- |
| `vUv` | Die Position im Bild, von 0 bis 1. |
| `uRes` | Die Größe des Bildes in Pixeln. |
| `centered()` | Die Position von etwa -1 bis 1 mit dem richtigen Seitenverhältnis. Sie folgt dem Regler Skalierung. |
| `uTime` | Die Zeit in Sekunden. Sie folgt Geschwindigkeit und Pause des Layers. |
| `uBeat`, `uBpm` | Der Beat-Zähler und das Tempo. |
| `uColorA`, `uColorB`, `uRainbow` | Die Farben des Layers. `duo(t)` mischt die beiden Farben, `pal(t)` liefert die Palette (den Regenbogen, wenn er an ist) und `rainbow(t)` den Regenbogen. |
| `uAudio`, `uKick` | Ein `vec4` mit Bass, Mitten, Höhen und Pegel, je von 0 bis 1, und der Kick. |
| `spec(x)`, `wave(x)` | Das Spektrum bei x von 0 bis 1 und die Wellenform von -1 bis 1. |
| `PI`, `hash21`, `h22`, `vnoise`, `fbm`, `ss`, `rot`, `sdBox` | Helfer. `ss` ist ein Smoothstep, der bei gleichen Kanten sicher ist. |

Gib deiner eigenen Funktion oder Variablen keinen dieser Namen, der Compiler meldet sonst eine Neudefinition.

Im Shadertoy-Stil fügst du die `mainImage(out vec4 fragColor, in vec2 fragCoord)` eines Shadertoy-Shaders unverändert ein. Verfügbar sind `iResolution`, `iTime`, `iFrame`, `iTimeDelta`, `iSampleRate`, `iMouse` (immer null) und `iDate` (ein fester Wert). `iChannel0` ist das Audio: `texture(iChannel0, vec2(x, 0.25))` ist das Spektrum und `vec2(x, 0.75)` die Wellenform, genau wie der Soundeingang von Shadertoy. Die NyrexVJ-Namen `uBeat`, `uBpm`, `uColorA`, `uColorB`, `uAudio` und `uKick` funktionieren auch, die Hilfsfunktionen aber nicht. Der Regler Skalierung zoomt um die Mitte des Bildes. Ohne eine `#pragma nyrexvj`-Zeile wird `iFrame` aus der Zeit berechnet (`int(iTime * 60.0)`), `iTimeDelta` ist fest 1/60 und die Ausgabe ist deckend, das Alpha, das du schreibst, wird also ignoriert. Die Datei `docs/shaders/spiral_shadertoy.glsl` ist ein Beispiel.

Die vollständige Liste der Namen, Helfer und Grenzen steht im Dokument docs/SHADERS.md des Projekts.

## Transparenz und mehrere Durchgänge {#shader-passes}

Eine Zeile, die mit `#pragma nyrexvj` beginnt, schaltet eine Datei auf das um, was das Programm Shader 2.0 nennt. Eine Datei ohne so eine Zeile verhält sich genau wie immer, jeder alte Shader, jedes Preset und jede Session sieht also aus wie vorher. Die Zeile wird vor dem Kompilieren entfernt, und die Zeilennummern bleiben gleich. Die Wörter dahinter unterscheiden nicht zwischen Groß- und Kleinschreibung, und eine Zeile in einem Kommentar wird ignoriert. Eine falsch geschriebene Zeile ist ein Fehler mit ihrer Zeilennummer, ein Tippfehler schaltet also nicht stillschweigend eine Funktion ab.

`#pragma nyrexvj alpha` macht den Clip dort transparent, wo das Alpha, das du schreibst, unter 1 liegt. Schreib die Farbe unverändert, NyrexVJ multipliziert sie. Abschnitte namens `buffer a` bis `buffer d`, `image` und `channel` machen die Datei zu einem Multipass-Shader mit Feedback, wie bei Shadertoy. Das sind alle Zeilen:

| Zeile | Was sie tut |
| --- | --- |
| `#pragma nyrexvj alpha` | Macht den Clip transparent. Schreib `alpha premultiplied` für einen Shader, der die Farbe selbst mit dem Alpha multipliziert. Überall in der Datei, in beiden Stilen. |
| `#pragma nyrexvj common` | Code, der vor jeden Durchgang gesetzt wird. Code vor der ersten Abschnittszeile zählt als gemeinsamer Code. |
| `#pragma nyrexvj buffer a` bis `d` | Ein Puffer-Durchgang. Ein optionales `scale 0.25` bis `1` zeichnet ihn kleiner als das Bild. Jeder Durchgang hat sein eigenes `mainImage` oder `void main`, und alle Abschnitte einer Datei benutzen denselben Stil. |
| `#pragma nyrexvj image` | Das Bild, das gezeigt wird. Es wird gebraucht, sobald eine Datei Abschnitte hat. |
| `#pragma nyrexvj channel N source` | In einem Puffer- oder Bild-Abschnitt: was `iChannelN` (N von 0 bis 3) liest. |
| `#pragma nyrexvj plain` | Die Datei bekommt die Deklarationen der Namen, aber nicht die Hilfsfunktionen des NyrexVJ-Stils. Für Code, der eigene Helfer mit denselben Namen mitbringt. |
| `#pragma nyrexvj param name kind "Label" ...` | Ein Regler für den Shader, siehe [Regler für deinen Shader](#shaders/shader-controls). |
| `#pragma nyrexvj filter` | Die Datei ist ein Effekt, siehe [Bildfilter](#shaders/shader-filters). |
| `#pragma nyrexvj transition` | Die Datei ist ein Deck-Übergang, siehe [Übergänge als Shader-Dateien](#shaders/shader-transitions). |

Ein Kanal liest eine dieser Quellen: `audio` (der Standard für Kanal 0, Spektrum und Wellenform wie oben), `picture` (nur in einem Filter), `buffer a` bis `buffer d`, `media "Image: name"` oder `media "Video: name"` (ein Bild oder ein Video der Bibliothek, über seinen Clip-Namen oder nur seinen Dateinamen) oder `none` (transparentes Schwarz). Nach der Quelle kannst du `nearest` oder `linear` (Standard ist linear) und `clamp` oder `repeat` (Standard ist clamp) anfügen.

Die Durchgänge laufen einmal pro Bild in der Reihenfolge Buffer A, B, C, D und dann Image, wie bei Shadertoy. Ein Durchgang, der einen Puffer liest, der in diesem Bild schon gezeichnet wurde, sieht das neue Bild. Ein Durchgang, der sich selbst oder einen späteren Puffer liest, sieht das Bild des vorigen Frames. Puffer halten Farbe als 16-Bit-Fließkommazahl, Werte über 1 und unter 0 bleiben also von Bild zu Bild erhalten.

- `iResolution` ist die Größe des Durchgangs, in dem du bist, `iChannelResolution[N]` die Größe dessen, was Kanal N liest, und `iChannelTime[N]` die Shader-Zeit. Im NyrexVJ-Stil heißen dieselben Namen `uChannel0` bis `uChannel3`, `uChannelRes[4]`, `uChannelTime[4]`, `uFrame` und `uDelta`.
- `iFrame` zählt die Bilder, die dieser Shader seit dem Start gezeichnet hat, und `iTimeDelta` ist der Schritt der Shader-Zeit (er folgt der Geschwindigkeit und ist bei Pause null). Ein Trigger, ein Deck-Wechsel und ein Layer, der kurz versteckt war, starten die Puffer neu, sie werden auf transparentes Schwarz gelöscht, und `iFrame`.
- Skalierung zoomt nur den Bild-Durchgang, die Puffer behalten ihren eigenen Bildschirmraum.
- Ein Video, das als Kanal benutzt wird, wird mit der Shader-Zeit gezeichnet. Spiel dasselbe Video nicht gleichzeitig in einem Layer, denn beide würden das Video an verschiedene Positionen ziehen.

Grenzen mehrerer Durchgänge:

- Eine Datei kann bis zu 4 Puffer, 4 Kanäle pro Durchgang und 4 verschiedene Bilder oder Videos haben.
- Puffer brauchen Grafikspeicher. Jeder Puffer besteht aus zwei Bildern (dem aktuellen und dem vorigen) mit 8 Byte pro Pixel, 4 Puffer bei 1920 x 1080 brauchen also etwa 133 MB für jeden Layer, der so einen Shader zeigt. Alle Shader-Puffer zusammen bleiben innerhalb eines Budgets von 512 MiB. Passt ein neuer Puffer nicht hinein, läuft er kleiner, bis zu einem Viertel der Größe, und das Clip-Fenster sagt es. Passt auch das nicht, bleibt der Layer transparent, das Clip-Fenster zeigt den Grund und die anderen Layer laufen weiter.
- Puffer werden freigegeben, wenn der Shader 240 Bilder lang nicht gezeichnet wurde (etwa vier Sekunden bei 60 Bildern pro Sekunde), bei einem Neuladen und wenn sich die Bildgröße ändert. Einstellungen, Leistung zeigt den Speicher, den sie belegen, in der Zeile Shader-Puffer.
- Ein Fehler in einem Durchgang wird mit dem Namen des Durchgangs (`Buffer B:`) und der Zeilennummer deiner Datei gemeldet.

Nicht unterstützt: Maus- und Tastatureingabe, Webcam, Cubemaps und 3D-Texturen, Mipmap-Abtastung, Sound-Shader und Live-Eingänge (NDI, Kamera, Spout) als Kanal.

## ISF-Dateien {#isf}

ISF-Dateien, das Format von VDMX und anderen mit einem Kopf zwischen `/*{` und `}*/`, werden aus demselben Ordner gelesen. Eine Datei mit einem Eingang `inputImage` wird zu einem Effekt namens ISF: Dateiname. Jede andere ISF-Datei wird zu einem Clip. Die Eingänge der Datei erscheinen als Regler im Clip-Fenster oder als die vier Regler des Effekts. Eine ISF-Datei mit den Eingängen `startImage` und `endImage` ist ein Deck-Übergang und erscheint in der Übergangsliste (siehe [Eigene Übergänge](#decks/custom-transitions)). Was eine ISF-Datei nicht kann, wie Vertex-Shader und Audio-Eingänge, steht im Clip-Fenster.

NyrexVJ macht aus einer ISF-Datei denselben Plan wie aus einer Shader-2.0-Datei (Puffer, Kanäle, Regler) und führt sie mit demselben Code aus, das Speicher-Budget, die Freigabe der Puffer, das Neuladen, die Fehler und die Vorschaubilder verhalten sich also gleich. So geht das Programm mit den Teilen des Formats um:

| In der ISF-Datei | Was NyrexVJ tut |
| --- | --- |
| `DESCRIPTION`, `CREDIT`, `CATEGORIES`, `ISFVSN` | Werden im Clip-Fenster unter der Art des Clips gezeigt. |
| Eingang `float` | Ein Regler. Ein Standardwert außerhalb des Bereichs wird in den Bereich gesetzt, und das Clip-Fenster sagt es. |
| Eingang `long` (`VALUES`, `LABELS`) | Ein Menü. `VALUES` enthält die Zahlen, die der Shader als `int` bekommt. |
| Eingang `bool` | Ein Schalter. |
| Eingang `event` | Ein Schalter. Das Programm löst ihn nie als Impuls aus, und das Clip-Fenster sagt es. |
| Eingang `point2D` | Zwei Regler. Ohne `MAX` gilt der Bereich 0 bis 1920 mal 0 bis 1080. |
| Eingang `color` | Eine Farbe mit Alpha. |
| Eingang `image` namens `inputImage` | Das Bild, auf dem der Filter arbeitet. |
| `IMPORTED` | Ein Bild aus der Bibliothek, gefunden über den Dateinamen ohne Endung (als `Image: name`). Kopiere das Bild unter diesem Namen in den Medienordner. |
| `PASSES` mit `TARGET` | Die Ziele werden in der Reihenfolge der Datei zu den Puffern A bis D. Puffer bleiben immer zwischen den Bildern erhalten und sind immer 16-Bit-Fließkomma, `PERSISTENT` und `FLOAT` brauchen also keine Einstellung. Der letzte Durchgang hat kein `TARGET` und ist das Bild, das gezeigt wird. |
| `WIDTH`, `HEIGHT` eines Durchgangs | Berechnet aus `$WIDTH`, `$HEIGHT` und den Namen von Float-Eingängen mit `+ - * /`, Klammern, `floor`, `ceil`, `round`, `abs`, `min` und `max`. Ein fester Anteil des Bildes (zum Beispiel `$WIDTH/2`) wird zur Skalierung des Puffers, von einem Viertel bis zur vollen Größe. |
| `PASSINDEX`, `TIME`, `TIMEDELTA`, `FRAMEINDEX`, `RENDERSIZE`, `isf_FragNormCoord`, `IMG_PIXEL`, `IMG_NORM_PIXEL`, `IMG_THIS_PIXEL`, `IMG_THIS_NORM_PIXEL`, `IMG_SIZE`, `texture2D`, `gl_FragColor` | Unterstützt. `TIME` ist die Shader-Zeit, die Geschwindigkeit und Pause folgt. Das Alpha von `gl_FragColor` wird als gerades Alpha benutzt. |

Was nicht unterstützt wird und was stattdessen passiert:

- **Vertex-Shader und altes OpenGL.** Nur der Fragment-Teil wird gelesen, und NyrexVJ benutzt OpenGL 3.3. Eine Datei, die `varying`, `attribute`, `isf_vertShaderInit`, `gl_TexCoord`, `gl_Vertex`, die alten Matrizen, `ftransform`, `sampler2DRect` oder `texture2DRect` benutzt, wird mit dem Namen des ersten gefundenen abgelehnt. `.vs`-Dateien werden nicht gelesen.
- **Audio-Eingänge, Cubemaps und andere Bild-Eingänge.** Die Eingänge `audio` und `audioFFT`, Cubemap-Importe und andere Bild-Eingänge als `inputImage` lesen transparentes Schwarz. Der Shader läuft trotzdem, und das Clip-Fenster listet jeden einzelnen auf.
- **Das Datum.** `DATE` hat einen festen Wert (Jahr 2026, Monat 1, Tag 1, 0 Sekunden).
- **Zu viele Regler.** Mehr als 8 Regler oder 16 Zahlen: Der Rest behält die Standardwerte, und die Datei funktioniert weiter.
- **Puffergrößen.** Eine Größe, die kein fester Anteil des Bildes ist (eine feste Pixelgröße, verschiedene Faktoren für Breite und Höhe, ein Ausdruck, der nicht verstanden wird), benutzt die volle Bildgröße, und das Clip-Fenster sagt es.
- **Zu viele Puffer oder Bilder, und reservierte Namen.** Mehr als 4 Puffer oder mehr als 4 verschiedene Bilder (Puffer, importierte Bilder und das Filterbild zusammen) in einer Datei werden abgelehnt. Ebenso ein Eingangsname, den GLSL 3.30 reserviert (`filter`, `input`, `long`, `common`, `smooth` und so weiter), oder ein Name von NyrexVJ oder von ISF, mit dem Namen in der Meldung.

Beim Lesen einer Datei darf der Kopf bis zu 64 KiB groß und 12 Ebenen tief verschachtelt sein, mit höchstens 64 Eingängen, 16 Durchgängen, 8 importierten Bildern und 8 Kategorien, Texten bis zu 512 Byte und Zahlen zwischen -1.000.000 und 1.000.000. Der Kopf wird als Daten gelesen und nie ausgeführt. Ein Fehler im Kopf wird mit der Zeilennummer im Kopf gemeldet, ein Fehler im Shader mit der Zeilennummer der Datei. Eine Datei, die scheitert, bleibt mit ihrer Meldung in der Bibliothek (oder in der Effektliste), das Bild bleibt dunkel (ein Filter reicht das Bild unverändert durch), und alle anderen Layer und Effekte laufen weiter.

Der Ordner `docs/shaders/` des Projekts hat Beispiele: `isf_plasma.fs` (ein Generator mit Reglern, einem Menü, einer Farbe und einem Schalter), `isf_feedback_dots.fs` (ein Generator mit einem Puffer, der in halber Größe verblasst), `isf_color_shift.fs` (ein Filter mit einem Durchgang), `isf_blur.fs` (ein Filter mit zwei Durchgängen und einem Puffer in halber Größe) und `isf_trails.fs` (ein Filter mit einem Puffer, der zwischen den Bildern erhalten bleibt).

## Regler für deinen Shader {#shader-controls}

Ein Shader kann mit `#pragma nyrexvj param`-Zeilen Regler, Schalter, Farben und Menüs anfordern. Du deklarierst nichts im Shader: NyrexVJ deklariert ein Uniform mit dem Namen, den du gibst, und du benutzt es nur.

```glsl
#pragma nyrexvj param speed float "Speed" 0 4 1
#pragma nyrexvj param flash bool "Flash" off
#pragma nyrexvj param mode list "Mode" 0 "Waves" 0 "Rings" 1 "Checks" 2
```

| Art | Argumente nach dem Label | Im Shader |
| --- | --- | --- |
| `float` | Minimum, Maximum, Standard | `uniform float name` |
| `int` | Minimum, Maximum, Standard, auf ganze Zahlen gerundet | `uniform int name` |
| `bool` | `on` oder `off` | `uniform bool name` |
| `point` | minX, minY, maxX, maxY, StandardX, StandardY | `uniform vec2 name` |
| `color` | Rot, Grün, Blau und Alpha, je von 0 bis 1 | `uniform vec4 name` |
| `list` | die Nummer des Standardeintrags, dann Paare aus `"Label" Wert`, 1 bis 16 Einträge | `uniform int name`, der Wert des gewählten Eintrags |

Der Name besteht aus Buchstaben, Ziffern und Unterstrichen, bis zu 32 Zeichen, und darf kein Name sein, den NyrexVJ, Shadertoy oder GLSL schon benutzen (zum Beispiel `iTime`, `uTime`, `texture`, `filter` oder `input`). Die Namen `uFxBlend`, `nyrexFxBlend`, `uProgress`, `uFrom`, `uTo`, `colFrom` und `colTo` sind ebenfalls reserviert. Das Label hat 1 bis 40 Zeichen, und die Zahlen liegen zwischen -1.000.000 und 1.000.000. Eine Datei kann bis zu 8 Regler und zusammen bis zu 16 Zahlen haben (ein Punkt sind 2 Zahlen, eine Farbe 4).

- In einem Clip zeigt das Clip-Fenster die Regler unter Shader-Regler für die Zelle, die gerade spielt. Ein Rechtsklick setzt einen Regler auf den Standardwert der Datei zurück, und Regler zurücksetzen setzt alle zurück. Jede Zelle behält ihre eigenen Werte, derselbe Shader kann also in zwei Zellen mit verschiedenen Einstellungen sitzen. Presets und Sessions speichern die Werte einer Zelle nur, wenn du einen geändert hast.
- In einem Bildfilter sind die ersten vier Regler die vier Regler des Effekts, siehe [Bildfilter](#shaders/shader-filters). Die Regler eines Clips stellst du von Hand ein: Audio, LFOs, MIDI und OSC können sie nicht bewegen.

> Hinweis: Shader-Dateien sind Programme für deine Grafikkarte. Ein Shader kann nur zeichnen: Er kann keine Dateien lesen und das Netzwerk nicht benutzen. Aber ein kaputter oder sehr schwerer Shader kann das Bild ausbremsen, einfrieren oder den Grafiktreiber zurücksetzen, und unter Windows kann ein Zurücksetzen auch NyrexVJ schließen. NyrexVJ kann eine Zeichnung nicht anhalten, die die Grafikkarte schon begonnen hat.

## Bildfilter {#shader-filters}

Eine Datei mit der Zeile `#pragma nyrexvj filter` ist ein Effekt und kein Clip. Sie erscheint in der Effektliste als ISF: Dateiname (jede Filter-Datei bekommt diesen Namen, egal in welchem Stil) und nicht in der Bibliothek. Das Bild des Layers, alles vor diesem Effekt im Rack, ist der Eingang: `#pragma nyrexvj channel 0 picture` liest es als `iChannel0`, im NyrexVJ-Stil als `uChannel0`.

- Das Ergebnis wird mit der Stärke des Effekts mit dem Eingang gemischt, ein Filter blendet also wie jeder andere Effekt ein und aus, und das Gate der Musikreaktion benutzt diese Stärke. Deckkraft und Mischen des Slots werden nach deinem Filter angewendet, im selben Durchgang.
- Die ersten vier Regler (float, int, bool oder list, in der Reihenfolge der Datei) werden zu den vier Reglern des Effekts, mit dem Label und dem Standard aus der Datei. Sie werden mit Presets gespeichert und können wie jeder Effekt-Regler Audio, LFOs und Makros folgen. Weitere Regler behalten den Wert aus der Datei, und das Clip-Fenster und das Effektfeld sagen es.
- Ein Filter kann wie ein Clip Puffer und mehrere Durchgänge haben. Seine Puffer werden je Effekt-Slot gehalten, nach vier Sekunden ohne Gebrauch freigegeben und zählen im Budget von 512 MiB mit.
- Ein Fehler bleibt beim Effekt: Das Bild läuft unverändert durch, das Effektfeld zeigt die Meldung in Rot mit der Zeilennummer der Datei, und die anderen Effekte und Layer laufen weiter.
- Eine Filter-Datei, die gar nicht gelesen werden kann (ein Fehler im ISF-Kopf, eine nicht unterstützte Funktion), lässt sich nicht von einem Clip unterscheiden.

## Übergänge als Shader-Dateien {#shader-transitions}

Eine Datei mit der Zeile `#pragma nyrexvj transition` ist ein Deck-Übergang. Sie erscheint in den Übergangslisten unter Deine Übergänge und nicht in der Bibliothek oder in der Effektliste. Bis zu 32 Übergangs-Dateien werden aufgelistet, und die 15 eingebauten Übergänge bleiben unberührt. Wie du einen wählst, steht in [Eigene Übergänge](#decks/custom-transitions). Das ist ein vollständiges Beispiel:

```glsl
#pragma nyrexvj transition
#pragma nyrexvj param softness float "Softness" 0 0.5 0.15
void main() {
    float t = mix(-softness, 1.0 + softness, uProgress);
    float m = 1.0 - ss(t - softness, t + softness, vUv.x);
    fragColor = mix(colFrom(vUv), colTo(vUv), m);
}
```

Außer den Namen des NyrexVJ-Stils (`vUv`, `uTime`, `uBeat`, `uBpm`, `uRes`, `ss` und die Namen deiner `param`-Zeilen) kann eine Übergangs-Datei benutzen:

| Name | Was es ist |
| --- | --- |
| `uProgress` | Ein Float von 0 bis 1 über die Länge des Übergangs. Es ist der reine Fortschritt des Deck-Wechsels. Die eingebauten Übergänge glätten ihn in ihrem eigenen Shader, eine eigene Datei bekommt ihn unverändert, glätte ihn also selbst, zum Beispiel mit `ss(0.0, 1.0, uProgress)`. |
| `colFrom(uv)` | Das fertige Bild des ausgehenden Decks: alle Layer, Effekte, Farbe und der Look des Decks. |
| `colTo(uv)` | Dasselbe für das eingehende Deck. |
| `uFrom`, `uTo` | Die beiden Sampler dahinter (`uChannel0` und `uChannel1`). |

Die Namen `uProgress`, `uFrom`, `uTo`, `colFrom` und `colTo` können nicht für eigene Regler benutzt werden.

- Die Datei hat genau einen Bild-Durchgang. Puffer, `picture`, Medien-Kanäle, `alpha` und `filter` werden mit einer Meldung abgelehnt. Die Zeilen `channel 0 from` und `channel 1 to` hat eine Übergangs-Datei von selbst, sie werden nicht geschrieben.
- Das Ergebnis ist immer deckend. Welches Alpha die Datei auch schreibt, das Bild geht mit Alpha 1 hinaus, weil das Bild eines Decks deckend ist, bevor es den Übergang erreicht.
- Regler mit `param` funktionieren wie in einem Clip. Ihre Werte werden mit den Deck-Einstellungen gespeichert und erscheinen im Trigger-Fenster unter Shader-Regler.
- Eine ISF-Datei mit den Eingängen `startImage` und `endImage` und einem Float-Eingang `progress` wird ebenfalls als Übergang gelesen, und `progress` wird zu `uProgress`. Sie darf nicht zusätzlich ein `inputImage` haben, Bilder importieren oder Durchgänge mit einem `TARGET` benutzen.
- Eine Datei mit einem Fehler bleibt in der Liste, mit `(!)` markiert, und zeigt ihre Meldung in Rot.
- Ist die Datei weg, in etwas verändert, das kein Übergang ist, oder lässt sie sich nicht kompilieren, benutzt der Deck-Wechsel den eingebauten Übergang, der daneben gewählt ist, die Meldung bleibt sichtbar und sonst ändert sich nichts.

Ein neuer Deck-Wechsel, während ein Übergang läuft, friert das Bild ein, das du siehst, und blendet von dort aus über, egal welche Art lief und welche Art beginnt. Ein Übergang lässt sich auch aus Nodes bauen, siehe [Übergänge aus Nodes](#nodes/nodes-transitions). Der Ordner `docs/shaders/` hat zwei Beispiele: `transition_iris.glsl` (ein sich öffnender Kreis mit weichem Rand und einer Mitte, die du verschieben kannst) und `isf_transition_slide.fs` (ein ISF-Übergang, der das neue Bild von einer von vier Seiten hereinschiebt).

## Der Shader-Editor {#shader-editor}

Creator, Shader-Editor öffnet ein Fenster mit einem Texteditor links, einer Live-Vorschau rechts und einer Liste der Probleme unter dem Text. Im Clip-Fenster einer Shader-Datei öffnet Im Shader-Editor bearbeiten genau diese Datei. Neu beginnt mit einer von sieben Vorlagen, jede mit Info-Kopf, Öffnen listet die Dateien des Ordners shaders, und die Schaltflächen Speichern, Speichern unter, Von Festplatte neu laden, Rückgängig, Wiederherstellen und Jetzt kompilieren tun, was draufsteht. Live-Vorschau schaltet die Vorschau und das Kompilieren aus. Die Vorlagen sind Starter mit Reglern, NyrexVJ-Stil, Neon-Tunnel (3D), Shadertoy-Stil, Raymarching-Formen (3D), Transparenter Hintergrund und Zwei Durchgänge mit Puffer. Referenz listet jeden Namen, den ein Shader benutzen kann, und Info-Kopf hinzufügen setzt die vier Kopfzeilen über eine Datei, die keine hat. Die Startoption `--shader-editor [DATEI]` öffnet den Editor beim Start von NyrexVJ, siehe [Die Befehlszeile](#cli).

- Der Text hat Zeilennummern und Farben für Schlüsselwörter, Typen, eingebaute Funktionen, die NyrexVJ-Namen, `#pragma nyrexvj`-Zeilen, Zahlen und Kommentare. Strg+Z und Strg+Y machen rückgängig und stellen wieder her, Tab und Umschalt+Tab rücken ein, Strg+/ kommentiert eine Zeile, Strg+S speichert und F5 kompiliert sofort. Die Tasten zum Speichern und Kompilieren lassen sich ändern, siehe [Eigene Tastenkürzel](#interface/own-shortcuts).
- Ein Fehler wird in seiner Zeile rot markiert, die Meldung steht als Tooltip an der Markierung am Rand und in der Liste unter dem Text.
- Der Shader wird etwa 0,6 Sekunden nach dem Tippen kompiliert, nie während du tippst. Wo der Grafiktreiber im Hintergrund kompilieren kann, wartet das Programm nur auf das Ergebnis. Sonst kompiliert der Treiber auf der Stelle, das Fenster sagt es, und das Programm kann kurz ruckeln. Die Vorschau ist von deinen Clips getrennt: Sie verändert nie einen Clip, der gerade läuft, und ein Shader, der sich nicht kompilieren lässt, lässt das letzte funktionierende Bild stehen und zeigt die Meldung daneben.
- Ein sehr langsamer Shader wird in der Vorschau nur jedes paar Bilder gezeichnet, und einer, der für ein Bild mehr als 120 ms braucht, wird angehalten, bis du Fortsetzen drückst. Bildfilter werden in der Vorschau nicht gezeigt, und Bilder und Videos als Kanäle sind dort leer.
- Speichern schreibt die Datei in einem Schritt in den Ordner shaders, und ein Clip, der die Datei nutzt, lädt sich von selbst neu, wie oben beschrieben. Der Name darf Buchstaben, Ziffern, Leerzeichen und `- _ . ( )` enthalten, bis zu 64 Zeichen, und muss auf `.glsl`, `.frag` oder `.fs` enden. Hat ein anderes Programm die Datei geändert oder gelöscht, während du bearbeitest, fragt der Editor, ob du deine Version behalten, die Version von der Festplatte laden oder eine Kopie speichern willst.

Der Editor hat keine Suche, keine mehreren offenen Dateien, keine Autovervollständigung, keinen Debugger und keine Wiederherstellungsdateien für ungespeicherten Text. Text über 256 KiB wird abgelehnt, und Zeilen über 1.500 Zeichen werden abgeschnitten gezeichnet, aber behalten.

> Warnung: Ein Shader, der nie endet, kann den Grafiktreiber einfrieren, in der Vorschau wie in einem Clip, weil sich eine begonnene Zeichnung nicht abbrechen lässt.

> Tipp: Lass den Editor neben dem Ausgabefenster offen, während du an einem Shader arbeitest.

## Suchen, Ersetzen, Zeilen und Bausteine {#shader-editor-tools}

Der Editor hat die Werkzeuge, die du aus einem Code-Editor kennst. Keines davon ändert, wie der Shader kompiliert wird, sie sparen nur Tipparbeit.

- **Suchen und Ersetzen.** `Strg+F` öffnet die Suchleiste über dem Text, `Strg+H` öffnet sie mit dem Feld zum Ersetzen. Jeder Treffer wird im Text markiert, die Leiste zeigt, beim wievielten von wie vielen Treffern du bist, `Eingabe` geht zum nächsten Treffer und `Umschalt+Eingabe` zum vorherigen. Groß/klein beachten entscheidet, ob Groß- und Kleinschreibung passen müssen. Ersetzen ändert den aktuellen Treffer und geht zum nächsten, Alle ersetzen ändert alle Treffer auf einmal und sagt, wie viele es waren. `Esc` oder Ersetzen ausblenden schließt die Leiste.
- **Zu einer Zeile gehen.** `Strg+G` öffnet ein kleines Feld. Tipp die Zeilennummer ein und drück `Eingabe` oder Los. Eine Zahl hinter dem Ende springt zur letzten Zeile.
- **Zeilen.** `Strg+D` dupliziert die Zeile mit dem Cursor oder alle Zeilen der Auswahl darunter. `Alt` mit Pfeil hoch oder runter schiebt diese Zeilen nach oben und unten. Beides ist ein Schritt für Rückgängig.
- **Klammern.** Steht der Cursor neben einer Klammer, werden die Klammer und ihr Gegenstück markiert, für `( )`, `[ ]` und `{ }`. Eine Klammer ohne Gegenstück wird nicht markiert.
- **Zoom.** Halte `Strg` und dreh das Mausrad über dem Text, um ihn größer oder kleiner zu machen, von 60 bis 250 Prozent. Die Größe bleibt, solange der Editor offen ist.

**Bausteine.** Das Menü Einfügen enthält 17 fertige GLSL-Funktionen in fünf Gruppen. Ein Klick setzt die Funktion über `void mainImage` oder `void main`, sodass du sie von dort aufrufen kannst, und der Editor meldet Eingefügt. Den Aufruf schreibst du selbst.

| Gruppe | Bausteine |
| --- | --- |
| Color | HSV to RGB, Cosine palette, Brightness of a color |
| Noise | Hash (random number), Value noise, Fractal noise (fbm) |
| Shapes | Circle distance, Box distance, Line segment distance, Soft edge from a distance, Smooth union |
| Space | Rotate 2D, Mirror into segments (kaleidoscope), Polar coordinates, Repeat space |
| Motion | Ease in and out, Pulse on the beat |

Die Namen der Bausteine stehen in der Sprache der Oberfläche im Menü, in dieser Tabelle englisch. Die Tasten `Strg+F`, `Strg+H`, `Strg+G`, `Strg+D` und `Alt` mit den Pfeiltasten gehören zum Text und lassen sich wie die anderen Texttasten keiner anderen Aktion geben. Die Fußzeile des Editors nennt sie.

## Plugin-Effektformate {#shader-plugins}

Seit 0.123.0 kann NyrexVJ FFGL-2-Videoeffekte laden, wie unten beschrieben, und CLAP-Audioeffekte für den Clip-Ton, siehe [Clip-Ton](#video/clip-sound). Beides ist experimentell und anfangs aus. Seit 0.125.0 lädt es dort auch VST3-Audioeffekte für den Clip-Ton. Das Dokument docs/EFFECT_PLUGIN_FORMATS.md des Projekts liest die öffentlichen Quellen zu den drei Formaten und ihren Lizenzen.

Was du heute stattdessen für einen Video-Effekt benutzen kannst:

| Weg | Läuft auf | Wo er erscheint |
| --- | --- | --- |
| Eine Shader-Datei mit `#pragma nyrexvj filter` oder ein ISF-Filter | Der Grafikkarte | In der Effektliste, als ISF: Dateiname |
| Ein Node-Effekt | Der Grafikkarte | In der Effektliste, als Node: Name |
| Ein FFGL-2-Effekt | Der Grafikkarte, innerhalb von NyrexVJ | In der Effektliste, als FFGL: Name |
| Ein Plugin der Kategorie effect.video | Dem Prozessor, das Ergebnis kommt also ein bis drei Bilder zu spät; mit Shader-Durchgängen (API 1.4, in NyrexVJ selbst) der Grafikkarte, ohne Verzögerung | In der Effektliste, siehe [Video-Effekte](#plugins/plugin-effects) |

> Hinweis: Shader-Dateien, ISF-Filter und Node-Effekte laufen auf der Grafikkarte und brauchen kein Plugin. Ein Plugin-Video-Effekt ist nie auf einer Grafikkarte gelaufen. Wie spät er ist und was er auf einer echten Karte kostet, ist nicht bekannt.

## FFGL-Plugins {#ffgl-plugins}

FFGL ist das Plugin-Format für Videoeffekte, das Resolume und andere VJ-Programme nutzen. NyrexVJ lädt Effekte der Version 2 (FFGL 2), die ein Bild nehmen. Quellen, Mischer und FFGL-1-Plugins werden mit dem Grund aufgelistet und nicht geladen.

1. Öffne Einstellungen, Plugins, FFGL-Plugins (experimentell) und hak FFGL-Plugins laden an.
2. Drück FFGL-Ordner öffnen und leg die Plugin-Dateien hinein. Unter Windows sind das 64-Bit-`.dll`-Dateien; unter Linux und macOS müssen sie für dieses System gebaut sein.
3. Drück Neu einlesen. Jede Datei erscheint mit ihrem Namen und wie viele ihrer Regler NyrexVJ nutzen kann, oder mit dem Grund, warum sie nicht geladen wurde.
4. Der Effekt steht jetzt in der Effektliste als FFGL: Name und funktioniert wie jeder andere Effekt, mit Deckkraft, Mischmodus, Bypass, Musik-Reaktion, Animation und Automation.

- Die ersten vier Regler der Arten Zahl, ganze Zahl, Liste oder Schalter sind die vier Regler des Slots. NyrexVJ öffnet nicht das eigene Fenster eines Plugins, die übrigen Regler behalten also ihren Standardwert.
- NyrexVJ gibt dem Plugin die Zeit, das Tempo und die Stelle im Takt, ein Effekt, der dem Beat folgt, kann also dem von NyrexVJ folgen.
- Die Einstellung wird im Effekt mit dem Namen des Plugins gespeichert. Auf einem Computer ohne das Plugin, oder mit ausgeschalteten FFGL-Plugins, zeigt der Slot Dieses FFGL-Plugin ist nicht geladen und lässt das Bild durch. Bis zu 64 Plugin-Dateien werden geladen.

> Warnung: Ein FFGL-Plugin zeichnet auf der Grafikkarte innerhalb von NyrexVJ. Ein fehlerhaftes kann das Programm einfrieren oder abstürzen lassen, und NyrexVJ kann es nicht aufhalten. Noch kein echtes FFGL-Plugin wurde ausprobiert, weder unter Windows noch auf einer Grafikkarte. Probier jedes Plugin vor einer Show aus.

## Was schiefgehen kann {#shader-trouble}

Die meisten Probleme zeigen sich als rote Meldung im Clip-Fenster oder im Effektfeld. Diese Tabelle listet, was du sehen kannst.

| Was du siehst | Was es bedeutet | Was du tun kannst |
| --- | --- | --- |
| Der Clip bleibt dunkel, und das Clip-Fenster zeigt eine Meldung in Rot mit einer Zeilennummer | Der Shader lässt sich nicht kompilieren. Die Nummer zählt ab der ersten Zeile deiner Datei. | Behebe diese Zeile und speichere die Datei. Ein Shader, der auf einem Computer funktioniert, kann auf einem anderen eine kleine Korrektur brauchen, weil Treiber nicht gleich streng sind, zum Beispiel bei `int` und `float`. |
| Der Compiler meldet eine Neudefinition | Deine Datei benutzt einen Namen, den NyrexVJ schon deklariert, etwa `PI`, `rot` oder `ss`. | Benenne deine Funktion oder Variable um. Für Code mit eigenen Helfern füge die Zeile `#pragma nyrexvj plain` hinzu. |
| "Die Datei hat Abschnitte, aber keinen Bild-Abschnitt (#pragma nyrexvj image)" | Die Datei hat Abschnitte `buffer` oder `common`, aber keiner sagt, welches Bild gezeigt wird. | Füge die Abschnittszeile `#pragma nyrexvj image` hinzu. |
| Ein Multipass-Layer bleibt transparent, und das Clip-Fenster nennt das Videospeicher-Budget | Das Budget von 512 MiB für die Shader-Puffer ist aufgebraucht. | Benutze weniger Layer mit Puffern, gib den Puffern eine kleinere `scale` oder senke die Auflösung des Layers. |
| Eine ISF-Datei bleibt mit einer Meldung in der Bibliothek oder in der Effektliste | Die Datei benutzt etwas, das nicht unterstützt wird, zum Beispiel einen Vertex-Shader. | Lies die Meldung. Die Tabelle unter ISF-Dateien sagt, was gelesen wird und was nicht. |
| Eine gespeicherte Änderung zeigt sich nicht | Die Datei liegt nicht im Ordner shaders, hat eine andere Endung als `.glsl`, `.frag` oder `.fs` oder gehört zu mehr als 128 Dateien. | Prüfe den Ordner und den Namen. Der Ordner wird einmal pro Sekunde angesehen. |
| Das Bild friert ein, oder der Grafiktreiber setzt sich zurück | Eine Endlosschleife oder ein sehr schwerer Shader. | Starte NyrexVJ neu und probiere Schleifen zuerst mit kleinen Zählern aus. Unter Windows kann ein Zurücksetzen das Programm schließen. |
| Ein eigener Übergang wird nicht benutzt | Die Datei ist weg, lässt sich nicht kompilieren oder ist kein Übergang mehr. Das Deck benutzt den eingebauten Übergang daneben. | Öffne das Trigger-Fenster. Eine Datei mit einem Fehler ist mit `(!)` markiert und zeigt ihre Meldung in Rot. |

## Getestet und nicht ausprobiert {#shader-tested}

Die Shader-Funktionen wurden automatisch getestet, mit einem echten Rendering auf einem Software-Renderer (Mesa llvmpipe unter Linux), und von Hand mit Screenshots auf demselben Renderer.

> Hinweis: Nichts wurde auf einer echten Grafikkarte ausprobiert. Wie streng die Treiber von NVIDIA, AMD und Intel mit einem kaputten Shader sind, wie lange ein großer Shader dort zum Kompilieren braucht und wie schnell Shader dort laufen, ist nicht bekannt. Windows wurde nur gebaut, nicht in einem Render-Test ausgeführt. Ebenfalls nicht ausprobiert: ein Video als Kanal (nur Bilder wurden getestet), 4K-Ausgabe, eine ISF-Datei eines anderen Programms in großer Zahl (nur die fünf Beispiele des Projekts wurden gerendert), ein Vergleich des Bildes mit VDMX, Resolume oder einem anderen Programm, das ISF liest, Tastaturen mit Tottasten und Eingabemethoden, die Text zusammensetzen, und ein Editor, der während einer langen Show mit Video und Projektoren offen bleibt.
# 3D-Modelle {#models}

NyrexVJ spielt 3D als ganz normale Clips: eingebaute Szenen, eigene glTF-Modelle und Szenen aus dem Clip Creator. Dieses Kapitel sagt, welche Modelldateien funktionieren, welche Grenzen die Show schützen, wie sich Transparenz und durchscheinende Objekte verhalten und wo Musik, Kameras, Welten und Graphen ein- und ausgeschaltet werden.

## Eingebaute 3D-Clips {#builtin-3d}

Neben den Shader-Clips gibt es Clips, die echte 3D-Meshes zeichnen: Torus Knot Mesh, Crystal Cluster Mesh, Orbit Rings Mesh, Chrome Orbs Mesh, Neon Cubes Mesh, Gold Knot Mesh und Pulse Columns Mesh. Sie stehen wie jeder andere Clip in der Bibliothek, folgen den Layer-Farben, der Geschwindigkeit und der Skalierung, pulsieren mit Bass und Kick und laufen durch dieselben Effekte. Sie werden in den Farben des Layers gezeichnet (Color A bis Color B oder der Regenbogen-Schalter). Die Kamera umkreist die Szene von selbst und passt sie in den Layer ein. Die Layer-Skalierung zoomt, und die Layer-Geschwindigkeit treibt den Umlauf und die Animation.

## Deine eigenen Modelle {#own-models}

Leg eine `.glb`- oder `.gltf`-Datei in den Ordner models. Die Bibliothek zeigt den Pfad und hat eine Schaltfläche, die ihn öffnet. Drück in der Bibliothek Neu einlesen, ein Neustart ist nicht nötig. Das Modell erscheint als Model: Dateiname. Du kannst ein Modell auch auf das NyrexVJ-Fenster ziehen. Welche Größen erlaubt sind, steht unter [Grenzen, die die Show schützen](#models/model-limits). Eine `.gltf`-Datei hat ihre `.bin`-Datei und ihre Bilder als eigene Dateien, kopiere also alle zusammen und behalte ihre relativen Pfade bei. Pfade mit Laufwerksbuchstaben, mit `..` oder die aus dem Ordner models hinausführen, werden abgelehnt.

| Bereich | Was funktioniert | Was noch nicht funktioniert |
| --- | --- | --- |
| Dateien | `.glb` und `.gltf` (glTF 2.x) mit externer `.bin`, eingebetteten Base64-Daten und relativen Bilddateien | Jede verlangte Erweiterung, die nicht auf der kurzen Liste von NyrexVJ steht. Die Meldung nennt sie |
| Formen | Dreiecke, Strips und Fans, Normalen (werden erzeugt, wenn sie fehlen), der erste Satz Texturkoordinaten, Vertex-Farben, quantisierte Werte, Skins, Morph Targets | Punkte und Linien, ein zweiter Satz Texturkoordinaten, Tangenten |
| Materialien | Farbe, Metall und Rauheit, Normal Map, Emissive-Farbe und -Map mit ihrer Stärke, Alpha-Modi opaque, mask und blend, doppelseitig. Bilder in PNG und JPEG | Occlusion Maps, Textur-Transformationen und andere Material-Erweiterungen |
| Bewegung | Animation von Nodes, Skelett-Animation von Charakteren, Morph Targets (Blend Shapes), mehrere Meshes | Cubic-Spline-Animation wird als gerade Linien gespielt |

- Es werden nur Modelle aufgelistet, die direkt im Ordner models liegen, nicht die in Unterordnern, und höchstens 64. Die Bilder und `.bin`-Dateien eines Modells dürfen in Unterordnern daneben liegen.
- Ein Modell lädt im Hintergrund, wenn ein Deck es zum ersten Mal enthält, das Bild bleibt also nie stehen. Bis es fertig ist, ist der Layer leer. Es gibt ein Zeitlimit von 60 Sekunden und eine Schaltfläche Laden abbrechen.
- Eine Datei, die beschädigt oder zu groß ist oder etwas Nicht-Unterstütztes nutzt, wird abgelehnt. Der Grund steht im Log und im Tooltip des Clips, auf Englisch. Ein Bild, das sich nicht lesen lässt, gibt nur eine Warnung, und das Modell lädt ohne es.
- Layer und Decks, die dasselbe Modell spielen, teilen es sich im Speicher.
- Eine Animation in der Datei läuft von selbst. Die Layer-Geschwindigkeit treibt sie an.

## Komprimierte Modelle: Meshopt und Draco {#model-compression}

Manche Werkzeuge machen eine glTF-Datei kleiner, indem sie ihre Geometrie komprimieren. NyrexVJ kennt zwei Arten:

| Kompression | Standard | Wenn das Build sie nicht hat |
| --- | --- | --- |
| Meshopt (`EXT_meshopt_compression`, zum Beispiel von `gltfpack` erzeugt) | An, der Decoder ist Teil des Programms | Die Datei wird mit einer Meldung abgelehnt, die die Build-Option `NYREXVJ_MESHOPT` nennt |
| Draco (`KHR_draco_mesh_compression`) | Aus. Draco ist groß und wird nur gebaut, wenn jemand es mit `-DNYREXVJ_DRACO=ON` verlangt | Die Datei wird mit der Meldung "the file needs KHR_draco_mesh_compression, which this build of NyrexVJ was made without (CMake option NYREXVJ_DRACO)" abgelehnt |

Begegnet dir die Draco-Meldung, exportiere das Modell neu mit Meshopt oder ganz ohne Kompression. Eine Datei, die Meshopt nur als benutzt aufführt und einen unkomprimierten Ersatzpuffer mitbringt (`gltfpack -cf`), lädt auch ohne den Decoder. Komprimierte Daten bekommen dieselben Grenzen wie unkomprimierte. Abgeschnittene oder manipulierte komprimierte Daten scheitern mit einer Meldung und erreichen die Grafikkarte nie.

## Licht und Materialien {#lighting}

Modelle mit Metallic-Roughness-Materialien, Normal Maps, Emissive Maps und ausgestanzter Transparenz werden mit physikalisch basierter Beleuchtung gezeichnet. Gemischte Transparenz wird pro Mesh von hinten nach vorn sortiert. Mit Meshopt komprimierte Dateien werden standardmäßig gelesen, siehe [Komprimierte Modelle](#models/model-compression).

Lichter in einer Datei werden gezählt, aber nicht benutzt, Kameras nur, wenn du im Clip Creator eine auswählst (siehe [Kameras und Himmel](#creator/creator-cameras)); die Szene behält ihre eigenen Lichter, ihren Himmel und ihre Kamera, ein Modell mit eigenen Lichtern sieht also aus wie vorher. Ein gemischtes Material wird nach den festen Teilen gezeichnet, mit eingeschaltetem Tiefentest, von hinten nach vorn nach dem Abstand des Mittelpunkts jedes Meshes. Es wird nicht pro Dreieck sortiert, zwei gemischte Dreiecke desselben Meshes können sich also in falscher Reihenfolge überlagern. Wie durchscheinende Objekte geordnet werden und was jede Wahl kostet, steht unter [Durchscheinende Objekte](#models/translucent-objects).

## Grenzen, die die Show schützen {#model-limits}

Modelldateien kommen von deiner Festplatte, Modellpakete aber aus dem Internet, deshalb behandelt NyrexVJ jede Datei als nicht vertrauenswürdig. Eine Datei, die über eine Grenze geht, wird abgelehnt, bevor etwas die Grafikkarte erreicht, und der Grund steht im Log und im Tooltip des Clips. Das sind die Grenzen, denen du begegnen kannst:

| Was | Grenze | Was passiert |
| --- | --- | --- |
| Modelldateien in der Liste | 64 Modelle im Ordner models und 128 Szenen-Pakete (`.nyxclip`) im Ordner clips | Der Rest wird ignoriert, und das Log sagt es |
| Größe der Datei | Ein gezogenes Modell wird bis 256 MiB kopiert. Der Lader nimmt 192 MiB für alle Puffer zusammen | Die Datei wird abgelehnt |
| Vertices und Indizes | 2.000.000 und 6.000.000 für die ganze Szene | Die Datei wird mit "vertex limit exceeded" abgelehnt |
| Nodes, Meshes und Animations-Keys | 10.000, 4.096 und 200.000 | Die Datei wird abgelehnt |
| Bilder | je 4096 x 4096 Pixel und zusammen 192 MiB decodiert | Das Bild wird mit einer Warnung übersprungen, und das Modell lädt ohne es |
| Skins und Gelenke | 64 Skins und 128 Gelenke pro Skin | Die Datei wird abgelehnt. Im Clip Creator wird ein Modell, das über die Grenze ginge, mit einer Warnung weggelassen |
| Animierte Figuren | 1024 Gelenke pro Bild für alle Figuren zusammen | Eine Figur, die nicht mehr passt, wird übersprungen, und das Log sagt, wie viele. Die anderen spielen weiter |
| Morph-Ziele | 32 pro Mesh und 128 MiB Morph-Daten. Die acht stärksten Gewichte eines Zeichenvorgangs werden angewendet | Eine Datei mit mehr aktiven Zielen sieht fast richtig aus, statt zu scheitern |
| Grafikspeicher | 640 MiB für eine Szene | Die Datei wird mit "the scene needs about N MiB of graphics memory, the limit is 640 MiB" abgelehnt |
| Ladezeit | 60 Sekunden | Das Laden bricht ab. Laden abbrechen beendet es früher |
| Objekte in einer Clip-Creator-Szene | 64 | Hinzufügen tut darüber hinaus nichts |
| Ebenen von Eltern-Objekten | 8 | Die Eltern-Einstellung eines Objekts, das zu tief verschachtelt ist, wird entfernt, das Objekt kommt auf die oberste Ebene, und die Warnungen nennen es |
| Instanzen in einer Szene | 8.192 | Weitere Instanzen werden nicht gezeichnet |
| Geometrie-Graph | 48 Nodes, 8 Graphen pro Szene, 200.000 Vertices, 1.000.000 Indizes, 1.024 Instanzen, 4 Unterteilungsstufen, 4 Rausch-Oktaven | Der Graph scheitert, sein Objekt wird weggelassen, und der Rest der Szene spielt |

Jede Instanz ist ein eigener Zeichenaufruf, ein Graph mit 1.000 Instanzen einer detailreichen Form kostet also Grafikzeit im Verhältnis zu den Instanzen mal ihren Dreiecken. Die Grenzen oben schützen den Speicher, nicht die Geschwindigkeit. Behalte die Zahlen in den Modell-Informationen und unter Einstellungen, Leistung im Auge.

## Die Modell-Informationen {#model-info}

Wähl einen Modell-Clip und sieh ins Clip-Fenster. Es zeigt den Ladezustand (Noch nicht geladen, Lädt ... oder Laden fehlgeschlagen mit dem Grund), die Zahl der Eckpunkte und Dreiecke, die Skelette mit ihren Gelenken, die Morph-Ziele, die durchscheinenden Materialien, die Lichter in der Datei, die nicht verwendet werden, die Kameras in der Datei (im Clip Creator nutzbar), den Grafikspeicher und die Ladezeit. Schlägt das Laden fehl, lädt Erneut versuchen die Datei noch einmal. Eine Animation in der Datei läuft von selbst.

> Tipp: Modelle mit vielen Dreiecken kosten auf jedem Layer, der sie zeigt, Grafikzeit. Schau unter Einstellungen, Leistung nach, wenn ein Modell die Show ausbremst.

## Musik, Kameras, Welten und Graphen {#scene-features}

Szenen, die du im Clip Creator baust, können mehr als ein einfaches Modell. Das Kapitel [Der Clip Creator](#creator) erklärt, wie du mit jedem davon arbeitest. Hier stehen die Zahlen und die Schalter. Alle vier Schalter stehen unter Einstellungen, Leistung, im Bereich Speicher, und alle vier sind am Anfang an:

| Funktion | Was sie macht | Bereiche und Grenzen | Schalter |
| --- | --- | --- | --- |
| [Musik auf Materialien](#creator/creator-objects) | Jedes Objekt, jedes Licht und jede Kamera hat bis zu vier Audio-Zeilen mit je einer Quelle, einem Ziel und einem Betrag. Quellen sind Bass, Mitten, Höhen, Pegel, Kick, Beat und acht Bereiche. Zeilen auf demselben Ziel addieren sich | Farbverschiebung plus/minus 8 Umdrehungen, Rauheit, Aufblasen und Wellen plus/minus 1, Textur-Versatz plus/minus 8 | Musik bewegt 3D-Materialien. Aus zeichnet das Material wie gebaut und lässt die sechs Material-Ziele weg |
| [Kamerabewegung](#creator/creator-cameras) | Rollen, den Punkt verschieben, den die Kamera ansieht, Einstellungslängen und ein Gleiten von einer Kamera zur nächsten. Eine Kamera aus einer Modelldatei lässt sich als normale Kamera übernehmen | Rollen plus/minus 180 Grad, Verschieben X, Y und Z plus/minus 4, Einstellungslänge 0 bis 32 Beats, Gleiten 0 bis 1, höchstens 8 Kameras pro Szene | Kamerabewegung in 3D-Szenen. Aus gibt harte Schnitte, kein Rollen, keinen Versatz und keine Einstellungslängen. Schnitte und Zoom funktionieren weiter |
| [Gemeinsame 3D-Welten](#creator/shared-worlds) | Layer in derselben Welt, Welt 1 bis 4, werden in einen Raum mit einem Tiefenpuffer gezeichnet, die Objekte zweier Layer verdecken sich also. Der unterste sichtbare Layer ist der Besitzer und legt Kamera, Lichter und Himmel fest | Weltposition X, Y und Z plus/minus 4 Besitzer-Größen, Weltdrehung plus/minus 180 Grad, Weltgröße 0,1 bis 4. Die Layer brauchen dieselbe Bildgröße | Gemeinsame 3D-Welten. Aus zeichnet jeden 3D-Layer mit seiner eigenen Szene |
| [Geometrie-Graphen](#creator/geometry-graphs) | Ein kleiner Graph aus Nodes baut ein Mesh: Grundform, Unterteilen, Transformation, Rauschen, Verdrehung, Zusammenführen, Instanz (Ring, Reihe, Raster oder Streuung), Material, Audio und Ausgabe | Die Grenzen stehen unter [Grenzen, die die Show schützen](#models/model-limits) | Geometrie-Graphen. Aus lässt Graph-Objekte in Szenen weg, die danach geladen werden |

Ein paar Dinge zu wissen. Die Kamera einer Szene bewegt sich innerhalb der Szene. Sie folgt keiner echten Kamera. In einer gemeinsamen Welt ignoriert ein Mitglieds-Layer seine eigene Kamera und seinen Zoom. Eine durchscheinende Fläche mischt sich nur innerhalb ihres eigenen Layers mit dem, was dahinter liegt, nicht mit den Objekten eines anderen Layers. Ein Layer, der verdeckt oder umgangen ist, eine Szene, die noch lädt, und ein Layer mit anderer Bildgröße zeichnen für sich. Szenen, die mit einer dieser Funktionen gespeichert wurden, brauchen ein Programm, das sie kennt: Ein älteres Programm lehnt die Datei mit seiner Meldung über eine neuere Version ab.

> Hinweis: Diese Funktionen wurden mit Testszenen und Software-Rendering ausprobiert, nicht auf einer echten Grafikkarte.

## Transparenter Hintergrund und Deckkraft der Szene {#scene-transparency}

Eine 3D-Szene füllte früher ihr ganzes Bild mit Schwarz, ein Szenen-Clip konnte also nur ein volles Bild sein. Im Clip Creator hat der Kasten Hintergrund die Option Transparenter Hintergrund. Sie zeichnet die Szene mit nichts hinter den Objekten, die Layer darunter scheinen also durch, und die Szene kann als Vordergrund über einem Video-Layer stehen. Hintergrundfarbe füllt den leeren Teil, wenn Transparenter Hintergrund aus ist, standardmäßig Schwarz, und sie ist grau, solange der Hintergrund transparent ist. Deckkraft der Szene, von 0 bis 1, blendet die ganze Szene samt Hintergrund aus, wie die Deckkraft eines Layers, wird aber im Clip gespeichert, wandert also mit dem Clip. Die Vorschau im Clip Creator zeigt hinter einer transparenten Szene ein Schachbrett. Die Vorschaubilder in der Bibliothek werden immer fest gezeichnet.

Die Deckkraft des Materials eines Objekts unter 1 macht das Objekt durchscheinend. Das geht für die eingebauten Formen und für ein Graph-Objekt ohne Material-Node. Ein importiertes Modell behält die Materialien seiner Datei. Eine Szene aus einer älteren Version bleibt fest schwarz und zeichnet dasselbe Bild wie vorher. Ein Programm vor 0.110.0 zeichnet eine Szene mit diesen Einstellungen fest und undurchsichtig, und es verliert die Einstellungen, wenn es den Clip wieder speichert.

- Die meisten Layer-Effekte wissen nichts von Transparenz. In einem Test mit allen 92 Effekten auf einem 3D-Layer mit transparentem Hintergrund ließen 41 den leeren Bereich leer und 48 füllten ihn mit Farbe, darunter Invert, Duotone, Film Grain, Kaleidoscope, Glow und Light Rays. Drei Effekte schneiden mit Absicht Teile aus: Channel Mask, Edge Mask und Chroma Key. Die vollständigen Listen stehen in docs/KNOWN_ISSUES.md.
- Glow, Anamorphic Streak und Light Rays fügen Licht um das Objekt hinzu, und dieses Licht reicht in den transparenten Bereich des Layers.
- Bewegungsunschärfe- und Feedback-Effekte lesen die Farbe des vorigen Bildes und nicht sein Alpha, ein Schweif füllt also ein wenig vom transparenten Bereich.
- Das Leuchten eines Materials wird mit seinem Alpha schwächer, ein leuchtendes durchscheinendes Objekt leuchtet also weniger.

## Durchscheinende Objekte {#translucent-objects}

Ein Objekt ist durchscheinend, wenn sein Material ein Alpha unter 1 hat oder ein gemischtes Material aus einer Modelldatei ist. Teile mit einem Alpha von 0,98 oder mehr werden wie feste Teile gezeichnet. Im Clip Creator bestimmt die Auswahl Durchscheinende Objekte im Kasten Hintergrund, wie die durchscheinenden Teile übereinander gezeichnet werden. Feste und ausgestanzte Teile werden immer zuerst gezeichnet, und durchscheinende Teile kommen danach, ohne in den Tiefenpuffer zu schreiben. Jede Wahl hat einen Preis und eine Schwäche:

| Wahl | Wie gezeichnet wird | Was es kostet | Was es falsch macht |
| --- | --- | --- | --- |
| Pro Objekt sortiert (der Standard) | Von hinten nach vorn nach dem Abstand des Mittelpunkts jedes Objekts. Zwei gleich weit entfernte Objekte werden nach ihrem Platz in der Objektliste geordnet | Eine Sortierung der durchscheinenden Objekte in jedem Bild | Zwei durchscheinende Objekte, die sich durchdringen, erscheinen in einem Teil der Überlappung in falscher Reihenfolge, weil pro Objekt und nicht pro Dreieck sortiert wird. Im Test von zwei Ebenen, die sich im 90-Grad-Winkel kreuzen, unterschied sich das Bild von der anderen Reihenfolge um etwa 27 von 255 Stufen, nur dort, wo sie sich schneiden. Ein Drehen der Kamera auf der Stelle kann die Reihenfolge ändern |
| Pro Objekt sortiert, stabile Reihenfolge | Dasselbe, aber der Abstand wird von der Kamera zum Mittelpunkt gemessen, und ein Gleichstand wird nach Größe, Material und Position entschieden. Die Reihenfolge der Liste ändert das Bild nie | Dasselbe wie oben | Die sich kreuzenden Ebenen werden weiter in einer festen Reihenfolge gezeichnet, die Überlappung kann also weiter falsch sein. Zwei Objekte, deren Abstände sich wirklich kreuzen, tauschen ihre Reihenfolge, wie es sein soll |
| Gewichtet gemischt, ohne Sortierung | Alle durchscheinenden Teile werden in einem Durchgang mit einem Gewicht nach Tiefe gezeichnet, ohne Reihenfolge. Nahe Teile zählen mehr als ferne | Zwei Float-Puffer in der Größe des Bildes, 10 Byte pro Pixel, etwa 19,8 MiB bei 1920 x 1080. Sie entstehen, wenn die erste Szene mit dieser Wahl zeichnet, und werden nach 180 Bildern ohne eine solche Szene zurückgegeben | Es ist eine Näherung. Die Farbe eines fernen hellen Objekts hinter einem nahen dunklen stimmt nur ungefähr, und zwei Flächen mit gleicher Tiefe und gleichem Alpha mischen sich gleichmäßig, egal welche wirklich vorn liegt. Gegen die genaue Reihenfolge lag der Test bis zu 16,5 von 255 daneben, wo sich Layer überlappen. Wie viel vom Hintergrund durchscheint, ist genau |

Gewichtet gemischt braucht eine Grafikkarte, die in Float-Puffer rendern kann. Kann sie das nicht, sagt das Log "3D weighted blending is not available on this graphics card", und die Szene wird von da an mit der stabilen Reihenfolge gezeichnet. Die Reihenfolge der Liste spielt dabei nie eine Rolle.

Eine Szene aus einer älteren Version benutzt Pro Objekt sortiert und zeichnet dasselbe Bild. Die Wahl wird in der Szene gespeichert und wandert mit dem Clip. Ein älteres Programm ignoriert sie und sortiert pro Objekt.

> Hinweis: Das Bild jeder Wahl wurde gegen eine Rechnung auf dem Prozessor geprüft, und nur mit Software-Rendering. Eine Grafikkarte rundet Mischungen und Tiefe anders. Niemand hat den gewichteten Modus an einer Szene mit vielen Layern mit dem Auge beurteilt, und nichts davon wurde unter Windows oder mit einem echten Projektor ausprobiert. Sieh dir deine eigene Szene mit allen drei Wahlen an, während sich die Kamera bewegt, bevor du auf die Bühne gehst.

## Die Alpha-Regel und die Ausgänge {#scene-alpha}

In NyrexVJ gilt eine einzige Regel für Transparenz: Das Bild eines Layers ist vormultipliziert, seine Farbe ist also schon mit seinem Alpha multipliziert. Deshalb zeigen ein weicher Rand oder eine durchscheinende Fläche keinen dunklen oder hellen Hof. Was das Programm verlässt, hängt davon ab, wohin es geht:

| Wo | Was du bekommst |
| --- | --- |
| Das Bild eines Layers, die Effekte und die Mischung der Layer | Vormultipliziert. Ein Layer im normalen Mischmodus behält sein Alpha und seine Deckkraft, und die Layer darunter scheinen durch |
| Das Ausgabefenster, Spout, NDI und eine Live-Aufnahme | Undurchsichtig. Eine transparente Szene siehst du über Schwarz, ohne Hof. Ein Empfänger bekommt den Alphakanal über den Live-Weg nicht |
| Ein Offline-Render mit transparentem Hintergrund | Farbe und Alpha gehören zusammen, ein 3D-Layer mit transparentem Hintergrund wird also mit Alpha 0 außerhalb und etwa 128 auf einem halb durchsichtigen Objekt exportiert. Es braucht ein Format mit Alpha: ProRes 4444, HAP Alpha, FFV1 oder VP9 |
| Die Vorschaubilder in der Bibliothek | Immer fest und mit voller Deckkraft gezeichnet |

Braucht ein Empfänger den Alphakanal, mach einen Offline-Render, siehe [Offline-Render](#recording/record-offline). Die Mischmodi ab Subtract, Deck-Übergänge und die Master-Farbkorrektur schreiben in einem Render weiter undurchsichtige Pixel, und der Bericht des Renders sagt das.

> Hinweis: Der Alpha-Weg wurde mit Software-Rendering geprüft. Eine echte Grafikkarte, ein 4K-Bild, Windows und ein echter Empfänger wurden nicht geprüft. Sieh dir einen Offline-Render auf hellem und dunklem Hintergrund an, bevor du dich darauf verlässt: Der Rand eines durchscheinenden Objekts darf keinen dunklen Ring und keinen hellen Hof zeigen.
# Der Clip Creator {#creator}

## Was er ist {#creator-what}

Der Clip Creator baut deine eigenen 3D-Szenen aus Formen, Modellen und Lichtern. Du lässt alles zur Musik bewegen und speicherst das Ergebnis als portable `.nyxclip`-Datei. Öffne ihn über das Menü Creator, Clip Creator öffnen. Neue 3D-Szene öffnet ihn mit einer leeren Szene, und Mit einer Vorlage starten beginnt mit einer der eingebauten Szenen.

## Menüs, Arbeitsbereiche und Flächen {#creator-layout}

Der Clip Creator ist wie ein kleines Blender aufgebaut. Die Menüleiste oben hat Datei (Neu, Öffnen mit den Vorlagen und deinen Szenen, Speichern, Kopie speichern, Als Clip nutzen), Bearbeiten (Rückgängig, Wiederherstellen, Duplizieren, Löschen), Hinzufügen und Ansicht (Raster, Einrasten, Abspielen oder Pause, Neustart, Audio simulieren, Freie Kamera, Kamera zurücksetzen, Diese Ansicht als Clip-Kamera nehmen).
- Hinzufügen hat Netz mit Fläche, Würfel, Kugel, Zylinder, Kegel, Ring (Torus) und Torusknoten, dann Geometrie-Graph (siehe unten), Modell aus der Bibliothek, das die `.glb`-Dateien des Modellordners listet, und Licht mit einem Gerichteten Licht oder einem Punktlicht, bis zu vier. `Umschalt+A` öffnet dasselbe Menü an der Maus.
- Neben den Menüs liegen die beiden Arbeitsbereiche. Anordnung zeigt links die Liste der Objekte und Lichter, in der Mitte die Vorschau mit der Abspielzeile darunter und rechts den Inspektor. Shading zeigt oben die Vorschau und darunter das Material des gewählten Objekts: Material-Presets mit fertigen Looks wie Weißer Kunststoff, Chrom, Gold, Glas, Neonpink oder Lava, eine Reihe Farben und daneben jeden Materialwert. Rechts zeigt es Welt, also Szene, Kameras und Himmel.
- Jede Fläche lässt sich vergrößern oder verkleinern: Zieh die Linie zwischen der Vorschau und der Fläche darunter nach oben oder unten, und zieh die Ränder zwischen den Spalten zur Seite. Die Vorschau behält ihr 16:9-Bild und wächst mit ihrer Fläche.
- Die Liste links hat Szene, Kamera und Himmel, die Objekte und die Lichter, eine Schaltfläche Hinzufügen und Duplizieren, Löschen, Nach oben und Nach unten für das gewählte Objekt oder Licht.
- Bei eingeschalteter Freier Kamera ziehst du in der Vorschau zum Orbiten und nutzt das Mausrad zum Zoomen. Ist sie aus, spielt die Vorschau mit der Kamera der Szene. Audio simulieren spielt einen Demo-Beat, damit du die Musikreaktionen siehst; ist es aus, nutzt die Vorschau das Audio des Programms. Unter der Vorschau siehst du die Eckpunkte, Dreiecke und den Grafikspeicher der Szene und Warnungen.
- Der Inspektor rechts zeigt, was du gewählt hast. Ein Objekt hat Name, Sichtbar, Zählt für den Kamera-Ausschnitt, Eltern, Transformation (Position, Drehung, Skalierung und Wiederholen, ein Ring oder eine Reihe von Kopien), Material mit seinen Texturen, Animation und Audio. Ein Licht hat eigene Einstellungen, und Szene, Kamera und Himmel hat die Kameras, den Himmel und den Kasten Hintergrund.

![Der Clip Creator mit einer Kugel, der Objektliste und den Material-Einstellungen](creator.webp)

## Bewegen, Drehen und Skalieren in der Vorschau {#creator-gizmos}

Du kannst die Szene direkt in der Vorschau bearbeiten, ähnlich wie in einem 3D-Programm. Die Spalte aus vier Symbolknöpfen oben links in der Vorschau wählt das Werkzeug: Auswählen, Bewegung, Drehen und Skalierung, das aktive in Blau. Die drei Symbole oben rechts schalten das Bodenraster, die Schritte (Einrasten) und die Kamera zwischen freier Kamera und Kamera der Szene um; der Text neben den Werkzeugen sagt, welche Ansicht du siehst und was gewählt ist. Die Liste links zeigt für jedes Objekt und Licht ein Symbol, ein Auge, das ein Objekt versteckt oder zeigt, und darüber kleine Knöpfe zum Hinzufügen, Duplizieren, Löschen und Nach-oben- oder Nach-unten-Schieben. Die Abspielleiste unter der Vorschau hat Symbole für Neustart und Abspielen oder Pause und zeigt die Zeit. Die Werkzeuge wirken, solange Freie Kamera an ist.

- **Auswählen** (`Q`): Ein Klick auf ein Objekt oder ein Licht im Bild wählt es aus, genau wie ein Klick in der Liste links. Ein Licht ist als kleine Markierung gezeichnet. Ziehen auf einer leeren Stelle dreht die Kamera um die Szene.
- **Bewegung** (`G`): Am ausgewählten Objekt erscheinen drei Pfeile, rot für X, grün für Y und blau für Z. Zieh an einem Pfeil, um das Objekt nur entlang dieser Achse zu verschieben. Ein Punktlicht lässt sich genauso verschieben.
- **Drehen** (`R`): Es erscheinen drei Ringe. Rot dreht um X, grün um Y und blau um Z. Zieh entlang eines Rings, um das Objekt zu drehen.
- **Skalierung** (`S`): Es erscheinen drei Griffe mit kleinen Kästchen. Zieh an einem, um das Objekt entlang dieser Achse länger oder kürzer zu machen, oder zieh am weißen Kästchen in der Mitte, um es gleichmäßig zu skalieren.

Pfeile und Ringe folgen den Achsen der Szene, nicht denen des Objekts, Rot zeigt also immer entlang X der Welt. Ein Griff leuchtet auf, wenn die Maus darüber ist. Ein Ziehen ist ein Schritt für Rückgängig, und die Zahlen im Inspektor rechts laufen beim Ziehen mit. Mit Einrasten geht Bewegung in Schritten von 0,1, Drehen in Schritten von 15 Grad und Skalierung in Schritten von 0,1. Halte beim Ziehen `Strg`, um für dieses eine Ziehen das Gegenteil zu bekommen: frei mit Einrasten an, in Schritten mit Einrasten aus.

Raster zeichnet den Boden mit der roten X-Achse und der blauen Z-Achse durch die Mitte der Szene. Mit Freie Kamera an zeigt ein kleines Achsenkreuz unten links, wohin X, Y und Z von deinem Blickpunkt aus zeigen. Ziehen mit der mittleren oder der rechten Maustaste dreht die Kamera jederzeit um die Szene, auch über einem Objekt, und das Mausrad zoomt. `Pos1` setzt die Ansicht auf den Anfang zurück.

| Taste | Was sie tut |
| --- | --- |
| `Q`, `G`, `R`, `S` | Auswählen, Bewegung, Drehen, Skalierung |
| `Umschalt+A` | Öffnet das Menü Hinzufügen an der Maus |
| `Umschalt+D` | Dupliziert das ausgewählte Objekt oder Licht |
| `X` | Löscht das ausgewählte Objekt oder Licht |
| `Pos1` | Setzt die Vorschaukamera auf den Anfang zurück |

Die Tasten wirken, solange der Clip Creator den Fokus hat und du nicht in ein Feld tippst. Du kannst sie unter Einstellungen, Tastenkürzel in der Gruppe Clip Creator ändern. Ein neues Objekt aus Hinzufügen ist sofort ausgewählt, sodass du gleich an seinen Pfeilen ziehen kannst.

> Hinweis: Die Rechnung hinter den Griffen (Projektion, Treffer und Ziehen) ist durch automatische Prüfungen abgedeckt, und die Vorschau lief in einem Skripttest auf einem Software-Renderer. Ziehen mit einer echten Maus auf einer echten Grafikkarte wurde vor dieser Version nicht ausprobiert.

## Objekte, Materialien und Animation {#creator-objects}

Ein Material hat eine Farbe, Metallisch, Rauheit, eine Leuchtfarbe und -stärke und optional Textur, Normalenkarte und Leuchtkarte. Ein Modell behält die Materialien seiner Datei, Material gibt es also nur für die eingebauten Formen und für Geometrie-Graphen. Eine Deckkraft unter 1 macht das Objekt durchscheinend: Es wird nach den festen Objekten gezeichnet und nach seiner Entfernung sortiert, sodass die Objekte dahinter durchscheinen. Doppelseitig zeichnet auch die Innenseite der Form. Hak Farben des Layers übernehmen an, damit das Objekt die Farben des Layers nimmt, auf dem es spielt, so lässt sich eine Szene mit einem Klick umfärben. Animation hat zwei Zeilen. Jede hat ein Kästchen und eine Bewegung: Rotation, Wippen, Kreisen, Pulsieren oder Schwanken, mit Tempo (Umdrehungen pro Sekunde, -8 bis 8), Höhe, Radius, Stärke oder Winkel (-50 bis 50), einer Achse X, Y oder Z für Rotation und Schwanken und Versatz pro Kopie, der die Bewegung jeder Kopie eines Wiederholens verschiebt. Ein Licht hat einen Typ (Gerichtet oder Punkt), eine Richtung (zum Licht hin) oder eine Position, eine Farbe, eine Intensität (0 bis 100) und eigene Audio-Zeilen, die seine Intensität bewegen können.

Unter Audio-Reaktionen hat jedes Objekt vier Zeilen. Die Quelle ist Bass, Mitten, Höhen, Pegel, Kick, Beat (ein Puls, der der Beat-Uhr folgt und deshalb auch mit Tap-Tempo und ohne Ton läuft) oder eines von acht Bändern, die das Spektrum von tief bis hoch aufteilen. Das Ziel ist Größe, Glühen, Verdrehung oder Anheben, oder eines, das das Material ändert: Farbverschiebung dreht den Farbton (1,00 ist eine ganze Drehung, 0,33 macht aus Rot Grün), Rauheit macht die Oberfläche matter oder glänzender, Textur-Versatz X und Y schieben die Textur, Aufblasen drückt die Oberfläche entlang ihrer Normalen nach außen und Wellen schickt eine Welle darüber. Zeilen mit demselben Ziel addieren sich, und ein Kind-Objekt übernimmt, was sein Elternteil bekommen hat. Die Musik kann auch die Lichtstärke und die Kamera bewegen: Zoom, Kreisen, Neigung, Rollen, Sichtfeld und den Punkt, auf den sie schaut.

Farbverschiebung, Rauheit und Textur-Versatz ändern, was der Shader zeichnet; Aufblasen und Wellen bewegen die Punkte der Form und behalten die alten Normalen, deshalb wird eine tiefe Welle auf einer scharfen Form beleuchtet, als wäre sie flach. Ist Audio simulieren angehakt, spielt die Vorschau eine feste Schein-Musik, damit derselbe Moment immer dasselbe Bild gibt, und eine gespeicherte Szene behält ihre Zeilen. Eine Zeile mit einer Quelle oder einem Ziel, das das Programm nicht kennt, wird weggelassen und in den Warnungen unter der Vorschau genannt. Der Schalter **Musik bewegt 3D-Materialien** unter Einstellungen, Leistung schaltet die sechs Material-Ziele ab; Größe, Glühen, Verdrehung, Anheben, Licht und Zoom folgen der Musik weiter.

**Eltern.** Jedes Objekt hat eine Auswahl Eltern, und die Liste zeigt Kinder eingerückt unter ihrem Elternobjekt. Ein Kind bewegt, dreht und skaliert sich mit seinem Elternobjekt und übernimmt zusätzlich dessen Musikreaktionen, ein kleines Objekt kann also auf einem großen mitfahren. Objekte lassen sich bis zu 8 Ebenen tief verschachteln, und die Auswahl bietet nur Objekte an, die keine Schleife ergeben. Beim Löschen eines Elternobjekts rücken seine Kinder eine Ebene nach oben; Duplizieren kopiert das Objekt ohne seine Kinder. Eine Szene mit Elternobjekt wird als Version 4 gespeichert und braucht 0.70.0 oder neuer; eine ohne wird wie bisher gespeichert.

## Kameras und Himmel {#creator-cameras}

Eine Szene kann bis zu acht Kameras enthalten. Unter Kameras wählt ein Klick auf einen Namen die Kamera und spielt sie (die Liste sagt läuft), und Neu, Duplizieren und Löschen ändern die Liste. Wähl die, die spielt, oder lass den Clip mit Schnitt (Beats), von 0 bis 32, alle paar Beats zwischen allen schneiden. Eine Kamera hat einen Abstand, einen Höhenwinkel, einen Startwinkel, ein Sichtfeld, eine Kreisgeschwindigkeit und ein Höhen-Schwanken. Rollen dreht das Bild um die Blickachse. Verschieben X, Y und Z verschieben den Punkt, auf den die Kamera schaut, in Szenenradien, und die Kamera geht mit. Einstellungslänge (Beats) hält diese Kamera für ihre eigene Zahl von Beats; 0 nimmt Schnitt (Beats). Himmel und Belichtung legen die Farben von Himmel, Horizont und Boden, die Himmelshelligkeit und die Belichtung fest. Der Himmel beleuchtet die Szene und spiegelt sich in glänzenden Objekten; er wird nicht als Hintergrund gezeichnet.

**Hintergrund und Transparenz.** Im Kasten Hintergrund der Szene zeichnet Transparenter Hintergrund die Szene ohne Hintergrund, sodass die Ebenen darunter durchscheinen (die Vorschau zeigt dahinter ein Schachbrett). Ist er aus, füllt Hintergrundfarbe den Hintergrund, wie bisher schwarz. Deckkraft der Szene blendet die ganze Szene samt Hintergrund aus, wie die Deckkraft einer Ebene, wird aber im Clip gespeichert. Die Live-Ausgaben (Ausgabefenster, Spout, NDI, eine Live-Aufnahme) bleiben deckend: Eine transparente Szene sieht man dort über Schwarz. Nur ein Offline-Render mit Transparenter Hintergrund behält die Transparenz, in einem Format, das sie kennt.

**Durchscheinende Objekte.** Die Auswahl Durchscheinende Objekte im Kasten Hintergrund legt fest, wie durchscheinende Objekte übereinander gezeichnet werden. Pro Objekt sortiert ist die alte Art und der Standard: von hinten nach vorn nach dem Abstand des Mittelpunkts jedes Objekts, bei zwei gleich weit entfernten entscheidet die Reihenfolge der Objektliste. Pro Objekt sortiert, stabile Reihenfolge entscheidet einen solchen Gleichstand nach den Objekten selbst (Größe und Material) und nimmt den Abstand von der Kamera zum Mittelpunkt, sodass die Reihenfolge der Liste das Bild nie ändert und ein Drehen der Kamera auf der Stelle die Reihenfolge nie ändert. Gewichtet gemischt, ohne Sortierung zeichnet alle durchscheinenden Objekte in einem Durchgang mit Gewichten nach der Tiefe, also wird nichts sortiert und die Liste spielt keine Rolle; das Bild ist eine Näherung der wahren Reihenfolge (ein nahes Objekt zählt mehr als ein fernes, und zwei sich kreuzende Objekte sehen in beiden Reihenfolgen gleich aus) und braucht Gleitkomma-Ziele auf der Grafikkarte, sonst gilt die stabile Reihenfolge.

**Gleiten.** Steht Zur nächsten Kamera gleiten über 0, springt die Kamera beim Schnitt nicht. Über den letzten Teil jeder Einstellung, 1,00 ist die ganze Einstellung, fährt sie in die Lage der nächsten Kamera, mit der Gleitkurve Weich oder Linear (dieselben Kurven wie die Keys der Show-Zeitleiste). Das Gleiten folgt der Beat-Uhr wie die Schnitte, es läuft also auch mit Tap-Tempo und MIDI-Clock.

**Musik auf der Kamera.** Die Zielliste einer Kamera-Zeile hat Zoom, Kreisen, Neigung, Rollen, Sichtfeld und Verschieben X, Y und Z. Ein Wert von 1,00 dreht die Kamera um 90 Grad um die Szene (Kreisen), neigt sie um 45 Grad (Neigung), rollt sie um 45 Grad (Rollen), weitet die Linse um 30 Grad (Sichtfeld) oder verschiebt den Blickpunkt um einen halben Szenenradius (Verschieben). Der Höhenwinkel bleibt zwischen plus und minus 85 Grad und das Sichtfeld zwischen 15 und 110.

**Kameras aus einem Modell.** Hat ein Modell der Szene Kameras, stehen sie unter Kameras in den Modellen. Kamera … verwenden fügt eine als Kamera der Szene ein, mit dem Sichtfeld aus der Datei. Es ist die Lage, die die Kamera der Datei in Ruhe hat, relativ zur Mitte und Größe der ganzen Szene; eine Animation der Kamera wird nicht abgespielt, sie folgt dem Modell nicht, wenn du es später verschiebst, und eine Kamera, die keine perspektivische ist, lässt sich nicht benutzen.

**Am Layer.** Für einen Szenen-Clip hat das Clip-Fenster einen Abschnitt Kamera mit Kamera kreisen (plus und minus 180 Grad), Kamera neigen (plus und minus 60) und Kamera-Sichtfeld (plus und minus 30). Sie kommen zur Kamera der Szene dazu und sind Steuerziele (`layer/N/camera-orbit`, `camera-tilt`, `camera-fov`), MIDI, OSC, die Weboberfläche und die Spuren der Show-Zeitleiste können sie also steuern; eine Kamerabewegung über die Zeit ist eine Spur mit Keys.

Der Schalter **Kamerabewegung in 3D-Szenen** unter Einstellungen, Leistung schaltet das alles ab: kein Gleiten, Rollen, Verschieben des Blickpunkts und keine Einstellungslänge, und die Kamera-Ziele und die drei Layer-Regler werden ignoriert. Schnitte und Zoom laufen weiter. Eine Szene, die nichts davon nutzt, wird wie bisher gespeichert und öffnet sich in älteren Programmen; eine, die es nutzt, braucht 0.69.0 oder neuer.

## Gemeinsame 3D-Welten {#shared-worlds}

Normalerweise zeichnet jeder 3D-Layer seine eigene Szene, und der obere Layer deckt den unteren zu. In einer gemeinsamen Welt werden die Layer in einen Raum mit einem Tiefenpuffer gezeichnet, ihre Objekte verdecken sich also dort, wo sie sich überlappen, und das richtige liegt vorn, egal welcher Layer oben ist. Jeder Layer behält seine eigene Szene, seine eigene Animation und seine eigenen Musikreaktionen und behält Effekte, Mischmodus und Deckkraft, weil er weiter in ein eigenes Bild gezeichnet wird.

Im Clip-Fenster eines Szenen-Clips hat der Abschnitt Gemeinsame 3D-Welt die Auswahl 3D-Welt: Eigene Szene (der alte Weg) oder Welt 1 bis 4. Stell die Layer, die sich treffen sollen, auf dieselbe Welt. Der unterste sichtbare Layer der Welt ist der Besitzer: Seine Kamera, seine Lichter und sein Himmel gelten für alle. Die anderen Layer werden relativ zu ihm platziert, mit Weltposition X, Y und Z (in Größen des Besitzers, minus 4 bis 4), Weltdrehung (minus 180 bis 180 Grad) und Weltgröße (0,1 bis 4; 1 passt den Layer an die Größe des Besitzers an). Der Besitzer lässt sich genauso relativ zur Kamera verschieben. Die vier Regler für Position und Drehung sind Steuerziele (`layer/N/world-x`, `world-y`, `world-z`, `world-yaw`), MIDI, OSC, die Weboberfläche, Makros und die Show-Zeitleiste können einen Layer also durch die Welt bewegen.

Was man wissen sollte: Eine durchscheinende Fläche mischt sich nur innerhalb ihres eigenen Layers mit dem, was dahinter liegt, nicht mit den Objekten eines anderen Layers. Ein Layer, der versteckt oder umgangen ist, eine Szene, die noch lädt, und ein Layer mit anderer Auflösung als der Besitzer zeichnen für sich allein. Ein Layer, der nicht der Besitzer ist, ignoriert seine eigene Kamera und seinen Zoom, weil eine Welt nur eine Ansicht hat. Szenen aus dem Clip Creator und glTF-Modelle benutzen die Lichter des Besitzers; die klassisch aussehenden eingebauten Szenen behalten ihre eigenen Lichter.

Der Schalter **Gemeinsame 3D-Welten** unter Einstellungen, Leistung schaltet das ab: Jeder Layer zeichnet wieder seine eigene Szene, egal auf welche Welt er gestellt ist. Ein Beispiel liegt in `docs/examples/shared-3d-world`: ein Arm und ein Würfel, zwei Clips, die sich im Raum überlappen, und ein Preset, das sie in Welt 1 stellt.

## Geometrie-Graphen {#geometry-graphs}

Ein Geometrie-Graph baut eine 3D-Form in ein paar Schritten, statt eine der eingebauten Formen zu nehmen: Man startet mit einer Form, macht sie rau, verdreht sie, wiederholt sie im Kreis und lässt die Musik sie aufblähen. Er steckt im Clip Creator und ist ein eigener Graph, nicht der Node-Editor für Effekte.

Hinzufügen, Geometrie-Graph fügt ein Objekt hinzu, das einen Graphen zeigt. Wähle im Ausklapp-Menü Graph einen aus oder drücke Neuer Graph; Graph duplizieren und Graph löschen tun, was sie sagen, und der Graph-Name lässt sich ändern. Darunter ist der Graph eine Liste von Nodes. Jede Zeile hat eine Art, einen oder zwei Eingänge (die Nodes davor) und ihre Werte; Node hinzufügen fügt eine Zeile an, Node entfernen nimmt eine weg. Das Eingangs-Menü bietet nur Nodes an, die keine Schleife ergeben. Eine Zeile unter der Liste zeigt Eckpunkte, Dreiecke und Instanzen des Ergebnisses und die Zeit, die es gedauert hat.

Die Arten von Nodes:
- **Grundform** ist der Start, eine der eingebauten Formen.
- **Unterteilen** teilt jedes Dreieck, 1 bis 4 Stufen. Jede Stufe macht etwa viermal so viele Dreiecke.
- **Transformation** verschiebt, dreht und skaliert die Form. Eine negative Skalierung spiegelt sie, und die Form bleibt massiv.
- **Rauschen** drückt die Oberfläche mit 3D-Rauschen hinein und heraus: Stärke (im Verhältnis zur Größe der Form), Frequenz, Oktaven (1 bis 4) und Startwert. Es wirkt am besten nach Unterteilen, weil eine grobe Form wenige Punkte zum Bewegen hat.
- **Verdrehung** dreht die Form um die senkrechte Achse, je höher, desto mehr (Grad pro Einheit).
- **Zusammenführen** fügt zwei Formen zu einer zusammen (der zweite Eingang wird benutzt).
- **Instanz** wiederholt die Form als Ring, Reihe, Raster oder Streuung, bis zu 1.024-mal. Anzahl, Radius, Abstand und Startwert legen das Muster fest, und Größen-Abweichung macht jede Kopie etwas größer oder kleiner. Alles vor einer Instanz ist eine Form, also muss Zusammenführen davor stehen, und eine Instanz lässt sich nicht noch einmal wiederholen.
- **Material** setzt Farbe, Metallisch, Rauheit, Glühen und Farben des Layers übernehmen für das Ergebnis. Ohne ihn gilt das Material des Objekts.
- **Audio** fügt eine Musik-Reaktion hinzu (Quelle, Reaktion und Stärke); ein Graph kann bis zu vier haben. Wählbar sind die Reaktionen, die die Form im Shader oder als Ganzes bewegen: Größe, Glühen, Verdrehung, Anheben, Farbverschiebung, Rauheit, Textur-Versatz X und Y, Aufblasen und Wellen. Die Kopien einer Instanz folgen ihnen gemeinsam.
- **Ausgabe** ist das Ende. Es muss genau eine geben.

Der Graph wird einmal berechnet, wenn die Szene lädt, und das Ergebnis wird behalten, die Musik baut ihn also nie neu. Deshalb sind die Musik-Reaktionen auf das beschränkt, was der Shader kann.

Ein Graph hat Grenzen: 48 Nodes, 200.000 Eckpunkte, 1.000.000 Indizes, 1.024 Instanzen und 4.000.000 gezeichnete Dreiecke pro Bild (die Dreiecke der Form mal die Instanzen). Jede Instanz ist ein eigener Zeichenaufruf, tausend Instanzen einer detailreichen Form sind also schwer; nimm für die Form, die du wiederholst, wenige Dreiecke. Wenn ein Graph eine Grenze überschreitet, in sich selbst zurückläuft, keine Ausgabe oder einen fehlenden Eingang hat, wird das Objekt weggelassen, die Meldung unter der Vorschau nennt den Node, und der Rest der Szene läuft weiter.

Der Schalter **Geometrie-Graphen** unter Einstellungen, Leistung schaltet das Ganze für Szenen aus, die ab dann geladen werden: Objekte mit einem Graphen werden weggelassen, und die Warnungen sagen es. Eine Szene mit einem Graphen wird als Version 5 gespeichert und braucht 0.71.0 oder neuer; eine ohne wird wie bisher gespeichert. Ein Beispiel liegt in `docs/examples/geometry-graph`: ein Ring aus 14 Steinen, der mit dem Kick wächst, und ein verdrehter Knoten, der mit dem Bass aufquillt.

Der Graph-Editor hat die Schaltfläche Zeichenfläche öffnen, die dieselben Nodes auf einer Fläche mit Verbindungen, Kommentaren, Suche sowie Kopieren und Einfügen zeigt.

## Vorlagen, Speichern und Benutzen {#creator-save}

Starte mit einer Vorlage (Menü Creator, Mit einer Vorlage starten, oder Datei, Öffnen im Fenster) oder mit einer leeren Szene über Neu. Speichern schreibt eine `.nyxclip`-Datei in den Ordner clips. Sie enthält die Szenenbeschreibung und als Kopien die .glb-Modelle und die PNG- oder JPEG-Texturen, die die Szene nutzt, bis zu 200 MiB, eine Datei reicht also, um eine Szene weiterzugeben. Sie erscheint dann in der Bibliothek unter Szenen als Scene: Name. Als Clip nutzen legt sie außerdem in die gewählte Zelle des Decks. Kopie speichern speichert die Szene unter einem neuen Namen.

In einer Szene lassen sich nur .glb-Modelle speichern. Eine .gltf-Datei, die getrennte Dateien braucht, steht in der Ansicht Dateien, lässt sich aber nicht nutzen. Rückgängig und Wiederherstellen (die Schaltflächen, Strg+Z und Strg+Y oder Strg+Umschalt+Z) gehen bis zu 64 Schritte zurück, und Strg+S speichert, solange der Clip Creator den Fokus hat und du nicht in einem Feld tippst. Du kannst die Tasten ändern, siehe [Eigene Tastenkürzel](#interface/own-shortcuts). Ein Stern im Titel heißt ungespeicherte Änderungen, und Neu oder Öffnen fragen vorher Die Szene hat ungespeicherte Änderungen. Verwerfen? Eine ungespeicherte Szene liegt im Ordner recovery, falls das Programm unerwartet schließt.

## Grenzen {#creator-limits}

| Was | Grenze |
| --- | --- |
| Objekte in einer Szene | 64 |
| Lichter | 4 |
| Kameras | 8 |
| Audio-Zeilen pro Objekt oder Licht | 4 |
| Animationszeilen pro Objekt | 2 |
| Kopien eines Wiederholens | 2 bis 64 |
| Verschachtelung von Eltern | 8 Ebenen |
| Rückgängig-Schritte | 64 |
| Namen | 64 Byte |
| Modelle und Texturen in einer `.nyxclip` | 200 MiB zusammen |

Die Grenzen für Modelle, etwa Eckpunkte und Dateigrößen, stehen in [Grenzen, die die Show schützen](#models/model-limits), und die Grenzen eines Geometrie-Graphen stehen oben.

> Hinweis: Der Clip Creator, seine Vorschau und die Alpha-Regeln wurden mit automatischen Prüfungen und einem Skriptlauf auf einem Software-Renderer (Mesa llvmpipe) getestet. Nichts wurde auf einer echten Grafikkarte, in 4K, unter Windows oder mit einem echten Empfänger ausprobiert, der Alpha liest, und auf echter Hardware wurden keine Bildzeiten gemessen. Eine echte Karte kann Blends anders runden oder die Gleitkomma-Ziele von Gewichtet gemischt ablehnen, dann gilt die stabile Reihenfolge.

# Text, Partikel und Effektketten {#generators}

Drei Werkzeuge, mit denen du eigene Inhalte ohne Shader machst: Text-Clips für Namen und Botschaften, Partikel-Clips für Funkeln, Schnee und Konfetti und Effektketten, die die Effekte einer Ebene speichern, damit du sie wieder verwenden kannst. Text und Partikel sind ganz normale Clips. Du legst sie in eine Zelle, spielst sie auf jeder Ebene, fügst Effekte hinzu, mischst sie über andere Ebenen und schickst sie wie jeden anderen Clip an alle Ausgänge.

## Das Fenster {#generators-window}

Creator, Text und Partikel... öffnet ein Fenster mit zwei Tabs, Text und Partikel. Creator, Effektketten... öffnet das Fenster für Ketten, und dasselbe Fenster öffnet sich über die Schaltfläche Effektketten... unter den Effekt-Slots einer Ebene oder des Masters.

- Oben im Tab Text öffnest du einen gespeicherten Text (Gespeicherten Text öffnen), und Neu beginnt einen frischen. Oben im Tab Partikel beginnst du mit einem eingebauten Clip, einem Grafikkarten-Clip oder einer Datei, die du gespeichert hast. Darunter sind die Einstellungen, daneben eine Live-Vorschau, die auf die laufende Musik reagiert.
- Als Clip speichern schreibt die Datei und legt den Clip kurz darauf in der Bibliothek unter dem Filter Generatoren ab. Läuft der Clip schon auf einer Ebene, wechselt er beim Spielen zur gespeicherten Fassung.
- Der Tab Partikel hat Ordner öffnen für deine Dateien, der Tab Text hat Schriften-Ordner öffnen. Im Clip-Fenster eines Text- oder Partikel-Clips öffnet Bearbeiten... dieses Fenster mit der Datei.

![Der Tab Text im Fenster Text und Partikel mit einer Vorschau](generators.webp)

## Text-Clips {#text-clips}

Ein Text-Clip zeigt einen Text mit durchsichtigem Hintergrund, die Ebene darunter bleibt also um die Buchstaben herum sichtbar. Er wird als kleine Datei im Ordner `texts` gespeichert und erscheint in der Bibliothek als Text: Name.

| Einstellung | Was sie tut |
| --- | --- |
| Das Textfeld | Bis zu 1000 Zeichen, 2000 Byte und 40 Zeilen. Zeilenumbrüche bleiben, wo du sie setzt. Ein längerer Text wird abgeschnitten, und das Fenster sagt es |
| Schrift | Die Schriften, die NyrexVJ gefunden hat, und deine eigenen Schriften aus dem Schriften-Ordner |
| Größe | Wie hoch der Text ist, als Anteil der Bildhöhe (0,02 bis 0,9) |
| Waagerechte und senkrechte Ausrichtung | Links, Mitte, Rechts und Oben, Mitte, Unten |
| Zeilenabstand, Buchstabenabstand, Paarweises Kerning | Abstand zwischen Zeilen (0,5 bis 3), zwischen Buchstaben (-0,5 bis 2) und das feine Einpassen von Buchstabenpaaren (an oder aus) |
| Umbruchbreite | Zeilen brechen bei diesem Anteil der Bildbreite um (0 bis 1). Bei 0 wird der Text nicht umbrochen |
| Position X und Y, Schatten | Wo der Text sitzt (-1 bis 1 auf beiden Achsen) und wie stark der Schatten ist (0 bis 1) |
| Farbe | Ebenenfarbe (die Farben der Ebene), Weiß oder Regenbogen |
| Animation, Animationstempo, Animationsstärke | Keine Animation, Schreibmaschine, Einblenden, Nach oben gleiten, Welle, Pulsieren, Dem Audiopegel folgen oder Hüpfen, und wie schnell (0,1 bis 4) und wie stark (0 bis 1) |

Die Animationen laufen nach der Uhr von NyrexVJ, bleiben also im Takt des Beats.

> Tipp: Mach einen Text nur mit einem Namen, leg ihn auf die oberste Ebene und passe ihn mit der Deckkraft und dem Mischmodus dieser Ebene ins Bild ein.

## Schriften und Zeichen {#text-fonts}

Leg deine eigenen `.ttf`-, `.otf`- oder `.ttc`-Dateien in den Ordner `fonts` (die Schaltfläche Schriften-Ordner öffnen zeigt ihn). NyrexVJ nutzt außerdem die Schriften deines Systems. Text wird als Unicode gelesen, Umlaute, Akzente, Symbole wie eine Musiknote, Griechisch, Kyrillisch und japanische oder chinesische Zeichen sind also möglich, solange die gewählte Schrift sie enthält.

> Hinweis: Ein Zeichen, das die Schrift nicht hat, erscheint als Fragezeichen, und das Fenster sagt es dir. NyrexVJ macht keinen Textsatz: Ligaturen, arabische und indische Schriften, Schrift von rechts nach links und farbige Emojis werden nicht unterstützt. Schriften liest eine kleine Bibliothek, die nicht für feindliche Dateien geschrieben ist, also nimm nur Schriften, denen du vertraust.

## Partikel-Clips {#particle-clips}

Ein Partikel-Clip zeigt viele kleine weiche Punkte, die an einem Ort entstehen, sich bewegen und verblassen. Sechs Clips kommen mit dem Programm (Sparks, Snow, Embers, Fountain, Confetti und Bubbles). Deine eigenen werden im Ordner `particles` gespeichert und erscheinen in der Bibliothek als Particles: Name.

| Gruppe | Einstellungen |
| --- | --- |
| Ausstoß | Partikel pro Sekunde (0 bis 2000), Stoß bei jedem Beat (0 bis 500), Lebensdauer (0,2 bis 10 Sekunden) und Lebensdauer-Abweichung (0 bis 1) |
| Bewegung | Geschwindigkeit (0 bis 3) und Geschwindigkeits-Abweichung (0 bis 1), Richtung (-360 bis 360 Grad), Streuung (0 bis 360 Grad), Schwerkraft (-3 bis 3), Luftwiderstand (0 bis 5), Turbulenz (0 bis 1), Wirbel (-4 bis 4) |
| Look | Größe (0,002 bis 0,25), Größe am Ende (0 bis 3), Größen-Abweichung, Einblenden und Weichheit (0 bis 1), Farbe (Ebenenfarben, Regenbogen oder Weiß), Licht addieren (Leuchten) |
| Quelle | Form (Punkt, Reihe, Ring, Rechteck), Ursprung X und Y (-1 bis 1), Ausdehnung (0 bis 1), Zufallswert |
| Musik | Pegel fügt Partikel hinzu (0 bis 4), Pegel vergrößert Partikel (0 bis 2), Pegel beschleunigt Partikel (0 bis 2) |
| Vorschau | Abspielen und Neustart, neben der Vorschau |

Der Beat löst den Stoß aus, auch wenn Partikel pro Sekunde auf 0 steht, und die Lautstärke der Musik steuert die drei Pegel-Regler. Mit derselben Datei und demselben Zufallswert bekommst du jedes Mal dieselbe Bewegung, praktisch, wenn ein Look sich wiederholen soll.

## GPU-Partikel {#gpu-particles}

Manche Partikel-Clips können auf der Grafikkarte statt auf dem Prozessor laufen. Die Karte hält dann jedes Partikel selbst und bewegt alle in einem Schritt pro Bild, deshalb passen weit mehr hinein als die 16.384 eines normalen Partikel-Clips: von 1.024 bis 1.048.576. Drei eingebaute Clips nutzen das, GPU Nebula, GPU Beat Burst und GPU Rain. Es ist experimentell und aus, bis du unter Einstellungen, Leistung, Text und Partikel die Option Experimentelle GPU-Partikel einschaltest, weil es noch niemand auf einer echten Grafikkarte ausprobiert hat.

| Einstellung | Was sie macht |
| --- | --- |
| Auf der Grafikkarte laufen lassen | Im Reiter Partikel unter Grafikkarte. Macht aus einem Partikel-Clip einen GPU-Clip, und die Datei merkt es sich |
| Partikel-Vorrat | Wie viele Partikel die Karte hält, 1.024 bis 1.048.576. Ist der Vorrat voll, werden die ältesten Partikel für neue wiederverwendet |
| Wirbel | Schiebt die Partikel um die Quelle herum. Das geht auch auf dem Prozessor |
| Partikel pro Sekunde, Stoß bei jedem Beat | Bei einem GPU-Clip bis zu 200.000 pro Sekunde und 100.000 bei jedem Beat |
| Grafikspeicher für GPU-Partikel | In Einstellungen, Leistung. Alle GPU-Clips zusammen bleiben in diesem Budget, 8 bis 512 MB, am Anfang 64 MB |

Jedes Partikel kostet 64 Byte Grafikspeicher, also fassen 64 MB rund eine Million Partikel. Ein Clip, der nicht ins Budget passt, bekommt einen kleineren Vorrat, und passt nicht einmal der kleinste, läuft er auf dem Prozessor.

![Der Reiter Partikel mit dem Clip GPU Nebula, der auf der Grafikkarte läuft](gpu-particles.webp)

> Hinweis: Ist die Einstellung aus, kann der Grafiktreiber es nicht, lassen sich die Shader nicht übersetzen oder meldet der Treiber einen Fehler, läuft der Clip mit weniger Partikeln auf dem Prozessor, und das Fenster sagt warum. Auf dem Prozessor sieht ein GPU-Clip dünner aus, weil viel weniger Partikel hineinpassen.

## Grenzen, die die Show schützen {#generator-limits}

Text und Partikel können den Rechner nie übernehmen. Eine Datei kann keine dieser Grenzen anheben, und ein Clip, der auf keiner Ebene liegt, kostet nichts.

| Was | Grenze |
| --- | --- |
| Gleichzeitig lebende Partikel | Einstellungen, Leistung, Text und Partikel, Partikel-Obergrenze pro Ebene: 64 bis 16.384, Voreinstellung 2048. Bei je 24 Byte sind 16.384 Partikel 384 KiB Grafikspeicher |
| Neuere Partikel, wenn die Grenze erreicht ist | Werden verworfen, und das Fenster zeigt, wie viele, damit das Bild flüssig bleibt |
| Ein Text | Bis zu 1000 Zeichen, 40 Zeilen und ein Bild der Buchstaben von höchstens 4 MiB, im Hintergrund gemacht, damit ein langer Text die Show nie anhält |
| GPU-Partikel | Einstellungen, Leistung, Text und Partikel, Grafikspeicher für GPU-Partikel: 8 bis 512 MB, 64 Byte je Partikel, bis zu 1.048.576 je Clip und 200.000 neue Partikel pro Sekunde |
| Dateien | je 32 KiB, 64 je Art, Namen bis 64 Byte |

> Warnung: Ist eine Text- oder Partikeldatei beschädigt oder lässt sich die Schrift nicht lesen, bleibt nur dieser Clip leer und sagt warum. Die Ebenen darunter spielen weiter. Einstellungen, Leistung, Text und Partikel können alle diese Clips aus der Bibliothek ausblenden.

> Hinweis: Text- und Partikel-Clips wurden mit automatischen Prüfungen und auf einem Software-Renderer getestet. Sie wurden nicht auf einer echten Grafikkarte und nicht unter Windows ausprobiert, und niemand hat gemessen, wie schnell eine Karte sie zeichnet.

## Effektketten {#effect-chains}

Eine Kette sind die vier Effekte einer Ebene oder des Masters, gespeichert mit ihren Einstellungen und ihrer Reaktion auf die Musik. Sie ist ein Rezept für die vier Effekt-Slots, die es schon gibt, keine neue Art von Effekt.

1. Stell die Effekte einer Ebene ein und drück dann Effektketten... unter den Effekt-Slots.
2. Gib unter Aktuelle Effekte als Kette speichern einen Namen und eine Kurzbeschreibung (bis zu 200 Byte) ein und drück Kette speichern. Die Schaltfläche braucht einen Namen und mindestens einen Effekt in den Slots.
3. Um eine Kette später zu nutzen, wähl unter Gilt für eine Ebene oder den Master, wähl die Kette aus und drück Anwenden. Sie ersetzt die vier Slots dieser Ebene, und Strg+Z macht es rückgängig.
4. Nach Name, Beschreibung oder Effekt suchen findet Ketten, und Vorschau zeigen zeichnet die gewählte Kette auf einem Testbild, bevor du sie anwendest.

Exportieren kopiert eine Kette an einen Pfad, den du eintippst (ein Ordner oder eine Datei mit der Endung `.nyxchain`), und Importieren liest eine `.nyxchain`-Datei von einem Pfad. Ketten-Ordner öffnen zeigt den Ordner. Benutzt eine Kette einen Effekt, den es auf deinem Rechner nicht gibt, zum Beispiel einen Node-Effekt von jemand anderem, nennt das Fenster ihn, behält die anderen Effekte und lässt den Slot leer. Eine Kette mit mehr als vier Effekten wird mit einem Hinweis gekürzt. Eine beschädigte Datei, eine Datei über 32 KiB oder eine Datei in einem anderen Format wird abgelehnt und ändert nichts. Eine Kettendatei sind Daten: Sie wird beim Lesen geprüft, und nichts darin wird je ausgeführt.

![Das Fenster Effektketten mit der Liste, der Suche und der Vorschau](effect-chains.webp)

## Dateien und Weitergeben {#generator-files}

Alles in diesem Kapitel ist eine kleine Textdatei im Datenordner. Du kannst sie auf einen anderen Rechner kopieren oder einem Freund schicken.

| Datei | Ordner | Was sie enthält |
| --- | --- | --- |
| `.nyxtext` | `texts` | Einen Text-Clip |
| `.nyxpart` | `particles` | Einen Partikel-Clip |
| `.nyxchain` | `chains` | Eine Kette aus vier Effekten |
| `.ttf`, `.otf`, `.ttc` | `fonts` | Deine eigenen Schriften |

Show-Pakete packen diese Dateien noch nicht ein. Der Plan eines Exports nennt Text- und Partikel-Clips als Clips, die der andere Rechner haben muss, kopiere die Dateien also von Hand. Startoptionen öffnen die Fenster beim Start von NyrexVJ: `--generators`, `--chains` und `--gpu-particles`, siehe [Die Befehlszeile](#cli).

# Der Node-Effekt-Editor {#nodes}

Mit dem Node-Editor baust du einen Effekt oder einen Deck-Übergang ohne Code. Du setzt Nodes, verbindest sie mit Linien, und NyrexVJ macht aus dem Graphen einen Shader. Dieses Kapitel zeigt das Fenster, die Arbeit im Graphen, Gruppen und Kommentare, jeden Node, die Dateien und die Grenzen.

## Was er macht {#nodes-what}

Du verbindest Nodes für Bilder, Audio, Beats, LFOs, Mathe, Farbe, Verzerrung, Rauschen und Formen, und NyrexVJ macht aus dem Graphen einen einzigen Shader. Das Ergebnis ist ein normaler Effekt: Er steht in der Bibliothek als Node: Name, passt in jeden Slot eines Layers oder des Masters, hat bis zu vier Regler und kann die Makros, das Audio und den Beat lesen. Der ganze Graph wird ein Shader mit einem Zeichenvorgang, wie bei einem von Hand geschriebenen Effekt.

## Schnellstart {#nodes-quick}

1. Öffne den Editor über Creator, Node-Effekt-Editor, oder über Nodes bearbeiten unter einem Node-Effekt im Effekt-Rack. Du kannst NyrexVJ auch mit `--node-editor` starten, siehe [Die Befehlszeile](#cli).
2. Drück Neu und wähl Neuer Effekt, oder drück Beispiele erstellen für vier fertige Effekte: Wavy Rainbow, Mirror Swirl, Kick Pulse und Trails.
3. Klick mit rechts in den Graphen und such einen Node. Zieh von einem Ausgangs-Pin rechts an einem Node zu einem Eingangs-Pin links an einem anderen, um sie zu verbinden. Der Output-Node ist das Ende jedes Effekts.
4. Der Effekt wird 0,35 Sekunden nach deiner letzten Änderung gespeichert und neu gebaut, nie solange du die Maustaste hältst oder tippst.
5. Drück Zu Layer hinzufügen, um den Effekt in den ersten freien Slot des gewählten Layers zu legen.

![Der Node-Effekt-Editor mit einem Graphen aus verbundenen Nodes](node-editor.webp)

## Das Fenster {#nodes-window}

Die obere Leiste und das Seitenfeld des Editors haben diese Bedienelemente.

| Bedienelement | Was es tut |
| --- | --- |
| Neu | Öffnet ein Menü mit Neuer Effekt und Neuer Übergang. |
| Effekt öffnen... | Die Liste der Dateien im Ordner nodes. Ein Übergang hat das Wort Übergang hinter seinem Namen. |
| Namensfeld | Der Name des Effekts. Er steht in der Bibliothek als Node: und der Name. Ein neuer Name wird übernommen, wenn du das Feld verlässt. |
| Löschen | Fragt Diesen Effekt löschen? und entfernt dann die Datei aus dem Ordner nodes. |
| Anordnen | Setzt die Nodes in Spalten von den Eingängen zum Ausgang. |
| Gruppe | Macht aus den gewählten Nodes eine Gruppe. Abgedimmt, bis du Nodes wählst. |
| Einrasten | Nodes rasten beim Verschieben an einem Raster von 16 Einheiten ein. Alt halten, um frei zu verschieben. Anfangs an. |
| Übersicht | Eine kleine Karte des ganzen Graphen unten rechts, der sichtbare Teil als gelber Rahmen. Klicken oder darin ziehen verschiebt die Ansicht. Anfangs an. |
| Zu Layer hinzufügen | Legt den Effekt in den ersten freien Slot des gewählten Layers. Abgedimmt bei einem Übergang und in einer Gruppe. |
| Dateipfad, Exportieren, Importieren | Tipp einen Pfad ein. Exportieren kopiert den geöffneten Effekt an diesen Pfad, Importieren liest einen Effekt von dort. Auch eine `.nyxfx`-Datei, die du auf das NyrexVJ-Fenster ziehst, wird importiert. |
| Beispiele erstellen | Schreibt die vier Beispiel-Effekte in den Ordner nodes. Es sagt dir, wenn sie schon da sind. |
| Effekt-Regler | Im Seitenfeld: vier Zeilen, Steuerung 1 bis 4. Jede hat eine Beschriftung und einen Standardwert von 0 bis 1. |
| Gewählter Node | Im Seitenfeld: Name und Gruppe des gewählten Nodes und wie oft er das Bild liest. |
| Zoom | Im Seitenfeld: die Schaltflächen zum Heraus- und Hineinzoomen, der Zoom in Prozent und Zurücksetzen für 100 Prozent. |

Unten links im Graphen stehen die Zahl der Nodes und Verbindungen, der Zoom (20 bis 300 Prozent) und wie viele Nodes gewählt sind. Sind zwei oder mehr Nodes gewählt, hat das Rechtsklick-Menü eines Nodes Links ausrichten, Oben ausrichten und Von links nach rechts oder von oben nach unten verteilen. Die Kopfzeilen der Nodes haben eine Farbe je Kategorie: Input rot, Shape orange, Noise ocker, Colour gelb, Vector lila, Maths blau, Distort türkis, Filter grün.

Die Statuszeile unter dem Graphen ist grün, wenn der Graph in Ordnung ist. Sie sagt Der Effekt lässt sich kompilieren oder Der Übergang lässt sich kompilieren, wie viele Textur-Zugriffe der Graph hat, und nutzt das vorherige Bild, wo das so ist. Ist etwas falsch, ist die Zeile rot und nennt den Node und das Problem. Die letzte Zeile sagt Gespeichert oder Speichere...

## Im Graphen arbeiten {#nodes-graph}

| Aktion | So geht es |
| --- | --- |
| Node hinzufügen | Rechtsklick auf leere Fläche, zum Suchen tippen oder im Menü eine Gruppe von Nodes öffnen, dann den Node anklicken |
| Node verschieben | Ziehen. Alle gewählten Nodes und Kommentare bewegen sich zusammen |
| Verbinden | Von einem Ausgangs-Pin (rechts) auf einen Eingangs-Pin (links) ziehen |
| Verbindung entfernen | Einen verbundenen Eingang wegziehen, oder rechts auf den Node klicken und Eingänge trennen oder Ausgänge trennen wählen |
| Wert ändern | Das Wertefeld ziehen, oder doppelklicken oder Strg+Klick und eine Zahl tippen. Ein Listenwert (Shape, Mode, Edges) öffnet ein Menü |
| Node löschen | Wählen und Entf oder Rücktaste drücken, oder Rechtsklick, Löschen. Der Output-Node lässt sich nicht löschen |
| Duplizieren | Strg+D oder Rechtsklick, Duplizieren |
| Ansicht verschieben | Mittlere Maustaste, oder auf leerer Fläche ziehen |
| Ansicht zoomen | Strg und das Mausrad zoomt zur Maus hin; `=` und `-` zoomen hinein und heraus, `0` geht zurück auf 100 Prozent |
| Rückgängig und Wiederherstellen | Strg+Z, und Strg+Y oder Strg+Umschalt+Z |
| Aufräumen | Die Schaltfläche Anordnen setzt die Nodes in Spalten von den Eingängen zum Ausgang |
| Mehrere wählen | Strg+Klick auf Nodes, oder Strg+Klick oder Umschalt+Ziehen auf leerer Fläche für einen Rahmen |
| Alles wählen | Strg+A |
| Kopieren, Ausschneiden, Einfügen | Strg+C, Strg+X, Strg+V |
| Gruppieren | Auswahl gruppieren oder Strg+G |
| Gruppe öffnen | Doppelklick auf den Gruppen-Node, oder Rechtsklick und Gruppe öffnen. Zurück verlässt sie |
| Kommentar | Rechtsklick auf leere Fläche, Kommentar hinzufügen |

Eingänge mit einer Verbindung zeigen kein Wertefeld, weil die Verbindung gewinnt. Ein Eingang ohne Verbindung zeigt seinen eigenen Wert, der fest in den Shader eingebaut wird. Eine neue Verbindung in einen Eingang, der schon eine hat, ersetzt die alte.

Es gibt vier Arten von Werten: Number (ein Wert), Vector 2 (eine Position), Colour (Rot, Grün, Blau) und Colour with alpha. Eine Zahl kann einen Vektor oder eine Farbe speisen (sie wird in jeden Teil kopiert). Eine Farbe kann eine Farbe mit Alpha speisen (Alpha ist 1) und umgekehrt (Alpha fällt weg). Ein Vector 2 und eine Farbe lassen sich nicht mischen. Nodes, die mit mehreren Arten arbeiten, etwa Add, Mix und Clamp, nehmen die breiteste Art ihrer Eingänge. Eine Verbindung, die eine Schleife ergäbe oder sich nicht umwandeln lässt, wird beim Loslassen abgelehnt.

## Gruppen, Kommentare, Kopieren und Einfügen {#nodes-groups}

Eine Gruppe macht aus ein paar Nodes einen einzigen Node. Wähle die Nodes, drück Auswahl gruppieren (Strg+G) und gib der Gruppe einen Namen. Der Gruppen-Node hat die Ein- und Ausgänge, die die gewählten Nodes zum Rest des Graphen hatten. Doppelklick auf einen Gruppen-Node öffnet ihn zum Arbeiten, mit Zurück verlässt du die Gruppe wieder. In einer Gruppe sind Group-Input-Nodes die Eingänge des Gruppen-Nodes und Group-Output-Nodes seine Ausgänge. Der Standardwert eines Zahlen-Eingangs ist der Wert, der am Gruppen-Node steht, er wirkt also wie eine Einstellung der Gruppe. Deine Gruppen im Hinzufügen-Menü listet die Gruppen des Effekts, und du kannst eine beliebig oft einsetzen.

- Eine Gruppe wird in der Datei des Effekts gespeichert. Das Kopieren der Datei nimmt die Gruppen mit, und wer Nodes, die eine Gruppe nutzen, in einen anderen Effekt einfügt, bringt die Gruppe mit.
- Änderst du eine Gruppe, werden alle Gruppen-Nodes dieses Effekts angepasst. Eine Verbindung, die nicht mehr passt, wird entfernt.
- Gruppen können Gruppen enthalten, bis zu 4 Ebenen tief. Eine Gruppe darf nur Gruppen benutzen, die vor ihr definiert sind, eine Schleife aus Gruppen lässt sich also nicht schreiben.
- Eine Gruppe wird in den Graphen eingesetzt, bevor der Shader gebaut wird, ein Effekt mit Gruppen ist also weiterhin ein Shader mit einem Zeichenvorgang. Die Grenzen unten zählen die Nodes nach diesem Schritt.
- In einer Gruppe baut der Editor keinen Shader. Er zeigt einen Hinweis, und der ganze Effekt wird geprüft, wenn du zurückgehst. Rückgängig und Wiederherstellen arbeiten auf einer Ebene: Öffnest oder verlässt du eine Gruppe, beginnt der Verlauf neu.
- Der Output-Node lässt sich nicht in eine Gruppe setzen, und Group-Input- und Group-Output-Nodes lassen sich nicht noch einmal gruppieren.

Ein Kommentar ist ein farbiger Kasten mit bis zu 200 Byte Text, der sagt, was ein paar Nodes tun. Rechtsklick auf leere Fläche und Kommentar hinzufügen wählen, doppelklicken oder rechts klicken und Text bearbeiten ändert den Text, an der Ecke ziehen macht ihn größer. Ein Graph kann 32 Kommentare in 6 Farben haben, und sie werden mit der Datei gespeichert.

Strg+C, Strg+X und Strg+V kopieren, schneiden und fügen die gewählten Nodes über die Zwischenablage des Systems ein, auch in einen anderen Effekt oder ein anderes NyrexVJ. Die Zwischenablage enthält einfachen Text, der mit `nyrexvj-graph-fragment` beginnt. Der Text sagt, aus welcher Art Graph er stammt, ein Teil eines Effekts lässt sich also nicht in einen Ereignis-Graphen einfügen. Text aus einem anderen Programm, ein Teil aus einem neueren Programm, ein Teil über 256 KiB und ein beschädigter Teil werden mit einer Meldung abgelehnt und ändern nichts. Ein Einfügen hält jede Grenze des Graphen ein, lässt aus, was nicht passt, und sagt, dass einige Teile nicht eingefügt werden konnten. Die Suche im Hinzufügen-Menü findet einen Node anhand von Teilen seines Namens, in beliebiger Reihenfolge.

## Zeichenfläche für Ereignis- und Geometrie-Graph {#nodes-canvas}

Dieselbe Zeichenfläche wird an zwei weiteren Stellen benutzt. Das Fenster der Ereignis-Automatik hat eine Ansicht Liste und eine Ansicht Zeichenfläche für dieselben Regeln, siehe [Ereignis-Automatik](#timeline/timeline-events). Der Geometrie-Graph-Editor des Clip Creators hat Zeichenfläche öffnen, siehe [Geometrie-Graphen](#creator/geometry-graphs). Beide zeichnen die Nodes mit ihren Verbindungen, mit Suche, Kommentaren, Rahmenauswahl, Kopieren, Ausschneiden, Einfügen, Duplizieren, Nodes anordnen, Alles anzeigen und den Prüfungen des Graphen an den Nodes (rot bei einem Fehler, gelb bei einer Warnung, die Meldung als Tooltip).

- Solange die Zeichenfläche den Fokus hat oder die Maus darüber ist, gelten die Tasten des Editors: Entf oder Rücktaste, Strg+C, Strg+X, Strg+V, Strg+D, Strg+A, Strg+Z, Strg+Y oder Strg+Umschalt+Z, `=`, `-` und `0` für den Zoom und F, um alles ins Bild zu bringen. Du kannst sie ändern, siehe [Eigene Tastenkürzel](#interface/own-shortcuts).
- Die Zeichenfläche ändert nichts an der Logik.
- Rückgängig und Wiederherstellen haben in der Ereignis-Zeichenfläche 64 Schritte. Der Geometrie-Graph benutzt das Rückgängig des Clip Creators.
- Gruppen gibt es in diesen beiden Graphen nicht.

> Hinweis: Die Zeichenflächen des Ereignis- und des Geometrie-Graphen wurden mit Unit-Tests, einem Skriptlauf der Fenster und gerenderten Bildern ausprobiert, nicht mit einem Menschen an einer Maus. Ziehen, Rahmenauswahl und das Kontextmenü dieser Zeichenflächen wurden in keinem Test angeklickt.

## Übergänge aus Nodes {#nodes-transitions}

Neu, Neuer Übergang macht einen Graphen mit den Nodes From Picture, To Picture und Progress und einem Output-Node. From Picture und To Picture geben an einer Position die Farbe des Bildes, das der Übergang verlässt, und des Bildes, zu dem er geht, und Progress läuft von 0 bis 1, solange der Übergang läuft. Ein neuer Graph mischt beide nach dem Fortschritt.

- Der Übergang wird als `.nyxtr`-Datei im Ordner nodes gespeichert. Eine Shader-Datei mit demselben Namen landet im Shader-Ordner. Der Übergang steht in der Übergangsliste unter Deine Übergänge und wird gezeichnet wie ein selbst geschriebener, auch mit dem Ausweichen auf eine einfache Überblendung, wenn der Shader ausfällt.
- Die erste Zeile der Shader-Datei sagt, dass sie aus einem Übergangs-Graphen gemacht wurde. NyrexVJ ersetzt und entfernt nur Dateien mit dieser Zeile, eine Shader-Datei, die du mit demselben Namen selbst geschrieben hast, wird also nie angefasst, und der Editor sagt es.
- Die Statuszeile sagt Der Übergang lässt sich kompilieren, wenn der Graph vollständig ist. Ein Graph ohne Verbindung von From Picture und To Picture zum Output wird mit einer Meldung abgelehnt.
- From Picture, To Picture und Progress gibt es nur in Übergangs-Graphen. Nodes, die die Makros, das Audio, das vorherige Bild oder eine Person lesen, gibt es nur in Effekten.

Wie du einen Übergang für ein Deck wählst, steht in [Eigene Übergänge](#decks/custom-transitions). Übergänge lassen sich auch als Shader-Dateien schreiben, siehe [Übergänge als Shader-Dateien](#shaders/shader-transitions).

## Die 103 Nodes {#nodes-catalogue}

Die Namen von Nodes, Pins und Optionen sind in jeder Sprache englisch, ebenso die Meldungen des Graphen. Die Tabellen listen, was ein Node tut, seine Eingänge, seine Optionen (die Werte am Node selbst) und seine Ausgänge. Nodes lesen das Bild, die Audio-Analyse, den Beat, die acht Makros und die vier Regler. Ein LFO-Node läuft im Shader auf der Beat-Clock und folgt der Sync-Quelle ganz ohne Prozessorarbeit. Zu den 103 Nodes für Effekte kommen drei, die es nur in Übergangs-Graphen gibt, und acht, die es nur innerhalb einer Gruppe gibt.

### Input {#nodes-cat-input}

| Node | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Picture | Das Bild, das in den Effekt kommt, mit Alpha. | - | - | Colour |
| Previous Picture | Das fertige Bild des vorigen Frames, für Feedback. Braucht einen zweiten Bildpuffer. | - | - | Colour |
| UV | Die Position im Bild, von 0 bis 1 ab der linken unteren Ecke. | - | - | UV |
| Centered UV | Die Position mit 0,0 in der Mitte, x mit dem Seitenverhältnis korrigiert. | - | - | UV |
| Time | Sekunden seit dem Start des Programms. | - | - | Seconds |
| Beat | Die Beat-Position, sie zählt mit jedem Beat um eins hoch. | - | - | Beats |
| Audio | Die Audio-Analyse: Bass, Mitten, Höhen, der Gesamtpegel und der Kick-Impuls. | - | - | Bass, Mid, High, Level, Kick |
| Spectrum | Das Audio-Spektrum an einer Position von 0 (tief) bis 1 (hoch). | Position | - | Value |
| Waveform | Die Audio-Wellenform an einer Position von 0 bis 1. | Position | - | Value |
| Control | Der Wert des Effekt-Reglers 1 bis 4, also der Regler des Effekts. | - | Control (1 bis 4, ganze Zahlen) | Value |
| Macro | Der Wert des Makros 1 bis 8 der Komposition. | - | Macro (1 bis 8, ganze Zahlen) | Value |
| LFO | Ein niederfrequenter Oszillator auf der Beat-Clock: Ein Zyklus dauert die gewählte Zahl von Beats. | - | Shape (Sine, Triangle, Saw, Square); Beats per cycle (0,25 bis 64) | Value |
| Number | Eine feste Zahl. | - | Value (-16 bis 16) | Value |
| Colour | Eine feste Farbe. | - | Red (0 bis 1); Green (0 bis 1); Blue (0 bis 1) | Colour |
| Vector 2 | Ein festes Zahlenpaar. | - | X (-2 bis 2); Y (-2 bis 2) | Vector |

### Maths {#nodes-cat-maths}

| Node | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Add | A plus B. Funktioniert mit Zahlen, Vektoren und Farben. | A, B | - | Result |
| Subtract | A minus B. | A, B | - | Result |
| Multiply | A mal B. | A, B | - | Result |
| Divide | A geteilt durch B, gegen eine Division durch null geschützt. | A, B | - | Result |
| Minimum | Das Kleinere von A und B für jede Komponente. | A, B | - | Result |
| Maximum | Das Größere von A und B für jede Komponente. | A, B | - | Result |
| Mix | A zu B nach Amount (0 ergibt A, 1 ergibt B). | A, B, Amount | - | Result |
| Clamp | Begrenzt den Wert auf den Bereich zwischen Lowest und Highest. | Value, Lowest, Highest | - | Result |
| Absolute | Der Absolutwert. | Value | - | Result |
| Negate | Der Wert mit umgedrehtem Vorzeichen. | Value | - | Result |
| Fraction | Der Teil nach dem Komma. | Value | - | Result |
| Floor | Rundet ab. | Value | - | Result |
| Sine | Der Sinus eines Winkels im Bogenmaß. | Radians | - | Result |
| Cosine | Der Kosinus eines Winkels im Bogenmaß. | Radians | - | Result |
| Power | Base hoch Exponent. Eine Base unter 0,00001 wird vorher auf diesen Wert angehoben. | Base, Exponent | - | Result |
| Smooth Step | Eine weiche Stufe von 0 auf 1 zwischen From und To. | From, To, Value | - | Result |
| Step | 0 unter der Kante, 1 ab der Kante. | Edge, Value | - | Result |
| Length | Die Länge einer Zahl, eines Vektors oder einer Farbe. | Value | - | Length |
| Map Range | Bildet einen Wert von einem Bereich auf einen anderen ab und begrenzt ihn auf den neuen Bereich. | Value, From low, From high, To low, To high | - | Result |
| Modulo | Der Rest nach dem Teilen durch den Teiler, bei positivem Teiler immer positiv. | Value, Divisor | - | Result |
| Sign | -1 unter null, 0 bei null, 1 über null. | Value | - | Result |
| Square Root | Die Quadratwurzel; Werte unter null zählen als null. | Value | - | Result |
| Round | Rundet auf die nächste ganze Zahl. | Value | - | Result |
| Ceiling | Rundet auf die nächste ganze Zahl auf. | Value | - | Result |
| Tangent | Der Tangens, gehalten zwischen -1000 und 1000. | Value | - | Result |
| Exponent | e hoch den Wert, der Wert gehalten zwischen -16 und 16. | Value | - | Result |
| Logarithm | Der natürliche Logarithmus; Werte nahe null oder darunter zählen als 0.00001. | Value | - | Result |
| Ping Pong | Geht alle 2 Einheiten von 0 auf 1 und zurück auf 0, eine Dreieckswelle. | Value | - | Result |
| Angle | Die Richtung des Punkts X, Y in Umdrehungen (-0,5 bis 0,5). | Y, X | - | Turns |
| Compare | 1, wenn der Test stimmt, sonst 0. | A, B | Test (A greater than B, A less than B, A about B) | Result |
| Switch | B, wenn Choose B 0,5 oder mehr ist, sonst A. | A, B, Choose B | - | Result |
| Random | Eine Zufallszahl von 0 bis 1 für jede Position, bei gleichem Seed in jedem Bild gleich. | UV, Seed | - | Value |

### Vector {#nodes-cat-vector}

| Node | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Make Vector 2 | Baut aus X und Y ein Zahlenpaar. | X, Y | - | Vector |
| Make Colour | Baut aus Rot, Grün und Blau eine Farbe. | Red, Green, Blue | - | Colour |
| Add Alpha | Fügt einer Farbe einen Alpha-Wert hinzu. | Colour, Alpha | - | Colour |
| Split Colour | Teilt eine Farbe in Rot, Grün, Blau und Alpha. | Colour | - | Red, Green, Blue, Alpha |
| Split Vector 2 | Teilt ein Zahlenpaar in X und Y. | Vector | - | X, Y |

### Colour {#nodes-cat-colour}

| Node | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Hue Shift | Dreht den Farbton. Ein Amount von 1 ist eine volle Drehung. | Colour, Amount | - | Colour |
| Saturation | 0 ergibt Grau, 1 lässt die Farbe, wie sie ist, über 1 ist stärker. | Colour, Amount | - | Colour |
| Brightness Contrast | Addiert Helligkeit und skaliert den Kontrast um das mittlere Grau. | Colour, Brightness, Contrast | - | Colour |
| Invert | Invertiert die Farbe nach Amount. | Colour, Amount | - | Colour |
| Luminance | Die Helligkeit einer Farbe als eine Zahl. | Colour | - | Luminance |
| Rainbow Palette | Eine Regenbogenfarbe für eine Position, die Palette der Rainbow-Clips. | Position | - | Colour |
| Blend | Blendet eine obere Farbe über eine Grundfarbe. | Base, Top, Amount | Mode (Mix, Add, Multiply, Screen, Difference) | Colour |
| Posterize | Teilt jeden Kanal in eine Anzahl Stufen. | Colour, Levels | - | Colour |
| Threshold | Eine Maske, die 1 ist, wo die Helligkeit über dem Wert liegt, mit weicher Kante. | Colour, Level, Softness | - | Mask |
| Gamma | Biegt die Helligkeit; über 1 heller, unter 1 dunkler. | Colour, Gamma | - | Colour |
| Tint | Färbt das Bild nach seiner Helligkeit mit einer Farbe. | Colour, Tint, Amount | - | Colour |
| Colour Ramp | Drei Farben entlang einer Position von 0 bis 1, mit verschiebbarer Mitte. | Position, First, Middle, Last, Middle at | - | Colour |
| Hue Saturation Value | Macht eine Farbe aus Farbton (0 bis 1 ist einmal herum), Sättigung und Helligkeit. | Hue, Saturation, Value | - | Colour |

### Distort {#nodes-cat-distort}

| Node | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Rotate | Dreht die Position um die Mitte. 1 ist eine volle Drehung. | UV, Angle | - | UV |
| Zoom | Zoomt in die Mitte hinein (über 1) oder heraus (unter 1). | UV, Amount | - | UV |
| Move | Verschiebt die Position. | UV, X, Y | - | UV |
| Mirror | Spiegelt das Bild an der senkrechten Mittellinie, an der waagerechten Mittellinie oder an beiden. Jede Option ist 0 (aus) oder 1 (an). | UV | Mirror left to right (0 bis 1, ganze Zahlen); Mirror top to bottom (0 bis 1, ganze Zahlen) | UV |
| Kaleidoscope | Ein Kaleidoskop mit 2 bis 32 Segmenten. | UV, Segments, Rotation | - | UV |
| Swirl | Verdreht das Bild um die Mitte innerhalb eines Radius. | UV, Amount, Radius | - | UV |
| Wave | Lässt die Position mit Sinus und Kosinus über die Zeit wellen. | UV, Amount, Frequency, Speed | - | UV |
| Pixelate | Rastet die Position auf ein Raster mit der gegebenen Zahl von Zellen ein. | UV, Cells | - | UV |
| Polar | Macht aus der Position Winkel und Abstand von der Mitte. | UV | - | UV |
| Tile | Wiederholt das Bild in gespiegelten Kacheln. | UV, Count | - | UV |
| Lens | Eine Tonnen- (positiv) oder Kissenverzerrung (negativ) wie von einer Linse. | UV, Strength | - | UV |
| Sample Picture | Liest das eingehende Bild an einer Position. Edges bestimmt, was außerhalb des Bildes geschieht. | UV | Edges (Clamp, Repeat, Mirror) | Colour |
| Shear | Neigt das Bild seitlich oder nach oben und unten. | UV, X, Y | - | UV |
| Ripple | Ringe, die wie auf Wasser von der Mitte nach außen laufen. | UV, Amount, Frequency, Speed | - | UV |
| Displace | Schiebt die Position um einen Wert in eine Richtung, zum Beispiel aus einem Noise-Node. | UV, Value, Direction, Amount | - | UV |
| Scroll | Bewegt das Bild endlos mit einem Tempo in X und Y, an den Rändern wiederholt es sich. | UV, Speed X, Speed Y | - | UV |
| Flip | Spiegelt das ganze Bild von links nach rechts, oben nach unten oder beides. | UV | Flip left to right, Flip top to bottom | UV |

### Noise {#nodes-cat-noise}

| Node | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Noise | Weiches Value-Rauschen, das sich über die Zeit bewegt. | UV, Scale, Speed | - | Value |
| Fractal Noise | Fraktales Rauschen aus 1 bis 5 Lagen. | UV, Scale, Speed | Octaves (1 bis 5, ganze Zahlen) | Value |
| Cells | Der Abstand zum nächsten Punkt eines bewegten Zellenmusters. | UV, Scale, Speed | - | Distance |
| Static | Feines Rauschen wie bei einem alten Fernseher, in jedem Bild neu. | UV, Speed | - | Value |
| Ridged Noise | Fraktales Rauschen, zu scharfen Graten gefaltet. | UV, Scale, Speed | Octaves (1 bis 5) | Value |

### Shape {#nodes-cat-shape}

| Node | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Circle | Ein weicher Kreis als Maske von 0 bis 1. | Position, Radius, Softness | - | Mask |
| Box | Ein weiches Rechteck als Maske von 0 bis 1. | Position, Width, Height, Softness | - | Mask |
| Rings | Bewegte Ringe. | Position, Frequency, Speed | - | Value |
| Gradient | Ein gerader Verlauf von 0 bis 1 in einem Winkel. | UV, Angle | - | Value |
| Polygon | Eine regelmäßige Form mit 3 bis 12 Seiten. | Position, Sides, Radius, Softness | - | Mask |
| Star | Ein Stern mit 2 bis 16 Zacken; Inner legt fest, wie tief die Zacken gehen. | Position, Points, Radius, Inner, Softness | - | Mask |
| Ring | Eine Kreislinie mit einer Dicke. | Position, Radius, Thickness, Softness | - | Mask |
| Line | Eine gerade Linie durch die Position in einem Winkel. | Position, Angle, Width, Softness | - | Mask |
| Checker | Ein Schachbrettmuster mit quadratischen Feldern. | UV, Cells | - | Value |
| Stripes | Weiche Streifen in einem Winkel, die sich bewegen können. | UV, Frequency, Angle, Speed | - | Value |

### Filter {#nodes-cat-filter}

| Node | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Blur | Eine Unschärfe des eingehenden Bildes mit 2 bis 16 Messpunkten auf einer Scheibe. | UV, Radius | Samples (2 bis 16, ganze Zahlen) | Colour |
| Edges | Ein Kantenfinder auf der Helligkeit des eingehenden Bildes. Er liest das Bild 4 Mal. | UV, Strength | - | Value |
| Sharpen | Macht Kanten schärfer. | UV, Amount | - | Colour |
| Colour Split | Schiebt Rot und Blau in eine Richtung auseinander, wie eine schlechte Linse. | UV, Amount, Angle | - | Colour |
| Glow | Lässt helle Stellen über ihre Umgebung strahlen. | UV, Radius, Strength, Threshold | - | Colour |

### Transition (nur in Übergangs-Graphen) {#nodes-cat-transition}

| Node | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| From Picture | Die Farbe des Bildes, das der Übergang verlässt, an einer Position. | Vector 2 (die Position, standardmäßig die Bildposition) | - | Colour with alpha |
| To Picture | Die Farbe des Bildes, zu dem der Übergang geht, an einer Position. | Vector 2 (die Position, standardmäßig die Bildposition) | - | Colour with alpha |
| Progress | Wie weit der Übergang ist, von 0 am Anfang bis 1 am Ende. | - | - | Number |

### Group (nur in einer Gruppe) {#nodes-cat-group}

| Node | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Group Input (Number, Vector 2, Colour, Colour with alpha) | Ein Eingang des Gruppen-Nodes. | - | Default (nur bei Number) | Der Typ des Nodes |
| Group Output (Number, Vector 2, Colour, Colour with alpha) | Ein Ausgang des Gruppen-Nodes. | Der Typ des Nodes | - | - |

### Output {#nodes-cat-output}

| Node | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Output | Das Ergebnis des Effekts. Es muss genau einen geben, und seine Farbe ist das, was der Effekt zurückgibt. | Colour | - | - |

## Regler, Dateien und Weitergeben {#nodes-share}

Jeder Effekt hat vier Regler. Unter Effekt-Regler gibst du jedem eine Beschriftung mit bis zu 24 Zeichen und einen Standardwert, und ein Regler ohne Beschriftung wird am Effekt nicht angezeigt. Ein Control-Node liest einen davon, ein Macro-Node liest eines der acht Makros der Komposition, ein Graph kann also den Makro-Reglern folgen, MIDI oder OSC, die darauf gelegt sind, und der Modulation. Regler, Makros und LFO-Nodes sind Werte, die der Shader während des Laufs bekommt, ihre Änderung kostet also nichts. Eine Zahl, die du in einen Eingang ohne Verbindung tippst, wird in den Shader-Text eingebaut, und ihre Änderung baut den Shader neu.

Ein Effekt ist eine `.nyxfx`-Datei im Ordner `nodes` des Datenordners, siehe [Dateien und der Datenordner](#files/data-where). Ein Übergang ist eine `.nyxtr`-Datei im selben Ordner. Die Dateien sind einfacher Text (JSON) und enthalten nur Nodes des Katalogs, Verbindungen und Zahlen. Eine Datei kann keinen Shader-Code enthalten, eine Datei von jemand anderem kann also im schlimmsten Fall einen langsamen oder abgelehnten Effekt ergeben, innerhalb der Grenzen unten.

- Zum Weitergeben schick die Datei, kopiere sie mit Exportieren an einen Pfad, oder zieh eine Datei auf das NyrexVJ-Fenster, um sie zu importieren. Importieren überschreibt nie: Ein vorhandener Name bekommt eine Nummer.
- Eine Datei ohne Gruppen, Kommentare, Node-Beschriftungen und Übergangs-Modus wird als Version 1 geschrieben. Eine Datei, die eines davon nutzt, wird als Version 2 geschrieben. Ein Programm älter als 0.90.0 liest Version 1 und lehnt Version 2 mit einer Meldung ab, die die Version nennt.
- Eine Datei mit höherer Version, falschem Format, mehr als 96 Nodes oder 256 Verbindungen oder mehr als 256 KiB wird mit einer Meldung abgelehnt, die den Grund nennt, und nichts ändert sich.
- Node-Effekte stehen hinter den eingebauten Effekten an jeder Stelle, wo Effekte gewählt werden können: in der Ansicht Effekte der Bibliothek, im Rack, in Presets, auf der Seite Steuerung und bei MIDI. Ein Preset speichert den Namen. Fehlt die Datei auf einem anderen Computer, lädt das Preset trotzdem, der Slot bleibt leer und eine Warnung nennt den Effekt. Kopiere die `.nyxfx`-Datei zusammen mit dem Preset.
- Löschst du eine `.nyxfx`-Datei, während das Programm läuft, bleibt der Effekt bis zum nächsten Start mit der Meldung "The effect file is gone" in der Bibliothek, weil die Effekte auf Layern ihren Platz behalten müssen.

## Grenzen und was passiert, wenn ein Graph falsch ist {#nodes-limits}

| Grenze | Wert |
| --- | --- |
| Nodes in einem Graphen | 96 |
| Verbindungen in einem Graphen | 256 |
| Zugriffe auf das eingehende Bild pro Pixel | 64 (Blur zählt seine Messpunkte, Edges zählt 4) |
| Größe einer `.nyxfx`-Datei | 256 KiB |
| Node-Effekte in der Bibliothek | 64 |
| Länge einer Reglerbeschriftung | 24 Zeichen |
| Output-Nodes | Genau einer |
| Gruppen in einer Datei | 16 |
| Tiefe von Gruppen in Gruppen | 4 |
| Ein- und Ausgänge einer Gruppe | 8 auf jeder Seite |
| Nodes und Verbindungen nach dem Einsetzen der Gruppen | 384 und 1.024 |
| Kommentare in einem Graphen | 32, je 200 Byte |
| Teil in der Zwischenablage | 256 KiB |

- Ein Graph wird als Ganzes geprüft, bevor ein Shader gebaut wird. Ein leerer Graph, zu viele Nodes, ein unbekannter Node, ein zweiter oder fehlender Output-Node, eine Verbindung zu einem fehlenden Pin, ein Eingang mit zwei Verbindungen, eine Schleife, eine Art, die sich nicht kombinieren lässt, und zu viele Bildzugriffe werden mit einer Meldung an dem Node abgelehnt, der sie verursacht.
- Macht eine Änderung den Graphen ungültig, läuft der letzte gute Shader weiter, der Effekt zeigt eine rote Markierung in der Effektliste und im Rack, und die Meldung steht am Node. Ein Effekt, der nie kompiliert hat, wird übersprungen, und das Bild läuft unverändert durch.
- Der Shader wird anhand seines Textes zwischengespeichert. Das Verschieben von Nodes, der Name des Effekts und Nodes, die nicht zum Output führen, ändern nichts am Text und lösen deshalb keinen Neubau aus.
- Previous Picture braucht für seinen Effekt einen zweiten Bildpuffer und kostet Videospeicher im Verhältnis zur Bildgröße. Es ist der einzige Node, der das tut, und die Statuszeile sagt, wann er benutzt wird.

> Hinweis: Der Node-Editor wurde mit Skripten, einem Benchmark und einem Skriptlauf des Editors auf einem Software-Renderer (Mesa llvmpipe) getestet. Er wurde nicht auf einer echten Grafikkarte ausprobiert und nicht unter Windows ausgeführt, das nur gebaut wurde. Der Editor wurde mit einer skriptgesteuerten Maus und Tastatur bedient, nicht von einem Menschen mit Tablet oder Touchscreen, das Gefühl beim Ziehen wurde also nicht beurteilt. Die Beispiele wurden an einem Testbild angesehen, nicht in einer echten Show, und die Kosten von Node-Effekten in einer Show wurden nicht gemessen.
# Live-Quellen: Spout, NDI und Kameras {#live-sources}

## Spout-Eingang {#spout-input}

Vier Clips, Spout Input 1 bis 4, zeigen das Bild, das ein anderes Programm über Spout sendet, zum Beispiel Unreal Engine, TouchDesigner oder ein Spiel. Leg einen in eine Zelle, wähl ihn und such den Sender im Clip-Fenster aus. Automatisch nimmt den ersten Sender, der nicht die Ausgabe von NyrexVJ selbst ist.

Das Bild wird ohne Strecken in den Layer eingepasst und läuft wie jeder Clip durch die Layer-Effekte. Es verbindet sich neu, wenn der Sender zurückkommt, und zeigt einen Platzhalter, solange keiner da ist. Kommt das Bild auf dem Kopf an, hak Bild vertikal spiegeln an. Spout funktioniert nur unter Windows.

Das Clip-Fenster hat eine Liste Spout-Sender mit Automatisch und jedem Sender, den es findet, oder Keine Spout-Sender gefunden. Die Liste aktualisiert sich von selbst etwa einmal pro Sekunde. Darunter liest du den Zustand. Verbinde... heißt, dass ein Sender gefunden wurde. Verbunden mit, der Name des Senders, die Größe und die Bildrate heißen, dass Bilder ankommen. Warte auf einen Sender. Bis einer ankommt, zeigt der Clip einen Platzhalter. heißt, dass keiner da ist. Bild vertikal spiegeln ist eine Einstellung für alle vier Spout-Clips.

Spout reicht eine gemeinsame Textur der Grafikkarte weiter. Sender und NyrexVJ müssen auf demselben Computer laufen, mit demselben Windows-Benutzer und auf derselben Grafikkarte. Stell auf einem Laptop mit zwei Grafikkarten in den Windows-Grafikeinstellungen für beide Programme dieselbe ein. Der Sender muss zu Spout 2.007 kompatible gemeinsame Texturen nutzen. Bisher hat kein Test Spout auf einem echten Windows-Computer laufen lassen, probiere es also vor der Show mit deinem Sender aus. Wie das Bild von NyrexVJ an OBS geht, steht unter [Das Bild an OBS schicken](#outputs/obs).

## NDI-Eingang {#ndi-input}

Vier Clips, NDI Input 1 bis 4, zeigen das Bild eines anderen Programms oder Computers im Netzwerk. NDI-Sender werden automatisch aufgelistet. Automatisch nimmt den ersten Sender, der nicht die Ausgabe von NyrexVJ ist. NDI braucht die NDI-Runtime, die NyrexVJ nicht mitliefert. Installiere die kostenlosen NDI Tools von ndi.video. Das Clip-Fenster hat eine Schaltfläche zur Download-Seite.

Öffne das Clip-Fenster eines NDI-Clips, dann sucht NyrexVJ im Hintergrund nach Sendern. Wähle Automatisch oder einen Namen aus der Liste. Quellen im Netzwerk: zeigt, wie viele es gefunden hat. Ein Name, der gespeichert ist, aber nicht im Netzwerk auftaucht, bleibt gewählt und wird immer wieder gesucht, das Bild kommt also zurück, sobald der Sender wieder da ist. Die Suche endet etwa vier Sekunden, nachdem das Fenster den Clip nicht mehr zeigt. Die Wahl wird in den Programmeinstellungen gespeichert und nicht im Preset, weil die Namen von Computer zu Computer verschieden sind.

Ohne die Runtime sagt das Clip-Fenster NDI-Runtime nicht gefunden und listet die Dateien auf, nach denen gesucht wurde. Unter Windows ist das Processing.NDI.Lib.x64.dll, zuerst in dem Ordner, den die Variable NDILIB_REDIST_FOLDER nennt, falls du sie gesetzt hast. Unter Linux sind es libndi.so.6, dann libndi.so.5, dann libndi.so, zuerst in den Ordnern, die NDI_RUNTIME_DIR_V6 und NDI_RUNTIME_DIR_V5 nennen. Die Variable NYREXVJ_NDI_LIB kann eine einzelne Datei nennen. Ist sie gesetzt, wird nichts anderes versucht. Die NDI-Einstellungen unter Einstellungen, Ausgabe zeigen eine Zeile NDI-Runtime: mit der Version, die die Runtime meldet, oder Version nicht gemeldet. Video-Verbindungen zeigt sie auch.

NDI ist hier nur Video, der Ton eines Senders wird nicht gelesen. Das Bild kommt als UYVY an und wird auf der Grafikkarte umgerechnet. Eine Quelle mit Alpha soll mit ihrem Alpha ankommen, das lief aber noch nie mit einer echten Quelle. Ist das Rendern langsamer als der Sender, werden ältere Bilder verworfen und als übersprungen gezählt, das Bild auf dem Schirm ist also nie älter als das zuletzt empfangene. Ein Format, das NyrexVJ nicht nutzen kann, wird im Clip-Fenster als nicht unterstützt gezeigt, mit dem Grund.

NDI wurde nur gegen eine Ersatz-Bibliothek geprüft. Die echte NDI-Runtime wurde nie geladen und es gab keinen zweiten NDI-Computer, NDI 6 bleibt also ungeprüft. Prüfe NDI vor der Show mit den kostenlosen NDI Tools. Für ein Programm auf demselben Windows-Computer kannst du stattdessen Spout nehmen.

## Kameras und Capture-Karten {#cameras}

Vier Clips, Camera 1 bis 4, zeigen eine Webcam oder eine Capture-Karte. Das Clip-Fenster listet die Kameras mit einer Schaltfläche Aktualisieren. Auflösung und Bildrate sind Anfragen an das Gerät, und Kameras antworten mit ihrem nächstliegenden Modus. Kameras brauchen die FFmpeg-Bibliotheken samt der Geräte-Bibliothek.

Solange das Clip-Fenster eines Kamera-Clips offen ist, wird die Liste alle 30 Sekunden neu gelesen, und alle 5 Sekunden, solange sie leer ist. Aktualisieren sucht sofort noch einmal, steck das Gerät also zuerst an und drück es dann. Keine lässt den Platz leer. Eine Capture-Karte, die das System als Kamera zeigt, funktioniert genauso, und eine SDI-Eingangskarte, die als Kamera auftaucht, auch. Die Wahl der Kamera wird in den Programmeinstellungen gespeichert und nicht im Preset, weil die Gerätenamen von Computer zu Computer verschieden sind.

Auflösung bietet Auto, 640 x 480, 1280 x 720, 1920 x 1080, 2560 x 1440 und 3840 x 2160. Bildrate bietet Auto, 24, 25, 30, 50, 60 und 120 fps. Die Startwerte sind 1280 x 720 bei 30 fps. Auto überlässt die Wahl dem Gerät. Beide Einstellungen gelten für alle vier Kamera-Plätze gemeinsam. Eine Kamera bietet feste Modi und der nächstliegende wird genutzt, sie kann also eine andere Größe liefern als die, die du angefragt hast. Das Clip-Fenster zeigt die Größe, die wirklich ankommt. Bei einer Anfrage über 640 x 480 bei 30 Bildern pro Sekunde fragt NyrexVJ zuerst nach MJPEG, das über USB weniger Bandbreite braucht, und greift auf das Format der Kamera zurück, wenn das scheitert.

Das Bild geht so, wie es kommt, an die Grafikkarte und wird dort umgerechnet. NyrexVJ nimmt die Farbmatrix BT.709 ab 720 Zeilen und BT.601 darunter, mit dem begrenzten Bereich von Video. Ein Bild, das FFmpeg als Vollbereich meldet, behält ihn.

Unter Linux öffnet NyrexVJ Kameras über Video4Linux2, unter Windows über DirectShow. Keine echte Kamera und keine echte Capture-Karte wurde probiert. Die Formatverhandlung, die MJPEG-Anfrage, das Ein- und Ausstecken eines Geräts und DirectShow unter Windows liefen nie auf echter Hardware. Prüfe deine Kamera vor der Show mit dem Clip.

## Netzwerk-Streams: RTSP, SRT und UDP {#network-streams}

Vier Clips, Stream Input 1 bis 4, zeigen einen Video-Stream aus dem Netzwerk, zum Beispiel von einer IP-Kamera (RTSP), einem Encoder oder einem anderen Computer (SRT) oder von einem Programm, das MPEG-TS-Pakete schickt (UDP). Sie sind standardmäßig aus. Wähle einen Stream-Input-Clip und setze im Clip-Fenster den Haken bei Netzwerk-Stream-Eingänge erlauben. Solange der Haken fehlt, wird keine Verbindung aufgebaut und kein Port geöffnet.

Gib die Adresse im Feld Adresse ein und drücke Enter. NyrexVJ nimmt nur drei Arten von Adressen an: rtsp:// (wird über TCP gelesen, mit Benutzername und Passwort in der Adresse, falls die Kamera sie braucht), srt:// und udp://. Beispiele: rtsp://192.168.1.20:8554/live, srt://host:9000, srt://192.168.1.5:9000?mode=listener und udp://@192.168.1.5:5000. Alles andere, etwa eine Datei, eine Webseite oder ein Befehl, wird mit einer Meldung abgelehnt. Ein Passwort in der Adresse wird im Fenster und im Log versteckt. Das Passwort und eine SRT-Passphrase werden in der separaten Datei stream_secrets.json im Datenordner gespeichert und nicht in settings.json. Gib diese Datei nicht weiter. Sie ist eine reine Textdatei, wer dein Benutzerprofil lesen kann, kann sie also lesen.

Eine UDP-Adresse und eine SRT-Adresse mit mode=listener öffnen einen Port an diesem Computer und warten auf einen Sender. Nenne in der Adresse die Adresse einer einzelnen Netzwerkkarte (udp://@192.168.1.5:5000) oder nimm 127.0.0.1, wenn der Sender auf diesem Computer läuft. Eine Adresse ohne Host, etwa udp://@:5000, würde auf jeder Netzwerkkarte lauschen. Sie wird mit einer Meldung und einer Schaltfläche, Nur dieser Computer, abgelehnt, die sie auf 127.0.0.1 ändert; das Kontrollkästchen Auf allen Netzwerkadressen lauschen neben der Adresse erlaubt sie. Eine Einstellungsdatei, die so eine Adresse schon enthält, läuft unverändert weiter. Das Clip-Fenster zeigt den Port in Orange. Jeder, der den Computer über diesen Port erreicht, kann ein Bild schicken. Nutze das nur in einem Netzwerk, dem du vertraust, und gib den Port in der Firewall bewusst frei. Wenn es geht, lass NyrexVJ lieber selbst eine Verbindung zum Sender aufbauen.

Das Profil bestimmt, wie viel Verzögerung du in Kauf nimmst. Niedrige Latenz hält fast keinen Puffer und kann in einem schlechten Netz ruckeln. Ausgewogen ist der Standard. Weich puffert etwa eine Sekunde und fängt Schübe ab. Im Clip-Fenster stehen der Zustand, die Größe, der Codec, die Bildrate, die Verzögerung vom Dekodieren bis zum Upload, der Jitter und die Zahl der Aufholsprünge. Fällt der Stream zu weit zurück, springt NyrexVJ zum nächsten Keyframe und zählt einen Aufholsprung. Hört der Sender auf, bleibt das letzte Bild oder der Platzhalter stehen und der Eingang verbindet sich von selbst neu.

Das Profil ist eine Einstellung für alle vier Stream-Clips. So verhalten sich die drei Profile:

| Profil | Erlaubter Rückstand vor einem Aufholsprung | SRT-Latenz |
| --- | --- | --- |
| Niedrige Latenz | 0,4 s | 120 ms |
| Ausgewogen | 1 s | 250 ms |
| Weich | 2 s | 800 ms |

Die SRT-Latenz gilt nur für SRT. Ein Aufholsprung passiert, wenn das Bild eine halbe Sekunde lang später ist als der erlaubte Rückstand. Der Decoder wird geleert und der Eingang wartet auf den nächsten Keyframe, höchstens 2 Sekunden lang. Der Decoder läuft auf dem Prozessor, nicht auf der Grafikkarte. In einem schwachen Netz nimm Weich.

Ein Stream hat hier keinen Ton, nur das Bild. HDR- und 10-Bit-Streams werden ohne Tone Mapping als normales 8-Bit-Video gezeigt. Streams sind bewusst begrenzt: nur Video, die Codecs H.264, H.265, AV1, MJPEG, MPEG-2, VP8 und VP9, eine Seitenlänge von 16 bis 8192 Pixeln und insgesamt höchstens 8192 x 4608 Pixel. Eine Adresse darf höchstens 1.024 Zeichen haben. Ein Stream außerhalb dieser Grenzen wird mit einer Meldung abgelehnt. Der Eingang braucht die FFmpeg-Bibliotheken, und der FFmpeg-Build muss das Protokoll enthalten, zum Beispiel SRT.

Das Bild wird mit der Farbmatrix, die der Stream nennt, Rec. 709 oder Rec. 601, in 8 Bit umgerechnet. Ein Stream, der keine nennt, wird ab 720 Zeilen als Rec. 709 gelesen und darunter als Rec. 601. Der volle Bereich wird nur genutzt, wenn der Stream es sagt. Die Farben wurden nie gegen eine Referenz mit einem anderen Programm verglichen.

Wenn eine Adresse nicht funktioniert, sagt das Clip-Fenster, warum. Ist NyrexVJ der SRT-Caller, hängt es nach Eingabe-/Ausgabefehler einen Hinweis an, der danach gewählt wird, wie schnell die Verbindung gescheitert ist. Die Grenze ist die Hälfte der Verbindungs-Zeitüberschreitung (connect_timeout), das sind 4 Sekunden, wenn du in der Adresse nichts anderes setzt.

- Kein SRT-Sender hat rechtzeitig geantwortet. Prüfe Adresse, Port, Firewall und Netzwerk. Der Versuch hat die halbe Zeitüberschreitung oder länger gedauert, es war also niemand da.
- Die SRT-Verbindung ist sofort fehlgeschlagen. Prüfe den Namen des Computers und die Passphrase; der Sender hat die Verbindung möglicherweise abgelehnt. Sie ist schnell gescheitert und die Adresse nennt einen Computernamen.
- Die SRT-Verbindung wurde sofort abgelehnt. Die Passphrase ist vermutlich nicht auf beiden Seiten gleich, oder der Sender verschlüsselt nicht. Sie ist schnell gescheitert und die Adresse enthält eine Passphrase.
- Die SRT-Verbindung wurde sofort abgelehnt. Der Sender verlangt möglicherweise eine Passphrase. Sie ist schnell gescheitert und die Adresse enthält keine.

Der Hinweis ist eine Vermutung aus der Zeit. Ein Sender, der aus einem anderen Grund ablehnt, etwa wegen einer Stream-ID, die er nicht annimmt, wurde nicht probiert und bekommt vermutlich denselben Hinweis wie bei einer falschen Passphrase. Ist NyrexVJ der Listener, zeigt eine falsche Passphrase gar nichts, weil ein Listener innerhalb eines einzigen Versuchs wartet und der Sender stillschweigend abgewiesen wird. Der Modus rendezvous wird mit einer Meldung abgelehnt: Nimm mode=caller oder mode=listener. Ein abgelehnter RTSP-Login zeigt im Clip-Fenster Server returned 401 Unauthorized (authorization failed), auf Englisch. Das wurde nur mit einem kleinen Testserver probiert.

Ein verschlüsselter Stream von einem Sender mit libsrt 1.5.3 an NyrexVJ als Listener wurde in den Tests von NyrexVJ nach etwa 4 Sekunden geschlossen, weil dieser ältere Sender einen Schlüssel nie bestätigt hat. Ohne Passphrase hielt er, und mit NyrexVJ als Caller hielt er auch. Neuere Sender-Versionen wurden nicht probiert. Wenn es geht, lass NyrexVJ die Verbindung zum Sender aufbauen.

NyrexVJ wurde mit erzeugten Sendern (FFmpeg und ein kleiner Testserver) auf einem Computer getestet, nicht mit echten Kameras, einem echten Netzwerk, Windows oder neben VRChat. Ebenfalls nie probiert: H.264 oder H.265 über RTSP, Multicast, OBS, vMix oder ein Hardware-Encoder als Sender und vier 1080p- oder 4K-Streams gleichzeitig. Die Tests mit Paketverlust liefen nur Sekunden lang. Teste deinen Stream vor der Show. Die NDI-Einstellungen zeigen jetzt, welche Version die NDI-Runtime meldet, oder dass sie keine meldet. Die Einzelheiten, die Zahlen und die Grenzen stehen in docs/STREAMS.md des Projekts.

## Netzwerk-Ausgabe: SRT und RTSP {#network-output}

Seit 0.93.0 kann NyrexVJ das Bild des Hauptausgangs als Video-Stream an einen anderen Computer oder an einen Streaming-Server schicken. Die Funktion ist standardmäßig aus und startet nie von selbst, auch nicht, wenn eine Adresse gespeichert ist: Du drückst Netzwerk-Ausgabe starten (Einstellungen, Ausgabe, Netzwerk-Ausgabe, oder im Menü Ausgabe). Solange sie aus ist, gibt es keinen Encoder, keinen Thread und keine Verbindung.

Gib die Adresse im Feld Adresse ein und drücke Enter. Es gibt drei Arten von Adressen:

- srt://empfaenger:9000. NyrexVJ verbindet sich mit einem Empfänger, der schon wartet (SRT-Caller).
- srt://:9000?mode=listener. NyrexVJ öffnet den Port und wartet, bis sich ein Empfänger verbindet (SRT-Listener). Das öffnet einen Port an diesem Computer. Nutze es nur in einem Netzwerk, dem du vertraust, und gib den Port in der Firewall bewusst frei. Das Fenster zeigt den Port in Orange.
- rtsp://server:8554/live. NyrexVJ sendet über TCP an einen RTSP-Server, der schon läuft, zum Beispiel MediaMTX. Die Adresse braucht einen Pfad und nimmt keine Optionen an.

NyrexVJ startet selbst keinen RTSP-Server. Man kann also nicht mit rtsp:// direkt von NyrexVJ abrufen. Wenn Zuschauer das Bild per RTSP abholen sollen, sende an einen Server und lass die Zuschauer den Server öffnen. udp:// und alle anderen Adressen werden mit einer Meldung abgelehnt. Ein Passwort in der Adresse wird im Fenster und im Log versteckt und in stream_secrets.json statt in settings.json gespeichert.

Das Profil bestimmt, wie viel Verzögerung du in Kauf nimmst. Niedrige Latenz nutzt eine SRT-Latenz von 120 ms, alle halbe Sekunde ein Keyframe und eine Warteschlange von 3 Bildern und lässt bei schwacher Verbindung früher Bilder weg. Ausgewogen nutzt 250 ms, eine Sekunde und 6 Bilder. Weich nutzt 800 ms, zwei Sekunden und 10 Bilder und verträgt mehr Verluste. Codec bietet H.264 an und, wenn Grafikkarte und FFmpeg-Build es können, H.264 und HEVC auf der Grafikkarte; was auf diesem Computer nicht funktioniert, steht nicht in der Liste. Größe, Bildrate und Qualität bestimmen den Stream. Die Seite zeigt die zu erwartende Bitrate.

Das Bild ist dasselbe wie bei der Aufnahme: das Hauptbild in der gewählten Größe, ohne Transparenz. Es gibt keinen Ton. Der Encoder ist der der Aufnahme, deshalb gilt alles, was die Aufnahme zu Formaten und zur Grafikkarte sagt, auch hier. Die Bilder, die auf den Encoder warten, brauchen Speicher auf der Prozessor-Seite: mit Ausgewogen ein Pool von 9 Bildern zu je Breite mal Höhe mal 4 Byte, etwa 71 MiB bei 1920 x 1080.

Bricht die Verbindung ab oder ist noch kein Empfänger da, läuft NyrexVJ weiter und versucht es von selbst neu, nach 0,5 s, 1 s, 2 s und so weiter bis höchstens alle 10 s. Ohne Verbindung werden gar keine Bilder aufgenommen, es staut sich nichts und die Show wird nicht langsamer. Ist die Verbindung wieder da, beginnt der Stream mit einem Keyframe, damit ein Empfänger sofort ein Bild zeigen kann. Ein Empfänger, der einige Sekunden keine Daten annimmt (je nach Profil 1,5, 3 oder 6 s), gilt als verloren. Die Seite zeigt den Zustand (Verbinde, Warte auf einen Empfänger, Sendet, neuer Versuch in), die Zahl der Neuverbindungen, wie viel gesendet wurde und wie viele Bilder nicht gesendet wurden. Bei SRT wird ein Empfänger, der verschwindet, ohne die Verbindung zu schließen, erst nach etwa 5 Sekunden bemerkt.

Sendest du als SRT-Caller, werden dieselben Hinweise wie bei den Stream-Eingängen an die Meldung gehängt. Lehnt ein RTSP-Server den Login ab, sagt der Status entweder Server returned 401 Unauthorized (authorization failed) oder Invalid data found when processing input, beides auf Englisch. In den Tests gaben 8 von 12 Läufen den ersten Text und 4 den zweiten, und warum, ist nicht bekannt. In einem Test wurde eine verschlüsselte Ausgabe in der Rolle Listener von einem Empfänger abgelehnt, der FFmpeg 6.1.1 mit libsrt 1.5.3 war. Dieselben zwei FFmpeg-Builds scheitern ohne NyrexVJ genauso, es sieht also nach einer Unverträglichkeit zwischen zwei Bibliotheks-Versionen aus. Teste deinen Empfänger vor der Show mit der Passphrase.

Video-Verbindungen, unter der Netzwerk-Ausgabe auf derselben Seite, zeigt mit Absicht drei Zeilen, weil jede einen anderen Stand der Prüfung hat. Netzwerk (SRT, RTSP) lief gegen FFmpeg und einen Testserver. NDI zeigt die Version, die die NDI-Runtime meldet. Der NDI-Code wurde nur mit einer Ersatz-Bibliothek geprüft, nie mit der echten Runtime. SDI sagt Keine SDI-Ausgabe: FFmpeg nicht gefunden, oder Keine SDI-Ausgabe mit diesem FFmpeg (Dieses FFmpeg hat keine DeckLink-Unterstützung. NyrexVJ enthält das Blackmagic-SDK nicht.), oder, seit 0.121.0, SDI-Ausgabe über DeckLink kann gestartet werden, wenn das FFmpeg, das NyrexVJ gefunden hat, DeckLink-Unterstützung hat.

Mit so einem FFmpeg zeigt der SDI-Abschnitt Nach SDI-Geräten suchen, eine Liste der DeckLink-Geräte, die FFmpeg meldet, SDI-Modus (1080p von 23,98 bis 60, 1080i 50 und 59,94, 720p 50 und 59,94, 2160p 25 und 50) und SDI-Ausgabe starten. Die Ausgabe sendet dasselbe Bild wie die Netzwerk-Ausgabe: 8 Bit 4:2:2 mit Rec.-709-Farben im begrenzten Bereich, SDR, auf die Größe des Modus skaliert, wenn sie abweicht. Den Takt gibt die Karte vor: Ist kein neues Bild fertig, wird das letzte noch einmal gesendet. Bietet die Karte den Modus nicht, ist sie belegt oder verschwindet sie, sagt die Zeile warum, und die Ausgabe versucht es alle zwei Sekunden neu. Der Abschnitt zählt gesendete, wiederholte und übersprungene Bilder. Über SDI wird kein Ton gesendet. Ein 1080i-Modus sendet jedes Bild als beide Halbbilder, zwischen den beiden Halbbildern gibt es also keine Bewegung.

Die SDI-Ausgabe braucht ein FFmpeg mit DeckLink-Unterstützung (und damit mit dem Blackmagic-SDK) und eine DeckLink-Karte. NyrexVJ enthält keinen Teil des SDK. FFmpeg erlaubt DeckLink-Unterstützung nur zusammen mit seiner Nonfree-Build-Option, und ein so gebautes FFmpeg darf nicht weitergegeben werden, das FFmpeg, das NyrexVJ herunterlädt oder mitliefert, kann sie also nicht haben: Du baust oder besorgst so ein FFmpeg selbst und legst es dorthin, wo NyrexVJ nach FFmpeg sucht. Es waren weder eine Karte noch so ein FFmpeg da, die Ausgabe lief also nur gegen einen Ersatz, den FFmpeg für Tests anbietet. Eine Karte, die das System als Kamera zeigt, funktioniert weiter als Kamera-Eingang, siehe [Kameras und Capture-Karten](#live-sources/cameras). Das ist keine SDI-Ausgabe.

NyrexVJ wurde mit FFmpeg als Empfänger und einem kleinen, für den Test geschriebenen RTSP-Server getestet, auf einem Computer mit Software-OpenGL, nicht mit einem echten Netzwerk, einem echten Streaming-Server wie MediaMTX, einer echten NDI-Runtime, einer SDI-Karte, Windows oder neben VRChat. Die Verzögerung zwischen einem Bild in NyrexVJ und demselben Bild beim Empfänger lag auf diesem Computer bei etwa 0,3 s (Niedrige Latenz), 0,45 s (Ausgewogen) und 1 s (Weich); auf einer echten Grafikkarte sind kürzere Zeiten zu erwarten. Teste deine Verbindung vor der Show. Die Einzelheiten, die Zahlen und die Grenzen stehen in docs/STREAM_OUTPUT.md des Projekts.

## Virtuelle Quellen in NyrexVJ {#virtual-sources}

Nicht jedes Live-Bild kommt von außen. Zwei Arten von Clips holen sich ihr Bild aus dem Programm oder aus deinem eigenen Code.

- Route-Clips und Feedback-Clips spielen das Bild eines anderen Layers, mehrerer Layer zusammen oder des Masters. Du findest sie in der Bibliothek unter dem Filter Routing. Die Einzelheiten stehen unter [Video-Routing](#outputs/video-routing).
- Plugin Source 1 bis Plugin Source 4 zeigen das Bild eines Video-Quellen-Plugins: 1280 x 720, etwa 30-mal pro Sekunde. Die Einzelheiten stehen unter [Was ein Plugin ist](#plugins/plugin-what).

Die Plugin-Source-Clips nutzen denselben Live-Weg wie die anderen Quellen, mit denselben Zuständen, demselben Platzhalter und denselben drei Sekunden, bevor eine Quelle geschlossen wird. Ein Route-Clip öffnet kein Gerät. Er kopiert nur ein Bild auf der Grafikkarte.

## Personen im Kamerabild finden {#person-detection}

Die Personenerkennung schaut auf das Bild einer Kamera, einer NDI-Quelle oder eines Streams und findet, wo Menschen stehen. Sie liefert dir eine Maske für einen Effekt und sechs Zahlen, mit denen alles reagieren kann, was auf Musik reagiert. Sie ist experimentell und standardmäßig aus. Solange sie aus ist, läuft nichts Zusätzliches, es wird nichts angelegt und die sechs Zahlen sind 0.

Es gibt zwei Methoden. Die Hintergrund-Differenz (ohne Modell) lernt in den ersten Momenten (etwa 12 analysierte Bilder), wie die leere Szene aussieht, und nennt alles, was davon abweicht, eine Person. Sie weiß nicht, was eine Person ist, deshalb zählen auch ein getragener Stuhl, eine geöffnete Tür oder ein Schatten. Sie braucht eine Kamera, die sich nicht bewegt, und eine leere Szene, während sie lernt. Es wird nichts heruntergeladen, nichts irgendwohin gesendet und kein Bild gespeichert.

Das KI-Modell (einmaliger Download nötig) benutzt stattdessen das kleine Segmentierungsnetz U2-Net-P. Es braucht keine leere Szene und funktioniert auch, wenn sich die Person vor wechselndem Hintergrund bewegt. Es markiert aber das auffälligste Objekt im Bild und wurde nicht nur auf Personen trainiert: Ein Stuhl oder eine Pflanze vor der Kamera kann mitmarkiert werden, und eine kleine oder weit entfernte Person kann übersehen werden. Die Datei (4,4 MB, Apache-2.0) gehört nicht zu NyrexVJ. Wenn du das KI-Modell wählst, zeigt die Seite Quelle und Lizenz und lädt nichts herunter, bis du das Kästchen anhakst und Modell herunterladen drückst; die Datei wird dann einmal von github.com geholt und gegen eine feste Prüfsumme geprüft. Von deinem Computer wird nichts gesendet. Das Modell läuft auf dem Prozessor, höchstens 5-mal pro Sekunde und mindestens in der Stufe Ausgewogen. Fehlt die Datei, ist sie beschädigt oder ist der Computer zu langsam, benutzt NyrexVJ stattdessen die Hintergrund-Differenz und sagt das auf der Seite. Die Maske ist bis zu etwa eine Fünftelsekunde alt, ein schneller Läufer zieht deshalb einen Schweif hinter sich her. Getestet wurde nur mit am Computer erzeugten Bildern auf einem Linux-Computer, nicht mit echten Kameras, nicht unter Windows und nicht neben VRChat; die Einzelheiten stehen in docs/PERSON.md im Projekt.

So benutzt du sie: Öffne Einstellungen, Leistung, Personenerkennung (experimentell) und wähle Hintergrund-Differenz (ohne Modell) oder KI-Modell (einmaliger Download nötig). Dann stellst du ein:

- Bildquelle: die Kamera, NDI-Quelle oder der Stream, auf den geschaut wird, zum Beispiel Kamera 1. Stelle diesen Eingang vorher auf der Seite Live ein.
- Qualität: Schnell, Ausgewogen oder Fein (mit dem KI-Modell arbeitet Schnell wie Ausgewogen). Die Analyse arbeitet in einem eigenen Thread mit einer kleinen Kopie des Bildes (etwa 96, 160 oder 256 Pixel breit). Kommt sie nicht hinterher, senkt sie zuerst die Qualität, dann die Rate und schaltet sich am Ende mit einem Grund auf der Seite selbst ab, statt die Show auszubremsen.
- Analyse-Rate (pro Sekunde): wie oft ein Bild analysiert wird, 2 bis 30. Zwischen zwei Analysen bleiben die letzte Maske und die letzten Werte stehen.
- Empfindlichkeit, Weichheit und Stabilität: eine höhere Empfindlichkeit findet schwächere Unterschiede, aber auch mehr Rauschen und Schatten, die Weichheit macht den Rand der Maske weicher, und die Stabilität hält die Maske zwischen zwei Analysen länger fest, sodass sie weniger flackert.
- Geisterbilder entfernen und stehende Person behalten (nur bei der Hintergrund-Differenz, standardmäßig aus): Eine Stelle, an der beim Lernen des Hintergrunds eine Person stand, wird nach etwa eineinhalb Sekunden in den Hintergrund übernommen, und eine Person, die still steht, wird nicht mehr in ihn übernommen. Eine Person, deren Kleidung wie die Wand dahinter aussieht, kann für ein Geisterbild gehalten werden. Das wurde nur mit erzeugten Bildern ausprobiert.
- Hintergrund jetzt neu lernen (nur bei der Hintergrund-Differenz): vergisst die gelernte Szene und lernt neu. Drück es, solange niemand im Bild ist, und nochmal, wenn sich Kamera, Licht oder Bühne geändert haben.

Die Seite zeigt den Zustand (lernt, beobachtet, kein Bild von der Quelle), wie viele Personen gefunden wurden, die Analysezeit gegen ihr Budget, die Größe und eine kleine Vorschau der Maske: Weiß ist eine Person, Schwarz der Hintergrund.

Für die Maske legst du den Effekt Person Key auf einen Layer oder auf den Master. Sein Regler Modus hat vier Stufen: das Bild nur dort, wo die Person ist, das Bild nur dort, wo keine Person ist, die Person als flache Farbe und der Umriss der Person. Weichheit macht den Rand weicher, Hintergrundfarbe wählt Schwarz oder eine dunkle Tönung für den Bereich außerhalb, und Farbe stellt die Tönung ein. Der Bereich außerhalb ist nicht durchsichtig, sondern die Hintergrundfarbe. Für echte Durchsichtigkeit nimm den Effekt Person Cutout: Der Layer ist nur dort sichtbar, wo die Person ist, und die Layer darunter scheinen überall sonst durch; Weichheit macht den Rand weicher, und Invertieren zeigt den Layer überall außer dort, wo die Person ist. Die Maske folgt dem Kamerabild, nimm den Effekt also auf einem unskalierten Kamera-Layer.

Für die Zahlen wählst du sie als Quelle für einen Layer, die Reaktion eines Effekts oder einen Master-Regler: Person anwesend, Person X (von links), Person Y (von unten), Personengröße (die Höhe der Person), Personenbewegung und Personenanzahl. Sie erscheinen in den Listen nur, solange die Personenerkennung an ist. X, Y und die Größe behalten ihren letzten Wert, wenn niemand zu sehen ist, nimm also zusätzlich Person anwesend.

Was du erwarten kannst:

- Eine Person, die in eine leere, ruhige Szene läuft, wird innerhalb einer Sekunde gefunden. Zwei Personen, die sich kreuzen, behalten ihre Nummern.
- Wer im Bild steht, während der Hintergrund gelernt wird, wird Teil des Hintergrunds. Drück Hintergrund jetzt neu lernen, wenn die Bühne leer ist.
- Eine Kamera, die wechselnde Projektionen oder Bühnenlicht sieht, findet falsche Personen. Sperr die Belichtung der Kamera, richte sie weg von der Projektion und senke die Empfindlichkeit.
- Die Maske passt zum Kamerabild, wie es ohne Skalierung gezeigt wird. Skaliert oder verschiebt ein Layer den Kamera-Clip, folgt die Maske nicht.
- Getestet wurde mit am Computer erzeugten Bildern und Software-Rendering. Probiere es mit deiner eigenen Kamera, deinem eigenen Licht und deiner eigenen Grafikkarte aus, bevor du dich in einer Show darauf verlässt.

Die Einzelheiten, die Zahlen und die Grenzen stehen in docs/PERSON.md des Projekts.

## Zustand und Wiederverbinden {#live-state}

Das Clip-Fenster zeigt den Zustand einer Live-Quelle: Suche, Verbinde, Live, Signal verloren oder Verbinde neu, dazu Größe, Bildrate, verworfene Bilder und die Latenz von der Ankunft bis zum Ende des Uploads. Eine verlorene Quelle wird von selbst wieder gesucht, zuerst nach einer halben Sekunde und dann mit wachsenden Pausen bis zu 10 Sekunden. Das letzte Bild bleibt währenddessen auf dem Layer.

| Zustand | Was er bedeutet |
| --- | --- |
| Suche | Es gibt noch keine passende Quelle: Der NDI-Sender ist nicht im Netzwerk, oder die Kamera wird nicht gefunden. |
| Verbinde | Die Quelle wurde gefunden und wird geöffnet. |
| Live | Bilder kommen an. |
| Signal verloren | Seit 1,5 Sekunden ist kein Bild angekommen. |
| Verbinde neu | Die Verbindung wurde geschlossen und es gibt einen neuen Versuch. |
| Inaktiv | Kein Layer zeigt diesen Clip, die Quelle ist also geschlossen. Das Fenster sagt: Inaktiv: Die Quelle wird geöffnet, sobald eine Ebene diesen Clip zeigt. |

Signal verloren und Verbinde neu sind orange. Solange der Zustand Live ist, zeigt das Fenster die Größe und die Bildrate, Latenz mit dem schlechtesten Wert in Klammern, Upload in Millisekunden mit der Zahl der übersprungenen Bilder und bei Streams Jitter und die Aufholsprünge. Solange kein Bild da ist, zählt es die Versuche: Versuch und eine Zahl. Ein Fehlertext der Quelle steht darunter in Orange.

Nach einem Verlust oder einem gescheiterten Versuch wartet NyrexVJ 0,5 Sekunden, dann 1, 2, 4, 8 und ab da 10 Sekunden zwischen den Versuchen. Eine Verbindung, die nach 6 Sekunden nicht steht, gilt als gescheitert. RTSP über TCP merkt eine geschlossene Verbindung sofort, SRT und UDP merken sie an der Stille. Ein SRT-Listener wartet innerhalb eines Versuchs bis zu einer Stunde. Ein UDP-Eingang öffnet sofort und wartet bis zu 6 Sekunden auf Pakete.

Latenz ist die Zeit von der Ankunft eines Bildes in NyrexVJ bis zum Ende seines Uploads auf die Grafikkarte. Kamera, Kabel, Netzwerk, eine Capture-Karte und das Display sind nicht dabei. Willst du die ganze Kette messen, filme mit einem Handy eine Stoppuhr neben dem Bildschirm.

Eine Quelle wird geöffnet, wenn ein Layer ihren Clip zeigt, und drei Sekunden nach der letzten Nutzung geschlossen, sie kostet also nichts, solange sie nicht gebraucht wird. Die Einzelheiten und was noch nicht getestet wurde, etwa echte Capture-Karten, stehen in docs/LIVE.md des Projekts.

Eine verlorene Quelle lässt ihr letztes Bild auf dem Layer stehen und zeigt dort keine Warnung, damit ein gezogenes Kabel keinen Platzhalter auf die Bühne blitzen lässt. Willst du eine Warnung, schalte Ausgabebild überwachen unter [Einstellungen, Leistung](#settings/settings-performance) ein. Ist das eingefrorene Bild das Einzige, was sich auf dem Ausgang bewegt, steht nach 5 Sekunden AUSGABE EINGEFROREN in der Menüleiste. Mit einem zweiten bewegten Layer nicht. Das lief nie mit einer echten Kamera oder einem echten Sender.

> Hinweis: Die ersten Live-Quellen von NyrexVJ wurden nur mit Testquellen und einem Software-Aufbau geprüft. Wenn du eine echte Capture-Karte oder ein großes NDI-Netzwerk nutzt, teste deinen Aufbau vor der Show.

# Ausgänge, Mapping und OBS {#outputs}

## Das Bild an OBS schicken {#obs}

Spout gibt das fertige Bild unter Windows ohne Bildschirmaufnahme an OBS weiter. Du richtest es einmal in diesen Schritten ein.

1. Hak in NyrexVJ im Menü Ausgabe oder unter Einstellungen, Ausgabe Per Spout an OBS senden an und wähl einen Sendernamen.
2. Installiere in OBS einmalig das obs-spout2-plugin.
3. Füge eine Quelle namens Spout2 Capture hinzu und wähl den Sender aus der Liste.

Spout funktioniert nur unter Windows. Das Ausgabefenster mit einer Fensteraufnahme in OBS bleibt eine Alternative, ebenso NDI. Über NDI senden im Menü Ausgabe schickt das Hauptbild über das Netzwerk an OBS mit NDI-Plugin, Resolume, vMix oder den NDI Studio Monitor.

Der Sendername ist frei wählbar. Während der Sender startet, steht auf der Seite Sender wird gestartet... und dann Sendet als mit dem Namen. Drück Enter im Namensfeld, um den Sender unter einem neuen Namen neu zu starten. Die Schaltfläche OBS-Spout-Plugin öffnet die Seite des Plugins. Waren Spout oder NDI des Hauptbilds an, als du NyrexVJ geschlossen hast, starten sie beim nächsten Start von selbst wieder. Die Netzwerk-Ausgabe tut das nie.

Spout und NDI des Hauptbilds tragen die Komposition oder die Ebene, die du unter Video-Routing wählst. Sie tragen nicht, was ein gemapptes Ausgabefenster zeigt, und es gibt kein Spout pro Ausgang. Für das gemappte Bild nimm NDI pro Ausgang. Bisher hat kein Test Spout auf einem echten Windows-Computer laufen lassen.

## Video-Routing {#video-routing}

Ausgabe, Video-Routing öffnet ein Fenster, das zeigt, was als Quelle dienen kann und wer es benutzt. Ein Routing-Clip spielt das Bild einer anderen Ebene, mehrerer Ebenen zusammen oder des Masters in einer eigenen Ebene. Die Routing-Clips findest du in der Bibliothek unter dem Filter Routing, und du legst einen wie jeden anderen Clip in eine Zelle. Ein Routing-Clip ist eine normale Ebene: Ihre Effekte, Deckkraft, Mischmodus und Farbkorrektur wirken auf das weitergeleitete Bild.

- Die Quellen sind Ebene 1 bis 4 (das Bild der Ebene nach ihren Effekten, vor ihrer Deckkraft und ihrem Mischmodus), Ebenen 1-2, 1-3 und 1-4 (die Mischung der ersten Ebenen nach ihrer Deckkraft und ihren Mischmodi) und Master (nach den Master-Effekten, vor Master-Pegel und Farbkorrektur).
- Clips mit dem Namen Route zeigen eine Quelle desselben Bildes: Eine Ebene kann eine Ebene unter sich benutzen, und eine Ebene kann die Mischung der Ebenen unter sich benutzen. Clips mit dem Namen Feedback zeigen das vorherige Bild, können jede Quelle benutzen, sogar das eigene Bild der Ebene, und sind genau ein Bild verzögert.
- Eine Wahl, die eine Schleife ergäbe, wird blockiert: Die Ebene zeichnet nichts, und das Fenster sagt Gesperrt, das wäre eine Schleife. Nimm einen Feedback-Clip, wenn du absichtlich eine Schleife willst.
- Wenn die Quelle nicht läuft (leere Zelle, Bypass, Solo einer anderen Ebene), ist der Routing-Clip transparent, und das Fenster sagt es. Eine Quellebene mit Deckkraft 0 wird trotzdem gezeichnet, solange etwas sie benutzt.
- Unter Bilder, die an andere Programme gehen, haben Spout, NDI und Aufnahme je eine Wahl: Master, eine der Ebenen oder die ersten zwei, drei oder vier Ebenen zusammen. Eine andere Quelle als Master wird als deckende Kopie in der Größe der Komposition gesendet, ohne Master-Effekte, Pegel und Farbkorrektur, und nur solange dieser Sender läuft. Läuft ihre Quelle nicht, sendet der Sender Schwarz. Die Ausgabefenster zeigen immer den Master.
- Das Fenster zeigt jede Quelle mit einer kleinen Live-Vorschau, ihrer Größe, wie viele Ebenen oder Sender sie benutzen, und ihrem Speicher. Kopien entstehen auf der Grafikkarte, nie über den Prozessor, und werden etwa anderthalb Sekunden nach dem letzten Nutzer freigegeben. Der Speicher aller Kopien ist auf 512 MiB begrenzt.

> Hinweis: Bei einem Übergang behält das ausgehende Deck seine eigenen Weiterleitungen, während es ausblendet, und Sender folgen dem eingehenden Deck.

> Tipp: Um nur den Hintergrund an OBS zu schicken, wähl Ebene 1 für Spout und lass die Ausgabefenster auf dem Master.

> Warnung: Video-Routing wurde nur mit einem Software-Renderer getestet. Probier eine Show, die mehrere Ebenen weiterleitet, auf deinem eigenen Rechner und deiner Grafikkarte aus, und beobachte den Grafikspeicher, bevor du dich darauf verlässt.

## Ausgabefenster {#output-windows}

Einstellungen, Ausgabe hat einen Tab für jeden von bis zu vier Ausgängen. Ausgang 1 ist immer in Benutzung, die Ausgänge 2 bis 4 schaltest du mit Diesen Ausgang verwenden ein. Jeder Ausgang hat sein eigenes Display, Öffnen und Schließen, Vollbild oder Fenster und ein Testbild. Öffnen, Alle öffnen und der Menüeintrag Ausgabe, Ausgabefenster öffnen öffnen immer ein normales Fenster mit Titelleiste und den Knöpfen zum Minimieren, Maximieren und Schließen, ein Stück unterhalb und rechts vom Hauptfenster, auch wenn der Ausgang beim letzten Mal im Vollbild war. Zieh es wie jedes andere Fenster auf einen beliebigen Bildschirm. Die einzige Ausnahme ist das Fenster, das zusammen mit dem Programm aufgeht (Einstellungen, Allgemein, Ausgabefenster beim Start öffnen): Es kommt so zurück, wie es war, also im Vollbild auf seinem Display, wenn es im Vollbild war. Im Hauptfenster schaltet `F11` alle offenen Ausgänge auf Vollbild, jeden auf dem für ihn gewählten Display, und zurück. In einem Ausgabefenster macht `F11` genau dieses Fenster auf dem Bildschirm zum Vollbild, auf dem es gerade liegt, du kannst es also vorher auf einen Projektor ziehen. `Esc` verlässt das Vollbild. Ein Ausgang im Vollbild bleibt vor seinem Bildschirm, wenn du ein anderes Fenster anklickst. Das wurde unter Linux mit einem Fenstermanager ausprobiert und nicht unter Windows. Zwei Ausgänge auf demselben Display bekommen eine Warnung, weil sie übereinander lägen. Alle öffnen und Alle schließen sowie Vollbild und Fenster über den Tabs wirken auf jeden Ausgang. Ein Fenster, das nicht im Vollbild ist, lässt sich frei verschieben und in der Größe ändern und behält seinen Platz, solange NyrexVJ läuft.

Ein Ausgang merkt sich sein Display nicht nur per Nummer, sondern auch per Name und Größe, und findet es deshalb wieder, wenn sich die Reihenfolge deiner Displays ändert. Verschwindet ein Display, während ein Ausgang darauf im Vollbild läuft (ein Beamer verliert den Strom, ein Kabel fällt heraus), verlässt das Ausgabefenster den Vollbildmodus und wartet in einem Fenster, die Statusleiste zeigt orange Ausgabe-Bildschirm fehlt und eine Meldung erscheint. NyrexVJ schiebt einen Vollbild-Ausgang nie von selbst auf ein anderes Display. Ist das Display wieder da, geht das Fenster dort erneut in den Vollbildmodus. Die Ausgabe-Seite zeigt unter der Display-Liste orange Bildschirm fehlt und behält die Einstellung, ein nur kurz ausgeschaltetes Display ist danach also noch gewählt. Ein Fenster, das nicht im Vollbild sein soll, bleibt unberührt. Zwei Displays desselben Modells haben denselben Namen, deshalb vergleicht NyrexVJ zusätzlich Position, Größe und die gespeicherte Nummer. Ist nur eines der beiden angeschlossen, behält der Ausgang, dessen gespeicherte Position dazu passt, es, und der andere wartet mit Bildschirm fehlt. Passt keines genau, bekommen beide Ausgänge die Warnung Gleicher Bildschirm wie und behalten, was sie sich gemerkt haben. Venue-Setups tragen nur die Display-Nummer. Getestet wurde das, indem das einzige Display eines virtuellen X-Servers aus- und wieder eingeschaltet wurde, nicht durch das Abziehen eines echten Beamers.

Die Meldungen lauten Ein Ausgabe-Bildschirm wurde getrennt. Das Fenster wartet darauf., Ein Ausgabe-Bildschirm ist wieder verbunden und, wenn zwei Ausgänge auf einem Display landen, Zwei Ausgaben liegen auf derselben Anzeige. Prüfe die Anzeige jeder Ausgabe. Ein Vollbild-Ausgang, der startet, während sein Display nicht angeschlossen ist, zählt ebenfalls als verlorenes Display. Willst du den Ausgang auf einem anderen Display haben, wähl es selbst in der Liste. Nichts davon lief unter Windows.

![Die Seite Ausgabe in den Einstellungen](settings-output.webp)

## Wenn das Fenster minimiert oder bewegt wird {#minimized}

Das Bild bleibt nicht stehen, wenn du das Hauptfenster minimierst. Die Engine und jede Ausgabe (die Ausgabefenster, Spout, NDI, die Aufnahme, der Netzwerk-Sync, MIDI und OSC) laufen weiter; nur die Oberfläche wird nicht gezeichnet, das spart Arbeit. Unter Windows läuft außerdem eine eigene Schleife des Systems, solange du das Fenster ziehst, seine Größe änderst oder ein Menü offen hältst, und die Schleife des Programms steht in dieser Zeit still. Seit 0.78.1 hängt sich NyrexVJ über das Fenster selbst in diese Schleife (ein Zeitgeber des Fensters und die Nachrichten über seine Position) und hält die Engine am Laufen, die Ausgaben gefüttert und die Oberfläche gezeichnet, höchstens alle 4 Millisekunden. Nach jeder solchen Schleife steht im Protokoll (`nyrexvj.log`) eine Zeile wie `Window move or menu loop: 214 frames in 3.40 s, longest gap 31 ms`. Der Windows-Teil wurde von den Build-Servern übersetzt, aber noch nicht auf einem echten Windows-PC ausgeführt. Bleibt eine Ausgabe stehen, während du das Fenster bewegst, sag es den Maintainern und hänge diese Zeile an.

## Testbild {#test-pattern}

Testbild im Tab eines Ausgangs zeigt statt des Bildes ein Raster mit Diagonalen, einen Kreis, ein Kreuz und einen Verlauf. Es wird mit den Slices, Ecken, der Verzerrung, den Masken und der Überblendung des Ausgangs gezeichnet, aber ohne die Farbe des Ausgangs. Nimm es, um Projektoren auszurichten, bevor die Türen aufgehen. Die Option `--output-pattern` startet NyrexVJ mit eingeschaltetem Testbild, siehe [Die Befehlszeile](#cli). Sync-Balken sind ein zweites Testbild, siehe [Frame-Lock und Verzögerung](#outputs/frame-lock).

## Wenn der Grafiktreiber zurückgesetzt wird {#driver-reset}

Unter Einstellungen, Leistung, Grafiktreiber ist die Option Grafiktreiber-Resets erkennen standardmäßig aus und gilt beim nächsten Start. Ist sie an, speichert NyrexVJ die Sitzung und startet sich nach einem Reset des Grafiktreibers selbst neu. Es gibt keine Grenze für Neustarts hintereinander, ein Treiber, der gleich nach jedem Start einen Reset meldet, lässt das Programm also immer wieder neu starten. Siehe [Leistung](#performance/perf-memory). Ob die Treiber der drei Hersteller die Option mit mehreren Ausgabefenstern annehmen, ist nicht bekannt, und ein echter Reset wurde nie ausgelöst.

## Slices und Bildausschnitt {#slices}

Ein Ausgang enthält bis zu acht Slices. Ein Slice zeigt einen Teil des Bildes in einem Teil des Ausgangs. Slice hinzufügen, Duplizieren und Entfernen verwalten sie. Der Bildausschnitt legt fest, welchen Teil der Komposition ein Slice zeigt, als Links, Oben, Breite und Höhe in Prozent oder mit den Schaltflächen Ganzes Bild und den vier Hälften. So verteilst du ein Bild auf mehrere Projektoren. Ganzes Fenster füllen streckt es, Horizontal spiegeln und Vertikal spiegeln drehen es für Rückprojektion.

Slices werden der Reihe nach gezeichnet, spätere über früheren. Wo ein Slice eine Maske hat, scheint der Slice darunter durch. Der erste Slice bestimmt das Fenster: Die schwarzen Balken eines Bildes mit anderem Seitenverhältnis kommen von ihm, und alle Slices teilen diesen Rahmen. Ist Ganzes Fenster füllen aus, behält das Bild seine Proportionen und bekommt schwarze Balken. Ist es an, wird das Bild über das Fenster gestreckt, was für Projektoren richtig ist. Ab dem zweiten Slice hat ein Slice einen Namen und lässt sich mit Diese Slice anzeigen ausblenden. Die Zeichenfläche zeigt die Umrisse und Namen der anderen Slices in Blau. Entfernst du den ersten Slice, wird der zweite zum ersten. Alles für diesen Ausgang zurücksetzen entfernt alle zusätzlichen Slices, die Maske und die Farbe.

## Slice-Layouts {#slice-layouts}

Ein Slice-Layout ist ein gespeicherter Satz von Bildausschnitten, zum Beispiel links, Mitte und rechts, den du auf jedem Ausgang wieder verwenden kannst. Öffne Einstellungen, Ausgabe, Slice-Layouts. Sieben Layouts sind eingebaut: Ganzes Bild, Links und rechts, Oben und unten, Drei Spalten, Drei Zeilen, Vier Viertel und Mitte und zwei Seiten. Unter der Liste zeigt das Fenster, wie viel vom Bild das Layout abdeckt und wie viel doppelt abgedeckt ist.

Bildausschnitte verwenden setzt den Bildausschnitt, den Namen und die Sichtbarkeit der Slices des gewählten Ausgangs der Reihe nach und fügt Slices hinzu, wenn das Layout mehr braucht (bis zu acht). Slices nach dem letzten des Layouts bleiben, wie sie sind. Verwenden und andere Slices entfernen entfernt sie samt Verzerrung, Maske und Farbe. Die Ecken, die Verzerrung, die Masken, die Farbe und die Überblendung der Slices, die es schon gibt, werden nicht verändert, und ein Layout stellt keine Kantenüberblendung für sich überlappende Slices ein.

Slices als Layout speichern merkt sich die Namen und Bildausschnitte der Slices dieses Ausgangs unter einem Namen, den du tippst. Deine eigenen Layouts stehen in `slicelayouts.json` im Datenordner, sie gehören nicht zu einem Venue-Setup, und ein Venue-Setup speichert weiter die fertigen Slices. Ein Slice zeigt immer ein Rechteck des Bildes. Für eine andere Form nimm die Maske des Slices.

## Ecken, Verzerrung und Masken {#warp-masks}

Die Zeichenfläche zeigt den Ausgang so, wie ihn der Projektor zeichnet. Zieh an den Quadraten an den vier Ecken, um sie zu verschieben, damit ein Projektor, der schräg steht, auf eine Wand passt. Zieh an den runden Punkten, um das Bild zu biegen. Verzerrungspunkte stellt das Raster von 2 x 2 bis 17 x 17 ein. Ecken zurücksetzen und Verzerrung zurücksetzen gehen zurück zum einfachen Rechteck. Die Punkte des Verzerrungsrasters sind mit weichen Kurven verbunden. Verschiebst du einen Punkt um viel mehr als eine Rasterzelle, kann sich das Bild über sich selbst falten, biege also in kleinen Schritten.

Eine Maske schneidet einen Slice auf eine Form zu, zum Beispiel um einen Pfeiler oder ein Bühnenbild. Sie ist ein Polygon mit 3 bis 32 Punkten, das gekrümmte Kanten haben kann, eine Form, die du frei mit der Maus zeichnest, oder ein Bild wie eine PNG-Datei. Weiche Kante verwischt den Rand, und Invertieren versteckt das Innere statt des Äußeren. Die Maske liegt im Raum des Ausgangs, sie folgt also dem Ausgang und nicht dem Bild. Weiche Kante verwischt um bis zu 25 % der Bildhöhe.

- Polygon: Schalte Maske verwenden ein. Es beginnt mit einem Rechteck, und Rechteck und Ellipse sind Vorlagen. Wähle Maske über der Zeichenfläche, zieh an den grünen Punkten, doppelklicke, um einen Punkt auf der nächsten Kante zu setzen, und rechtsklicke einen Punkt, um ihn zu entfernen. Punkt hinzufügen teilt eine Kante in zwei, und Leeren entfernt die Punkte.
- Gekrümmte Kanten: Kanten glätten macht aus den Ecken Kurven. Jeder Punkt bekommt zwei blaue Griffe, die die Kante biegen. Halte Alt, um einen Griff allein zu bewegen. Gerade Kanten geht zurück zum Polygon.
- Freihand: Drück, zeichne um die Fläche herum und lass los. Der Strich wird auf höchstens 32 Punkte verkleinert und wird zu einer gewöhnlichen Maske, die du bearbeiten kannst. Ein zu kurzer Strich oder eine gerade Linie wird abgelehnt und ändert nichts.
- Maske aus Bild: Tipp den Pfad der Bilddatei und drück Bild verwenden. NyrexVJ kopiert die Datei in seinen Masken-Ordner, du kannst das Original danach verschieben. PNG, JPG, BMP und TGA bis 16 MiB und 8192 Pixel werden gelesen. Ein Bild mit Transparenz nutzt sein Alpha, deckende Teile zeigen den Slice. Ein Bild ohne Transparenz nutzt seine Helligkeit, Weiß zeigt den Slice. Das Bild wird über den ganzen Ausgang gestreckt. Solange es nicht geladen ist oder wenn die Datei fehlt, beschädigt oder zu groß ist, bleibt der Slice versteckt und die Seite sagt, warum. Bild neu laden versucht es sofort noch einmal, und Bild entfernen geht zurück zum Polygon.

Eine Maske wird einmal zu einer Textur gemacht, wenn sie sich ändert: 1024 x 576 (590 KB Videospeicher) für eine harte Kante und 512 x 288 (147 KB) für eine weiche Kante. Ein Slice ohne Maske hat keine Textur. Das Ziehen von Kurvengriffen, das Zeichnen von Freihand und das Tippen eines Bildpfads wurden in Tests über dieselben Funktionen abgedeckt, aber noch niemand hat sie in einem Fenster durchgeklickt.

## Kantenüberblendung und Farbe {#blending}

Stell bei Projektoren, die sich überlappen, die Überblendbreite der gemeinsamen Kanten in Prozent des Ausgangs ein. Verlauf und Gamma formen die Blende, sodass die beiden Blenden in der Überlappung die ursprüngliche Helligkeit ergeben. Schwarzwert hebt das Schwarz des Bildes außerhalb der Überblendzonen an, denn zwei überlappende Projektoren addieren ihr Grau, die Überlappung sieht also heller aus als der Rest. Helligkeit dimmt einen Projektor, der heller ist als sein Nachbar.

Die Überblendbreite stellst du pro Kante ein: Links, Rechts, Oben und Unten. Stell dieselbe Überlappung bei beiden Nachbarn ein. Das voreingestellte Gamma von 2,2 passt zu den meisten Projektoren. Schwarzwert geht von 0 bis 30 %. Er hebt das Schwarz von allem außerhalb der Überblendzonen auf diesen Wert, tut ohne Kantenüberblendung nichts und lässt einen ausgeblendeten Bereich schwarz. Im Rechenmodell ergeben zwei überlappende Projektoren ein Bild. Es wurden nie zwei echte Projektoren überlappt, beurteile die Überblendung und den Schwarzwert also mit dem Auge auf deinen eigenen Projektoren.

Jeder Slice hat seine eigene Farbkorrektur, und das ganze Ausgangsbild auch: Verstärkung für Rot, Grün und Blau, Sättigung, Kontrast, Gamma und Schwarzanhebung. Damit gleichst du Projektoren unterschiedlichen Alters an.

Farbe dieses Ausgangs hat diese Bereiche: Verstärkung für Rot, Grün und Blau 0 bis 150 %, Sättigung 0 bis 200 %, Kontrast 25 bis 200 %, Gamma 0,4 bis 2,5 und Schwarzanhebung 0 bis 30 %. Farbe zurücksetzen geht zurück zu den Standardwerten. Farbe dieser Slice wird zuerst angewendet und danach die Farbe des Ausgangs, die beiden addieren sich also. Auf das Testbild wirkt keine von beiden. Anzeige dieses Ausgangs sagt NyrexVJ, welchen Farbraum und welche Übertragungskurve der Bildschirm oder Projektor erwartet, siehe [Die Anzeige eines Ausgangs](#color/color-display). Das Bild von NyrexVJ bleibt 8 Bit SDR; ein Ausgabefenster kann ein PQ- oder HLG-Signal schreiben und 10 Bit anfordern.

## Mehrere Projektoren auf einmal {#arrange}

Ausgänge anordnen richtet ein Raster aus überlappenden Projektoren mit einem Klick ein. Gib die Zahl der Spalten und Zeilen und die Überlappung in Prozent des ganzen Bildes ein. NyrexVJ richtet dann die Bildausschnitte und die Kantenüberblendung für dieses Raster ein. Feinjustiere danach. Ausgänge anordnen schaltet die nötigen Ausgänge ein und ersetzt ihren Bildausschnitt und ihre Kantenüberblendung. Die Ecken, die Verzerrung, die Helligkeit, die Maske und der Schwarzwert, die du vorher gemacht hast, bleiben erhalten, ebenso zusätzliche Slices und die Farbe. Du bekommst bis zu vier Ausgänge, zum Beispiel 2 x 2, 4 x 1 oder 3 x 1.

## 3D-Mapping auf Flächen {#spatial}

Ecken und Verzerrung passen ein Bild auf einen flachen Bildschirm an. 3D-Mapping ist für einen Raum mit echten Dingen darin, etwa einer Wand, einem Pfeiler oder einem Quader: Du sagst NyrexVJ, wo der Projektor steht und wo die Flächen sind, und das Bild wird mit der richtigen Perspektive darauf gezeichnet. Es ist aus, bis du es einschaltest, es gilt pro Slice, und die anderen Slices und Ausgänge bleiben flach, ein Venue kann also beides mischen.

Öffne Einstellungen, Ausgabe, wähle den Ausgang und such den Block 3D-Mapping. Hake 3D-Mapping für diese Slice verwenden an. NyrexVJ beginnt mit einem Projektor und einer Wand davor. Solange es an ist, werden die Ecken und die Verzerrung dieses Slice nicht benutzt; die Maske, die Kantenüberblendung und die Farbe gelten weiter.

### Den Raum beschreiben {#spatial-room}

Jede Position ist in Metern: X nach rechts, Y nach oben und Z zum Publikum. Ein Projektor oder Betrachter mit allen Winkeln auf null blickt entlang minus Z. Positives Gieren dreht ihn nach links, positives Nicken blickt nach oben und positives Rollen hebt seine rechte Seite. Der Block zeigt diese Zeile über den Reglern.

Der Projektor hat eine Position, seine Winkel, ein Sichtfeld (den vertikalen Öffnungswinkel des Objektivs) oder das Projektionsverhältnis aus seinem Datenblatt, das ist dieselbe Einstellung, ein Seitenverhältnis, das zum Ausgang passt, eine Lens-Shift für Projektoren, die nach oben werfen, und einen Abstand Nah und fern. Auf die Projektionsflächen ausrichten dreht ihn zur Mitte der Flächen.

Projektionsflächen sind die echten Dinge, die der Projektor beleuchtet. Wand hinzufügen und Quader hinzufügen geben dir einen Anfang, und du kannst bis zu 16 Flächen hinzufügen, duplizieren und entfernen. Jede besteht aus vier Ecken in Metern, in dieser Reihenfolge von vorn gesehen: oben links, oben rechts, unten rechts, unten links. Die Vorderseite ist die Seite, auf der der Projektor stehen muss; die Rückseite wird nicht gezeichnet, solange Beide Seiten nicht angehakt ist. Der Bildausschnitt ist der Teil des Bildes, den diese Fläche zeigt, von 0 bis 1, und Ganzes Bild zeigen setzt ihn zurück. Unterteilungen machen die Fläche nur feiner; eine ebene braucht sehr wenige.

Die beiden Auswahlknöpfe unter dem Haken bestimmen, was die Flächen zeigen. Bild auf den Projektionsflächen gibt jeder Fläche ihren eigenen Ausschnitt des Bildes. Bild aus Sicht eines Betrachters stellt eine virtuelle Kamera in den Raum, den Betrachter, und jede Fläche zeigt, was dieser Betrachter dort sehen würde. Das nutzt du für erzwungene Perspektive, bei der ein Bild nur von einem Punkt aus richtig aussieht.

### Von Hand kalibrieren {#spatial-calibrate}

Die Kalibrierung findet aus Punkten, die du kennst, heraus, wo der Projektor wirklich steht. Du brauchst ein Maßband und etwas Geduld.

1. Such Punkte aus, die du im Raum wiederfindest, etwa Ecken und Markierungen auf den Flächen, und miss sie in denselben Koordinaten wie die Flächen. Vier Punkte sind das Minimum, und sie dürfen nicht auf einer Linie liegen; verteile sie über die Flächen und nimm mehr für ein besseres Ergebnis.
2. Füge sie unter Kalibrierung mit Punkt hinzufügen oder Ecken der gewählten Projektionsfläche hinzufügen ein. Gib die Position unter Ort im Raum ein.
3. Hake Punkte auf der Ausgabe anzeigen an und schalte das Testbild ein. Jeder Punkt zeigt ein grünes Kreuz, wo das Licht landen soll, und ein oranges X, wo ihn die aktuelle Lage des Projektors hinsetzt.
4. Verschiebe für jeden Punkt das grüne Kreuz, mit der Maus oder mit den Pfeiltasten (ein Pixel bei 1920 Breite, zehn mit Umschalt), bis das Licht auf der echten Markierung landet. Kreuz dorthin setzen, wo die Lage den Punkt hinsetzt zeigt dir, was die Lage gerade sagt.
5. Drück Lage des Projektors berechnen. Das Ergebnis zeigt den mittleren und den größten Fehler in Pixeln bei 1920 Breite, und die Liste zeigt den Fehler jedes Punktes. Ein Punkt mit großem Fehler ist meist falsch gemessen oder das Kreuz sitzt auf der falschen Markierung.
6. Wenn die Zahlen gut aussehen, drück Auf den Projektor anwenden. Rückgängig bringt die alte Lage zurück. Ein Ergebnis, das nicht passt, wird gemeldet und ändert nichts.

Lass Sichtfeld mitberechnen aus, wenn du das Objektiv kennst; mit der Option brauchst du sechs Punkte, und die Lage wird unruhiger.

> Tipp: Schau auf die Zeile unter dem Titel des Blocks. Sie zählt die Dreiecke, die gezeichnet werden, die abgewandt sind, die hinter dem Projektor liegen, die an der Nahebene abgeschnitten werden und die außerhalb des Bildes liegen. Daran siehst du schnell, warum eine Fläche dunkel bleibt.

### Gut zu wissen {#spatial-limits}

Die Flächen werden mit einem Tiefenpuffer gezeichnet, ein Pfeiler vor einer Wand verdeckt sie also. Hat ein Ausgabefenster keinen Tiefenpuffer, sagt der Block das und die Flächen werden in der Reihenfolge der Liste gezeichnet. Gib bei mehreren Projektoren jedem Ausgang seinen eigenen Projektor, kalibriere jeden einzeln und stell die Kantenüberblendung der Überlappung bei beiden wie gewohnt ein; die Überblendung weiß nicht, auf welche Fläche das Licht trifft. Die Markierungen werden auf das Ausgabefenster und in eine Aufnahme gezeichnet, nicht in NDI. Das Netz zählt im Speicherbudget der Ausgänge mit. Willst du sehen, was deine Flächen und Projektoren abdecken, ohne im Raum zu sein, öffne Ausgabe, Bühnen-Simulator..., siehe [Bühnen-Simulator](#stage/stagesim).

Nicht gebaut: Kalibrierung mit einer Kamera, Linsenverzerrung, Flächen, die keine ebenen Rechtecke sind, und ein Projektor, der sich während der Show bewegt.

> Warnung: 3D-Mapping wurde gegen ein Rechenmodell des Projektors und des Raums gebaut und getestet, mit einem Software-Renderer. Es wurde nicht mit einem echten Projektor, einem echten Raum oder zwei echten Projektoren ausprobiert. Kalibriere vor der Show mit echten Punkten und prüfe das Ergebnis mit einem Maßband.

## Venue-Setups {#venues}

Ein Venue-Setup speichert alle Ausgänge eines Raums als kleine Datei, mit den Displays, Slices, Verzerrung, Masken, Überblendung und Farbe. Speichern unter, Laden, Duplizieren, Exportieren und Importieren verwalten sie, und du kannst eine Setup-Datei auf das Fenster ziehen. `--venue NAME` lädt eins beim Start. So baust du das Mapping einmal in einem Club auf und lädst es beim nächsten Mal mit einem Klick.

- Ein Setup speichert, welche Ausgänge benutzt werden, das Display, Vollbild, die NDI-Einstellung und den NDI-Namen und für jeden Slice den Bildausschnitt, die Ecken, die Verzerrung, die Maske, die Kantenüberblendung, die Helligkeit und die Farben.
- Tipp einen Namen und drück Speichern unter, oder Überschreiben, wenn der Name schon existiert. Wähle ein Setup in der Liste und lade es mit der Schaltfläche, die in der deutschen Oberfläche zurzeit Last statt Laden heißt. Duplizieren, Löschen (es fragt vorher nach) und Ordner öffnen verwalten die Liste. Exportieren schreibt ein Setup an den Dateipfad, den du tippst, und Importieren liest eines.
- Laden ändert die Ausgänge, öffnet aber von selbst keine Fenster. Fenster von Ausgängen, die das Setup ausschaltet, werden geschlossen, und offene Fenster übernehmen den Vollbild-Zustand des Setups.
- Ein Setup ist eine einfache Datei, eine pro Name, im Ordner venues im Datenordner. Eine Datei von einem neueren NyrexVJ, eine beschädigte Datei oder eine über 2 MiB wird mit einer Meldung abgelehnt und ändert nichts.
- Ein Maskenbild wird nur mit dem Dateinamen gespeichert. Ein Setup, das du auf einen anderen Computer mitnimmst, braucht die Bilder in seinem Masken-Ordner, und ein fehlendes Bild versteckt seinen Slice.
- Das Display wird per Nummer gespeichert, ohne Namen. Ein Setup von einem anderen Computer kann auf ein Display zeigen, das nicht da ist. Ein Vollbild-Ausgang wartet dann in einem Fenster und die Liste zeigt Bildschirm fehlt, prüfe die Display-Liste also nach dem Laden.

## NDI pro Ausgang {#ndi-output}

Jeder Ausgang kann seine eigene NDI-Quelle senden, die den Ausgang genau so trägt, wie ihn das Fenster zeigt, mit Masken, Verzerrung und Farbe. Die NDI-Bibliothek wird nicht mit NyrexVJ geliefert, installiere die kostenlosen NDI Tools. Ein Speicherbudget von 384 MiB wird für Masken, Verzögerung und NDI-Auslesen mitgezählt, und die Einstellungen zeigen, wie viel das aktuelle Setup braucht.

Jeder Ausgangs-Tab hat den Block NDI-Ausgang mit Diesen Ausgang als NDI senden und einem Namen. Ein leerer Name nutzt NyrexVJ Output 1 bis 4. Der Sender startet, wenn das Fenster offen und die Einstellung an ist, und er startet neu, wenn sich der Name ändert. Das Bild hat die Größe des Fensters und kommt ein Bild später an. Solange kein Empfänger verbunden ist, wird nichts von der Grafikkarte zurückgelesen, eine NDI-Quelle, die niemand ansieht, kostet also nichts. Der Tab zeigt Verbundene Empfänger, Warte auf einen Empfänger. oder NDI wird gestartet.... Das Fenster darf höchstens 4096 Pixel breit und hoch sein, ein größeres Fenster sendet kein NDI-Bild. Der Tab sagt es. Das ist getrennt von Über NDI senden für das Hauptbild, und beide können zusammen laufen.

Der Tab zeigt Ausgangsspeicher als belegt von 384 MiB und eine orange Zeile, wenn das Setup mehr bräuchte. Ein Setup aus vier 4K-Ausgängen mit NDI und langer Verzögerung tut das. Nur das NDI-Auslesen wird abgelehnt, wenn es nicht passt, und der Ausgang zeichnet weiter. Netze, Masken und die Verzögerung werden nie abgelehnt. Ohne die NDI-Runtime arbeitet der Ausgang wie vorher, und der Tab sagt Die NDI-Runtime ist nicht installiert. NyrexVJ schaut alle drei Sekunden wieder nach.

Die NDI-Quelle des Hauptbilds hat die Größe der Komposition und 8 Bit, ohne Ton und ohne Transparenz. Sie meldet 60 Bilder pro Sekunde, egal was die Show rendert, und sendet für jedes gerenderte Bild ein Bild. Wie ein echter Empfänger darauf reagiert, wurde nicht ausprobiert. Eine NDI-Gruppe kannst du nicht benennen. Das NDI eines Ausgangs wurde nur gegen eine Ersatz-Bibliothek getestet, nie mit der echten Runtime oder einem echten Empfänger.

## Frame-Lock und Verzögerung {#frame-lock}

Frame-Lock zeichnet zuerst alle Ausgabefenster und tauscht sie dann direkt nacheinander, damit mehrere Bildschirme dasselbe Bild zeigen. Jeder Ausgang lässt sich um 0 bis 8 Bilder verzögern, um Bildschirme mit unterschiedlicher Verarbeitungszeit auszurichten. Die Einstellungen zeigen die gemessene Tausch-Abweichung, und das Testbild Sync-Balken hilft dir, mehrere Bildschirme zum Vergleich zu filmen. Unter der Tausch-Abweichung listet die Tabelle **Bildwiederholrate und Tausch-Zeiten** jeden offenen Ausgang mit der Bildwiederholrate, die das System für seinen Bildschirm meldet, der gemessenen Tausch-Rate pro Sekunde sowie Drift, Phase und Ausreißern gegenüber dem ersten Ausgang; ein orangefarbener Hinweis erscheint, wenn die Bildschirme unterschiedliche Bildwiederholraten melden, weil der Software-Frame-Lock sie nicht im Takt halten kann. Die Zahlen sind die Zeiten, zu denen der Tausch-Aufruf von NyrexVJ zurückkehrte, nicht das, was die Bildschirme tun; eine Drift nahe null beweist also nicht, dass sie im Takt sind. Es ist kein Hardware-Genlock. Unter der Tausch-Abweichung steht in der Zeile **Genlock** immer „Nicht aktiv“, mit dem Grund: Der Treiber wurde nicht gefragt, es lässt sich hier nicht feststellen (Wayland und EGL listen die Erweiterungen nicht auf), das Lesen des Treibers ist fehlgeschlagen, dieser Computer zeichnet mit einem Software-Renderer, der Treiber listet keine Swap-Group- oder Genlock-Erweiterung auf (für die meisten Grafikkarten normal) oder der Treiber listet sie auf, aber NyrexVJ nutzt sie nicht. Die Zeile nennt außerdem die Namen der Erweiterungen, die der Treiber meldet, und sagt, ob der Software-Frame-Lock an ist. NyrexVJ kann weder eine Sync-Karte noch eine Sperre sehen, sagt nie, dass eine aktiv ist, und schaltet nichts davon ein; richte eine Sync-Karte im Treiber-Kontrollfeld ein und filme die Sync-Balken, um zu sehen, was du bekommst.

Frame-Lock ist standardmäßig an und heißt Auf allen Ausgängen dasselbe Bild zeigen. Ist es aus, tauscht jedes Fenster, sobald es gezeichnet ist, und nichts hält die Ausgänge zusammen. Die Verzögerung eines Ausgangs kopiert Bilder in einen Speicherring, der nur existiert, solange eine Verzögerung gesetzt ist: 23,7 MiB bei 1920 x 1080 mit einer Verzögerung von 2, angezeigt als Speicher für Verzögerung. Sync-Balken zeigt auf jedem offenen Ausgang statt des Bildes einen Bildzähler, einen Blitz und einen wandernden Balken. Filme mehrere Bildschirme gleichzeitig, um zu sehen, wie weit sie auseinander liegen. Der Zähler schließt die Verzögerung jedes Ausgangs ein. Nichts zum Hardware-Frame-Lock lief je auf einer professionellen Grafikkarte, einer Sync-Karte oder unter Windows. Die Einzelheiten und das Messprotokoll für echte Sync-Hardware stehen in docs/GENLOCK.md des Projekts.

## Das Bild über das Netzwerk senden {#output-network}

Das Hauptbild kann auch als SRT- oder RTSP-Stream an einen anderen Computer oder an einen Streaming-Server gehen. Das ist bei den Live-Quellen beschrieben, siehe [Netzwerk-Ausgabe: SRT und RTSP](#live-sources/network-output). Wie Spout und NDI des Hauptbilds trägt sie nicht das Mapping der Ausgabefenster und hat weder Ton noch Transparenz. Die Aufnahme ist genauso. Um aufzunehmen, was ein gemappter Ausgang zeigt, sende diesen Ausgang als NDI und nimm ihn mit einem anderen Programm auf.

Eine SDI-Ausgabe geht nur mit einem FFmpeg mit DeckLink-Unterstützung, das NyrexVJ nicht mitliefert. Die Ausgabe-Seite sagt unter Video-Verbindungen, ob das gefundene FFmpeg sie hat. Eine Karte, die das System als Kamera zeigt, funktioniert weiter als Kamera-Eingang, siehe [Kameras und Capture-Karten](#live-sources/cameras).

## Reserve-Ausgang und Ausfallschutz {#output-backup}

NyrexVJ schaltet keine Projektoren, Videokabel oder Netzwerk-Streams um. Als Reserve können zwei PCs dieselbe Show fahren. Einer ist der Haupt-PC. Der andere steht in Bereitschaft, folgt der Show und hält seine Ausgänge schwarz. Fällt der Haupt-PC aus, kann der Reserve-PC übernehmen. Ein Video-Umschalter vor den Projektoren muss auf den Reserve-PC umgestellt werden. Der Aufbau steht unter [Hot-Standby: ein Reserve-PC, der übernimmt](#sync/sync-failover).

## Transparenz auf Ausgängen {#output-alpha}

Eine Szene mit transparentem Hintergrund oder eine Ebene, die teilweise durchsichtig ist, ist auf einem Ausgang nicht transparent. Spout, NDI, eine Live-Aufnahme und die Ausgabefenster schreiben ein deckendes Bild, die durchsichtigen Teile sehen also schwarz aus, ohne Lichthof. Ein Empfänger von Spout oder NDI bekommt kein Alpha. Nur ein Offline-Render mit Transparentem Hintergrund behält das Alpha, siehe [Transparenz im Render](#recording/offline-alpha). Diese Datei wurde noch nicht in einem anderen Programm geöffnet.

## Was nie ausprobiert wurde {#outputs-tried}

- Das Abziehen eines echten Displays oder Beamers, unter Windows oder unter Linux, und die Meldungen und die Reihenfolge der Ereignisse, die ein echtes System liefert.
- Ein echter Reset des Grafiktreibers und die Reset-Option mit mehreren Ausgabefenstern oder mit den Treibern der drei Hersteller.
- 3D-Mapping mit einem echten Projektor, einem echten Raum oder zwei echten Projektoren und die Tiefengenauigkeit auf einer echten Grafikkarte.
- Echte Projektoren im Vollbild auf mehreren Monitoren, die Überblendung überlappender Projektoren nach Augenmaß und der Schwarzwert gegen das Grau eines echten Projektors.
- Venue-Setups, die auf einem anderen Computer gemacht wurden.
- Die echte NDI-Runtime und ein echter NDI-Empfänger.
- Hardware-Frame-Lock und Genlock und die Tabelle der Bildwiederholraten mit Bildschirmen, die unterschiedliche Raten haben.
- Alles unter Windows, auch Spout.

> Warnung: Die Mapping-Funktionen wurden mit Testbildern und einem Software-Renderer gebaut und getestet. Einen Test mit echtem Projektor oder mehreren Monitoren gab es noch nicht. Probiere deinen Aufbau im Veranstaltungsort aus, bevor die Show beginnt.

# Farbe: LUTs, HDR-Videos und die Anzeige {#color}

Ebenen, Mischung und das Hauptbild sind in NyrexVJ 8 Bit und haben den sRGB-Look. Dieses Kapitel behandelt die optionalen Werkzeuge rund um dieses Bild: einen Look aus einer LUT-Datei, Tone Mapping für HDR-Videos, eine Anzeige-Einstellung für jeden Ausgang und eine Komposition der Ebenen in linearem Licht. Es sagt auch klar, was es nicht gibt: Es gibt keine 10-Bit-Ausgabe und keine HDR-Ausgabe.

## Wie NyrexVJ mit Farbe umgeht {#color-model}

Jedes Bild in NyrexVJ liegt auf dieselbe Art vor. Es ist 8-Bit-RGBA mit der sRGB-Kurve und den Rec.-709-Farben (dasselbe wie sRGB), und Weiß ist 1,0. Ebenen, die Komposition und das Hauptbild werden so gemacht, und Ebenen werden in diesen gespeicherten Werten gemischt, wie es schon immer war. Ein Video wird mit seiner eigenen Farbmatrix und seinem Wertebereich in dieses Bild umgerechnet. Die Seite docs/COLOR.md im Projekt listet Weg für Weg auf, was welche Bittiefe behält und wie das gemessen wurde.

Keines der Werkzeuge unten ist nötig, und sind alle aus, sieht eine Show genauso aus wie vorher. Die Tabelle sagt, wofür jedes Werkzeug da ist und worauf es anfangs steht.

| Du willst | Nimm | Wo | Anfangs |
| --- | --- | --- | --- |
| Einen Look aus einem Grading-Programm | Farbstufe mit LUT (experimentell) | Einstellungen, Leistung, Farbe | Aus |
| Weichere Verläufe nach einer LUT | LUT-Ausgabe mit Dithering | Einstellungen, Leistung, Farbe, unter LUT-Stärke | Aus |
| Flaue, graue HDR-Videos normal aussehen lassen | HDR-Videos auf SDR abbilden (Tone Mapping) | Einstellungen, Leistung, Farbe | An nach einer Neuinstallation, aus bei einer Einstellungsdatei, die früher geschrieben wurde |
| Spitzenhelligkeit und Farben eines HDR-Videos aus seiner Datei nehmen | Spitzenhelligkeit und Primärfarben aus der Videodatei übernehmen | Einstellungen, Leistung, Farbe, unter Spitzenhelligkeit des Videos (Nits) | Aus |
| Überblendungen und Add, die sich wie Licht verhalten | Komposition in linearem Licht (experimentell) | Einstellungen, Leistung, Farbe | Aus |
| Einen Bildschirm oder Projektor, der auf Display P3, Rec. 2020 oder Gamma 2.4 steht | Anzeige dieses Ausgangs | Einstellungen, Ausgabe, in der Farbe des Ausgangs | Rec. 709 und sRGB, das ändert nichts |

Die Farbstufe, die HDR-Optionen und das lineare Licht sind Einstellungen des Programms. Ein Preset oder ein Show-Paket trägt sie nicht, eine Show, die du auf einen anderen Computer mitnimmst, sieht also so aus, wie die Einstellungen dieses Computers es sagen. Die Anzeige eines Ausgangs gehört zum Venue-Setup, siehe [Venue-Setups](#outputs/venues).

> Hinweis: Damit zwei Beamer zueinander passen, nimm die Farbregler des Ausgangs und der Slice, siehe [Kantenüberblendung und Farbe](#outputs/blending). Die Werkzeuge in diesem Kapitel tun das nicht.

## Ein Look aus einer .cube-Datei {#color-lut}

Eine LUT ist eine Tabelle, die jede Farbe in eine andere umrechnet, und so geben Grading-Programme einen Look an andere Programme weiter. NyrexVJ liest 3D-Tabellen im `.cube`-Format, das DaVinci Resolve, Adobe-Programme und viele andere ausgeben.

1. Hake unter Einstellungen, Leistung, Farbe Farbstufe mit LUT (experimentell) an. Darunter erscheinen die LUT-Regler.
2. Drück LUT-Ordner öffnen. Die Schaltfläche legt den Ordner `luts` im Datenordner an, falls er fehlt, und öffnet ihn, siehe [Wo er liegt](#files/data-where). Kopiere deine `.cube`-Datei hinein und drück Liste aktualisieren.
3. Wähle die Datei bei LUT-Datei. Der erste Eintrag, Keine LUT, lässt die Stufe ohne Look an.
4. Stell LUT-Stärke von 0 bis 1 ein, der Startwert ist 1. 0 ist das Originalbild, 1 ist der volle Look, dazwischen wird gemischt. Bei 0 wird die Stufe übersprungen.

Der Look wird einmal auf das fertige Hauptbild angewendet, nach dem Deck-Übergang und vor den Ausgängen, NDI, Spout und der Aufnahme, alles, was das Programm verlässt, hat ihn also. Die Transparenz des Bildes bleibt unberührt.

Die Datei wird gelesen, wenn du die Stufe einschaltest oder eine Datei wählst. Ersetzt du eine Datei mit demselben Namen, schalte die Stufe aus und wieder ein, oder wähle eine andere Datei und dann wieder die erste. Die Regler zeigen LUT geladen mit der Größe der Tabelle, zum Beispiel 33 x 33 x 33, und aktiv oder Stärke ist 0. Außerdem zeigen sie Zusätzlicher Grafikspeicher, das ist ein Bild mehr plus die Tabelle. Schaltest du die Stufe aus, wird nichts mehr gehalten, und das Bild ist genau so, als wäre sie nie an gewesen.

Was eine Datei enthalten darf:

- Gelesen werden nur 3D-Tabellen. `LUT_3D_SIZE` muss zwischen 2 und 65 Punkten pro Seite liegen. Eine Tabelle mit wenigen Punkten gibt ein gröberes Ergebnis als eine mit 33 Punkten.
- `DOMAIN_MIN`, `DOMAIN_MAX` und `LUT_3D_INPUT_RANGE` werden gelesen, und `TITLE` bleibt erhalten. Kommentarzeilen, die mit `#` beginnen, und eine Byte-Order-Mark sind erlaubt.
- Die erste Tabellenzeile ist Rot 0, Grün 0, Blau 0, und Rot ändert sich am schnellsten, wie in den Dateien von Adobe und Resolve. Jeder Wert muss zwischen -16 und 16 liegen.
- Eine Datei darf bis zu 64 MB groß sein. Die Liste zeigt keine größere Datei, keine Datei, deren Name `/`, `\`, `:` oder `..` enthält oder länger als 120 Bytes ist, und keine Datei, die nicht auf `.cube` endet. Sie zeigt höchstens 256 Dateien.

LUT-Ausgabe mit Dithering fügt ein festes, feines Muster hinzu, wenn das Ergebnis auf 8 Bit reduziert wird, damit weiche Verläufe weniger Streifen zeigen. Das Muster hängt nur von der Position des Pixels ab, ein stehendes Bild bleibt also in jedem Frame gleich, und eine Aufnahme oder NDI zeigt kein bewegtes Rauschen. Ein Wert, der schon eine genaue 8-Bit-Stufe ist, bleibt unverändert. Die Option ist standardmäßig aus und tut nichts, solange die Stufe aus ist, keine LUT hat oder auf Stärke 0 steht.

> Tipp: Die Tabelle wird auf das Bild so angewendet, wie es ist, in seinen 8-Bit-sRGB-Werten. NyrexVJ rechnet davor und danach keine Farben um, nimm also eine Tabelle, die für ein normales sRGB- oder Rec.-709-Bild gemacht wurde. Es gibt eine LUT für das ganze Programm, nicht eine pro Ebene, Ausgang oder Slice.

## Wenn eine LUT abgelehnt wird {#color-lut-errors}

Kann eine LUT nicht benutzt werden, zeigen die Regler eine farbige Zeile, und das Bild ändert sich nicht. Der Grund kommt vom Dateileser. Er bleibt auch in der deutschen Oberfläche auf Englisch, und die Zeilennummer folgt in Klammern, wenn der Leser sie kennt, zum Beispiel (line 12).

| Du siehst | Was es heißt | Was du tun kannst |
| --- | --- | --- |
| Die LUT konnte nicht geladen werden: 1D LUTs are not supported, use a 3D LUT | Die Datei ist eine 1D-Tabelle | Gib aus deinem Grading-Programm eine 3D-Tabelle als `.cube` aus |
| Die LUT konnte nicht geladen werden: LUT_3D_SIZE must be between 2 and 65 | Die Tabelle hat weniger oder mehr Punkte pro Seite als erlaubt | Gib sie mit einer Größe von 2 bis 65 neu aus, zum Beispiel 33 |
| Die LUT konnte nicht geladen werden: the table has ... lines but LUT_3D_SIZE ... needs ... | Es fehlen Zeilen oder es sind zu viele, die Datei ist vielleicht abgeschnitten | Kopiere die Datei noch einmal oder gib sie neu aus |
| Die LUT konnte nicht geladen werden: a table value is outside the range of -16 to 16 | Eine Zahl in der Tabelle ist zu groß oder zu klein | Gib die Tabelle neu aus |
| Die LUT konnte nicht geladen werden: the file is larger than 64 MB | Die Tabelle ist zu groß | Gib sie mit weniger Punkten pro Seite aus |
| Die LUT konnte nicht geladen werden: unknown line: ... | Die Datei hat eine Zeile, die der Leser nicht kennt | Öffne die Datei in einem Texteditor und sieh dir die genannte Zeile an, oder gib sie neu aus |
| Farbstufe nicht verfügbar: die Grafikkarte konnte das Ziel für die Farbstufe nicht erzeugen | Auf der Grafikkarte ist kein Platz für das zusätzliche Bild | Gib Grafikspeicher frei, zum Beispiel indem du andere Programme schließt, die die Grafikkarte nutzen |

## Der Effekt LUT {#lut-effect}

Der Effekt LUT legt einen `.cube`-Look auf einen Layer, einen Clip oder den Master statt auf einen ganzen Ausgang. Füg ihn wie jeden anderen Effekt hinzu. Unter seinen Reglern zeigt eine Liste die `.cube`-Dateien des LUT-Ordners, wähl eine unter .cube-Datei wählen. Stärke blendet zwischen dem Bild ohne den Look (0) und dem vollen Look (1).

- LUT-Ordner öffnet den Ordner `luts` im Datenordner. Leg die `.cube`-Dateien aus deinem Grading-Programm dort ab, und sie erscheinen sofort in der Liste.
- Die Datei wird mit denselben Regeln und Grenzen gelesen wie eine LUT eines Ausgangs, siehe [Wenn eine LUT abgelehnt wird](#color/color-lut-errors). Eine Datei, die sich nicht lesen lässt, lässt das Bild, wie es ist.
- Der Slot merkt sich nur den Namen der Datei. Öffnest du die Komposition auf einem Rechner, auf dem die Datei fehlt, zeigt der Effekt Diese .cube-Datei liegt nicht im LUT-Ordner und lässt das Bild unverändert durch. Kopier die Datei dort in den LUT-Ordner.
- Mehrere LUT-Effekte können dieselbe Datei benutzen. Sie wird nur einmal geladen.

## HDR-Videos {#color-hdr}

Manche Videos sind für HDR-Bildschirme gemacht (die Übertragungskurven PQ und HLG). Auf einem normalen Bildschirm sehen sie flau und grau aus, und der Video-Monitor sagt, dass die Datei HDR ist. HDR-Videos auf SDR abbilden (Tone Mapping) unter Einstellungen, Leistung, Farbe macht daraus ein normales Bild, während die Grafikkarte die Farben des Videos umrechnet.

Die Option ist nach einer Neuinstallation an, das heißt, wenn das Programm beim ersten Start keine Einstellungsdatei findet. Eine Einstellungsdatei, die vor dieser Option geschrieben wurde, lässt sie aus, ebenso eine beschädigte. Eine Show, die du vor langer Zeit aufgebaut hast, zeigt HDR-Videos deshalb vielleicht noch flau, bis du den Haken setzt. Die vier Regler unten erscheinen, solange sie an ist.

- Referenzweiß (Nits) sagt, wie hell normales Weiß im Video ist. Es reicht von 80 bis 400 und startet bei 203, dem üblichen Wert. Kleinere Werte machen das Bild heller.
- Spitzenhelligkeit des Videos (Nits) ist der hellste Wert, für den das Video gemastert wurde. Dort erreicht das Bild Weiß. Der Regler reicht von 400 bis 4000 und startet bei 1000.
- Spitzenhelligkeit und Primärfarben aus der Videodatei übernehmen ist anfangs aus. Ist es an, liest NyrexVJ den hellsten Wert, den die Datei angibt (MaxCLL, oder das Mastering-Display, wenn es kein MaxCLL gibt), und die Primärfarben der Datei und nimmt sie für dieses Video statt Spitzenhelligkeit des Videos. Ein Video ohne solche Werte nutzt weiter den Regler, und eine angegebene Spitze unter 400 Nits wird auf 400 angehoben. Werte, die keinen Sinn ergeben, etwa null oder ein Minimum über dem Maximum, werden ignoriert.
- Tone Mapping wählt Weiche Schulter, die die Helligkeit bis 80 Prozent von normalem Weiß in Ruhe lässt und nur die hellsten Teile abrundet, oder Filmic mit mehr Kontrast. Weiche Schulter ist der Startwert.

Was mit jedem Pixel eines HDR-Videos passiert:

1. Das Video wird mit seiner eigenen Matrix und seinem Wertebereich von YCbCr in RGB umgerechnet, wie jedes Video.
2. Die Kurve wird aufgehoben. PQ wird zu Nits decodiert. HLG wird decodiert und mit dem HLG-System-Gamma geformt, wofür die Spitze auf 400 bis 2000 Nits begrenzt wird.
3. Der Wert wird durch das Referenzweiß geteilt, normales Weiß ist dann 1,0.
4. Die Helligkeit wird mit der gewählten Kurve per Tone Mapping abgebildet, und die Farbe wird mit demselben Faktor skaliert, Farbton und Sättigung bleiben also erhalten. Die Kurve erreicht Weiß bei der Spitzenhelligkeit des Videos.
5. Die Farben werden nach Rec. 709 umgerechnet, aus Rec. 2020, aus Display P3, wenn die Datei das sagt, oder aus BT.709, wenn die Datei das sagt und Spitzenhelligkeit und Primärfarben aus der Videodatei übernehmen an ist. Eine Farbe, die Rec. 709 nicht zeigen kann, wird zum Grau gleicher Helligkeit hin geschoben und nicht abgeschnitten. Das Ergebnis wird mit der sRGB-Kurve gespeichert.

Das Tone Mapping wirkt nur auf Videos, deren Datei PQ (SMPTE ST 2084) oder HLG (ARIB STD-B67) sagt, und nur, solange Videofarben auf der Grafikkarte umrechnen an ist, was standardmäßig der Fall ist. Videos, die der Prozessor umrechnet, und HAP-Videos bleiben unverändert, und ein normales SDR-Video sieht mit der Option gleich aus. Rechne HDR-Material vor der Show nach SDR um, wenn du es als HAP brauchst.

Der Video-Monitor unter Einstellungen, Leistung, Videos und der Tooltip eines Clips in der Library sagen, in welchem von drei Fällen ein Video ist:

- Wird ohne Tone Mapping gezeigt, die Farben wirken deshalb flach. Die Option ist aus.
- Auf der Grafikkarte auf SDR abgebildet, mit der Spitze in Nits und der Angabe, ob sie aus der Videodatei oder aus der Einstellung kommt.
- Tone Mapping ist an, aber der Prozessor wandelt dieses Video um, deshalb wird es ohne Tone Mapping gezeigt.

Es ist eine vernünftige Umrechnung, keine kalibrierte. Vergleiche eine Datei, die du kennst, mit einem Referenzplayer und stell die beiden Werte nach Augenmaß ein. Sieht ein HDR-Clip noch flau aus, lies [Ein Video sieht flau und grau aus](#troubleshooting/hdr-flat).

## Was die Datei über ihre Farben sagt {#color-tags}

Eine HDR-Datei kann Zahlen darüber tragen, wie sie gemastert wurde. NyrexVJ liest sie aus dem decodierten Bild, einmal pro Änderung und nicht bei SDR-Videos, und zeigt sie im Video-Monitor und im Tooltip eines Clips in der Library. Die erste Zeile ist die Überschrift, zum Beispiel HDR-Video (PQ, BT.2020, 900 nit). Darunter stehen der hellste Pixel (MaxCLL), das durchschnittliche Bild (MaxFALL), die kleinste und die größte Helligkeit des Mastering-Displays und, wenn seine Primärfarben gültig sind, seine Farben, sofern sie zu Rec. 709, Display P3 oder Rec. 2020 passen. Diese Zahlen zu lesen und zu zeigen ändert nichts am Bild. Nur Spitzenhelligkeit und Primärfarben aus der Videodatei übernehmen nutzt sie.

Neben diesen Zahlen sagt eine Datei, wie ihre Farben geschrieben sind: die Übertragungskurve, die Primärfarben und die Matrix, als Zahlen nach ITU-T H.273, dieselben Zahlen, die FFmpeg meldet. NyrexVJ zeigt für jeden Code, den es nicht einhalten kann, einen Hinweis. Die Hinweise ändern nichts am Bild, und ein Code, den NyrexVJ nicht kennt, wird mit seiner Nummer genannt und nie geraten.

| Was die Datei sagt | Was NyrexVJ tut | Was der Hinweis sagt |
| --- | --- | --- |
| Übertragungskurve BT.709, nicht angegeben, Gamma 2.2, SMPTE 170M, SMPTE 240M oder sRGB (Codes 1, 2, 4, 6, 7, 13) | Zeigt es als SDR | Nichts |
| Übertragungskurve BT.2020 für 10 oder 12 Bit (Codes 14, 15) | Zeigt es als SDR, weil die Kurve praktisch dieselbe ist wie bei BT.709 | SDR-Video mit der BT.2020-Kurve (Code 14). Es wird als SDR gezeigt, die Kurve ist dieselbe wie bei BT.709. |
| Übertragungskurve PQ oder HLG (Codes 16, 18) | Behandelt es als HDR und bildet es per Tone Mapping ab, wenn die Option an ist | Die HDR-Zeilen von oben |
| Jede andere Übertragungskurve, etwa linear (Code 8), log, xvYCC, Gamma 2.8 oder eine unbekannte Nummer | Zeigt es als SDR mit der normalen Kurve | Die Übertragungskurve linear (Code 8) wird nicht unterstützt, das Video wird als SDR gezeigt und die Töne können abweichen. |
| Primärfarben BT.2020, DCI P3 oder Display P3 (Codes 9, 11, 12) bei einem SDR-Video | Zeigt es ohne Farbraumumrechnung, die Farben wirken deshalb weniger gesättigt | SDR-Video mit BT.2020-Farben: wird ohne Farbraumumrechnung gezeigt, die Farben wirken weniger gesättigt. |
| Alle anderen Primärfarben, etwa generic film (Code 8) oder eine unbekannte Nummer | Behandelt sie als Rec. 709 | Die Farbprimärvalenzen generic film (Code 8) werden nicht unterstützt, das Video wird als Rec. 709 gezeigt. |
| Primärfarben eines HDR-Videos | Nimmt Rec. 2020, bei Code 12 Display P3 und den Code der Datei, wenn Spitzenhelligkeit und Primärfarben aus der Videodatei übernehmen an ist | Bei Tone Mapping an und einem Code, der nicht genutzt wird: Die Farbprimärvalenzen ... werden für dieses HDR-Video nicht verwendet, es wird Rec. 2020 angenommen. |
| Eine Farbmatrix, die nicht unterstützt wird, etwa SMPTE 240M (Code 7), FCC (4), ICtCp (14) oder eine unbekannte Nummer | Rät wie bisher nach der Höhe: BT.709 ab 720 Zeilen, sonst BT.601 | Die Farbmatrix SMPTE 240M (Code 7) wird nicht genau unterstützt, die Farben dieses Videos können abweichen. |

Zwei weitere Dinge können auf den Bildern einer Datei stehen. Beide zeigen sich als Hinweis, und keines wird abgespielt.

- Dolby-Vision-Daten. Der Hinweis sagt, dass Dolby-Vision-Daten gefunden wurden und das Video als Basisebene gezeigt wird. Eine Datei mit einer zu HDR10 oder HLG kompatiblen Basisebene sollte wie HDR10 oder HLG aussehen, das ist angenommen und wurde nicht gesehen. Eine Datei mit Profil 5 hat keine solche Basisebene und wird wahrscheinlich mit falschen Farben gezeigt. Es stand keine Dolby-Vision-Datei zur Verfügung, die Erkennung wurde also nie ausgelöst gesehen.
- Dynamische HDR10+-Daten. Der Hinweis sagt, dass sie ignoriert werden und nur die statischen HDR-Daten zählen. Das wurde nur mit einem Clip gesehen, der für den Test gemacht wurde.

## Die Anzeige eines Ausgangs {#color-display}

Öffne unter Einstellungen, Ausgabe den Tab des Ausgangs. Anzeige dieses Ausgangs sagt NyrexVJ, was der Bildschirm oder Projektor an diesem Ausgang erwartet. Der Abschnitt steht unter Farbe dieses Ausgangs und hat zwei Regler, ein Häkchen und eine Schaltfläche.

| Regler | Auswahl | Anfangs |
| --- | --- | --- |
| Farbraum | Rec. 709, Display P3, Rec. 2020 | Rec. 709, dasselbe wie sRGB |
| Übertragungskurve | sRGB, Gamma 2.2, Gamma 2.4, Gamma 2.6, PQ, HLG | sRGB |
| 10 Bit pro Kanal anfordern | an oder aus | aus |

Mit den Standardwerten passiert gar nichts. Mit anderen Werten wird nur das Bild dieses Ausgangs umgerechnet. Es wird mit der sRGB-Kurve decodiert, in linearem Licht von Rec. 709 in die gewählten Farben umgerechnet und mit der gewählten Kurve wieder codiert. Das geschieht nach der Farbkorrektur von Slice und Ausgang und vor Kantenüberblendung, Helligkeit und Schwarzwert, bei einem flachen und einem 3D-gemappten Ausgang gleichermaßen. Das Testbild und die Sync-Balken werden nicht umgerechnet. Die NDI-Quelle dieses Ausgangs zeigt das umgerechnete Bild, weil sie den Ausgang so überträgt, wie das Fenster ihn zeigt.

Wähle eine Einstellung nur, wenn Bildschirm oder Projektor wirklich so eingestellt ist, zum Beispiel ein Projektor im Display-P3-Modus. Eine falsche Einstellung macht Farben matt oder zu kräftig. Anzeige zurücksetzen bringt die Standardwerte zurück und ist grau, solange sie eingestellt sind. Die Einstellung steht im Venue-Setup und nur dann, wenn sie nicht der Standard ist, siehe [Venue-Setups](#outputs/venues).

Das Bild von NyrexVJ selbst bleibt 8 Bit SDR. Die Umrechnung setzt voraus, dass es auf einem Rec.-709-sRGB-Bildschirm stimmt. NyrexVJ liest weder das Farbprofil noch die EDID eines Bildschirms, du stellst es also von Hand ein.

**PQ und HLG (seit 0.121.0).** Diese beiden Kurven machen das Fenster dieses Ausgangs zu einem HDR-Signal. Wählst du eine davon, wird auch der Farbraum auf Rec. 2020 gestellt. SDR-Weiß liegt bei 203 Nits, wie BT.2408 empfiehlt: Mit PQ wird Weiß ein Signal von etwa 58 %, mit HLG etwa 75 % (HLG geht von einem 1000-Nits-Bildschirm aus). NyrexVJ kann dem Betriebssystem oder dem Bildschirm nicht sagen, dass das Signal HDR ist: Es werden keine HDR-Metadaten gesendet, und Windows und Linux behandeln das Fenster wie jedes andere. Nimm PQ oder HLG nur für einen Bildschirm, einen LED-Prozessor oder ein Aufnahmegerät, das du an diesem Eingang von Hand auf PQ oder HLG stellst. Auf einem normalen Desktop sieht das Bild blass aus. Das Testbild bleibt SDR.

**10 Bit pro Kanal.** 10 Bit pro Kanal anfordern öffnet das Fenster dieses Ausgangs neu mit einem 10-Bit-Framebuffer, wenn der Treiber einen hergibt. Unter den Reglern zeigt die Seite, was das Fenster wirklich bekommen hat (Fensterformat und Signal dieses Fensters), und warnt, wenn 10 Bit angefordert und weniger geliefert wurden oder wenn eine HDR-Kurve in 8 Bit läuft, was in weichen Verläufen Stufen zeigt. Das NDI dieses Ausgangs sendet weiter 8-Bit-SDR-Video, mit PQ oder HLG trägt es also die HDR-Kurve, ohne es zu sagen, und auch davor warnt die Seite. Spout, die Haupt-NDI-Ausgabe und Aufnahmen sind immer 8 Bit SDR mit sRGB und Rec.-709-Farben.

> Tipp: Die meisten Monitore nutzen sRGB. Viele Beamer und Fernseher nutzen Gamma 2.4. Sieh dir das Bild nach jeder Änderung auf dem echten Bildschirm an.

## Ebenen in linearem Licht {#color-linear}

Normalerweise werden die Ebenen in den gespeicherten sRGB-Werten gemischt. So hat NyrexVJ schon immer ausgesehen, und deshalb wirkt eine Überblendung auf halbe Deckkraft dunkler als das halbe Licht und werden zwei helle Ebenen beim Addieren so schnell weiß. Die Komposition in linearem Licht (experimentell) mischt die Ebenen stattdessen so, wie sich Licht addiert. Du schaltest sie unter Einstellungen, Leistung, Farbe ein.

- Die Ebenen werden in lineares Licht umgerechnet, in zwei 16-Bit-Float-Bildern gemischt und im letzten Schritt wieder in das normale 8-Bit-Bild verwandelt. Normal, Add, Screen und Multiply und die Deckkraft jeder Ebene folgen dann dem echten Licht. Eine Überblendung sieht heller aus als vorher, ein Add wirkt weicher und behält Farben, die früher in Weiß gelaufen sind.
- Werte über Weiß bleiben bis zu diesem letzten Schritt erhalten. Werte über Weiß bestimmt, was dort mit ihnen passiert. Clip, der Startwert, schneidet sie ab, wie es das normale Bild ohnehin tut. Weiche Schulter und Filmic holen sie in den Bereich zurück und behalten das Farbgleichgewicht. Weißpunkt (Vielfaches von Weiß) legt fest, das Wievielfache von normalem Weiß das Tone Mapping auf Weiß herunterholt. Er reicht von 1,5 bis 16, startet bei 4 und erscheint nur mit Weicher Schulter und Filmic.
- Alles nach der Komposition ist wie vorher: die Master-Effekte, die Farbkorrektur, der Übergang, die Farbstufe, die Ausgänge, NDI, Spout und die Aufnahme. Das Bild, das NyrexVJ verlässt, ist weiterhin 8 Bit.
- Die Effekte einer Ebene und die Modi ab Subtract rechnen weiterhin mit Werten zwischen 0 und 1, und die Ebenenbilder selbst sind 8 Bit. Ein HDR-Video wird per Tone Mapping abgebildet oder abgeschnitten, bevor es die Komposition erreicht.
- Sie braucht zwei Bilder mehr Grafikspeicher, 31,6 MiB bei 1920 x 1080, und mehr Grafikzeit. Mit dem Software-Renderer der Tests brauchten vier Ebenen bei 1920 x 1080 132 ms statt 72 ms pro Bild. Eine echte Grafikkarte dürfte deutlich besser sein, das wurde aber nicht gemessen. Zusätzlicher Grafikspeicher zeigt die Zahl, und schaltest du die Option aus, wird nichts mehr gehalten, und das Bild ist genau so, als wäre sie nie an gewesen.

In einem Beispiel aus den Tests ergab eine Ebene mit der Farbe 51 / 153 / 204 bei 50 Prozent über Schwarz 26 / 76 / 102 mit der normalen Mischung und 35 / 111 / 149 in linearem Licht. Zu sich selbst addiert, ergab dieselbe Ebene normal 102 / 255 / 255 und in linearem Licht mit Clip 73 / 209 / 255.

Die Regler zeigen Bilder in linearem Licht und auf dem normalen Weg als zwei Zähler. NyrexVJ weicht auf den normalen Weg aus, solange der Crossfader, die Gruppen oder die Busse A und B mischen und solange eine Route ein Bild aus der Mitte des Ebenenstapels braucht. Diese Bilder sehen aus wie vorher. Lässt sich ein Shader der Komposition nicht bauen, bleibt die Option aus, und die Regler nennen den Grund. Lassen sich die zwei Float-Bilder nicht anlegen, weil der Grafikspeicher voll ist oder es kein 16-Bit-Float-Ziel gibt, schaltet sich das lineare Licht für den Rest der Sitzung selbst aus, und Aus- und Einschalten der Option versucht es erneut.

Das lineare Licht ist eine Einstellung des Programms und nicht der Show. Ein Preset, ein Show-Paket oder ein Venue-Setup trägt es nicht. Eine Show, die mit der normalen Mischung gebaut wurde, ändert ihren Look, wenn du das einschaltest. Entscheide es also, bevor du einen Look baust, nicht während der Show.

## Was die Grafikkarte meldet {#color-depth}

Einstellungen, Leistung, Farbe endet mit Format des Hauptbilds. Das ist, was die Grafikkarte für das Hauptbild meldet, zum Beispiel 8/8/8/8 Bit. Auf der Ausgabe-Seite der Einstellungen zeigt jeder Ausgang das Format seines Fensters als Fensterformat, gefolgt von einem Urteil, und eine Zeile Treiber bietet mit den Erweiterungen, die der Treiber für Pixelformate, Float-Formate, sRGB-Framebuffer und Farbräume auflistet.

Das Urteil ist eines von unbekannt, 8 Bit, 10-Bit-Bild gemeldet oder Float-Bild gemeldet. Es ist nur eine Messung des Fensters beim Öffnen. Es sagt nicht, was Kabel, Bildschirm oder Projektor damit machen, und eine aufgelistete Erweiterung ist kein Beweis, dass ein 10-Bit- oder HDR-Bild den Bildschirm erreicht. NyrexVJ verlangt ein 10-Bit-Fenster nur, wenn bei einem Ausgang 10 Bit pro Kanal anfordern an ist, und nie ein Float- oder HDR-Fenster. In den Tests bekam ein Fenster, das 10 Bit pro Kanal verlangte, auf dem virtuellen Bildschirm trotzdem 8/8/8/8.

## Was Farbmanagement nicht kann {#color-limits}

Das Bild, das NyrexVJ verlässt, bleibt auf jedem Weg 8 Bit und SDR, auch mit der Komposition in linearem Licht, die ihre Float-Bilder nur innerhalb der Komposition hält. Im Einzelnen:

- Es gibt keine 10-Bit-Ausgabe und keine HDR-Ausgabe. Ein 10-Bit-Video wird beim Zeigen auf 8 Bit reduziert, und eine Aufnahme in einem 10-Bit-Format wie ProRes enthält trotzdem ein 8-Bit-Bild.
- Nichts wird als PQ oder HLG an einen Bildschirm, NDI, Spout, den Recorder oder eine SDI-Karte geschickt, und nirgends werden HDR-Metadaten oder ein Farbraum geschrieben. Die Metadaten einer Videodatei werden gelesen und gezeigt, nie weitergegeben. NDI geht als 8-Bit-RGBX hinaus, und SDI gibt es nicht.
- Das Hauptbild ist kein Float-Bild, und es gibt kein 10-Bit-Fenster. Lineares Licht für den Mixer, die Gruppen, die Busse A und B und die Übergänge gibt es nicht.
- NyrexVJ liest weder das Farbprofil noch die EDID eines Bildschirms. Farbraum und Kurve eines Ausgangs stellst du von Hand ein, und die Auswahl der Kurven kennt vier SDR-Kurven und weder PQ noch HLG.
- Aufnahmen sind für Farben, Kurve und Matrix als Rec. 709 markiert, obwohl das Bild selbst die sRGB-Kurve nutzt. Das ist so geblieben, weil eine Änderung jede alte Aufnahme verändern würde.
- Es gibt eine LUT für das ganze Programm. LUTs pro Ebene, pro Ausgang oder pro Slice, 1D-Tabellen und `.3dl`- oder `.look`-Dateien werden nicht unterstützt.
- Ein SDR-Video mit großem Farbraum (BT.2020 oder Display P3) wird nicht nach Rec. 709 umgerechnet, seine Farben wirken deshalb weniger gesättigt, siehe [Was die Datei über ihre Farben sagt](#color/color-tags). Ob sich das ändern soll, ist offen, weil es den Look jeder solchen Datei in einer bestehenden Show verändern würde.

Das HDR-Bild ist eine vernünftige Umrechnung, keine kalibrierte. Die Anzeige-Einstellung setzt voraus, dass der Bildschirm wirklich im gewählten Farbraum und mit der gewählten Kurve arbeitet, und die Spitze aus einer Datei ist nur so richtig wie das Werkzeug, das sie geschrieben hat. Ein Event, das eine echte 10-Bit- oder HDR-Kette braucht, lässt sich mit diesem Programm nicht machen, siehe docs/KNOWN_ISSUES.md.

## Was getestet wurde und was nicht {#color-tested}

Der Farbcode wurde gegen Rechenmodelle und gegen Zahlen aus den Normen geprüft, nicht gegen einen Bildschirm. Das lief auf einem Linux-Computer mit einem Software-Renderer, einem virtuellen Bildschirm und ohne Grafikkarte:

- Die Kurven, die Farbräume und das Tone Mapping gegen veröffentlichte Referenzpunkte. Beispiele sind, dass 100 Nits der PQ-Wert 0,5081 sind und dass das HLG-Signal 0,75 bei einer Spitze von 1000 Nits etwa 203 Nits ergibt.
- Die echten Shader der LUT-Stufe, des Ditherings, der Anzeige-Umrechnung, der HDR-Umrechnung und des linearen Lichts gegen ein Modell auf dem Prozessor. Der größte Unterschied war eine Stufe von 255 bei der LUT und keiner bei der Anzeige-Umrechnung, dem Dithering und dem linearen Licht. Die HDR-Umrechnung stimmte auf den flachen Teilen der Testclips mit einem mittleren Fehler unter einer Stufe mit dem Modell überein.
- Ein paar kurze Testclips, die für diesen Zweck gemacht wurden. Dazu gehören HDR-Clips mit und ohne HDR-Daten, ein SDR-Clip mit der BT.2020-Kurve, ein Clip mit Codes, die nicht unterstützt werden, und ein Clip mit HDR10+-Daten.

Nicht ausprobiert: eine echte HDR-Datei aus einer Kamera oder von einem Streamingdienst, eine Dolby-Vision-Datei, ein HDR-Display, ein Bildschirm oder Projektor mit großem Farbraum, eine Capture-Karte, eine echte Grafikkarte, Windows und Spout und ein Vergleich mit einem Referenzplayer. docs/HDR_DISPLAY_MEASUREMENT.md ist das Protokoll für den Tag, an dem jemand an einem echten HDR-Display misst. Seine Ergebnisspalten sind leer, weil es noch niemand durchgeführt hat. Die Kommandozeilenoption `--color-selftest` wiederholt die Prüfungen, siehe [Selbsttests](#cli/cli-selftests).

> Warnung: Das Farbmanagement wurde gegen ein Rechenmodell der Farben gebaut und getestet, mit einem Software-Renderer und ein paar kurzen Testclips. Mit einer echten HDR-Datei, einem Bildschirm oder Projektor mit großem Farbraum, einer Capture-Karte oder einer echten Grafikkarte wurde es nicht ausprobiert. Sieh dir das Bild vor der Show auf dem echten Bildschirm an.
# Aufnahme {#recording}

## Starten und beenden {#record-start}

NyrexVJ kann das fertige Bild der Show in eine Videodatei aufnehmen, während es läuft. Nutze das Menü Ausgabe, Aufnahme starten, oder `Strg+Umschalt+R`, und dieselben Tasten beenden sie wieder. Einstellungen, Aufnahme hat alle Optionen und Live-Zahlen. Die Statusleiste zeigt REC, die aufgenommene Zeit und in Orange die verworfenen Bilder.

Beenden speichert die Datei. Schließt du das Programm während der Aufnahme, speichert es die Datei zuerst. Abbrechen und löschen hält sofort an und löscht die Datei. Dateien tragen Datum und Uhrzeit des Starts im Namen und liegen im Ordner Recordings des Datenordners, außer du wählst einen anderen Ordner.

Ein Dateiname sieht so aus: `NyrexVJ_2026-11-25_20-15-00.mp4`, also Datum und Uhrzeit des Starts und die Endung des Formats. Gibt es den Namen schon, folgen `_2`, `_3` und so weiter. Der Ordner wird angelegt, wenn es ihn nicht gibt. Ordner öffnen öffnet ihn, und Standard geht zurück zum Ordner Recordings. Schließt du das Programm während einer Aufnahme, wartet es bis zu 10 Sekunden, bis der Encoder die Datei fertig geschrieben hat.

Die Aufnahme braucht FFmpeg. Findet NyrexVJ es nicht, sagt das Einstellungen, Aufnahme und verweist auf Einstellungen, Leistung. Erneut prüfen wiederholt den Test, nachdem du FFmpeg installiert oder geändert hast, siehe [FFmpeg](#video/ffmpeg).

Unter Aufnahme kann Start Sofort, Beim nächsten Beat oder Beim nächsten Takt sein. Während NyrexVJ auf den Beat wartet, heißt der Knopf Warte auf den Beat, abbrechen. Länge kann Bis du sie stoppst, eine Zahl von Sekunden oder eine Zahl von Beats sein; mit einer Länge stoppt die Aufnahme von selbst, und Beats folgen der Beat-Uhr, eine Tempoänderung macht die Datei also länger oder kürzer. Aufnahme in eine leere Zelle der gewählten Ebene legen nimmt die gespeicherte Datei in die Bibliothek und legt sie in die erste leere Zelle des Layers, der in diesem Moment gewählt ist; ist der Layer voll, kommt die Datei nur in die Bibliothek.

## Was aufgenommen wird {#record-what}

Das Bild, das die Engine für die Komposition rendert, dasselbe Bild, das an die Vorschau, an Spout und an NDI geht. Es hat die Auflösung der Komposition und wird auf die Größe skaliert, die du für die Datei wählst. Was ein einzelnes Ausgabefenster nach dem Mapping zeigt, wird nicht aufgenommen, nutze dafür NDI pro Ausgang oder eine Aufnahme des Fensters. Die Aufnahme hat keine Transparenz und keinen Ton aus Videos. Der Ton kommt aus der Audioquelle unter Einstellungen, Audio, wenn Ton aufnehmen angehakt ist.

Das Bild wird vor Slices, Masken, Verzerrung und Kantenüberblendung genommen. Der letzte Schritt der Engine schreibt für die Live-Show Alpha 1, eine Live-Aufnahme ist also immer undurchsichtig. Ein transparentes Video geht nur mit einem Offline-Render, siehe unten. Auch der Clip-Ton gehört nicht zu einer Aufnahme.

## Formate {#record-formats}

NyrexVJ probiert jedes Format mit einem kleinen Testbild aus und listet nur die, die auf deinem Computer funktionieren. FFmpeg übernimmt das Kodieren.

| Format | Datei | Gut für |
| --- | --- | --- |
| H.264 | MP4 | Weitergeben und kleine Dateien, der Prozessor arbeitet |
| H.264 auf der Grafikkarte | MP4 | Dasselbe, die Grafikkarte arbeitet |
| HEVC auf der Grafikkarte | MP4 | Kleinere Dateien als H.264 |
| ProRes 422 HQ und 4444 | MOV | Videoschnittprogramme |
| HAP, HAP Alpha und HAP Q | MOV | VJ-Programme, sehr leicht abzuspielen |
| Motion JPEG | MOV | Einfach und robust |
| FFV1 | MKV | Verlustfreie Archive |
| VP9 | MKV | Das Web, langsam zu kodieren |

Die Prüfung läuft in einem Worker-Thread, wenn du die Seite öffnest. Fehlt FFmpeg oder öffnet sich kein Format, startet nichts, und die Seite sagt es. MP4-Dateien und VP9 bekommen AAC-Ton. ProRes, HAP, Motion JPEG und FFV1 bekommen unkomprimierten PCM-Ton. Die Farben sind als BT.709 markiert, ein Player zeigt also, was die Vorschau zeigt. Motion JPEG ist als BT.601 markiert, wie es sein Dateiformat verlangt. HAP braucht eine Bildgröße, die ein Vielfaches von 4 ist, jedes andere Format ein Vielfaches von 2, und die Größe wird abgerundet.

Die Formate auf der Grafikkarte (NVENC, Quick Sync und AMF) werden nur gelistet, wenn sie auf deinem Computer öffnen. Sie wurden nie auf einer echten Grafikkarte probiert.

## Größe, Bildrate und Qualität {#record-size}

Die Größe ist wie die Ausgabe, 1280 x 720, 1920 x 1080, 2560 x 1440, 3840 x 2160 oder eine benutzerdefinierte Größe, mit insgesamt bis zu 3840 x 2160 Pixeln. Die Bildrate ist 24, 25, 30, 48, 50, 60, 90 oder 120. Qualität legt die Bitrate von H.264, HEVC und VP9 fest und den Quantisierer von Motion JPEG, die anderen Formate haben eine feste Qualität. Einstellungen, Aufnahme zeigt den Speicher, den die Aufnahme braucht.

Eine benutzerdefinierte Größe kann 16 bis 7680 Pixel pro Seite haben. Das Bild wird auf der Grafikkarte skaliert. Eine Größe, die der Komposition entspricht, wird eins zu eins kopiert. Ändert sich die Ausgabegröße während einer Aufnahme, behält die Datei ihre Größe, das Bild wird skaliert, und die Seite zählt die Änderungen als Änderungen der Ausgabegröße. Die Bildrate ist das Raster der Zeitleiste in der Datei. Die Show selbst behält ihr eigenes Tempo.

Bei H.264, HEVC und VP9 ist die Bitrate Breite x Höhe x Bildrate x (0,02 + 0,20 x Qualität / 100), mal 0,7 für HEVC und 0,8 für VP9, und sie bleibt zwischen 1 und 400 Mbit/s. Eine Aufnahme braucht im Hauptspeicher einen Pool von 5 bis 10 Bildern in der Dateigröße, so viele wie in 256 MiB passen, dazu ein paar Bilder auf der Grafikseite. Bei 1920 x 1080 sind das etwa 110 MiB, bei 3840 x 2160 etwa 380 MiB. Es zählt nicht zum Ausgabe-Speicherbudget.

## Ton {#record-sound}

Der Ton kommt aus der Audioquelle unter Einstellungen, Audio, als das Mono-Signal, das auch die Beat-Analyse nutzt, und nur, wenn diese Quelle ein echter Eingang oder System-Audio ist. Das Demo-Signal wird nicht aufgenommen. Ohne echte Quelle hat die Datei keine Tonspur, und die Seite sagt es. Die Abtastrate der Quelle wird für die Datei benutzt. Kann ein Format diese Rate nicht halten, wird der Ton weggelassen, und die Seite sagt, warum.

Ton und Bild folgen der Uhr an der Wand. Der Encoder vergleicht die Samples, die er geschrieben hat, mit der Zeit, die vergangen ist. Er fügt Stille ein, wenn der Ton mehr als 40 ms hinterherhinkt, und verwirft Samples, wenn er mehr als 40 ms voraus ist, damit ein hängendes oder neu gestartetes Audiogerät die Datei nicht auseinanderlaufen lässt. Ton aufgenommen zeigt die geschriebenen Sekunden, und Ton korrigiert zeigt, wie viel Stille eingefügt und wie viel Ton verworfen wurde. Der Audiopuffer fasst etwa 11 Sekunden. Fällt der Encoder weiter zurück, gehen Samples verloren und werden gezählt. Stereo ist nicht möglich, weil die Analyse einen Kanal liefert.

## Die Show geht vor {#record-safe}

Die Aufnahme lässt die Show nie warten. Im Render-Thread wird nur eine Kopie des Bildes gemacht, und alles Langsame läuft in einem anderen Thread. Ist der Encoder langsamer als die Show, werden Bilder verworfen und gezählt, statt das Bild anzuhalten. Die Datei hält Echtzeit, Video und Ton bleiben also im Takt, auch wenn die Show stockt. Mit der Option Datei nach einem Absturz lesbar halten übersteht die Datei einen Absturz, und eine volle Festplatte beendet die Aufnahme sauber.

So funktioniert es:

1. Im Render-Thread wird nur eine Kopie gemacht. Nachdem die Engine das Bild gezeichnet hat, skaliert und spiegelt ein Blit es in ein Aufnahmeziel und kopiert es in einen von drei Pixelpuffern. Ein Fence markiert die Kopie, und nichts wartet auf die Grafikkarte.
2. Alles Langsame läuft in einem anderen Thread. Der fertige Puffer geht in ein Bild aus einem Pool begrenzter Größe und zu einem Encoder-Thread, der mit Hintergrund-Priorität läuft. Er wandelt die Farben um, kodiert, schreibt die Datei und prüft einmal pro Sekunde den freien Platz auf der Platte.
3. Es wird nicht gewartet, nur verworfen. Ist der Pool voll, weil der Encoder langsamer ist als die Show, wird das neue Bild verworfen und gezählt. Dasselbe gilt, wenn alle drei Lesepuffer noch beschäftigt sind.
4. Die Datei hält Echtzeit. Jedes Bild bekommt aus der Zeit, zu der es gerendert wurde, einen Platz im Raster der Bildrate, und ein zweites Bild im selben Platz wird übersprungen. Stockt die Show, bleiben die Plätze dazwischen leer, und die Datei zeigt während der Lücke das vorherige Bild. Die Datei hat eine variable Bildrate und keine doppelten Bilder, das Video ist also so lang wie die echte Zeit.

Beenden wartet auf die drei Lesepuffer, lässt den Encoder seine Warteschlange leeren und schreibt das Ende der Datei. Während der Aufnahme zeigt Einstellungen, Aufnahme diese Zahlen.

| Zahl | Was sie dir sagt |
| --- | --- |
| Aufgenommene Bilder, Dateigröße | Was bis jetzt in der Datei ist |
| Auslastung des Encoders, Warteschlange | Wie beschäftigt der Encoder ist und wie viele Bilder von der Poolgröße auf ihn warten |
| Zeit im Render-Durchlauf | Was die Kopie den Render-Thread kostet, in Millisekunden |
| Verworfene Bilder | Bilder, die verloren gingen, weil der Encoder oder die Lesepuffer nicht mitkamen. Das deutet auf einen langsamen Encoder |
| Wiederholte Bilder | Plätze ohne neues Bild. Das deutet auf eine langsame Show, nicht auf den Encoder |
| Änderungen der Ausgabegröße | Wie oft sich die Ausgabegröße während der Aufnahme änderte |
| Ton aufgenommen, Ton korrigiert | Sekunden geschriebener Ton und die Stille und der Ton, die eingefügt und verworfen wurden, um ihn im Takt zu halten |

> Tipp: Nimm eine lange Show mit H.264 oder einem Hardware-Format in mäßiger Qualität auf. ProRes und FFV1 füllen eine Platte schnell.

## Wenn etwas schiefgeht {#record-failures}

Die Show wird nie von einem Aufnahmeproblem angehalten, und der Render-Thread wartet nie auf den Encoder.

| Situation | Was passiert |
| --- | --- |
| Weniger als 256 MiB frei auf der Platte | Die Aufnahme endet sauber. Die Datei ist fertig und lässt sich abspielen, und die Meldung sagt, dass die Platte fast voll ist |
| Die Datei lässt sich nicht schreiben, zum Beispiel wegen eines Plattenfehlers oder eines entfernten Laufwerks | Die Aufnahme hält mit der Meldung an, und die Teildatei bleibt |
| Der Encoder oder die Farbumwandlung schlägt fehl | Dasselbe, und der Text von FFmpeg steht im Log |
| Der Ordner lässt sich nicht anlegen oder kein Dateiname ist frei | Nichts startet, und die Meldung sagt, warum |
| FFmpeg fehlt oder kein Encoder öffnet | Nichts startet. Einstellungen, Aufnahme verweist auf die FFmpeg-Einrichtung |
| Das Programm oder der Computer bleibt während der Aufnahme stehen | Mit Datei nach einem Absturz lesbar halten (standardmäßig an, für MP4 und MOV) wird die Datei in Fragmenten geschrieben, die auf die Platte geschrieben werden, sodass sich bis kurz vorher Aufgenommenes noch abspielen lässt. Eine MKV-Datei oder eine Datei, die mit ausgeschalteter Option aufgenommen wurde, öffnet sich in vielen Playern vielleicht nicht |
| Abbrechen und löschen | Die Datei wird gelöscht |

## Schnappschuss als Clip {#snapshot}

Ausgabe, Schnappschuss als Clip nimmt das Bild, das gerade hinausgeht, und macht daraus einen Bild-Clip. Das Bild wird als PNG-Datei im Ordner `snapshots` des Datenordners gespeichert, kommt in die Bibliothek und in die erste freie Zelle des ausgewählten Layers im Arbeits-Deck, und eine Meldung nennt Layer und Spalte. Hat der Layer keine freie Zelle, kommt der Clip nur in die Bibliothek, und die Meldung sagt das.

Der Schnappschuss hat die Größe der Komposition. Nimm ihn, um einen Moment eines Feedback-Effekts oder einer erzeugten Szene festzuhalten und später als Standbild zurückzuholen.

## Offline-Render {#record-offline}

Die Aufnahme hält die Show fest, während sie läuft. Ein Offline-Render macht ein Video der Show in ihrem eigenen Tempo, Bild für Bild, sodass dieselbe Show zweimal dieselben Bilder ergibt, und eine Warteschlange lässt mehrere Renderings nacheinander laufen. Er nutzt denselben Encoder wie die Aufnahme und ist aus, bis du ihn erlaubst.

Öffne Ausgabe, Offline-Render ... und setze den Haken bei Offline-Rendern erlauben. Wähle auf dem Reiter Neuer Job den Namen, das Format, die Größe, die Bildrate, die Qualität, den Start und die Länge in Sekunden und den Ton, dann Zur Warteschlange hinzufügen. Der Job behält eine Kopie der Show, wie sie jetzt ist, du kannst also weiterarbeiten. Die Warteschlange Job für Job abarbeiten startet den ersten Job; ein Job lässt sich auch einzeln aus der Warteschlange starten.

**Ton.** Demo-Signal ist das virtuelle Signal des Programms, das sich mit dem Beat bewegt. Stille gibt den audio-reaktiven Teilen nichts. WAV-Datei nimmt eine Datei, die die audio-reaktiven Teile antreibt und der Ton des Videos wird. Der Live-Audioeingang wird nie benutzt.

**Optionen.** Zeitleiste abspielen spielt deine Keyframes und Cues ab der Startzeit. Einlauf-Bilder laufen vor dem Start, damit Feedback und Partikel gefüllt sind, und werden nicht gespeichert. Transparenter Hintergrund behält die Transparenz von Ebenen im normalen Mischmodus und braucht ProRes 4444, HAP Alpha, FFV1 oder VP9. Auch rendern, wenn Dateien fehlen rendert fehlende Bilder, Videos und Modelle als nichts, sonst startet der Job nicht.

**Während ein Job läuft.** Ein kleines Fenster zeigt Fortschritt, Tempo, Restzeit und Speicher, mit Pause, Fortsetzen und Rendern abbrechen. Die Ausgabefenster zeigen den Render, und die Show ist gesperrt: MIDI, OSC und die Webseite warten, bis der Job fertig ist. Nutze es nicht während eines Auftritts.

**Die Warteschlange.** Bis zu 64 Jobs, einer nach dem anderen. Du kannst Jobs verschieben, entfernen, pausieren, abbrechen und erneut versuchen und die fertigen löschen. Jeder Job hat einen Bericht mit den Zählern und den Befunden. Die Warteschlange wird gespeichert, und ein Job, der beim Beenden des Programms lief, kommt als Unterbrochen zurück. Erneut versuchen startet ihn beim ersten Bild.

**Was gleich bleibt und was nicht.** Auf demselben Computer, derselben Grafikkarte und demselben Treiber ergibt dieselbe Show dieselben Bilder. Jedes Bild wartet, bis Text, Bilder, 3D-Szenen und Videobilder bereit sind. Clips von NDI, Kameras, Streams und Spout lassen sich nicht reproduzieren und werden als nichts gerendert, Plugin-Quellen, Personenerkennung und Optical Flow gehören nicht zum Versprechen, GPU-Partikel können auf einer anderen Karte anders runden, und ein Hardware-Encoder kann für dieselben Bilder andere Bytes schreiben. Der Bericht nennt, was für deine Show gilt. Die Transparenz erreicht die Mischmodi ab Subtract, Deck-Übergänge und die Master-Farbkorrektur nicht.

**Grenzen.** Ein Job stoppt mit einem Fehler, wenn das Programm mehr Speicher braucht als das Limit (anfangs 3.072 MB) oder wenn die Platte fast voll ist. Höchstens 3840 x 2160 Pixel, 6 Stunden und 1.500.000 Bilder pro Job.

> Tipp: Probiere zuerst einen kurzen Job von ein paar Sekunden. Das Fenster zeigt die geschätzte Dateigröße und warnt, wenn im Ordner vielleicht nicht genug Platz ist.

## Einen Clip rendern {#offline-clip}

Klick mit rechts auf eine Zelle mit einem Clip und wähl Diesen Clip als Videodatei rendern.... NyrexVJ stellt einen Auftrag in die Offline-Warteschlange, der nur diesen Clip mit den Effekten seines Layers auf einer sonst leeren Komposition rendert. Das Fenster Offline-Render öffnet sich auf dem Reiter Warteschlange, und der Auftrag läuft wie jeder andere.

- Die Länge ist die Länge des Clips geteilt durch sein Tempo. Ein Clip ohne feste Länge, etwa ein Shader oder ein Text, rendert 10 Sekunden.
- Format, Größe, Bildrate und Ordner kommen aus dem Fenster Offline-Render, so wie sie dort eingestellt sind.
- Nimm es, um einen erzeugten Clip in ein Video zu verwandeln, das auf einem Rechner ohne NyrexVJ läuft, oder um schwere Effekte in eine Datei zu backen.

## Was ein Rendern wiederholbar macht {#offline-same}

Ein Job ist so gebaut, dass dieselbe Show, dieselben Optionen und derselbe Computer, dieselbe Grafikkarte und derselbe Treiber dieselben Bilder ergeben.

- Das Rendern besitzt die Uhr. Bild n ist die Zeit Start + n / Bildrate, aus der Nummer berechnet und nie aufaddiert, ein langer Job driftet also nicht. Nichts, was gezeichnet wird, liest die Wanduhr.
- Jedes Bild wartet auf seine Bilder: Text, Bilder, 3D-Szenen, Generatoren und Videobilder. Das Warten ist auf 20 Sekunden pro Clip und 8 Sekunden pro Videobild begrenzt. Wartezeiten und Zeitüberschreitungen stehen im Bericht als Wartezeiten beim Laden und Zeitüberschreitungen beim Laden.
- Die Beat-Clock wird auf manuell mit dem Tempo der Show gesetzt und auf die Startzeit bewegt. Sie folgt während des Jobs weder MIDI-Clock noch Pro DJ Link noch dem Audio.
- Feedback, Shader und Partikel starten kalt. Die Einlauf-Bilder füllen sie auf definierte Weise.
- Eine WAV-Datei (PCM oder Float, 1 bis 16 Kanäle, 8 bis 384 kHz) wird zu Mono gemischt, in die genauen Samples jedes Bildes geschnitten und mit demselben Analysator wie der Live-Eingang analysiert. Eine Datei, die kürzer ist als der Job, endet in Stille.
- Die Show ist gesperrt. MIDI, OSC und die Web-Oberfläche warten. Netzwerk-Sync, die DJ-Show und Ereignis-Regeln, die auf Live-Eingänge hören, laufen nicht.
- Der Encoder verwirft nie ein Bild. In einem Job wartet das Rendern auf einen freien Platz, eine langsame Platte ändert also das Tempo und nicht die Bilder.

| Was | Was passiert |
| --- | --- |
| Clips von NDI, Kamera, Stream oder Spout | Übersprungen. Sie werden als nichts gerendert und als Übersprungene Live-Clips gezählt |
| Plugin-Quellen und Plugin-Modulation | Nicht von der Offline-Uhr angetrieben und nicht Teil des Versprechens |
| Personenerkennung | Für den Job ausgeschaltet |
| Optical-Flow-Interpolation | Für den Job ausgeschaltet |
| GPU-Partikel | Nur auf demselben Computer, derselben Grafikkarte und demselben Treiber gleich |
| Video mit variabler Bildrate oder beschädigtem Index | Ein Bild kann auf einem Nachbarn landen. Es wird als Nicht exakte Videobilder gezählt |
| Hardware-Encoder (NVENC, Quick Sync, AMF) | Die Bilder vor dem Encoder bleiben gleich, aber die Bytes der Datei können abweichen |
| Eine andere Grafikkarte oder ein anderer Treiber | Farben können anders runden |
| Timecode-Eingang | Der Job nutzt seine eigene Startzeit |

Das Versprechen sind die Bilder auf demselben Computer. Es sind nicht dieselben Bytes von jedem Encoder und nicht dieselben Bytes auf jeder Maschine.

## Transparenz im Render {#offline-alpha}

Mit Transparenter Hintergrund löscht die Engine mit Alpha 0, und der letzte Schritt schreibt Farbe und Alpha unverändert statt Alpha 1. Ebenen im normalen Mischmodus behalten ihr Alpha und ihre Deckkraft: Eine Ebene mit halber Deckkraft ergibt Alpha 128 mit derselben Farbe wie die volle Ebene. Diese schreiben weiterhin undurchsichtige Pixel, und der Bericht sagt es:

- Die Mischmodi ab Subtract.
- Deck-Übergänge.
- Die Farbkorrektur des Masters.
- Master- und Gruppen-Effekte, die Alpha nur so weit durchreichen wie jeder Effekt, und die Licht-Effekte eines Layers, die Licht in die leere Fläche werfen.

Live-Spout, NDI, die Ausgabefenster und die Live-Aufnahme bleiben unverändert. Eine transparente Szene sieht man dort über Schwarz.

## Die Warteschlange im Detail {#offline-queue}

- Die Zustände sind Wartet, Wird gerendert, Pausiert, Fertig, Fehlgeschlagen, Abgebrochen und Unterbrochen. Pause hält das Rendern an und lässt den Encoder offen. Rendern abbrechen stoppt es und löscht die Datei.
- Ein Job lässt sich nach oben und unten verschieben, entfernen (nicht, solange er läuft) und nach Fehlgeschlagen, Abgebrochen, Unterbrochen oder Fertig erneut versuchen. Fertige Jobs entfernen löscht die fertigen.
- Die Warteschlange Job für Job abarbeiten ist beim Programmstart aus. Ein Job läuft nur, wenn du ihn startest oder dies einschaltest.
- Die Warteschlange wird als `offline_queue.json` im Datenordner gespeichert, nach jeder Änderung und alle fünf Sekunden, solange ein Job läuft. Eine Datei, die nicht gelesen werden kann, bleibt als `offline_queue.json.damaged` erhalten.
- Nach einem Absturz oder Stromausfall kommt ein Job, der lief oder pausiert war, als Unterbrochen zurück, und die Warteschlange ist angehalten. Erneut versuchen startet ihn beim ersten Bild, weil sich ein halb geschriebenes Video nicht aus der Mitte fortsetzen lässt.
- Jeder Job hat einen Bericht: den Zustand, die Größe, die Bilder, die Renderzeit, die Datei, die Zähler (Wartezeiten beim Laden, Zeitüberschreitungen beim Laden, Übersprungene Live-Clips, Nicht exakte Videobilder), die Befunde der Prüfung vor dem Job und den Fehlertext.
- Einen Job zu starten wird abgelehnt, solange eine Live-Aufnahme läuft. Ein Job, der wegen einer vollen Platte, eines Schreibfehlers, der Speichergrenze oder einer fehlenden Datei scheitert, wird mit dem Fehlertext als Fehlgeschlagen markiert, die Teildatei wird entfernt, und der nächste Job läuft.

## Offline-Grenzen und Einstellungen {#offline-limits}

| Grenze | Wert |
| --- | --- |
| Speicher | Der Job bricht mit einem Fehler ab, wenn das ganze Programm mehr als die Grenze belegt: anfangs 3.072 MB, 512 bis 65.536 MB. Du stellst sie als Speichergrenze in MB ein. Sie wird alle 12 Bilder geprüft |
| Platte | Der Encoder stoppt den Job, wenn weniger als 256 MiB frei sind. Das Fenster warnt früher |
| Bilder | Höchstens 1.500.000 pro Job |
| Zeit | Der Start bis zu 24 Stunden, die Länge 0,05 Sekunden bis 6 Stunden |
| Größe | Höchstens 3840 x 2160 Pixel insgesamt, mindestens 16 |
| Show in einem Job | Höchstens 4 MiB |
| Warteschlange | Höchstens 64 Jobs, einer läuft zur Zeit |

Einlauf-Bilder können 0 bis 600 sein. Der Ordner ist `offline` im Datenordner, außer du tippst einen anderen. Eine Datei wird nach dem Job und seiner Nummer benannt, und eine vorhandene Datei wird nie überschrieben. Vier Werte stehen in `settings.json` und werden nur geschrieben, wenn sie von den Standardwerten abweichen.

| Schlüssel | Standard | Bedeutung |
| --- | --- | --- |
| `offlineEnabled` | `false` | Erlaubt Jobs |
| `offlineTickMs` | 24 | Arbeit pro Schritt in Millisekunden (4 bis 200), bevor das Fenster dran ist |
| `offlineMemoryMb` | 3072 | Die Speichergrenze in Megabyte (512 bis 65.536) |
| `offlineFolder` | leer | Der Ordner für die Dateien. Leer heißt `offline` im Datenordner |

## Was gemessen und nicht probiert wurde {#record-tried}

- Die Zahlen stammen vom Software-Renderer (Mesa llvmpipe) eines Linux-Containers mit zwei Kernen. Sie sagen nichts über eine Grafikkarte. Bei 1920 x 1080 mit einer Show, die dort mit etwa 6 Bildern pro Sekunde lief, waren die Prozessor-Formate ProRes 422 HQ und ProRes 4444 langsamer als die Show und verwarfen 13 und 34 von 90 Bildern. Die anderen Formate verwarfen keins. Die Show rendete weiter, dafür ist die Regel gedacht, zu verwerfen statt zu warten.
- In kurzen Testjobs von wenigen Bildern lief der Offline-Render auf dieser Maschine mit 9,3 Bildern pro Sekunde bei 1080p und 2,1 Bildern pro Sekunde bei 4K. Das sagt nichts über einen Show-Computer. `NyrexVJ --offline-selftest` wiederholt die Prüfung mit Software-OpenGL und endet mit 0 oder 1.
- Nie probiert: eine echte Grafikkarte mit ihren Treibern, NVENC, Quick Sync und AMF, eine Aufnahme oder ein Render unter Windows (die Aufnahme-Tests laufen dort im automatischen Build, aber niemand hat eine Aufnahme gestartet), ein Tongerät, das eine Stunde läuft, ein Laufwerk, das während einer Aufnahme entfernt wird, eine Aufnahme neben VRChat, 4K auf echter Hardware und die Dateien in anderen Playern und Schnittprogrammen. Sie wurden nur mit FFmpeg dekodiert.
- Für den Offline-Render ebenfalls nie probiert: NDI-, Kamera-, Stream- und Spout-Clips mit einer echten Quelle, Plugin-Quellen, ein Job über mehrere Stunden, eine volle Platte während eines Jobs (nur die Live-Prüfung des Encoders wurde getestet) und ein Stromausfall während eines Jobs.

# Steuerung: MIDI, OSC und die Webseite {#control}

## Wo es liegt {#control-where}

Alles steht unter Einstellungen, Steuerung. Die Zuordnungen und Adressen beziehen sich auf das Arbeits-Deck, also das, das du im Clip-Raster siehst.

![Die Seite Steuerung in den Einstellungen](settings-control.webp)

Die Seite hat diese Teile von oben nach unten: Netzwerkzugriff, OSC, Web-Oberfläche, OSC-Ausgabe, MIDI, Controller-Profile, Zuordnungen und DMX-Eingang. Eine MIDI-Taste, eine OSC-Adresse und ein DMX-Kanal führen alle zur selben Liste von Steuerungen. Ein Fader an deinem Controller, eine Nachricht aus einem Skript und ein Klick in der Webseite tun dasselbe, und was zuletzt bewegt wurde, gilt.

## Steuer-IDs und Arten {#control-targets}

Alles, was NyrexVJ von außen steuerbar macht, hat eine ID, zum Beispiel `master/level` oder `layer/2/fx/1/param/3`. MIDI-Zuordnungen, OSC-Adressen (`/nyrex/` gefolgt von der ID), DMX-Zuordnungen, die REST-API und der WebSocket-Stream benutzen alle diese IDs. Die Auswahl unter Zuordnung hinzufügen und die OSC-Adressliste haben ein Feld Suchen, das eine Steuerung über ihren Namen oder ihre ID findet. Layer gehen von 1 bis 4, Spalten von 1 bis 8, Decks von 1 bis 16, Effekt-Slots von 1 bis 4 und Parameter von 1 bis 4.

Eine Steuerung hat eine von drei Arten. Eine Wert-Steuerung folgt einer Zahl von 0 bis 1. Eine An-/Aus-Steuerung ist ab 0,5 an. Ein Auslöser feuert, wenn sein Wert 0,5 oder mehr erreicht.

| ID | Art | Was sie steuert |
| --- | --- | --- |
| `master/level`, `master/mix`, `master/bpm` | Wert | Master-Pegel, der Master-Fader für Bild und Ton zusammen, Tempo (0 bis 1 entspricht 40 bis 240 BPM) |
| `master/hue`, `master/saturation`, `master/brightness`, `master/contrast` | Wert | Die Farbe des Masters |
| `master/blackout`, `master/feedback-freeze` | an / aus | Blackout, das Feedback einfrieren |
| `master/tap`, `master/resync`, `master/stop`, `master/feedback-reset` | Auslöser | Tap-Tempo, den Beat neu starten, alle Clips stoppen, das Feedback zurücksetzen |
| `macro/1` bis `macro/8` | Wert | Die acht Makro-Regler |
| `deck/1` bis `deck/16`, `deck/next`, `deck/previous`, `column/1` bis `column/8` | Auslöser | Das Deck wechseln, eine Spalte starten |
| `layer/L/opacity`, `speed`, `scale`, `hue`, `saturation`, `brightness`, `contrast`, `mix`, `transition-time` | Wert | Einstellungen eines Layers |
| `layer/L/camera-orbit`, `camera-tilt`, `camera-fov`, `world-x`, `world-y`, `world-z`, `world-yaw` | Wert | Kamera und Weltposition eines 3D-Clips |
| `layer/L/bypass`, `solo`, `bus-a`, `bus-b`, `autopilot-next`, `autopilot-previous`, `autopilot-random` | an / aus | Schalter eines Layers, die beiden Seiten des Crossfaders und der Auto Pilot |
| `layer/L/clear`, `clip/C`, `previous`, `next` | Auslöser | Den Layer stoppen, den Clip der Spalte C starten, zum vorherigen oder nächsten Clip gehen |
| `layer/L/fx/S/enable`, `master/fx/S/enable` | an / aus | Effekt-Slot S ein- oder ausschalten |
| `layer/L/fx/S/opacity`, `layer/L/fx/S/param/P` und dasselbe unter `master/fx/S/` | Wert | Deckkraft und Parameter P des Effekts in Slot S |
| `mixer/crossfader`, `mixer/to-a`, `mixer/to-b` | Wert, Auslöser | Der Crossfader und das Verschieben auf Seite A oder Seite B |
| `sound/layer/L/`, `sound/group/G/` und `sound/master/` mit `level`, `mute`, `solo` | Wert, an / aus | Die Clip-Ton-Kanäle. Der Master hat kein `solo`. Die Audio-Effekte einer Gruppe und des Masters haben Steuerungen unter `fx/` |

## MIDI {#midi}

MIDI funktioniert unter Windows und unter Linux. Unter Linux muss der Controller als ALSA-Sequencer-Port auftauchen, `aconnect -l` listet sie auf. Wähl deinen Controller unter Gerät, drück Zuordnung hinzufügen, such aus, was er steuern soll, und dreh dann an einem Regler oder drück eine Taste am Controller. Die beiden sind ab diesem Moment verbunden.

Regler und Fader (CC) setzen Werte. Tasten (Noten) lösen Trigger aus oder schalten etwas ein, solange sie gehalten werden. Hak Invertieren an, um einen Fader umzudrehen, drück Lernen, um einer Zeile einen neuen Regler zu geben, und Entfernen, um sie zu löschen. Die Zuordnungen werden in `controls.json` im Datenordner gespeichert. Ein Controller, den ein anderes Programm exklusiv geöffnet hat, lässt sich nicht von zwei Programmen gleichzeitig nutzen.

Zuordnung hinzufügen öffnet eine Liste aller Steuerungen mit ihrer Art. Wähl eine aus, dann wartet die Seite auf eine Nachricht: „Bewege einen Regler oder drücke eine Taste für“ und der Name der Steuerung, mit einer Schaltfläche Abbrechen. Ein Regler wird sofort übernommen. Eine Taste wird übernommen, wenn du sie drückst, nicht wenn du sie loslässt. NyrexVJ speichert den Typ (CC oder Note), die Nummer und den MIDI-Kanal, die es gehört hat, und die Zeile zeigt sie, zum Beispiel `CC 7  ch 1`. `any` heißt jeder Kanal. Ein Regler bewegt seine Steuerung über ihren ganzen Bereich, und Invertieren dreht ihn um. Eine Taste gibt 1, solange sie unten ist, und 0, wenn sie oben ist. Ein Regler oder eine Taste kann mehrere Steuerungen bewegen, wenn du ihn mehrfach zuordnest.

MIDI-Clock-Nachrichten sind keine Zuordnungen. Sie gehen an die Beat-Clock, siehe [MIDI-Clock](#sync/midi-clock).

> Tipp: Leg den Blackout-Schalter zuerst auf ein großes Pad. Er ist der Regler, den du am meisten willst, wenn etwas schiefgeht.

## Rückmeldung an den Controller {#midi-feedback}

Viele Controller haben leuchtende Pads oder Motor-Fader, die zeigen können, was NyrexVJ gerade tut. Hak unter dem MIDI-Gerät Rückmeldung an den Controller senden an und wähl das Rückmelde-Gerät, das oft denselben Namen wie der Eingang hat, aber für sich aufgelistet ist. Geräte aktualisieren sucht neu, nachdem du eins angesteckt hast.

NyrexVJ antwortet dann auf jede Zuordnung mit derselben Note oder demselben Control Change, auf die es hört. Ein Pad leuchtet (Wert 127), solange sein Clip auf seinem Layer spielt, solange seine Spalte einen spielenden Clip hat, solange sein Deck das Arbeits-Deck ist oder solange sein Schalter (Blackout, Bypass, Solo, Effekt an oder aus) eingeschaltet ist, und ist sonst dunkel (0). Ein Fader oder Regler, der auf einen Wert gelegt ist, folgt diesem Wert innerhalb seines unteren und oberen Bereichs. Es werden nur Änderungen gesendet, nie derselbe Wert zweimal, und höchstens 64 Nachrichten pro Bild.

Während du selbst an einem Regler drehst, sendet NyrexVJ keine Fader-Werte, bis eine Drittelsekunde nach der letzten Bewegung vergangen ist, damit der Controller nicht gegen deine Hand arbeitet. Pads werden nicht zurückgehalten. Antwortet das Gerät nicht mehr, zeigt die Seite die Meldung, die Rückmeldung hört auf und das Programm läuft weiter. Die Rückmeldung funktioniert unter Windows. Unter Linux gibt es das Rückmelde-Gerät in dieser Version noch nicht, und die Seite sagt das.

> Warnung: Nicht jeder Controller leuchtet gleich. Manche wollen für eine Farbe einen anderen Notenwert oder eine besondere Startnachricht. NyrexVJ sendet einfache Noten- und Control-Change-Nachrichten mit den Werten 0 und 127, und mit echten Pads wurde noch nichts probiert.

## Controller-Profile {#midi-profiles}

Ein Profil speichert alle deine Zuordnungen unter einem Namen. Tipp neben Profilname einen Namen und drück Profil speichern. Die Liste zeigt deine Profile, und Laden ersetzt die aktuellen Zuordnungen durch das gewählte Profil. Nimm ein Profil für jeden Controller oder jede Art von Show und wechsle, bevor du anfängst.

Profile sind einfache Dateien im Ordner `midi_profiles` im Datenordner, du kannst eins also auf einen anderen Computer kopieren oder einem Freund schicken. Eine Datei, die zu groß ist, beschädigt ist, kein Profil ist oder von einer neueren Version stammt, wird mit einer Meldung abgelehnt, und deine aktuellen Zuordnungen bleiben, wie sie waren. Namen dürfen Buchstaben, Zahlen, Leerzeichen, Punkte, Bindestriche und Unterstriche enthalten.

Ein Name hat höchstens 48 Zeichen, andere Zeichen werden weggelassen. Ein Name darf nicht mit einem Leerzeichen oder Punkt beginnen oder enden, und die Namen, die Windows für Geräte reserviert (CON, PRN, AUX, NUL, COM1 bis COM9 und LPT1 bis LPT9), werden abgelehnt. Eine Profildatei darf höchstens 256 KiB groß sein und bis zu 1.024 Zuordnungen enthalten. Die Schaltfläche, die ein Profil lädt, trägt in der deutschen Oberfläche zurzeit die Beschriftung Last statt Laden.

## OSC-Eingang {#osc}

Hak OSC-Nachrichten empfangen an. OSC ist standardmäßig aus und hört auf Port 9010, weil VRChat 9000 nutzt und die beiden sich nicht in die Quere kommen sollen. Nur dieser Computer darf senden, außer du hakst Nachrichten von anderen Computern annehmen an, dann kann jeder in deinem Netzwerk NyrexVJ steuern.

Schick eine Zahl an eine Adresse. Fließkommazahlen, ganze Zahlen und wahr oder falsch werden akzeptiert und als 0 bis 1 gelesen. Eine Nachricht ohne Wert löst einen Trigger aus oder kippt einen Schalter. Die Einstellungsseite listet jede Adresse, und ein Klick darauf kopiert sie.

| Adresse | Bedeutung |
| --- | --- |
| `/nyrex/master/level` | Master-Pegel, 0 bis 1 |
| `/nyrex/master/blackout` | Blackout, an ab 0,5 |
| `/nyrex/master/bpm` | Tempo, 0 bis 1 entspricht 40 bis 240 BPM |
| `/nyrex/master/tap` | Tap-Tempo |
| `/nyrex/master/resync` | Den Beat neu starten |
| `/nyrex/deck/1` bis `/nyrex/deck/16` | Zu diesem Deck wechseln |
| `/nyrex/deck/next` | Nächstes benutztes Deck |
| `/nyrex/column/1` bis `/nyrex/column/8` | Eine Spalte starten |
| `/nyrex/layer/L/clip/C` | Den Clip von Layer L in Spalte C starten |
| `/nyrex/layer/L/opacity` | Deckkraft eines Layers |
| `/nyrex/layer/L/bypass` | Einen Layer auf Bypass schalten |
| `/nyrex/layer/L/clear` | Den Layer stoppen |
| `/nyrex/layer/L/fx/S/enable` | Effekt-Slot S ein- oder ausschalten |
| `/nyrex/layer/L/fx/S/opacity` | Deckkraft des Effekts in Slot S |
| `/nyrex/layer/L/fx/S/param/P` | Parameter P des Effekts in Slot S |
| `/nyrex/macro/1` bis `/nyrex/macro/8` | Die acht Makro-Regler |

Layer gehen von 1 bis 4, Effekt-Slots von 1 bis 4 und Parameter von 1 bis 4. Der Master hat dieselben Effekt-Adressen unter `/nyrex/master/fx/S/`. Es gibt weitere Adressen für Farbe, Geschwindigkeit, Skalierung und Solo, die Einstellungsseite hat die vollständige Liste. Jede Adresse ist `/nyrex/` gefolgt von einer Steuer-ID, die Tabelle unter [Steuer-IDs und Arten](#control/control-targets) deckt also alle ab.

Eine Adresse, die nicht mit `/nyrex/` beginnt oder zu keiner Steuerung passt, wird ignoriert. Bei einer Wert-Steuerung wird die erste Zahl der Nachricht benutzt und auf 0 bis 1 gekürzt. Ein Text-Argument wird übersprungen. Eine An-/Aus-Steuerung ist ab 0,5 an, und ohne Wert kippt sie. Ein Auslöser feuert bei jeder Nachricht mit einem Wert von 0,5 oder mehr, und ohne Wert feuert er einmal. Nachrichten können einzeln oder als Bundle kommen. Unter OSC zeigt die Seite Lauscht auf Port und die Letzte Nachricht mit einem laufenden Zähler in Klammern oder Noch nichts empfangen, damit du siehst, was deine Software wirklich sendet. Lässt sich der Port nicht öffnen, zum Beispiel weil ihn ein anderes Programm benutzt, zeigt die Seite den Grund.

## OSC-Ausgang {#osc-out}

Hak unter OSC-Ausgabe OSC-Daten senden an. NyrexVJ sendet dann an `127.0.0.1` auf Port 9011, 60 Mal pro Sekunde. Adresse, Port und Rate lassen sich ändern, nur IPv4-Adressen und `localhost` werden akzeptiert. Alle Nachrichten beginnen mit `/nyrex/out/`. Du bekommst die Audio-Pegel, das Spektrum in 32 Bändern, die Clock mit Tempo und Beat-Position, Beat- und Onset-Ereignisse und bis zu 16 eigene Werte, die jeweils einem Regler folgen, zum Beispiel der Deckkraft eines Layers. Programme wie Unreal Engine, TouchDesigner oder Max können damit auf die Show reagieren. Die vollständige Tabelle steht in docs/UNREAL.md des Projekts.

Updates pro Sekunde stellt die Rate ein, von 10 bis 120. NyrexVJ sendet nie mehr als ein Update pro gezeichnetem Bild, ein langsames Bild heißt also weniger Updates. Spektrumbänder senden schaltet das Spektrum aus. Für eigene Werte drück unter Zu sendende Parameter auf Parameter hinzufügen, wähl die Steuerung, der er folgt, und gib ihm einen Namen aus Buchstaben, Ziffern, `_` und `-` mit bis zu 32 Zeichen. Er wird als `/nyrex/out/param/<name>` mit einem Wert von 0 bis 1 gesendet. Auslöser lassen sich nicht benutzen.

| Adresse | Wann | Was sie trägt |
| --- | --- | --- |
| `/nyrex/out/hello` | Dreimal nach dem Start, danach alle 2 Sekunden | Der Programmname, die Schema-Nummer (1), die Programmversion und der OSC-Eingangsport (0, wenn der Eingang aus ist) |
| `/nyrex/out/bye` | Einmal, wenn das Senden endet | Die Schema-Nummer |
| `/nyrex/out/audio` | Bei jedem Update | Bass, Mitten, Höhen, Pegel und Kick, je 0 bis 1 |
| `/nyrex/out/spectrum` | Bei jedem Update, abschaltbar | 32 Bänder von tief nach hoch, je 0 bis 1 |
| `/nyrex/out/clock` | Bei jedem Update | Tempo, ganze Beat-Nummer und die Position im Beat (0 bis 1) |
| `/nyrex/out/beat` | Einmal pro Beat | Die Beat-Nummer und der Beat in einem Takt zu vier (0 bis 3) |
| `/nyrex/out/onset` | Einmal pro erkanntem Beat des Audios | Eine laufende Zahl der erkannten Beats |
| `/nyrex/out/param/<name>` | Bei jedem Update | Einer deiner eigenen Werte, 0 bis 1 |
| `/nyrex/out/pong` | Als Antwort auf einen Ping | Die Nummer des Pings, unverändert |

OSC über UDP hat keine Verbindung. Betrachte fünf Sekunden ohne `/nyrex/out/hello` als verlorene Verbindung. Hört niemand zu, passiert nichts, und NyrexVJ zeigt keinen Fehler. Ist die Adresse ungültig oder lässt sich der Port nicht öffnen, zeigt die Seite den Grund, und es wird nichts gesendet.

Um die Verbindung zu prüfen, kann ein Programm `/nyrex/ping` mit einer ganzen Zahl an den OSC-Eingang schicken (OSC-Nachrichten empfangen anhaken, Port 9010). NyrexVJ antwortet im nächsten Bild auf dem OSC-Ausgang mit `/nyrex/out/pong` und derselben Zahl. Die Zeit dazwischen ist die Umlaufzeit. Sie enthält das Netzwerk und bis zu ein Bild von NyrexVJ, ist also nicht die Verzögerung von der Musik bis zum Bild. Die Antwort geht an die Adresse aus den Einstellungen des OSC-Ausgangs, nicht an den Absender des Pings.

> Warnung: Die Daten werden an die Adresse gesendet, die du eingibst. Nutze nur Adressen in einem Netzwerk, dem du vertraust.

## DMX-Eingang {#dmx-in}

Mit dem DMX-Eingang kannst du NyrexVJ von einem Lichtpult, einem DMX-Fadermodul oder einem Programm wie QLC+ steuern, so wie von einem MIDI-Controller. Er empfängt Art-Net und macht aus DMX-Kanälen Steuerungen. Er ist vom Art-Net-Ausgang unter Einstellungen, Bühne getrennt: Er hat einen eigenen Port und eine eigene Liste und sendet nichts zurück. Er ist aus, bis du DMX über Art-Net empfangen anhakst.

Der Port ist am Anfang 6454, und nur dieser Computer kommt dran. Pakete von anderen Computern annehmen lässt das Netzwerk hinein, und jeder in diesem Netzwerk kann dann NyrexVJ steuern, mach das also nur in einem Netzwerk, dem du vertraust. Die Statuszeile zeigt den Port, wie viele Pakete angekommen sind, wie viele andere Pakete ignoriert wurden und wie viele Steuerungen sich geändert haben.

**Zuordnungen.** Klick auf DMX-Zuordnung hinzufügen, wähl, was gesteuert werden soll, und beweg dann einen Fader an deinem Pult. NyrexVJ nimmt den ersten Kanal, der sich bewegt, und trägt Universum und Kanal ein. Mit Per Nummer hinzufügen tippst du sie ein. Eine Zuordnung hat ein Universum (die Art-Net-Nummer von 0 bis 32767), einen Kanal (1 bis 512), die Steuerung, Invertieren (der Fader wirkt andersherum) und einen optionalen 16-Bit-Modus, der den Kanal und den nächsten zusammen benutzt. Die Steuerung folgt dem Fader dann über ihren ganzen Bereich. Du kannst bis zu 256 Zuordnungen haben.

**Was mit den Steuerungen passiert.** Das erste Paket sagt NyrexVJ nur, wo die Fader stehen, deshalb springt das Bild nicht, wenn du das Programm oder das Pult startest. Eine Steuerung ändert sich, wenn sich ihr Kanal ändert. Eine Steuerung kann auch von MIDI, OSC und der Maus bewegt werden, und was zuletzt bewegt wurde, gilt.

**Was nicht erlaubt ist.** Zwei Zuordnungen dürfen sich nicht überschneiden, und eine 16-Bit-Zuordnung braucht zwei Kanäle, kann sich also auch mit keiner anderen überschneiden. Eine, die sich überschneidet, oder derselbe Kanal noch einmal für dieselbe Steuerung, wird mit der Begründung abgelehnt. Derselbe Kanal für zwei verschiedene Steuerungen ist erlaubt und erscheint als Warnung in der Liste unter den Zuordnungen, ebenso wie eine Steuerung, die von zwei Kanälen oder zusätzlich von einer MIDI-Zuordnung bewegt wird. Wenn ein Art-Net-Ausgang von NyrexVJ selbst an diesen Computer auf den Port des Eingangs sendet, würde sich NyrexVJ selbst steuern. Dann bleibt der Eingang geschlossen, und das Fenster nennt den Ausgang. Ändere die Adresse oder den Port des Ausgangs oder des Eingangs.

**Speichern.** Die Zuordnungen stehen in `dmxinput.json` im Datenordner. Eine Datei, die nicht gelesen werden kann, bleibt als `dmxinput.json.damaged` erhalten, und die Liste beginnt leer. Zuordnungen, die nicht gültig sind, werden übersprungen, und das Fenster sagt, wie viele.

> Warnung: Der DMX-Eingang wurde mit Art-Net-Paketen getestet, die ein Programm auf demselben Rechner schickte. Mit einem echten Lichtpult, einem echten Art-Net-Node oder QLC+ wurde er nicht probiert.

## Die Web-Oberfläche {#web}

Hak unter Einstellungen, Steuerung, Web-Oberfläche die Option Web-Oberfläche einschalten an und klick Web-Oberfläche öffnen. NyrexVJ startet einen kleinen Webserver auf `127.0.0.1` Port 9020 und öffnet eine Seite in deinem Browser. Die Seite zeigt den Status und steuert den Master-Pegel, Blackout, Tap-Tempo, die 16 Decks, die Spalten-Trigger, das Clip-Raster aller vier Layer mit Deckkraft, Bypass, Solo und Leeren, die Werks-Looks und deine eigenen Looks sowie die Ausgänge.

Sie ist aus, bis du sie einschaltest, und nur dieser Computer kommt heran. Hakst du Andere Geräte im Netzwerk erlauben an, kann jedes Gerät, das das Token kennt, NyrexVJ steuern, über eine Verbindung, die nicht verschlüsselt ist, tu das also nur in einem Netzwerk, dem du vertraust. So nutzt du ein Handy als Fernbedienung.

Jede Anfrage braucht das Token. Es steht auf der Einstellungsseite und liegt in einer eigenen Datei. Token kopieren kopiert es, und Neues Token ersetzt es und meldet jede offene Seite ab. Zeig das Token nicht in einem Stream. Derselbe Server bietet eine dokumentierte REST-API unter `/api/v1/` für Skripte, beschrieben in docs/API.md des Projekts.

**Welche Teile für andere Computer offen sind.** Oben unter Einstellungen, Steuerung listet der Abschnitt Netzwerkzugriff jeden Teil von NyrexVJ auf, der gerade Verbindungen von anderen Computern annimmt: die Web-Oberfläche mit ihrem Stream, die Zusammenarbeit, den Netzwerk-Sync, den OSC-Eingang und den DMX-Eingang, jeweils mit Port und dem, was ihn schützt. NyrexVJ hat kein eigenes TLS, also ist nichts davon verschlüsselt; nimm ein Netzwerk, dem du vertraust, ein VPN, einen SSH-Tunnel oder einen TLS-Proxy davor (docs/API.md und docs/COLLAB.md beschreiben sie und sagen, was ausprobiert wurde und was nicht).

**Eine eigene Webseite.** Standardmäßig kann nur die Seite, die NyrexVJ selbst ausliefert, die Web-Oberfläche aus einem Browser benutzen. Wenn du eine Steuerseite auf einer anderen Adresse betreibst, trag ihre Adresse (Schema, Host und, falls vorhanden, Port, ohne Pfad) unter Erlaubte Web-Origins unterhalb der Web-Oberfläche ein; mehrere trennst du mit Leerzeichen. Das Token wird weiterhin gebraucht, und eine Seite, die du einträgst, kann alles, was das Token kann; trag also nur Seiten ein, die du selbst kontrollierst.

**WebSocket-Stream.** Apps und Tools, die die Show live verfolgen wollen, können eine einzige Verbindung offen halten, statt immer wieder zu fragen. Hak unter der Web-Oberfläche WebSocket-Stream einschalten an. Die Adresse ist `ws://127.0.0.1:9020/api/v1/ws` (mit deinem Port). Ein Client meldet sich mit demselben Token an, entweder beim Verbindungsaufbau oder in seiner ersten Nachricht, und folgt dann Themen: dem Status, den Layern, den Decks, den Ausgängen und den Reglerwerten, allen oder nur denen, deren Id mit einem Präfix wie `layer/1/` beginnt. Er bekommt einmal den ganzen Inhalt und danach nur noch, was sich geändert hat, höchstens 10-mal pro Sekunde, wenn er nicht mehr verlangt (bis zu 30). Der Stream kann nur lesen, bis du Änderungen über den WebSocket erlauben anhakst; dann kann ein Client auch Regler setzen, mit denselben Ids wie bei MIDI und OSC. Beide Optionen sind in einer neuen Installation aus. Ein Client, der nicht schnell genug liest, wird getrennt, und nichts, was ein Client tut, kann das Bild aufhalten. Wie der Rest der Oberfläche ist der Stream nicht verschlüsselt. Die Nachrichten, Grenzen und Fehlercodes stehen in docs/API.md des Projekts.

## REST-API {#web-api}

Der Server der Web-Oberfläche antwortet auch Skripten unter `/api/v1/`. Jede Anfrage braucht den Header `Authorization: Bearer <token>`, und eine Anfrage mit Inhalt braucht `Content-Type: application/json`. Die Antworten sind JSON, und ein Fehler sieht so aus: `{"error":{"code":"cell_empty","message":"This cell has no clip"}}`. Das Token steht in der Datei `api_token` im Datenordner.

| Anfrage | Was sie tut |
| --- | --- |
| `GET /api/v1/status` | Programm- und API-Version, Komposition, Tempo, aktives Deck, Blackout, Master-Pegel, Bildrate und Ausgabegröße |
| `GET /api/v1/controls` | Jede Steuer-ID mit Art und Wert, oder nur die, die mit einem Präfix beginnen, wie in `?prefix=layer/1` |
| `GET /api/v1/controls/{id}` | Eine Steuerung, zum Beispiel `master/level` |
| `PUT` oder `POST /api/v1/controls/{id}` | Eine Steuerung setzen mit `{"value": 0.5}` oder `{"value": true}`. Ein Auslöser braucht keinen Inhalt |
| `GET /api/v1/layers` | Die Layer der Show (anfangs 4, bis zu 8) mit Einstellungen, Clips und Effekt-Slots. Ein Layer ist `/api/v1/layers/{n}` |
| `POST /api/v1/layers/{n}/clips/{c}/trigger` | Den Clip in dieser Zelle starten |
| `POST /api/v1/layers/{n}/clear` | Den Layer stoppen |
| `PUT /api/v1/layers/{n}/clips/{c}`, `DELETE` | Einen Clip mit `{"clip": Nummer}` oder `{"name": "..."}` in die Zelle legen oder die Zelle leeren |
| `PUT /api/v1/layers/{n}/effects/{s}`, `DELETE` | Einen Effekt mit `{"effect": "Name"}` in Slot s legen oder den Slot leeren |
| `PUT /api/v1/layers/{n}/blend` | Den Mischmodus mit `{"blend": "Screen"}` setzen |
| `POST /api/v1/columns/{c}/trigger` | Eine Spalte starten |
| `GET /api/v1/decks` | Die 16 Decks mit Name und der Angabe, ob sie benutzt und aktiv sind |
| `POST /api/v1/decks/{n}/activate` | Zu diesem Deck wechseln. `POST /api/v1/decks/next` und `previous` gehen durch die benutzten Decks |
| `GET /api/v1/clips`, `/effects`, `/presets`, `/outputs` | Die Clip-Bibliothek, die Effekt-Bibliothek, die Preset-Namen und die vier Ausgänge |
| `POST /api/v1/presets/load` | Ein Preset laden mit `{"source":"factory","name":"..."}` oder mit `"user"` als Quelle |

```
TOKEN=$(cat ~/.config/NyrexVJ/api_token)
curl -H "Authorization: Bearer $TOKEN" http://127.0.0.1:9020/api/v1/status
curl -X PUT -H "Authorization: Bearer $TOKEN" -H "Content-Type: application/json" \
     -d '{"value":0.4}' http://127.0.0.1:9020/api/v1/controls/master/level
```

Der Pfad in der ersten Zeile ist der Datenordner unter Linux. Ein Schreibzugriff läuft durch dasselbe Steuersystem wie eine OSC-Nachricht, es gibt also keinen zweiten Satz von Regeln. Die API kann keine Presets speichern oder löschen, die Struktur einer Komposition nicht ändern, nicht aufnehmen, keine Dateien hochladen und keine mehreren Benutzer verwalten. Die häufigen Statuscodes sind 200 für erledigt, 400 für eine Anfrage, die sich nicht lesen lässt, oder einen Wert außerhalb des Bereichs, 401 für ein fehlendes oder falsches Token, 403 für einen Host oder Origin, der nicht erlaubt ist, 404 für etwas Unbekanntes, 409 für eine leere Zelle oder ein leeres Deck, 429 für zu viele Anfragen und 503, wenn das Programm nicht innerhalb einer Sekunde antwortete.

## KI-Assistenten über MCP {#mcp}

Derselbe Server beantwortet unter `POST /api/v1/mcp` das Model Context Protocol (MCP). Ein KI-Assistent, der MCP spricht, kann dann den Zustand von NyrexVJ lesen und Clips starten, Steuerungen setzen und Decks wechseln, nach denselben Regeln wie die REST-API. Die Anfrage braucht denselben Token wie jede andere API-Anfrage.

| Werkzeug | Was es tut |
| --- | --- |
| `get_status` | Tempo, aktives Deck, welcher Clip auf jedem Layer spielt und die Ausgabe |
| `list_clips`, `list_effects`, `list_presets` | Die Clip-Bibliothek, die Effekt-Bibliothek und die Preset-Namen |
| `list_controls`, `get_control`, `set_control` | Jede Steuerung mit ihrer Id und ihrem Bereich, eine Steuerung oder ein neuer Wert für eine Steuerung |
| `trigger_clip`, `clear_layer`, `trigger_column` | Einen Clip in einer Zelle starten, einen Layer stoppen, eine Spalte auslösen. Layer und Spalten zählen ab 1 |
| `activate_deck` | Zu einem Deck wechseln |
| `load_preset` | Ein Werks- oder eigenes Preset laden |
| `set_cell`, `clear_cell` | Einen Clip aus der Bibliothek in eine Zelle legen, über seine Nummer aus `list_clips` oder seinen Namen, oder eine Zelle leeren |
| `set_effect`, `clear_effect` | Einen Effekt mit seinen Standardwerten in einen der vier Slots eines Layers legen oder den Slot leeren |
| `set_blend_mode` | Den Mischmodus eines Layers über seinen Namen setzen |

Der Endpunkt spricht JSON-RPC 2.0 mit den Methoden `initialize`, `ping`, `tools/list` und `tools/call` und beantwortet jede Anfrage mit einfachem JSON. Er sendet keinen Strom von Server-Ereignissen, ein Assistent, der sich nur mit Server-Sent Events verbindet, kann ihn also nicht nutzen. Trag im Assistenten die Adresse der Weboberfläche mit `/api/v1/mcp` am Ende ein und den Header `Authorization: Bearer` mit dem Token.

```
curl -X POST -H "Authorization: Bearer $TOKEN" -H "Content-Type: application/json" \
     -d '{"jsonrpc":"2.0","id":1,"method":"tools/list"}' http://127.0.0.1:9020/api/v1/mcp
```

> Warnung: Ein Assistent mit dem Token kann während einer Show Clips starten und stoppen. Gib ihm den Token nur, wenn du das willst, und lass die Weboberfläche auf dem eigenen Rechner oder hinter dem TLS-Proxy, der weiter unten beschrieben ist.

> Hinweis: Der Endpunkt ist durch automatische Tests jeder Methode und jedes Werkzeugs abgedeckt. Mit einem echten KI-Assistenten wurde er vor dieser Version nicht ausprobiert.

## Der WebSocket-Stream im Detail {#web-stream}

Der Stream läuft auf demselben Server, mit demselben Token, denselben Steuer-IDs und demselben Weg zum Haupt-Thread wie die REST-API. Er ist standardmäßig aus und nur lesend, bis du Änderungen erlaubst. Ein Client darf das Subprotokoll `nyrexvj.v1` anbieten.

- **Anmelden.** Schick `Authorization: Bearer <token>` mit dem Verbindungsaufbau. Eine Browserseite kann bei einem WebSocket keinen Header setzen, sie darf den Stream also ohne öffnen und `{"type":"auth","token":"..."}` als erste Nachricht innerhalb von 5 Sekunden senden. Das Token wird nie aus der Adresse gelesen. Ein falsches Token wird beim Verbindungsaufbau mit 401 abgelehnt. In der ersten Nachricht schließt es den Stream mit 1008. In beiden Fällen zählt es für die Sperre.
- **Hello.** Nach dem Anmelden sendet der Server `hello` mit der Version des Nachrichtenformats, den Rechten (`read`, und `write`, wenn du Änderungen erlaubt hast) und den Grenzen der Verbindung.
- **Rechte.** Ohne Änderungen über den WebSocket erlauben wird eine `control`-Nachricht mit `forbidden` abgelehnt. Der Stream bleibt offen.

| Der Client sendet | Was es tut |
| --- | --- |
| `{"type":"subscribe","topics":["status","controls:layer/1/"],"rate":10}` | Themen verfolgen. Die Antwort ist `ack` und dann der ganze Inhalt jedes Themas. `rate` ist optional, 1 bis 30 Updates pro Sekunde, Standard 10 |
| `{"type":"unsubscribe","topics":["status"]}` | Themen nicht mehr verfolgen |
| `{"type":"control","control":"layer/1/opacity","value":0.5}` | Eine Steuerung setzen. Ein Auslöser braucht keinen `value`. Braucht das Recht zu ändern |
| `{"type":"resync"}` | Den ganzen Inhalt jedes verfolgten Themas noch einmal senden |
| `{"type":"ping"}` | Wird mit `pong` beantwortet |

| Thema | Inhalt |
| --- | --- |
| `status` | Version, Komposition, Tempo, Schläge pro Takt, aktives Deck, Blackout, Master-Pegel, Bildrate, Ausgabegröße, Audio aktiv |
| `layers` | Die Layer der Show, wie in der REST-API |
| `decks` | Die 16 Decks mit Name, benutzt und aktiv |
| `outputs` | Die vier Ausgänge |
| `controls` | Jede Steuer-ID mit ihrem Wert von 0 bis 1 |
| `controls:<prefix>` | Dasselbe für die IDs, die mit dem Präfix beginnen, zum Beispiel `controls:layer/1/` oder `controls:master/` |

Ein Client bekommt den ganzen Inhalt eines Themas einmal als `state` und danach nur noch, was sich geändert hat, als `delta`. Der Server hält keine Warteschlange alter Änderungen. Er vergleicht, was er diesem Client zuletzt gesendet hat, mit dem aktuellen Stand, höchstens `rate`-mal pro Sekunde, und sendet den Unterschied; ein langsamer Leser bekommt also weniger und größere Nachrichten, nie alte. Jede Nachricht eines Themas trägt eine `seq`-Nummer, die um eins hochzählt. Ein Client, der eine Lücke findet, ein Delta für etwas, das er nicht kennt, oder eine Nachricht, die er nicht anwenden kann, sendet `resync`. Steuerwerte werden auf vier Dezimalstellen gerundet.

Nach einer verlorenen Verbindung meldet sich ein Client neu an, abonniert neu und ersetzt seine Kopie durch den neuen `state`. Er sendet seine letzten Befehle nicht noch einmal, weil er nicht wissen kann, ob der letzte lief. Er wartet 1, 2, 4 und so weiter bis zu 30 Sekunden, mit etwas Zufallsstreuung, bevor er es wieder versucht.

| Was | Grenze |
| --- | --- |
| Offene Streams | 16 für das Programm |
| Größe einer Nachricht | 8192 Byte |
| Nachrichten von einem Client | 50 pro Sekunde, im Schub bis zu 100 |
| Verfolgte Themen | 16 |
| Updates pro Sekunde | 1 bis 30, am Anfang 10 |
| Wartende Befehle | 16 pro Verbindung, 64 für den Server |
| Zeit zum Anmelden | 5 Sekunden |

Ein Client, der nicht schnell genug liest, wird mit 1013 getrennt, und der Server pingt einen stillen Client nach 20 Sekunden an und trennt ihn nach 10 weiteren Sekunden ohne Antwort. Ein Befehl, der nicht innerhalb einer Sekunde lief, wird mit `timeout` abgebrochen und nie später ausgeführt. Die Einstellungsseite zeigt die Adresse, die Zahl der Clients, die gesendeten und empfangenen Nachrichten und wie viele Clients als zu langsam getrennt wurden.

## Sicherheit der Web-Oberfläche {#web-security}

- Der Server lauscht nur auf `127.0.0.1`. Andere Geräte im Netzwerk erlauben lässt ihn auf allen Adressen lauschen und zeigt eine Warnung. Unter Windows wird der Port exklusiv geöffnet, kein anderes Programm kann ihn also mitbenutzen.
- Das Token sind 256 zufällige Bits vom Betriebssystem, gespeichert in der Datei `api_token` im Datenordner und nicht in `settings.json`, und es wird nie ins Log geschrieben. Es läuft nicht ab. Neues Token ersetzt es und meldet jede offene Seite ab.
- Wer das Token hat, kann alles, was die API kann, auch mitten in einer Show einen Look laden. Ein Programm, das als du läuft, kann die Token-Datei lesen.
- Eine Browserseite muss vom Server selbst kommen. Der Host-Header muss `localhost`, `127.x.x.x` oder `[::1]` mit dem richtigen Port sein (oder die IPv4-Adresse dieses Computers, wenn andere Geräte erlaubt sind), und ein Origin einer anderen Seite wird mit 403 abgelehnt, wenn du ihn nicht unter Erlaubte Web-Origins eingetragen hast. So kann eine Webseite in deinem Browser keine Knöpfe in deiner Show drücken.
- Eine Anfrage braucht auch von einem eingetragenen Origin ein gültiges Token. Eine eingetragene Seite kann alles, was das Token kann, trag also nur Seiten ein, die du selbst kontrollierst.
- Eine Adresse darf 40 Anfragen pro Sekunde senden (im Schub 80). Fünf falsche Token innerhalb einer Minute sperren diese Adresse für eine Minute. Es sind höchstens 32 Verbindungen und 8 pro Adresse offen, und ein Anfrage-Inhalt über 64 KiB wird abgelehnt.
- Der Server läuft auf einem zusätzlichen Thread mit Hintergrund-Priorität und berührt nie das Bild. Er liest einen Schnappschuss, den der Haupt-Thread macht, und gibt Befehle an eine Warteschlange. Ein hängender Haupt-Thread kann den Server nicht blockieren, und der Server kann das Bild nicht blockieren. Eine Anfrage, die länger als eine Sekunde wartet, wird mit 503 beantwortet.
- Es gibt keine Verschlüsselung. In einem gemeinsamen Netzwerk kann jemand das Token und alles, was gesendet wird, mitlesen.

## Fernzugriff hinter einem TLS-Proxy {#web-remote}

Um die Web-Oberfläche über `https://` und `wss://` zu erreichen, setz einen Reverse-Proxy mit TLS auf demselben Computer davor, oder nutz ein VPN oder einen SSH-Tunnel. Lass Andere Geräte im Netzwerk erlauben aus, damit nur der Proxy das Programm erreicht. Der Proxy muss `Host: 127.0.0.1:<port>` senden. Er muss außerdem den Origin der Seite selbst prüfen und eine Seite einer anderen Site ablehnen, bevor er den Origin umschreibt, weil das Programm das Original dann nicht mehr sieht. Oder trag den Origin der Seite unter Erlaubte Web-Origins ein und lass den Proxy den Origin unverändert durchreichen. Das Programm liest kein `X-Forwarded-For`, also sieht jeder Client wie `127.0.0.1` aus. Die Sperre und die Grenze von 8 Verbindungen teilen sich alle hinter dem Proxy, und eine Person, die falsche Token rät, sperrt alle für 60 Sekunden aus. Schreib den Authorization-Header im Proxy nicht ins Log, und setz das Token nicht in einen Link.

docs/API.md hat ein Beispiel für nginx und eins für Caddy. Beide wurden aus der Dokumentation der beiden Programme geschrieben und **nie gegen nginx oder Caddy ausgeführt**. Gelaufen ist ein Stellvertreter-Proxy in Python, mit einem Zertifikat, das ein Skript erzeugt hat, vor dem echten Programm. Prüf die Syntax mit `nginx -t` oder `caddy validate` und teste die Origin-Regel selbst. Ein falsch eingerichteter Proxy kann das Programm unsicherer machen als ohne ihn.

## Zusammenarbeit {#control-collab}

Die Live-Zusammenarbeit, bei der mehrere Leute von ihren eigenen Computern aus ein Projekt bearbeiten, hat einen eigenen Abschnitt: [Zusammenarbeit: gemeinsam an einem Projekt arbeiten](#sync/sync-collab). Für die Steuerung ist sie in zwei Punkten wichtig. Sie öffnet nur einen Port, solange jemand hostet, und sie steht unter Netzwerkzugriff mit dem Hinweis, dass sie einen Schlüssel braucht und ihre Nachrichten signiert sind. Und sie ist nicht verschlüsselt, wie die Web-Oberfläche. Es gilt derselbe Rat: ein Netzwerk, dem du vertraust, ein VPN oder ein SSH-Tunnel und kein weitergeleiteter Port am Router.

## Was aus Berichten draußen bleibt {#control-redact}

Die Log-Datei, der Absturzbericht und der Text unter Details für Fehlerberichte im Wiederherstellungsfenster laufen durch einen Filter. Er verbirgt Einladungen (`nvjc1-...`), die Schlüssel, die NyrexVJ hält, das Token der Web-Oberfläche, Stream-Passwörter, Authorization-Header und Werte wie `password=`, `token=` oder `passphrase=` in einer Adresse oder Zeile. Er schreibt `[hidden]` an ihre Stelle.

- Der Filter arbeitet auf Text. Ein Geheimnis in einer Form, die er nicht kennt, zum Beispiel eine auf zwei Zeilen verteilte Einladung, käme durch.
- Die Kopier-Schaltflächen (Token kopieren, eine Einladung, der Schlüssel des Netzwerk-Syncs) kopieren genau den einen Wert, den du verlangt hast, und werden absichtlich nicht gefiltert.
- Passwörter und Passphrasen von Stream-Adressen stehen nicht in `settings.json`. Sie stehen im Klartext in `stream_secrets.json` im Datenordner. Das Token der Web-Oberfläche steht in `api_token`, und die Einladungen stehen in `collab_users.json`. Gib diese Dateien nicht weiter, und gib auch kein Backup des ganzen Datenordners weiter.

## Was nicht ausprobiert wurde {#control-tried}

- MIDI wurde mit einem simulierten ALSA und mit eingespielten Nachrichten getestet. Niemand hat es mit einem echten Controller oder Interface oder MIDI unter Windows probiert. Die Rückmeldung an den Controller wurde ebenfalls nicht mit echten Pads probiert.
- OSC wurde mit Testprogrammen getestet. Mit Unreal Engine, TouchOSC oder VRChat wurde es nicht probiert.
- Die Web-Oberfläche und der WebSocket-Stream wurden mit Skripten, mit einem per Skript gesteuerten Chrome und unter Linux getestet. Unter Windows liefen nur die Unit-Tests. Niemand hat sie von einem zweiten Computer, einem Handy oder Tablet, mit Firefox oder Safari oder über nginx oder Caddy probiert.
- Das Programm hat kein TLS, weder für die Web-Oberfläche, den Stream, die Zusammenarbeit noch den Netzwerk-Sync.
- DMX-Eingang und Art-Net stehen in der Warnung oben: Es wurden nur Testpakete vom selben Computer benutzt.

# Show-Sync und Timecode {#sync}

## Eine Beat-Clock {#sync-clock}

Eine Beat-Clock treibt alles an, was dem Beat folgt. Einstellungen, Sync wählt ihre Quelle. Automatisch nimmt die beste vorhandene Quelle in dieser Reihenfolge: Netzwerk, Pro DJ Link, Mixxx, Timecode, ein Sync-Plugin, Ableton Link, MIDI-Clock, Audio, manuell. Oder du legst eine Quelle fest. Die Clock korrigiert einen Phasenfehler schrittweise, ein Bild auf dem Beat ruckelt also nicht.

Die Seite zeigt die aktive Quelle, einen Zustand (Freilaufend, Suche, Erfasse, Eingerastet oder Verloren), den Phasenfehler in Millisekunden und einen Latenz-Ausgleich von minus 500 bis plus 500 ms, den du setzen kannst, wenn das Bild gegen den Ton etwas zu früh oder zu spät ist.

![Die Seite Sync in den Einstellungen](settings-sync.webp)

## Quellen und Priorität {#sync-sources}

Einstellungen, Sync, Clock-Quelle bietet Automatisch, Manuell, Audio, MIDI-Clock, Timecode, Pro DJ Link, Netzwerk, Ableton Link, Mixxx und Plugin-Sync an. Automatisch nimmt die erste Quelle dieser Tabelle, die vorhanden ist. Eine Quelle gilt nur als vorhanden, solange sie weiter meldet. Für jede Quelle zeigt die Seite Vorhanden oder Nicht vorhanden.

| Priorität | Quelle | Gilt als vorhanden, solange | Liefert |
| --- | --- | --- | --- |
| 1 | Netzwerk | die Clock des Masters lebt | Tempo, Beat, Sprünge |
| 2 | Pro DJ Link | in den letzten 2 Sekunden ein Beat-Paket kam | Tempo, Beat im Takt, Phase |
| 3 | Mixxx | der Heartbeat des Skripts in den letzten 3 Sekunden kam und das verfolgte Deck spielt | Tempo, Position im Beat |
| 4 | Timecode | in der letzten halben Sekunde eine Timecode-Position kam | Position, also Phase und Takt |
| 5 | Plugin-Sync | das gewählte Plugin ein Tempo als aktiv meldet und seine Daten jünger als 1,5 Sekunden sind | was das Plugin zu haben sagt |
| 6 | Ableton Link | mindestens ein anderes Programm verbunden ist | Tempo, Position im Takt |
| 7 | MIDI-Clock | in der letzten Sekunde ein Clock-Tick kam | Tempo, Phase nach einem Start |
| 8 | Audio | das Audio läuft und BPM mit Audio synchronisieren an ist oder Audio die gewählte Quelle ist | Tempo und ein Schubs zum Beat hin |
| 9 | Manuell | immer | Tap-Tempo, das BPM-Feld, Neu sync |

Die Beat-Clock nimmt Tempi von 40 bis 240 BPM, und einer Quelle, die ein Tempo außerhalb davon meldet, wird im Tempo nicht gefolgt. Geht eine Quelle verloren, fällt Automatisch auf die nächste zurück und kehrt zurück, wenn die bessere wieder da ist. Eine feste Wahl bleibt bei ihrer Quelle und zeigt Suche oder Verloren. Der alte Haken BPM mit Audio synchronisieren funktioniert weiter: Bei der Clock-Quelle Manuell mischt er das Audio-Tempo wie früher ein. Der Zustand auf der Seite ist einer von diesen:

- **Freilaufend.** Automatisch oder Manuell, und keine Quelle ist vorhanden. Es läuft nur die manuelle Clock.
- **Suche.** Eine feste Quelle wurde gewählt und noch nie gesehen.
- **Erfasse.** Eine Quelle ist vorhanden, aber der Phasenfehler ist noch nicht klein.
- **Eingerastet.** Mindestens drei Beobachtungen in Folge lagen innerhalb von 0,06 Beat der Clock.
- **Verloren.** Eine feste Quelle wurde schon gesehen und ist weg.

Die Clock springt nie, solange eine Quelle stabil ist. Jede Beobachtung korrigiert höchstens ein Viertel des Phasenfehlers, ein Bild auf dem Beat ruckelt also nicht. Nur ein Fehler von mehr als einem Beat oder eine Quelle, die sagt, dass die Position gesprungen ist (ein Start, eine Song-Position, ein Timecode-Sprung), bewegt die Clock sofort. Quellen, die die Position im Takt kennen (Pro DJ Link, Ableton Link, MIDI-Clock nach einem Start, Timecode), setzen auch den Taktanfang. Schalte Am Taktanfang ausrichten aus, um nur Tempo und Beat zu folgen. Mixxx kennt nur die Position im Beat. Latenz von minus 500 bis plus 500 ms verschiebt die ganze Clock: Positive Werte schieben den Beat nach vorn, negative halten ihn zurück. Damit gleichst du Verzögerungen in Kabeln, Netzwerk oder Bildschirmen aus.

## Timecode {#timecode}

Timecode kann als LTC von einem eigenen Audioeingang kommen, mit 24, 25, 29,97 Drop Frame oder 30 Bildern pro Sekunde, oder als MTC über MIDI. Nimm für LTC einen Line-Eingang, der nur das Timecode-Signal trägt. Laufen LTC und MTC beide, wird LTC benutzt. Timecode steuert die Clock-Position, zwei Modulationsquellen (TC-Sekunde und TC-Minute) und die Cue-Liste.

## Timecode einrichten {#timecode-setup}

Timecode gibt eine Position in Sekunden. Die Clock macht daraus Beats als Sekunden mal BPM geteilt durch 60, von null an gezählt. Halte das BPM fest, solange ein Timecode läuft, denn ein Tempowechsel mitten in einer Show würde jede spätere Position verschieben.

- **LTC.** Einstellungen, Sync, Timecode hat das Feld LTC-Eingang. Wähl Aus oder ein Eingangsgerät, und drück Aktualisieren, um erneut zu suchen. Einträge für Systemaudio stehen nicht in dieser Liste. LTC hat eine eigene Aufnahme, getrennt vom Gerät der Audio-Analyse, und liest eine Mischung der Kanäle, ein Line-Eingang, der nur den Timecode trägt, ist also die richtige Wahl. Die Seite zeigt Signal erkannt oder Kein Signal und zählt Frames, Neusynchronisierungen und abgelehnte Frames. Empfohlen ist eine Abtastrate von 44,1 kHz oder mehr.
- **MTC.** MTC kommt als MIDI-Quarter-Frame-Nachrichten auf dem MIDI-Gerät, das du auf der Seite Steuerung gewählt hast. Die Seite zählt unter MTC-Statistik Positionen, Sprünge und verworfene Teile.
- **Bildraten.** Gelesen werden 24, 25, 29,97 Drop Frame und 30 Bilder pro Sekunde. 29,97 ohne Drop Frame erscheint als 30 und läuft um 0,1 Prozent gegen die echte Zeit weg. LTC mit 25 Bildern, das 4 Prozent zu langsam gespielt wird, sieht aus wie 24 und lässt sich nicht unterscheiden. Ein Band, das 1,5 Prozent zu schnell oder zu langsam läuft, wird verfolgt, mehr ist nicht garantiert. Rückwärts gespieltes LTC wird nicht unterstützt.
- **Ein Gerät, das verschwindet.** LTC öffnet ein Gerät, das während des Laufs verschwindet, nicht von selbst neu. Stell den Eingang auf Aus und wieder auf das Gerät.
- **Was es steuert.** Die Clock-Position, TC-Sekunde und TC-Minute als Modulationsquellen, die Cue-Liste und die Show-Zeitleiste.

## MIDI-Clock {#midi-clock}

MIDI-Clock, Start, Stopp und Song-Position werden verfolgt. Das MIDI-Gerät wählst du auf der Seite Steuerung, und die Seite Sync zeigt, ob eine Clock ankommt, ob der Transport läuft und die Position.

Die Ticks kommen 24 pro Viertelnote. Sie bekommen ihren Zeitstempel, wenn sie ankommen, und nicht, wenn ein Bild gezeichnet wird, die Bildrate bringt also keinen Jitter, und das Tempo kommt aus den Abständen der Ticks eines kurzen Fensters. Ein Start oder Continue macht die Position bekannt, Stopp beendet sie, und eine Song-Position setzt sie. Ohne einen Start wird nur das Tempo benutzt, und die Seite sagt Unbekannt, nur Tempo. Sie zählt Ticks und Lücken. Ist kein MIDI-Gerät gewählt, sagt sie Es ist kein MIDI-Gerät ausgewählt.

## Pro DJ Link {#prodjlink}

Hak Auf Pro-DJ-Link-Beats hören an, um den Beat-Paketen von DJ-Playern zu folgen, die Pro DJ Link nutzen, in deinem lokalen Netzwerk. NyrexVJ öffnet dazu einen UDP-Listener auf Port 50001. Es meldet sich nie als Player an und sendet nichts, es gibt also keinen Wiedergabe-Zustand und kein Master-Flag, nur die Beats. Wähl, welchem Player gefolgt wird.

Die Pakete geben das Tempo so, wie der Player es spielt, mit seiner Tonhöhenänderung, den Beat im Takt und die Zeit bis zum nächsten Beat. Player folgen auf Automatisch nimmt den ersten Player, der zu hören ist, und bleibt bei ihm. Player 1 bis 6 folgt nur diesem. Der Port wird nur geöffnet, solange der Haken an ist, und er wird geteilt, andere Programme, die ihn abhören, können also gleichzeitig laufen. Die Player müssen im selben Netzwerksegment sein, weil die Pakete Broadcasts sind, die Router nicht weitergeben, und eine Firewall, die eingehendes UDP auf Port 50001 blockiert, hält sie auf. Die Seite zeigt, ob der Empfänger läuft, ob Beats ankommen, den Player, das Tempo, den Beat im Takt, die gesehenen Player und die Paketzähler (Pakete, ignoriert, fehlerhaft).

## StageLinq {#stagelinq}

Hak Auf StageLinq-Geräte hören an, um zu sehen, welche Denon-DJ-Geräte in deinem Netzwerk sind. NyrexVJ öffnet einen UDP-Listener auf Port 51337 und listet jedes Gerät, das sich meldet: Name, Software und Version, Adresse und Service-Port und wie lange es her ist, dass es zuletzt zu hören war. Ein Gerät verschwindet nach zehn Sekunden Stille aus der Liste oder wenn es meldet, dass es offline geht. Der Listener empfängt nur. Er meldet sich nie an, verbindet sich nie mit einem Gerät und sendet nichts, und er liest keine Beats. Er ist also **keine Sync-Quelle**: Die Beat-Clock nutzt ihn nicht. Nimm MIDI-Clock oder die Audio-Analyse für das Tempo von Denon-Geräten.

> Hinweis: Der Listener wurde nach einer öffentlichen Beschreibung der Meldung eines einzigen Geräts geschrieben und mit Frames getestet, die die Tests selbst gebaut haben. Mit einem echten Denon-Player oder -Mixer wurde er nicht ausprobiert. Erscheint dein Gerät nicht, zählt die Seite die Frames, die als fehlerhaft oder ignoriert abgewiesen wurden; ein Gerät in einem anderen Subnetz oder hinter einem Router wird nicht gehört.

## Ableton Link {#ableton-link}

Ableton Link hält Tempo und Beat zwischen Programmen im selben Netzwerk im Takt, zum Beispiel einem DJ-Programm oder einem Musikprogramm mit Link. Dafür braucht es einen NyrexVJ-Build, der das Link-SDK enthält. Die offiziellen Downloads enthalten es nicht, weil das SDK unter der GPL steht (siehe das Ende dieses Abschnitts). In einem Build ohne SDK bietet die Seite stattdessen die Link-Brücke an, siehe [Die Link-Brücke](#sync/link-bridge).

Hak Ableton Link folgen an, um der Link-Sitzung deines Netzwerks beizutreten. NyrexVJ folgt dann dem Tempo und der Position im Takt, und jedes andere Link-Programm im Netzwerk kann diesen PC sehen. Link zählt nur als Quelle, solange mindestens ein anderes Programm verbunden ist, und die Seite zeigt Keine Teilnehmer, bis eines da ist. In Automatisch wird Link vor MIDI-Clock und Audio benutzt und nach Netzwerk, Pro DJ Link und Timecode. Schläge pro Takt ist die Länge des Takts in der Sitzung; stell dieselbe Zahl wie im anderen Programm ein (üblich ist 4), damit der Taktanfang passt.

NyrexVJ sendet nichts an die anderen Programme, solange du nicht eine von zwei Optionen einschaltest. **Mein Tempo an Link senden** teilt das Tempo der Beat-Uhr einmal und danach bei jeder Änderung erneut und verschiebt nie den Beat der anderen. Es tut nichts, solange Link die Quelle ist, der die Uhr folgt; ein PC, der das Tempo vorgeben soll, nimmt also eine feste Quelle (Manuell, MIDI-Clock, Audio oder Pro DJ Link) und nicht Automatisch, das Link folgt, sobald ein anderes Programm verbunden ist. **Play und Pause teilen** verbindet Play und Pause von NyrexVJ mit Start und Stopp der Sitzung, in beide Richtungen; nur Programme, bei denen Start/Stopp-Sync ebenfalls an ist, machen mit. Wenn zwei Sitzungen aufeinandertreffen, entscheidet Link, welches Tempo bleibt, dein Tempo kann also durch das der anderen Sitzung ersetzt werden.

Wenn ein anderes Programm nicht gefunden wird, prüfe, dass beide PCs im selben Netzwerk sind, dass die Firewall UDP-Multicast (Adresse 224.76.78.75, Port 20808) und UDP zwischen den PCs durchlässt und dass das WLAN Multicast nicht blockiert.

Um NyrexVJ mit Link zu bauen, klone das SDK selbst (`git clone --recurse-submodules https://github.com/Ableton/link`) und konfiguriere mit `-DNYREXVJ_ABLETON_LINK=ON -DNYREXVJ_ABLETON_LINK_DIR=<der Ordner>`. Das SDK steht unter der GPL Version 2 oder später, ein so gebautes Programm ist also GPL, und wer es weitergibt, muss diese Lizenz einhalten.

## Die Link-Brücke {#link-bridge}

Die offiziellen NyrexVJ-Downloads haben kein Link-SDK eingebaut, weil das SDK unter der GPL steht und NyrexVJ unter der MIT-Lizenz. Stattdessen kann NyrexVJ die Link-Brücke auf Wunsch herunterladen: ein kleines eigenes Programm, `nyrexvj-link-bridge`, das das SDK enthält und der Link-Sitzung beitritt. Es steht unter der GNU GPL Version 2 oder später und hat ein eigenes Repository mit dem vollständigen Quellcode, https://github.com/MarlonXDev/nyrexvj-link-bridge. NyrexVJ liest seine Daten über einen Adapter, der in NyrexVJ eingebaut ist, unter der MIT-Lizenz steht und keinen Link-Code enthält.

- **Installieren.** Einstellungen, Sync, Ableton Link, Ableton Link installieren.... Ein Fenster zeigt den vollständigen GPL-Text, die Version und woher die Datei kommt. Erst wenn du Ich akzeptiere die GNU GPL v2 oder später für die Link-Brücke anhakst und Akzeptieren und installieren drückst, lädt NyrexVJ die Brücke (etwa 220 KB) aus den Releases dieses Repositorys. Die Datei wird mit einer Prüfsumme verglichen, die in NyrexVJ eingebaut ist, eine veränderte oder beschädigte Datei wird also abgelehnt. Sie kommt in den Ordner `link-bridge` des Datenordners.
- **Benutzen.** Nach dem Download ist Ableton Link benutzen an. NyrexVJ startet die Brücke im Hintergrund, schreibt den Adapter in den Plugin-Ordner, schaltet ihn ein und wählt ihn unter Plugin-Sync, außer es ist schon ein anderes Sync-Plugin gewählt. Die Clock folgt ihm mit der Clock-Quelle Automatisch oder Plugin-Sync, siehe [Plugin-Sync](#sync/plugin-sync). Wenn NyrexVJ schließt, schließt auch die Brücke. Nimm den Haken bei Ableton Link benutzen weg, um sie anzuhalten.
- **Nur zuhören.** Die Brücke tritt der Sitzung bei, die andere Link-Programme sehen können, und sendet nichts an sie. Mein Tempo an das Plugin senden und Play und Pause teilen im Block Plugin-Sync lassen NyrexVJ das Tempo ändern oder die Sitzung starten und stoppen; NyrexVJ startet die Brücke dann mit den passenden Optionen neu. Beides ist am Anfang aus.
- **Wo sie lauscht.** Die Brücke lauscht nur auf `127.0.0.1` Port 20812, für jeweils einen Client. Es gibt kein Passwort, jedes Programm auf demselben Rechner kann sich also verbinden. Wenn ein anderes Programm den Port benutzt, zeigt die Seite, dass die Brücke angehalten hat.
- **Entfernen.** Link-Brücke entfernen löscht ihren Ordner und schaltet den Adapter aus. Quellcode und Lizenz öffnet den Quellcode genau dieser Version.
- **Von Hand.** Die Brücke kann auch aus ihrem Repository gebaut und von Hand mit `--port`, `--quantum`, `--tempo`, `--allow-tempo` und `--start-stop` gestartet werden, wie ihr README beschreibt.
- **Ein Link-Teilnehmer.** Ein NyrexVJ-Build mit eingebautem Link-SDK und die Brücke wären zwei Link-Teilnehmer auf einem Rechner. Ein Build mit eingebautem SDK bietet den Download nicht an. Laufen trotzdem beide, folgt die Clock nur einem von ihnen, und keiner sendet Tempo oder Play und Pause.

> Hinweis: Unter Linux wurden der Download von GitHub mit der Prüfsumme, der Start durch NyrexVJ und ein echter Link-Teilnehmer des SDK auf demselben Rechner ausprobiert, und die Clock folgte seinem Tempo. Die Brücke wurde in der CI ihres Repositorys unter Windows gebaut, wo ihre Tests mit zwei echten Link-Instanzen bestanden, aber NyrexVJ mit der Brücke wurde weder auf einem echten Windows-PC noch mit Ableton Live oder einem anderen Link-Programm noch mit zwei Rechnern ausprobiert. Prüf sie am Veranstaltungsort, bevor du dich darauf verlässt.

## Mixxx {#mixxx}

Mixxx ist ein freies DJ-Programm. NyrexVJ kann dem Tempo und dem Beat eines Mixxx-Decks, seinem Wiedergabestatus, seinem Cue und dem Crossfader folgen. Mixxx hat in den stabilen Versionen weder einen MIDI-Clock-Ausgang noch Ableton Link und gibt Skripten keinen Tracknamen, deshalb laufen die Daten über ein kleines Skript, das in Mixxx läuft (Mixxx 2.4 oder neuer) und sie über einen MIDI-Port schickt, den nur die beiden Programme benutzen. Die beiden Dateien des Skripts liegen im Ordner `integrations/mixxx` des Quellcodes und im Ordner Mixxx der Download-Pakete.

Zum Einrichten kopierst du `NyrexVJ-Bridge.midi.xml` und `NyrexVJ-Bridge-scripts.js` in den Ordner controllers des Mixxx-Einstellungsordners (Windows `%LOCALAPPDATA%\Mixxx\controllers`, Linux `~/.mixxx/controllers`, macOS `~/Library/Application Support/Mixxx/controllers`). Lege einen virtuellen MIDI-Port an: unter Windows einen Loopback-Port wie das freie loopMIDI, unter Linux `Midi Through` oder die virtuellen Ports von `snd-virmidi`. Nimm nicht den Port deines DJ-Controllers. Öffne in Mixxx Einstellungen, Controller, wähle den virtuellen Port und das Mapping NyrexVJ Bridge und hake Aktiviert an. Hak in NyrexVJ unter Einstellungen, Sync die Option Mixxx folgen an, wähle bei MIDI-Port denselben Port (Geräte aktualisieren erneuert die Liste) und wähle das Deck.

Automatisch folgt dem spielenden Deck, das am lautesten zu hören ist, gemessen an seinem Kanalfader und am Crossfader, und bleibt dabei, bis ein anderes Deck deutlich lauter ist. Deck 1 bis 4 folgt diesem Deck, egal ob es zu hören ist. Die Seite zeigt Warte auf Mixxx, bis der Herzschlag des Skripts ankommt (einmal pro Sekunde), Verbunden, kein Deck spielt und Folgt, solange das Deck spielt. Bleibt der Herzschlag 3 Sekunden aus, zeigt die Seite Verloren, neuer Versuch, Automatisch nimmt die nächste Quelle und der Port wird neu geöffnet. Mixxx hat keine Taktinformation, deshalb wird nur der Beat verfolgt und der Taktanfang bleibt, wo er ist; drücke Neu sync auf dem ersten Schlag eines Takts, um ihn zu setzen. Mixxx liefert außerdem keinen Tracknamen, keine MIDI-Clock und kein Link.

Drei Modulationsquellen, Mixxx-Crossfader, Mixxx spielt und Mixxx-Cue, stehen in der Liste, solange Mixxx folgen an ist. NyrexVJ sendet nichts an Mixxx. Der Ton verlässt Mixxx etwas nach der Position, die es meldet; stell unter Einstellungen, Sync die Latenz ein, bis das Bild auf dem Beat sitzt.

Seit 0.111.0 lief ein echtes Mixxx 2.4.0 unter Linux, ohne Soundkarte und mit einem Ersatz für seine MIDI-Bibliothek. Es wurde durch zwei Decks, den Pitch, den Crossfader und die Kanallautstärke gefahren, und eine Aufzeichnung dieses Laufs wird in den Tests abgespielt. Nicht mit einem echten Mixxx ausprobiert wurden: ein echter MIDI-Port zwischen den beiden Programmen (loopMIDI, Midi Through oder `snd-virmidi`), Windows, die Decks 3 und 4, ein Deck in der Cue-Vorschau, ein leerer Track, eine geänderte Anzahl Decks und eine echte Show. Diese Fälle liefen nur gegen eine Simulation. Prüfe, dass die Seite auf Verbunden geht, bevor du dich bei einer Show darauf verlässt.

## Wenn Mixxx sich nicht verbindet {#mixxx-help}

Der Mixxx-Block der Seite zeigt eine Zeile mit einem Rat, wenn er sagen kann, was fehlt:

- **Der Port geht nicht auf.** Prüfe, ob der Port noch existiert und ob kein anderes Programm ihn exklusiv geöffnet hat, oder wähle einen anderen Port.
- **Der Port ist offen, aber es kommt nichts an.** Öffne in Mixxx Einstellungen, Controller. Prüfe, ob NyrexVJ Bridge an diesem Port aktiviert ist und ob das Skript ohne Fehler geladen wurde.
- **MIDI kommt an, aber nichts vom Skript.** Wahrscheinlich nutzt ein anderes Gerät diesen Port. Wähle den Port, an den das Mapping NyrexVJ Bridge sendet.
- **Falsche Skriptversion.** Installiere die beiden Mapping-Dateien, die zu diesem NyrexVJ gehören, noch einmal und lade den Controller in Mixxx neu.
- **Verloren, neuer Versuch.** Der Heartbeat des Skripts ist ausgeblieben. Mixxx wurde beendet, der Controller wurde ausgeschaltet oder neu geladen, oder der Port ging verloren. NyrexVJ versucht es weiter.
- **Ein Deck wird nicht gemeldet.** Das Skript liest die Anzahl der Decks nur beim Start. Lade deshalb den Controller in Mixxx neu, nachdem du die Anzahl der Decks geändert hast.
- **Verbunden, aber nichts spielt.** Lade in Mixxx einen Track in ein Deck und starte ihn dann.
- **Ein Deck spielt, meldet aber kein brauchbares Tempo.** Der Track hat kein Beatgrid. Analysiere ihn zuerst in Mixxx.

Der zugeklappte Block Mixxx-Diagnose listet die Nachrichten am Port, die anderen MIDI-Nachrichten, die Zeit seit der letzten Nachricht, die Heartbeat- und Phasen-Intervalle (Mittel, p95 und max), die gemeldeten Decks (geladen und spielend) und den Statusverlauf. Diagnose kopieren kopiert alles als Text für einen Fehlerbericht, und der Text enthält den Namen deines MIDI-Ports.

## Plugin-Sync {#plugin-sync}

Ein Plugin der Kategorie sync.provider kann der Beat-Clock das Tempo, die Beat-Position und den Wiedergabestatus eines anderen Programms oder Geräts geben. Es tut nichts, bis du das Plugin unter Einstellungen, Plugins aktivierst (siehe [Plugins](#plugins)) und seine Quelle unter Einstellungen, Sync, Plugin-Sync wählst. Dieser Block hat das Feld Sync-Anbieter (Keine, bis ein Plugin eine Quelle anbietet), Schläge pro Takt (1 bis 16, die Taktlänge, die an das Plugin gegeben wird), die beiden Optionen Mein Tempo an das Plugin senden und Play und Pause teilen, die aus sind, und einen Status.

- **Eine Quelle der Clock.** In Automatisch steht sie zwischen Timecode und Ableton Link, oder du legst sie mit Clock-Quelle, Plugin-Sync fest. Ein Plugin setzt nie das Tempo, solange eine andere Quelle die ist, der die Clock folgt.
- **Nur, was das Plugin hat.** Eine Quelle ohne Beat-Position gibt ein Tempo und sonst nichts, und die Clock behält ihre eigene Phase.
- **Nur mit Daten vorhanden.** Die Quelle zählt, solange das Plugin mindestens einen weiteren Teilnehmer und ein Tempo meldet. Allein wird angezeigt, übernimmt aber nie die Clock. Ein Plugin, das offline geht, ausfällt oder eine Sekunde lang seine Daten nicht ändert, zeigt Keine Antwort, und Automatisch fällt 1,5 Sekunden nach den letzten Daten auf die nächste Quelle zurück, ohne Tempo-Sprung.
- **Zurücksenden.** Mein Tempo an das Plugin senden gibt das Tempo einmal und danach bei einer Änderung ab 0,1 BPM weiter, höchstens zweimal pro Sekunde, und nie, solange das Plugin die Quelle ist, der die Clock folgt. Play und Pause teilen lässt den Wiedergabestatus dem Plugin folgen und gibt dein Play oder Pause weiter. Beides geht nur, wenn das Plugin sagt, dass es kann, und die Seite zählt, was gesendet wurde.
- **Abstürze.** Ein Plugin, das in einem eigenen Prozess läuft, wird nach einem Absturz neu gestartet, höchstens 3-mal in 60 Sekunden. Die Quelle zeigt Keine Antwort, solange es aus ist.
- **Die Seite.** Sie zeigt den Status (Keine Antwort, Offline, Verbinde, Keine Teilnehmer, Verbunden oder Fehlgeschlagen), Teilnehmer, Tempo, den Beat im Takt, Läuft, wo das Plugin läuft (Eigener Prozess oder In NyrexVJ), Letzter Aufruf, Neustarts und was gesendet wurde.

## Netzwerk-Sync: mehrere PCs {#sync-network}

Zwei oder mehr PCs mit NyrexVJ können einem Master folgen: dem Beat, dem Tempo, Wiedergabe und Pause, dem Timecode, den Pegeln, Farben, Effekten, Makros und dem Blackout, dem Deck und dem Clip, der auf jeder Ebene läuft. Nutze es für einen zweiten Ausgang, für einen zweiten Rechner, der eine schwere Ebene trägt, oder für ein Backup, das warm bleiben soll. Es ist **standardmäßig aus**. Öffne Einstellungen, Sync und such den Block Netzwerk-Sync.

1. **Am Master-PC** wählst du die Rolle Master. Hak Andere PCs im Netzwerk zulassen an, wenn die Follower andere Rechner sind; für zwei Programme auf einem PC lässt du es aus. Drück Schlüssel kopieren.
2. **Auf jedem Follower-PC** wählst du die Rolle Follower, tippst die IPv4-Adresse des Masters ein (zum Beispiel `192.168.1.20`, oder `127.0.0.1` für zwei Programme auf einem PC) und denselben Port wie am Master (am Anfang 9030), fügst den Schlüssel ein und drückst Diesen Schlüssel benutzen.
3. **Vergleiche den Prüfcode des Schlüssels** auf beiden Seiten. Er ist ein kurzer Code aus dem Schlüssel, kann ohne Gefahr vorgelesen werden und muss auf jedem PC gleich sein.
4. **Erlaube den UDP-Port** in der Firewall des Master-PCs.

Der Status des Followers geht von Verbinde über Show-Zustand wird geholt zu Synchron. Die Seite zeigt Versatz, Hin und zurück und Jitter der Uhr, das Tempo und wie viele Regler, Clips und Deck-Wechsel angewendet wurden. Drei Haken bestimmen, was ein Follower übernimmt: Reglern folgen, Decks und Clips folgen und Takt, Tempo und Timecode folgen. Solange ein Follower den Reglern folgt, pausieren seine eigene Show-Zeitleiste und seine Cue-Liste, weil sie sonst gegen den Master arbeiten würden.

> Hinweis: Mediendateien werden nie gesendet. Jeder PC braucht seine eigene Kopie der Bilder, Videos, Modelle und Shader. Ein Show-Paket (Datei, Show-Paket exportieren) ist ein guter Weg, dieselben Dateien auf jeden PC zu bringen. Der Master sendet die Namen seiner Decks und Clips, und ein Follower listet auf, was hier anders ist: ein Clip, den nur der Master hat, eine Zelle mit einem anderen Clip, ein Deck, das nicht benutzt wird. Ein Clip, dessen Name abweicht, wird nicht gestartet, so läuft nie versehentlich ein falsches Bild.

Bricht die Verbindung ab, meldet der Follower Master verloren, letzter Zustand wird gehalten: Er behält die letzten Werte, das Tempo läuft mit dem letzten Wert weiter, seine Show-Zeitleiste und seine Cues bleiben pausiert, und er verbindet sich von selbst neu. Danach wird nur angewendet, was sich auf dem Master inzwischen geändert hat; was du am Follower geändert hast und was sich am Master nicht geändert hat, bleibt, wie du es gelassen hast. Sind die beiden Programme verschiedene Versionen und passen ihre Regler nicht zusammen, zeigt der Follower Nur Takt (andere Version) und folgt allein dem Beat.

> Warnung: Der Netzwerk-Sync ist signiert und nicht verschlüsselt. Nur ein PC mit dem Schlüssel kann beitreten oder senden, und ein Fremder kann die Show nicht ändern, aber jemand in deinem Netzwerk kann sie mitlesen. Nutze ihn in einem Netzwerk, dem du vertraust, halte den Schlüssel privat, zeige ihn nicht im Stream und drück Neuer Schlüssel, wenn er herausgekommen ist. Ein neuer Schlüssel trennt jeden Follower, bis er den neuen Schlüssel hat.

> Hinweis: Das folgt Takt, Tempo und Show-Zustand über das Netzwerk. Es ist keine Hardware-Bildsynchronisation: Jeder PC zeichnet in seiner eigenen Bildzeit, zwei Ausgaben können also um etwa ein Bild abweichen, und Grafikkarten, Displays und Projektoren bringen ihre eigene Verzögerung mit. Ein Master bedient bis zu 8 Follower. PCs automatisch zu finden, Verschlüsselung, IPv6 und eine gemeinsame Show-Zeitleiste sind nicht gebaut, und getestet wurde auf einem Rechner und mit simulierten Netzwerken, noch nicht in einem echten Netzwerk mit echten PCs.

## Netzwerk-Sync im Detail {#sync-network-details}

Das ist für alle, die wissen wollen, was auf der Leitung läuft. Die Zahlen stammen aus der Protokollbeschreibung und aus Tests auf einem Rechner.

- **Pakete.** UDP-Datagramme von höchstens 1200 Bytes. Jedes hat einen Header von 26 Bytes und einen HMAC-SHA256-Tag von 16 Bytes, der mit dem Schlüssel gebildet wird. Ein Paket mit falschem Tag bekommt keine Antwort. Die Nachrichten heißen Hello, Welcome, State, Delta, Clock, Ping, Pong, Resync, Manifest, Bye und Reject.
- **Der Zustand.** 159 Werte: 150 Regler (Master-, Layer-, Farb-, Effekt- und Makro-Regler und Blackout), das Deck und für jeden Layer die aktive Spalte und ein Startzähler. Trigger und das Tempo gehören nicht dazu.
- **Was wann gesendet wird.** Der Master sendet, was sich geändert hat, höchstens 30-mal pro Sekunde, einen vollständigen Zustand alle 5 Sekunden und immer, wenn ein Follower darum bittet, einen Clock-Impuls alle 0,1 Sekunden und die Namen seiner Decks und Clips alle 5 Sekunden und wenn sie sich ändern. Jedes Paket hat eine Folgenummer, die nur wächst. Ein Follower wirft Duplikate und alte Pakete weg und zählt sie. Sieht er eine Lücke, bittet er um einen frischen Zustand, und eine Prüfung am Ende eines Schwalls erwischt ein verlorenes letztes Paket.
- **Versionen.** Das Hello trägt die Protokolle, die der Follower spricht, und einen Hash der Liste der Reglernamen. Derselbe Hash gibt den vollen Show-Zustand. Ein anderer Hash mit einem gemeinsamen Protokoll gibt Nur Takt, es wird also nur dem Beat gefolgt. Ohne gemeinsames Protokoll weist der Master ab und sagt, warum.
- **Die Clock.** Der Follower pingt einmal pro Sekunde und behält die letzten 40 Umläufe. Für den Versatz nimmt er das Drittel mit der kürzesten Laufzeit, und eine Drift passt er nur an, wenn die Messwerte mindestens 10 Sekunden umfassen und die Steigung deutlich von null abweicht, höchstens plus oder minus 200 ppm. Der Beat des Masters wird aus dem letzten Impuls vorhergesagt und einmal pro Bild an die Beat-Clock gegeben, die Glättung und die Zustände der Beat-Clock gelten also.
- **Ein verlorener Master.** Nach 3 Sekunden ohne Pakete ist der Follower Verloren. Er versucht es mit einer Pause von 0,5 bis 5 Sekunden zwischen den Versuchen erneut.
- **Der Schlüssel.** Er kommt aus der sicheren Zufallsquelle des Systems und liegt in der Datei `netsync_key` im Datenordner. Auf der Seite bleibt er verborgen, bis du Anzeigen drückst, und er gehört nicht zu Einstellungen, Presets, Paketen oder zum Log. Ein Master bedient bis zu 8 Follower und nimmt von einer Adresse höchstens 400 Pakete pro Sekunde an.
- **Datenmenge.** Ein Follower braucht etwa 1,1 kB pro Sekunde, solange sich nichts bewegt, und etwa 2,9 kB pro Sekunde, wenn sich drei Regler bewegen.

## Wie gut die Uhren halten {#sync-drift}

Zwei Rechner laufen nie auf genau derselben Uhr. Der Test `nvj_netsync_drift_tests` lässt den echten Code von Master, Follower, Beat-Clock und Timecode gegen simulierte Uhren, Bildschleifen und Netzwerke laufen. Es war kein zweiter Rechner, kein echtes Netzwerk und kein echter Quarz beteiligt. Jede Zeile lief 600 simulierte Sekunden. Der Fehler ist, wie weit der Beat des Followers im selben Moment vom Beat des Masters entfernt ist.

| Fall | Mittlerer Fehler | Größter Fehler |
| --- | --- | --- |
| Keine Drift, beide mit 60 Bildern pro Sekunde | 1,0 ms | 2,9 ms |
| Uhr des Followers 200 ppm zu schnell | 3,4 ms | 8,2 ms |
| Follower mit 30 Bildern pro Sekunde, 80 ppm zu schnell | 5,6 ms | 12,5 ms |
| WLAN: 2 bis 40 ms Verzögerung, 5 Prozent verloren | 3,6 ms | 8,9 ms |
| Schlechtes Netz: 5 bis 120 ms Verzögerung, 10 Prozent verloren | 4,4 ms | 14,3 ms |
| Ein Weg 1 bis 3 ms, der andere Weg 10 bis 14 ms | 4,8 ms | 8,8 ms |

In jeder Zeile des Tests blieb der größte Fehler unter 15 ms, und unter 9 ms bei einem Follower mit 60 Bildern pro Sekunde oder mehr in einem Kabel- oder WLAN-Netz. Die Korrektur stimmte mit dem eingespeisten Uhrenunterschied auf 16 ppm genau überein und schwang nicht auf und ab. Ein konstanter Versatz von 1 bis 6 ms bleibt, weil ein Paket die Zeit des Bildes trägt, in dem es gesendet wurde, und in dem Bild gelesen wird, in dem es ankommt, und weil ein Weg mit unterschiedlichen Verzögerungen hin und zurück die Schätzung um die Hälfte des Unterschieds verschiebt. In einer simulierten Stunde mit einer Drift-Rampe, einem Sprung von 16 Beats, zwei Tempowechseln, einer Verzögerungsspitze von 200 ms und einem Ausfall von 4 Sekunden lag der mittlere Fehler bei 2,18 ms, und nach jedem Ereignis war der Beat innerhalb von 0,13 Sekunden wieder unter 5 ms. Der Netzwerk-Timecode bleibt an der letzten Position stehen und brauchte nach dem Ausfall etwa 8 Sekunden, um zurückzukommen.

Zwei Programme auf einem Rechner über das Loopback-Netzwerk ergaben einen Follower-Beat, der im Mittel 2 bis 17 ms und im schlimmsten Fall 31 ms vom Master entfernt lag, auch bei 25 Prozent verlorenen Paketen, bis zu 25 ms zusätzlicher Verzögerung und einem Ausfall von 6 Sekunden. Echte Rechner, echte Uhren und ein echtes Netzwerk wurden nicht gemessen. Wie das geht, mit Läufen von 1 und 8 Stunden, steht in [Das Messprotokoll](#sync/measurements).

## Hot-Standby: ein Reserve-PC, der übernimmt {#sync-failover}

Hot-Standby benutzt zwei PCs für eine Show. Der **Primär-PC** fährt die Show, der **Standby** läuft mit demselben Programm, folgt ihm über den Netzwerk-Sync und hält sein Bild schwarz. Fällt der Primär-PC aus, kann der Standby zum **Leader** werden: Er gibt sein Bild frei, öffnet den Netzwerk-Sync als Master und fordert den alten Primär-PC zum Zurücktreten auf, wenn dieser zurückkommt. Es ist **standardmäßig aus** und braucht den Netzwerk-Sync aus dem Abschnitt davor. Öffne Ausgabe, Hot-Standby, um alles in einem Fenster zu sehen.

1. Richte zuerst den Netzwerk-Sync ein: ein PC als Master (der Primär-PC), der andere als Follower (der Standby), derselbe Schlüssel und dieselben Mediendateien auf beiden.
2. Schalte auf **beiden** PCs Hot-Standby verwenden ein. Öffne auf beiden PCs das Ausgabefenster, denn ein Ausgang, der nicht offen ist, gilt als nicht bereit.
3. Sieh dir auf dem Standby die Tabelle Bereitschaft dieses PCs an. Sie prüft die Verbindung, die Programmversion, die Uhr, das Alter des Show-Zustands, die Clips der Show (nach Namen und als Dateien auf diesem PC), ob beide PCs dieselbe Show haben, die Ausgänge, ob jeder laufende Clip wirklich funktioniert, ob der Primär-PC einen Fehler meldet und das Alter der letzten Sitzungs-Sicherung. Bereit heißt, jede Prüfung ist bestanden, Prüfen ist ein Hinweis und Nicht bereit heißt, eine Prüfung ist durchgefallen.
4. Übernimm von Hand mit Übernehmen... und bestätige im folgenden Fenster. Die Bestätigung braucht mit Absicht einen Moment. Antwortet der Primär-PC noch, sagt das Fenster es, denn dann können beide PCs ein Bild senden, bis der alte Primär-PC zurückgetreten ist.

Der Standby übernimmt nur dann **von selbst**, wenn du Automatisch übernehmen, wenn der Primär-PC verloren geht einschaltest und alles Folgende stimmt: Der Standby war zehn Sekunden vor dem Verlust bereit, der Primär-PC hat die eingestellte Zeit lang nicht geantwortet (3 bis 60 Sekunden, am Anfang 5), der Primär-PC wurde nicht absichtlich geschlossen, auf dem Standby ist nichts kaputt (kein Clip, der fehlschlägt, ein offener Ausgang) und er hat nicht schon einmal übernommen. Eine Übernahme von selbst passiert einmal und du schaltest sie mit Erneut scharf schalten wieder scharf. Nach einem sauberen Schließen des Primär-PCs gibt es keine automatische Übernahme, du kannst aber trotzdem von Hand übernehmen.

> Warnung: Eine automatische Übernahme gibt das Bild des Standby ohne Nachfrage frei. NyrexVJ schaltet Projektoren, Videokabel oder Netzwerk-Streams **nicht** um. Ein Videoumschalter, eine Matrix oder ein NDI-Router vor den Projektoren muss auf den Standby wechseln, von Hand oder über die Steuerung dieses Geräts. Ohne so ein Gerät zeigt der Projektor weiter den Eingang, an dem er hängt, und ein Standby an einem anderen Eingang nützt dem Publikum nichts.

Übernimmt ein Standby, zählt er die Leader-Epoche um eins hoch. Kommt der alte Primär-PC zurück, hört er die höhere Epoche vom Leader, tritt zurück und folgt dem neuen Leader als neuer Standby mit schwarz gehaltenem Bild. Solange das Netzwerk zwischen den beiden PCs unterbrochen ist, können beide PCs glauben, sie seien der Primär-PC, weil keiner dem anderen etwas sagen kann. Deshalb muss der Videoumschalter entscheiden, welches Bild das Publikum sieht.

Der Block Letzte Übernahme (gemessen, nicht versprochen) zeigt die Zahlen der letzten Übernahme auf diesem PC: nach welcher Zeit der Verlust erkannt wurde, wie alt der letzte Zustand war, wie lange der Standby vorher bereit war und wie lange es bis zum Betrieb als Leader dauerte. Das sind Messungen aus deinem eigenen Netzwerk und deinen PCs und kein Versprechen. Ereignisse listet auf, was passiert ist, das Neueste zuerst.

> Hinweis: Die Einstellungen sind Hot-Standby verwenden, Ausgänge des Standby schwarz halten, Der Primär-PC gilt als verloren nach, Port als Leader (0 heißt der Port des Primär-PCs, das passt für zwei PCs; einen anderen Port brauchst du nur für zwei Programme auf einem PC) und Automatisch übernehmen. Mediendateien werden nie gesendet: Ein Standby ohne einen Clip, den der Primär-PC spielt, zeigt einen Eintrag in der Tabelle und spielt ihn nicht. Es werden nur zwei PCs unterstützt, andere Follower des alten Primär-PCs werden nicht mitgenommen. Eine Übernahme öffnet keine Ausgabefenster, ändert keine Monitore und startet oder stoppt weder NDI noch Spout noch die Aufnahme; sie bekommen nur das Bild wieder, wenn das Schwarzhalten endet.

## Hot-Standby: die Prüfungen und die Zahlen {#sync-failover-numbers}

Die Tabelle Bereitschaft dieses PCs hat elf Prüfungen. Eine Prüfung, die durchfällt, macht den Standby Nicht bereit und sperrt die automatische Übernahme. Der Primär-PC sieht die Bereitschaft des Standby in seinem eigenen Fenster.

| Prüfung | Fällt durch, wenn | Warnt, wenn |
| --- | --- | --- |
| Verbindung zum Primär-PC | es keinen Master gibt oder er noch nicht synchron ist | nie |
| Gleiche Programmversion | die Reglerlisten sich unterscheiden (Nur Takt) oder es kein gemeinsames Protokoll gibt | nie |
| Clock | es keinen brauchbaren Versatz gibt | der Hin-und-zurück-Weg über 50 ms oder der Jitter über 15 ms liegt |
| Show-Zustand ist aktuell | es noch keinen Zustand gibt oder der neueste älter als 1 Sekunde ist | nie |
| Clips passen zum Primär-PC | ein Clip, der in einer Zelle des Masters steht, hier fehlt | ein anderer Clip in einer Zelle liegt oder ein Deck hier nicht benutzt wird |
| Clip-Dateien auf diesem PC | eine Clip-Datei auf dem Datenträger dieses PCs fehlt | nie |
| Gleiche Show wie der Primär-PC | der Fingerabdruck der Deck- und Clip-Namen abweicht | der Primär-PC noch keinen meldet |
| Ausgänge | Ausgänge gewünscht sind und keiner offen ist | weniger offen sind als gewünscht oder keiner gewünscht ist |
| Laufende Clips funktionieren | ein Clip, der läuft, sich nicht öffnen oder nicht laufen ließ | nie |
| Der Primär-PC meldet keinen Fehler | nie | der Primär-PC einen eigenen Fehler meldet |
| Sitzungs-Sicherung | nie | es noch keine Sitzungs-Sicherung gibt oder sie älter als 150 Sekunden ist |

Der Fingerabdruck vergleicht Namen: Zwei Dateien mit demselben Namen und verschiedenem Inhalt bestehen die Prüfung. Die Prüfung der Ausgänge ist mit Absicht streng, denn ein PC, der seinen Ausgang will und kein Fenster offen hat, ist kein Standby. Für ein Hot-Standby brauchst du zwei PCs mit denselben Show-Dateien in denselben Ordnern, demselben Schlüssel, offenen Ausgabefenstern auf dem Standby und einem eigenen Videoweg zum Publikum: einen Eingang an einem Videoumschalter, einer Matrix, einem NDI-Router oder ein Capture-Gerät für jeden PC. Beide PCs sollten dieselbe Auflösung, Bildwiederholrate und Ausgabe-Zuordnung benutzen, sonst springt das Bild beim Umschalten.

Was es nicht tut:

- Es öffnet nie Fenster, ändert keine Monitore und berührt keinen Umschalter. Ein Signal von NyrexVJ an einen Umschalter (Tally, GPIO oder ein Steuerbefehl) ist nicht gebaut. Eine Person oder ein Operator drückt die Taste am Umschalter, nachdem die Seite sagt, dass der Standby der Leader ist.
- Es bewegt weder OSC noch MIDI noch die Webseite. Richte deine Controller auf den neuen Leader, die Seite zeigt seine Adresse.
- Es kopiert weder Medien noch die Position der Zeitleiste, Presets, Einstellungen oder den Zustand der Cue-Liste.
- Es hat keinen dritten Stimmberechtigten. Ist das Netzwerk zwischen den beiden PCs wirklich unterbrochen, glauben vielleicht beide, sie seien der Leader.

RTO ist die Zeit vom letzten Paket des alten Masters, bis der Leader einem Follower antwortet. Sie hat drei Teile: die Erkennung (die Verlust-Zeit plus bis zu ein Bild), die Entscheidung (bei einer automatischen Übernahme keine, von Hand wegen der Bestätigung mindestens 0,6 Sekunden) und das Bedienen. RPO ist, wie weit der neue Leader hinterherhinken darf: das Alter des neuesten Zustands, den der Standby hatte. Beides wurde hier gemessen und ist nicht versprochen.

| Was | Gemessen | Bedingungen |
| --- | --- | --- |
| Verlust erkennen | 3,02 s | Verlust-Zeit auf 3 Sekunden, dem Minimum, simulierter Primär-PC |
| Bedienen nach der Entscheidung | 0,035 s im Selbsttest, 0,08 bis 0,13 s mit zwei echten Programmen | Loopback-Netzwerk |
| Eingefrorener Primär-PC bis ein Leader bedient | 3,2 bis 3,6 s | zwei echte Programme, alle 0,5 s abgefragt, also eine obere Grenze |
| Beendeter Primär-PC bis ein Leader bedient | 3,3 bis 3,5 s | dasselbe |
| Standby bereit vor dem Verlust | 10,5 s | die Regel sagt mindestens 10 s |

Die Fehler, die mit `NyrexVJ --failover-selftest` und einem Skript mit zwei Programmen simuliert wurden, sind ein abgeschossener Primär-PC, ein eingefrorener Primär-PC, ein sauberes Schließen (keine automatische Übernahme, die Übernahme von Hand geht), ein Decoder-Fehler am Standby (keine automatische Übernahme), eine Show, die abweicht, und ein Primär-PC, der schweigt, während sein Prozess lebt. Nicht gemessen wurden: der Startwert von 5 Sekunden für die Verlust-Zeit, ein wirklich gezogenes Netzwerkkabel, ein Switch, der ausfällt, zwei echte PCs, echte Projektoren und 60 Bilder pro Sekunde.

## Zusammenarbeit: gemeinsam an einem Projekt arbeiten {#sync-collab}

Zwei oder mehr Personen können von ihren eigenen Rechnern dasselbe Projekt bearbeiten. Es ist zum gemeinsamen Planen und Vorbereiten einer Show da: Eine Person baut die Decks, eine andere arbeitet an den Effekten, eine dritte schreibt die Cues. Es ist **standardmäßig aus**. Öffne Ausgabe, Zusammenarbeit... und hak Zusammenarbeit erlauben an. Im Netzwerk wird nichts geöffnet, bis du das Ausrichten startest.

**Show und Projekt.** Die **Show** ist das, was gerade auf deinem Rechner läuft. Das **Projekt** ist das Dokument, das alle bearbeiten: die Namen und der Inhalt der Decks, ihre Ebenen, Effekte und Modulation, die Cues, die LFOs, die Übergangs-Einstellungen und die Schläge pro Takt. Welches Deck aktiv ist, welcher Clip läuft, der Master-Pegel, das Tempo, die Makros, die Ausgabegröße und alles zu Ausgängen, Audio und MIDI gehören nicht zum Projekt und reisen nie. Eine Änderung im Projekt berührt dein Bild nicht von allein.

1. **Der Gastgeber** (der Rechner, der das Projekt hält) öffnet den Reiter Nutzer, tippt einen Namen, wählt Bearbeiter oder Betrachter und drückt Einladen. Drück Einladung anzeigen und schick den Text (er beginnt mit `nvjc1-`) in einer privaten Nachricht an diese Person. Er funktioniert wie ein Passwort: Wer den Text hat, kann sich als diese Person anmelden, schick ihn also nur an sie.
2. Auf dem Reiter Sitzung hakst du Andere Computer dürfen beitreten an, wenn die Gäste auf anderen Rechnern sind (für zwei Programme auf einem Rechner lässt du es aus), behältst den Port (am Anfang 9040) und drückst Ausrichten starten. Erlaube den Port in der Firewall dieses Rechners.
3. **Ein Gast** öffnet den Reiter Sitzung, tippt die Adresse des Gastgebers (zum Beispiel `192.168.1.20`) und den Einladungstext ein und drückt Beitreten. Das geteilte Projekt in meine Show übernehmen (am Anfang an) ersetzt deine Decks, die nicht live sind, durch die geteilten; schalte es aus, um dein eigenes Projekt zu behalten und selbst zu entscheiden, was du teilst.

**Was mit einer Änderung passiert.** Eine Änderung an einem Deck, das **nicht** live ist, kommt sofort in deiner Show an; sie ändert das Bild jetzt nicht, sie ist da, wenn du auf dieses Deck wechselst. Eine Änderung am **Live**-Teil (das aktive Deck, die Cues, die LFOs, die Übergangs-Einstellungen, die Schläge pro Takt, ein neues oder entferntes Deck) wartet auf dem Reiter Änderungen unter Wartet darauf, dass du sie übernimmst, und dein Bild bleibt, wie es ist, bis du In die Show übernehmen drückst. Schalte Das Live-Deck unverändert lassen nur auf einem Rechner aus, der nicht spielt. Deine eigenen Änderungen bleiben bei dir, bis du Meine Änderungen teilen drückst, oder sofort, wenn Meine Änderungen automatisch teilen an ist (am Anfang aus).

**Konflikte.** Wenn du und jemand anderes denselben Wert geändert habt, wird nichts überschrieben. Beide Werte stehen unter Konflikte zu klären. Ihre nehmen bringt den anderen Wert in deine Show, Meine behalten teilt deinen. Zwei Änderungen an verschiedenen Werten bleiben beide.

**Rollen.** Ein Bearbeiter darf das Projekt ändern. Ein Betrachter darf zusehen und Änderungen in die eigene Show übernehmen und darf das Projekt nicht ändern. Der Gastgeber ist der Besitzer und kann jederzeit Personen einladen, eine Rolle ändern, eine Person aus der Sitzung entfernen und eine Einladung löschen; wer entfernt wurde, ist sofort draußen.

**Rückgängig.** Meine letzte Änderung zurücknehmen nimmt deine eigenen geteilten Änderungen Schritt für Schritt zurück (bis zu 64), und nur dort, wo niemand den Wert nach dir geändert hat. Es nimmt nie die Arbeit anderer zurück.

**Netzunterbrechung.** Reißt die Verbindung ab, meldet der Gast Verbindung verloren, neuer Versuch und verbindet sich innerhalb weniger Sekunden von allein neu. Was du und die anderen inzwischen geändert habt, wird nach der Rückkehr mit denselben Regeln zusammengeführt.

**Der Reiter Personen** zeigt, wer online ist, in welchem Deck jeder arbeitet und ob er gerade bearbeitet. Der Reiter Sitzung listet die letzten Ereignisse (wer beigetreten ist, wer sich nicht anmelden konnte, wer entfernt wurde).

> Warnung: Die Zusammenarbeit ist beglaubigt und **nicht verschlüsselt**. Nur wer eine Einladung hat, kann beitreten oder das Projekt ändern, aber jemand in deinem Netzwerk kann mitlesen, was gesendet wird. Nutze sie in einem Netzwerk, dem du vertraust, schick Einladungen nur privat und lösche eine Einladung, die herausgekommen ist. Fünf falsche Anmeldungen innerhalb einer Minute sperren diese Adresse für eine Minute.

> Hinweis: Mediendateien werden nie gesendet. Jeder Rechner braucht seine eigene Kopie der Bilder, Videos, Modelle und Shader. Das Projekt nennt einen Clip nach seinem Platz in der Bibliothek, jeder Rechner braucht also dieselben Medien in derselben Reihenfolge; ein Wert, den dieser Rechner nicht benutzen kann, bleibt, wie er ist, und wird unter Werte, die dieses Programm geändert hat gezählt. Eine Sitzung hält bis zu 8 eingeladene Personen gleichzeitig und 16 Verbindungen, und das Projekt darf bis zu 1 MiB groß sein. Der Gastgeber hält das Projekt: Geht er, endet die Sitzung, und jeder Gast behält, was er hat. Das Übernehmen von Änderungen anderer baut die Show einen Moment neu auf (im schlechtesten Fall etwa 12 bis 26 ms auf dem Testrechner, ein Bild). Getestet wurde auf einem Rechner und mit simulierten Netzwerken, noch nicht in einem echten Netzwerk mit echten Rechnern.

## Zusammenarbeit: Netzwerk, TLS und Grenzen {#collab-limits}

Die Zusammenarbeit lauscht nur auf diesem Rechner, bis du Andere Computer dürfen beitreten ankreuzt, und dieser Schalter ist in einer neuen Installation aus. Oben auf der Seite Steuerung in den Einstellungen listet der Bereich Netzwerkzugriff jeden Teil des Programms auf, der gerade Verbindungen von anderen Rechnern annimmt (die Weboberfläche mit ihrem Stream, die Zusammenarbeit, den Netzwerk-Sync, den OSC-Eingang und den DMX-Eingang), jeweils mit seinem Port und dem, was ihn schützt. Er sagt auch, dass keiner davon verschlüsselt ist und dass NyrexVJ kein eigenes TLS hat. Eine offene öffentliche Adresse über Cloudflare hat eine eigene Zeile mit dem Hinweis, dass der Datenverkehr unterwegs verschlüsselt ist, Cloudflare ihn aber lesen kann.

Seit Version 0.121.0 hat die Zusammenarbeit ein eigenes TLS. **Verbindung mit TLS verschlüsseln** in den Einstellungen ist von Anfang an an. Wenn du hostest, müssen Gäste von anderen Computern TLS nutzen, und jede Einladung, die du zeigst, trägt nach `-tls-` den Fingerabdruck des Zertifikats, damit das NyrexVJ des Gastes prüft, dass es wirklich mit deinem Computer spricht. NyrexVJ macht dieses Zertifikat selbst, oder du gibst dein eigenes Zertifikat und deinen Schlüssel als PEM-Dateien an. Programme auf diesem Computer dürfen weiter ohne TLS beitreten. Die Zeile Verbindung zeigt beim Host Mit TLS verschlüsselt und beim Gast Verschlüsselt mit TLSv1.3, sobald die Verbindung steht, sonst Nicht verschlüsselt oder Verschlüsselung fehlgeschlagen. Ein Gast, dessen Einladung keinen Fingerabdruck hat, kann TLS auch ohne Fingerabdruck in der Einladung nutzen ankreuzen, für einen Host hinter einem TLS-Proxy mit einem Zertifikat, dem der Computer des Gastes vertraut. TLS braucht OpenSSL 3 auf dem Computer (unter Linux ist es meist da; unter Windows lege `libssl-3-x64.dll` und `libcrypto-3-x64.dll` neben NyrexVJ oder in den PATH). Ohne es ist die Sitzung nicht verschlüsselt, und die Seite sagt das. Eine Einladung mit Fingerabdruck funktioniert in Versionen vor 0.121.0 nicht.

> Warnung: Ohne TLS leite den Port der Zusammenarbeit an einem Router nicht ins Internet weiter. Die Einladung schützt, wer beitreten darf, aber das Projekt und jede Änderung reisen als Klartext, und die Sperre ist kein Schutz gegen jemanden, der Zeit hat.

Um in einem Netzwerk zusammenzuarbeiten, dem du nicht traust, nimm eines davon:

- **Ein VPN**, in dem beide Rechner sind, eines, das du selbst betreibst oder dem du traust. Der Gastgeber nutzt die Adresse, die das VPN ihm gibt, oder lässt Andere Computer dürfen beitreten aus und macht das VPN zur einzigen Tür.
- **Ein SSH-Tunnel.** Der Gastgeber lässt Andere Computer dürfen beitreten aus und betreibt einen SSH-Server. Der Gast öffnet den Tunnel mit `ssh -N -L 9040:127.0.0.1:9040 you@host.example.org` und tritt dann der Adresse `127.0.0.1` mit Port 9040 bei. Hat der Gastgeber einen anderen Port gewählt, nimm diese Zahl auf beiden Seiten des `-L`.
- **Ein TLS-Wrapper an beiden Enden.** Die Zusammenarbeit ist ein eigenes Protokoll über TCP und kein HTTP, Verschlüsselung braucht also ein TLS-Programm auf dem Rechner des Gastgebers vor dem Port, der dann Andere Computer dürfen beitreten aus lässt, und einen TLS-Client auf jedem Gast-Rechner, dem der Gast statt der Adresse des Gastgebers beitritt. Hinter so einem Wrapper hat jeder Gast für den Gastgeber die Adresse `127.0.0.1`, sie teilen sich also die Sperre: Fünf falsche Versuche einer Person sperren alle für eine Minute.

- **Ein Cloudflare Quick Tunnel.** Drücke, solange du hostest, im Bereich Öffentliche Adresse über Cloudflare auf Öffentliche Adresse öffnen. NyrexVJ startet das Hilfsprogramm cloudflared, das eine vorübergehende Adresse wie `some-words.trycloudflare.com` bekommt, damit Gäste übers Internet beitreten können, ohne dass am Router ein Port offen ist. Ein Gast tippt diese Adresse unter Einer Sitzung beitreten bei Adresse des Gastgebers ein und nutzt seine eigene Einladung; NyrexVJ tritt dann über cloudflared auf dem Rechner des Gastes bei. cloudflared gehört nicht zu NyrexVJ: Ein Knopf lädt es nach deiner Zustimmung einmal herunter (Windows und Linux, von github.com/cloudflare/cloudflared, gegen eine feste Prüfsumme geprüft), oder du gibst den Pfad einer eigenen Kopie in der Umgebungsvariable `NYREXVJ_CLOUDFLARED` an. Der Datenverkehr ist unterwegs verschlüsselt, aber Cloudflare kann ihn lesen. Die Adresse ist jedes Mal neu, ein Quick Tunnel kommt ohne Garantie, dass er bleibt, und alle Gäste scheinen vom Rechner des Gastgebers zu kommen, sie teilen sich also die Sperre. Die öffentliche Adresse schließt sich, wenn das Hosten endet.

Keines der ersten drei wurde mit echten Programmen ausprobiert. Es liefen nur Ersatzprogramme, die für die Tests geschrieben wurden, mit einem Zertifikat, das auf der Stelle gemacht wurde. Kein VPN, kein SSH-Tunnel, kein Router, keine Firewall, kein stunnel und kein nginx waren beteiligt. Der Cloudflare-Tunnel lief nur mit einem Ersatz für cloudflared, der Teil der Tests ist, nie gegen das echte Cloudflare-Netz. Das ist keine Rechtsberatung und kein Sicherheitsversprechen. Wer deine Show erreichen darf und was das Netzwerk eines Veranstaltungsorts erlaubt, entscheidest du.

Die Grenzen, alle vom Gastgeber gezählt:

- **Personen und Verbindungen.** Höchstens 8 eingeladene Personen und 16 Verbindungen gleichzeitig. Höchstens 4 Verbindungen von einer Adresse dürfen unfertig sein, und eine Verbindung, die sich nicht innerhalb von 5 Sekunden fertig anmeldet, wird geschlossen.
- **Falsche Anmeldungen.** Fünf fehlgeschlagene Versuche von einer Adresse innerhalb von 60 Sekunden sperren diese Adresse für 60 Sekunden. Der Gast bekommt Zu viele falsche Versuche, versuche es später wieder gesagt, und während der Sperre wird sogar die richtige Einladung abgewiesen. Ein unbekannter Name und ein falscher Schlüssel bekommen dieselbe Antwort, die Antwort verrät also nicht, welche Namen es gibt.
- **Pro Person.** Höchstens 400 Änderungen pro Sekunde mit einem Schwall von 800, gezählt für die Person und nicht für die Verbindung, ein erneutes Anmelden gibt also keinen frischen Schwall. Höchstens 30 Anmeldungen in 60 Sekunden.
- **Größe.** Das Projekt darf bis zu 1 MiB groß sein.
- **Kosten.** Das Übernehmen von Änderungen anderer baut die Show einen Moment neu auf, im schlechtesten Fall etwa 12 bis 26 ms auf dem Testrechner, was ein Bild kosten kann.

Die Einladungen liegen in der Datei `collab_users.json` im Datenordner. Unter Linux und macOS kann nur ihr Besitzer sie lesen, unter Windows hat sie die Rechte des Datenordners, halte sie also aus Repositories und geteilten Ordnern heraus. Die Einstellungen stehen unter Ausgabe, Zusammenarbeit... und in `settings.json`: `collabPort` (1024 bis 65535, am Anfang 9040), `collabAllowRemote` (aus), `collabAutoShare` (aus) und `collabProtectLive` (an). Ob du ausrichtest oder beitrittst, wird nicht gespeichert, nach einem Neustart bist du also in keiner Sitzung.

## Die Unreal-Verbindung {#unreal}

Unreal Engine, TouchDesigner, Resolume oder ein eigenes Spiel läuft neben NyrexVJ und spricht mit ihm über zwei Kanäle:

- **Bild zu NyrexVJ.** Das andere Programm schickt sein Bild über Spout, und NyrexVJ zeigt es als Clip. Das gibt es nur unter Windows, siehe [Spout-Eingang](#live-sources/spout-input). Epic liefert keinen Spout-Sender für Unreal mit, du brauchst also ein Plugin aus der Community. Filtere in der Bibliothek nach Spout und leg Spout Input 1 bis 4 in eine Zelle. Beide Programme müssen dieselbe Grafikkarte benutzen.
- **Musik- und Steuerdaten von NyrexVJ.** Hak unter OSC-Ausgang in Einstellungen, Steuerung OSC-Daten senden an. Es sendet Tempo, Beats, Audiopegel, Spektrumbänder und bis zu 16 eigene Werte an `127.0.0.1` Port 9011, 60-mal pro Sekunde, an Adressen, die mit `/nyrex/out/` beginnen. In Unreal schaltest du das eingebaute OSC-Plugin ein, legst einen OSC-Server auf dieser Adresse und diesem Port an und bindest Ereignisse an die Adressen, die du brauchst. Auch der umgekehrte Weg geht: Sende an `/nyrex/...` auf Port 9010, siehe [OSC-Eingang](#control/osc) und [OSC-Ausgang](#control/osc-out).

NyrexVJ beantwortet außerdem einen Ping. Eine Nachricht an `/nyrex/ping` wird mit `/nyrex/out/pong` und derselben Zahl beantwortet, aber nur, solange OSC-Nachrichten empfangen und OSC-Daten senden beide an sind. Das gibt eine Umlaufzeit, und sie enthält bis zu ein Bild von NyrexVJ, weil die Antwort in dem Bild gesendet wird, das den Ping liest. Sie ist nicht die Verzögerung von einem Beat in der Musik bis zu einem Bild auf einem Bildschirm.

Der Ordner `integrations/unreal/NyrexVJ` enthält ein experimentelles Unreal-Plugin mit Blueprint-Nodes für die Pegel, das Spektrum, das Tempo, den Beat und deine eigenen Werte und zum Zurücksenden von Reglern. Es wird nicht von NyrexVJ gebaut oder veröffentlicht. Du kopierst den Ordner in dein Projekt, oder du führst im Projekt `python3 scripts/package_unreal_plugin.py stage --out <Ordner>` aus und bekommst eine saubere Kopie und ein Zip mit der Lizenz. Dasselbe Skript startet den Schritt `BuildPlugin` der Engine, wenn Unreal Engine installiert ist, und behält das Protokoll und einen kurzen Bericht. Das Plugin ist für Unreal Engine ab 5.0 unter Windows, Linux und Mac gedacht. Es meldet den Zustand der Verbindung als Gestoppt, Wartet, Verbunden, Verloren, Beendet oder Inkompatibel, sagt, wenn es nicht verfügbar ist (auf einem Dedicated Server, solange du es nicht erlaubst, oder ohne Netzwerkunterstützung), und schickt einem NyrexVJ vor 0.58.0 keine Pings, weil es sie nicht beantworten kann.

> Hinweis: Das Plugin wurde noch mit keiner Version von Unreal Engine kompiliert, der Bereich oben ist also geplant, nicht getestet. Rechne mit Compiler-Fehlern, besonders vor Unreal Engine 5.3. Spout zu NyrexVJ lief nur unter Linux mit einem Testbild und wurde für Windows kompiliert, und mit einem echten Unreal-Sender lief nichts. Über Verzögerung oder Bildtakt in einem echten Unreal-Projekt ist nichts bekannt. Die Einzelheiten und die Blueprint-Rezepte stehen in docs/UNREAL.md.

## Hardware-Frame-Lock und Genlock {#genlock}

NyrexVJ steuert kein Genlock, und es sagt das auch. In Einstellungen, Ausgabe liest die Zeile Genlock unter dem Frame-Lock immer Nicht aktiv und nennt den Grund in Worten. Es gibt keinen Zustand, in dem sie sagt, ein Genlock sei an. Die Gründe sind:

- Der Grafiktreiber wurde nicht gefragt, weil beim Start kein Grafikkontext zur Verfügung stand.
- Hier lässt sich das nicht feststellen, weil Wayland und EGL die Swap-Group-Erweiterungen nicht auflisten.
- Das Lesen des Grafiktreibers ist fehlgeschlagen, und der Text des Fehlers wird gezeigt.
- Dieser Computer zeichnet mit einem Software-Renderer, es gibt also keine Sync-Hardware, die genutzt werden könnte.
- Der Treiber listet keine Swap-Group- oder Genlock-Erweiterung auf, was bei den meisten Grafikkarten normal ist.
- Der Treiber listet Swap-Group-Erweiterungen auf. NyrexVJ tritt einer Swap Group nur bei, wenn das unten eingeschaltet ist, und ändert keine Treibereinstellung.

Darunter nennt die Zeile Treiber-Erweiterungen, was der Treiber meldet, und eine weitere Zeile sagt, ob der Software-Frame-Lock an ist. NyrexVJ kann weder eine Sync-Karte noch einen Lock sehen. Ein Genlock braucht eine professionelle Grafikkarte mit einer Sync-Karte, Kabel und eine Einrichtung im eigenen Treiber-Bedienfeld, und was ein Lock mit den Ausgaben macht, die NyrexVJ zeichnet, kommt von dieser Einrichtung und nicht von NyrexVJ. Der einzige Lock, der läuft, auf jedem Computer, ist der Software-Frame-Lock: Er zeichnet alle Ausgaben und tauscht sie dann hintereinander. Er ist kein Genlock, siehe [Frame-Lock und Verzögerung](#outputs/frame-lock).

Mit einer professionellen Grafikkarte und einer Sync-Karte kannst du **Einer Hardware-Swap-Group beitreten** einschalten. Standardmäßig ist es aus. Dann tritt das erste offene Ausgabefenster der Swap Group 1 des Treibers bei (unter Windows und unter Linux mit X11, nicht unter Wayland) und wartet auf die vertikale Austastlücke seines Bildschirms. **Die Gruppe an die Barriere der Sync-Karte binden** verbindet sie zusätzlich mit den anderen Rechnern im selben Sync-Netz; schalte es auf jedem Rechner ein, der mittauschen soll. Nur dieses eine Fenster tritt bei, die anderen Ausgaben bleiben beim Software-Frame-Lock. Unter den Schaltern zeigen vier Zeilen, was der Treiber geantwortet hat:

- **Swap Group:** aus, von diesem Grafiktreiber nicht angeboten, der Treiber bietet keine Swap Group, kein Ausgabefenster offen, beigetreten, mit Barriere beigetreten oder fehlgeschlagen. Eine orange Zeile nennt den Grund, wenn der Treiber etwas abgelehnt hat.
- **Bildtakt:** ob der Software-Frame-Lock erst alle Ausgaben zeichnet und sie dann tauscht.
- **Swap-Sync:** ob der Treiber das beigetretene Fenster in seiner Gruppe tauscht, mit oder ohne Barriere, und ob der Bildzähler der Barriere hochzählt. NyrexVJ liest ihn etwa einmal pro Sekunde.
- **Genlock:** wird nicht von NyrexVJ gesteuert. Ob die Karte einem Haustakt folgt, stellst du im eigenen Werkzeug des Treibers ein und siehst es dort.

Wird etwas abgelehnt, läuft der Software-Frame-Lock weiter, und das Protokoll sagt, warum. Das beigetretene Fenster verlässt die Gruppe, bevor es schließt, und tritt neu bei, wenn es über NyrexVJ in den Vollbildmodus oder auf einen anderen Bildschirm wechselt.

Zwei Bildschirme mit unterschiedlichen Bildwiederholraten driften gegeneinander, egal was das Programm tut, weil die Ausgaben nicht an die vertikale Austastlücke gebunden sind. Als Rechnung und nicht als Messung: 60 und 59,94 Hz driften um etwa 3,6 Bilder pro Minute auseinander, ein Bild wird also etwa alle 17 Sekunden wiederholt oder verloren. 60 und 75 Hz driften um 900 pro Minute. Die Tabelle Bildwiederholrate und Swap-Zeiten in Einstellungen, Ausgabe warnt, wenn die Bildschirme unterschiedliche Raten melden. Das Testmuster Sync-Balken zeigt auf jeder offenen Ausgabe einen Bildzähler, damit du die Bildschirme filmen und die Zahlen vergleichen kannst.

> Warnung: Hardware-Frame-Lock wurde nie auf einer Sync-Karte, einer professionellen Grafikkarte, zwei Rechnern oder unter Windows ausprobiert. Beitritt zur Swap Group und Barriere liefen nie auf Hardware, die sie anbietet. Bei mehreren Rechnern folgt der Netzwerk-Sync Beat und Show-Zustand, aber jeder PC zeichnet weiter in seiner eigenen Bildzeit.

## Das Messprotokoll {#measurements}

Das Protokoll in docs/GENLOCK.md sagt, wie eine Person mit der Hardware messen kann, was die Bildschirme und das Netzwerk tun, und wie man das Ergebnis liest. **Nichts davon wurde ausgeführt.** Die vier Prüflisten-Einträge M-GENLOCK-6, M-GENLOCK-7, M-GENLOCK-8 und M-MS-6 sind offen. Sie sind der Weg, die simulierten Zahlen von oben durch echte zu ersetzen.

- **Ein Rechner mit mehreren Bildschirmen.** Öffne alle Ausgaben, schalte das Testmuster Sync-Balken ein, filme die Bildschirme 5 Minuten lang mit einer Kamera, die mindestens doppelt so schnell läuft wie die Bildschirme, und notiere den Text der Zeile Genlock. Zellen: eine Consumer-Karte mit zwei Bildschirmen mit gleicher Rate bei ein- und ausgeschaltetem Frame-Lock, zwei Bildschirme mit verschiedenen Raten, eine professionelle Karte mit Sync-Karte mit und ohne den Lock des Treibers, derselbe Rechner unter Windows und unter Linux und eine Wayland-Sitzung.
- **Zwei Rechner.** Beide laufen mit derselben Version. Stell die Uhren mit NTP oder PTP und miss den Rest des Versatzes vor jedem Lauf. Starte Master und Follower mit `--netsync-report` und `--run-seconds`, für 10 Minuten und für 1 Stunde und für 8 Stunden, wobei die Rechner in Ruhe gelassen werden. Zellen: per Kabel, per WLAN, ein Follower an einem 59,94-Hz-Bildschirm und mit 30, 120 und 144 Bildern pro Sekunde und die Clock-Prüfung des Hot-Standby.
- **Das Ergebnis lesen.** `scripts/genlock_evaluate.py` liest die Zähler aus den Kamerabildern (`bars`) oder zwei Berichtsdateien (`netsync`). Für die Bildschirme gibt es den Anteil der Bilder mit gleichen Zählern, den üblichen Unterschied in Bildern, die Sprünge pro Minute und ein Urteil: im Gleichschritt, ein konstanter Versatz von N Bildern oder nicht im Gleichschritt. Für die Rechner gibt es mittleren, 99-Prozent- und größten Beat-Fehler, die Steigung in ppm und das Wandern pro Stunde, und es nennt das stetig, wenn die Steigung innerhalb von 5 ppm und das Wandern innerhalb von 1 ms pro Stunde liegt.
- **Was als bestanden gilt.** Es gibt kein Bestanden für Hardware-Frame-Lock, weil das Programm ihn nicht benutzt. Ein Ergebnis wird als gemessen aufgeschrieben, pro Zelle, mit den Zahlen, dem Aufbau und dem Datum. Eine Drift des Uhren-Versatzes während eines Laufs ist keine Drift von NyrexVJ, melde also beide Zahlen.

## Die Cue-Liste {#cues}

Die Cue-Liste löst zu einer Zeit des Timecodes ein beliebiges Steuerziel aus: einen Clip, eine Spalte, ein Deck oder einen Wert. Cue hinzufügen legt einen Cue beim aktuellen Timecode an, oder hinter dem letzten, wenn es keinen Timecode gibt. Jeder Cue hat eine Zeit, eine Aktion und bei Werten einen Wert. Test löst ihn sofort aus. Cues ausführen schaltet die Liste ein, und jeder Cue löst einmal aus, wenn der Timecode seine Zeit passiert. Nach großen Sprüngen lösen Cues nicht aus, ein Springen durch den Timecode löst also nicht alles dazwischen aus.

Die Cue-Liste fasst bis zu 512 Cues und wird in `cues.json` im Datenordner gespeichert. Die Tabelle hat die Spalten Zeit, Aktion und Wert, und jede Zeile hat Test und Löschen. Ein Cue kann jedes Steuerziel bewegen, siehe [Steuerziele](#modulation/control-targets): Ein Auslöser braucht keinen Wert, ein Schalter ist an oder aus und ein Regler nimmt einen Wert von 0 bis 1. Zeiten werden wie `00:01:12:05` geschrieben und nutzen die Bildrate des zuletzt gesehenen Timecodes, und 25 Bilder pro Sekunde, solange noch kein Timecode zu sehen war. Nach einem Sprung oder einer Lücke von mehr als einer halben Sekunde werden die Cues dazwischen übersprungen und unter Nach Sprüngen übersprungen gezählt. Cues arbeiten mit LTC, MTC und dem Netzwerk-Timecode gleich und tun nichts, solange kein Timecode läuft. Ist die Liste voll, sagt die Seite das. Die Show-Zeitleiste zeichnet dieselbe Liste auf ihrem Lineal. Es gibt weiterhin nur eine Liste und einen Ablauf zur selben Zeit, siehe [Die Show-Zeitleiste](#timeline).

> Hinweis: Pro DJ Link, LTC und MTC wurden mit erzeugten Signalen getestet und nicht mit echten Playern, Mischpulten oder Timecode-Generatoren. Ableton Link wurde gegen eine zweite Link-Instanz im Testprogramm getestet, nicht gegen andere Programme auf anderen Rechnern. Die Mixxx-Anbindung lief mit einem echten Mixxx nur ohne Soundkarte und mit einem Ersatz für dessen MIDI-Bibliothek. Der Netzwerk-Sync und das Hot-Standby wurden auf einem Rechner und mit simulierten Netzwerken getestet. Teste deine Kette am Veranstaltungsort.

# Die Show-Zeitleiste {#timeline}

## Wofür sie da ist {#timeline-what}

Die Show-Zeitleiste ist ein optionales Fenster, das Regler und Schalter entlang einer Zeitachse automatisiert. Du blendest einen Layer oder den Master-Pegel über einen Song aus, ohne einen Regler anzufassen, oder du fährst eine vorbereitete Show gegen einen Timecode. Sie zeigt die Cue-Liste aus Einstellungen, Sync auf demselben Lineal. Sie ist standardmäßig aus.

## Einschalten {#timeline-on}

Das Menü Zeitleiste hat Zeitleiste ausführen, ein Häkchen, das die Zeitleiste einschaltet (das Fenster hat dasselbe Häkchen in seiner Werkzeugleiste), und Fenster der Show-Zeitleiste anzeigen, was sie öffnet. Solange sie nicht an ist, wird nichts geschrieben und die Zeitleiste löst keine Cues aus, du kannst aber das Fenster öffnen und Spuren vorbereiten. Das Häkchen wird gemerkt, ein Programm, das damit geschlossen wurde, startet also wieder mit eingeschalteter Zeitleiste.

Zeitleiste platzieren dockt das Fenster unten oder rechts an oder lässt es als frei schwebendes Fenster stehen. Der Platz wird mit der Anordnung gespeichert, und Fensteranordnung zurücksetzen nimmt die Zeitleiste wieder aus der Anordnung. Unter der Linie im Menü stehen Zeitleiste abspielen (es heißt Zeitleiste pausieren, solange sie läuft), Zeitleiste stoppen und Handeingriffe freigeben. Sie bleiben grau, bis Zeitleiste ausführen an ist, und Handeingriffe freigeben bleibt grau, solange keine Spur von Hand bewegt wurde. Dasselbe Menü öffnet auch Dashboard..., Clip-Ton..., Medienverwaltung..., Ereignis-Automatik... und DJ-Show-Automation..., die in ihren eigenen Kapiteln und weiter unten beschrieben sind.

## Das Fenster {#timeline-window}

Von oben nach unten hat das Fenster diese Teile:

1. **Werkzeugleiste, erste Zeile.** Das Häkchen Zeitleiste ausführen, Abspielen oder Pause, Stopp, die Position in Minuten, Sekunden und Millisekunden und der Zustand: Gestoppt, Läuft, Pausiert, Folgt dem Timecode, Warte auf Timecode, Timecode verloren, Position wird gehalten oder Timecode verloren, läuft weiter. Abspielen und Stopp sind grau, solange die Zeitleiste aus ist, solange ein Timecode die Position bestimmt und wenn die Positionsquelle Nur Timecode ist. Ein Knopf Handeingriffe freigeben mit einer Zahl in Klammern erscheint, sobald eine Spur von Hand bewegt wurde.
2. **Werkzeugleiste, zweite Zeile.** Rückgängig, Wiederherstellen, Spur hinzufügen (grau bei 32 Spuren), Cue hinzufügen (setzt einen Cue an die Abspielposition und fragt, was er tut; grau bei 512 Cues), das Häkchen Schleife, Einstellungen, Mitlaufen (die Ansicht läuft mit der Abspielposition mit) und Einpassen.
3. **Lineal.** Klick oder zieh darauf, um die Abspielposition zu bewegen. Umschalt und Ziehen markiert die Schleife. Ein Rechtsklick bietet Schleifenanfang hier setzen, Schleifenende hier setzen, Schleife entfernen und Abspielposition hierher setzen. Schaltest du Schleife ein, obwohl kein Bereich markiert ist, entsteht einer von 8 Sekunden ab der Abspielposition.
4. **Cue-Spur.** Eine Raute pro Cue der Cue-Liste. Zieh eine Raute, um den Cue zu verschieben. Doppelklick auf eine leere Stelle, oder Rechtsklick darauf und Cue hier hinzufügen, und eine Auswahl fragt, was der Cue tut. Ein Rechtsklick auf eine Raute bietet Diesen Cue jetzt auslösen und Cue löschen.
5. **Spuren.** Eine Zeile pro automatisierter Steuerung. Links stehen ein Häkchen, das die Spur stummschaltet, der Name der Steuerung, ein Status und ein X, das die Spur entfernt. Der Status ist Folgt, Stumm, Von Hand bewegt (mit einem Knopf Freigeben), Wartet oder Nicht verfügbar, und Wert oder Ein / Aus, solange die Zeitleiste aus ist. Rechts steht die Kurve mit einem Griff pro Keyframe.
6. **Bearbeitungsleiste und Zähler.** Zeit, Wert und Form des gewählten Keyframes oder Zeit und Aktion des gewählten Cues, mit einem Knopf zum Löschen. Darunter eine Bildlaufleiste für die Zeit. Die Zähler Sprünge, Cues übersprungen, Cues ausgelöst, Schleifendurchläufe, Quellenwechsel, Timecode verloren, Handeingriffe und Schreibvorgänge sind versteckt, bis Zähler anzeigen im Einstellungen-Popup des Fensters angehakt ist.

## Maus und Tasten {#timeline-keys}

| Was du tust | Was passiert |
| --- | --- |
| Doppelklick auf eine Spur | Setzt einen Keyframe an dieser Zeit und diesem Wert. Er ist Linear. |
| Einen Keyframe ziehen | Verschiebt ihn in Zeit und Wert, Zeiten werden auf Millisekunden gerundet. Umschalt behält den Wert, Strg behält die Zeit. |
| Rechtsklick auf einen Keyframe | Linear, Weich, Halten oder Keyframe löschen |
| Rechtsklick auf eine Spur | Keyframe hier hinzufügen oder Keyframe an der Abspielposition hinzufügen, was den Wert nimmt, den die Steuerung gerade hat, und nur geht, solange die Zeitleiste an ist |
| Strg und Mausrad | Zoomt um den Mauszeiger |
| Umschalt und Mausrad oder Ziehen mit der mittleren Taste | Scrollt die Zeit |
| Mausrad | Scrollt die Spuren nach oben und unten |
| Entf oder Rücktaste | Löscht den gewählten Keyframe oder Cue |
| Leertaste | Abspielen oder Pause |
| Pos1 | Stopp und zurück zum Anfang |
| Strg+Z | Rückgängig |
| Strg+Y oder Strg+Umschalt+Z | Wiederherstellen |

Die Tasten gelten, solange das Fenster der Zeitleiste den Fokus hat und kein Textfeld bearbeitet wird. Leertaste und Pos1 brauchen außerdem Zeitleiste ausführen. Anderswo ist die Leertaste weiter Tap-Tempo, und Strg+Z und Strg+Y machen weiter die Komposition rückgängig. Rückgängig, Wiederherstellen, Abspielen oder pausieren, Stoppen und die beiden Löschtasten lassen sich unter Einstellungen, Tastenkürzel ändern, und der Hinweis unten im Fenster nennt die Abspieltaste, die gerade gilt. Strg+Umschalt+Z macht immer wieder, was rückgängig war, und lässt sich nicht ändern.

## Spuren und Keyframes {#timeline-lanes}

Füge mit Spur hinzufügen eine Spur für einen beliebigen Regler oder Schalter hinzu. Doppelklick auf eine Spur setzt einen Keyframe, zieh ihn, um ihn in Zeit und Wert zu verschieben, und klick mit rechts darauf, um Halten, Linear oder Weich zu wählen. Ein quadratischer Griff ist ein Halten, ein Kreis ist weich und eine Raute ist linear. Umschalt beim Ziehen behält den Wert, und Strg behält die Zeit. Das Häkchen an einer Spur schaltet sie stumm, und das X entfernt sie.

Clips, Spalten und Decks sind Trigger und gehören auf die Cue-Spur, nicht auf eine Spur mit Kurve. Die Regler von Shader-Clips lassen sich noch nicht automatisieren.

![Die Show-Zeitleiste mit drei Spuren, Keyframes und Cues](timeline.webp)

## Was eine Spur kann {#timeline-lane-rules}

Eine Spur hat eine Steuerung als Ziel: jede Steuerung der Seite Steuerung, die einen Wert hat, etwa die Deckkraft eines Layers, den Master-Pegel, eine Effekt-Einstellung, ein Makro, einen Farbregler oder einen Schalter wie Blackout. Die Liste ist die aus [Steuerziele](#modulation/control-targets). Es gelten diese Regeln:

- **Eine Spur pro Steuerung.** Die Auswahl sagt Dieser Regler hat schon eine Spur, und eine zweite Spur wird abgelehnt.
- **Trigger sind Cues, keine Spuren.** Clips, Spalten, Decks und Presets haben keinen Wert, dem man folgen könnte, sie gehören also auf die Cue-Spur.
- **Das Tempo kann keine Spur sein**, weil die Beat-Clock und ihre Quellen es besitzen.
- **Schalter** kippen am Keyframe, egal welche Form er hat, und gelten ab der Hälfte als an.
- **Formen.** Halten behält den Wert bis zum nächsten Keyframe, Linear geht geradeaus und Weich läuft sanft an und aus. Die Form gehört zu dem Keyframe, an dem sie beginnt, und gilt bis zum nächsten.
- **Grenzen.** 32 Spuren, 2048 Keyframes pro Spur, 16.384 Keyframes insgesamt und Zeiten von 0 bis 86.400 Sekunden (24 Stunden).

Eine Spur schreibt über denselben Weg wie OSC, MIDI, die Cue-Liste und die Webseite, hat also keinen eigenen Weg zu einem Regler und kann alles bewegen, was jene bewegen können. Eine Spur, deren Steuerung es in diesem Programm nicht gibt, etwa aus einer Datei einer neueren Version, bleibt erhalten und zeigt Nicht verfügbar. Für sie wird nichts geschrieben.

## Position, Schleife und Handeingriffe {#timeline-position}

Die Position folgt einem Timecode, wenn es einen gibt, und läuft sonst mit den Knöpfen Abspielen, Pause und Stopp des Fensters. Klick oder zieh auf dem Lineal, um den Abspielkopf zu bewegen, und Umschalt und Ziehen auf dem Lineal markiert eine Schleife. Bewegst du einen gesteuerten Regler von Hand, lässt die Zeitleiste ihn los, bis zum nächsten Keyframe-Abschnitt oder bis du ihn freigibst. Handeingriffe freigeben gibt alle Regler an die Zeitleiste zurück.

Strg und das Mausrad zoomen um den Mauszeiger, Umschalt und das Rad scrollen. Einpassen zoomt so, dass jeder Keyframe und jeder Cue sichtbar ist. Rückgängig und Wiederherstellen gelten für die Zeitleiste, solange sie den Fokus hat.

## Woher die Position kommt {#timeline-time}

Die Position kommt immer von einer Stelle, nie von zweien. Mit einem Timecode (LTC oder MTC, siehe [Timecode](#sync/timecode)) ist die Position die Timecode-Zeit, und Abspielen und Stopp werden ignoriert. Ohne einen hat die Zeitleiste ihren eigenen Transport: Abspielen, Pause, Stopp und das Bewegen der Abspielposition. Er läuft auf der Zeit der Beat-Clock und steht still, solange das Programm pausiert ist, es gibt also keine zweite Uhr. Das Einstellungen-Popup des Fensters hat die Positionsquelle:

- **Automatisch** (die Anfangseinstellung) folgt einem Timecode, wenn es einen gibt, und nutzt ihren eigenen Transport, wenn nicht.
- **Nur Timecode** wartet auf einen Timecode und zeigt Warte auf Timecode, bis einer kommt.
- **Nur eigener Transport** ignoriert einen Timecode.

Geht der Timecode verloren, entscheidet Wenn der Timecode verloren geht, was passiert. Position halten (die Anfangseinstellung) behält die Position, wo sie war, und wartet. Auf dem eigenen Transport weiterlaufen macht von dort aus weiter. Kommt ein Timecode zurück, springt die Position zu ihm.

Eine Änderung von mehr als einer halben Sekunde zwischen zwei Bildern, vorwärts oder rückwärts, ist ein Sprung: ein Suchen, ein Schleifenumbruch oder ein Timecode-Sprung. Die Cues zwischen der alten und der neuen Position werden nicht ausgelöst und unter Cues übersprungen gezählt, ein Herumspringen löst also keinen Schwall von Cues aus. Spuren überspringen nichts. Sie nehmen sofort den Wert der neuen Position an.

Der Schleifenbereich muss mindestens 0,05 Sekunden lang sein, und die Felder Schleifenanfang (s) und Schleifenende (s) im Einstellungen-Popup legen ihn mit Zahlen fest. Er wiederholt sich nur auf dem eigenen Transport der Zeitleiste, nie auf einem Timecode, und Cues darin lösen bei jedem Durchlauf aus. Ein Cue genau auf der Position, bei der Abspielen startet, löst einmal aus. Nach einem Stopp oder einem Suchen sind die Cues an der Startposition wieder scharf.

## Cues auf der Zeitleiste {#timeline-cues}

Die Cue-Spur zeichnet und bearbeitet die normale Cue-Liste aus Einstellungen, Sync, siehe [Die Cue-Liste](#sync/cues). Es gibt keine zweite Liste und keine zweite Engine. Solange ein Timecode läuft, löst der Cue-Ablauf des Sync-Systems die Cues aus, wie bisher. Solange der eigene Transport der Zeitleiste läuft, löst die Zeitleiste sie aus. Nie beide für denselben Moment. Cues lösen nur aus, solange Cues ausführen unter Einstellungen, Sync angehakt ist, und das Fenster sagt es, wenn nicht. Ein PC, der in der Netzwerk-Synchronisation einem anderen folgt, pausiert die Zeitleiste und ihre Cues.

## Handeingriffe und wer gewinnt {#timeline-hand-moves}

Bewegst du einen gesteuerten Regler selbst, während die Zeitleiste läuft, mit der Maus, MIDI, OSC oder der Webseite, merkt die Zeitleiste es, wenn der Wert, den sie zurückliest, mehr als 0,004 von dem abweicht, den sie geschrieben hat. Sie lässt diese Spur los, die dann Von Hand bewegt zeigt. Das Ausklapp-Menü Wie lange ein Handeingriff gilt im Einstellungen-Popup hat zwei Möglichkeiten:

- **Bis zum nächsten Keyframe-Segment** (die Anfangseinstellung): Die Spur übernimmt wieder, wenn die Abspielposition in ein anderes Segment kommt oder nach einem Suchen.
- **Bis ich ihn freigebe:** Die Spur bleibt deine, bis du Freigeben an der Spur oder Handeingriffe freigeben in der Werkzeugleiste oder im Menü drückst.

Schreiben mehrere Dinge in einem Bild dieselbe Steuerung, gewinnt, was du von Hand bewegst. Danach kommen die Schreibvorgänge in dieser Reihenfolge, und der spätere gewinnt: die Zeitleiste, dann die Ereignisregeln, dann die DJ-Show. Eine Regel überspringt eine Steuerung, solange eine nicht stummgeschaltete Spur sie hält, und das bleibt nach Stopp wahr, solange die Zeitleiste an ist. Auch die Regeln und die DJ-Show lassen eine Steuerung in Ruhe, die du von Hand bewegt hast, bis du sie zurückgibst (die DJ-Show nimmt sie auch wieder, wenn der nächste Song startet). Deine Handbewegung wird nie als Keyframe aufgenommen.

## Rückgängig und Wiederherstellen {#timeline-undo}

Änderungen an Spuren, Keyframes und Cues sind ein Verlauf mit 64 Schritten, höchstens 8 MiB, mit eigenen Knöpfen Rückgängig und Wiederherstellen. Zwei Dinge sind gut zu wissen:

- Ein Rückgängig der Zeitleiste stellt die Cue-Liste so her, wie sie bei diesem Schritt war. Cue-Änderungen in der Tabelle unter Einstellungen, Sync sind keine Schritte dieses Verlaufs, aber ein Rückgängig der Zeitleiste kann über sie zurückgehen.
- Ein Wert, den eine Spur in einen Layer oder einen Effekt schreibt, ist kein Schritt im Rückgängig-Verlauf der Komposition. Bei Effekt-Einstellungen lässt Rückgängig außerdem einen Wert in Ruhe, den eine Spur seither bewegt hat.

## Speichern {#timeline-save}

Spuren und die Schleife werden in `timeline.json` im Datenordner gespeichert, getrennt von Presets und von `cues.json`. Einstellungen des Fensters, etwa was passiert, wenn der Timecode verloren geht, liegen in seinem Einstellungen-Popup und in `settings.json` als `timelineEnabled`, `timelineSource`, `timelineLost` und `timelineOverride`. Einzelheiten, Grenzen und was nicht getestet wurde stehen in docs/TIMELINE.md des Projekts.

Das Speichern wartet eine halbe Sekunde nach der letzten Änderung, schreibt `timeline.json.tmp` und benennt es um, ein Absturz lässt also die alte Datei heil. Das Programm speichert auch beim Schließen. Eine Datei, die nicht gelesen werden kann, oder eine mit einer Version über 1 von einem neueren Programm wird nach `timeline.json.damaged` kopiert, das Protokoll sagt es, und die Zeitleiste startet leer. Das Lesen ist streng: höchstens 4 MiB, 32 Spuren, 2048 und 16.384 Keyframes, Zeiten von 0 bis 86.400 Sekunden, Werte auf 0 bis 1 begrenzt, und eine zweite Spur für dieselbe Steuerung und Einträge des falschen Typs werden übersprungen. Presets tragen die Zeitleiste nicht, ein Look zu laden ändert also keine Spuren. Ein Show-Paket kann sie tragen, wenn du Zeitleiste mitpacken anhakst, und der Import ersetzt deine nur mit Auch meine Zeitleiste ersetzen, nach dem nächsten Start. Siehe [Show-Pakete](#presets/show-packages).

## Grenzen, Kosten und was nicht ausprobiert wurde {#timeline-limits}

Bei ausgeschalteter Zeitleiste kostet sie eine Prüfung eines Merkers pro Bild. Die größte Zeitleiste (32 Spuren mit je 512 Keyframes, 64 Cues, läuft) brauchte auf dem Build-Rechner mit einem Ersatz für das Programm 5,6 bis 6,2 Mikrosekunden pro Bild. Das echte Lesen und Schreiben über das Steuerungssystem wurde nicht einzeln gemessen.

Nicht gebaut und wartet auf die Entscheidung des Maintainers: Steuerungen für die Zeitleiste selbst (Abspielen, Pause, Stopp und Suchen per OSC, MIDI oder Webseite), benannte Zeitleisten-Dateien und der Export einer einzelnen Zeitleiste, Handbewegungen in Spuren aufnehmen, Keyframes in Beats statt in Sekunden und das Automatisieren der Regler eines Shader-Clips, die noch keine Steuerungs-ID haben. Die vier Regler eines ISF-Filters lassen sich automatisieren.

Nicht ausprobiert: eine echte Grafikkarte (jeder Lauf nutzte den Software-Renderer), Windows zur Laufzeit, echte LTC- oder MTC-Quellen, eine DAW, ein Timecode-Generator, VRChat oder ein Projektor und eine Show über Stunden mit laufender Zeitleiste. Das Fenster wurde mit Skript-Eingaben auf einem Software-Renderer bedient (Abspielen, Pause und Stopp, Keyframes setzen und ziehen, Rückgängig und Wiederherstellen, Löschen, einen Cue verschieben, die Auswahlen, die Rechtsklick-Menüs, Zoom und das Markieren der Schleife), aber nicht von Hand auf einem echten Bildschirm. Das Einstellungen-Popup, die Freigeben-Knöpfe, die Zähler, die Bildlaufleiste und das Verschieben der Ansicht wurden gar nicht bedient. Die Tasten wurden durch Lesen des Codes und mit Tabellentests geprüft und nicht durch Drücken, mit einer anderen Tastaturbelegung oder unter Windows.

## Show-Notizen {#show-notes}

Zeitleiste, Show-Notizen... öffnet ein Textfenster für die Komposition. Schreib den Ablauf auf, die Namen der DJs, Cues für das Lichtpult oder alles, was du nicht vergessen darfst. Die Notizen werden mit der Komposition gespeichert und kommen beim Laden zurück, sie reisen also mit einem Show-Paket.

Das Fenster zählt die Zeichen, und Leeren macht es leer. Eine Notiz darf bis zu 64 KiB lang sein, das ist weit mehr als ein paar Seiten Text.

## Clip-Uhr {#clip-clock}

Zeitleiste, Clip-Uhr... öffnet eine große Uhr für einen Layer, die man während einer Show auch aus der Entfernung lesen kann. Sie zeigt den Namen des Clips, die gespielte Zeit in großen Ziffern und einen Balken für die ganze Länge. Darunter stehen die Länge des Clips und die Uhrzeit.

- Die Liste oben wählt den Layer: Ausgewählte Ebene folgt dem Layer, den du in der Leiste ausgewählt hast, oder wähl Ebene 1 bis 4, um einen festzuhalten.
- Restzeit zeigt stattdessen die verbleibende Zeit, mit einem Minus. In den letzten 10 Sekunden werden die Ziffern rot.
- Ein Clip ohne feste Länge, etwa ein Shader oder eine Kamera, zeigt die Zeit seit seinem Start.
- Die Uhr folgt den In- und Out-Punkten und dem Tempo des Clips, auch wenn er rückwärts spielt.

## Ereignis-Automatik {#timeline-events}

Mit der Ereignis-Automatik reagieren Regeln auf etwas, das passiert, und bewegen dann eine Steuerung. Wenn der Kick ein Makro über die Hälfte drückt, schaltest du zwei Beats später einen Layer aus. Bei jedem vierten Takt löst du den Trigger für das nächste Deck aus. Wenn der Timecode verloren geht, setzt du den Master-Pegel auf einen sicheren Wert. Die Regeln bewegen dieselben Steuerungen wie MIDI, OSC, die Webseite und die Show-Zeitleiste, sie können also alles bewegen, was jene bewegen können. Sie sind aus, bis du sie einschaltest, und eine Show, die sie nicht benutzt, ist dieselbe Show wie vorher.

Du öffnest sie mit Zeitleiste, Ereignis-Automatik.... Das Fenster hat den Modus, den Status mit seinen Zählern, die Regeln und ein Protokoll.

**Modus.** Das Ausklapp-Menü Regeln ausführen hat drei Möglichkeiten. Aus tut nichts. Probelauf folgt den Regeln und listet nur auf, was sie täten, und es wird nichts bewegt. Live bewegt die Steuerungen. Probiere eine neue Regel zuerst im Probelauf aus und schau dir die Zähler und das Protokoll an. Der Modus wird gemerkt, ein Programm, das in Live geschlossen wurde, startet also wieder in Live.

**Die Regeln sind eine Kette aus Nodes.** Node hinzufügen... fügt einen hinzu, Diesen Node entfernen nimmt einen weg, und jeder Node hat einen oder zwei Eingänge, die die Nodes davor nennen. Das Ausklapp-Menü für den Eingang bietet nur Nodes an, die keine Schleife ergeben. Ein Node ist einer von diesen:
- **Ereignis** beginnt eine Kette. Eine Steuerung ändert sich (wähle die Steuerung; die Quelle kann Jeder, Von Hand oder Aus der Zeitleiste sein), jeder Beat, jeder Takt, ein Beat aus dem Audio, ein Zeitsprung, Timecode gefunden, Timecode verloren oder die Regeln starten. Kürzester Abstand (Sekunden) fasst Ereignisse zusammen, die schneller kommen, und der neueste Wert bleibt; ein Controller, der Hunderte Werte pro Sekunde schickt, ergibt also nur wenige Ereignisse.
- **Vergleichen** gibt ein Ereignis weiter, wenn sein Wert größer als, mindestens, kleiner als, höchstens, gleich oder ungleich einer Zahl ist.
- **Bedingung** verknüpft zwei Schalter mit und, oder, genau einer, oder dreht einen Schalter um (nicht). Sie löst aus, wenn sich ihr Ergebnis ändert.
- **Verzögerung** gibt ein Ereignis später weiter, nach einigen Sekunden oder Beats. Beats folgen dem Tempo und stehen still, solange die Uhr pausiert; Sekunden laufen weiter. Ein Zeitsprung verwirft wartende Ereignisse.
- **Gate** lässt Ereignisse nur durch, solange ein Schalter an ist, oder nur, solange er aus ist.
- **Zustand** merkt sich etwas: Ein Speicher bleibt an, bis er zurückgesetzt wird, ein Umschalter kippt bei jedem Ereignis, und ein Zähler löst bei jedem n-ten Ereignis aus (2 bis 64). Zurücksetzen ist optional.
- **Aktion** bewegt eine Steuerung: Wert setzen, Wert weitergeben oder Umschalten bei einem Schalter, und bei einem Trigger löst sie ihn aus. Läuft sagt, ob sie bei Ereignissen mit einem Wert ab einer Hälfte, bei den übrigen oder immer läuft. Eine Regel darf das Tempo nicht bewegen.

**Wer gewinnt.** Was du von Hand bewegst, gewinnt, dann die Show-Zeitleiste, dann die Regeln. Eine Regel schreibt nicht auf eine Steuerung, solange eine Spur der Zeitleiste sie hält (Von der Zeitleiste blockiert), und wenn du eine Steuerung bewegst, die eine Regel bewegt hat, bleibt die Regel davon weg (Von Handbewegung blockiert), bis du Steuerungen zurückgeben drückst. Eine Regel, die den Wert schreiben würde, den eine Steuerung schon hat, tut nichts (Schon auf dem Wert). Was eine Regel selbst schreibt, löst nie ein Ereignis aus, eine Regel startet sich also nicht direkt selbst.

**Grenzen und der Stopp.** Ein Graph hat bis zu 64 Nodes und Ketten bis zu 16 Nodes tief. Pro Bild ändern sich höchstens 16 Steuerungen, höchstens 256 verzögerte Ereignisse warten, und Ereignisse passieren eine Grenze von 400 pro Sekunde. Was wegen einer Grenze verworfen wird, wird unter Wegen Limits verworfen gezählt. Hält das zwei Sekunden an, stoppen die Regeln: Der Zustand zeigt Gestoppt: zu viele Ereignisse, eine Zeile in der Protokolldatei sagt es, es wird nichts mehr geschrieben, und das Fenster bietet Neu starten an. Sieh ins Protokoll, beseitige die Ursache (oft zwei Regeln, die sich gegenseitig füttern) und starte sie neu. Eine Regel mit einer Schleife, einem fehlenden Eingang oder einer Steuerung, die es nicht gibt, läuft nicht, und die Fehlerliste nennt den Node.

**Die Debug-Ansicht.** Der Status zeigt den Zustand, die Zähler, wie viele Verzögerungen warten und wie viele Steuerungen deiner Hand überlassen sind. Unter jedem Node zeigt die Tabelle den letzten Wert, wie lange das her ist und wie oft er ausgelöst hat. Das Protokoll listet die letzten Ereignisse, Aktionen und Verwürfe; Protokoll leeren leert es.

**Netzwerk-Sync und Zeitleiste.** Ein PC, der einem anderen PC folgt, pausiert seine eigenen Regeln und startet sie wieder, wenn der Sync endet, genau wie bei der Zeitleiste. Ein Sprung des Timecodes oder der Beat-Uhr leert die Verzögerungen und löst die Zeitsprung-Ereignisse einmal aus.

**Speichern.** Die Regeln werden in `events.json` im Datenordner gespeichert, wenn du sie änderst. Eine Datei, die nicht gelesen werden kann, bleibt als `events.json.damaged` erhalten, und das Programm startet ohne Regeln. Die Regeln gehören nicht zu Presets oder Show-Paketen. Einzelheiten, die Grenzen, die Messungen und was nicht getestet wurde stehen in docs/adr/0066 des Projekts.

Das Ereignis-Fenster hat eine Liste und eine Zeichenfläche für dieselben Regeln. Die Zeichenfläche zeigt die Nodes mit ihren Verbindungen, mit Suche, Kommentaren, Rahmenauswahl, Kopieren, Ausschneiden, Einfügen, Nodes anordnen und Alles anzeigen, und markiert einen Node rot oder gelb, wenn die Prüfung des Graphen ein Problem findet. Das Anordnen der Nodes startet einen laufenden Graphen nicht neu.

## DJ-Show-Automation {#timeline-dj-show}

Die DJ-Show-Automation folgt einem DJ-Set mit Szenen und Cues. Jedem Song gibst du einen Auslöser, den du selbst wählst, und jeder Song hat ein Cue-Set: eine Liste von Steuerungen, die auf bestimmten Beats bewegt werden, abgespielt auf der Beat-Clock ab dem Start des Songs. Sie bewegt dieselben Steuerungen wie MIDI, OSC, die Webseite, die Show-Zeitleiste und die Ereignisregeln und braucht deshalb keine eigene Engine. Sie ist aus, bis du sie einschaltest, und eine Show, die sie nicht benutzt, ist dieselbe Show wie vorher.

Du öffnest sie mit Zeitleiste, DJ-Show-Automation.... Das Fenster hat drei Reiter: Live, Sets und Protokoll.

**Sie erkennt keine Titel.** NyrexVJ weiß nicht, welcher Titel läuft. Pro DJ Link liefert nur die Beats und das Tempo, nie einen Titel oder einen Track, und StageLinq (das NyrexVJ nur auflisten kann, siehe Kapitel Sync) und Rekordbox liefern in dieser Version nichts. Ein Song startet, wenn du seinen Knopf drückst, wenn sein Auslöser eintrifft oder wenn der Timecode in seinem Fenster liegt, nie weil ein Tempo ähnlich aussieht. Das Tempo, das du für einen Song eintragen kannst, wird neben dem Live-Tempo als Hinweis gezeigt (passt, passt bei halber oder doppelter Geschwindigkeit, weicht ab) und wählt nie etwas aus.

**Modus.** Show laufen lassen hat drei Möglichkeiten. Aus tut nichts. Probelauf folgt der Show und listet nur auf, was passieren würde, nichts wird bewegt. Live bewegt die Steuerungen. Probiere ein neues Set zuerst im Probelauf und sieh dir den Reiter Live und das Protokoll an. Der Modus und das gewählte Set werden gemerkt, ein in Live geschlossenes Programm startet also wieder in Live.

**Sets und Songs.** Auf dem Reiter Sets legt Neues Set ein Set an. Ein Set enthält bis zu 64 Songs, 32 Cue-Sets und 16 Befehle. Ein Song hat einen Namen, ein Cue-Set, einen optionalen Tempo-Hinweis und bis zu vier Auslöser. Die Prüfungen unter den Editoren nennen jedes Problem: ein Song ohne Auslöser (nur die Knöpfe können ihn starten), zwei Songs mit demselben Auslöser, ein Cue-Set, das es nicht gibt oder das keine Cues hat, ein Cue auf einer Steuerung, die es nicht gibt oder die nicht benutzt werden darf, und ein leeres Timecode-Fenster. Löschen fragt vorher nach. Ein Set lässt sich in eine Datei exportieren und wieder importieren; ein Import wird unter einem freien Namen hinzugefügt und nie eingeschaltet.

**Auslöser.** Ein Auslöser ist eine MIDI-Note, ein Programmwechsel oder ein Controller (ein Controller zählt ab dem Wert 64) auf einem Kanal oder auf jedem Kanal, eine OSC-Adresse (eine Nachricht mit dem Wert 0 tut nichts) oder ein Timecode-Fenster in Sekunden. MIDI- oder OSC-Nachricht lernen wartet auf die nächste Nachricht deines Controllers und trägt den Auslöser ein. Auch ein Befehl ist ein eigener Auslöser, zum Beispiel ein Pedal für den nächsten Song. Lernen geht auch, solange der Modus Aus ist.

**Cue-Sets.** Ein Cue ist ein Beat, eine Steuerung und ein Wert. Cue bei diesem Beat hinzufügen fügt einen hinzu, die Steuerung wählst du aus derselben Liste wie auf der Seite Steuerung. Cues werden in der Reihenfolge ihres Beats abgespielt, gezählt ab dem Start des Songs. Ein Cue auf einem Schalter schaltet ab der Hälfte ein, ein Trigger wird ausgelöst. Ein Cue darf das Tempo nicht bewegen: Tempo, Tap-Tempo und Resync lassen sich nicht wählen, und ein Set, das eines enthält, wird abgelehnt.

**Einen Song starten.** Mit Am nächsten Takt wartet ein Song auf den nächsten Taktstrich der Beat-Clock, und seine Beats zählen von dort an. Ist die Beat-Clock nicht nutzbar (pausiert, verloren, noch am Suchen oder Einrasten) oder dauert das Warten länger als eine Grenze von höchstens 30 Sekunden, startet der Song sofort, und der Zähler Songs ohne Taktstrich gestartet steigt. Mit Sofort startet er in dem Moment, in dem er gewählt wird. Den Song zu wählen, der schon läuft, tut nichts, ein prellendes Pedal startet ihn also nicht neu; dafür gibt es den Befehl Song neu starten. Ein anderer Song, der innerhalb einer halben Sekunde nach der letzten Wahl gewählt wird, wird ignoriert.

**Clips und Spalten genau auf dem Beat starten.** Ein Clip oder eine Spalte, die du von Hand startest, wartet auf den nächsten Beat oder Takt der Start-Quantisierung. Ein Cue soll auf seinem eigenen Beat landen, deshalb startet er den Clip mit dieser Option (am Anfang an) sofort, auf dem Beat. Ist sie aus, folgt ein Cue der Start-Quantisierung wie deine Hand und kann bis zu einen Takt später landen.

**Befehle.** Nächster Song, Vorheriger Song, Song neu starten, Halten (die Show schreibt nichts mehr und überspringt die Cues, die fällig werden), Fortsetzen (die Show schreibt wieder), Handbewegungen zurückgeben, Nur manuell (Songs starten nur über die Knöpfe und Befehle, nicht über Auslöser oder den Timecode) und Wieder automatisch. Jeder lässt sich an eine MIDI-Note, einen Programmwechsel, einen Controller oder eine OSC-Nachricht binden, und jeder hat einen Knopf auf dem Reiter Live.

**Was du von Hand bewegst, gewinnt.** Bewegst du eine Steuerung, die die Show bewegt hat (MIDI, OSC, die Webseite oder die Oberfläche), lässt die Show diese Steuerung in Ruhe und zählt Handbewegung bemerkt. Sie bewegt sie wieder, wenn du Handbewegungen zurückgeben drückst oder wenn der nächste Song startet, außer Handbewegungen über Songs hinweg behalten, bis du sie zurückgibst ist an. Ein Trigger-Cue wird dadurch nie blockiert.

**Wenn die Beat-Clock weg ist.** Geht die Beat-Quelle verloren, die eingerastet war, laufen die Cues eine Zeit lang auf der freien Uhr weiter, die du einstellst: Anhalten, wenn die Clock weg ist (am Anfang 20 Sekunden, 0 bis 300). Danach zeigt der Status Angehalten: die Clock ist weg, nichts wird geschrieben, und die Cues, die fällig werden, werden übersprungen und nie verspätet abgespielt. Ohne die Clock weitermachen übernimmt die freie Uhr. Kommt die Clock zurück, richtet die Show ihre Position neu aus und macht ohne einen Stoß verspäteter Cues weiter. Eine Clock, die zwei Sekunden lang vom DJ-Beat abweicht, zeigt eine Warnung und ändert nichts. Ein PC, der in der Netzwerk-Synchronisation einem anderen folgt, hält die Show an, wie die Zeitleiste und die Ereignisregeln.

**Sprünge.** Springt die Beat-Clock oder springt der DJ weit in einen Titel, sodass in einem Bild mehr als eine halbe Sekunde Musik vergeht, werden die Cues dazwischen übersprungen und unter Nach einem Sprung übersprungene Cues gezählt, und ein Sprung zurück spielt sie ab dort wieder ab. Nichts wird als Stoß abgespielt: Höchstens 16 Cues lösen in einem Bild aus.

**Das Protokoll.** Der Reiter Protokoll zeigt die Zähler und was die Show getan hat, das Neueste zuerst: gewählte und gestartete Songs, ausgeführte Cues, Cues im Probelauf, übersprungene, abgelehnte oder von einer Hand blockierte, Sprünge, die Clock verloren und zurück und die Zeit, die das Fenster zum Zeichnen braucht. Nach dem Schließen des Programms bleibt nichts erhalten.

**Speichern.** Die Sets werden eine halbe Sekunde nach einer Änderung in `djshow.json` im Datenordner gespeichert und wenn das Programm schließt. Eine Datei, die nicht gelesen werden kann, bleibt als `djshow.json.damaged` erhalten, und das Programm startet ohne Sets. Die Sets sind nicht Teil von Presets oder Show-Paketen. Die Kommandozeilenprüfung `NyrexVJ --djshow-selftest` lässt die Show mit der echten Engine und einer simulierten Clock laufen. Einzelheiten, die Grenzen, die Messungen und was nicht getestet wurde stehen in docs/adr/0070 des Projekts.

# Mehr Kontrolle für große Shows {#show-tools}

Dieses Kapitel sammelt die Werkzeuge der Version 0.126.0, die bei größeren Shows helfen: Spuren in der Timeline, Tracktitel für die DJ-Show, genaueres Mischen, mehr Arten, Clips zu starten, und mehr Arten, sie zu steuern.

## Spuren und Blöcke in der Timeline {#tracks}

Neben den Spuren für Keyframes hat die Show-Timeline Spuren wie ein kleines Videoschnittprogramm. Spur hinzufügen in der Werkzeugleiste legt eine Clip-Spur, eine Effekt-Spur oder eine Spalten-Spur an. Ein Doppelklick auf eine leere Stelle einer Spur oder ein Rechtsklick dort öffnet eine Liste zur Auswahl; der Block erscheint an dieser Zeit.

- Ein **Clip-Block** spielt einen Clip der Bibliothek auf dem Layer seiner Spur, solange der Abspielkopf in ihm steht, ohne ihn in eine Zelle zu legen. Der Clip nutzt eine freie Spalte außerhalb des sichtbaren Rasters und verschwindet am Ende des Blocks wieder. So kann ein Countdown oder ein Intro die Show eröffnen, ohne eine Zelle zu belegen.
- Ein **Effekt-Block** legt einen Effekt in einen freien Platz eines Layers oder des Masters (Layer 0 ist der Master), solange er dauert. Einblenden und Ausblenden lassen ihn weich kommen und gehen.
- Ein **Spalten-Block** startet an seinem Anfang eine Spalte des Decks.

Zieh einen Block, um ihn zu verschieben, und seine linke oder rechte Kante, um ihn kürzer oder länger zu machen. Er rastet am Lineal, am Abspielkopf und an den Kanten anderer Blöcke ein; halte Alt, um ihn frei zu bewegen. Blöcke einer Spur überlappen sich nie. Das Rechtsklick-Menü eines Blocks setzt Name und Farbe (zehn Farben oder jede Farbe), Am Abspielkopf teilen, Dahinter duplizieren und Block löschen; auch Entf löscht den gewählten Block. Das Auge einer Spur schaltet sie aus, das Schloss hält ihre Blöcke fest, und ein Klick auf den Namen einer Spur benennt sie um, ändert ihren Layer oder löscht sie. Clips und Effekte, die ein Block eingesetzt hat, werden nicht mit der Show gespeichert und landen nicht im Rückgängig-Verlauf. Die Spuren werden in der Timeline-Datei gespeichert.

## Songs nach Tracktitel starten {#dj-titles}

Ein Song der DJ-Show kann starten, wenn der Titel des laufenden Tracks einen Text enthält: Tipp unter den Auslösern des Songs einen Teil des Titels ein und klick Titel-Auslöser hinzufügen. Groß- und Kleinschreibung sind egal. Der Titel kommt aus zwei Quellen, die im DJ-Show-Fenster unter Tracktitel stehen:

- eine Textdatei: viele Now-Playing-Tools für DJ-Software schreiben den aktuellen Track in eine Datei; NyrexVJ liest ihre erste Zeile einmal pro Sekunde;
- OSC: eine Nachricht an `/nyrexvj/dj/title` mit einem Text-Argument.

NyrexVJ liest keine Titel von Denon-Geräten über StageLinq, weil sich das nicht mit einem echten Gerät ausprobieren ließ.

## Komposition mit 16 Bit pro Kanal {#deep-compose}

Einstellungen, Farbe, Komposition mit 16 Bit pro Kanal mischt Layer, Gruppen, die A/B-Busse, die Decks und die Überblendungen in 16-Bit-Float-Bildern statt in 8 Bit. Weiche Blenden und dunkle Verläufe zeigen dann weniger Stufen. Das fertige Bild für die Ausgänge bleibt 8 Bit. Diese Bilder brauchen doppelt so viel Grafikspeicher. Lineares Licht (siehe [Layer in linearem Licht](#color/color-linear)) ist davon getrennt und kann gleichzeitig an sein.

## Wo ein Clip spielt und Clips, die weiterlaufen {#clip-target}

Spielt auf im Trigger-Fenster legt fest, wo ein Clip spielt: Eigene Ebene spielt ihn dort, wo er liegt, Gewählte Ebene und Erste freie Ebene legen eine Kopie in eine leere Zelle dieses Layers, solange er spielt, was gut zu Piano passt. Hat dieser Layer keine leere Zelle, spielt der Clip auf seinem eigenen Layer. Beim Deckwechsel weiterspielen lässt einen Clip an derselben Stelle auf demselben Layer des neuen Decks weiterlaufen, wenn das Deck wechselt.

## Cue-Punkte {#cue-points}

Ein Video-Clip hat unter seinem Abspielkopf acht Cue-Punkte. Ein leerer wird mit einem Klick an die aktuelle Stelle gesetzt; ein gesetzter springt dorthin, sein Rechtsklick-Menü verschiebt oder entfernt ihn. MIDI, OSC und DMX erreichen sie als Ebene, Cue-Punkt 1 bis 8 und als Gewählte Ebene, Cue-Punkt 1 bis 8.

## Clips, die dem Timecode folgen {#clip-timecode}

Timecode folgen im Abspielkopf eines Clips lässt den Clip an die Stelle springen, die zum Timecode passt, und von dort weiterspielen. Timecode 1 ist der Timecode des Sync-Fensters (LTC, MTC oder Netzwerk), Timecode 2 ein zweiter LTC-Eingang, der nur diese Clips steuert. Beginnt bei Timecode legt fest, wo der Clip anfängt, Jetzt nimmt den gerade laufenden Timecode, und Verzögerung in Bildern gleicht einen Beamer oder LED-Prozessor aus.

## Der Spalten-Autopilot {#column-pilot}

Das Trigger-Fenster hat einen Spalten-Autopiloten, der die Spalten nacheinander auf allen Layern startet, wie ein Spaltenauslöser. Wechseln nach legt die Zeit in Beats oder Takten fest oder wartet, bis ein Clip der Spalte einmal gelaufen ist (längster, kürzester, oberster oder unterster Clip). Die Reihenfolge ist vorwärts, rückwärts, zufällig oder zufällig mit jeder Spalte einmal; Nach der letzten Spalte von vorn beginnen wiederholt. Jede Layer-Gruppe kann einen eigenen Autopiloten haben, der nur ihre Layer spielt.

## Monitore {#monitors}

Fenster, Monitore öffnet bis zu vier kleine Vorschaufenster. Jedes zeigt die Komposition, den gewählten Clip, Seite A oder B, den Crossfader-Mix, einen Layer oder eine Layer-Gruppe.

## MIDI-Modi und Rückmeldefarben {#midi-modes}

Jede MIDI-Zuordnung hat einen Modus: Automatisch (Drehregler setzen den Wert, Tasten drücken), Umschalten, Halten, Wert setzen, Endlosregler für relative Encoder und Durchschalten, bei dem jeder Druck das nächste von mehreren Zielen startet. Anschlagstärke nutzen skaliert den Wert danach, wie fest du anschlägst. Die Rückmeldefarben für die Lichter des Controllers (leer, geladen, spielt) lassen sich je Zuordnung setzen. Alle Geräte lässt eine Zuordnung auf jeden MIDI-Eingang hören.

## Tasten auf Reglern {#keys}

Einstellungen, Steuerung, Tasten auf Reglern legt eine Taste der Computertastatur auf einen beliebigen Regler. Drücken, Umschalten und Halten wirken wie bei einem MIDI-Controller; Maus X und Maus Y bewegen den Regler mit der Maus, solange die Taste gehalten wird.

## Animationen auf jedem Regler {#animations}

Fenster, Animationen animiert jeden Regler: Deckkraft, Tempo, Farbe, Transformation, Schalter, den Crossfader und mehr. Eine Animation funktioniert wie die Animation eines Effektwerts (siehe [Effekte](#effects)): eine Quelle, ein Bereich, eine Kurve und eine Abspielart. Phasen-Sperre hält sie am Beat-Raster. Sie schreibt den Regler in jedem Bild, wie eine Hand am Knopf.

## Knöpfe für Gruppen und Clips {#knob-scopes}

Ein Knopf kann zum Projekt, einem Deck, einem Layer, dem Master, einer Layer-Gruppe oder einem Clip gehören. Gruppen- und Clip-Knöpfe erscheinen auch oben in dieser Gruppe oder diesem Clip.

## Effektketten kopieren {#copy-chains}

Effekte kopieren über einer Effektreihe kopiert alle Effekte dieser Kette mit Werten, Namen, Farben und Animationen. Effekte einfügen ersetzt damit die Effekte eines anderen Layers, einer Gruppe oder des Masters, Effekte hinzufügen setzt sie in die freien Plätze.

## Der Effekt Text und zehn weitere Effekte {#more-effects}

Der Effekt Text schreibt einen Text über das Bild. Ein | beginnt eine neue Zeile; Größe, Position und Farbe sind die vier Werte. Zehn weitere Effekte kamen dazu: Audio Bloom, Beat Drops, Eclipse Ring, Snake Slices, Frame Slices, Melt, Spike Sphere, Bit Crush, Meltdown und Block Blur. Es gibt jetzt 114 Effekte.

## Ausgänge: Einrasten, Keys und Ecken {#output-tools}

Der Ausgabe-Editor rastet Punkte an einem Raster und an anderen Slices ein, kann mehrere Maskenpunkte mit einem Rahmen wählen und mit den Pfeiltasten verschieben oder mit Entf entfernen, zeigt die Ecken als Zahlen und kann die Ecken aus dem Eingabebereich oder den Eingabebereich aus den Ecken übernehmen. Schwarzer Hintergrund lässt einen Slice verdecken, was darunter liegt, auch wo sein Bild durchsichtig ist; Ist Key versteckt den Slice und nutzt sein Bild als Maske für die Slices darunter.

## DMX: Farbkanäle, Bereiche und ArtPoll {#dmx-more}

Geräteprofile kennen Kanäle für Cyan, Magenta, Gelb, Amber und Helligkeit und ein Gamma für die Farbkanäle. Der DMX-Eingang hat je Zuordnung einen eigenen Bereich. NyrexVJ antwortet auf ArtPoll, Lichtpulte finden es also im Netzwerk.

## NDI-Kameras {#ptz}

Eine NDI-Quelle, die Kamerasteuerung anbietet, zeigt im Live-Fenster Kamerasteuerung (PTZ): Schwenken, Neigen, Zoom, Fokus mit Autofokus und Positionen, die du mit einem Rechtsklick speicherst.

## Nur den Ton aufnehmen {#sound-only}

Nur den Ton aufnehmen im Aufnahme-Fenster schreibt den Ton, der zum Rekorder geht, ohne Bild in eine WAV-Datei. Die Tonquelle wählst du unter Audio.

## Standardwerte und kleine Helfer {#defaults}

Einstellungen, Allgemein, Standardwerte legt den Schleifenmodus und den Startmodus fest, den jeder Clip in einer leeren Zelle bekommt, und den Mischmodus jedes neuen Layers. Auf derselben Seite steht, wie stark die Tempo-Nudge-Knöpfe das Tempo ändern. Layer können Namen haben (ein # wird zur Layer-Nummer), Farben und lassen sich einklappen. Zehn eingebaute Farblooks (LUTs mit NyrexVJ und einem Namen, etwa NyrexVJ Warm) stehen vom ersten Start an in der LUT-Liste.

## Vorschaubilder, REST und eine eigene Webseite {#web-more}

Die REST-API liefert das Vorschaubild eines Clips unter `GET /api/v1/clips/{n}/thumbnail` und importiert Dateien mit `POST /api/v1/clips/import`; MCP hat das Werkzeug import_files. Ein Ordner `web` im Datenordner mit einer `index.html` wird von der Weboberfläche unter `/custom/` ausgeliefert, für deine eigene Steuerseite.

## Grenzen {#show-tools-limits}

- Nichts davon wurde unter Windows, auf einer Grafikkarte oder mit echter Hardware ausprobiert: NDI-Kameras, ein zweiter LTC-Eingang, ein Lichtpult, das ArtPoll sendet, die Lichter eines MIDI-Controllers und die 16-Bit-Komposition auf einer GPU sind ungetestet.
- Clip-Blöcke und Effekt-Blöcke brauchen eine freie Spalte oder einen freien Effektplatz; gibt es keinen, tut der Block nichts.
- Ein Clip-Block hat keine Blende; nur Effekt-Blöcke blenden.

# Bühne: DMX, VRSL und VRChat {#stage}

## Was sie macht {#stage-what}

Einstellungen, Bühne macht aus jedem Regler Licht-Daten. Drei Teile arbeiten unabhängig voneinander. Art-Net sendet DMX-Kanäle über das Netzwerk, zum Beispiel an HNode, QLC+ oder ein Lichtpult. Der DMX-Streifen zeichnet dieselben Kanäle als Reihe grauer Blöcke ins Ausgabevideo, so wie VRSL DMX in einem Videostream liest. Die VRChat-Parameter senden Werte über OSC an deinen Avatar.

![Die Seite Bühne in den Einstellungen](settings-stage.webp)

## Ein erster Test {#stage-first}

Am Anfang ist hier nichts eingeschaltet. So siehst du auf kürzestem Weg einen Kanal ankommen:

1. Öffne Einstellungen, Bühne und setz das Häkchen bei Art-Net senden. Die Adresse steht am Anfang auf 127.0.0.1, was auf diesem Rechner bleibt. Tipp stattdessen die Adresse deines Nodes ein oder die des PCs, auf dem QLC+ läuft. Lass den Port auf 6454, Net auf 0, Erstes Universum auf 0 und Pakete pro Sekunde auf 30.
2. Drück Kanal hinzufügen. Die neue Zeile heißt Kanal 1, liegt auf Universum U1 und Kanal 1 und hat die Quelle Fest. Wähl Pegel, Kick oder ein Makro als Quelle.
3. Sieh unter die Art-Net-Einstellungen. Eine grüne Zeile sagt Sendet an und die Adresse, mit einem Paketzähler, der wächst. Eine rote Zeile ist ein Fehler, zum Beispiel eine Adresse, die nicht gültig ist.
4. Stell den Empfänger auf das passende Art-Net-Universum ein, mit den Anfangswerten ist das 0 (siehe Art-Net im Detail), und sieh dir Kanal 1 an.
5. Wähl das Testmuster Lauflicht, um einen Kanal durch Universum 1 laufen zu sehen, und Aus, um zurückzugehen.

## Kanäle {#channels}

Jede Kanalzeile hat einen Namen, ein Universum von 1 bis 4, einen Kanal von 1 bis 512 und eine Quelle. Die Quelle ist Fest, mit einem Wert, den du einstellst, oder eine Modulationsquelle: Bass, Mitten, Höhen, Pegel, Kick, ein LFO, ein Makro, Beat oder Takt. Zwei Zahlen legen den Wert bei Quelle 0 und bei Quelle 1 fest, und Invertieren kehrt ihn um. 16 Bit nutzt den gewählten Kanal und den nächsten. Du kannst bis zu 128 Kanäle anlegen. Ein Makro bewegt ein Licht genau wie einen Effekt.

Die Liste der Quellen ist Fest, Bass, Mitten, Höhen, Pegel, Kick, LFO 1 bis 4, Makro 1 bis 8, Beat und Takt. Eine Zeile rechnet ihren Wert so aus:

- **Quelle.** Die Quelle liefert eine Zahl von 0 bis 1. Bei Fest ist es der Wert, den du einstellst. Invertieren dreht sie vorher um.
- **Bereich.** Die beiden Zahlen legen fest, was die Zeile bei Quelle 0 und bei Quelle 1 sendet. Werte von 0,2 und 0,8 halten ein Licht zwischen 20 und 80 Prozent. Das Ergebnis von 0 bis 1 wird zu 0 bis 255.
- **16 Bit.** Der Wert wird auf 65.535 Stufen verteilt. Der gewählte Kanal bekommt das obere Byte und der nächste Kanal das untere, lass diesen also frei. Auf Kanal 512 wird 16 Bit wieder ausgeschaltet.
- **Andere Kanäle.** Ein Kanal ohne Zeile sendet 0. Eine neue Zeile nimmt den Kanal nach der letzten Zeile (nach einer 16-Bit-Zeile zwei weiter) und heißt Kanal mit ihrer Nummer. Ein Name darf 48 Zeichen lang sein.

Rechts neben jeder Zeile zeigt ein kleiner grauer Text den Block des Streifens, in dem der Kanal landet, als Spalte / Zeile für die gewählte Anordnung, oder einen Strich, wenn es keinen gibt.

## Art-Net {#artnet}

Art-Net senden schaltet den Ausgang ein. Stell die Adresse des Nodes, den Port, das Net und das Erste Universum ein. Universum 1 von NyrexVJ wird als erstes Art-Net-Universum gesendet, die nächsten folgen. Pakete pro Sekunde legt die Rate fest. NyrexVJ sendet nur und antwortet nicht auf Abfragen anderer Geräte.

## Art-Net im Detail {#artnet-details}

Das sind die Zahlen hinter den Einstellungen oben.

- **Universumsnummern.** Das Art-Net-Universum ist Net mal 256 plus Erstes Universum plus das Universum der Zeile minus 1. Mit den Anfangswerten geht Universum 1 von NyrexVJ als Art-Net-Universum 0 raus, Universum 2 als 1 und so weiter. Net geht von 0 bis 127 und Erstes Universum von 0 bis 251.
- **Was gesendet wird.** Ein ArtDmx-Paket mit 512 Kanälen pro Universum, mit laufender Sequenznummer, und nur für Universen, die eine Kanalzeile haben. Solange ein Testmuster läuft, werden alle vier Universen gesendet. Pakete pro Sekunde gehen von 1 bis 44 und stehen am Anfang auf 30.
- **Adresse und Port.** Eine IPv4-Adresse oder localhost, am Anfang 127.0.0.1, und ein Port von 1 bis 65535, am Anfang 6454. Unicast an einen Node ist die sichere Wahl. Eine Broadcast-Adresse wie 2.255.255.255 geht auch. Bei jeder Adresse außer 127.0.0.1 und localhost warnt die Seite, dass die Daten an eine andere Adresse gehen und du nur Adressen in einem Netzwerk nutzen sollst, dem du vertraust.
- **Abfragen.** Ein Node oder Programm, das Controller erst nach einer Poll-Antwort auflistet, listet NyrexVJ nicht auf, weil es ArtPoll nicht beantwortet. Die meisten Empfänger nehmen ArtDmx, das an ihre Adresse geht, trotzdem an, aber mit HNode wurde das nicht ausprobiert. Das Werkzeug unten kann einen eigenen ArtPoll senden, was nicht dasselbe ist wie Beantworten.
- **Grenzen.** Vier Universen mit 512 Kanälen und 128 Kanalzeilen. Für mehr Universen nimm das [LED-Pixel-Mapping](#stage/pixelmap), das bis zu 64 nutzen kann.

Das Senden geht nur in eine Richtung. Um NyrexVJ von einem Lichtpult oder QLC+ aus zu bewegen, siehe [DMX-Eingang](#control/dmx-in).

## sACN und ArtSync {#sacn}

Neben Art-Net kann NyrexVJ dieselben DMX-Kanäle als sACN (E1.31) senden, das viele Lichtpulte, Nodes und LED-Controller nutzen. Die Einstellungen stehen unter Einstellungen, Bühne, unter sACN-Ausgang (E1.31), unterhalb der Art-Net-Einstellungen.

- **sACN senden** schaltet es ein. Es nimmt die Paketrate von Art-Net und sendet alle vier Universen.
- **Multicast**, anfangs an, sendet jedes Universum an seine eigene Gruppenadresse `239.255.x.y`, wie der Standard es will, sodass jeder Empfänger im Netz, der auf dieses Universum hört, es bekommt. Schalte es aus, um alles an eine Adresse zu senden, eine IPv4-Adresse oder `localhost`.
- **Erstes Universum** ist das sACN-Universum, an das Universum 1 von NyrexVJ geht. Die nächsten folgen, mit 10 gehen die vier Universen also als 10 bis 13 hinaus.
- **Priorität** geht von 0 bis 200, 100 ist normal. Senden zwei Quellen dasselbe Universum, nimmt der Empfänger die mit der höheren Priorität.
- Die Zeile unter den Einstellungen sagt, wohin gesendet wird, und zählt die Pakete, oder sie meldet sACN ist aus.

sACN nutzt den UDP-Port 5568. Art-Net und sACN können gleichzeitig laufen.

**ArtSync.** ArtSync nach jedem Bild senden in den Art-Net-Einstellungen schickt nach den Universen jedes Bildes ein ArtSync-Paket. Empfänger, die ArtSync verstehen, warten darauf und zeigen dann alle Universen im selben Moment, ein Gerät über zwei Universen reißt also nicht. Empfänger, die ArtSync nicht kennen, übergehen es.

> Hinweis: Die Pakete werden von automatischen Tests Byte für Byte gegen die Standards geprüft. Mit echter Lichttechnik wurden sACN und ArtSync vor dieser Version nicht ausprobiert.

## Der Streifen im Video {#strip}

Streifen ins Video zeichnen legt einen Streifen aus 120 mal 13 Blöcken an den oberen oder unteren Rand des Ausgabebildes. Jeder Block zeigt einen Kanal als Grau, von Schwarz für 0 bis Weiß für 255. Mit Kanalanordnung wählst du, wie die Kanäle angeordnet werden. Bei 1920 x 1080 hat jeder Block genau 16 x 16 Pixel. Der Streifen überdeckt das Bild darunter, halte diesen Rand in deinen Visuals also frei.

## Anordnung und Größe des Streifens {#strip-layouts}

Die Kanalanordnung hat zwei Möglichkeiten, und Position legt den Streifen an den Oberen Rand oder den Unteren Rand:

- **Universen direkt hintereinander (512 Zellen).** Die Zelle eines Kanals ist (Universum - 1) x 512 + Kanal - 1. Der Streifen hat 1.560 Zellen, Universum 4 hat also nur Platz für 24 Kanäle.
- **40 Spalten pro Universum (520 Zellen).** Jedes Universum bekommt 40 Spalten mit 13 Blöcken: Universum 1 sind die Spalten 1 bis 40, Universum 2 die Spalten 41 bis 80 und Universum 3 die Spalten 81 bis 120, und Universum 4 passt nicht mehr. Ein Gerät mit 13 Kanälen (39 pro Universum) überschreitet hier nie eine Universumsgrenze. Diese Anordnung ist eine Annahme und nicht bestätigt.
- **Reihenfolge der Zellen.** In beiden Anordnungen laufen die Zellen zuerst eine Spalte hinunter. Zelle 0 ist Spalte 1 Zeile 1, Zelle 1 ist Spalte 1 Zeile 2 und Zelle 13 ist Spalte 2 Zeile 1.
- **Größe.** Der Streifen ist so breit wie das Ausgabebild und 13 durch 120 dieser Breite hoch, bei 1920 x 1080 also 1920 x 208 Pixel. Die Seite zeigt die Größe und warnt, wenn die Ausgabebreite kein Vielfaches von 120 ist, weil die Blöcke dann keine ganzen Pixel sind.
- **Wert.** Ein Block hält den DMX-Wert geteilt durch 255 als Grau. Es wird kein Gamma angewendet. Spout, NDI, die Vorschau und jedes Ausgabefenster tragen den Streifen.

Ein stark komprimierter Stream verschiebt Grauwerte ein wenig, halte die Bitrate also hoch. Um nur den Streifen in OBS zu nutzen, schneide die Spout-Aufnahme zu, zum Beispiel die unteren 872 Pixel eines 1920 x 1080 Bildes, wenn der Streifen oben liegt. Ein RGB-Modus und ein senkrechter Streifen sind nicht gebaut.

## VRChat-Parameter {#vrchat}

An VRChat senden schickt Werte über OSC an VRChat. Füge einen Parameter hinzu, tipp seinen Namen so ein, wie er im Avatar heißt, und wähl die Quelle. Updates pro Sekunde legt die Rate fest.

## VRChat im Detail {#vrchat-details}

- **Wohin es geht.** VRChat lauscht auf OSC an Port 9000 des PCs, auf dem es läuft. Adresse und Port der Seite stehen am Anfang auf 127.0.0.1 und 9000, was stimmt, wenn NyrexVJ auf demselben PC läuft. Schalte OSC in VRChat im Aktionsmenü unter Options, OSC, Enabled ein.
- **Typen.** Jede Zeile sendet `/avatar/parameters/` und ihren Namen. Float sendet 0 bis 1. Int sendet 0 bis 255, der Wert mal 255 gerundet. Bool sendet true ab 0,5.
- **Namen.** Buchstaben, Ziffern, `_`, `-` und `.`, höchstens 64 Zeichen, keine doppelten. Ein Name, der nicht gültig ist, zeigt Ungültiger Name in Rot. Eine neue Zeile heißt Nyrex1, Nyrex2 und so weiter und beginnt mit der Quelle Pegel. Es können 32 Parameter sein.
- **Wann gesendet wird.** Ein Wert geht raus, wenn er sich ändert (ein Float um mindestens 0,002), und alle Werte gehen einmal pro Sekunde zur Auffrischung raus. Updates pro Sekunde gehen von 1 bis 60 und stehen am Anfang auf 30.
- **Was VRChat tut.** VRChat entscheidet, welche Parameter eines Avatars bewegt werden dürfen und wie sie synchronisiert werden, und es ignoriert einen Namen, den der Avatar nicht hat. Der Reiter Übersicht des Werkzeugs zeigt den Wert, den jeder Parameter senden würde.

## Testmuster {#stage-test}

Die Testmuster überschreiben die Kanäle mit einem Signal auf Art-Net und im Streifen, bis du Aus wählst. Nutze sie, um die Verkabelung und die Welt zu prüfen, bevor du eine Show baust.

Die Auswahl in Einstellungen, Bühne ist Aus, Alle 255, Rampe und Lauflicht. Rampe geht von 0 bis 255 über die 512 Kanäle jedes Universums. Das Lauflicht lässt einen Kanal nach dem anderen in Universum 1 leuchten, 24 Kanäle pro Sekunde, eine Runde dauert also etwa 21 Sekunden. Solange ein Muster läuft, sagt die Seite, dass die Kanäle darunter ignoriert werden. Ein Muster wird nicht gespeichert und ist bei jedem Start aus.

> Warnung: Die Reihenfolge der Kanäle und Blöcke im Streifen folgt der öffentlichen VRSL-Beschreibung, wurde aber nicht an einer echten VRSL-Welt geprüft. Mit echten Art-Net-Nodes oder in VRChat wurde noch nichts ausprobiert. Teste alles vor einem Event.

## VRChat-Bühnenwerkzeug {#vrchat-toolkit}

Das Werkzeug ist ein Fenster mit fünf Reitern, das dir hilft, die Bühnen-Ausgabe von oben zu prüfen: was gerade gesendet wird, ob die Kanalzeilen Sinn ergeben, wo ein Kanal im Streifen landet, ob ein Node und VRChat antworten, und ein Ort, um deine Aufbauten als Profile aufzubewahren. Es fügt keine zweite Ausgabe hinzu: Art-Net, der Streifen und VRChat werden weiter von den Einstellungen auf dieser Seite gesendet, und das Werkzeug liest sie nur. Es ist beim Start geschlossen. Solange es geschlossen ist, öffnet es keine Netzwerkverbindung und tut nichts.

Öffne es mit Ausgabe, VRChat-Bühnenwerkzeug... oder mit dem Knopf auf dieser Seite.

**Übersicht.** Der Zustand von Art-Net, Streifen und VRChat mit Adresse, Paketen pro Sekunde und möglichen Fehlern, das Testmuster, falls eines läuft, eine Tabelle der vier Universen mit ihren Art-Net-Universumsnummern und eine Liste von Prüfungen. Die Prüfungen nennen zwei Zeilen, die denselben Kanal schreiben, eine 16-Bit-Zeile, die in eine andere Zeile hineinläuft, einen Kanal, der bei der gewählten Anordnung keinen Block im Streifen hat, eine Broadcast-Adresse, einen Port, der nicht der übliche ist, einen eingeschalteten Ausgang ohne etwas zu senden, einen Streifen, der nicht zur Breite der Ausgabe passt, ein Testmuster, das noch läuft, und ein Universum, das auch das LED-Pixel-Mapping schreibt. Die letzte Zeile ist immer der Hinweis, dass die Reihenfolge von Kanälen und Blöcken nicht an einer echten VRSL-Welt geprüft wurde. Unter VRChat-Parameter siehst du jeden Parameter mit dem Wert, den er jetzt senden würde, berechnet vom selben Code, der ihn sendet.

**Streifen.** Zeichnet den Streifen so, wie das Programm ihn aus deinen Kanalzeilen berechnet, einmal für Universen direkt hintereinander und einmal für 40 Spalten pro Universum, und markiert die Anordnung, die du benutzt. Blöcke mit Rand gehören zu einer Kanalzeile, eine blaue Linie zeigt, wo das nächste Universum beginnt, und wenn du mit der Maus über einen Block fährst, siehst du Spalte und Zeile, Universum und Kanal, den Wert und die Zeile. Die Tabelle unter den Bildern listet jede Zeile mit ihrem Block in beiden Anordnungen. Zeig auf eine Zeile, um sie hervorzuheben.

**Testmuster.** Die Muster aus Einstellungen, Bühne und drei weitere: Einzelkanal lässt einen Kanal eines Universums leuchten, Sektor die 13 Blöcke einer Spalte und Streifenecken die vier Eckblöcke. Für jede Einstellung zeigt der Reiter, welcher Block in beiden Anordnungen leuchten sollte. Zum Vergleich mit HNode wähle Einzelkanal, sende denselben Kanal aus HNode und sieh nach, welcher Block leuchtet. Weichen die Blöcke ab, probiere die andere Anordnung. Weichen beide ab, öffne ein Issue mit Bildern beider Streifen. Ein Muster wird nicht gespeichert und endet, wenn du Aus wählst. Solange eines läuft, werden alle vier Universen gesendet, wenn Art-Net an ist, und ein Muster, das du hier gestartet hast, endet, wenn du das Fenster schließt.

**Verbindung.** Alles hier läuft nur, wenn du seinen Knopf drückst, hört von selbst auf und sendet nichts anderes. Einen ArtPoll senden schickt ein einzelnes kleines Paket an die Adresse des Art-Net-Nodes, die du eingestellt hast (nie an eine Broadcast-Adresse, höchstens einmal alle zwei Sekunden), und wartet drei Sekunden auf Antworten. Ein Node, der antwortet, wird mit Namen, Adresse und den Art-Net-Universen gezeigt, die er ausgibt, und der Reiter sagt, welche deiner Universen er aufführt. Zuhören öffnet den Port, an den VRChat seine eigenen Werte schickt (am Anfang 9001), für 5 bis 60 Sekunden und zeigt den Avatar und die Parameter-Adressen, die es sieht; nur dieser Rechner wird angenommen, außer du setzt das Häkchen bei Auch von anderen Rechnern annehmen, und auf diesem Port kann nur ein Programm gleichzeitig zuhören. VRChat meldet nur Werte, die sich geändert haben, also wurde ein Name, den du nicht siehst, nicht unbedingt abgelehnt. Einmal senden schickt einen OSC-Wert an die VRChat-Adresse für den Parameternamen, den du tippst oder wählst; eine laufende VRChat-Ausgabe überschreibt ihn bei der nächsten Aktualisierung.

**Profile.** Ein Profil hält deine Kanalzeilen, die Streifenanordnung, das Art-Net-Net, das erste Universum und die Rate sowie die VRChat-Parameter und die Rate unter einem Namen fest, bis zu 32. Aktuelle Einstellungen als neues Profil speichern legt eines an, Mit aktuellen Einstellungen aktualisieren ersetzt das gewählte, Anwenden übernimmt es in die Einstellungen, und Umbenennen, Duplizieren und Löschen tun, was sie sagen (Löschen fragt vorher). Adressen und Ports im Profil behalten ist am Anfang aus: Dann lässt das Anwenden eines Profils deine Adressen in Ruhe. Das Anwenden schaltet Art-Net, den Streifen oder VRChat nie ein, und es schaltet Art-Net oder VRChat aus, wenn das Profil eine andere Adresse oder einen anderen Port mitbringt, damit nichts von selbst an einen neuen Ort zu senden beginnt. Auswahl exportieren schreibt ein Profil in eine Datei, und Importieren fügt eine Profildatei unter einem freien Namen zur Liste hinzu, ohne sie anzuwenden.

**Speichern.** Die Profile werden in `stageprofiles.json` im Datenordner gespeichert, wenn du sie änderst, und die Datei wird erst gelesen, wenn du das Fenster öffnest. Eine Datei, die nicht gelesen werden kann, bleibt als `stageprofiles.json.damaged` erhalten. Die Profile gehören nicht zu Presets oder Show-Paketen. Einzelheiten, die Grenzen, die Messungen und was nicht getestet wurde, stehen in docs/adr/0069 des Projekts.

> Warnung: Das Werkzeug wurde mit einem simulierten Art-Net-Node und einem simulierten VRChat auf demselben Rechner und mit Software-Grafik getestet. Es wurde nicht mit echtem VRChat, HNode, einer echten VRSL-Welt oder einem echten Art-Net-Node ausprobiert, und die Reihenfolge von Kanälen und Blöcken im Streifen ist weiterhin nicht an einer echten VRSL-Welt geprüft. Nimm nicht an, dass ein Aufbau in VRChat funktioniert, nur weil das Werkzeug kein Problem zeigt.

## LED-Pixel-Mapping {#pixelmap}

Das Pixel-Mapping schickt das fertige Ausgabebild über Art-Net an LED-Matrizen, LED-Streifen und einzelne Lichter. Jedes Fixture liest seinen eigenen Teil des Bildes an den Stellen, an denen seine Pixel sitzen, und die Farben gehen als DMX-Kanäle an einen LED-Controller oder einen Art-Net-Node. Es ist aus, bis du es einschaltest. Es ändert weder die DMX-Kanäle noch den Streifen im Video, die du unter Einstellungen, Bühne einrichtest, und es schreibt keinen Streifen für VRSL.

Du öffnest es mit Ausgabe, Pixel-Mapping.... Das Fenster hat den Modus, eine Vorschau, den Status, die Ausgabe-Einstellungen, die Testbilder, die Gruppen, die Fixtures und eine Liste von Prüfungen.

**Modus.** Aus tut nichts und sendet nichts. Offline-Test rechnet alles aus und zeigt es in der Vorschau und in den Zählern, sendet aber nichts und öffnet keine Netzwerkverbindung, so kannst du ein Layout ohne Controller bauen. Live sendet Art-Net an die Adresse, die du einstellst. Wenn du Live verlässt oder das Programm schließt, gehen zuerst zwei schwarze Bilder raus, damit die Lichter nicht auf ihrer letzten Farbe stehen bleiben.

**Fixtures.** Matrix hinzufügen, Streifen hinzufügen oder Ring hinzufügen. Eine Matrix und ein Streifen haben eine Größe und einen Platz im Bild (Position, Größe und einen Winkel). Stelle ein, wo das Kabel beginnt (eine Ecke), in welche Richtung es läuft (entlang der Zeilen oder der Spalten), Serpentine, wenn jede zweite Zeile zurückläuft, eine Drehung in 90-Grad-Schritten sowie Links und rechts spiegeln oder Oben und unten spiegeln. Ein Ring hat seine Pixel auf einem Kreis. Duplizieren und Entfernen stehen neben der Liste. Möglich sind 16 Fixtures, je 4.096 Pixel und 8.192 Pixel insgesamt.

**Patch.** Jedes Fixture hat ein Art-Net-Universum, einen Ersten Kanal und einen Fixture-Typ, der sagt, was jeder Kanal eines Pixels tut (RGB, RBG, GRB, GBR, BRG, BGR, RGBW und GRBW wie bisher, dazu Dimmer RGB, RGB Dimmer, RGBW Dimmer und Dimmer für Lichter mit einem Dimmer-Kanal). Am Ende eines Universums beginnt Nur ganze Pixel ein Pixel im nächsten Universum, wenn es nicht mehr passt (170 RGB-Pixel pro Universum), und Über die Grenze hinweg weiterlaufen füllt alle 512 Kanäle. Die Universen gehen von 0 bis 32767, höchstens 64 können genutzt werden. Die Zahl ist das Art-Net-Universum, auf das der Empfänger eingestellt ist; das Feld Net der Bühnen-Einstellungen wird nicht benutzt.

**Fixture-Typen.** Ein Fixture-Typ listet die Kanäle eines Pixels auf und gibt jedem eine Aufgabe: Rot, Grün, Blau, Weiß, ein Dimmer, der die Helligkeit trägt, ein fester Wert oder nicht benutzt. Ein Typ hat 1 bis 16 Kanäle, und mindestens einer davon muss das Bild tragen. Unter Fixture-Typen siehst du die Typen dieses Layouts und die Bibliothek. Neuer Fixture-Typ legt einen an: Kanäle hinzufügen, die Aufgabe jedes Kanals wählen, mit Nach oben und Nach unten verschieben und dann Typ speichern. Auch in der Bibliothek aufheben legt ihn zusätzlich in `fixtures.json` im Datenordner ab, damit ein anderes Layout ihn mit Hier verwenden oder Aus der Bibliothek übernehmen holen kann. Ein eingebauter Typ lässt sich nicht ändern. Wenn ein Fixture einen Typ nennt, der nicht im Layout ist, sagt das Fenster das, und das Fixture bleibt draußen, bis du einen anderen wählst oder den Typ aus der Bibliothek übernimmst. Ein Dimmer-Kanal bekommt die Helligkeit des Pixels, und die Farbkanäle behalten die Farbe in voller Stärke, wie es die meisten Lichter mit Dimmer erwarten. Feste und nicht benutzte Kanäle gehören zum Patch, aber nicht zur Leistungsgrenze.

**Punkte platzieren.** Ein Fixture der Art Punkte hat unter Punkte platzieren einen Editor. Klick einen Punkt an, um ihn zu wählen, zieh ihn, um ihn zu bewegen, zieh auf leerem Raum, um mehrere zu wählen, doppelklick auf leeren Raum, um einen hinzuzufügen. Entf löscht die gewählten Punkte, Strg+A wählt alle, und die Pfeiltasten schieben sie. Mit Strg fügst du zu den gewählten Punkten hinzu. Am Raster einrasten lässt bewegte Punkte auf einem Raster von 1/4 bis 1/64 des Bildes einrasten, oder aus. Die Schaltflächen spiegeln, drehen um 90 Grad, machen größer oder kleiner, richten aus, verteilen gleichmäßig in der Breite oder Höhe, kopieren und löschen die gewählten Punkte, und Kabelreihenfolge umkehren dreht die ganze Reihenfolge um, weil der erste Punkt das erste Pixel am Kabel ist.

**Mehrere Fixtures auf einmal.** Strg und Klick in der Fixture-Liste wählt mehr als ein Fixture. Unter Gewählte Fixtures gemeinsam bearbeiten kannst du sie senden oder nicht senden, ihre Gruppe, Helligkeit und ihren Fixture-Typ setzen, sie mit Links, Rechts, Nach oben und Nach unten bewegen, am Raster einrasten lassen und nacheinander patchen, jedes auf Kanal 1 eines eigenen Universums ab dem Ersten Universum, das du einstellst.

**Pegel.** Der Master-Pegel, Höchster Pegel (kein Farbkanal geht darüber), Gamma (1.0 lässt das Bild, wie es ist, 2.2 ist bei LEDs üblich), Weiß aus der Farbe herausnehmen für RGBW-Pixel, eine Fixture-Helligkeit und acht Gruppen, die eine Menge von Fixtures zusammen absenken. Das Leistungslimit senkt alle Pixel gemeinsam ab, wenn die Summe aller Kanäle diesen Anteil von vollem Weiß überschreiten würde. Es ist ein Limit im Programm und weiß nicht, was dein Panel und dein Netzteil tragen können.

**Ausgabe.** Die Art-Net-Adresse (eine IPv4-Adresse oder localhost, am Anfang 127.0.0.1, und eine Broadcast-Adresse geht auch) und der Port (am Anfang 6454) gehören dem Mapper allein, nicht den Einstellungen unter Bühne. Bilder pro Sekunde gehen von 1 bis 44.

**Geschwindigkeit.** Bilder pro Sekunde wird von selbst gesenkt, wenn die Universen mehr als 1.500 Pakete pro Sekunde senden würden. Bilddetail (Breite) ist die Breite des kleinen Bildes, das die Fixtures lesen, von 64 bis 512 Pixel. Das Bild ist beim Senden etwa ein Bild alt, und der Status zeigt die Verzögerung vom Bild zum Paket. Ein Universum wird gesendet, wenn sich darin etwas geändert hat, und einmal pro Sekunde zur Auffrischung.

**Testbilder.** Die Kabel-Muster (alles weiß, alles rot, alles grün, alles blau, Lauflicht entlang des Kabels, Verlauf entlang des Kabels und Erste Pixel) ignorieren das Bild und prüfen die Verkabelung, die Farbreihenfolge und die Zahl der Pixel. Farbbalken, Eckmarkierungen und Wandernder Balken ersetzen das Bild, um zu prüfen, wo die Fixtures sitzen. Sie werden nicht gespeichert und sind bei jedem Start aus.

**Prüfungen.** Die Liste zeigt, was nicht passt: zu viele Pixel oder Universen, ein Patch, der über Universum 32767 hinausläuft, Kanäle, die sich zwei Fixtures teilen, und DMX-Kanäle aus Einstellungen, Bühne, die an dieselbe Adresse auf einem Universum senden, das auch das Mapping nutzt. Ein Fixture mit einem Fehler wird ausgelassen, die anderen werden weiter gesendet.

**Speichern.** Das Layout wird in `pixelmap.json` im Datenordner gespeichert, wenn du es änderst, und der Modus in den Einstellungen, wenn er nicht Aus ist. Eine Datei, die nicht gelesen werden kann, bleibt als `pixelmap.json.damaged` erhalten, und das Programm startet ohne Layout. Einzelheiten, die Grenzen, die Messungen und was nicht getestet wurde stehen in docs/adr/0067 des Projekts.

> Warnung: Das Pixel-Mapping wurde gegen ein Programm auf demselben Rechner getestet, das auf Art-Net lauscht, und mit Software-Grafik. Mit einem echten LED-Controller, einem Art-Net-Node, HNode oder einer echten Grafikkarte wurde es nicht probiert. Fang mit wenigen Pixeln und einem Leistungslimit deutlich unter 1 an und prüfe die Verkabelung mit den Kabel-Mustern, bevor du ein Bild sendest.

## Bühnen-Simulator {#stagesim}

Der Bühnen-Simulator ist ein 3D-Raum, der zeigt, was die Ausgänge, die du schon eingerichtet hast, abdecken würden: die Projektionsflächen, die Projektoren mit ihren Kegeln, LED-Wände und Podeste. Er zeichnet die Geometrie aus deinen echten Einstellungen, also dem 3D-Mapping der Ausgänge, den Venue-Setups und dem Pixel-Mapping. Er zeigt keine echte Helligkeit, Farbe oder Schatten und kalibriert nichts. Er bleibt geschlossen, bis du ihn öffnest, und solange er geschlossen ist, wird nichts angelegt und nichts läuft.

Du öffnest ihn mit Ausgabe, Bühnen-Simulator.... Das Fenster hat die Quelle, die Kameraansicht, die Vorschau-Einstellungen, den Status, das Raum-Layout, die Abdeckungsprüfung und den Export.

**Quelle.** Aktuelle Ausgänge zeichnet deine Ausgänge, wie sie jetzt sind. Venue-Vorschau zeichnet ein gespeichertes Venue-Setup, das du in der Liste wählst, ohne deine Ausgänge anzufassen. Ein Ausgang ohne 3D-Mapping hat keinen Platz in einem Raum. Er wird unter Ausgänge ohne 3D-Mapping gezählt und nicht gezeichnet.

**Kamera.** Freie Kamera: Ziehen dreht, Ziehen mit der rechten oder mittleren Maustaste verschiebt, das Mausrad zoomt. Publikum, Draufsicht und Seitenansicht werden aus der Größe des Raums berechnet. Durch Projektor und Betrachterkamera zeigen, was ein Ausgang mit seiner echten Lage und Optik sieht. Kamera zurücksetzen geht zur Startansicht zurück. Unter Gespeicherte Ansichten hält Aktuelle Kamera speichern die Kamera, die du siehst, unter einem Namen fest (bis zu 8), Als aktuelle Kamera verwenden geht zu ihr zurück, und Aktuelle Kamera ablegen ersetzt eine gespeicherte Ansicht durch die Kamera, die du jetzt siehst.

**Bild.** Bild auf den Projektionsflächen ist Programmausgabe (das Live-Bild, dasselbe, das die Ausgabefenster bekommen), Raster, Farbbalken oder Eckmarkierungen. Die Testbilder sind fest und zeigen, wo jede Ecke und jeder Rand eines Ausgangs landet. Die Vorschaugröße ist 640 x 360, 960 x 540 oder 1280 x 720, die Vorschaurate 2 bis 30 Bilder pro Sekunde (am Anfang 15). Die Schalter Projektionskegel, Namen, Bodenraster, Podeste und LED-Wände ändern nur, was gezeichnet wird.

**Was beleuchtet ist.** Eine Fläche zeigt das Bild dort, wo ein Projektor sie erreicht: im Sichtfeld des Projektors, dem Projektor zugewandt (eine zweiseitige Fläche wird auch von hinten beleuchtet) und nicht von der Kantenüberblendung ausgeblendet. Zwei Projektoren, die sich überlappen, addieren sich. Das Bild folgt dem Ausschnitt, dem Bildbereich und den Spiegelungen des Ausgangs. Eine Fläche, die vor einer anderen steht, wirft im Bild keinen Schatten. Masken und die Farbe eines Ausgangs oder Ausschnitts werden nicht gezeichnet.

**Tiefenreihenfolge.** Die Tiefenreihenfolge in den Vorschau-Einstellungen bestimmt, wie sich Flächen gegenseitig verdecken. Tiefenpuffer ist die Zeichenweise der früheren Versionen und die Voreinstellung; ein Projekt, das sie nie anfasst, sieht aus wie vorher. Tiefenpuffer, angepasste Ebenen hält die Tiefe genau, wenn die Kamera weit von der Bühne entfernt ist, und zeichnet die durchscheinenden Podestflächen von hinten nach vorn, wodurch die Streifen verschwinden, wo ein Podest auf dem Boden steht. Sortiertes Zeichnen, ohne Tiefenpuffer braucht keinen Tiefenpuffer vom Grafiktreiber: Es zeichnet Boden, LED-Wände, Projektionsflächen und Podeste von hinten nach vorn nach dem Mittelpunkt jedes Elements. In den sechs Testszenen ergab es dasselbe Bild wie der Tiefenpuffer, und es kann falsch sein, wo große Elemente sich überlappen oder ineinander liegen. Gibt der Treiber der Vorschau keinen Tiefenpuffer, wechselt der Simulator von selbst auf das sortierte Zeichnen, zeigt im Fenster eine Warnung und schreibt eine Zeile ins Protokoll; die Statuszeile Tiefenreihenfolge nennt immer die Reihenfolge, die wirklich benutzt wird. Umrisse schaltet die Linien von Raum, Podesten, Wänden und Flächen ein oder aus. Die Ausgabefenster ändert diese Einstellung nicht.

**Raum, Podeste und LED-Wände.** Der Raum ist ein Quader (Boden, Decke, Links, Rechts, Vorne, Hinten in Metern, mit +X nach rechts, +Y nach oben und Projektoren, die entlang -Z schauen). Podest hinzufügen fügt einen Quader hinzu (bis zu 16) mit einer Mitte und einer Größe. LED-Wand hinzufügen fügt eine Wand hinzu (bis zu 8) mit einer Mitte, einer Breite, einer Höhe sowie einer Drehung und Neigung; verknüpfe sie mit einem Pixel-Fixture, dann sitzen seine Pixel so an der Wand, wie das Fixture verdrahtet ist, in den Farben, die das Pixel-Mapping ausrechnet. Ist das Pixel-Mapping ausgeschaltet, bleiben die Wände dunkel, und ein Knopf schaltet den Offline-Test ein. Drehung und Spiegelung des Fixtures ändern nur, welchen Teil des Bildes es liest.

**Status und Abdeckung.** Der Status zeigt, wie viele Projektoren und Wände im Raum sind, wie viele Ausgänge nicht platziert wurden, die Zeichenzeit auf dem Prozessor und auf der Grafikkarte, den Videospeicher und eine Liste dessen, was nicht passt: ein Projektor ohne nutzbare Fläche, ein Projektor oder eine Fläche außerhalb des Raums, eine LED-Wand, die auf ein fehlendes oder ausgeschaltetes Fixture zeigt, und mehr. Abdeckung prüfen tastet jede Projektionsfläche ab und zeigt die Fläche, die kein Projektor erreicht, die ein Projektor erreicht, die mehrere Projektoren erreichen, und die Überlappung ohne Kantenüberblendung. Ein Projektor zählt für eine Fläche nur, wenn seine eigenen Flächen nicht im Weg sind. Die Prüfung hält an einem Arbeitslimit an und sagt das.

**Export und Speichern.** Plan exportieren schreibt eine Datei mit dem Venue-Setup, dem Pixel-Layout, dem Raum, jedem Projektor mit seinen Matrizen und seinem Kegel, den Flächen, den LED-Wänden, der Abdeckung und der Liste der Hinweise. Layout importieren bringt Raum, Podeste, LED-Wände und gespeicherte Ansichten einer solchen Datei zurück und sonst nichts. Bild speichern schreibt die Vorschau als PNG-Datei. Das Raum-Layout wird in `stagesim.json` im Datenordner gespeichert, wenn du es änderst. Eine Datei, die nicht gelesen werden kann, bleibt als `stagesim.json.damaged` erhalten. Einzelheiten, die Grenzen, die Messungen und was nicht getestet wurde stehen in docs/adr/0068 des Projekts.

> Warnung: Der Bühnen-Simulator wurde mit Software-Grafik und mit den Daten dieses Programms getestet. Er wurde nicht mit echten Projektoren in einem echten Raum, mit einer echten LED-Wand oder auf einer echten Grafikkarte verglichen. Nimm das Bild als Plan, wo etwas landen soll, nicht als Beweis, wie hell oder wie scharf das Ergebnis wird.

## Grenzen und was nicht gebaut ist {#stage-limits}

Was der Bühnenteil nicht kann:

- **sACN.** Es wird nur Art-Net gesendet. sACN (E1.31) gibt es in NyrexVJ nicht.
- **Antworten.** Es gibt keine ArtPoll-Antworten. Der DMX-Eingang liest nur ArtDmx.
- **Kanalzeilen.** Nicht mehr als 4 Universen. Für mehr nimm das LED-Pixel-Mapping.
- **Lichter mit anderen Aufgaben.** Pan-, Tilt- und Gobo-Kanäle und eine Bibliothek für Moving Lights sind nicht gebaut. Jedes Pixel des Mappings bekommt seine Kanäle aus dem Bild.
- **VRSL.** Ein RGB-Modus, ein senkrechter Streifen und BinaryStageFlight sind nicht gebaut. Die RGB- und die senkrechte Anordnung warten, bis die Reihenfolge der Blöcke an einer echten VRSL-Welt geprüft ist.
- **Sonstiges.** Eine Gamma-Option, OSCQuery, das Finden von Nodes per Broadcast und ein Schalter, der das Werkzeug versteckt, sind nicht gebaut.

Nichts auf dieser Seite wurde mit einem echten Art-Net-Node, HNode, QLC+, einem Lichtpult, einem LED-Controller oder Panel, einer echten VRSL-Welt, VRChat selbst, dem Streifen nach der Video-Kompression oder einem langen Lauf neben VRChat ausprobiert. Es wurde mit Programmen auf demselben Rechner getestet, die für sie einspringen, mit Paketen über die Loopback-Adresse und mit Software-Grafik. Der offene manuelle Test dafür ist M-VST-1 in der Hardware-Liste des Projekts.

# Plugins {#plugins}

## Was ein Plugin ist {#plugin-what}

Ein Plugin ist eine Bibliothek mit einer kleinen C-Schnittstelle, die Modulationsquellen und Bildquellen aus deinem eigenen Code hinzufügt. Eine Modulationsquelle ist eine Zahl von 0 bis 1 etwa 60 Mal pro Sekunde. Sie erscheint als Plugin 1 bis Plugin 8 neben den Audio-Bändern, du kannst sie also überall nutzen, wo ein Band erlaubt ist. Eine Bildquelle liefert etwa 30 Mal pro Sekunde ein Bild mit 1280 x 720 und erscheint als die Clips Plugin Source 1 bis Plugin Source 4.

> Warnung: Ein Plugin ist nativer Code und läuft mit denselben Rechten wie NyrexVJ. Es gibt keine Sandbox. Aktiviere nur Plugins aus Quellen, denen du vertraust.

Es gibt zwei weitere Arten. Eine Sync-Quelle meldet Tempo, Beat-Position und Play-Zustand eines anderen Programms oder Geräts und kann die Beat-Clock speisen. Ein Video-Effekt verändert das Bild eines Effekt-Slots und erscheint in der Effektliste als `plugin:<plugin id>/<source id>`. Die Abschnitte unten sagen, wie jede Art funktioniert.

## API-Versionen und Kategorien {#plugin-versions}

Die Schnittstelle ist ein C-Header mit einer Versionsnummer. Dieser Build hat API 1.3. Jede 1.x-Version ist stabil: Ein Plugin, das für 1.0, 1.1 oder 1.2 gebaut wurde, lädt und verhält sich wie zuvor. Ein Plugin, das eine höhere Minor-Version braucht als das Programm hat, steht als Nicht kompatibel in der Liste, und kein Code von ihm läuft. Eine andere Major-Version wird genauso abgelehnt.

| Version | Was sie brachte |
| --- | --- |
| 1.0 | Modulationsquellen und Bildquellen, bis zu 8 Quellen pro Plugin und 4 Regler pro Quelle. |
| 1.1 | Fähigkeiten (`requires` im Manifest und `has_capability`), `get_limits` und `set_error`. |
| 1.2 | Sync-Quellen, Kategorien, typisierte Parameter und bis zu 32 Quellen mit je bis zu 16 Parametern. |
| 1.3 | Video-Effekte. |

Eine Kategorie sagt, wofür ein Plugin da ist. Sie ist in `plugin.json` optional und braucht API 1.2. Ohne Angabe bekommt das Plugin seine Kategorie aus seinen Quellen, und ein Plugin, das Arten mischt, zeigt jede Kategorie, die passt. Die Seite zeigt sie in der Zeile Kategorie.

| Kategorie | Wofür sie da ist | Läuft in dieser Version |
| --- | --- | --- |
| Steuereingang (`control.input`) | Ein Reglerwert, etwa von einem Sensor oder einem Fader. Das sind die Modulationsquellen. | Ja |
| Videoquelle (`source.video`) | Bildquellen. | Ja |
| Sync-Anbieter (`sync.provider`) | Sync-Quellen für die Beat-Clock. | Ja |
| Video-Effekt (`effect.video`) | Video-Effekte. Das Manifest muss API 1.3 angeben. | Ja |
| Audioquelle, Steuerausgang, Audio-Effekt, Hintergrunddienst | Namen, die für später frei gehalten werden (`source.audio`, `control.output`, `effect.audio`, `service.background`). | Nein. Ein Plugin, das eine davon angibt, steht als Nicht kompatibel in der Liste. |

## Plugins aktivieren {#plugin-enable}

Plugins sind aus, bis du sie anhakst. Einstellungen, Plugins listet die Plugin-Ordner auf, die im Ordner plugins des Datenordners gefunden werden. Ein Ordner braucht eine Datei `plugin.json`. Hak Aktivieren für ein Plugin an und wähl dann seine Quelle für Plugin 1 bis Plugin 8 oder für einen der vier Bild-Slots. Eine Sync-Quelle wählst du in Einstellungen, Sync, siehe [Sync](#sync). Quellen haben Parameter, siehe [Parameter](#plugins/plugin-parameters). Die Startoption `--no-plugins` schaltet alle Plugins für einen Lauf ab. Ein Plugin kann auch in einem Community-Paket kommen, das es hierher kopiert und ausgeschaltet lässt, siehe [Community-Pakete](#presets/community-packages).

## Installieren und entfernen {#plugin-install}

Ein Plugin ist ein Ordner mit einer Datei `plugin.json` und einer Bibliotheksdatei. Es gibt keinen Installer.

1. Öffne Einstellungen, Plugins und drück Plugin-Ordner öffnen. Das ist der Ordner `plugins` im Datenordner.
2. Leg den Plugin-Ordner dort hinein, sodass du `plugins/<Ordner>/plugin.json` mit der Bibliothek daneben hast (`.dll` unter Windows, `.so` unter Linux).
3. Drück Neu einlesen. Das Plugin erscheint mit seinem Zustand in der Liste.
4. Hak Aktivieren an. NyrexVJ öffnet die Bibliothek erst jetzt.
5. Wähl eine seiner Quellen für einen Slot, in Modulationsquellen oder Bildquellen auf derselben Seite, oder in Einstellungen, Sync für eine Sync-Quelle.

Es werden höchstens 16 Plugin-Ordner gelesen. Bevor Code läuft, prüft NyrexVJ das Manifest: das Format, die ID, die API-Version, die Fähigkeiten, die es verlangt, und den Bibliotheksnamen für dein System. Ein Ordner mit beschädigtem Manifest steht mit dem Grund in der Liste, mehr passiert nicht.

Um ein Plugin zu entfernen, nimm das Häkchen bei Aktivieren weg, schließ NyrexVJ und lösch den Plugin-Ordner. Eine Bibliothek wird während eines Laufs nie entladen, ein geladenes Plugin bleibt also im Speicher, bis du das Programm beendest. Ein Plugin aus einem Community-Paket wird mit seinem Paket entfernt, und es muss vorher ausgeschaltet sein. Ein Projekt, das einen Plugin-Effekt nutzt, behält den Slot, wenn das Plugin fehlt. Der Effekt reicht das Bild dann durch, und die Effektliste zeigt ihn mit dem Grund als defekt.

## Die Plugin-Seite {#plugin-manager}

Einstellungen, Plugins ist die Plugin-Verwaltung. Oben bleibt die Warnung vor nativem Code. Unter Installierte Plugins hat jedes Plugin einen Block mit diesen Teilen:

- Der Name und die Version. Ein Tooltip zeigt den Ordner und die API-Version, die das Plugin verlangt.
- Die Zeilen Kategorie, Benötigt und Nutzt. Benötigt ist, was das Manifest verlangt. Nutzt ist, worauf sich die Quellen eines geladenen Plugins stützen. NyrexVJ liest es aus dem, was das Plugin angegeben hat, und verfolgt nicht die Aufrufe, die das Plugin macht.
- Aktivieren und daneben der Zustand. Ein Plugin im Sicheren Modus oder mit Nicht kompatibel lässt sich nicht anhaken.
- In eigenem Prozess ausführen, siehe [Ein Plugin in einem eigenen Prozess ausführen](#plugins/plugin-process).
- Bei einem fehlgeschlagenen Plugin die Art und der Grund, zum Beispiel [Zeitbudget überschritten] frame took 140 ms, the limit is 100 ms. Der Grund steht auf Englisch.
- Bei einem geladenen Plugin der Modus (Eigener Prozess oder In NyrexVJ) und jede Quelle mit ihrer Art (Modulationsquelle, Bildquelle, Sync-Quelle oder Video-Effekt) und ihren Parametern.

| Zustand | Bedeutung |
| --- | --- |
| Nicht aktiviert | Gefunden und ausgeschaltet. Kein Code von ihm ist gelaufen. |
| Wird geladen | Die Bibliothek wird in einem eigenen Thread geöffnet. |
| Geladen | Die Bibliothek ist offen und ihre Quellen sind nutzbar. |
| Fehlgeschlagen | Das Plugin hat eine Regel gebrochen. Es bleibt aus, bis du NyrexVJ neu startest. Der Grund steht dabei. |
| Nicht kompatibel | Das Manifest oder die API-Version passt nicht. Kein Code von ihm ist gelaufen. |
| Sicherer Modus | Das Plugin lief, als NyrexVJ abgestürzt ist. Drück Wieder aktivieren, nachdem du die Ursache geklärt hast. |

Unter der Liste halten die Abschnitte Modulationsquellen und Bildquellen die Slots. Neben einem Slot siehst du, wie die Quelle läuft: Inaktiv, wenn niemand sie liest, den langsamsten Aufruf in Millisekunden, Gebremst, wenn das Plugin mehr als 80 % seines Threads braucht, oder Fehlgeschlagen mit dem Grund. Eine Quelle läuft nur, solange sie jemand nutzt. Eine Modulationsquelle, die 3 Sekunden lang niemand gelesen hat, wird gestoppt und beim nächsten Lesen neu gestartet. Eine Bildquelle läuft, solange ihr Clip auf einer Ebene liegt.

## Parameter {#plugin-parameters}

Ein Plugin für API 1.0 oder 1.1 hat bis zu vier Parameter pro Quelle. Es sind Regler von 0 bis 1 mit dem Standard 0,5. Ein Plugin für 1.2 beschreibt bis zu 16 typisierte Parameter pro Quelle, und die Seite zeichnet für jeden das passende Bedienelement.

| Typ | Wert | Bedienelement |
| --- | --- | --- |
| Zahl | Eine Zahl in einem Bereich, mit Einheit, wenn das Plugin eine angibt | Regler |
| Ganzzahl | Eine ganze Zahl in einem Bereich | Regler mit ganzen Schritten |
| Schalter | An oder aus | Kästchen |
| Liste | Eine von bis zu 8 Optionen | Auswahlliste |
| Text | Text mit höchstens 63 Zeichen | Textfeld |

- Auf Standard zurücksetzen stellt jeden Parameter der Quelle zurück.
- Die Werte stehen in `plugins/config.json` und kommen nach einem Neustart wieder. Ein Wert, der nicht mehr passt, weil ein Plugin-Update den Bereich geändert hat oder eine Liste kürzer wurde, wird durch den Standard ersetzt. Ein Parameter, den das Plugin nicht mehr hat, fällt weg.
- NyrexVJ schickt alle Werte an eine neue Instanz, bevor sie das erste Mal aufgerufen wird, und danach nur noch die, die sich geändert haben. Ein Wert wird nie aus dem Render-Thread geschickt. Ein Wert, den das Plugin ablehnt, lässt die Quelle fehlschlagen und nennt den Parameter.
- Die Regler eines älteren Plugins funktionieren wie zuvor.

## Sync-Quellen {#plugin-sync}

Eine Sync-Quelle verbindet NyrexVJ mit etwas, das eine eigene Uhr hat, etwa einem anderen Programm oder einem Gerät. Das Plugin redet mit der Gegenseite und meldet nur Tempo, Beat-Position, Play-Zustand und wie viele teilnehmen. NyrexVJ behält die Uhr. Die Beat-Clock entscheidet mit derselben Priorität, Glättung, Rückfallregel und Taktausrichtung wie bei jeder anderen Quelle. Die Quelle wählst du in Einstellungen, Sync, Plugin-Sync, siehe [Sync](#sync).

- In der Reihenfolge von Automatisch kommt das Plugin nach Timecode und vor Ableton Link. Eine feste Wahl in Einstellungen, Sync, Quelle gilt immer.
- Das Plugin treibt die Uhr nur, solange mindestens ein weiterer Teilnehmer da ist und es ein Tempo meldet. Eine Sitzung ohne andere wird angezeigt und übernimmt die Uhr nie. Ändern sich die Daten 1 Sekunde lang nicht, zeigt die Quelle Keine Antwort, und Automatisch fällt 1,5 Sekunden nach den letzten Daten auf die nächste Quelle zurück.
- Geht das Plugin offline, schlägt es fehl, wird es ausgeschaltet oder entfernt, behält die Uhr ihr letztes Tempo und die internen Quellen übernehmen. Das Tempo springt nicht.
- Mein Tempo an das Plugin senden und Play und Pause teilen sind standardmäßig aus. Sie geben Tempo und Play-Zustand von NyrexVJ weiter, und nur dann, wenn das Plugin sagt, dass es sie annehmen kann.
- Ein Plugin, das vor API 1.2 geschrieben wurde, hat keine Sync-Quelle. Eine seiner Quellen für die Uhr zu wählen wird abgelehnt, und die Meldung nennt die Art der Quelle.

Ein Adapter für Ableton Link über ein getrenntes Brückenprogramm existiert und wird unter Einstellungen, Sync installiert, siehe [Die Link-Brücke](#sync/link-bridge) und docs/LINK_BRIDGE.md. Lass ihn nicht zusammen mit der eingebauten Link-Quelle laufen: Beide hören auf zu senden, solange beide an sind.

> Hinweis: Sync-Plugins haben nie mit einer echten Gegenstelle gesprochen. Sie liefen unter Linux gegen simulierte Sitzungen, Testprogramme auf demselben Rechner und das Link-SDK als einzige Gegenstelle. Niemand hat sie mit Ableton Live, einem anderen Rechner, einem DJ-Programm oder Windows probiert. Das Beispiel-Sync-Plugin ist eine Simulation.

## Video-Effekte {#plugin-effects}

Ein Video-Effekt nimmt das Bild seines Effekt-Slots auf dem Prozessor, verändert es und gibt es zurück. Er funktioniert wie jeder andere Effekt: Deckkraft, Blend-Modus, Bypass, Reaktion auf Audio und Automation. Unter einem geladenen Plugin zeigt die Seite den Effektnamen. Die Schaltflächen Zur gewählten Ebene hinzufügen und Zum Master hinzufügen legen ihn in einen Effekt-Slot.

- Das Ergebnis kommt spät. Das Bild wird von der Grafikkarte zurückgelesen, das Plugin bearbeitet es in einem eigenen Thread, und das Ergebnis wird hochgeladen, wenn es fertig ist. Unter dem Effekt zeigt die Seite Plugin-Zeit und die Zeile Verzögerung im Bild, gemessen, während der Effekt läuft.
- Ist das Plugin langsamer als die Bildrate, werden Bilder verworfen, und der Effekt wiederholt sein letztes Ergebnis. Bis das erste Ergebnis da ist und immer dann, wenn das Plugin gestoppt oder fehlgeschlagen ist, reicht der Effekt das Bild durch.
- Bilder bis 1920 x 1080 werden verarbeitet. Ein größeres Bild geht unverändert durch.
- Die ersten vier Parameter vom Typ Zahl, Ganzzahl oder Schalter sind die vier Regler des Effekt-Slots. Automation und Modulation erreichen nur diese vier. Alle anderen Parameter stellst du auf der Plugin-Seite ein.
- Der Offline-Render führt keine Plugin-Effekte aus. Das Bild geht durch, weil ein Render jedes Mal dieselben Bilder liefern muss.
- Ein Aufruf, der länger als 100 ms dauert, lässt das Plugin für die Sitzung fehlschlagen.

Seit NyrexVJ 0.121.0 kann ein Plugin der API 1.4 NyrexVJ für seinen Effekt auch Shader-Durchgänge geben. NyrexVJ zeichnet sie selbst auf der Grafikkarte, deshalb kommt der Effekt nicht zu spät. Die Seite zeigt dann Läuft auf der Grafikkarte mit der Zeit der Durchgänge, oder Kann auf der Grafikkarte laufen, solange der Effekt nicht benutzt wird. Der Effekt geht zurück auf den Prozessor, wenn ein Durchgang nicht kompiliert oder die Durchgänge drei Bilder hintereinander länger als 6 ms brauchen, und die Seite sagt warum. Ein Plugin im eigenen Prozess läuft immer auf dem Prozessor. Das Beispiel ist plugins/example-gpu-effect (Colour Split).

> Hinweis: Video-Effekte liefen nie auf einer Grafikkarte, weder auf dem Prozessorweg noch mit Shader-Durchgängen. Die gemessene Verzögerung von zwei Bildern und die 25 ms der Beispiel-Durchgänge stammen von einem Software-Renderer unter Linux. Wie spät der Effekt auf einer echten Karte ist und was er dort kostet, ist nicht bekannt. Lies vor einer Show die Zeile Verzögerung im Bild, und nimm einen eingebauten Effekt oder einen [ISF](#shaders/isf)-Effekt, wo das Timing genau stimmen muss.

## Sicherheit {#plugin-safety}

Plugin-Code läuft nie im Render-Thread. Jeder Aufruf hat ein Zeitbudget. Ein Plugin, das zu langsam ist, hängt oder fehlschlägt, wird für die Sitzung abgeschaltet, ohne das Bild anzuhalten, und die Liste zeigt, warum. Ein Plugin, das lief, als das Programm abstürzte, kommt in den Sicheren Modus und bleibt aus, bis du es wieder aktivierst. Plugin-Bänder sind im Bühnen-Ausgang nicht verfügbar.

Das sind die Zeitbudgets. Ein Aufruf, der länger dauert, lässt das Plugin für die Sitzung fehlschlagen. Ein Aufruf, der nie zurückkehrt, wird aufgegeben: Sein Thread bleibt zurück und das Plugin wird abgeschaltet.

| Aufruf | Erlaubte Zeit |
| --- | --- |
| Modulationswert, Sync-Update, Setzen eines Parameters | 20 ms |
| Ein Bild einer Bildquelle oder eines Video-Effekts | 100 ms |
| Eine Instanz erzeugen und zerstören | 500 ms |
| Die Bibliothek laden | 1 s |

Jeder Fehler hat eine Art und einen Text, und die Seite zeigt beides. Ein Plugin kann dem Text einen eigenen Grund hinzufügen.

| Art | Bedeutung |
| --- | --- |
| Ladefehler | Die Bibliothek oder die Einstiegsfunktion ließ sich nicht laden, oder die Tabelle, die das Plugin ausgefüllt hat, ist falsch. |
| Nicht kompatibel | Das Manifest sagt, dass das Plugin nicht zu diesem Programm passt. Kein Code von ihm ist gelaufen. |
| Aufruf fehlgeschlagen | Eine Funktion gab einen Fehlercode zurück, oder eine Instanz ließ sich nicht erzeugen. |
| Ausnahme | Eine C++-Ausnahme hat eine Plugin-Funktion verlassen. |
| Zeitbudget überschritten | Ein Aufruf dauerte länger als erlaubt oder kehrte nie zurück. |
| Ungültiges Ergebnis | Das Ergebnis ist nicht gültig, zum Beispiel eine veränderte Bildbeschreibung. Ein Modulationswert außerhalb von 0 bis 1 wird auf diesen Bereich gekürzt und ist kein Fehler. |
| Speicherschutz | Das Programm hat einen Schreibzugriff hinter eine Tabelle oder den Bildpuffer gefunden. Das Plugin wird sofort abgeschaltet, weil der Speicher dahinter beschädigt sein kann. |
| Grenze erreicht | Eine der Grenzen unten. |
| Prozess beendet | Der Plugin-Prozess endete und ließ sich nicht neu starten, siehe unten. |

Der Absturzbericht nennt das Plugin, das lief (eine Zeile `plugin: <id>`). Beim nächsten Start steht dieses Plugin in `plugins/disabled.json` und bleibt aus. Der Sichere Modus macht den Absturz nicht harmlos, das Programm endet trotzdem. Er sorgt nur dafür, dass ein Plugin, das abstürzt, das Programm nicht bei jedem Start abstürzen lässt.

## Grenzen {#plugin-limits}

Diese Grenzen schützen das Bild und die Zahl der Threads. Im Programm selbst begrenzt nichts den Speicher, die Prozessorlast der eigenen Threads des Plugins oder irgendetwas anderes, das ein Plugin mit den Rechten des Programms tun kann. Ein Plugin in eigenem Prozess hat ein Speicherlimit. Unter Windows und Linux scheitert im Plugin jede Anfrage nach mehr Speicher als erlaubt. Unter macOS zählt der Speicher, den das Plugin wirklich belegt, und der Plugin-Prozess wird beendet, wenn er darüber kommt.

| Grenze | Wert | Was passiert |
| --- | --- | --- |
| Gelesene Plugin-Ordner | 16 | Der Rest wird nicht gelesen. |
| Quellen pro Plugin | 8, oder 32 mit API 1.2 und typisierten Parametern | Das Plugin schlägt fehl. |
| Parameter pro Quelle | 4, oder 16 mit API 1.2 und typisierten Parametern | Das Plugin schlägt fehl. |
| Instanzen | 12 pro Plugin, 24 insgesamt | Die nächste Instanz wird abgelehnt. Das Plugin und die anderen Slots laufen weiter. |
| Anteil eines Threads | 80 % | Die Quelle wartet zwischen den Aufrufen, und die Seite zeigt Gebremst. Sie schlägt nicht fehl. |
| Log-Zeilen | 20 pro Sekunde und Plugin, je 400 Zeichen | Der Rest wird verworfen. |
| Aufrufe, die nie zurückkehrten | 16 in einer Sitzung | Es wird kein Plugin mehr geladen. Starte NyrexVJ neu. |

## Ein Plugin in einem eigenen Prozess ausführen {#plugin-process}

Einstellungen, Plugins hat für jedes Plugin das Kästchen In eigenem Prozess ausführen. Es ist standardmäßig aus. Ist es an, läuft das Plugin in einem zweiten NyrexVJ-Prozess, der für das Plugin gestartet wird. Stürzt das Plugin ab, hängt es oder verlangt zu viel Speicher, wird nur dieser Prozess beendet und NyrexVJ läuft weiter. Ein Prozess, der von selbst endete, wird innerhalb einer Minute bis zu 3 Mal neu gestartet, danach wird das Plugin für die Sitzung mit dem Grund *Prozess beendet* ausgeschaltet. Ein Plugin in eigenem Prozess kommt nicht in den abgesicherten Modus, weil das Programm nicht abgestürzt ist.

Das schützt die Show vor den Fehlern eines Plugins. Es ist **keine Sandbox**: Das Plugin hat dieselben Rechte wie NyrexVJ und kann weiterhin Dateien lesen, das Netzwerk nutzen und Programme starten. Der eigene Prozess kostet bei jedem Aufruf etwas Zeit. Kann das System den Prozess nicht starten, wird das Plugin nicht geladen und die Liste sagt es.

Die Einzelheiten:

- Der zusätzliche Prozess ist NyrexVJ selbst, gestartet mit `--plugin-worker`. Du siehst ihn in deiner Prozessliste. Er endet, wenn NyrexVJ endet, auch nach einem Absturz.
- Ein Aufruf, der nicht innerhalb seiner Zeit plus 250 ms antwortet, wird nicht aufgegeben. NyrexVJ beendet den Plugin-Prozess, und nichts bleibt zurück. Solche Aufrufe zählen nicht zu den 16 Aufrufen, die nie zurückkehrten.
- Nach einem Absturz startet der Prozess nach 0,25 s, 1 s und 2 s neu. Der Zustand im Plugin geht jedes Mal verloren. Der vierte Stopp innerhalb von 60 Sekunden lässt das Plugin für die Sitzung fehlschlagen.
- Ein Aufruf, der einen Fehler zurückgibt, länger als erlaubt dauert oder die Bildregeln bricht, wird nicht neu gestartet. Er lässt das Plugin fehlschlagen wie im Programm.
- Der Prozess hat ein Speicherlimit von 2 GiB. Ein Plugin, das mehr verlangt, bekommt keinen Speicher, und es kann sich nicht den Speicher des Rechners nehmen. Das ist die einzige Grenze für Ressourcen.
- Das Laden kann bis zu 3 Sekunden dauern, weil ein Prozess starten muss. Im Programm liegt die Grenze bei 1 Sekunde. Die Bibliothek eines solchen Plugins wird nie in NyrexVJ selbst geladen.
- Das Plugin hat eigenen Speicher, eigene Dateien und eigene globale Variablen. Die Audiowerte, den Beat und die Reglerwerte, die es liest, sind die, die mit dem letzten Aufruf kamen.

Es kostet Zeit. Gemessen unter Linux mit dem Beispiel-Plugin: Ein Modulationsaufruf dauert etwa 0,19 ms statt einiger Mikrosekunden, und eine Bildquelle braucht etwa 1 ms mehr pro Bild. Unter Windows wurde nicht gemessen.

## Ein Plugin schreiben {#plugin-write}

Der C-Header, ein Beispiel-Plugin und die vollständige Referenz stehen in docs/PLUGINS.md des Projekts. Die Schnittstelle bleibt für jede 1.x-Version stabil. Ein Plugin muss nicht geändert werden, um in einem eigenen Prozess zu laufen.

Ein Plugin ist eine Bibliothek mit einer exportierten Funktion, `nyrexvj_plugin_entry`. NyrexVJ ruft sie einmal nach dem Laden auf, und das Plugin füllt eine Tabelle aus: seine ID, seinen Namen, die niedrigste API-Version, die es braucht, bis zu 8 Quellen (32 mit API 1.2) und die Funktionen, die es anbietet. Der Header ist plugins/include/nyrexvj_plugin.h.

1. Schreib `plugin.json`: das Format `nyrexvj-plugin`, eine eindeutige ID, einen Namen, eine Version, die API-Version, die Fähigkeiten, ohne die das Plugin nicht arbeiten kann, und die Bibliotheksdatei für jedes System (`linux-x64`, `windows-x64`). Die Datei darf höchstens 16 KiB groß sein.
2. Schreib die Einstiegsfunktion. Beschreib jede Quelle mit ihrer Art (Modulation, Bild, Sync oder Video-Effekt) und ihren Parametern.
3. Füll die Funktion jeder Art aus. Eine Modulationsquelle schreibt eine Zahl von 0 bis 1. Eine Bildquelle schreibt ein Bild mit 1280 x 720 als RGBA mit gerader Alpha, erste Zeile oben. Eine Sync-Quelle schreibt Tempo und Status. Ein Video-Effekt macht aus einem Eingangsbild ein Ausgangsbild.
4. Bau eine Bibliothek. Das Beispiel ist einfaches C99 ohne Abhängigkeit.
5. Kopier den Ordner in den Plugin-Ordner und prüf ihn dann mit `--plugin-selftest`, einmal mit und einmal ohne `--plugin-isolated`.

Das Programm gibt einem Plugin einige Funktionen: eine Log-Zeile, die Audiowerte Bass, Mitten, Höhen, Pegel und Kick, die Beat-Clock, die Reglerwerte sowie `has_capability` und `get_limits`, um zu fragen, was dieses NyrexVJ bietet. Ein Plugin, das ohne eine Fähigkeit nicht arbeiten kann, listet sie im Manifest unter `requires`, und ein unbekannter Name macht es Nicht kompatibel. Aufrufe laufen in eigenen Threads, ein Plugin darf also keinen globalen Zustand ohne Sperre halten, nicht für immer blockieren und keine Threads starten, die `destroy` überleben.

## Beispiel-Plugins {#plugin-examples}

Das Projekt hat funktionierende Plugins in C. Ein normaler Build legt sie unter `build/plugins/` ab.

- plugins/example/example_plugin.c: die Quelle Pulse (Modulation, mit den Parametern Rate und Kick mix) und die Quelle Plasma (Bild, mit Speed, Color shift und Zoom).
- plugins/example-sync/example_sync_plugin.c: eine simulierte Sitzung mit den typisierten Parametern Session tempo, Other participants und Connected. Sie hat keine Verbindung zu einem echten Programm und zeigt nur die Schnittstelle und treibt die Tests.
- plugins/example-effect/example_effect_plugin.c: der Video-Effekt Tone mit den Parametern Gain, Invert und Flip upside down (die drei Regler) und Channels (eine Liste, auf der Seite eingestellt).
- plugins/link-bridge-adapter/link_bridge_adapter.c: der Adapter für das Link-Brückenprogramm.

```
cmake -S . -B build
cmake --build build --target nyrexvj_example_plugin
```

Das Ergebnis ist der Ordner `build/plugins/nyrexvj-example` mit `plugin.json` und der Bibliothek. Kopier ihn in den Plugin-Ordner.

## Offizielle Plugins {#official-plugins}

Offizielle Plugins des NyrexVJ-Projekts liegen in einem eigenen Repository, [NyrexVJ-Plugins auf GitHub](https://github.com/MarlonXDev/NyrexVJ-Plugins). Bisher sind es drei:

- **Beat Patterns** bringt fünf Modulationsquellen, die dem Beat folgen: einen Puls auf jeden Beat oder Takt, einen Offbeat-Puls, ein Gate-Muster, einen Aufbau über mehrere Takte und einen Zufallswert, der sich auf dem Beat ändert.
- **Countdown** ist eine Bildquelle mit großen leuchtenden Ziffern auf durchsichtigem Hintergrund. Sie zählt bis zu einer Uhrzeit herunter, läuft als Timer oder zeigt die Uhr und blinkt, wenn die Zeit abgelaufen ist.
- **VHS** ist ein Videoeffekt mit verlaufenden Farben, Tracking-Fehlern und Zeilen. Er läuft auf der Grafikkarte und hat ohne sie einen langsameren Ersatz.

In Einstellungen, Plugins installiert der Block Offizielle Plugins sie. Geladen wird erst, wenn du Offizielle Plugins anzeigen drückst. Dann kommt die Liste aus dem neuesten Release des Repositorys und zeigt jedes Plugin mit Version und kurzer Beschreibung. Installieren lädt die Datei für dieses System, prüft Größe und SHA-256-Prüfsumme gegen die Liste und legt sie in den Plugin-Ordner. Ein frisch installiertes Plugin ist ausgeschaltet; schalte es weiter unten ein wie jedes andere Plugin. Steht eine neuere Version in der Liste, heißt der Knopf Aktualisieren auf und die Version. Schalte das Plugin vorher aus und aktualisiere es dann. Lässt sich die Liste nicht laden, steht das im Block, und der Rest des Programms läuft weiter.

Du kannst auch eine Zip-Datei von der Release-Seite des Repositorys laden und in den Plugin-Ordner entpacken, siehe [Installieren und entfernen](#plugins/plugin-install). Die Downloads gibt es für Windows und Linux (64 Bit).

Die Plugins in diesem Repository dürfen kostenlos mit NyrexVJ benutzt werden, bei privaten und bei bezahlten Shows. Sie zu ändern, weiterzugeben oder anderswo zu veröffentlichen braucht die schriftliche Erlaubnis von MarlonXDev, verlinke stattdessen das Repository. Die genauen Bedingungen stehen in der Lizenzdatei des Repositorys. Das ist anders als bei NyrexVJ selbst, das unter der MIT-Lizenz steht.

## Dateien und Startoptionen {#plugin-files}

- `plugins/<Ordner>/plugin.json` ist das Manifest eines Plugins.
- `plugins/config.json` hält, welche Plugins aktiviert sind, welche davon in eigenem Prozess laufen, welche Quelle in welchem Slot sitzt, die Parameterwerte und die Sync-Wahl.
- `plugins/disabled.json` listet die Plugins im Sicheren Modus.
- `--no-plugins` schaltet alle Plugins für einen Lauf ab, und die Seite sagt es.
- `--plugin-selftest ORDNER` lädt das Plugin in ORDNER, führt die Prüfungen aus und endet bei einem Fehler mit 1. Mit `--plugin-isolated` läuft das Plugin in einem eigenen Prozess. Siehe [Kommandozeile](#cli).

## Was nicht geprüft und nicht ausprobiert ist {#plugin-tried}

- NyrexVJ hindert ein Plugin nicht daran, etwas Schädliches zu tun, sondern nur daran, das Bild aus Versehen zu blockieren oder zu beschädigen. Ein Plugin, das in fremden Speicher schreibt, kann das Programm trotzdem zum Absturz bringen. Das Programm prüft den Bildpuffer, nicht den übrigen Speicher.
- Plugins wurden unter Linux mit den Beispiel-Plugins und mit Test-Plugins ausprobiert, die jede Regel absichtlich brechen. Die Plugin-Tests laufen auch unter Windows im automatischen Build durch (eine `.dll` laden, der Absturz-Handler, der Hänger-Test). Niemand hat unter Windows ein Plugin von Hand benutzt.
- Der eigene Prozess wurde unter Linux mit Test-Plugins ausprobiert, die abstürzen, hängen, zu viel Speicher verlangen und das Protokoll brechen. Unter Windows ist er gleich gebaut und läuft durch dieselben automatischen Tests. Dort hat ihn niemand gemessen oder von Hand benutzt.
- Bisher hat kein Plugin von außen die Schnittstelle benutzt, nur die Beispiele und die Test-Plugins.
- Sync-Plugins und Video-Effekte haben die offenen Grenzen aus den Hinweisen oben: keine echte Gegenstelle, keine Grafikkarte.

# Einstellungen im Überblick {#settings}

## Einstellungen öffnen {#settings-open}

Öffne die Einstellungen über das Menü Einstellungen oder mit `Strg+,`. Das Fenster hat links eine Liste von Seiten.

Es gibt keine Schaltfläche Übernehmen oder Speichern. Eine Änderung wirkt sofort, und NyrexVJ schreibt sie gleich in `settings.json`, siehe [Dateien und der Datenordner](#files). Nur zwei Optionen warten auf den nächsten Start, und die Tabellen unten sagen, welche. Das Fenster öffnet sich höchstens 880 mal 580 Pixel groß, wird auf einem kleinen Bildschirm kleiner, und `Esc` schließt es, wenn kein Textfeld aktiv ist. Mit `--settings IDX` kannst du es von der Befehlszeile auf einer Seite öffnen, die Seiten ab 0 in der Reihenfolge der Tabelle gezählt, siehe [Die Befehlszeile](#cli/cli-windows).

| Seite | Was du findest |
| --- | --- |
| Allgemein | Sprache, letzte Sitzung wiederherstellen, Ausgabefenster beim Start öffnen, Decks |
| Aussehen | Farbthema, Oberflächengröße und Bildschirmskalierung, Kontrast, Tastaturbedienung, Statusleiste, Fensteranordnung zurücksetzen und deine Arbeitsbereiche (auch exportieren und importieren) |
| Audio | Audioquelle, Verstärkung, Glättung, Beat-Schwelle, BPM mit Audio synchronisieren |
| Ausgabe | Qualität und Auflösung, Spout, NDI, bis zu vier Ausgabefenster mit Slices, Mapping, Überblendung, Venue-Setups und Frame-Lock |
| Aufnahme | Format, Größe, Bildrate, Qualität, Ton, Ordner und die Aufnahme-Schaltflächen |
| Steuerung | MIDI, OSC-Ein- und Ausgang, die Web-Oberfläche und ihr Token |
| Bühne | Art-Net, der DMX-Streifen, VRChat-Parameter, Kanäle und Testbilder |
| Sync | Clock-Quelle, Timecode, MIDI-Clock, Pro DJ Link, Ableton Link, Mixxx, die Cue-Liste |
| Updates | Update-Kanal, automatische Prüfungen und Downloads, der Update-Status |
| Tastenkürzel | Deine Tastenkürzel: ändern, leeren oder zurücksetzen |
| Leistung | Bildratenbegrenzung, Bildzeit-Budget, Renderqualität, Text und Partikel, gemessene Bildzeiten, Speicher, Video und FFmpeg, DXV-Umwandlung |
| Plugins | Installierte Plugins und ihre Quellen |
| Info | Version, Links, der Datenordner |
| Fehlerbericht | Systemangaben, Fehler aus dem Log, eine Berichtsdatei für GitHub |

![Die Seite Allgemein in den Einstellungen](settings-general.webp)

Jede Tabelle unten hat dieselben Spalten: den Namen, wie die Seite ihn zeigt, was er tut, und seinen Standard mit dem Bereich oder den Auswahlmöglichkeiten. Einstellungen, die ein eigenes Fenster haben, wie das Clip-Fenster oder das Audio-Fenster, werden hier nicht wiederholt. Sie verweisen auf das Kapitel, das sie erklärt.

## Allgemein {#settings-general}

Sprache, Startverhalten und Decks.

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| Sprache | Die Sprache der Oberfläche. Englisch, Deutsch, Spanisch, Französisch, Italienisch, Portugiesisch, Niederländisch, Japanisch, Polnisch, Russisch, Türkisch, Schwedisch, Tschechisch, Dänisch, Koreanisch, Chinesisch und jede Datei im Sprachordner | Englisch. Wirkt sofort |
| Sprachordner öffnen | Öffnet den Ordner für deine eigenen `.json`-Sprachdateien | Schaltfläche |
| Übersetzungsvorlage exportieren | Schreibt `template.json` in den Sprachordner, zum Kopieren, mit einem Code und einem Namen versehen und übersetzen | Schaltfläche |
| Sprachen neu laden | Liest die Sprachdateien neu ein, nachdem du eine hinzugefügt oder geändert hast | Schaltfläche |
| Letzte Sitzung beim Start wiederherstellen | Öffnet die Decks und Layer genau so, wie du sie verlassen hast | An |
| Ausgabefenster beim Start öffnen | Öffnet das Ausgabefenster, wenn NyrexVJ startet. Es gilt nicht, wenn du mit `--no-update-check` oder `--frames` startest | Aus |

Die Übersetzungen außer Englisch und Deutsch sind maschinell unterstützt und nicht von Muttersprachlern geprüft, und Japanisch, Koreanisch, Chinesisch, Russisch, Polnisch, Tschechisch und Türkisch brauchen eine Systemschrift mit ihren Buchstaben. Wie du eine eigene Sprache schreibst, steht in [Sprachen](#languages). Die Seite endet mit einem Hinweis, dass du bis zu 16 Decks einrichten kannst, siehe [Decks](#decks).

## Aussehen {#settings-appearance}

Das Farbthema ändert den Akzent der ganzen Oberfläche und sonst nichts. Es gibt elf Themen: Arena (der Standard, ein dunkles Türkisgrün), Studio, Orange, Blau, Rot, Grün, Lila, Pink, Cyan, Gold und Mono. Alle haben das Aussehen von Resolume Arena: neutrale Grautöne, flache Ecken und die Sans-Serif-Schrift des Systems. Eine Einrichtung, die vor 0.60.0 Studio benutzt hat, wird einmal auf Arena umgestellt. Hoher Kontrast behält seine eigenen hellen Umrandungen. Dieselbe Seite hat den hohen Kontrast, die Tastaturbedienung, das Zurücksetzen der Fensteranordnung und die Arbeitsbereiche; siehe [Oberfläche, Arbeitsbereiche und Barrierefreiheit](#interface). Die Oberflächengröße und die Bildschirmskalierung stehen auf derselben Seite, siehe [Oberflächengröße und Bildschirmskalierung](#interface/interface-size).

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| Farbthema | Die Akzentfarbe der Oberfläche, mit einer Vorschau der Bedienelemente | Arena. Elf Themen |
| Fensterposition merken | Öffnet das Hauptfenster dort, wo du es verlassen hast | Aus |
| Hoher Kontrast | Helle Umrandungen und stärkere Farben für bessere Lesbarkeit | Standard |
| Tastaturbedienung | Mit der Tastatur durch die Oberfläche gehen, siehe [Tastaturbedienung](#interface/keyboard-nav) | Aus |
| Statusleiste anzeigen | Zeigt die Leiste unten oder blendet sie aus | An |
| Fensteranordnung zurücksetzen | Setzt alle Panels wieder an ihre Standardplätze | Schaltfläche |
| Arbeitsbereiche | Die Anordnung unter einem Namen speichern, laden, als `.nyxlayout`-Datei exportieren, eine über ihren Pfad importieren, eine löschen (es fragt Wirklich löschen?) und den Exportordner öffnen | |

## Audio {#settings-audio}

Audioquelle, Pegel und Beat-Erkennung. Dieselben Regler sind im Audio-Fenster, und [Audio-Eingang und Analyse](#audio) erklärt, was sie tun. Die Seite beginnt mit der Quelle und ihrer Pegelanzeige.

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| Audioquelle | Woher der Ton kommt: Aus, Demo-Signal, Systemaudio (was dein PC abspielt) oder ein Eingang wie ein Mikrofon oder ein Line-In. Geräte aktualisieren sucht erneut nach Geräten | Wähle eine |
| Verstärkung | Hebt oder senkt den Pegel, den die Analyse sieht | 1,0. 0,1 bis 8,0 |
| Glättung | Macht die Bänder ruhiger | 0,5. 0 bis 1 |
| Beat-Schwelle | Bestimmt, wie leicht ein Beat gefunden wird | 0,5. 0 bis 1 |
| BPM mit Audio synchronisieren | Setzt die BPM der Show auf das erkannte Tempo | Aus |
| Beat-Verfolgung | Klassisch oder Verbessert | Klassisch |
| Audio-Latenz | Verschiebt den Beat gegen den Ton. Nur mit Verbessert | 0 ms. -250 bis 250 ms |
| Kanal | Mischung, Links oder Rechts analysieren | Mischung |
| Trennung Bass und Mitten | Die Frequenz, an der Bass endet und Mid beginnt | 150 Hz. 60 bis 400 Hz |
| Trennung Mitten und Höhen | Die Frequenz, an der Mid endet und High beginnt | 2000 Hz. 800 bis 6000 Hz |
| Weitere Eingänge und Mix | Bis zu vier Eingänge und ein Mix aus allen. Jeder weitere Eingang hat eine Verstärkung (0,1 bis 8), Im Mix und Steuert die Show. Quelle der Aufnahme wählt den Eingang, der in Aufnahmen geht, und ist gesperrt, solange eine Aufnahme läuft | |
| Verlorene Geräte wieder verbinden | Verbindet einen Eingang wieder, wenn er zurückkommt | An |

## Ausgabe {#settings-output}

Ausgabefenster, Auflösung und Spout. Der erste Teil ist die Ausgabesteuerung, die auch im Ausgabe-Panel sitzt. Sie ist unter [Ausgabe, Projektoren und Streams](#outputs) erklärt. Der zweite Teil ist die Bildqualität und die Wege, das Bild an andere Programme zu schicken.

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| Ausgabefenster | Alle öffnen und Alle schließen, Vollbild oder Fenster. In einem Ausgabefenster schaltet `F11` den Vollbildmodus auf dem Bildschirm um, auf dem das Fenster liegt, und `Esc` verlässt ihn | |
| Ein Tab pro Ausgang | Bis zu vier Ausgänge. Jeder hat Diesen Ausgang verwenden, Öffnen oder Schließen, Testbild, den Bildschirm, auf dem er sich öffnet, Verzögerung in Bildern, einen NDI-Namen und die Slices, das Mapping und die Überblendung des Ausgangs | |
| Frame-Lock | Auf allen Ausgängen dasselbe Bild zeigen, Sync-Balken, um die Tausch-Zeiten zu filmen, und eine Genlock-Zeile. Die Genlock-Zeile sagt immer Nicht aktiv und warum, weil NyrexVJ kein Genlock hat | An |
| Mehrere Projektoren | Spalten, Zeilen und Überlappung (0 bis 40 Prozent), und Ausgänge anordnen legt die Ausgänge in ein Raster | |
| Venues | Das ganze Ausgabe-Setup unter einem Namen speichern und laden | |
| Auflösung | Die Bildgröße der Show: 960 x 540, 1280 x 720, 1920 x 1080, 2560 x 1440 oder 3840 x 2160. Sie wird mit der Show gespeichert, ein Preset kann sie also setzen | 1920 x 1080 |
| Mit Bildschirmfrequenz synchronisieren (VSync) | Wartet auf den Bildschirm. Schalte es aus, um so schnell wie möglich zu rendern | An |
| Bildratenbegrenzung | 30, 60, 90, 120, 144 oder Unbegrenzt | 60 |
| Spout (OBS) | Nur Windows. Per Spout an OBS senden, Sendername und die Schaltfläche OBS-Spout-Plugin | Aus, Name NyrexVJ |
| NDI | Über NDI senden, NDI-Name. Fehlt die NDI-Laufzeit, sagt die Seite das und bietet NDI Tools herunterladen und Erneut suchen an | Aus, Name NyrexVJ |
| Netzwerk-Ausgabe (SRT, RTSP) | Adresse, Profil (Niedrige Latenz, Ausgewogen oder Weich), Codec (h264, h264-gpu oder hevc-gpu, soweit dein Computer sie hat), Größe (640 x 360, 854 x 480, 1280 x 720 oder 1920 x 1080), Bildrate (24, 25, 30, 50 oder 60), Qualität (0 bis 100) und Netzwerk-Ausgabe starten und Netzwerk-Ausgabe beenden | Ausgewogen, h264, 1280 x 720, 30, Qualität 60 |
| Video-Verbindungen | Je eine Zeile für Netzwerk, NDI und SDI (Blackmagic DeckLink) mit ihrem Zustand; mit einem FFmpeg mit DeckLink-Unterstützung das SDI-Gerät, der Modus, Start und die Zähler | |

Die Netzwerk-Ausgabe sendet nur das Bild, ohne Ton. NyrexVJ betreibt keinen eigenen RTSP-Server, die Adresse ist also eine, die ein Empfänger anbietet, und die Seite warnt, wenn deine Wahl auf diesem Computer einen Port öffnet. Siehe [Netzwerk-Ausgabe: SRT und RTSP](#live-sources/network-output), [Ausgabe, Projektoren und Streams](#outputs) und docs/KNOWN_ISSUES.md für das, was offen ist.

## Aufnahme {#settings-recording}

Das fertige Bild in eine Videodatei aufnehmen. [Die Ausgabe aufnehmen](#recording) hat die Einzelheiten.

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| Format | H.264 MP4, H.264 MP4 (GPU), HEVC MP4 (GPU), ProRes 422 HQ MOV, ProRes 4444 MOV, HAP MOV, HAP Alpha MOV, HAP Q MOV, Motion JPEG MOV, FFV1 MKV, VP9 MKV. Es sind nur die Formate aufgelistet, die auf diesem Computer mit seinem FFmpeg funktionieren | H.264 MP4 |
| Größe | Wie die Ausgabe, 1280 x 720, 1920 x 1080, 2560 x 1440, 3840 x 2160 oder Benutzerdefiniert bis 7680 | Wie die Ausgabe |
| Bildrate | 24, 25, 30, 48, 50, 60, 90 oder 120 | 60 |
| Qualität | Für die Formate, die sie nutzen | 70. 0 bis 100 |
| Ton aufnehmen | Fügt den Audio-Eingang der Datei hinzu. Das Demo-Signal wird nicht aufgenommen | An |
| Datei nach einem Absturz lesbar halten | Schreibt in Stücken, für die Formate, die das erlauben | An |
| Ordner | Wohin Aufnahmen gehen. Ordner öffnen, Standard und Freier Speicherplatz helfen dabei | `Recordings` im Datenordner |
| Aufnahme starten und Aufnahme beenden | `Strg+Umschalt+R` tut dasselbe. Abbrechen und löschen wirft die Datei weg | Schaltflächen |

## Steuerung {#settings-control}

NyrexVJ mit OSC und MIDI spielen und für andere Geräte öffnen. Der Kopf der Seite, Netzwerkzugriff, listet jeden Teil auf, der Verbindungen von anderen Computern annimmt. Keine dieser Verbindungen ist verschlüsselt, nutze sie also in einem Netzwerk, dem du vertraust, siehe [Steuerung](#control).

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| OSC-Nachrichten empfangen | Auf OSC hören. Die Adressen beginnen mit `/nyrex/`, und ein Klick auf eine kopiert sie | Aus |
| Port (OSC) | Der UDP-Port, auf dem gehört wird | 9010. 1 bis 65535 |
| Nachrichten von anderen Computern annehmen | Ohne sie kann nur dieser Computer senden | Aus |
| Web-Oberfläche | Schaltet die Web-Oberfläche mit ihrer REST-API und dem WebSocket ein | Aus |
| Port (Web) | Der Port der Web-Oberfläche | 9020. 1024 bis 65535 |
| Andere Geräte im Netzwerk erlauben | Ohne sie erreicht nur dieser Computer die Web-Oberfläche | Aus |
| Änderungen über den WebSocket erlauben und Erlaubte Web-Origins | Was der WebSocket darf und welche Webseiten sich verbinden dürfen | |
| Token | Anzeigen oder Verbergen, Token kopieren, Web-Oberfläche öffnen und Neues Token | Wird für dich erzeugt |
| OSC-Ausgabe | Sendet Werte hinaus. Adresse und Port, Updates pro Sekunde, Spektrumbänder senden und die zu sendenden Parameter, jeder als `/nyrex/out/param/<Name>` | Aus, 127.0.0.1, Port 9011, 60 pro Sekunde (10 bis 120), Bänder an |
| MIDI | Gerät und Geräte aktualisieren. Rückmeldung an den Controller senden und das Rückmelde-Gerät lassen Tasten am Controller leuchten. Die Rückmeldung funktioniert nur unter Windows | Rückmeldung aus |
| Controller-Profile | Einen Satz Zuordnungen als Profil speichern und laden | |
| Zuordnungen | Die Liste der MIDI- und OSC-Zuordnungen mit Lernen, Invertieren und Entfernen, und Zuordnung hinzufügen | |
| DMX-Eingang | DMX über Art-Net empfangen, Port, Pakete von anderen Computern annehmen, DMX-Zuordnung hinzufügen, Per Nummer hinzufügen und 16 Bit. Bis zu 16 Universen lassen sich lernen, mit Nummern von 0 bis 32767 | Aus, Port 6454 |

## Bühne {#settings-stage}

DMX für Bühnenlicht, der VRSL-Streifen und VRChat. [Bühne, DMX und VRChat](#stage) erklärt, wie du es nutzt. Solange die Schalter aus sind, wird nichts gesendet, und nichts davon wurde mit echten Lichtern oder einer echten VRSL-Welt ausprobiert.

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| Art-Net senden | Sendet das Pixel-Mapping und die Kanäle als Art-Net | Aus |
| Adresse, Port, Net, Erstes Universum | Wohin gesendet wird und ab welchem Universum | 127.0.0.1, Port 6454, Net 0, Universum 0 |
| Pakete pro Sekunde | Die Senderate | 30. 1 bis 44 |
| Streifen ins Video zeichnen | Zeichnet den DMX-Streifen von VRSL ins Bild. Er ist 120 x 13 Blöcke groß, die Ausgabebreite sollte also ein Vielfaches von 120 sein | Aus |
| Position | Oberer Rand oder Unterer Rand | Oberer Rand |
| Kanalanordnung | Universen direkt hintereinander (512 Zellen) oder 40 Spalten pro Universum (520 Zellen) | Direkt hintereinander |
| VRChat-Bühnenwerkzeug öffnen | Öffnet das Fenster des Werkzeugs | Schaltfläche |
| Testmuster | Aus, Alle 255, Rampe oder Lauflicht | Aus |
| Kanäle | Die Spuren (bis zu 128 über 4 Universen mit je 512 Kanälen), jede mit einer Quelle und auf Wunsch 16 Bit | |
| An VRChat senden | Sendet Avatar-Parameter als OSC. Adresse, Port, Updates pro Sekunde und eine Liste von bis zu 32 Parametern, jeder ein Float, Bool oder Int. Ein Name, den VRChat nicht annehmen würde, zeigt Ungültiger Name | Aus, 127.0.0.1, Port 9000, 30 pro Sekunde (1 bis 60) |

## Sync {#settings-sync}

Beat-Clock, Timecode, DJ-Player und Cues. [Sync, Tempo und DJ-Technik](#sync) erklärt jede Quelle. Keine der Quellen für DJ-Technik wurde mit echten Geräten ausprobiert.

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| Clock-Quelle | Woher der Beat kommt: Automatisch, Manuell, Audio, MIDI-Clock, Timecode, Pro DJ Link, Netzwerk, Ableton Link, Mixxx oder Plugin-Sync | Manuell |
| Latenz | Verschiebt den Beat gegen die Quelle | 0 ms. -500 bis 500 ms |
| Am Taktanfang ausrichten | Wartet auf den Taktanfang, wenn die Clock wechselt | An |
| Timecode | Das LTC-Eingangsgerät und MTC. Laufen beide, gewinnt LTC | |
| Auf Pro-DJ-Link-Beats hören | Hört auf UDP-Port 50001. Player folgen nimmt Automatisch oder Player 1 bis 6 | Aus |
| Auf StageLinq-Geräte hören | Hört auf Denon-Geräte | Aus |
| Ableton Link folgen | Schläge pro Takt (1 bis 16), Mein Tempo an Link senden und Play und Pause teilen. Die offiziellen Builds lassen Link weg und bieten für die Link-Brücke Ableton Link installieren... und Ableton Link benutzen | Aus, 4 Schläge |
| Mixxx folgen | Das Gerät, das Deck (Automatisch oder 1 bis 4) und Diagnose kopieren | Aus |
| Netzwerk-Sync | Rolle (Aus, Master oder Follower), ein Name, die Adresse des Masters, Port (1024 bis 65535), Andere PCs im Netzwerk zulassen, was gefolgt wird (den Reglern, Decks und Clips, Takt, Tempo und Timecode) und der Schlüssel | Aus, Port 9030 |
| Cue-Liste | Cues ausführen schaltet die Cue-Liste ein oder aus | An |

Hot-Standby und Zusammenarbeit haben eigene Fenster. Siehe [Netzwerk-Sync](#sync/sync-network), [Hot-Standby](#sync/sync-failover) und [Zusammenarbeit](#sync/sync-collab).

## Updates {#settings-updates}

Update-Kanal und automatische Updates. Einzelheiten stehen unter [Updates](#install/updates-intro).

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| Kanal | Neuester Build (jeder Commit) oder Stabile Releases | Neuester Build |
| Beim Start nach Updates suchen | Sucht nach einer neuen Version, wenn NyrexVJ startet | An |
| Updates automatisch herunterladen | Braucht die Prüfung. Die neue Version wird im Hintergrund vorbereitet, und du entscheidest, wann du neu startest | An |
| Jetzt prüfen, Herunterladen und installieren, Jetzt neu starten, Download-Seite öffnen | Die Schaltflächen zum angezeigten Status, mit den Release-Notizen | |
| Versionen | Die Liste aller Versionen mit den Schaltflächen Versionsliste laden, Zurück auf Version, Auf Version wechseln und Neuesten Build installieren, siehe [Updates](#install/updates-intro) | Vor dem Druck auf Versionsliste laden wird nichts geladen |

Eine Update-Karte erscheint außerdem oben rechts, wenn eines verfügbar ist, geladen wird oder installiert ist, und Später legt sie weg.

## Tastenkürzel {#settings-shortcuts}

Tastenkürzel für den Live-Einsatz. Die Seite listet jede Aktion nach Bereich. Klicke auf ein Feld, drücke die neue Taste, und `Esc` bricht ab. Leeren entfernt eine Taste, Standard stellt eine wieder her, Alle Tastenkürzel zurücksetzen stellt alle wieder her, und Presets wechselt zwischen Sätzen von Tastenkürzeln. Eine Liste Feste Tastenkürzel zeigt die Tasten, die sich nicht ändern lassen. Alle Tasten stehen unter [Tastenkürzel und Maus](#shortcuts), und wie du sie änderst, steht unter [Eigene Tastenkürzel](#interface/own-shortcuts).

## Leistung {#settings-performance}

Bildzeit, Budget und Speicher. Diese Seite ist lang, und [Leistung](#performance) erklärt jede Gruppe und was sie kostet. Die Gruppen in der Reihenfolge der Seite:

| Gruppe | Was sie enthält | Standard und Bereich |
| --- | --- | --- |
| Bildrate | Bildratenbegrenzung und VSync, wie auf der Seite Ausgabe | 60, VSync an |
| Video-Wiedergabe | Video-Decoder (Automatisch, Hardware bevorzugen oder Software erzwingen), Grafikkarte für die Decodierung, Videofarben auf der Grafikkarte umrechnen, Nächsten Clip jedes Layers vorbereiten, HAP-Videos komprimiert hochladen, Hardware-Decodierung testen und der Videos-Monitor | Automatisch, die anderen vier an |
| Farbe | Farbstufe mit LUT (experimentell), LUT-Stärke, HDR-Videos auf SDR abbilden (Tone Mapping), Referenzweiß (80 bis 400 Nits), Spitzenhelligkeit des Videos (400 bis 4000 Nits), Spitzenhelligkeit und Primärfarben aus der Videodatei übernehmen, Tone Mapping (Weiche Schulter oder Filmic), Komposition in linearem Licht (experimentell), Werte über Weiß (Clip, Weiche Schulter oder Filmic) und Weißpunkt (1,5 bis 16 mal Weiß) | LUT aus, HDR-Tone-Mapping aus bei einer alten Einstellungsdatei und an bei einer neuen Installation, 203 Nits, 1000 Nits, lineares Licht aus, Clip, 4,0 |
| Optischer Fluss | Aus, Bilder dazwischenrechnen, Bewegungsunschärfe oder Bewegungsvektoren anzeigen, Qualität (Schnell, Ausgewogen oder Fein), Grafikspeicher-Grenze (32 bis 2048 MB), Verschluss (0 bis 100 Prozent) und die Regel für Szenenschnitte | Aus, 256 MB, 50 |
| Personenerkennung | Aus, Hintergrund-Differenz (ohne Modell) oder KI-Modell, mit einem einmaligen Download, der deine Zustimmung braucht, und Bildquelle, Qualität, Analyse-Rate (pro Sekunde), Empfindlichkeit, Weichheit und Stabilität (0 bis 100) | Aus, je 50 |
| Tiefe für Effekte | Aus oder an, mit einem einmaligen Download des Tiefenmodells, der deine Zustimmung braucht, und Tiefenbilder pro Sekunde (1 bis 30), siehe [Tiefen-Effekte](#effects/depth-effects) | Aus, 5 |
| DXV-Videos in HAP umwandeln | Importmodus (Aus, Nachfragen oder Automatisch), HAP-Format, Größenlimit des Zwischenspeichers (256 bis 51200 MB), Zwischenspeicher-Ordner öffnen, Zwischenspeicher leeren und Bibliothek jetzt umwandeln | Nachfragen, 4096 MB |
| FFmpeg | Status, FFmpeg herunterladen und einrichten, Von Hand einrichten, FFmpeg-Ordner öffnen und Erneut prüfen | |
| Grafiktreiber | Grafiktreiber-Resets erkennen. Es gilt beim nächsten Start von NyrexVJ | Aus |
| Ausgabe- und Speicherwächter | Ausgabebild überwachen und Bei knappem Speicher warnen | Beide aus |
| Bildzeit-Budget | Ziel-Bildrate (30, 45, 60, 90, 120 oder 144) und Zeiten in der Statusleiste zeigen | 60, an |
| Renderqualität | Layer-Auflösung: Volle Qualität, Ausgewogen (75 %), Leistung (50 %) oder Automatisch | Volle Qualität |
| Text und Partikel | Partikel-Obergrenze pro Ebene (64 bis 16384), Experimentelle GPU-Partikel, Grafikspeicher für GPU-Partikel (8 bis 512 MB) und Text- und Partikel-Clips in der Bibliothek zeigen. Das Letzte gilt beim nächsten Start von NyrexVJ | 2048, aus, 64 MB, an |
| Gemessen | Bildabstand, CPU-Arbeit und GPU-Zeit als Mittel, Langsamste 5 %, Langsamste 1 % und Schlechtester, und der Anteil der Bilder innerhalb des Budgets. Messung neu starten beginnt von vorn, und Jeden Render-Durchlauf messen zeigt Wohin die GPU-Zeit geht | Die Durchlauf-Messung ist bei jedem Start aus |
| Speicher | Eine Schätzung von Grafikspeicher, Videospeicher und Programmspeicher, und vier Schalter für 3D-Szenen: Musik bewegt 3D-Materialien, Kamerabewegung in 3D-Szenen, Gemeinsame 3D-Welten und Geometrie-Graphen | Alle vier an |
| Rückkopplung | Das Speicherbudget für Rückkopplungs-Puffer (0 ist aus, 64 bis 8192 MB), Rückkopplungs-Puffer wiederverwenden, Trails und Hue Feedback verblassen nach Zeit, Genaue Abnahme nach Zeit, Rückkopplung einfrieren und Rückkopplung zurücksetzen | 256 MB, Wiederverwenden an, die beiden Zeit-Schalter aus |
| Render-Graph | Durchläufe überspringen, die nur kopieren | An |
| Grafikspeicher und Datenverkehr | Was der Treiber sagt gegen die Schätzung von NyrexVJ, Speicherbudget (0 = aus, 256 bis 65536 MB), Nicht benutzte Clips freigeben, wenn das Budget überschritten ist und Zusätzlich die Ebenenauflösung senken, wenn es immer noch zu viel ist | Budget aus, Freigeben an, Auflösung senken aus |
| Warnungen | Warnungen in der Statusleiste zeigen, und die Warngrenzen: langsame Bilder (110 bis 400 Prozent des Budgets), verworfene Bilder pro Minute (1 bis 120) und genutztes Speicherbudget (50 bis 99 Prozent) | An, 150, 5, 85 |
| Last | Ebenen im Bild, Effekt-Durchläufe und Render-Durchläufe pro Bild | Nur Zahlen |

## Plugins {#settings-plugins}

Zusätzliche Modulationsquellen und Bildquellen aus Plugin-Dateien. Ein Plugin ist nativer Code, der in NyrexVJ läuft, nutze also nur Plugins aus Quellen, denen du vertraust, siehe [Plugins](#plugins).

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| Plugin-Ordner öffnen und Neu einlesen | Öffnet den Ordner und liest ihn neu ein | Schaltflächen |
| Installierte Plugins | Jedes Plugin hat Aktivieren und In eigenem Prozess ausführen. Ein gescheitertes Plugin hat Wieder aktivieren | Plugins starten aus |
| Modulationsquellen | Plugin 1 bis 8, nutzbar wie jede andere Modulationsquelle | |
| Bildquellen | Quelle 1 bis 4, die Plugin-Quelle 1 bis 4 in der Bibliothek speisen, und Zur gewählten Ebene hinzufügen oder Zum Master hinzufügen für Plugin-Effekte | |
| FFGL-Plugins (experimentell) | FFGL-Plugins laden, FFGL-Ordner öffnen, Neu einlesen und die Liste der Dateien, siehe [FFGL-Plugins](#shaders/ffgl-plugins) | Aus |
| Audio-Plugins, CLAP und VST3 (experimentell) | Audio-Plugins laden (CLAP und VST3), CLAP-Ordner öffnen, VST3-Ordner öffnen, Neu einlesen und die Liste der Plugins, siehe [Clip-Ton](#video/clip-sound) | Aus |

## Info {#settings-about}

Version und Links. Sie zeigt die Version und die Build-Nummer, Was ist neu, GitHub und Releases, und den Datenordner mit seinem Pfad. Der Pfad ist der Ordner, der unter [Dateien und der Datenordner](#files) beschrieben ist.

## Fehlerbericht {#settings-report}

Die Systemangaben, die Fehler und Warnungen aus dem Log, ein Absturz der letzten Sitzung, und Berichtsdatei erstellen, Datei zeigen, Text kopieren und Auf GitHub melden. [Einen Bericht sammeln](#troubleshooting/trouble-report) erklärt sie.

# Oberfläche, Arbeitsbereiche und Barrierefreiheit {#interface}

Dieses Kapitel handelt vom Programm rund um deine Clips: die Fenster auf dem Bildschirm und wo sie sitzen, Arbeitsbereiche, die du speichern und an andere schicken kannst, das Aussehen und die Farbthemen, die Größe der Oberfläche, Kontrast und Tastaturbedienung, deine eigenen Tastenkürzel, das Fenster Arbeit wiederherstellen nach einem Absturz und was du tun kannst, wenn eine Anordnungs- oder Einstellungsdatei beschädigt ist. Es sagt auch, was für Menschen nicht funktioniert, die mehr brauchen, und was auf echten Bildschirmen nicht ausprobiert wurde.

## Werkzeugfenster {#tool-windows}

Fenster, die du für eine einzelne Aufgabe öffnest (Einstellungen, Creator, das Handbuch, der Shader-Editor, der Node-Editor, die Zeitleiste und ähnliche), haben rechts in der Titelleiste einen Schließen-Knopf, ein kleines X. Klick darauf oder drücke `Esc`, solange ein solches Fenster vorn liegt und kein Feld bearbeitet wird, dann schließt sich das Fenster. Die Fenster mit einem Menüeintrag mit Häkchen (Video-Routing, Hot-Standby, das Zeitleistenfenster und der Node-Effekt-Editor) schließen sich auch, wenn du diesen Eintrag noch einmal wählst; die anderen öffnest du wieder über das Menü, mit dem du sie geöffnet hast.

## Das Menü Ansicht {#view-menu}

Das Menü Ansicht steht zwischen Bearbeiten und Ausgabe. Es hat alles aus diesem Kapitel, das du in einer Sekunde erreichen willst:

| Eintrag | Was er tut |
| --- | --- |
| Arbeitsbereiche | Listet deine gespeicherten Arbeitsbereiche, speichert die aktuelle Anordnung unter einem Namen und öffnet den Ort, an dem du sie verwaltest |
| Fenster | Ein Haken für jedes der 10 Hauptfenster blendet es aus oder ein, und Alle Fenster einblenden holt jedes Fenster zurück, siehe [Die Fenster und wo sie sitzen](#interface/default-layout) |
| Fensteranordnung zurücksetzen | Stellt die Hauptfenster wieder in der Standardanordnung auf und blendet jedes Fenster ein, siehe [Die Fenster und wo sie sitzen](#interface/default-layout) |
| Größere Oberfläche, Kleinere Oberfläche, Normale Oberflächengröße | Ändern die Größe der ganzen Oberfläche in Schritten von zehn Prozentpunkten (`Strg+=`, `Strg+-`, `Strg+0`) |
| Hoher Kontrast | Schaltet den Look mit hohem Kontrast an oder aus |
| Tastaturbedienung | Lässt dich mit der Tastatur zwischen den Bedienelementen wechseln |
| Statusleiste anzeigen | Zeigt oder versteckt die Leiste unten |

## Die Fenster und wo sie sitzen {#default-layout}

NyrexVJ hat 10 Hauptfenster: Deck, Ausgabe, Vorschau, Master, Ebene, Clip, Trigger, Browser, Audio und Status. [Jedes Fenster und wo es startet](#tour/all-windows) zeigt, wo jedes beim ersten Start, nach Ansicht, Fensteranordnung zurücksetzen und nach einer beschädigten Anordnungsdatei sitzt. Das Deck-Fenster nimmt etwas mehr als die halbe Höhe ein, über die ganze Breite. Die Statusleiste unten ist eine Leiste und kein Fenster; du kannst sie mit Ansicht, Statusleiste anzeigen verstecken.

Die 10 Hauptfenster haben keinen Schließen-Knopf, damit keines mitten in einer Show durch einen Ausrutscher zugeht. Willst du mit weniger Fenstern arbeiten, blende einige unter Ansicht, Fenster aus: Jedes Fenster hat dort einen Haken, und Alle Fenster einblenden holt sie alle zurück. Ein ausgeblendetes Fenster wird nicht gezeichnet, die Nachbarfenster nehmen seinen Platz ein, und das Programm läuft unverändert weiter. Die Wahl wird mit der Anordnung gespeichert, ein Arbeitsbereich merkt sich also, welche Fenster an waren. Die Hauptfenster lassen sich an ihrer Titelleiste ziehen. Lass eines am Rand eines anderen Fensters los, um es daneben zu setzen, in der Mitte eines Fensters, um es dort zu einem Tab zu machen, oder an einer freien Stelle, damit es schwebt. NyrexVJ merkt sich die Anordnung in `layout_v9.ini` im Datenordner. Ist ein Fenster verloren oder die Anordnung durcheinander, setzt Ansicht, Fensteranordnung zurücksetzen alle 10 wieder ein und blendet jedes Fenster ein.

Die Mehrfenster-Option der Oberflächenbibliothek ist eingeschaltet, deshalb lässt sich ein Fenster auch aus dem Hauptfenster herausziehen. Das auf einem zweiten echten Bildschirm zu tun, wurde nicht ausprobiert.

Ist das Hauptfenster schmal, ändert sich das Deck-Fenster: Die Deck-Tabs werden zu einem Knopf mit dem aktiven Deck, und Bedienelemente am rechten Ende der Transportleiste fallen weg. Siehe [Decks wechseln](#decks/deck-switch) und [Die Transportleiste](#decks/transport-bar). Die Layer-Leiste neben dem Raster lässt sich in ihren Einstellungen schmal machen, siehe [Größe, Breite und Speichern](#clip-grid/layer-strip-settings).

## Die Zeitleiste platzieren {#timeline-dock}

Die Show-Zeitleiste öffnet sich als Fenster, das über allem schwebt. Zeitleiste, Fenster der Show-Zeitleiste anzeigen öffnet und schließt sie. Zeitleiste, Zeitleiste platzieren setzt sie, wohin du willst:

- **Unten andocken** und **Rechts andocken** legen einen neuen Block an diesen Rand des ganzen Andockbereichs. Der Block nimmt etwa ein Drittel der Höhe oder der Breite (34 Prozent), und die anderen Fenster werden um so viel kleiner.
- **Als frei schwebendes Fenster** macht sie wieder zu einem schwebenden Fenster.
- Du kannst die Zeitleiste auch an ihrem Titel in jeden Block ziehen, wie die Hauptfenster.

Verlässt die Zeitleiste ihren Block (sie schwebt wieder, wechselt an den anderen Rand oder wird geschlossen), bekommen die anderen Fenster ihre alten Größen zurück. Das klappt, solange die Zeitleiste allein in ihrem Block ist. Hast du sie von Hand in eine Gruppe von Tabs gezogen, werden die Größen nicht zurückgegeben, und das letzte Fenster der Anordnung nimmt den freien Platz. Ansicht, Fensteranordnung zurücksetzen stellt die Standardgrößen in jedem Fall wieder her. Das Andocken der Zeitleiste wurde auf einem virtuellen Bildschirm getestet, nicht auf einem echten.

## Arbeitsbereiche {#workspaces}

Ein Arbeitsbereich merkt sich, wo jedes Fenster sitzt und wie groß es ist: welche Fenster nebeneinander angedockt oder als Tabs gestapelt sind und Position und Größe der schwebenden Fenster. Er enthält keine Clips, Decks, Presets oder Einstellungen. Das Laden eines Arbeitsbereichs ändert die Anordnung und sonst nichts.

Zum Speichern wählst du Ansicht, Arbeitsbereiche, Aktuelle Anordnung speichern unter..., tippst einen Namen und drückst Enter. Du kannst es auch unter Einstellungen, Aussehen im Block Arbeitsbereiche tun, der außerdem jeden Arbeitsbereich mit seiner Bildschirmgröße, einer Schaltfläche Last (gemeint ist Laden, so steht es in der deutschen Oberfläche), einer Schaltfläche Exportieren und einer Schaltfläche Löschen zeigt. Löschen fragt noch einmal nach (Wirklich löschen?), bevor die Datei entfernt wird.

- Ein Name wird auf 40 Byte gekürzt. Zeichen, die ein Dateiname nicht haben kann (`/ \ : * ? " < > |`), werden zu Leerzeichen, und mehrere Leerzeichen werden eins. Ein Name, der danach leer ist oder den Windows reserviert (`CON`, `PRN`, `AUX`, `NUL`, `COM1` bis `COM9`, `LPT1` bis `LPT9`), wird mit einer Meldung abgelehnt. Du kannst bis zu 32 Arbeitsbereiche behalten.
- Speichern unter einem vorhandenen Namen ersetzt diesen Arbeitsbereich. Groß- und Kleinschreibung zählen als derselbe Name.
- Die Dateien sind einfacher Text, eine je Arbeitsbereich, im Ordner `workspaces` des Datenordners, zum Beispiel `workspaces/Projektor-Abend.ini`. Du kannst eine auf einen anderen PC kopieren. Die ersten Zeilen sagen, von welchem Programm und mit welcher Fenstergröße sie gespeichert wurde.
- Eine Datei, die beschädigt oder zu groß ist oder von einer neueren Version von NyrexVJ stammt, steht als Beschädigt mit dem Grund in der Liste und lässt sich nicht laden. Das Programm löscht oder ändert sie nie.
- Ein Arbeitsbereich, der vor Version 0.104.0 gespeichert wurde, hat statt des Status-Fensters die fünf kleinen Fenster Master-Pegel, Audio-Eingang, Netzwerk, MIDI und OSC. Beim Laden nimmt das Status-Fenster den Platz des ersten davon ein (Master-Pegel, wenn es da ist), es schwebt also nicht. Die Datei selbst wird nicht verändert.
- Nach einem Update, das eine neue Fensteranordnung beginnt, wird deine bisherige Anordnung als Arbeitsbereich **Before the update** behalten (aus `layout_v8.ini`, `layout_v7.ini` oder `layout_v6.ini`, die neueste, die da ist), und eine Meldung sagt es. Lade ihn über Ansicht, Arbeitsbereiche, um deine alte Anordnung zurückzubekommen. Die alte Datei bleibt, wo sie ist.
- Angedockte Fenster behalten ihre Proportionen, wenn du einen Arbeitsbereich in ein Fenster anderer Größe lädst. Schwebende Fenster behalten die Position, mit der sie gespeichert wurden. Liegt eines außer Reichweite, holt Fensteranordnung zurücksetzen die Hauptfenster zurück.

### Einen Arbeitsbereich einem Freund geben {#workspaces-share}

Exportieren macht aus einem gespeicherten Arbeitsbereich eine einzelne Datei, die auf `.nyxlayout` endet, zum Beispiel `Projektor-Abend.nyxlayout`. Sie wird in den Ordner `layouts_out` des Datenordners geschrieben, und der Ordner öffnet sich, damit du die Datei weiterschicken kannst. Gibst du vorher im Feld Exportordner (optional) einen anderen Ordner an, landet die Datei dort, und Exportordner öffnen öffnet diesen Ordner. Willst du die Anordnung teilen, die du gerade hast, speichere sie vorher als Arbeitsbereich.

Um eine erhaltene Datei zu benutzen, ziehst du sie auf das NyrexVJ-Fenster oder gibst ihren Pfad im Feld Pfad einer .nyxlayout-Datei unter Einstellungen, Aussehen, Arbeitsbereiche ein und drückst Layout importieren. Die Anordnung kommt in deine Liste; du lädst sie dort oder unter Ansicht, Arbeitsbereiche. Auf dem Bildschirm ändert sich erst etwas, wenn du sie lädst, deine eigene Anordnung bleibt also sicher.

- Ein importiertes Layout ersetzt nie eines von dir. Ist der Name vergeben, wird eine Zahl angehängt (`Projektor-Abend 2`). Ein leerer oder reservierter Dateiname wird zu `Imported layout`.
- Die Datei wird wie ein gespeicherter Arbeitsbereich geprüft, bevor sie hinzukommt. Eine Datei, die kein Layout ist, beschädigt ist, größer als 256 KB ist oder von einer neueren NyrexVJ-Version stammt, wird mit einer Meldung abgelehnt, und nichts wird hinzugefügt. Du kannst bis zu 32 Arbeitsbereiche behalten; an dieser Grenze bittet dich ein Import, zuerst einen zu löschen.
- Ein Layout enthält nur die Anordnung und die Fenstergröße, bei der es gespeichert wurde, keine Clips, keine Pfade und keine Einstellungen, daher kannst du es bedenkenlos schicken. Hat der Bildschirm deines Freundes eine andere Größe, behalten angedockte Fenster ihre Proportionen.

## Oberflächengröße und Bildschirmskalierung {#interface-size}

Einstellungen, Aussehen, Skalierung hat zwei Bedienelemente.

- **Oberflächengröße** ist ein Regler von 0,70 bis 2,50 (70 bis 250 Prozent). Er skaliert den Text, den Abstand darum, die abgerundeten Ecken, die Scrollbalken und die Fenster, die in fester Größe aufgehen. Ein Fenster geht nie größer auf als das Hauptfenster. Zurücksetzen stellt die empfohlene Größe für den Bildschirm wieder her, sie steht unter dem Regler. Das Menü Ansicht und `Strg+=`, `Strg+-` und `Strg+0` tun dasselbe in Schritten.
- **Bildschirmskalierung übernehmen** ist standardmäßig an. NyrexVJ folgt dann der Skalierung, die dein Betriebssystem für den Bildschirm des Fensters einstellt (125 Prozent sind 1,25), zusätzlich zum Regler, und es folgt auch einer Änderung, wenn du das Fenster auf einen anderen Bildschirm ziehst. Das erste Fenster wird um so viel größer gemacht, wie die Skalierung und die empfohlene Größe sagen, damit Texte und Knöpfe ihren Platz behalten. Die aktuelle Bildschirmskalierung steht neben dem Kästchen. Nimm den Haken weg, um die Oberfläche nur in der Größe des Reglers zu sehen.

Beide Einstellungen werden gespeichert. Beim ersten Start wird der Regler auf die Größe gestellt, die zum Bildschirm passt. Die Höhe des Bildschirms, geteilt durch die Bildschirmskalierung, wird mit 1080 verglichen: bis 1080 bleibt der Regler bei 1,00, ein Bildschirm mit 1200 Punkten bekommt 1,10, einer mit 1440 Punkten 1,35, einer mit 1620 Punkten 1,50, und 2,00 ist das Höchste. Die Bildschirmskalierung wird zusätzlich übernommen, ein 4K-Bildschirm mit 200 Prozent in Windows (1080 Punkte hoch) bleibt also bei 1,00 zusätzlich zu den 200 Prozent. Bei 1,00 ist der Text 13 Punkte hoch, bevor die Bildschirmskalierung dazukommt. Die Versionen 0.118.0 bis 0.119.1 haben den Text irrtümlich bei 20 Punkten beginnen lassen; der erste Start von 0.119.2 stellt eine Größe, die 0.119.0 oder 0.119.1 gespeichert hat, einmal auf die empfohlene Größe. Ein Wert, der vor 0.119.0 gespeichert wurde, bleibt, außer er liegt unter der empfohlenen Größe, und ebenso ein Wert, den du danach selbst wählst.

Die beiden Einstellungen wirken zusammen, und zusammen haben sie eine Grenze: Oberflächengröße mal Bildschirmskalierung kann nicht über 4,00 gehen. Stellst du den Regler auf 2,50 an einem Bildschirm mit 200 Prozent Skalierung, nimmt NyrexVJ in diesem Lauf 2,00 für den Regler, damit die Fenster benutzbar bleiben. Der Wert, den du am Regler gewählt hast, bleibt gespeichert und wird nicht verändert. Die Bildschirmskalierung selbst wird von 0,75 bis 4,00 übernommen.

## Fenstergröße und Fensterposition {#window-size}

NyrexVJ merkt sich die Größe seines Hauptfensters und ob es maximiert war, und öffnet beim nächsten Mal genauso. Standard sind 1600 mal 900, größer gemacht um die Bildschirmskalierung und die empfohlene Größe und an den Bildschirm angepasst, ohne Maximieren; solange das Fenster diese Größe hat, wird nichts gespeichert.

Einstellungen, Aussehen, Fenster hat eine Option, **Fensterposition merken**. Sie ist standardmäßig aus. Ist sie an, öffnet sich das Fenster auch dort, wo du es verlassen hast; ist sie aus, wählt das System den Platz und nur die Größe bleibt erhalten.

Was auch immer gespeichert wurde: Das Fenster wird immer auf einen angeschlossenen Bildschirm zurückgeholt. Ist es größer als der nutzbare Teil dieses Bildschirms (der Bildschirm ohne Taskleiste), wird es kleiner gemacht. Läge es teilweise oder ganz außerhalb, wird es nach innen verschoben. Eine Position auf einem Bildschirm, den du abgesteckt hast, wird verworfen, und das Fenster öffnet sich dort, wo das System es hinsetzt. Eine gespeicherte Größe, die Unsinn ist (unter 640 mal 360 oder viel zu groß), wird ignoriert. Ein Fenster, das minimiert ist, ändert nichts an dem, was gespeichert wird.

`NyrexVJ --reset-interface` vergisst auch die gespeicherte Größe, die Position und den Zustand maximiert und stellt die Oberflächengröße auf die empfohlene Größe.

## Aussehen und Farbe {#look-themes}

Einstellungen, Aussehen, Farbthema zeigt eine Kachel für jede Farbe: Studio, Orange, Blau, Rot, Grün, Lila, Pink, Cyan, Gold, Mono und Arena. Arena ist die Farbe einer neuen Installation. Ein Klick auf eine Kachel ändert die Farbe sofort und speichert sie. Unter den Kacheln zeigt Vorschau einige Beispiel-Bedienelemente (An, Aus, Knopf, Kästchen, Regler und einen Balken) in der gewählten Farbe.

Die Farbe legt den Akzent fest und sonst nichts. Der Akzent ist die Markierung eines Reglers, die Häkchen, die Hervorhebung der gewählten Spalte, des gewählten Layers und des gewählten Decks und der Farbton der Effektzeilen. Die Grautöne, die flachen Ecken und die Formen sind in jedem Farbthema gleich, deshalb nimmt keine Farbe den Look weg. Mono hat keinen Farbton und bleibt grau.

Der Standard-Look, den du siehst, solange Hoher Kontrast aus ist, ist der Oberfläche von Resolume Arena nachempfunden. Er hat diese Teile:

- **Bänder.** Die Abschnitte eines Fensters (Effekte, Farbkorrektur, Audio-Reaktivität und andere) sind graue Bänder über die volle Breite mit einem kleinen Dreieck. Ein Klick auf ein Band klappt den Abschnitt zu oder wieder auf. Die meisten Bänder tun das, auch in den Einstellungen, und die meisten starten offen. Der zugeklappte Zustand wird nicht gespeichert. Einige Bänder benennen nur einen Block, zum Beispiel in Pop-up-Menüs, Dialogen und festen Tabellenlayouts, und tun nichts, wenn du sie anklickst.
- **Regler.** Links steht der Name, dann der Wert, dann zwei kleine Zellen, - und +, dann die Bahn mit einer Markierung in der Akzentfarbe. Jede Zelle ändert den Wert um ein Prozent des Bereichs (um 5 Prozent bei einem logarithmischen Regler, um 1 bei einem Regler für ganze Zahlen) und wiederholt, solange du sie hältst. Eine schmale Zeile lässt die Zellen weg. `Strg` und ein Klick auf einen Regler lassen dich einen Wert tippen.
- **Tabs und Decks.** Jeder Tab ist mindestens 72 Punkte breit, und sein Name steht in der Mitte. Die benutzten Decks sind Tabs mit ihren Namen.
- **Aufklapplisten** zeigen ein kleines Dreieck am rechten Rand statt eines Pfeilknopfs mit Rahmen.
- **Effektzeilen** sind Bänder in einem dunklen Ton der Akzentfarbe, mit einem Dreieck, der Effektliste und den Knöpfen B und X, siehe [Effekt-Slots](#effects/slots).
- **Schrift.** Der Text nutzt eine serifenlose Schrift deines Systems. Unter Windows sucht NyrexVJ Segoe UI, Tahoma und Arial, unter Linux DejaVu Sans, Liberation Sans und Noto Sans, in dieser Reihenfolge. Wird keine gefunden, gilt die eingebaute Schrift.

Hoher Kontrast schaltet diese Teile aus und nutzt eine eigene Palette mit Umrissen, nummerierten Deck-Knöpfen und der eingebauten Schrift, siehe [Hoher Kontrast](#interface/high-contrast). Der Standard-Look wurde mit Screenshots von Resolume Arena 7.3.3 verglichen, indem Farben und Größen gemessen wurden. Mit dem Programm selbst wurde er nicht verglichen. Er wurde auf einem virtuellen Bildschirm mit Software-OpenGL geprüft, nicht auf einem echten Bildschirm und nicht unter Windows.

## Hoher Kontrast {#high-contrast}

Hoher Kontrast ist standardmäßig aus. Einstellungen, Aussehen, Kontrast (oder Ansicht, Hoher Kontrast) schaltet auf einen schwarzen Hintergrund mit weißem Text, kräftigere Ränder und einen gelben Fokusring um. Die Farbe deines Farbthemas bleibt als Akzent erhalten, aufgehellt, damit sie lesbar bleibt. Der Text nutzt dann die eingebaute Schrift der Oberflächenbibliothek statt einer Schrift deines Systems.

Die Farben wurden mit der Kontrastformel der WCAG berechnet. Im Look mit hohem Kontrast ist der normale Text auf Fenstern, Feldern, Schaltflächen und Menüs mindestens 7 zu 1 gegen die Farbe dahinter (4,5 zu 1 bei überfahrenen und gedrückten Einträgen), und Ränder, Fokusring und Häkchen sind mindestens 3 zu 1. Im Standard-Look liegt der Text bei etwa 11,7 zu 1 und der blassere Text bei etwa 5,7 zu 1; der blasse Text ist etwas heller als in früheren Versionen, wo er bei etwa 4,4 zu 1 lag und damit unter den 4,5 der WCAG. Die Prüfung geht jedes Farbthema der Liste durch. Es ist eine Rechnung mit Farbwerten: Sie sagt nichts darüber, wie ein Bildschirm, ein Projektor oder ein Raum das Gesehene verändert, und nichts über Farbfehlsichtigkeit.

## Tastaturbedienung {#keyboard-nav}

Die Tastaturbedienung ist standardmäßig aus. Einstellungen, Aussehen, Tastatur (oder Ansicht, Tastaturbedienung) schaltet sie ein.

- `Tab` und `Umschalt+Tab` gehen zum nächsten und vorherigen Bedienelement, die Pfeiltasten wechseln zwischen Nachbarn.
- `Enter` oder `Leertaste` drückt eine Schaltfläche oder schaltet ein Kästchen um.
- Das Bedienelement mit dem Tastaturfokus bekommt einen sichtbaren Ring. Der Ring erscheint, wenn du die Tastatur benutzt, und verschwindet, wenn du mit der Maus klickst.
- `Esc` verlässt das Bedienelement.
- Solange ein Bedienelement den Fokus hat, drückt die `Leertaste` es. Ohne fokussiertes Bedienelement tippt die `Leertaste` wie bisher das Tempo.
- `Bild auf`, `Bild ab`, `Pos1` und `Ende` blättern im Fenster mit dem Fokus, solange der Ring sichtbar ist. Dann wechseln sie das Deck nicht (Nächstes Deck und Vorheriges Deck liegen auf `Bild ab` und `Bild auf`); klicke mit der Maus oder drücke `Esc`, dann wechseln sie wieder das Deck.

Die Dicke des Rings lässt sich nicht ändern; seine Farbe schon (es ist die Akzentfarbe, bei hohem Kontrast gelb).

## Eigene Tastenkürzel {#own-shortcuts}

Einstellungen, Tastenkürzel listet die Aktionen mit ihren Tasten in Gruppen: zuerst das Hauptfenster, dann je eine Gruppe für jeden Editor (Zeitleiste, Node-Effekt-Editor, Ereignis- und Geometrie-Graph, Clip Creator, Shader-Editor und Pixel-Mapping). Klicke auf die Taste einer Aktion, drücke die neue Kombination (zum Beispiel `Strg+K`) und sie ist gespeichert. `Esc` bricht ab. Leeren nimmt einer Aktion die Taste weg, Standard stellt die ursprüngliche Taste wieder her, Alle Tastenkürzel zurücksetzen stellt alles wieder her.

| Aktion | Standard |
| --- | --- |
| Tap-Tempo | `Leertaste` |
| Blackout | `B` |
| Ausgabe im Vollbild | `F11` |
| Rückgängig, Wiederherstellen | `Strg+Z`, `Strg+Y` |
| Kopieren, Einfügen | `Strg+C`, `Strg+V` |
| Einstellungen öffnen | `Strg+,` |
| Aufnahme starten oder beenden | `Strg+Umschalt+R` |
| Handbuch öffnen | `F1` |
| Nächstes Deck, Vorheriges Deck | `Bild ab`, `Bild auf` |
| Größere Oberfläche, Kleinere Oberfläche, Normale Oberflächengröße | `Strg+=`, `Strg+-`, `Strg+0` |
| Nächste Spalte, Vorherige Spalte | `Strg+Pfeil rechts`, `Strg+Pfeil links` |
| Ausgewählten Layer stoppen, Alle Layer stoppen | `Strg+Entf`, `Strg+Umschalt+Entf` |
| Crossfader zu A, in die Mitte, zu B | `Strg+Umschalt+Pfeil links`, `Strg+Umschalt+Pfeil runter`, `Strg+Umschalt+Pfeil rechts` |
| Beat neu ausrichten | `Strg+B` |
| Clip Creator, Shader-Editor, Zeitleisten-Fenster, Medienverwaltung | `F2`, `F3`, `F4`, `F6` |

- Eine Kombination, die schon eine andere Aktion benutzt, wird abgelehnt, und die Meldung nennt diese Aktion. Es wird nichts stillschweigend weggenommen.
- Nicht vergeben lassen sich die Zifferntasten `1` bis `8` (sie starten Spalten und wechseln mit `Strg` die Decks), `Strg+Umschalt+Z` (immer Wiederherstellen) und `Alt+F4`. Diese Tasten funktionieren weiter, wie unter [Tastenkürzel und Maus](#shortcuts) steht.

Die Tasten in den Editoren wirken, solange dieser Editor vorn liegt. Das sind ihre Standardtasten:

| Editor | Standardtasten |
| --- | --- |
| Zeitleiste | `Strg+Z`, `Strg+Y` rückgängig und wiederherstellen, `Leertaste` abspielen oder pausieren, `Pos1` anhalten und zum Anfang springen, `Entf` oder `Rücktaste` den gewählten Keyframe oder Cue löschen |
| Node-Effekt-Editor | `Strg+Z`, `Strg+Y`, `Strg+C`, `Strg+X`, `Strg+V`, `Strg+D` duplizieren, `Strg+G` gruppieren, `Strg+A` alles wählen, `Entf` oder `Rücktaste`, `=`, `-` und `0` für Vergrößern, Verkleinern und Zurücksetzen |
| Ereignis- und Geometrie-Graph | wie der Node-Effekt-Editor ohne Gruppieren, und `F` passt den Graphen in die Ansicht ein |
| Clip Creator | `Strg+Z`, `Strg+Y`, `Strg+S`, `Q` auswählen, `G` bewegen, `R` drehen, `S` skalieren, `Umschalt+A` hinzufügen, `Umschalt+D` duplizieren, `X` löschen, `Pos1` Ansicht zurücksetzen |
| Shader-Editor | `Strg+S` speichern, `F5` oder `Strg+Eingabe` jetzt kompilieren. Fest: `Strg+F` suchen, `Strg+H` ersetzen, `Strg+G` zu einer Zeile gehen, `Strg+D` Zeilen duplizieren, `Alt` mit Pfeil hoch oder runter verschiebt Zeilen |
| Pixel-Mapping | die Pfeiltasten verschieben die gewählten Punkte, `Entf` entfernt sie, `Strg+A` wählt alle |

- Zwei Editoren können dieselbe Taste benutzen. Innerhalb eines Editors gehört eine Taste zu einer Aktion. Eine Taste eines Editors darf nicht zugleich eine Taste des Hauptfensters sein, außer Rückgängig, Wiederherstellen, Kopieren und Einfügen, die im Node-Editor, in der Zeitleiste und im Clip Creator ausgeschaltet sind, solange dieser Editor vorn liegt, und Tap-Tempo in der Zeitleiste.
- `Entf` und `Rücktaste` sind zwei Aktionen (die zweite Taste jedes Paars), so kannst du eine verschieben und die andere behalten.
- Die Tasten eines Editors müssen die Zusatztasten genau treffen: Bei gehaltener `Strg`-Taste löscht `Entf` nicht.
- Im Shader-Editor braucht eine Taste `Strg` oder eine Funktionstaste, weil jede andere Taste Text schreibt. Die Tasten, die Text bearbeiten (`Strg+A`, `L`, `C`, `X`, `V`, `Z`, `Y`, `D`, `F`, `G`, `H`, `/`, `Alt` mit Pfeil hoch und runter, die Pfeiltasten, `Pos1`, `Ende`, `Tab`), lassen sich nicht ändern.
- Wenn du die Tastaturbedienung eingeschaltet hast, geht eine einzelne `Leertaste`, `Eingabe`, `Tab`, Pfeiltaste, `Bild auf`, `Bild ab`, `Pos1` oder `Ende` an die Bedienung, solange ihr Fokusring sichtbar ist, und löst kein Tastenkürzel aus.
- Ein paar Tasten sind fest und lassen sich keiner Aktion des Hauptfensters geben: die Zifferntasten 1 bis 8 (mit und ohne `Strg`), `Strg+Umschalt+Z` (Wiederherstellen), `Alt+F4` und `Strg+F`, das im Handbuch sucht. Eine Tastenkürzel-Datei, die einer Aktion eine davon gibt, wird mit der Standardtaste dieser Aktion gelesen, und eine Meldung sagt, welche.
- Eine Tastenkürzel-Datei aus einer älteren Version hat keine Editor-Tasten und nimmt die Standardtasten. Hat sie schon eine Taste des Hauptfensters vergeben, die Standard einer Editor-Aktion ist (zum Beispiel `F` für Vollbild, das `In die Ansicht einpassen` im Graphen benutzt), behält das Hauptfenster sie, und die Editor-Aktion hat keine Taste, bis du eine setzt.
- Die Hilfetexte des Node-Editors und des Pixel-Mappings nennen die Standardtasten und sagen es, wenn du eine geändert hast.
- Die Zusatztasten müssen genau passen. `B` löst nicht aus, solange `Strg` gehalten wird, und `Strg+K` löst nicht aus, wenn zusätzlich `Umschalt` gedrückt ist. Vor Version 0.51.0 lösten einige Tasten, zum Beispiel `B` und `Leertaste`, auch mit gehaltener `Strg`-Taste aus.
- Die Tastenkürzel stehen in `shortcuts.json` im Datenordner. Ein Kürzel tut nichts, solange du in ein Textfeld tippst oder das Programm auf eine neue Taste wartet.
- Die Tasten in den Editoren (Zeitleiste, Node-Editor, Ereignis- und Geometrie-Graph, Clip Creator, Shader-Editor, Pixel-Mapping) gehören ebenfalls zur Tabelle, jeder Editor mit einer eigenen Gruppe. Fest sind nur die Zifferntasten `1` bis `8`, `Strg+Umschalt+Z` für Wiederherstellen, die Texttasten des Shader-Editors, die Mausgesten und die Tasten in Textfeldern, Dialogen und Menüs.
- Rückgängig, Wiederherstellen, Kopieren und Einfügen wirken nur, solange das Hauptfenster den Fokus hat, siehe Rückgängig und Wiederherstellen in [Presets und Sitzungen](#presets). Das Tap-Tempo tut nichts, solange die Zeitleiste den Fokus hat, in der die `Leertaste` abspielt und pausiert.
- Eine Tastenkürzel-Datei aus einer früheren Version kennt Kopieren und Einfügen nicht. Beide bekommen `Strg+C` und `Strg+V`, außer du hast eine dieser Tasten einer anderen Aktion gegeben. Dann bleibt Kopieren oder Einfügen ohne Taste, und du kannst eine vergeben.

**Presets.** Unter der Tabelle enthält Presets zwei fertige Sätze und deine eigenen. Standard ist der Satz dieser Seite. Linke Hand legt jede Aktion in Reichweite der linken Hand, während die rechte an Maus oder Controller bleibt: Wiederherstellen `Strg+R`, Einstellungen `Strg+E`, Vollbild `F`, Nächstes Deck `E` und Vorheriges Deck `Q`. Wähle einen Satz und drücke Preset anwenden, um alle Tastenkürzel auf einmal zu ersetzen. Um einen eigenen Satz zu behalten, tippe einen Namen und drücke Aktuelle Tastenkürzel als Preset speichern. Jedes Preset ist eine Datei im Ordner `shortcut-presets` des Datenordners (bis zu 64, ein Name mit bis zu 40 Zeichen ohne `/ \ : * ? " < > |`, ohne Punkt oder Leerzeichen am Anfang oder Ende). Preset löschen entfernt nach einem zweiten Klick nur diese Datei und lässt die benutzten Tastenkürzel, wie sie sind. Ein Preset, das beschädigt ist oder aus einer neueren Version stammt, wird abgelehnt, und deine Tastenkürzel bleiben.

## Das Tastaturbild {#keyboard-picture}

Oben auf der Seite Einstellungen, Tastenkürzel zeigt ein Bild einer Tastatur, welche Tasten belegt sind. Eine Taste mit Kürzel ist farbig: hell, wenn die Taste allein eine Aktion auslöst, dunkler, wenn sie das nur zusammen mit `Strg`, `Umschalt` oder `Alt` tut. Graue Tasten sind frei. Fahr mit der Maus über eine Taste, um jede Aktion darauf mit der vollen Kombination zu sehen.

- Die erste Liste wählt den Bereich: Alle Bereiche, das Hauptfenster oder einen der Editoren. Die zweite Liste zeigt Alle Kombinationen, Taste allein, `Strg`, `Umschalt`, `Strg+Umschalt` oder `Alt`, sodass du zum Beispiel siehst, welche `Strg`-Kombinationen noch frei sind.
- Klick auf eine farbige Taste, um das Kürzel der Aktion darauf zu ändern: Die Tabelle darunter öffnet sich bei dieser Aktion und wartet auf die neue Kombination, als hättest du in der Tabelle auf die Taste geklickt. Liegen mehrere Aktionen auf der Taste, wird die erste aus dem Tooltip genommen.
- Die Legende unter dem Bild erklärt die Farben, und Feste Tastenkürzel zählt auf, was sich nicht ändern lässt, etwa die Zifferntasten für Spalten und Decks.

**Tastaturlayout.** NyrexVJ schaut auf dein Tastaturlayout und nennt es neben dem Bild, zum Beispiel Erkanntes Tastaturlayout: QWERTZ. Das Bild zeigt die Buchstaben dann dort, wo sie auf deiner Tastatur wirklich sind, auf einer deutschen Tastatur sind also Z und Y vertauscht und neben der linken Umschalttaste gibt es eine Taste mehr, und auf einer französischen beginnt die obere Reihe mit A Z E R T Y. Ein Kürzel wird nach dem Buchstaben gespeichert, den es zeigt, `Strg+Z` bleibt also auf der Taste, auf der Z steht. Lässt sich das Layout nicht herausfinden, steht dort nicht bekannt, zeige QWERTY.

## Die Node-Fläche zoomen {#canvas-zoom}

Die Fläche des Node-Effekt-Editors lässt sich zoomen. Halte `Strg` und drehe das Mausrad: Die Ansicht zoomt zur Maus hin, die Stelle unter der Maus bleibt also, wo sie ist. Das Rad allein verschiebt die Ansicht weiter. Die Tasten `=` und `-` zoomen hinein und heraus, und `0` geht zurück auf 100 Prozent, solange die Fläche den Fokus hat. Das Seitenfeld hat einen Block Zoom mit denselben drei Schaltflächen und dem aktuellen Wert. Der Zoom geht von 40 bis 250 Prozent und wird nicht mit dem Effekt gespeichert. Mit dem Zoom-Node hat er nichts zu tun; das ist ein Effekt, der das Bild zoomt.

## Das Dashboard-Fenster {#dashboard-window}

Zeitleiste, Dashboard... öffnet das Dashboard in einem eigenen Fenster. Der Eintrag hat ein Häkchen, ein zweiter Klick darauf schließt das Fenster also wieder; das X in der Titelleiste und `Esc` schließen es ebenfalls. Du kannst es schweben lassen oder wie die Hauptfenster in einen Block ziehen.

Das Fenster zeigt die acht Makros als benannte Regler. Ein Regler kann bis zu 16 Steuerungen bewegen, jede mit eigenem Bereich, eigener Richtung und eigener Kurve. Wie das funktioniert, steht unter [Dashboard: Regler mit Kurven](#modulation/dashboard). Die Regler gehören nicht zu Rückgängig und Wiederherstellen und werden in einer Sitzung der Zusammenarbeit nicht geteilt. Mit einem echten MIDI-Controller wurde nichts ausprobiert.

## Zahlen und Formeln eintippen {#slider-formulas}

Doppelklick auf einen Schieberegler, oder ein Klick mit gehaltener `Strg`-Taste, lässt dich einen Wert eintippen statt zu ziehen. Das Feld nimmt auch eine kleine Formel, die ausgerechnet wird, wenn du `Eingabe` oder `Tab` drückst oder woanders hinklickst. Das hilft, wenn du den Wert als Bruch oder Winkel kennst.

| Du tippst | Du bekommst |
| --- | --- |
| `1920/4` | 480 |
| `0.5 + 0.25` | 0,75 |
| `2^3` | 8 |
| `10 % 3` | 1 (der Rest einer Division) |
| `sin(pi/4)` | 0,7071 |
| `max(2, 3)` | 3 |

Die Funktionen sind `sin`, `cos`, `tan`, `abs`, `sqrt`, `pow`, `min`, `max`, `floor`, `ceil`, `round` und `clamp`, und die Namen `pi`, `tau` und `e` lassen sich benutzen. Winkel in `sin`, `cos` und `tan` sind im Bogenmaß. Eine Formel, die sich nicht lesen lässt, durch null teilt oder keine echte Zahl ergibt, lässt den alten Wert stehen, und der Wert wird wie immer auf den Bereich des Reglers begrenzt. In Formeln steht der Punkt für das Komma. Eine einfache Zahl funktioniert wie bisher.

## Tooltips {#tooltips}

Viele Bedienelemente haben einen Tooltip. Halte die Maus einen Moment auf einem Bedienelement ruhig, dann erscheint ein kleines Feld mit ein bis zwei Sätzen. Die Deck-Tabs zeigen den Namen des Decks und was ein Klick tut, die Knöpfe der Transportleiste sagen, was sie tun, die Optionen unter Einstellungen, Aussehen erklären sich selbst, und die Kacheln der Bibliothek zeigen Einzelheiten zur Datei.

Es gibt keine Einstellung, um Tooltips auszuschalten oder die Wartezeit zu ändern. Die Texte werden mit dem Rest der Oberfläche übersetzt. Ein Text, den eine Sprachdatei nicht übersetzt, bleibt Englisch, siehe [Sprachen](#languages).

## Nach einem Absturz: Arbeit wiederherstellen {#crash-recovery}

Wenn NyrexVJ startet, schreibt es eine kleine Notiz, `recovery/session.lock`, in den Datenordner. Beim sauberen Schließen entfernt es die Notiz wieder. Ist die Notiz beim nächsten Start noch da, wegen eines Absturzes, eines Stromausfalls oder eines beendeten Prozesses, öffnet sich das Fenster **Arbeit wiederherstellen**. Ist das Willkommensfenster offen, wartet es, bis du dieses geschlossen hast. In diesem Fall lädt das Programm deine letzte Sitzung nicht von selbst, du entscheidest.

Das Fenster nennt die Version und die Startzeit des Laufs, der zu Ende ging. Es sagt entweder NyrexVJ ist abgestürzt. Ein Absturzbericht wurde gespeichert. oder Es wurde kein Absturzbericht geschrieben. Das Programm wurde wahrscheinlich von außen beendet, zum Beispiel durch einen Stromausfall oder den Task-Manager. Dann bietet es an:

- **Automatische Sicherungen** ist eine Liste. Die erste Zeile, markiert mit neueste, ist die Sitzung, die NyrexVJ alle 30 Sekunden speichert. Die Zeilen darunter sind datierte Kopien, die neueste zuerst, jede mit ihrer Zeit und ihrer Größe in KiB. Klicke eine Zeile an, um sie zu wählen, und doppelklicke, um sie sofort wiederherzustellen. Gibt es keine Kopie, sagt das Fenster Es gibt keine automatischen Sicherungen.
- **Auswahl wiederherstellen** lädt die gewählte Sicherung als offene Komposition und schließt das Fenster. Es ist aus, solange die Liste leer ist.
- **Ungespeicherte Creator-Szene öffnen** erscheint nur, wenn der Clip Creator eine Szene hielt, die du nicht gespeichert hattest. Es öffnet diese Szene im Creator; speichere sie dort, um sie zu behalten. Das Fenster bleibt offen, du kannst also zusätzlich eine Sicherung wiederherstellen.
- **Neu beginnen** schließt das Fenster und lässt, was auf dem Bildschirm ist. Nichts wird gelöscht.
- **Details für Fehlerberichte** erscheint, wenn es einen Absturzbericht oder ein Log zu zeigen gibt. Es öffnet den Bericht und das Ende des vorherigen Logs, und **Details kopieren** kopiert den Text. Geheimnisse wie Passwörter und Tokens sind darin verborgen, die Namen deiner Dateien und Ordner nicht, siehe [Log, Absturzbericht und was du schickst](#files/data-logs).

Mit welcher Schaltfläche du das Fenster auch schließt: Die mit neueste markierte Zeile bleibt als datierte Kopie erhalten, damit die neue Sitzung sie nicht überschreibt.

Während du arbeitest, prüft NyrexVJ alle 30 Sekunden, ob sich die Komposition geändert hat, und speichert die Sitzung, wenn ja. Ein Absturz kostet dich also etwa die letzten 30 Sekunden. Etwa alle zwei Minuten, und nur wenn sich etwas geändert hat, legt es außerdem eine datierte Kopie im Ordner `recovery` des Datenordners an. Die neuesten zehn datierten Kopien bleiben erhalten. Eine Clip-Creator-Szene, die du nicht gespeichert hast, wird dort ebenfalls abgelegt. Nichts wird gespeichert, solange das Fenster auf deine Wahl wartet, während ein Offline-Render läuft und in einem zweiten NyrexVJ, das du startest, während das erste noch läuft; dieses zweite Programm öffnet das Fenster auch nicht. Siehe auch [Autosave und Wiederherstellung](#files/data-autosave).

`NyrexVJ --fresh` startet ohne die letzte Sitzung und ohne dieses Fenster, siehe [Die Befehlszeile](#cli). Die Wiederherstellung wurde unter Linux mit Testskripten ausprobiert, die das Programm mit einem Signal beenden und neu starten, und mit einem Absturz, den das Programm absichtlich auslöst. Das Programm mitten in einer Show mit dem Task-Manager von Windows zu beenden, wurde nicht ausprobiert.

## Wenn Anordnung oder eine Einstellungsdatei beschädigt ist {#interface-recovery}

Ein Stromausfall oder eine Änderung von Hand kann eine Datei unlesbar machen. Beim Start prüft NyrexVJ drei Dateien im Datenordner und lässt nie zu, dass eine davon den Start blockiert.

| Datei | Was bei einer Beschädigung geschieht |
| --- | --- |
| `layout_v9.ini` (die Fensteranordnung) | Sie wird in `layout_v9.ini.bad` umbenannt und die Standardanordnung wird aufgebaut. Eine Anordnung mit Fensterpositionen weit außerhalb jedes Bildschirms gilt als beschädigt. |
| `settings.json` | Sie wird in `settings.json.bad` umbenannt und die Standardwerte gelten. Ein einzelner Wert außerhalb seines Bereichs macht die Datei nicht beschädigt; dieser Wert wird in seinen Bereich geholt. |
| `shortcuts.json` | Sie wird in `shortcuts.json.bad` umbenannt und die Standardkürzel gelten. Eine Datei, die eine neuere Version von NyrexVJ geschrieben hat, bleibt unberührt, und die Standardkürzel gelten. Änderst du danach ein Kürzel, wird zuerst eine Kopie der neueren Datei als `shortcuts.json.bad` behalten. |

Eine Meldung sagt dir, was geschehen ist, und bleibt etwa zwölf Sekunden stehen. Hat eine neuere Version von NyrexVJ die `settings.json` geschrieben (ihr `savedBy` ist neuer als diese Version), wird sie geladen und einmal eine Kopie als `settings.json.from-<Version>` daneben gelegt; die Meldung beim Start nennt die Kopie. Einstellungen, die diese Version nicht kennt, gehen beim Speichern verloren, die Kopie behält sie. Dateien im Ordner `workspaces` werden beim Start nie verschoben oder gelöscht.

Wenn du das Fenster gar nicht mehr bedienen kannst, starte NyrexVJ aus einer Eingabeaufforderung mit einer Option:

- `NyrexVJ --reset-layout` legt die Anordnungsdatei beiseite und baut die Standardanordnung. Deine Tastenkürzel und Oberflächeneinstellungen bleiben.
- `NyrexVJ --reset-interface` tut dasselbe, legt außerdem die Kürzeldatei beiseite und setzt Oberflächengröße, Bildschirmskalierung, Kontrast, Tastaturbedienung und die gemerkte Fenstergröße und -position zurück. Dein Thema und alle anderen Einstellungen bleiben.

## Was davon nicht abgedeckt ist {#accessibility-limits}

- **Screenreader funktionieren mit NyrexVJ nicht.** Die Oberflächenbibliothek zeichnet alles selbst und liefert nicht die Informationen, die ein Screenreader braucht, also gibt es nichts zum Einschalten. Es steht als bekanntes Problem in der Liste. Die Weboberfläche im Browser besteht aus gewöhnlichen Seitenelementen, und einige davon haben Beschriftungen, aber niemand hat sie mit einem Screenreader geprüft, deshalb wird sie nicht als barrierefreier Weg zur Bedienung des Programms angeboten.
- Die Größe des Fokusrings lässt sich nicht ändern.
- Einstellungen, Steuerung, Community-Pakete, die Bibliothek und Show-Paket folgen der Oberflächengröße vollständig. Ein paar andere Fenster und Schaltflächen haben noch eine feste Größe in Pixeln und wachsen nicht mit. Sie bleiben benutzbar, wirken aber neben größerem Text klein.
- Touch-Bedienung wurde nicht angesehen.
- Alle bisherigen Prüfungen liefen in einem Fenster auf einem virtuellen Bildschirm, darunter 2560x1080 und 3440x1440. Ein echter 4K-Bildschirm, ein Display mit einer Systemskalierung über 100 Prozent, ein Ultrawide-Monitor, ein kleiner Laptop-Bildschirm und das Arbeiten nur mit der Tastatur wurden auf echter Ausrüstung nicht ausprobiert. Dasselbe gilt für das Herausziehen eines Fensters auf einen zweiten Bildschirm und für die Systemschriften von Windows. Der Testplan führt die Anzeigeprüfungen als manuelle Tests.

# Tastenkürzel und Maus {#shortcuts}

Dieses Kapitel listet jede Taste und jede Mausaktion, auf die NyrexVJ reagiert, nach Bereich: das Hauptfenster, die anderen Fenster, die Editoren und die Maus im Clip-Raster, im Effekt-Rack, in der Zeitleiste und im Node-Editor. Die Tasten sind die Standardwerte, wie sie ausgeliefert werden. Die meisten lassen sich ändern.

## Tastatur {#keys}

Das sind die Tasten, wie sie ausgeliefert werden. Die meisten lassen sich unter Einstellungen, Tastenkürzel ändern (siehe [Oberfläche, Arbeitsbereiche und Barrierefreiheit](#interface)). Sie funktionieren im Hauptfenster überall, außer wenn du gerade in ein Textfeld tippst.

| Taste | Aktion |
| --- | --- |
| `1` bis `8` | Eine Spalte starten |
| `Leertaste` | Tap-Tempo |
| `B` | Blackout |
| `Bild auf` und `Bild ab` | Vorheriges und nächstes benutztes Deck |
| `Strg+1` bis `Strg+8` | Deck 1 bis 8 |
| `Strg+Umschalt+1` bis `Strg+Umschalt+8` | Deck 9 bis 16 |
| `Strg+Z` | Rückgängig |
| `Strg+Y` oder `Strg+Umschalt+Z` | Wiederherstellen |
| `Strg+C`, `Strg+V` | Eine Zelle, eine Ebene oder einen Effekt kopieren und einfügen |
| `Strg+,` | Einstellungen öffnen |
| `Strg+Umschalt+R` | Aufnahme starten oder beenden |
| `Strg+=`, `Strg+-`, `Strg+0` | Größere Oberfläche, kleinere Oberfläche, normale Oberflächengröße |
| `F1` | Dieses Handbuch öffnen oder schließen |
| `F11` | Vollbild für die Ausgabefenster |
| `Strg+Pfeil rechts`, `Strg+Pfeil links` | Die nächste oder die vorherige Spalte auslösen |
| `Strg+Entf` | Den Clip des ausgewählten Layers stoppen |
| `Strg+Umschalt+Entf` | Die Clips aller Layer stoppen |
| `Strg+Umschalt+Pfeil links`, `Strg+Umschalt+Pfeil runter`, `Strg+Umschalt+Pfeil rechts` | Crossfader zu A, in die Mitte, zu B, so wie für die Tasten A, - und B eingestellt. Siehe [Die Tasten A, - und B](#layers/crossfader-buttons) |
| `Strg+B` | Die Beat-Uhr neu ausrichten. Siehe [Tap, Neu sync und die Tempo-Grenzen](#modulation/tempo-details) |
| `F2` | Den Clip Creator öffnen |
| `F3` | Den Shader-Editor öffnen oder schließen |
| `F4` | Das Zeitleisten-Fenster zeigen oder verbergen |
| `F6` | Die Medienverwaltung zeigen oder verbergen |
| `Esc` | Das Werkzeugfenster im Vordergrund schließen, zum Beispiel die Einstellungen, wenn kein Feld aktiv ist. In einem Ausgabefenster verlässt es den Vollbildmodus |

Die Tasten tun nichts, solange du in ein Textfeld tippst oder die Seite Tastenkürzel auf eine neue Taste wartet. Im Zeitleisten-Fenster spielt die `Leertaste` ab und pausiert, und `Pos1` springt zum Anfang.

## Weitere Tasten {#keys-other}

Manche Tasten gehören zu einem Fenster und nicht zum Hauptfenster.

- In einem Ausgabefenster schaltet `F11` dieses Fenster auf dem Bildschirm, auf dem es liegt, in den Vollbildmodus und zurück, und `Esc` verlässt den Vollbildmodus. Ist das Fenster nicht im Vollbild, schließt `Esc` es. Diese beiden Tasten lassen sich nicht ändern. Die Aktion Vollbild des Hauptfensters, standardmäßig `F11`, macht dasselbe für die Ausgabefenster vom Hauptfenster aus.
- In diesem Handbuch öffnet und schließt `F1` es, und `Strg+F` springt ins Suchfeld.
- Rückgängig, Wiederherstellen, Kopieren und Einfügen sind aus, solange der Clip Creator, der Node-Editor oder die Zeitleiste den Fokus hat. Jeder von ihnen hat dort eigene Tasten. Tap-Tempo ist in der Zeitleiste aus, wo die `Leertaste` abspielt und pausiert.
- Die Zifferntasten `1` bis `8` starten eine Spalte. Mit `Strg` schalten sie auf Deck 1 bis 8 und mit `Strg+Umschalt` auf Deck 9 bis 16. Diese Tasten und `Strg+Umschalt+Z` für Wiederherstellen lassen sich nicht ändern.
- Bei eingeschalteter Tastaturbedienung (Einstellungen, Aussehen) geht eine einzelne `Leertaste`, `Eingabe`, `Tab`, Pfeiltaste, `Bild auf`, `Bild ab`, `Pos1` oder `Ende` an die Bedienung, solange ihr Fokusring sichtbar ist, und löst kein Tastenkürzel aus. Siehe [Tastaturbedienung](#interface/keyboard-nav).

## Tasten in den Editoren {#keys-editors}

Die Editoren haben eigene Tasten. Sie wirken, solange dieser Editor den Fokus hat.

| Editor | Tasten |
| --- | --- |
| Zeitleiste | `Strg+Z`, `Strg+Y` rückgängig und wiederherstellen, `Leertaste` abspielen oder pausieren, `Pos1` anhalten und zum Anfang springen, `Entf` oder `Rücktaste` den gewählten Keyframe oder Cue löschen |
| Node-Effekt-Editor | `Strg+Z`, `Strg+Y`, `Strg+C`, `Strg+X`, `Strg+V`, `Strg+D` duplizieren, `Strg+G` gruppieren, `Strg+A` alles wählen, `Entf` oder `Rücktaste` entfernen, `=`, `-` und `0` für Vergrößern, Verkleinern und Zurücksetzen |
| Ereignis- und Geometrie-Graph | Wie der Node-Effekt-Editor ohne Gruppieren, und `F` passt den Graphen in die Ansicht ein |
| Clip Creator | `Strg+Z`, `Strg+Y`, `Strg+S`, `Q` auswählen, `G` bewegen, `R` drehen, `S` skalieren, `Umschalt+A` hinzufügen, `Umschalt+D` duplizieren, `X` löschen, `Pos1` Ansicht zurücksetzen |
| Shader-Editor | `Strg+S` speichern, `F5` oder `Strg+Eingabe` jetzt kompilieren. Fest: `Strg+F` suchen, `Strg+H` ersetzen, `Strg+G` zu einer Zeile gehen, `Strg+D` Zeilen duplizieren, `Alt` mit Pfeil hoch oder runter verschiebt Zeilen. Die Tasten, die Text bearbeiten (`Strg+A`, `L`, `C`, `X`, `V`, `Z`, `Y`, `D`, `F`, `G`, `H`, `/`, `Alt` mit Pfeil hoch und runter, die Pfeiltasten, `Pos1`, `Ende`, `Tab`), lassen sich nicht ändern |
| Pixel-Mapping | Die Pfeiltasten verschieben die gewählten Punkte, `Entf` entfernt sie, `Strg+A` wählt alle |

## Tasten ändern {#keys-change}

Einstellungen, Tastenkürzel listet jede Aktion nach Bereich. Klicke auf die Taste einer Aktion, drücke die neue Taste oder Kombination, und `Esc` bricht ab. Leeren entfernt die Taste, und Standard stellt die ursprüngliche wieder her. Alle Tastenkürzel zurücksetzen stellt alle wieder her. Ist die Kombination schon vergeben, nennt die Seite die andere Aktion und ändert nichts. Presets wechselt zwischen Standard und Linke Hand und deinen eigenen Sätzen, die im Ordner `shortcut-presets` gespeichert werden. Die Seite endet mit einer Liste der festen Tastenkürzel, die sich nicht ändern lassen. Die Tasten liegen in `shortcuts.json`. Alles davon, auch die Regeln für Editoren und Presets, steht unter [Eigene Tastenkürzel](#interface/own-shortcuts).

## Maus {#mouse}

| Aktion | Ergebnis |
| --- | --- |
| Zelle anklicken | Diesen Clip auf seinem Layer abspielen |
| Strg+Klick auf eine Zelle | In der Vorschau zeigen, ohne abzuspielen |
| Umschalt+Klick auf eine Zelle | Einen Bereich von Zellen wählen |
| Strg+Umschalt+Klick auf eine Zelle | Eine Zelle zur Auswahl hinzufügen |
| Spaltenkopf anklicken | Die ganze Spalte starten |
| Einen Clip auf einen Spaltenkopf ziehen | Ihn in den gewählten Layer dieser Spalte legen |
| Rechtsklick auf eine Zelle | Einen Clip zuweisen oder leeren, die Zelle kopieren oder einfügen, oder Vorschau |
| Eine Zelle auf eine andere ziehen | Den Clip in diese Zelle kopieren |
| Umschalt und eine Zelle auf eine andere ziehen | Die Zelle mit ihren Einstellungen verschieben |
| Rechtsklick auf den Namen einer Ebene | Die Ebene kopieren oder einfügen |
| Rechtsklick auf einen Effekt-Slot | Den Effekt kopieren, einfügen, nach oben oder unten schieben oder entfernen |
| Das Häkchen eines Effekt-Slots auf einen anderen Slot ziehen | Die Reihenfolge der Effekte ändern |
| Rechtsklick auf einen Deck-Knopf | Das Deck umbenennen, kopieren, füllen, leeren oder entfernen |
| Rechtsklick auf einen Regler | Auf den Standardwert zurücksetzen |
| Clip in der Bibliothek anklicken | In die gewählte Zelle legen und abspielen |
| Aus der Bibliothek auf eine Zelle ziehen | Den Clip zuweisen |
| Effekt in der Bibliothek anklicken oder ziehen | Zum gewählten Layer hinzufügen |
| Strg+Klick oder Umschalt+Klick auf einen Clip in der Bibliothek | Mehrere Clips wählen |
| Rechtsklick auf einen Clip in der Bibliothek | Ihn in die gewählte Zelle oder die nächste freie Zelle eines Layers legen, und mehr |
| Rechtsklick auf einen Effekt in der Bibliothek | Ihn zu Layer 1 bis 4 oder zum Master hinzufügen, oder im Node-Editor öffnen, wenn er ein Node-Effekt ist |
| Doppelklick auf einen Fader in der Layer-Leiste | Ihn zurücksetzen. Rechtsklick bietet Wert eingeben..., Zurücksetzen und MIDI lernen |
| Im Bild der Transformationsregler ziehen | Den Clip oder den Layer verschieben, skalieren oder drehen oder seinen Ankerpunkt setzen. Umschalt rastet die Drehung ein, und ein Doppelklick setzt zurück |
| B, S und X an einem Layer | Bypass, Solo und Stopp des Layers |

## Die Zeitleiste {#mouse-timeline}

Diese Aktionen gelten im Zeitleisten-Fenster, siehe [Show-Zeitleiste](#timeline).

| Aktion | Ergebnis |
| --- | --- |
| Auf das Lineal klicken oder ziehen | Die Abspielposition bewegen |
| Umschalt+Ziehen auf dem Lineal | Den Schleifenbereich markieren |
| Einen Keyframe oder einen Cue anklicken | Ihn wählen |
| Einen Keyframe ziehen | Ihn in Zeit und Wert verschieben. Mit Umschalt bleibt sein Wert, mit Strg bleibt seine Zeit |
| Einen Cue ziehen | Ihn in der Zeit verschieben |
| Doppelklick auf freien Platz in einer Spur | Einen Keyframe zu dieser Zeit und diesem Wert hinzufügen |
| Doppelklick auf freien Platz in der Cue-Zeile | Einen Cue hinzufügen und wählen, was er tut |
| Rechtsklick | Ein Menü für das, was unter der Maus liegt: die Form eines Keyframes, einen Keyframe oder Cue löschen, hier einen Keyframe oder Cue hinzufügen, einen Cue jetzt auslösen, Schleifenanfang oder -ende setzen, die Schleife entfernen, die Abspielposition hierher setzen |
| Mausrad | Die Spuren nach oben und unten scrollen |
| Umschalt+Mausrad | In der Zeit scrollen |
| Strg+Mausrad | In der Zeit zoomen |
| Mit der mittleren Maustaste ziehen | Die Ansicht in der Zeit verschieben |

## Der Node-Editor {#mouse-nodes}

Diese Aktionen gelten im Node-Effekt-Editor und im Ereignis- und Geometrie-Graphen, siehe [Node-Effekte](#nodes).

| Aktion | Ergebnis |
| --- | --- |
| Rechtsklick auf freien Platz | Einen Node oder einen Kommentar hinzufügen, mit einem Suchfeld |
| Doppelklick auf freien Platz | Einen Node hinzufügen |
| Einen Node anklicken | Ihn wählen |
| Strg+Klick oder Umschalt+Klick auf einen Node | Ihn zur Auswahl hinzufügen oder herausnehmen |
| Einen Node ziehen | Ihn verschieben, zusammen mit dem Rest der Auswahl |
| Von einem Pin ziehen | Ihn mit einem anderen Pin verbinden |
| Einen verbundenen Eingang wegziehen | Die Verbindung entfernen |
| Doppelklick oder Strg+Klick auf einen Wert | Den Wert eintippen |
| Umschalt+Ziehen auf freiem Platz | Mehrere Nodes mit einem Rahmen wählen |
| Auf freiem Platz oder mit der mittleren Maustaste ziehen | Die Ansicht verschieben |
| Mausrad | Die Ansicht nach oben und unten verschieben |
| Umschalt+Mausrad | Die Ansicht zur Seite verschieben |
| Strg+Mausrad | Zur Maus hin zoomen |
| Doppelklick auf den Titel eines Kommentars | Seinen Text bearbeiten |
| Rechtsklick auf einen Node | Den Node kopieren, duplizieren oder entfernen |

# Leistung {#performance}

## Warum sie wichtig ist {#perf-why}

Eine Live-Show braucht eine gleichmäßige Bildrate. NyrexVJ ist leicht, aber viele Layer, schwere Effekte, große Videos und 3D-Modelle summieren sich. Einstellungen, Leistung zeigt, was die Zeit braucht, und die Statusleiste kann die Zeiten zeigen, wenn du Zeiten in der Statusleiste zeigen anhakst.

![Die Seite Leistung in den Einstellungen](settings-performance.webp)

## Die Leistungsseite lesen {#perf-read}

Die Statusleiste unten zeigt die Bildrate. Sie ist grün, solange sie mindestens 92 Prozent der Ziel-Bildrate erreicht. Mit Zeiten in der Statusleiste zeigen (standardmäßig an) zeigt sie außerdem die Prozessorzeit und die Grafikzeit eines Bildes. Eine farbige Zahl daneben bedeutet Warnungen, siehe [Grafikspeicher und Warnungen](#performance/perf-memory).

Die Tabelle Gemessen auf der Leistungsseite hat drei Zeilen und vier Spalten. Die Zeilen sind Bildabstand (die Zeit zwischen zwei Bildern), CPU-Arbeit (die Zeit, die NyrexVJ braucht, um ein Bild vorzubereiten) und GPU (die Zeit, die die Grafikkarte braucht). Die Spalten sind Mittel, Langsamste 5 %, Langsamste 1 % und Schlechtester. Ein Balken darunter, beschriftet mit Bilder im Budget, zeigt, wie viele Bilder im Budget blieben. Messung neu starten beginnt die Zahlen von vorn, das ist nach einer Änderung nützlich. Kann die Grafikkarte ihre eigene Zeit nicht messen, steht auf der Seite: Die GPU-Zeitmessung gibt es auf dieser Grafikkarte nicht. Die Layer-Auflösung Automatisch bleibt dann bei voller Qualität.

Unter Wohin die GPU-Zeit geht gibt Jeden Render-Durchlauf messen jedem Clip, jedem Effekt, jeder Vorschau, jeder Mischung, der Endstufe und dem Übergang einen eigenen Zeitgeber. Die Tabelle zeigt die mittlere Zeit und den Anteil jedes Durchlaufs und markiert einen, der ein Viertel oder mehr der Gesamtzeit braucht. Der Schalter wird nicht gespeichert, ist bei jedem Start aus und kostet eine Zeitabfrage pro Durchlauf, lass ihn also in einer Show aus.

## Bildrate und Budget {#perf-frame}

Die Bildratenbegrenzung begrenzt, wie oft das Programm ein Bild zeichnet, mit oder ohne VSync. Eine niedrigere Grenze lässt auf demselben Computer mehr Grafik- und Prozessorzeit für VRChat. Das Bildzeit-Budget ist die Zeit, die ein Bild brauchen darf, abgeleitet aus deiner Ziel-Bildrate. Bilder darüber zählen als zu langsam, und die Seite zeigt, wie viele Bilder im Budget blieben, den Durchschnitt, die langsamsten fünf Prozent, die langsamsten ein Prozent und das schlechteste Bild.

Grafiktreiber-Resets erkennen (standardmäßig aus) bittet den Grafiktreiber, einen Reset zu melden, zum Beispiel die Zeitüberschreitung, nach der Windows den Treiber neu startet. Nach einem gemeldeten Reset speichert NyrexVJ die Show, schreibt einen Autosave und startet sich neu; ohne die Option kann ein Reset das Programm ohne Meldung beenden. Die Option ändert, wie der Treiber seinen Kontext erzeugt, und gilt deshalb beim nächsten Start; nimmt der Treiber sie nicht an, startet NyrexVJ ohne sie und schreibt eine Logzeile. Die Seite zeigt, ob die Erkennung aktiv ist. Ein Reset auf einer echten Grafikkarte wurde nie ausgelöst, probiere also Win+Strg+Umschalt+B auf deinem Computer, bevor du dich darauf verlässt.

## Bildtakt {#perf-pacing}

Die Bildratenbegrenzung steht auf 30, 60, 90, 120, 144 oder Unbegrenzt und am Anfang auf 60. NyrexVJ wartet mit einem genauen Schlaf auf den Rest der Bildzeit, deshalb lässt eine Begrenzung auch den Prozessor ruhen. Mit Bildschirmfrequenz synchronisieren (VSync) ist standardmäßig an und lässt das Programm auf den Bildschirm warten. Schalte es nur aus, um so schnell wie möglich zu rendern, für einen Test oder zusammen mit einer Begrenzung.

Das Bildzeit-Budget ist eine eigene Einstellung. Die Ziel-Bildrate unter Bildzeit-Budget (30, 45, 60, 90, 120 oder 144) ist das, woran NyrexVJ misst. Sie entscheidet, welche Bilder als zu langsam zählen, wann die Bildrate in der Statusleiste grün wird und wann die Layer-Auflösung Automatisch herunterschaltet. Setz sie gleich deiner Begrenzung oder der Bildrate deines Bildschirms.

Ist das Hauptfenster minimiert, lässt NyrexVJ die Show weiterlaufen, ohne die Oberfläche zu zeichnen, mit der Begrenzung oder, bei Unbegrenzt, mit der Bildwiederholrate des Bildschirms.

Einige Rückkopplungs-Effekte hängen von der Bildrate ab. Trails und Hue Feedback verblassen in jedem Bild um einen festen Betrag, deshalb sind ihre Spuren bei 144 Bildern pro Sekunde etwa viermal kürzer als bei 60 (gemessen mit einem Software-Renderer). Time Echo, Motion Smear, Feedback Transform, Accumulate und Slit Scan arbeiten nach Zeit und sehen bei jeder Rate gleich aus. Trails und Hue Feedback verblassen nach Zeit (Einstellungen, Leistung, Rückkopplung) beseitigt den Unterschied. Der Schalter ist am Anfang aus, damit ältere Shows wie vorher aussehen, und eine Show, die mit einer anderen Bildrate gebaut wurde, sieht mit ihm anders aus. Genaue Abnahme nach Zeit lässt eine Spur bei jeder Rate bis auf Schwarz verblassen. Ein Bild, das länger als 0,1 Sekunden braucht, lässt eine Spur trotzdem heller, als die Uhr sagt, siehe docs/KNOWN_ISSUES.md.

## Renderqualität {#perf-quality}

Die Layer-Auflösung zeichnet die Layer und ihre Effekte in kleinerer Größe und skaliert sie hoch, wenn sie gemischt werden. Volle Qualität ändert nichts, Ausgewogen zeichnet mit 75 Prozent, Leistung mit 50 Prozent. Automatisch senkt die Auflösung in kleinen Schritten nur, solange ein Bild länger als das Budget braucht, und hebt sie wieder an, wenn Platz ist. Master-Effekte und jeder Ausgang bleiben in voller Auflösung.

Ausgewogen zeichnet etwa 44 Prozent weniger Pixel in Clips und Layer-Effekten, und Leistung zeichnet 75 Prozent weniger. Scharfe Kanten werden weicher, und Effekte, die mit dem Pixelraster arbeiten, etwa Pixelate, Halftone, Scanlines, CRT, Dither, Film Grain und Hex Mosaic, werden gröber, weil sie ein kleineres Bild sehen. Rückkopplungsbilder beginnen neu, wenn sich die Auflösung ändert, deshalb starten Spuren einmal neu. Eine niedrigere Stufe gibt außerdem die Layer-Bilder in voller Größe frei, das spart Videospeicher.

Automatisch arbeitet in Schritten von 12,5 Prozent zwischen 100 und 50 Prozent. Es geht einen Schritt nach unten, wenn die Grafikzeit 20 Bilder lang über 92 Prozent des Bildzeit-Budgets bleibt, und einen Schritt nach oben nach 180 Bildern unter 60 Prozent des Budgets. Es braucht den Grafik-Zeitgeber, den jede OpenGL-3.3-Karte haben sollte. Ohne ihn bleibt Automatisch bei 100 Prozent. Die Seite zeigt die Größe, in der die Layer gerade gezeichnet werden.

## Grafikspeicher und Warnungen {#perf-memory}

Unter Grafikspeicher und Datenverkehr zeigt die Leistungsseite zwei Arten von Zahlen und hält sie getrennt. Vom Grafiktreiber gemessen ist, was der Treiber über die ganze Karte sagt, für alle Programme zusammen: belegter Speicher, freier Speicher und wie oft der Treiber Videospeicher in den Systemspeicher verschieben musste. Das können nur Treiber mit der Erweiterung GL_NVX_gpu_memory_info oder GL_ATI_meminfo, und Software-Renderer liefern sinnlose Werte, deshalb sagt die Seite auf vielen Computern, dass nichts Brauchbares gemeldet wird. Von NyrexVJ geschätzt ist, was NyrexVJ selbst angelegt hat: Render-Ziele, Vorschaubilder, Bilder, Videos, 3D-Szenen, Effekt-Puffer, Text und Partikel. VRChat oder ein anderes Programm sieht es nicht.

Speicherbudget (0 = aus) ist der meiste Grafikspeicher, den NyrexVJ belegen soll. Am Anfang ist es aus, und solange es 0 ist, ändert sich nichts. Mit einem Budget werden Clips, die nicht laufen und fünf Sekunden nicht benutzt wurden, entladen, wenn die Schätzung darüber liegt: zuerst vorbereitete Videos, dann Bilder, dann 3D-Szenen. Ein Clip, der läuft, wird nie entladen, und ein Clip, den du startest, nachdem er entladen wurde, wird wieder geladen, das kann einen Moment dauern. Reicht das nicht, schaltet NyrexVJ hoch: zuerst hört es auf, die nächsten Clips vorzubereiten, dann entlädt es nach einer Sekunde, und mit angehaktem Zusätzlich die Ebenenauflösung senken zeichnet es die Ebenen mit 75 und dann 50 Prozent. Es geht zurück, wenn wieder Platz ist.

Die Seite zeigt außerdem:

- Upload von Video und Live-Quellen: die Bilddaten, die NyrexVJ an den Treiber übergibt, pro Sekunde, die höchste Sekunde der letzten zehn und die Summe. Bilder und Modelle werden einmal geladen und nicht mitgezählt.
- Die langsamsten ein Prozent und, aus einem 60-Sekunden-Fenster, P95 und P99, späte Bilder (mehr als das 1,5-Fache des Budgets) und ausgefallene Bilder, aus der Zeit zwischen den Bildern geschätzt.
- Warnungen bei langsamen Bildern, ausgefallenen Bildern, Speicher nahe am oder über dem Budget, wenig freiem Speicher auf der Karte, Verschiebungen durch den Treiber und sehr hohem Upload. Sie erscheinen nach zwei Sekunden, verschwinden nach sechs und zeigen sich als farbige Zahl in der Statusleiste. Warngrenzen ändert die drei, die von deiner Show abhängen.

> Warnung: Die Schätzung zählt, was NyrexVJ angelegt hat, nicht was die Karte noch frei hat, und ein Budget kann VRChat nicht sehen. Liegt das Budget unter dem, was die laufenden Clips brauchen, lässt sich nichts freigeben, und die Seite sagt es. Erhöhe das Budget oder senke die Ebenenauflösung.

## Videospeicher {#perf-vram}

Videospeicher ist der Teil deiner Grafikkarte, der Bilder hält. Das sind die Größen, auf die es ankommt, gezählt aus dem, was NyrexVJ anlegt:

- Die Render-Ziele im Leerlauf brauchen 40.500 KiB bei 1920 x 1080 und 162.000 KiB bei 3840 x 2160, genau viermal so viel. Der Block Speicher auf der Leistungsseite zeigt die Schätzung für deinen Aufbau.
- Die zwei Bilder eines Deck-Übergangs (15,8 MiB bei 1080p) werden fünf Sekunden nach dem letzten Übergang freigegeben und beim nächsten neu angelegt.
- Nächsten Clip jedes Layers vorbereiten hält pro Layer einen zusätzlichen Decoder und ein Bild, etwa 14,5 MB für jeden vorbereiteten 1080p-Clip. Schalte es aus, wenn der Videospeicher knapp ist. Rückwärts abgespielte Videos puffern bis zu 16 Bilder pro Clip, bei 1080p höchstens etwa 96 MiB.
- Eine 3D-Szene, ein Bild und ein Video werden geladen, wenn ein Clip startet, und vom Speicherbudget freigegeben, wenn sie ruhen, siehe [Grafikspeicher und Warnungen](#performance/perf-memory).

## Rückkopplungsspeicher {#perf-feedback}

Jeder der sieben Rückkopplungs-Effekte (Trails, Hue Feedback, Time Echo, Motion Smear, Feedback Transform, Accumulate und Slit Scan) hält ein 8-Bit-Bild in der Größe seines Layers: 3,7 MB bei 1280 x 720, 8,3 MB bei 1920 x 1080 und 33,2 MB bei 3840 x 2160. Er kopiert seine Ausgabe einmal pro Bild in dieses Bild. Eine Show ohne Rückkopplungs-Effekte ist davon nicht betroffen.

Rückkopplungs-Budget (0 = aus) begrenzt den Speicher aller Rückkopplungs-Puffer zusammen. Du findest es unter Rückkopplung auf der Leistungsseite. Am Anfang sind es 256 MB, möglich sind 64 bis 8192 MB, und 0 schaltet es aus. Eine Änderung leert die Rückkopplungsbilder einmal. Passt ein Puffer in voller Größe nicht hinein, wird ein neuer Puffer mit drei Vierteln, der Hälfte oder einem Viertel der Größe angelegt, und er wird abgelehnt, wenn auch das nicht passt. Ein kleinerer Puffer macht Spuren weicher und etwas gröber. Die Seite sagt, wie viele Puffer kleiner laufen und wie viele abgelehnt wurden.

Rückkopplungs-Puffer wiederverwenden (an) hebt einen freigegebenen Puffer ein paar Sekunden auf und benutzt ihn wieder, statt bei der Grafikkarte einen neuen anzufordern; der Pool hält höchstens acht. Rückkopplung einfrieren hält die Rückkopplungsbilder, wie sie sind, während die Effekte weiter das Live-Bild darüberzeichnen. Es spart fast keine Zeit, weil ein eingefrorener Effekt das alte Bild trotzdem liest, und es wird nicht mit der Show gespeichert. Rückkopplung zurücksetzen leert alle Rückkopplungsbilder und startet die Puffer von Shadern neu; MIDI, OSC und die Web-Oberfläche können es ebenfalls auslösen.

## Text und Partikel {#perf-generators}

Partikel-Obergrenze pro Ebene ist die größte Zahl an Partikeln, die ein Partikel-Clip gleichzeitig am Leben haben darf, von 64 bis 16.384, am Anfang 2048. Ist die Grenze erreicht, werden neuere Partikel verworfen und das Bild bleibt flüssig. Jedes Partikel kostet 24 Byte Grafikspeicher. Text- und Partikel-Clips in der Bibliothek zeigen blendet sie alle aus der Bibliothek aus. Experimentelle GPU-Partikel lässt Clips, die es verlangen, auf der Grafikkarte laufen, und Grafikspeicher für GPU-Partikel ist das Budget für alle zusammen, 8 bis 512 MB. Siehe [Text, Partikel und Effektketten](#generators/gpu-particles).

## Durchläufe, die nur kopieren {#perf-graph}

NyrexVJ baut das Bild Layer für Layer auf und kopiert das Ergebnis dann in die Ausgabe. Hat das Master-Bild keinen Effekt, keine Farbänderung und den vollen Pegel, ist diese letzte Kopie ein ganzer zusätzlicher Durchlauf über das Bild, der nichts ändert; dann wird der letzte Layer gleich in die Ausgabe gezeichnet. Dasselbe gilt für jedes der zwei Decks, solange ein Übergang läuft. Mit einem Farblook (LUT) fallen außerdem das zusätzliche Bild, das er früher brauchte, und das Zurückkopieren weg, und der Grafikspeicher dafür wird frei. Das Ergebnis ist dasselbe Bild, Bit für Bit; die Tests vergleichen jedes Pixel mit dem Schalter an und aus.

Der Schalter heißt **Durchläufe überspringen, die nur kopieren** und steht unter Einstellungen, Leistung, Render-Graph. Zu Beginn ist er an. Die Zeile darunter zählt die übersprungenen Durchläufe und Kopien. Schalte ihn aus, wenn du je einen Unterschied vermutest; sonst ändert sich nichts.

Ein Master-Effekt, eine Farbänderung im Master, ein Pegel unter voll, Blackout und ein Standby, der seine Ausgänge schwarz hält, ändern das Bild wirklich, deshalb bleibt der Durchlauf bei ihnen. Rückkopplungs-Effekte behalten ihre Puffer und Kopien, wie unter [Rückkopplungs-Effekte](#effects/feedback-effects) beschrieben. Effekte werden nicht zu einem Shader zusammengefasst, weil es dann nicht mehr genau die Effekte wären, die du gewählt hast.

## Überwachung von Ausgabe und Speicher {#perf-watch}

Zwei Wächter helfen in einer Live-Show. Beide melden nur. Sie ändern nie etwas an der Show und schließen nie etwas. Beide sind am Anfang aus, und du schaltest sie unter Ausgabe- und Speicherwächter auf der Leistungsseite ein.

Ausgabebild überwachen schaut zehnmal pro Sekunde auf eine kleine Kopie des Ausgabebilds. Die Kopie hat 32 mal 18 Punkte. Es meldet, wenn die Ausgabe ohne Grund schwarz bleibt und wenn sie sich nicht mehr verändert, obwohl bewegte Clips laufen:

- AUSGABE SCHWARZ erscheint in der Menüleiste, wenn das Bild drei Sekunden schwarz bleibt und weder Blackout, der Master-Fader noch ein leeres Deck es erklären. Schwarz heißt hier sehr dunkel: Die mittlere Helligkeit liegt bei höchstens 2 und der hellste Punkt bei höchstens 12 auf einer Skala bis 255.
- AUSGABE EINGEFROREN erscheint, wenn sich das Bild fünf Sekunden nicht verändert, während ein Clip im Bild ist, der sich bewegen sollte. Shader-Clips, Live-Quellen, Partikel-Clips und Videos in Schleife zählen als bewegt. Stehende Bilder, ein Video, das nur einmal läuft, ein Layer mit Geschwindigkeit 0 und eine pausierte Show zählen nicht.

Bei knappem Speicher warnen schaut alle zwei Sekunden auf den freien Speicher des Computers. SPEICHER KNAPP erscheint in der Menüleiste, wenn der freie Speicher unter fünf Prozent des Speichers des Computers fällt, aber mindestens 512 MiB und höchstens 4 GiB. Es verschwindet wieder, wenn das 1,5-Fache dieser Grenze frei ist.

Ein schwarzes Video, ein stehender Shader oder eine ausgefallene Quelle können den Bildalarm auslösen. Der Wächter sagt dir, dass etwas nicht stimmt, damit du zu einem anderen Clip wechseln kannst, und er kann nicht sagen, warum. Die Regeln, die Fehlerfälle und die Tests stehen in docs/LIVE_RELIABILITY.md. Der Wächter wurde nur mit einem Software-Renderer ausprobiert, nicht mit einer Grafikkarte oder einem echten Bildschirm, prüfe die Schwellen also in deiner eigenen Probe. Derselbe Wächter läuft im langen Test, der unter [Lange Läufe](#cli/cli-soak) beschrieben ist.

## Was Zeit kostet {#perf-cost}

- Ein Layer mit einer Deckkraft von 0,1 Prozent oder weniger wird nicht gezeichnet, verborgene Layer kosten also fast nichts. Nur seine kleine Vorschau in der Layer-Leiste wird weiter aktualisiert, jedes achte Bild. Ein Layer mit einem Rückkopplungs-Effekt ist die Ausnahme, weil sein Bild auf dem vorigen Bild aufbaut.
- Jeder Effekt ist ein weiterer Durchgang über das Bild. Ersetze einen Stapel Effekte durch einen Node-Effekt, wenn es geht.
- Effekte, die das Bild oft lesen, kosten am meisten. Star Burst liest es bis zu 113-mal für jedes Pixel, Light Rays 29-mal und Glow 25-mal. Weniger Pixel, mit der Layer-Auflösung, sind der einzige Weg, sie billiger zu machen, ohne den Effekt zu ändern.
- Große Videos kosten Dekodierzeit. HAP-Videos kosten fast nichts am Prozessor, siehe [Video- und Bild-Clips](#video).
- Live-Quellen werden drei Sekunden nach der letzten Nutzung geschlossen.
- 3D-Modelle und -Szenen kosten Grafikzeit entsprechend ihrer Dreieckszahl.

Die Seite zeigt auch den Speicher: eine Schätzung des Grafikspeichers, den Videospeicher und den Programmspeicher, und welcher Clip oder Effekt die Zeit braucht. Was der Treiber misst, das Speicherbudget und die Warnungen stehen in [Grafikspeicher und Warnungen](#performance/perf-memory). Wie viel jedes davon kostet, steht, wie gemessen, unter [Gemessene Zahlen](#performance/perf-numbers). Alle Messungen und Grenzen stehen in docs/PERFORMANCE.md des Projekts.

> Tipp: Läuft eine Show auf demselben Computer wie VRChat, setz eine Bildratenbegrenzung und stell die Layer-Auflösung auf Ausgewogen oder Automatisch. Der Spielraum ist mehr wert als ein etwas schärferes Bild.

## Gemessene Zahlen {#perf-numbers}

Alle Zahlen hier wurden mit einem Software-Renderer gemessen (Mesa llvmpipe), mit 960 x 540, sofern die Tabelle nichts anderes sagt. Dort zeichnet ein Prozessor jedes Pixel, deshalb sind die Millisekunden viel höher als auf einer Grafikkarte und übertragen sich nicht. Was sich überträgt, ist, wie viel Arbeit eine Einstellung wegnimmt. Eine echte Grafikkarte, Windows und VRChat neben NyrexVJ wurden nicht gemessen.

| Einstellung oder Lage | Was gemessen wurde | Ergebnis |
| --- | --- | --- |
| Verborgene Layer | Vier Layer mit Glow und Blur, drei davon mit Deckkraft 0 | Die Bildzeit sinkt um 68 Prozent (146,2 auf 46,8 ms) |
| Ausgewogen | Vier sichtbare Layer und eine schwere Effektkette | 38 und 40 Prozent kürzere Bilder |
| Leistung | Dieselben zwei Szenen | 66 und 67 Prozent kürzere Bilder |
| Durchläufe überspringen, die nur kopieren | Ein Layer, 1280 x 720 | Die Bildzeit sinkt um 37,5 Prozent |
| Durchläufe überspringen, die nur kopieren | Vier Layer, 1280 x 720 | Sinkt um 12,1 Prozent, mit einem Farblook um 13,0 Prozent |
| Ein Rückkopplungs-Effekt | Ein Layer, 1280 x 720 | 14,4 ms ohne, 23,5 mit Trails, 31,5 mit Time Echo, 26,8 mit Motion Smear, 26,3 mit Feedback Transform, 25,8 mit Accumulate |
| Rückkopplung auf jedem Layer | Vier Layer, 1280 x 720 | 43,0 ms ohne und 110,4 ms mit einem Time Echo auf jedem Layer |

Die teuersten Clips allein auf einem Layer waren Mandelbox Fly (158 ms), Tesseract (79 ms) und Cube Field 3D (72 ms). Die teuersten Effekte allein waren Image Terrain (72 ms), Star Burst (70 ms), Pixel Smear (32 ms) und Shatter (31 ms). Die Reihenfolge ist ein brauchbarer Hinweis, denn per Raymarching gezeichnete 3D-Clips und Effekte mit vielen Textur-Lesezugriffen sind auf jeder Grafikkarte die teure Sorte, aber die Verhältnisse auf einer Grafikkarte werden anders sein. Für die echte Reihenfolge auf deinem Computer führe den Shader-Benchmark unter [Benchmarks](#cli/cli-bench) aus.

Auf diesem Renderer werden die Zeiten kleiner Durchläufe wie Mischungen, der Endstufe und der Vorschaubilder nicht verlässlich getrennt, nur ihre Summe. Die Zeiten von Clips und Effekten sind verlässlich. Die Layer-Auflösung Automatisch wurde nur unter dauernder Überlast ausprobiert, wo sie bis auf 50 Prozent herunterschaltete; wie sie sich in einer echten Show mit wechselnder Last verhält, ist offen.

## Tipps nach Symptom {#perf-symptoms}

| Symptom | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Die Bildrate liegt unter dem Ziel und die GPU-Zeit ist hoch | Ein schwerer Clip oder Effekt, oder viele Durchläufe | Hake Jeden Render-Durchlauf messen an, spiele die langsame Stelle und schalte den Durchlauf oben in der Liste aus. Senke dann die Layer-Auflösung. |
| Die Bildrate ist niedrig und die CPU-Arbeit ist hoch | Große Videos oder viel Vorzubereitendes | Nimm HAP-Videos oder kleinere Videos, siehe [Video- und Bild-Clips](#video). Senke die Partikel-Obergrenze pro Ebene. |
| Die Bildrate bleibt auf einem schnelleren Bildschirm bei 60 | Die Bildratenbegrenzung steht auf 60 | Stell die Begrenzung und die Ziel-Bildrate auf die Bildrate deines Bildschirms. |
| Das Bild ruckelt, wenn du einen Clip startest | Der Clip wurde vom Speicherbudget entladen, oder Nächsten Clip jedes Layers vorbereiten ist aus | Erhöhe das Speicherbudget und lass Nächsten Clip jedes Layers vorbereiten an. |
| Der Videospeicher ist voll | Große Videos und Bilder, oder viele Übergänge und Rückkopplungs-Effekte | Senke die Layer-Auflösung, schalte Nächsten Clip jedes Layers vorbereiten aus, senke das Rückkopplungs-Budget und schließe andere Programme, die die Grafikkarte benutzen. |
| AUSGABE SCHWARZ, AUSGABE EINGEFROREN oder SPEICHER KNAPP in der Menüleiste | Der Ausgabe- oder der Speicherwächter hat ein Problem gefunden | Siehe [Überwachung von Ausgabe und Speicher](#performance/perf-watch) und [Fehlersuche und häufige Fragen](#troubleshooting). |

# Dateien und der Datenordner {#files}

NyrexVJ speichert alles, was es sichert, in einem einzigen Ordner, dem Datenordner. Dieses Kapitel sagt, wo er liegt, was jede Datei und jeder Ordner enthält, welche Dateien du von Hand bearbeiten kannst, was du für eine Sicherung kopierst und was du löschst, um wieder bei einem sauberen Stand zu beginnen.

## Wo er liegt {#data-where}

NyrexVJ legt alles in seinem Datenordner ab. Unter Windows ist das `%APPDATA%\NyrexVJ`, unter macOS `~/Library/Application Support/NyrexVJ`, unter Linux `~/.config/NyrexVJ`, oder `$XDG_CONFIG_HOME/NyrexVJ`, falls das gesetzt ist. Setze die Umgebungsvariable `NYREXVJ_DATA_DIR`, um einen anderen Ordner zu nutzen. Datei, Datenordner öffnen und Einstellungen, Info öffnen ihn.

Das Programm legt den Ordner und die Unterordner, die es braucht, beim Start selbst an, ein Ordner, den es noch nicht gibt, ist also kein Problem. Ein zweiter Datenordner ist ein guter Weg, etwas ohne Risiko auszuprobieren: Starte NyrexVJ einmal mit `NYREXVJ_DATA_DIR` auf einen leeren Ordner, und deine eigenen Einstellungen bleiben, wie sie sind.

Zwei Dinge liegen neben der Programmdatei und nicht im Datenordner. FFmpeg wird auch in einem Ordner `ffmpeg` neben dem Programm und im Programmordner selbst gesucht, siehe [FFmpeg](#video/ffmpeg). Bei einem Update wird das neue Programm zuerst als `<Programm>.new` geschrieben und das alte als `<Programm>.old` beiseitegelegt, du siehst diese Namen dort also eventuell, siehe [Updates](#install/updates-intro).

## Was darin liegt {#data-contents}

| Eintrag | Was er enthält |
| --- | --- |
| `settings.json` | Deine Programm-Einstellungen, einschließlich Ausgänge, Bühne und Sync |
| `settings.json.from-<Version>` | Eine Kopie einer `settings.json`, die eine neuere Version von NyrexVJ geschrieben hat, einmal angelegt, wenn eine ältere Version startet |
| `stream_secrets.json` | Die Passwörter und Passphrasen von Stream-Adressen (privat halten) |
| `controls.json` | MIDI-Zuordnungen |
| `cues.json` | Die Cue-Liste |
| `netsync_key` | Der Schlüssel des Netzwerk-Syncs (privat halten, steht in keinem Paket) |
| `collab_users.json` | Die Einladungen der Zusammenarbeit (privat halten, steht in keinem Paket) |
| `timeline.json` | Die Spuren der Show-Zeitleiste |
| `autosave.json` und `recovery` | Die letzte Sitzung und eine rotierende Reihe von Autosaves |
| `presets` | Deine eigenen Presets |
| `shows` | Der Ort, den das Exportfenster für Show-Pakete vorschlägt |
| `show_backups` | Deine eigenen Dateien, die ein Import eines Show-Pakets ersetzt hat, ein Ordner pro Import |
| `packages` | Ein Eintrag für jedes installierte Community-Paket und eine Kopie seines Lizenztextes |
| `package_backups` | Dateien, die ein Update, ein Ersetzen oder ein Entfernen eines Community-Pakets weggeräumt hat, jedes Mal ein Ordner |
| `shaders` | Deine eigenen Shader-Dateien |
| `texts` | Deine eigenen Text-Clips, siehe [Text, Partikel und Effektketten](#generators) |
| `particles` | Deine eigenen Partikel-Clips |
| `chains` | Deine eigenen Effektketten |
| `fonts` | Deine eigenen Schriften für Text-Clips |
| `models` | Deine eigenen 3D-Modelle |
| `media` | Bilder und Videos |
| `clips` | Mit dem Clip Creator gespeicherte Szenen |
| `nodes` | Node-Effekte |
| `languages` | Deine eigenen Sprachdateien |
| `plugins` | Plugins |
| `venues` | Venue-Setups |
| `masks` | Als Masken genutzte Bilder |
| `Recordings` | Deine Aufnahmen |
| `nyrexvj.log` | Das Log dieses Laufs, nützlich für Fehlerberichte |
| `nyrexvj.previous.log` | Das Log des Laufs davor |
| `shortcuts.json` | Deine Tastenkürzel, siehe [Eigene Tastenkürzel](#interface/own-shortcuts) |
| `shortcut-presets` | Deine eigenen Kürzel-Presets |
| `layout_v9.ini` | Die Fensteranordnung des Hauptfensters |
| `workspaces` | Deine gespeicherten Arbeitsbereiche, je eine `.ini`-Datei |
| `midi_profiles` | Deine Controller-Profile |
| `dmxinput.json` | Die Zuordnungen des DMX-Eingangs |
| `events.json` | Die Regeln des Event-Graphen |
| `djshow.json` | Die Sets und Cues der DJ-Show-Automation |
| `pixelmap.json` | Das Setup des LED-Pixel-Mappings |
| `fixtures.json` | Deine Fixture-Typen für das Pixel-Mapping |
| `stagesim.json` | Das Setup des Bühnen-Simulators |
| `stageprofiles.json` | Die Profile des VRChat-Bühnenwerkzeugs |
| `slicelayouts.json` | Deine gespeicherten Slice-Layouts |
| `library_meta.json` | Die Tags und Bewertungen der Bibliothek |
| `api_token` | Das Zugangstoken der Web-Oberfläche (privat halten) |
| `luts` | Farb-Lookup-Tabellen für die Farbstufe |
| `textures` | Bilder, die 3D-Modelle und Szenen nutzen |
| `ffmpeg` | Die FFmpeg-Bibliotheken, die NyrexVJ für dich eingerichtet hat |
| `cache` | Dateien, die sich neu erzeugen lassen. `cache/hap` enthält die HAP-Kopien umgewandelter DXV-Videos |
| `offline` und `offline_queue.json` | Der Ordner, den Offline-Renderings vorschlagen, und die Warteschlange der Render-Aufträge |
| `packages_out` | Der Ordner, den der Bau von Community-Paketen vorschlägt |
| `models/person/u2netp.onnx` | Das KI-Modell der Personenerkennung, nur wenn du es geladen hast |
| `models/depth/midas_v21_small.onnx` | Das Tiefenmodell der Tiefen-Effekte, nur wenn du es heruntergeladen hast |
| `animation_presets` | Die Presets von Effekt-Animationen |
| `ffgl` und `clap` | FFGL-Video-Plugins und CLAP-Audio-Plugins, die du selbst dort hineinlegst |
| `plugins/<Ordner>/plugin.json` | Das Manifest jedes Plugins |
| `plugins/config.json` | Welche Plugins an sind, welche in einem eigenen Prozess laufen, welche Quelle in welchem Platz sitzt und die Werte ihrer Regler |
| `plugins/disabled.json` | Die Plugins, die nach einem Absturz im abgesicherten Modus sind |
| `recovery/crash-report.txt` | Der Absturzbericht des letzten Absturzes |

## Was du von Hand bearbeiten kannst {#data-edit}

Die meisten Dateien sind JSON, einfacher Text, den jeder Texteditor öffnet. Schließe NyrexVJ, bevor du eine änderst, weil das Programm seine Dateien neu schreibt. Behalte vorher eine Kopie des Originals. Wenn deine Änderung eine Datei unlesbar macht, löscht NyrexVJ sie nicht. Es legt sie beiseite (siehe [Kopien, die das Programm anlegt](#files/data-copies)) und startet mit den Standardwerten.

| Dateien | Von Hand |
| --- | --- |
| `settings.json`, `controls.json`, `cues.json`, `timeline.json`, `events.json`, `shortcuts.json`, `dmxinput.json`, `pixelmap.json` | Möglich, bei geschlossenem NyrexVJ. Ein falscher Wert wird begrenzt oder durch seinen Standard ersetzt, eine kaputte Datei wird beiseitegelegt |
| Presets, Venues, Controller-Profile, Kürzel-Presets, Slice-Layouts, `texts`, `particles`, `chains`, `nodes` | Möglich, bei geschlossenem NyrexVJ. Eine Datei mit einer neueren Versionsnummer wird abgelehnt |
| `shaders`, `languages` | Zum Bearbeiten gedacht. Shader-Dateien werden neu geladen, während NyrexVJ läuft, siehe [Shader](#shaders) |
| `workspaces`, `layout_v9.ini` | Möglich, aber sinnlos. Speichere einen Arbeitsbereich im Programm oder nutze Fensteranordnung zurücksetzen |
| `autosave.json`, `recovery`, `show_backups`, `package_backups`, `packages` | Nicht von Hand. Nutze das Wiederherstellungsfenster und die Fenster für Import und Pakete |
| `stream_secrets.json`, `api_token`, `netsync_key`, `collab_users.json` | Nicht von Hand. Sie enthalten Geheimnisse, und das Programm prüft sie. Nutze die Schaltflächen in den Einstellungen, um neue zu erzeugen |
| `plugins/config.json`, `plugins/disabled.json` | Nicht von Hand. Nutze Einstellungen, Plugins |
| `cache`, `ffmpeg`, `resoport-staging` | Nicht von Hand. Sie lassen sich neu erzeugen |

> Hinweis: NyrexVJ liest keine `shortcuts.json`, die größer als 64 KiB ist.

## Kopien, die das Programm anlegt {#data-copies}

NyrexVJ überschreibt eine Datei nie mit einer halb geschriebenen. Es schreibt den neuen Text in eine temporäre Datei daneben und benennt sie über die alte Datei um. Bleibt das Programm oder der Computer mittendrin stehen, ist die alte Datei noch ganz. Ein Stromausfall während des Umbenennens ist nicht abgedeckt, weil das Programm die Daten nicht auf den Datenträger erzwingt.

Stimmt mit einer Datei etwas nicht, behält das Programm das Original unter einem neuen Namen und schreibt eine Zeile ins Log. Das sind die Namen:

| Endung | Bedeutung |
| --- | --- |
| `.bad`, `.damaged`, `.broken.json` | Die Datei ließ sich nicht lesen und wurde beiseitegelegt, zum Beispiel `settings.json.bad`, `cues.json.damaged` oder `library_meta.broken.json`. Der Text ist noch da, du kannst ihn also reparieren und zurückbenennen |
| `.newer` | Eine neuere Version von NyrexVJ hat diese Datei geschrieben. Sie wird behalten, bevor eine ältere Version darüberspeichert, zum Beispiel `mein-look.json.newer` |
| `settings.json.from-<Version>` | Eine Kopie einer `settings.json`, die eine neuere Version geschrieben hat, einmal angelegt, wenn eine ältere Version startet |
| `settings.json.bak` | Die vorherigen Einstellungen, kopiert, wenn das übliche Ersetzen der Datei nicht klappte |
| `.old` | Nur Windows: die alte Datei für einen Moment, während eine Datei ersetzt wird, die ein anderes Programm offen hält |
| `.tmp`, `.part`, `.nyxshow-part` | Eine Datei, die gerade geschrieben oder geladen wird. Bleibt eine nach einem Absturz zurück, kannst du sie bei geschlossenem NyrexVJ löschen |

## Log, Absturzbericht und was du schickst {#data-logs}

`nyrexvj.log` beginnt bei jedem Start von NyrexVJ neu. Das Log des Laufs davor wird in `nyrexvj.previous.log` umbenannt, und ein älteres wird ersetzt, kopiere nach einem Absturz also `nyrexvj.previous.log`, bevor du wieder startest. Jede Zeile beginnt mit den Sekunden seit dem Start. Das Log sagt, was geladen wurde, welche Dateien beiseitegelegt wurden, welche Geräte gefunden wurden und was scheiterte.

Geheimnisse werden verborgen. Eine Funktion deckt das Log, den Absturzbericht und den Detailtext des Wiederherstellungsfensters ab. Sie ersetzt Einladungen der Zusammenarbeit, die Schlüssel, die das Programm hält, das Token der Web-Oberfläche, Stream-Passwörter, `Authorization`-Kopfzeilen und Werte wie `password=`, `token=` oder `passphrase=` in einer Adresse oder Zeile durch `[hidden]`. Datei- und Ordnernamen deines Computers werden nicht verborgen, sieh den Text also durch, bevor du ihn postest.

Nach einem Absturz ist der Absturzbericht `recovery/crash-report.txt` ein kurzer Text mit der Version, dem Grund, einem Code und der Zeit. Lief in dem Moment ein Plugin, nennt er das Plugin. Das Wiederherstellungsfenster zeigt diesen Bericht zusammen mit dem Ende des vorigen Logs unter Details für Fehlerberichte, und Details kopieren kopiert ihn.

NyrexVJ schickt von sich aus nichts. Einstellungen, Fehlerbericht schreibt für einen Fehlerbericht eine Textdatei mit den Systemangaben und dem Ende der Logs, siehe [Fehlerbehebung und FAQ](#troubleshooting/trouble-report).

## Autosave und Wiederherstellung {#data-autosave}

NyrexVJ sichert die Sitzung alle 30 Sekunden in `autosave.json`, wenn sie sich geändert hat. Höchstens alle 2 Minuten und nur, wenn sich etwas geändert hat, legt es außerdem eine datierte Kopie im Ordner `recovery` an und behält die letzten zehn. Eine Clip-Creator-Szene, die du nicht gespeichert hast, liegt dort auch. Wenn du das Programm normal schließt und Letzte Sitzung beim Start wiederherstellen an ist (Einstellungen, Allgemein), lädt der nächste Start die Sitzung.

Wurde NyrexVJ nicht ordentlich beendet, lädt der nächste Start die alte Sitzung nicht von selbst, weil ein fehlerhafter Clip es erneut zum Absturz bringen könnte. Es zeigt das Fenster Arbeit wiederherstellen. Die erste Zeile der Liste ist `autosave.json`, markiert als neueste, die anderen Zeilen sind die datierten Kopien. Du wählst eine und drückst Auswahl wiederherstellen, oder du öffnest die ungespeicherte Creator-Szene, oder du drückst Neu beginnen. Das Fenster sagt auch, ob ein Absturzbericht gespeichert wurde oder das Programm wahrscheinlich von außen beendet wurde, zum Beispiel durch einen Stromausfall oder den Task-Manager.

## Von einem sauberen Stand beginnen {#data-reset}

Benenne um, statt zu löschen, damit du zurückgehen kannst. Mach es bei geschlossenem NyrexVJ. Von klein nach groß:

1. Fensteranordnung: Einstellungen, Aussehen, Fensteranordnung zurücksetzen, oder einmal mit `--reset-layout` starten. Siehe [Oberfläche, Arbeitsbereiche und Barrierefreiheit](#interface/interface-recovery).
2. Die gespeicherte Sitzung: einmal mit `--fresh` starten. Es wird nichts gelöscht.
3. Tastenkürzel: `shortcuts.json` umbenennen. Die Standardtasten kommen zurück.
4. Steuerungs-Zuordnungen: `controls.json` umbenennen.
5. Alle Einstellungen: `settings.json` umbenennen. NyrexVJ startet mit den Standardwerten einer neuen Installation. Presets, Medien, Shader und alles andere bleiben.
6. Alles: den ganzen Datenordner umbenennen. NyrexVJ legt beim nächsten Start einen neuen an. Um zurückzugehen, schließe es und benenne den Ordner zurück.

Das Löschen von `cache`, `ffmpeg` und `models/person` gibt Platz frei und kostet nur Zeit, weil NyrexVJ die umgewandelten Dateien neu erzeugt und du FFmpeg und das Modell neu laden kannst.

## Sichern und umziehen {#data-backup}

Kopiere den Datenordner an einen sicheren Ort, um alles zu sichern. Zum Umzug auf einen anderen Computer kopierst du ihn dort an dieselbe Stelle. Presets und Sitzungen merken sich Clips über ihren Namen, behalte also die Dateinamen deiner Shader, Modelle und Medien, wenn du sie verschiebst. Um eine Show samt allem, was sie nutzt, umzuziehen, ist ein Show-Paket einfacher als den Ordner zu kopieren, siehe [Show-Pakete](#presets/show-packages).

Ist der ganze Ordner zu groß, zum Beispiel wegen Aufnahmen und Medien, kopiere diese und lass den Rest weg:

- `settings.json`, `controls.json`, `cues.json`, `timeline.json`, `events.json`, `shortcuts.json` und die Ordner `shortcut-presets`, `workspaces`, `midi_profiles`, `venues`
- `presets`, `shows`, `clips`, `nodes`, `shaders`, `texts`, `particles`, `chains`, `fonts`, `models`, `textures`, `luts`, `masks`, `languages`, `plugins`
- `media`, wenn deine Clips nicht woanders liegen
- `stream_secrets.json`, nur wenn du die Stream-Passwörter auf dem neuen Computer haben willst, und dann halte die Kopie privat

Du brauchst `cache`, `ffmpeg`, `recovery`, `resoport-staging`, die Logs und `Recordings` nicht. Die Schlüssel `netsync_key`, `api_token` und `collab_users.json` gehören zu einem Computer. Lass sie weg und erzeuge auf dem anderen Computer neue.

Mach die Sicherung bei geschlossenem NyrexVJ. Dann ist jede Datei in ihrem endgültigen Zustand, und keine temporäre Datei steckt in der Kopie.

# Fehlersuche und häufige Fragen {#troubleshooting}

Die meisten Probleme hinterlassen eine Zeile im Log, und die meisten haben eine kurze Lösung. Dieses Kapitel geht nach Bereichen vor. Jede Tabelle nennt, was du siehst, die wahrscheinliche Ursache und was du tun kannst, und sie zitiert Meldungen so, wie das Programm sie zeigt. Teile, die nie auf echter Hardware probiert wurden, sagen das.

## Das Bild ist schwarz {#black-picture}

Prüf zuerst die einfachen Dinge. Ist Blackout an, die Taste `B` schaltet ihn um? Steht der Master-Pegel auf null? Steht die Layer-Deckkraft auf null oder der Layer auf Bypass? Spielt die Zelle wirklich? Ist das Ausgabefenster schwarz, das Fenster Ausgabe aber nicht, prüf die Ausgabe-Einstellungen, das Testbild und das Display. Steht AUSGABE SCHWARZ in der Menüleiste, hat der Ausgabewächter es bemerkt, siehe [Überwachung von Ausgabe und Speicher](#performance/perf-watch).

## Start {#trouble-start}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Das Fenster öffnet sich nicht und das Programm endet sofort | Der Grafiktreiber hat keinen OpenGL-3.3-Kontext geliefert. Das Log sagt Could not create a window with an OpenGL 3.3 core context | Aktualisiere den Grafiktreiber. Ein Software-OpenGL-Treiber geht auch, aber langsam. NyrexVJ zeigt kein Meldungsfenster, lies also das Log. |
| Das Fenster liegt außerhalb des Bildschirms oder die Panels sind durcheinander | Eine gespeicherte Position oder Anordnung passt nicht mehr zum Bildschirm | Siehe [Wenn Anordnung oder eine Einstellungsdatei beschädigt ist](#interface/interface-recovery) und die Reset-Optionen unter [Startoptionen](#cli/cli-common). |

## Bild, Ausgänge und Projektoren {#trouble-picture}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Das Ausgabefenster konnte nicht geöffnet werden | Das System hat das Fenster verweigert. Das Log sagt Could not create the output window | Lies das Log und öffne die Ausgabe noch einmal. |
| Ausgabe-Bildschirm fehlt in der Statusleiste, Bildschirm fehlt auf der Ausgabeseite | Der Bildschirm oder Projektor einer Ausgabe ist nicht angeschlossen oder liegt an einer anderen Stelle | Schließ ihn wieder an. Die Ausgabe wartet in einem Fenster und geht wieder in den Vollbildmodus, wenn der Bildschirm zurück ist. Bei zwei gleichen Bildschirmen und nur einem angeschlossenen wartet eine Ausgabe, und Zwei Ausgaben liegen auf derselben Anzeige kann erscheinen. Einen echten Bildschirm oder Projektor abzuziehen wurde nie probiert. |
| Tearing oder wiederholte Bilder auf manchen Ausgaben | Die Ausgaben liegen auf Bildschirmen mit unterschiedlicher Bildwiederholrate, und der Software-Frame-Lock kann sie nicht im Takt halten. NyrexVJ steuert kein Genlock | Nimm Bildschirme mit gleicher Bildwiederholrate für Ausgaben, die zusammen laufen müssen. |
| Flächen eines 3D-Mappings verdecken sich in falscher Reihenfolge | Das Ausgabefenster hat vom Treiber keinen Tiefenpuffer bekommen und zeichnet die Flächen in Listenreihenfolge. Der Block 3D-Mapping zeigt eine orange Zeile, und das Log sagt es | Bring die Flächen von hinten nach vorn in Reihenfolge. Es wurde kein Treiber gesehen, der einem Fenster keinen Tiefenpuffer gibt. |
| Das Bild bleibt schwarz oder steht, nachdem der Grafiktreiber neu gestartet ist | Ein Treiber-Reset, zum Beispiel eine Zeitüberschreitung des Treibers unter Windows | Starte NyrexVJ neu und mach mit dem Autosave weiter. Beim nächsten Mal können Grafiktreiber-Resets erkennen und Ausgabebild überwachen es neu starten oder melden, siehe [Bildrate und Budget](#performance/perf-frame). Ein Reset auf einer echten Grafikkarte wurde nie ausgelöst. |

## Die Visuals reagieren nicht auf die Musik {#no-reaction}

Wähl im Abschnitt Audio-Eingang des Status-Fensters eine Audioquelle. Die Anzeigen müssen sich bewegen. Tun sie das nicht, sagt das Fenster, dass auf diesem Gerät kein Ton ankommt. Spiel etwas auf dem gewählten Ausgang ab oder wähl eine andere Quelle. Prüf dann, dass ein Layer, der Master oder ein Effekt ein Band mit einer Stärke über null hat. Ohne Quelle folgen die Clips dem BPM-Takt. Sagt das Fenster Das Audiogerät ist nicht mehr verfügbar, wurde das Gerät abgezogen oder von einem anderen Programm belegt, wähl es also noch einmal. Das Demosignal zeigt, ob die Clips überhaupt reagieren. Siehe [Audio und Musik](#audio).

## OBS zeigt nichts {#obs-nothing}

Spout funktioniert nur unter Windows. Hak Per Spout an OBS senden an, installiere das obs-spout2-plugin, füge in OBS eine Quelle Spout2 Capture hinzu und wähl den Sender. Ist es schwarz, prüf den Sendernamen. Als Alternative öffnest du das Ausgabefenster und nimmst es auf, oder nutzt NDI.

## Netzwerk-Streams, NDI und Kameras {#trouble-streams}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| NDI-Runtime nicht gefunden. Siehe Einstellungen, Ausgabe. | Die NDI-Runtime ist nicht installiert oder nicht zu finden | Installiere die NDI-Runtime mit NDI Tools herunterladen. NDI wurde nie mit der echten Runtime ausgeführt. |
| Netzwerk-Streams sind nicht verfügbar | Die FFmpeg-Bibliotheken fehlen | Richte FFmpeg ein, siehe [FFmpeg](#video/ffmpeg). |
| Die vier Stream-Clips bleiben leer | Netzwerk-Stream-Eingänge erlauben ist aus, wie am Anfang | Hak es nur an, wenn du RTSP-, SRT- oder UDP-Video empfangen willst. |
| Eine Lausch-Adresse wird abgelehnt | Eine udp://- oder srt://-Lausch-Adresse ohne Host würde auf jeder Netzwerkkarte einen Port öffnen | Nimm eine Adresse wie 127.0.0.1, oder hak Auf allen Netzwerkadressen lauschen an. |
| Die Netzwerk-Ausgabe konnte nicht gestartet werden, oder Verbindung fehlgeschlagen, neuer Versuch in 5 s | FFmpeg fehlt (FFmpeg wird für die Netzwerk-Ausgabe gebraucht und wurde nicht gefunden.) oder der Empfänger ist nicht erreichbar | Richte FFmpeg ein, prüf Adresse, Port und Firewall des Empfängers. NyrexVJ versucht es von selbst noch einmal. |

Netzwerk-Streams wurden nur auf einem Computer gegen Test-Sender und FFmpeg ausgeführt. SDI hat keine Ausgabe. Siehe [Live-Quellen: Spout, NDI und Kameras](#live-sources).

## Ein Video spielt nicht {#video-no-play}

Video braucht die FFmpeg-Bibliotheken. Sieh ins Clip-Fenster. Sagt es, dass FFmpeg fehlt, nutz FFmpeg einrichten. Spielt das Video ruckelig, sieh dir den Video-Monitor unter Einstellungen, Leistung an und probier eine HAP-Version der Datei.

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| FFmpeg fehlt oder ist unvollständig. | Die FFmpeg-Bibliotheken werden nicht gefunden | Nutz FFmpeg einrichten, siehe [FFmpeg](#video/ffmpeg). |
| Die Datei dieses Clips fehlt. Der Clip bleibt im Projekt und spielt wieder, sobald die Datei zurück ist. | Die Datei wurde verschoben oder umbenannt, oder ihr Laufwerk ist nicht angeschlossen | Leg die Datei zurück oder verknüpfe sie neu mit der [Medienverwaltung](#video/media-manager). Sie findet fehlende und doppelte Medien und löscht oder verschiebt nie etwas. |
| Ein Video endet zu früh | Die Datei ist abgeschnitten | Abgeschnittene Testdateien geben eine Meldung. Beschädigte Dateien aus echten Quellen wurden nicht probiert, kopiere oder konvertiere die Datei also neu. |
| Eine Dolby-Vision- oder HDR10+-Datei sieht falsch aus | Der Video-Monitor erkennt und nennt sie nur. Die Basisschicht spielt, die Zusatzdaten werden ignoriert | Wandle die Datei vor der Show in HDR10 (PQ, BT.2020) oder SDR um. |

## Ein Video sieht flau und grau aus {#hdr-flat}

Die Datei ist wahrscheinlich HDR, und der Video-Monitor unter Einstellungen, Leistung sagt das. Schalte unter Einstellungen, Leistung, Farbe HDR-Videos auf SDR abbilden (Tone Mapping) ein und lass Videofarben auf der Grafikkarte umrechnen an. Sieht es dann immer noch falsch aus, ändere Referenzweiß und Spitzenhelligkeit des Videos, oder wandle die Datei vor der Show in SDR um. Die Option ist in einer neuen Installation an, aber eine Einstellungsdatei aus einer älteren Version lässt sie aus, schalte sie also selbst ein. Sie wirkt nur, solange die Grafikkarte die Farben umrechnet, deshalb bleiben HAP-Videos und Videos, die der Prozessor umrechnet, flau.

## Ein Shader lässt sich nicht kompilieren {#shader-error}

Das Clip-Fenster zeigt die Meldung mit der Zeilennummer deiner Datei. Korrigiere die Datei und speichere sie, NyrexVJ lädt sie neu. Bis dahin läuft die letzte funktionierende Version weiter.

## MIDI oder OSC tut nichts {#control-nothing}

Wähl bei MIDI das Gerät unter Gerät und prüf, dass der Controller nicht von einem anderen Programm benutzt wird. Prüf unter Linux, dass er in `aconnect -l` auftaucht. Hak bei OSC OSC-Nachrichten empfangen an, nutz Port 9010 und erlaube das Programm in deiner Firewall, wenn der Sender ein anderer Computer ist. Die Einstellungsseite zeigt die letzte Nachricht, die angekommen ist. Prüf bei DMX, ob DMX über Art-Net empfangen angehakt ist, ob der Port stimmt und ob das Pult an diesen Computer sendet und nicht an einen anderen. Das Fenster zeigt, wie viele Pakete angekommen sind.

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| NyrexVJ konnte diesen MIDI-Port nicht öffnen | Der Port ist weg, oder ein anderes Programm hat ihn exklusiv geöffnet | Schließ den Controller wieder an, schließ das andere Programm oder wähl einen anderen Port. |
| Die Webseite lädt nicht | Die Web-Oberfläche ist aus, bis du sie einschaltest, und jede Anfrage braucht das Token | Hak Web-Oberfläche einschalten an und nutz das Token, das dort steht. |
| Ein Gast zeigt konnte sich nicht anmelden, ist für eine Minute gesperrt oder nutzt eine Version, die nicht passt | Die Einladung oder der Schlüssel passt nicht, zu viele falsche Versuche, oder der andere Computer hat eine andere Version | Schick eine neue Einladung. Beide Computer brauchen dieselbe Version. Siehe [Zusammenarbeit](#control/control-collab). |

## Aufnahme {#trouble-recording}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Für die Aufnahme wird FFmpeg gebraucht, es wurde aber nicht gefunden. | Kein FFmpeg | Richte FFmpeg ein, siehe [FFmpeg](#video/ffmpeg). |
| Mit diesem FFmpeg funktioniert auf diesem Computer kein Videoformat. | Der FFmpeg-Build hat keinen Encoder, den NyrexVJ nutzen kann | Nimm einen anderen FFmpeg-Build, zum Beispiel den, den NyrexVJ einrichtet. |
| Dieses Format kann keinen Ton speichern. | Das gewählte Format hat keine Tonspur | Wähl ein anderes Format oder schalte den Ton aus. |
| Die Aufnahme konnte nicht gestartet werden, oder Aufnahme fehlgeschlagen | Die Seite und das Log nennen den Grund: Die Logzeile beginnt mit Recording failed | Lies diese Zeile. Siehe [Aufnahme](#recording). |

## Updates {#trouble-updates}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Automatische Updates sind auf diesem System nicht verfügbar | Unter Linux braucht der Updater `libcurl.so.4` | Installiere libcurl, oder nutz Download-Seite öffnen und installiere von Hand. |
| Du willst die alte Version zurück | Eine neue Version hat ein Problem | Einstellungen, Updates, Versionen: Versionsliste laden, Version wählen, Zurück auf Version, Jetzt neu starten. Deine Einstellungen werden vorher kopiert. Dein Datenordner bleibt, wie er ist, aber eine ältere Version liest Dateien einer neueren nur so weit, wie sie sie kennt. |
| Die Versionsliste ist leer oder sagt, dass GitHub die Anfrage abgelehnt hat | Zu viele Anfragen in kurzer Zeit oder keine Verbindung | Versuch es später noch einmal. Ohne die Liste nutz Download-Seite öffnen und nimm das Release von Hand. |

Der Updater für Windows wurde nicht probiert. Siehe [Updates](#install/updates-intro).

## Plugins {#trouble-plugins}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Sicherer Modus: Das Plugin lief, als NyrexVJ abgestürzt ist. | Der Absturzbericht nannte das Plugin, und es steht in `plugins/disabled.json` | Kümmere dich um die Ursache und drück dann Wieder aktivieren. |
| Fehlgeschlagen, oder Ein fehlgeschlagenes Plugin bleibt ausgeschaltet, bis NyrexVJ neu gestartet wird. | Das Plugin war zu langsam, hing oder ist gescheitert und wurde für diese Sitzung ausgeschaltet | Aktualisiere oder entferne das Plugin und starte NyrexVJ neu. Mit In eigenem Prozess ausführen wird nur dieser Prozess gestoppt. |
| Diese Show braucht das Plugin, das hier nicht verfügbar ist | Das Plugin ist auf diesem Computer nicht installiert | Installiere es. Die Show öffnet sich, und der Clip bleibt leer. |

Plugin-Videoeffekte liefen nie auf einer Grafikkarte. Siehe [Plugins](#plugins).

## 3D-Modelle {#trouble-models}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Ein Modell lädt nicht | Die Datei ist beschädigt, zu groß oder nutzt eine nicht unterstützte Funktion | Der Tooltip des Clips und das Log nennen den Grund. Siehe [Grenzen, die die Show schützen](#models/model-limits). |
| Das Video unter einem transparenten 3D-Layer verschwindet, wenn du einen Effekt hinzufügst | ein Licht-Effekt (Glow, Light Rays und andere) wirft Licht in die leere Fläche, oder ein Schmier- oder Echo-Effekt wiederholt das Objekt dort | Leg den Effekt auf einen Layer darunter oder in die Master-Kette, oder nimm einen Effekt, der den transparenten Bereich behält. |

## Sync und Zeitleiste {#trouble-sync}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Ein Follower kann die Show nicht ändern | Follower senden nur Begrüßungen, Zeit-Pings und Bitten um erneutes Senden. Der Master sendet Beat, Tempo, Timecode und den Show-Zustand | Ändere die Show auf dem Master. Mediendateien werden nie gesendet, jeder Computer braucht also seine eigene Kopie. |
| Die Zeitleiste oder die Cue-Liste fehlt, nachdem du zu einer älteren Version zurückgegangen bist | Eine Datei mit neuerem Format wird wie eine beschädigte abgelehnt und als `timeline.json.damaged` oder `cues.json.damaged` behalten | Sieh im Datenordner nach, siehe [Kopien, die das Programm anlegt](#files/data-copies). |

Zwei Computer wurden nicht auf echter Hardware synchronisiert, und NyrexVJ hat kein Genlock. Siehe [Show-Sync und Timecode](#sync) und [Die Show-Zeitleiste](#timeline).

## Bühne, DMX und VRChat {#trouble-stage}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Ein VRChat-Wert wird scheinbar ignoriert | VRChat meldet nur geänderte Werte, ein fehlender Name beweist also nicht, dass er abgelehnt wurde | Schließ jedes andere Programm, das auf Port 9001 lauscht, denn nur eines kann es. |

DMX-Fixtures, ein echtes Denon-Gerät mit StageLinq und das Unreal-Plugin wurden nie probiert. Siehe [Bühne: DMX, VRSL und VRChat](#stage).

## Einstellungen und Dateien {#trouble-files}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Einstellungen oder Presets fehlen, nachdem du zu einer älteren Version zurückgegangen bist | Eine neuere Version hat sie geschrieben | NyrexVJ behält neben der Datei eine Kopie wie `settings.json.from-<release>`. Siehe [Kopien, die das Programm anlegt](#files/data-copies). |
| Die Tastenkürzel konnten nicht gespeichert werden, oder Die Datei lässt sich nicht schreiben, vielleicht hat ein anderes Programm sie geöffnet | Die Datei ist schreibgeschützt oder in einem anderen Programm offen | Schließ das andere Programm und prüf die Rechte des Datenordners. |
| Ein Preset, ein Profil oder eine Bibliotheksdatei konnte nicht gelesen werden | Die Datei ist beschädigt | Das Programm behält daneben eine Kopie, zum Beispiel `fixtures.json.damaged`, und macht mit den Standardwerten weiter. |

## Das Programm ist abgestürzt {#crash}

NyrexVJ speichert die Sitzung alle 30 Sekunden. Nach einem Absturz öffnet der nächste Start das Fenster Arbeit wiederherstellen, das sagt NyrexVJ ist abgestürzt. Ein Absturzbericht wurde gespeichert, oder Es wurde kein Absturzbericht geschrieben, wenn das Programm von außen beendet wurde, zum Beispiel durch einen Stromausfall. Wähl mit Auswahl wiederherstellen einen Autosave, oder wähl Neu beginnen.

## Einen Bericht sammeln {#trouble-report}

Das Fehlerbericht-Formular auf GitHub fragt nach der Version von NyrexVJ, was passiert ist, deinem System und deiner Grafikkarte und nach der Berichtsdatei oder dem Ende des Logs. Einstellungen, Fehlerbericht stellt das für dich zusammen.

- **Dieser Computer** zeigt die Version, das System, den Prozessor, den Speicher, die Grafikkarte mit ihrer OpenGL-Version, ob FFmpeg geladen ist, die Audioquelle und den Datenordner.
- **Probleme** zählt die Fehler und Warnungen im Log dieser Sitzung und zeigt die letzten davon in Rot und Gelb. Es sagt auch, wenn die letzte Sitzung mit einem Absturz endete. Logdatei öffnen zeigt das Log im Dateimanager.
- **Bericht für GitHub** hat ein Feld für das, was passiert ist. Berichtsdatei erstellen schreibt eine Textdatei in den Ordner `reports` im Datenordner, mit allem oben, dem Absturzbericht der letzten Sitzung, dem Ende des vorigen Logs und dem Ende dieses Logs. Dein Benutzerordner wird zu `~`, dein Benutzername zu `[user]`, und Geheimnisse werden zu `[hidden]`. Datei zeigen zeigt sie, Text kopieren kopiert sie, und Auf GitHub melden öffnet einen neuen Fehlerbericht mit eingetragener Version und System und zeigt die Datei, damit du sie in das Issue ziehen kannst.

Lies die Datei, bevor du sie hochlädst. Namen deiner Dateien, Clips und Ordner außerhalb des Benutzerordners bleiben drin.

Ohne das Programm, oder wenn es nicht startet, sammelst du dasselbe von Hand:

1. Öffne den Datenordner mit Datei, Datenordner öffnen.
2. Nimm das Ende von `nyrexvj.log`. Nimm nach einem Absturz auch `nyrexvj.previous.log`, denn der nächste Start benennt das alte Log dorthin um und ersetzt ein älteres.
3. Nach einem Absturz zeigt das Fenster Arbeit wiederherstellen den Absturzbericht und das Ende des vorigen Logs unter Details für Fehlerberichte. Details kopieren kopiert sie.
4. Drück bei einem Videoproblem Bericht über den Videoweg kopieren (Einstellungen, Leistung, Videos). Drück bei einem Mixxx-Problem Diagnose kopieren (Einstellungen, Sync, Mixxx).
5. Sieh den Text durch, bevor du ihn postest. Geheimnisse werden durch `[hidden]` ersetzt, die Namen deiner Dateien und Ordner aber nicht, siehe [Log, Absturzbericht und was du schickst](#files/data-logs).

NyrexVJ schickt von sich aus nichts. Poste den Text oder die Datei auf [GitHub](https://github.com/MarlonXDev/NyrexVJ/issues).

## Fragen, die oft kommen {#faq}

Ist es kostenlos? Ja. NyrexVJ ist Open Source unter der MIT-Lizenz.

Braucht es das Internet? Nur um nach Updates zu suchen und, wenn du die Schaltfläche drückst, um FFmpeg, das KI-Modell der Personenerkennung oder das Tiefenmodell herunterzuladen. Alles andere funktioniert offline, und nichts von deinem Computer wird gesendet.

Läuft es unter macOS? Ja, seit 0.130 ab macOS 11, mit Apple Silicon und mit Intel. Es gibt Builds für Windows, Linux und macOS. Der Build-Dienst kompiliert und testet alle drei und startet den Linux- und den macOS-Build. Niemand hat den Windows- oder den macOS-Build bisher auf einem echten Rechner ausgeführt. [macOS](#install/macos) sagt, was wie funktioniert.

Kann ich es mit VRChat nutzen? Ja, schick das Bild an OBS oder nimm das Ausgabefenster auf, und nutze die VRChat-Parameter der Seite Bühne, wenn du magst. Spout gibt es nur unter Windows.

Warum bleiben die Clip-Namen englisch? Damit sie zu dem passen, wie andere VJ-Programme sie nennen.

# Die Befehlszeile {#cli}

NyrexVJ lässt sich mit Optionen starten, aus einem Terminal oder aus einer Verknüpfung, die sie hinter dem Programmnamen hat. Ein paar sind im Alltag nützlich, zum Beispiel um eine Show in einem festen Zustand zu starten. Die meisten führen Selbsttests, Messungen und Screenshots aus. Dieses Kapitel listet jede Option, die das Programm kennt, in Gruppen.

## So funktionieren Optionen {#cli-how}

Schreib die Optionen hinter den Programmnamen, durch Leerzeichen getrennt. Eine Option mit Wert nimmt das nächste Wort, setz also einen Namen mit Leerzeichen in Anführungszeichen. Ein paar Optionen haben einen optionalen Wert, zum Beispiel `--manual` oder `--creator`. Sie nehmen das nächste Wort nur, wenn es nicht mit einem Minuszeichen beginnt.

Eine Option, die das Programm nicht kennt, wird ignoriert, ebenso eine Option, die einen Wert braucht, aber als Letztes in der Zeile steht. Die einzige Ausnahme ist `--library-kind`: Ein falscher Wert bricht den Start mit einer Zeile im Log und dem Exit-Code 2 ab. Ein Dateiname ohne Option wird als ResoPort-Archiv geöffnet, siehe [ResoPort](#presets/resoport).

Manche Optionen nutzen Umgebungsvariablen. Du setzt sie, bevor das Programm startet, und gibst sie nicht als Option an:

| Variable | Wirkung |
| --- | --- |
| `NYREXVJ_DATA_DIR` | Diesen Ordner als Datenordner nutzen, siehe [Wo er liegt](#files/data-where). Nutze sie für jeden Testlauf, damit deine eigenen Einstellungen unberührt bleiben |
| `NYREXVJ_FFMPEG_DIR` | Die FFmpeg-Bibliotheken zuerst in diesem Ordner suchen |
| `NYREXVJ_NO_FFMPEG` | Auf einen beliebigen Wert setzen, um zu laufen, als wäre FFmpeg nicht installiert |
| `NYREXVJ_NDI_LIB` | Pfad der NDI-Laufzeitbibliothek, die statt der installierten geladen wird |
| `NYREXVJ_PULSE_LIB`, `NYREXVJ_ALSA_LIB`, `NYREXVJ_CURL_LIB` | Linux: Name oder Pfad der PulseAudio-, ALSA- oder libcurl-Bibliothek, die statt der üblichen geladen wird |
| `NYREXVJ_UITEST_SHOTS` | Mit `--interface-uitest`: ein Ordner, in dem die Screenshots des Laufs bleiben |
| `NYREXVJ_REQUIRE_VIDEO` | Mit `--color-selftest` und `--flow-selftest`: scheitern, statt die Videoprüfungen zu überspringen, wenn FFmpeg fehlt |

## Startoptionen {#cli-common}

Diese Optionen ändern, wie die Show startet. Die meisten gelten nur für diesen Lauf.

| Option | Wirkung |
| --- | --- |
| `--preset NAME` | Beim Start ein Werks- oder eigenes Preset laden. Ein Name, der nicht gefunden wird, kommt ins Log |
| `--fresh` | Die gespeicherte Sitzung ignorieren und mit der Standard-Show starten |
| `--decks A,B,C` | Deck 1, 2, 3 und so weiter (bis zu 16) mit diesen Werks-Looks füllen. Der erste füllt auch die Layer und den Master. Ein Name, der nicht gefunden wird, wird übersprungen und kommt ins Log |
| `--clip NAME` | Mit einem leeren Deck starten, das nur diesen Clip spielt |
| `--effect NAME` | Diesen Effekt in den ersten Master-Effektplatz legen |
| `--column N` | Nach dem Start Spalte N (1 bis 8) auslösen |
| `--transition NAME` | Übergangsart für Deckwechsel. Eine eigene Übergangsdatei gibst du als `Transition: <Dateiname ohne Endung>` an |
| `--transition-seconds S` | Länge dieses Übergangs in Sekunden |
| `--resolution IDX` | Bildauflösung nach ihrem Platz in der Liste unter Einstellungen, Ausgabe, Qualität: 0 ist 960 x 540, 1 ist 1280 x 720, 2 ist 1920 x 1080, 3 ist 2560 x 1440, 4 ist 3840 x 2160 |
| `--quality 0\|1\|2\|3` | Layer-Auflösung für diesen Lauf: 0 Volle Qualität, 1 Ausgewogen, 2 Leistung, 3 Automatisch |
| `--lang CODE` | In dieser Sprache starten: en, de, es, fr, it, pt, nl, ja, pl, ru, tr, sv, cs, da, ko, zh oder der Code einer Sprachdatei |
| `--audio-demo` | Das Demo-Audiosignal nutzen |
| `--osc-port N` | Auf OSC an Port N hören, auch wenn OSC in den Einstellungen aus ist |
| `--ndi NAME` | Den NDI-Sender mit diesem Namen starten |
| `--venue NAME\|PFAD` | Beim Start ein gespeichertes Venue-Setup laden, mit seinem Namen aus dem Ordner venues oder mit dem Pfad einer Venue-Datei |
| `--no-update-check` | Die Update-Prüfung überspringen. Sie verhindert auch, dass Ausgabefenster beim Start öffnen wirkt, nimm dafür `--output` |
| `--no-plugins` | Plugins für diesen Lauf abschalten |
| `--welcome` und `--no-welcome` | Das Willkommensfenster erzwingen oder überspringen |
| `--gpu-particles [0\|1]` | Die experimentellen GPU-Partikel einschalten (ohne Wert oder 1) oder ausschalten (0). Die Einstellung bleibt erhalten wie jede Änderung in den Einstellungen |
| `--reset-layout` | Die gespeicherte Fensteranordnung als `layout_v9.ini.bad` beiseitelegen und die Standardanordnung aufbauen, für ein Fenster, das sich nicht mehr bedienen lässt |
| `--reset-interface` | Wie `--reset-layout`, legt außerdem die Kürzeldatei beiseite und setzt Oberflächengröße, Bildschirmskalierung, Kontrast, Tastaturbedienung und die gemerkte Fenstergröße und -position zurück |
| `--check-shaders` | Jeden Shader kompilieren und mit Code 1 beenden, wenn einer scheitert |
| `--crash-test` | Eine Sekunde nach dem Start absichtlich abstürzen, um die Absturzwiederherstellung auszuprobieren. Nie in einer Show nutzen |
| `--after-crash` | Setzt NyrexVJ selbst, wenn es nach einem Absturz neu startet: es wartet, lädt die letzte automatische Sicherung und sagt das |
| `--restart-delay S` | Mit `--after-crash`: S Sekunden (0 bis 120) warten, bevor das Fenster aufgeht |
| `--restart-count N` | Mit `--after-crash`: die Zahl der Neustarts hintereinander; ab 5 gibt es keinen weiteren automatischen Neustart |

> Hinweis: `--no-prewarm`, `--video-mode`, `--no-hap-direct` und `--no-gpu-convert` sind keine Startoptionen. Das Programm liest sie nur in den Benchmarks und Selbsttests (siehe [Tests und Messungen](#cli/cli-tests)), wo sie den Videoweg für den Lauf ändern. Bei einem normalen Start tun sie nichts.

## Fenster und Ansichten {#cli-windows}

Diese Optionen öffnen beim Start ein Fenster oder eine Seite. Sie sind praktisch für Screenshots und um eine Anordnung wiederzufinden.

| Option | Wirkung |
| --- | --- |
| `--output` | Die Ausgabefenster beim Start öffnen |
| `--output-pattern` | Auf allen Ausgängen das Testbild zeigen |
| `--select-output N` | In den Ausgabe-Einstellungen den Tab von Ausgang N (1 bis 4) zeigen |
| `--settings IDX` | Die Einstellungen auf Seite IDX öffnen, ab 0 gezählt in der Reihenfolge der Seitenliste: 0 Allgemein, 1 Aussehen, 2 Audio, 3 Ausgabe, 4 Aufnahme, 5 Steuerung, 6 Bühne, 7 Sync, 8 Updates, 9 Tastenkürzel, 10 Leistung, 11 Plugins, 12 Info |
| `--tab IDX` | Einen Tab oder ein Fenster nach vorn holen: 0 Presets, 1 Bibliothek, 2 das Audio-Fenster, 3 das Master-Fenster, 4 das Status-Fenster |
| `--trigger-tab` | Das Trigger-Fenster nach vorn holen |
| `--select-layer N` | Layer N (1 bis 4) auswählen |
| `--library-mode N` | Die Bibliothek auf Seite N starten: 0 Clips, 1 Effekte, 2 Dateien |
| `--library-kind N` | Die Clip-Liste der Bibliothek auf Art N starten, von 0 (Alle) bis 11 (Routing). Ein anderer Wert, ein Text oder keine Zahl wird mit einer Zeile im Log und Exit-Code 2 abgelehnt, und es öffnet sich kein Fenster |
| `--manual [ID]` | Dieses Handbuch beim Start öffnen, bei dem Kapitel ID oder bei `ID/Abschnitts-ID`, wenn du es angibst, zum Beispiel `--manual outputs` |
| `--timeline` | Das Fenster der Show-Zeitleiste beim Start öffnen |
| `--show-packages [0\|1]` | Das Fenster Show-Paket beim Start öffnen, im Tab Exportieren (0, der Standard) oder im Tab Importieren (1) |
| `--community-packages [0\|1\|2]` | Das Fenster Community-Pakete beim Start öffnen, im Tab Installiert (0, der Standard), im Tab Installieren (1) oder im Tab Erstellen (2) |
| `--generators [0\|1]` | Das Fenster Text und Partikel beim Start öffnen, im Tab Text (0, der Standard) oder im Tab Partikel (1) |
| `--generator-select NAME` | Mit `--generators` diesen eingebauten Partikel-Clip oder diese gespeicherte Datei öffnen |
| `--chains [0..4]` | Das Fenster Effektketten beim Start für Layer 1 bis 4 (0 bis 3) oder den Master (4) öffnen. `--chain-select NAME` wählt darin eine Kette aus |
| `--creator [NAME]` | Den Clip Creator beim Start öffnen, mit der eingebauten Szene dieses Namens, wenn du einen angibst |
| `--node-editor [NAME]` | Den Node-Effekt-Editor beim Start öffnen, mit dem Effekt NAME, wenn du ihn angibst |
| `--shader-editor [DATEI]` | Den Shader-Editor beim Start öffnen, mit einer Datei aus dem Ordner shaders, wenn du eine angibst, sonst mit einer Vorlage |
| `--routing-demo` | Ein kleines Beispiel mit Routing-Clips aufbauen und das Fenster Video-Routing öffnen, für Screenshots |
| `--demo-update ZUSTAND` | Die Update-Karte als `available`, `downloading`, `ready` oder `later` zeigen, ohne ein echtes Update |
| `--spout-test-pattern` | Einen falschen Spout-Sender namens Test Pattern anbieten, um den Spout-Eingang ohne Windows auszuprobieren |

## Pakete und ResoPort {#cli-packs}

Diese Befehle arbeiten mit Dateien, starten kein Fenster und beenden sich, wenn sie fertig sind. Community-Pakete sind unter [Community-Pakete](#presets/community-packages) beschrieben, ResoPort unter [ResoPort](#presets/resoport).

| Option | Wirkung |
| --- | --- |
| `--pack-build ORDNER DATEI` | Ein Community-Paket aus einem Ordner bauen und beenden. `--pack-overwrite` ersetzt eine vorhandene Datei |
| `--pack-info DATEI` | Zeigen, was ein Community-Paket enthält und ob es sich installieren ließe, und beenden |
| `--pack-install DATEI` | Ein Community-Paket installieren und beenden. `--pack-accept-plugin`, `--pack-allow-downgrade`, `--pack-keep-mine` und `--pack-replace` geben die Zustimmung oder die Wahl, die sie nennen, wo sie nötig ist |
| `--pack-remove KENNUNG` | Ein installiertes Community-Paket entfernen und beenden |
| `--pack-file DATEI` | Das Fenster Community-Pakete im Tab Installieren mit dieser Datei öffnen |
| `--resoport-inspect DATEI` | Die Einträge eines ResoPort-Archivs auflisten, ohne etwas zu importieren, und beenden. Exit-Code 0: aufgelistet, 1: die Datei lässt sich nicht lesen, 2: gelesen, aber nicht aufgelistet |
| `--resoport-check DATEI` | Eine ResoPort-Datei lesen, dieselbe Vorschau wie das Importfenster aufbauen, den Bericht als JSON und Text in den Ordner `resoport-reports` des Datenordners schreiben und beenden. Es importiert nichts. Exit-Code 0: Bericht geschrieben, 1: Datei oder Bericht gescheitert |
| `--resoport-media ORDNER` | Mit `--resoport-check`: ein weiterer Ordner, in dem nach den Medien gesucht wird. Du kannst ihn mehrmals angeben |
| `--resoport-out ORDNER` | Mit `--resoport-check`: den Bericht stattdessen in diesen Ordner schreiben |

## Selbsttests {#cli-selftests}

Ein Selbsttest lässt einen Teil des Programms in der echten Engine laufen, schreibt ins Log, was er gefunden hat, und beendet sich mit Code 0, wenn alles gut ging, und mit Code 1, wenn etwas scheiterte. Die meisten nehmen `--bench-out DATEI.json` für ein geschriebenes Ergebnis. Etliche brauchen ein Fenstersystem, nutze also auf einem Rechner ohne Bildschirm eine virtuelle Anzeige. Tests, die Dateien schreiben, nutzen einen temporären Datenordner oder bitten dich, `NYREXVJ_DATA_DIR` zu setzen. Sie liefen auf Software-OpenGL. Sie belegen die Logik des Programms, nicht die Geschwindigkeit oder die Treiber einer echten Grafikkarte.

| Option | Wirkung |
| --- | --- |
| `--record-selftest` | Ein Testbild durch die echte Aufnahme schicken und prüfen, was beim Encoder ankommt |
| `--api-selftest` | Die Web-Oberfläche und die REST-API durch die echte Engine testen |
| `--plugin-selftest ORDNER` | Das Plugin im ORDNER durch die echte Engine laden und eine Modulationsquelle und eine Bildquelle prüfen. `--plugin-isolated` lässt das Plugin in einem eigenen Prozess laufen und stoppt unter Linux diesen Prozess während des Tests von außen, um zu prüfen, dass das Plugin zurückkommt |
| `--live-selftest` | Eine Testquelle durch den Live-Weg spielen |
| `--stream-selftest SPEC` | Einen Netzwerk-Stream durch die echte Engine empfangen und das erste Bild, ein Aufhören und Zurückkehren des Senders und die Freigabe danach prüfen. SPEC ist eine Adresse, auf Wunsch hinter `low@`, `balanced@` oder `smooth@`; `reject@ADRESSE` erwartet, dass der Stream abgelehnt wird. Er braucht einen Sender, siehe docs/STREAMS.md |
| `--stream-out-selftest SPEC` | Die Ausgabe als Netzwerk-Stream senden und das Bild bei einem Empfänger prüfen, zum Beispiel `"balanced@srt://127.0.0.1:9000\|seconds=6"`. Er braucht einen Empfänger, siehe docs/STREAM_OUTPUT.md |
| `--shader-selftest [BILDER]` | Die Testshader für Shader 2.0 und ISF durch die echte Engine zeichnen. Mit BILDER misst er außerdem einige Shader |
| `--gpu-particle-selftest [BILDER]` | Die GPU-Partikel gegen eine Prozessor-Referenz prüfen. Mit BILDER kommt ein Benchmark mit 16.384 bis 1.048.576 Partikeln in 1080p und 4K dazu |
| `--gpu-diag-selftest [BILDER]` | Speicherbudget, Druckstufen und Upload-Zähler mit acht großen Bildern prüfen, die er importiert und wieder entfernt. Mit BILDER vergleicht er die Bildzeit mit Budget aus und an |
| `--mix-selftest [BILDER]` | Den Mixer prüfen: Bus A und B, Fader-Kurven, halbtransparente Layer, Addieren und Subtrahieren und die Layer-Übergänge |
| `--transform-selftest [BILDER]` | Clip- und Layer-Transformationen (Position, Skalierung, Drehung, Ankerpunkt) mit Pixelprüfungen prüfen |
| `--transport-selftest` | Den Clip-Transport mit einer freien Beat-Clock prüfen: nächster Clip, Abspielposition, Planer und Start-Quantisierung |
| `--perf-selftest` | Prüfen, dass Rückkopplungsspuren bei verschiedenen Bildraten gleich ausblenden. Eine Prüfung, die auf deinem Renderer nicht laufen kann, wird als nicht ausgeführt gemeldet |
| `--output-selftest` | Ein Testbild durch das echte Ausgabefenster zeichnen (Ausschnitte, Masken, Farbe, Schwarzwert, Verzerrung, NDI je Ausgang gegen eine falsche Bibliothek, wenn `NYREXVJ_NDI_LIB` darauf zeigt) und die Pixel prüfen |
| `--color-selftest [ORDNER]` | Die Farbwege prüfen: Fenstertiefe, die Farbstufe mit einer LUT, HDR-Tone-Mapping gegen ein Rechenmodell und die HDR-Testclips aus ORDNER (Standard `tests/data`). Die Videoprüfungen entfallen ohne FFmpeg, außer `NYREXVJ_REQUIRE_VIDEO` ist gesetzt |
| `--flow-selftest [ORDNER]` | Den optischen Fluss durch den echten Player mit den vier `test_flow_*.mp4`-Clips aus ORDNER (Standard `tests/data`) prüfen. Er braucht FFmpeg |
| `--person-selftest` | Die Personenerkennung mit am Computer erzeugten Kamerabildern prüfen. Er braucht keine Kamera und keine Dateien |
| `--video-selftest ORDNER` | Jedes Video aus ORDNER über den Grafikkartenweg und über den Prozessorweg abspielen und die Bilder vergleichen. Mit `--video-mode`, `--no-hap-direct`, `--no-gpu-convert` und `--no-prewarm` änderst du den Weg |
| `--scene-selftest ORDNER` | Die Testmodelle aus ORDNER und die eingebauten Szenen durch den echten Renderer zeichnen und die Pixel prüfen |
| `--generator-selftest`, `--shader-editor-selftest [BILDER]`, `--routing-selftest [BILDER]` | Text- und Partikel-Clips, den Shader-Editor oder das Video-Routing prüfen und beenden, mit einer Bilderzahl dahinter für einen Benchmark und `--bench-out DATEI.json` für das Ergebnis |
| `--shader-editor-uitest` | Den Shader-Editor mit echten Tasten- und Mausereignissen bedienen und mit Code 0 oder 1 beenden |
| `--interface-uitest` | Die Oberfläche mit echten Tasten- und Mausereignissen bedienen (Arbeitsbereiche, Kürzel, Größen, hoher Kontrast, Tastaturbedienung, Fenstergrößen bis 3440x1440) und mit Code 0 oder 1 beenden. Nutze `NYREXVJ_DATA_DIR`. Er scheitert, wenn zwei Elemente eines Fensters dieselbe ID teilen |
| `--id-audit` | Zählt Oberflächenelemente, deren ID im selben Fenster und Frame zweimal vorkommt, schreibt das Ergebnis beim Beenden ins Log und beendet mit Code 1, wenn es eines gibt. Braucht einen Build mit den Hooks der Oberflächenbibliothek, was der Standard ist |
| `--netsync-selftest` | Den Netzwerk-Sync in beiden Rollen mit einem verlustbehafteten Relais prüfen. Er ersetzt die Schlüsseldatei für den Lauf und legt sie zurück, nutze also `NYREXVJ_DATA_DIR` |
| `--netsync-report DATEI`, `--failover-report DATEI`, `--failover-takeover-at N` | Test-Helfer: einen JSON-Bericht über den Netzwerk-Sync oder über Hot-Standby schreiben (den zweiten etwa zweimal pro Sekunde und beim Beenden) oder N Sekunden nach dem Start eine Übernahme von Hand anfordern und 0,7 Sekunden später bestätigen |
| `--failover-selftest` | Hot-Standby mit einem simulierten Primär-PC prüfen. Er nutzt einen temporären Datenordner |
| `--pixelmap-selftest` | Das Pixel-Mapping prüfen, auch in einem Live-Lauf gegen einen UDP-Empfänger (Art-Net-Kopf, Universen, Farben, Farbreihenfolge, Schwarz). Er nutzt einen temporären Datenordner |
| `--stagesim-selftest` | Den Bühnen-Simulator prüfen, auch sich addierende Projektoren, Kantenüberblendung, eine LED-Wand aus dem Pixel-Mapping sowie Zeit und Videospeicher bei drei Größen. Er nutzt einen temporären Datenordner |
| `--stagetool-selftest` | Das VRChat-Bühnenwerkzeug mit falschen Art-Net-Knoten und einem simulierten VRChat über den Loopback prüfen. Er nutzt einen temporären Datenordner |
| `--djshow-selftest` | Die DJ-Show mit einer simulierten MIDI-Clock prüfen. Er hält seine Show-Datei in einem temporären Ordner und lässt deine eigenen Sets in Ruhe |
| `--offline-selftest` | Den Offline-Render prüfen (identische Bilder bei gleicher Show, ein abgebrochener Job, ein Schreibfehler, 1080p und 4K, Speicher über mehrere Jobs). Er schreibt in einen temporären Ordner und lässt deine eigene Warteschlange in Ruhe |
| `--collab-selftest` | Die Live-Zusammenarbeit mit einem echten TCP-Port prüfen (Gastgeber, Bearbeiter, Betrachter, eine falsche Einladung, ein Ausfall, gemessene Rundenzeiten). Er nutzt eine temporäre Einladungsdatei und lässt deine eigenen Einstellungen in Ruhe |
| `--modal-selftest` | Prüfen, dass Engine und Oberfläche weiterlaufen, wenn das System dem Programm die Schleife wegnimmt, wie Windows es tut, solange du das Fenster ziehst oder ein Menü offen hältst. Er läuft sechs Sekunden, außer `--run-seconds` sagt etwas anderes |

## Tests und Messungen {#cli-tests}

Diese Optionen machen einen Lauf kurz und wiederholbar. Die Selbsttests und Benchmarks bauen auf ihnen auf, und du kannst sie für eigene Prüfungen nutzen, zum Beispiel für einen Screenshot eines Looks. Die Tests und ihre Zahlen sind in docs/TESTING.md und docs/PERFORMANCE.md beschrieben.

| Option | Wirkung |
| --- | --- |
| `--frames N` | N Bilder mit einem festen Schritt von 1/60 Sekunde laufen lassen, dann beenden. Es überspringt außerdem die Update-Prüfung und das Willkommensfenster, außer du gibst `--welcome` an |
| `--screenshot DATEI.png` | Mit `--frames` das Fenster als PNG-Datei speichern |
| `--dump-output DATEI.png` | Mit `--frames` die Engine-Ausgabe als PNG-Datei speichern |
| `--dump-outputs PRÄFIX` | Mit `--frames` und `--output` jedes offene Ausgabefenster als `PRÄFIX1.png`, `PRÄFIX2.png` und so weiter speichern |
| `--dump-at BILD:DATEI.png` | Die Engine-Ausgabe bei diesem Bild als PNG-Datei speichern |
| `--switch-deck BILD:DECK` | Bei diesem Bild auf Deck DECK (1 bis 16) wechseln |
| `--midi-inject BILD:STATUS:D1:D2` | Bei diesem Bild eine MIDI-Nachricht, angegeben als vier Zahlen, an die Zuordnungen geben |
| `--run-seconds N` | Das Programm nach N Sekunden Echtzeit schließen |
| `--frame-report SEKUNDEN` | Nach SEKUNDEN die Bildzeit-Statistik des Bildraten-Begrenzers ins Log schreiben (Bilder, Durchschnitt, Median, 95. und 99. Perzentil, längstes Bild, Leerlaufzeit des Begrenzers) und beenden |
| `--bench-out DATEI.json` | Das Ergebnis eines Selbsttests oder Benchmarks als JSON in diese Datei schreiben |

Ein Screenshot eines Looks, ohne deine eigenen Einstellungen anzufassen:

```
NYREXVJ_DATA_DIR=/tmp/shots NyrexVJ --fresh --preset "Starfield" --frames 120 --screenshot look.png
```

Exit-Codes:

- 0: Alles ging gut.
- 1: Eine Prüfung scheiterte, eine Datei ließ sich nicht schreiben oder `--check-shaders` fand einen Shader, der sich nicht kompilieren lässt.
- 2: Ein Optionswert wurde abgelehnt (`--library-kind`), `--bench-budget` wurde überschritten, `--soak-watch strict` schlug Alarm oder `--resoport-inspect` las eine Datei, die sich nicht auflisten ließ.

## Benchmarks {#cli-bench}

Ein Benchmark misst, gibt seine Zahlen aus und beendet sich. Er bewertet sie nicht. Auf einem Rechner ohne Grafikkarte stammen diese Zahlen von einem Software-Renderer auf dem Prozessor. Sie zeigen, wie sich das Programm zwischen Builds ändert, und sagen wenig über eine echte Karte.

| Option | Wirkung |
| --- | --- |
| `--bench-scene LAYER:BILDER[:CLIP]` | Bildzeiten und Speicher messen, mit LAYER (1 bis 4) Layern, die CLIP spielen |
| `--bench-comp BILDER` | Die geladene Show (Prozessorzeit fürs Absetzen, Grafikzeit und gesamte Bildzeit) über BILDER Bilder messen |
| `--bench-budget MS` | Mit `--bench-comp` mit Code 2 beenden, wenn die durchschnittliche Bildzeit über MS liegt |
| `--bench-all` | Mit `--bench-comp` jeden Werks-Look nacheinander messen |
| `--profile` | Mit `--bench-comp` jeden Render-Durchgang einzeln messen und die Tabelle zum JSON-Ergebnis hinzufügen |
| `--bench-shaders BILDER` | Die Grafikzeit jedes Clips allein und jedes Effekts allein über BILDER Bilder messen und die teuersten ausgeben |
| `--bench-nodes BILDER` | Vier Node-Graphen mit von Hand geschriebenen Effekten vergleichen (Kompilierzeit, Effektzeit, Pixel, Makroprüfung) über BILDER Bilder. Bei einem Fehler endet er mit Code 1 |
| `--bench-memory` | Die Größe der Render-Ziele im Leerlauf, während und nach einem Deckübergang und für jede Render-Qualität melden |
| `--bench-video SEKUNDEN:CLIP1,CLIP2` | Prozessorzeit, Decodierzeit, Upload-Zeit und Videospeicher der aufgelisteten Video-Clips messen, die SEKUNDEN lang spielen |
| `--bench-switch SEKUNDEN:CLIP1,CLIP2,...` | Zwischen den aufgelisteten Video-Clips (mindestens zwei) in Layer 1 wechseln und leere Bilder und die Zeit bis zum ersten Bild zählen |
| `--bench-live SEKUNDEN:camera:QUELLE` | Eine Kamera messen (ein Gerät wie `/dev/video0` oder `lavfi:testsrc2=size=1280x720:rate=30` für eine Testquelle): Quellrate, Upload-Zeit, Latenz, Prozessorzeit und Videospeicher. `SEKUNDEN:ndi:NAME` misst eine NDI-Quelle, `SEKUNDEN:stream:[PROFIL@]ADRESSE` einen Netzwerk-Stream (`rtsp://`, `srt://` oder `udp://`; PROFIL ist `low`, `balanced` oder `smooth`) |
| `--bench-convert DURCHLÄUFE:DATEI1,DATEI2` | Die aufgelisteten DXV-Videos DURCHLÄUFE-mal ohne Fenster in HAP umwandeln und Zeit, Decodier- und Encodierzeit, Bilder pro Sekunde und Größe ausgeben. `--convert-format auto\|hap\|hap_alpha\|hap_q` wählt das Format, `--convert-keep ORDNER` behält die letzte Kopie |
| `--bench-record [LISTE[:BILDER]]` | Die Ausgabe in jedem Format aus LISTE (`all` oder Namen wie `h264,prores,hap`) über BILDER Bilder aufnehmen und die Aufnahmezeit auf dem Render-Thread, die Encoderzeit, verworfene Bilder und die Bitrate ausgeben |
| `--bench-api [BILDER]` | Die Bildzeit mit ausgeschalteter und ruhender Web-Oberfläche, mit abfragenden Clients und unter einer Flut von Anfragen messen. 240 Bilder, wenn du keine angibst |

Die Video-Benchmarks und `--video-selftest` lesen vier weitere Optionen für den Lauf: `--video-mode auto\|hardware\|software` wählt den Video-Decoder, `--no-hap-direct` schaltet den komprimierten HAP-Upload aus, `--no-gpu-convert` schaltet die Farbumwandlung auf der Grafikkarte aus und `--no-prewarm` hört auf, den nächsten Clip jedes Layers vorzubereiten. Es sind dieselben Schalter wie auf der Seite Leistung, und sie gelten nur für den Lauf.

## Lange Läufe {#cli-soak}

Ein Soak-Lauf spielt das Programm wie eine Show für eine vorgegebene Zeit und misst, was dabei geschieht. Er ist dafür gemacht, langsame Speicherlecks, eine schleichend steigende Bildzeit und ein Bild zu finden, das schwarz wird oder einfriert, und er ist für einen Rechner zum Testen gedacht, nie für eine Show.

| Option | Wirkung |
| --- | --- |
| `--soak SEKUNDEN[,FPS[,SZENARIO[,GRÖSSE]]]` | In Echtzeit 5 bis 86.400 Sekunden mit FPS Bildern pro Sekunde laufen lassen (30, 60, 90, 120 oder 144, 60 ohne Angabe). Er wechselt alle 20 Sekunden den Look, alle 7 Sekunden zwischen zwei Decks und alle 11 Sekunden die Render-Qualität. Er misst Bildzeit, Prozessorlast, Speicher, die Grafikschätzung, Threads und Handles und meldet ein Wachstum, wenn der Lauf mindestens 60 Sekunden dauert |
| `--soak-media ORDNER` | Mit `--soak`: statt Looks zu wechseln die Bilder, Videos und 3D-Modelle aus ORDNER in den Datenordner kopieren, sie nach einem Zeitplan starten und leeren und zählen, wenn ein Clip scheitert, der spielen sollte. Er läuft nur, wenn `NYREXVJ_DATA_DIR` auf einen Probeordner zeigt |
| `--soak-watch off\|strict\|SCHLÜSSEL=WERT,...` | Mit `--soak`: Die Bildüberwachung ist standardmäßig an. `off` schaltet sie aus, `strict` beendet den Lauf bei einem Alarm mit Code 2, und eine Liste von Schlüsseln setzt die Schwellen: `black-luma`, `black-peak`, `black-seconds`, `freeze-diff`, `freeze-seconds`, `freeze-clock`, `stall-seconds`, `grace-seconds` und `interval` |
| `--soak-fault ART@START[:SEKUNDEN],...` | Mit `--soak`: einen Fehler einspielen, um die Bildüberwachung zu testen. Arten: `stall` (die Render-Schleife schläft), `black` (die Ausgabetextur wird gelöscht), `freeze` (das Bild wird nicht mehr gezeichnet), `blackout`, `fade` (Master-Pegel runter und rauf) und `still` (die Engine ist angehalten). Die letzten drei sind keine Fehler und dürfen keinen Alarm auslösen |

Mit einem SZENARIO misst der Soak vier Layer, statt Looks zu wechseln. Die Szenarien sind `baseline` (vier Layer, kein Effekt), `layer-transition` (alle vier Layer wechseln alle 2 Sekunden den Clip mit einer Überblendung von 1 Sekunde), `effects`, `effect-blend`, `feedback` und `feedback-time`. Die GRÖSSE ist `540`, `720`, `1080`, `1440`, `2160` oder `4k` oder eine Breite und Höhe. Der Bericht nennt dann die Arbeitszeit und die Grafikzeit eines Bildes als P50, P95 und P99.

Das Ergebnis geht an `--bench-out`. Der Soak selbst scheitert nicht, weil Bilder langsam waren, denn das hängt vom Rechner ab. Ob ein Lauf besteht, beurteilt scripts/release_gate.py. Die Bildüberwachung und ihre Zahlen sind unter [Überwachung von Ausgabe und Speicher](#performance/perf-watch) und in docs/LIVE_RELIABILITY.md erklärt.

> Warnung: `--soak-fault` und `--crash-test` machen absichtlich etwas kaputt. Nutze sie nur auf einem Rechner, auf dem keine Show läuft.

# Sprachen {#languages}

Dieses Kapitel listet die Sprachen auf, die NyrexVJ spricht, zeigt, wie du zwischen ihnen wechselst, sagt, was immer englisch bleibt, und erklärt, wie du eine eigene Sprache hinzufügst.

## Eingebaute Sprachen {#lang-built-in}

NyrexVJ hat 45 vollständig übersetzte Oberflächensprachen: die sechzehn, mit denen es angefangen hat, und 29 weitere, siehe [Weitere Sprachen](#languages/lang-more). Englisch ist die Standardsprache.

| Code | Sprache | Wie die Texte entstanden sind |
| --- | --- | --- |
| `en` | English | Die Texte im Programm selbst |
| `de` | Deutsch | Die Referenztabelle, der die anderen Sprachen Schlüssel für Schlüssel folgen |
| `es` | Español | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft |
| `fr` | Français | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft |
| `it` | Italiano | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft |
| `pt` | Português | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft |
| `nl` | Nederlands | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft |
| `ja` | Japanese | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft, braucht eine Systemschrift |
| `pl` | Polski | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft, braucht eine Systemschrift mit den Buchstaben |
| `ru` | Russian | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft, braucht eine Systemschrift mit den Buchstaben |
| `tr` | Türkçe | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft, braucht eine Systemschrift mit den Buchstaben |
| `sv` | Svenska | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft |
| `cs` | Czech | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft, braucht eine Systemschrift mit den Buchstaben |
| `da` | Dansk | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft |
| `ko` | Korean | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft, braucht eine Systemschrift |
| `zh` | Chinese (simplified) | Mit maschineller Hilfe, nicht von Muttersprachlern geprüft, braucht eine Systemschrift |

Alle Sprachen außer Englisch und Deutsch wurden mit maschineller Hilfe übersetzt und noch nicht von Muttersprachlern geprüft. Falsche oder holprige Formulierungen sind ein Fehler. Korrekturen sind auf [NyrexVJ auf GitHub](https://github.com/MarlonXDev/NyrexVJ) willkommen, als Pull Request oder als Issue mit dem Text und der besseren Übersetzung.

## Weitere Sprachen {#lang-more}

Neben den sechzehn eingebauten Sprachen hat NyrexVJ 29 weitere. Seit 0.124.0 sind sie so vollständig übersetzt wie die anderen, jeder Text des Programms, und die Webseite gibt es in den ersten 23 davon. Aserbaidschanisch, Kasachisch, Albanisch, Armenisch, Georgisch und Belarussisch kamen in 0.126.0 dazu; ihre Webseiten gibt es noch nicht. Sprachen, die von rechts nach links oder mit verbundenen Buchstaben geschrieben werden (Arabisch, Hebräisch, Hindi, Thai), gibt es nicht, weil die Oberfläche sie nicht richtig zeichnen kann.

| Code | Sprache | Schrift |
| --- | --- | --- |
| `uk`, `bg`, `sr` | Українська, Български, Српски | Braucht eine Systemschrift mit Kyrillisch |
| `el` | Ελληνικά | Braucht eine Systemschrift mit Griechisch |
| `hu`, `ro`, `sk`, `sl`, `hr` | Magyar, Română, Slovenčina, Slovenščina, Hrvatski | Braucht eine Systemschrift mit den Buchstaben |
| `lt`, `lv`, `et` | Lietuvių, Latviešu, Eesti | Braucht eine Systemschrift mit den Buchstaben |
| `vi` | Tiếng Việt | Braucht eine Systemschrift mit den Buchstaben |
| `az`, `kk`, `be` | Azərbaycan, Қазақ, Беларуская | Braucht eine Systemschrift mit den Buchstaben oder Kyrillisch |
| `hy`, `ka` | Հայերեն, ქართული | Braucht eine Systemschrift mit Armenisch oder Georgisch |
| `sq` | Shqip | Eingebaute Schrift |
| `zh-tw` | 繁體中文 (Chinesisch, traditionell) | Braucht eine Systemschrift, wie Chinesisch |
| `fi`, `nb`, `is` | Suomi, Norsk bokmål, Íslenska | Eingebaute Schrift |
| `ca`, `af` | Català, Afrikaans | Eingebaute Schrift |
| `id`, `ms`, `fil`, `sw` | Bahasa Indonesia, Bahasa Melayu, Filipino, Kiswahili | Eingebaute Schrift |

Alle wurden mit KI übersetzt und nicht von Muttersprachlern geprüft. Wählst du eine andere Sprache als Englisch oder Deutsch, sagen das die Einstellungen unter Allgemein und das Willkommensfenster in dieser Sprache. Korrekturen sind auf GitHub willkommen, wie bei den anderen Sprachen.

**Die Liste durchsuchen.** Jede Sprachliste, in den Einstellungen, im Menü Hilfe und im Willkommensfenster, hat oben ein Suchfeld. Tipp einen Teil des Namens in seinen eigenen Buchstaben, den englischen Namen oder den Code ein, zum Beispiel `German`, `ja`, `Suomi` oder `中文`, und nur die passenden Sprachen bleiben stehen. `Eingabe` nimmt die erste.

Arabisch, Hebräisch, Persisch, Hindi und Thai werden nicht angeboten. Das Oberflächen-Werkzeug von NyrexVJ kann Text weder von rechts nach links zeichnen noch Buchstaben so verbinden, wie diese Schriften es brauchen, und eine halb funktionierende Übersetzung wäre schwer zu lesen.

## Die Sprache wählen {#lang-choose}

Du kannst die Sprache an drei Stellen ändern. Die Änderung gilt sofort und wird für den nächsten Start gespeichert.

1. Einstellungen, Allgemein, das Feld unter Sprache.
2. Hilfe, Sprache.
3. Das Feld oben rechts im Willkommensfenster.

Um nur für einen Lauf in einer Sprache zu starten, hänge `--lang` und einen Code an, zum Beispiel `--lang de`. Siehe [Startoptionen](#cli/cli-common).

Das Handbuch folgt der Oberfläche. Bei deutscher Oberfläche siehst du das deutsche Handbuch, bei jeder anderen Sprache das englische, und das Handbuch-Fenster setzt eine Zeile unter das Inhaltsverzeichnis, die das sagt. Die Webseite der Web-Oberfläche wählt ihre Sprache von selbst nach der Sprache deines Browsers, aus denselben sechzehn Sprachen, siehe [Die Web-Oberfläche](#control/web).

## Was immer englisch bleibt {#lang-english}

Jede Schaltfläche, jede Beschriftung, jeder Tooltip und jede Meldung der Oberfläche ist übersetzt, auch die Meldungen des Updaters, des Audio- und MIDI-Codes und des Preset-Ladens. Diese Dinge bleiben absichtlich englisch oder weil sie von woanders kommen:

- Clip- und Effektnamen, damit sie zu dem passen, was andere VJ-Programme so nennen.
- Die Namen von Audiogeräten, MIDI-Ports und Kameras. Sie kommen von deinem System.
- Das Changelog im Willkommensfenster bei jeder Sprache außer Deutsch, und die Hinweise eines Updates unter Einstellungen, Updates bei jeder Sprache, auch bei Deutsch.
- Die Log-Datei und die Meldungen darin.
- OSC-Adressen und Regler-Namen wie `layer/1/opacity`.
- Die Warnung unter Einstellungen, Allgemein, dass für die Sprache keine Systemschrift gefunden wurde.
- Dieses Handbuch, das es nur auf Englisch und Deutsch gibt.

## Japanisch, Koreanisch, Chinesisch und die zusätzlichen Buchstaben {#japanese}

Die eingebaute Schrift hat nur die Buchstaben bis U+00FF. Russisch, Polnisch, Tschechisch und Türkisch brauchen mehr Buchstaben, und Japanisch, Koreanisch und Chinesisch brauchen ihre eigenen Zeichen. Alle benutzen eine Schrift, die schon auf dem Computer ist. Es wird nichts mitgeliefert und nichts heruntergeladen.

**Russisch, Polnisch, Tschechisch und Türkisch.** NyrexVJ benutzt die Systemschrift der Oberfläche (unter Windows Segoe UI, Tahoma oder Arial, unter macOS Arial oder Helvetica, unter Linux DejaVu Sans, Liberation Sans oder Noto Sans). Bei einer dieser Sprachen benutzt es diese Schrift auch bei eingeschaltetem Hochkontrast, der sonst die eingebaute Schrift nimmt. Wird keine dieser Schriften gefunden, sagt Einstellungen, Allgemein auf Englisch, dass keine Systemschrift mit den Buchstaben der Sprache gefunden wurde.

**Japanisch, Koreanisch und Chinesisch.** NyrexVJ sucht eine Schrift an einer kurzen Liste fester Orte und fügt sie seiner eigenen nur für die fehlenden Zeichen hinzu, lateinischer Text behält also sein Aussehen.

| Sprache | Windows | macOS | Linux |
| --- | --- | --- | --- |
| Japanisch | Yu Gothic, Meiryo, MS Gothic | Hiragino | Noto Sans CJK (Japanisch), IPAGothic, Takao Gothic |
| Koreanisch | Malgun Gothic, Gulim, Batang | Apple SD Gothic Neo, Apple Gothic | Noto Sans CJK (Koreanisch), NanumGothic, UnDotum |
| Chinesisch | Microsoft YaHei, SimSun, SimHei, DengXian | PingFang, Heiti, Hiragino Sans GB | Noto Sans CJK (Vereinfachtes Chinesisch), WenQuanYi |

Die Schriften werden im Ordner Fonts von Windows und in den üblichen Schriftordnern von Linux gesucht, eine Schrift, die du nur in deinen Home-Ordner installiert hast, wird also nicht gefunden. Ohne Schrift lässt sich der Text der Sprache nicht anzeigen, und Einstellungen, Allgemein sagt auf Englisch, dass keine Systemschrift gefunden wurde.

Die Sprachliste zeigt den Namen in seinen eigenen Buchstaben, sobald die Schrift da ist (Русский, Čeština, 日本語, 한국어, 简体中文), und davor den englischen Namen. Eine Schrift wird geladen, wenn du zum ersten Mal eine Sprache wählst, die sie braucht. Wechselst du in einem Lauf zwischen Japanisch, Koreanisch und Chinesisch, behalten Zeichen, die alle drei teilen, die Form der Sprache, die du in diesem Lauf zuerst gewählt hast. Starte neu, um die Formen der zuletzt gewählten Sprache zu bekommen.

## Deine eigene Sprache {#own-language}

Eine Sprache ist eine `.json`-Datei im Ordner `languages` des Datenordners. Du kannst klein anfangen: Ein Text, den du auslässt, bleibt englisch.

1. Drücke unter Einstellungen, Allgemein auf Übersetzungsvorlage exportieren. Das schreibt `template.json` in den Ordner `languages`. Sprachordner öffnen zeigt ihn.
2. Kopiere `template.json` unter einem neuen Namen, zum Beispiel `suomi.json`, und ändere den Code und den Namen. Übersetze die Texte, die du willst, wie im Beispiel.
3. Drücke Sprachen neu laden. Es sagt dir, wie viele Sprachen es geladen hat und welches das erste Problem war, falls es eins gab.
4. Wähle die neue Sprache in einer der Sprachlisten, oder starte mit `--lang fi`.

```json
{
  "code": "fi",
  "name": "Suomi",
  "translations": {
    "Save": "Tallenna",
    "Layer ": "Taso ",
    "Update available: ": "Päivitys saatavilla: "
  }
}
```

- `code` hat 2 bis 12 Zeichen aus `a-z`, `0-9` und `-` und darf nicht der Code einer eingebauten Sprache sein. `name` hat 1 bis 32 Zeichen.
- Der englische Text links muss genau stimmen. Nur der Text rechts ändert sich.
- Ein Schlüssel, der mit einem Leerzeichen endet, etwa `"Layer "`, ist der erste Teil einer Meldung, die mit einem Namen oder einer Zahl weitergeht. NyrexVJ setzt das Leerzeichen wieder ein, falls du es vergisst. Lass Platzhalter wie `%d` und `%.2f` unverändert.
- Jeder Text ist einfacher Text mit höchstens 1000 Zeichen. Leere Werte und Werte, die kein Text sind, werden ignoriert.
- Die eingebaute Schrift hat nur die Buchstaben bis U+00FF, das reicht für Englisch, Deutsch, Spanisch, Französisch, Italienisch, Portugiesisch, Niederländisch und die nordischen Sprachen. Texte und Namen mit anderen Zeichen, zum Beispiel Kyrillisch, Griechisch oder asiatischen Schriften, werden übersprungen, und Sprachen neu laden sagt, wie viele. Die eingebauten Sprachen mit anderen Buchstaben (Russisch, Polnisch, Tschechisch, Türkisch, Japanisch, Koreanisch und Chinesisch) sind von dieser Grenze nicht betroffen, und die Systemschriften, die sie benutzen, werden für deine eigenen Dateien nicht benutzt.
- Eine Datei darf höchstens 1 MiB groß sein, es ist Platz für 16 Sprachdateien, und eine Datei, die kein gültiges JSON ist oder `code`, `name` oder `translations` nicht hat, wird übersprungen. NyrexVJ liest höchstens 4000 Texte aus einer Datei.
- Die Vorlage selbst wird als Sprache namens My language geladen, bis du ihren Code und Namen änderst oder sie aus dem Ordner nimmst.

> Hinweis: Die Vorlage enthält etwa 5000 Texte, und NyrexVJ liest höchstens 4000 aus einer Datei. Eine vollständige Übersetzung wird deshalb abgeschnitten, und die ausgelassenen Texte bleiben englisch. Übersetze die Texte, die du am häufigsten siehst.

> Tipp: Wie eine Sprache fest in NyrexVJ selbst aufgenommen wird, beschreibt docs/LANGUAGES.md mit den Dateien und Prüfungen für Mitwirkende.
# Glossar {#glossary}

Dieses Glossar erklärt die Fachwörter des Handbuchs in ein oder zwei Sätzen, in alphabetischer Reihenfolge. Jeder Begriff verweist auf den Abschnitt, der ihn erklärt.

## Begriffe {#terms}

| Begriff | Bedeutung |
| --- | --- |
| [Ableton Link](#sync/ableton-link) | Hält Tempo und Beat zwischen Programmen in einem Netzwerk im Gleichtakt. Die offiziellen Downloads enthalten das Link-SDK nicht, es braucht einen eigenen Build oder die Link-Brücke. |
| [Art-Net](#stage/artnet) | Sendet DMX-Kanäle über das Netzwerk an einen Lichtknoten oder ein Pult. Mit einem echten Knoten nicht ausprobiert. |
| [Auto-Wechsel](#decks/auto-cycle) | Geht alle 4 bis 128 Beats von selbst durch die benutzten Decks. |
| [Band](#audio/how-it-hears) | Einer der Audiowerte von 0 bis 1, denen Effekte folgen können: Bass, Mitten, Höhen, Pegel oder Kick. |
| [Beat-Clock](#sync/sync-clock) | Die eine Uhr, die alles liest, was dem Beat folgt. Einstellungen, Sync wählt ihre Quelle. |
| [Blackout](#master/level-blackout) | Macht das fertige Bild auf einen Schlag schwarz und wieder zurück, auch mit der Taste B. |
| [Bus](#layers/crossfader-mixer) | Bus A oder Bus B, die zwei Seiten, die der Crossfader mischt. Ein Layer auf Neutral bleibt unberührt. |
| [Bypass](#layers/bypass-solo) | Überspringt einen Layer mit allen Effekten, als wäre er nicht da. Er behält seinen Clip. |
| [Clip](#library/library-modes) | Alles, was ein Bild zeichnet und in einer Zelle liegt: ein Video, ein Bild, ein Modell, ein Shader, ein Text, Partikel oder eine Live-Quelle. |
| [Community-Paket](#presets/community-packages) | Eine .nyxpack-Datei mit Presets, Shadern, Node-Effekten, Masken, Venue-Setups oder einem Plugin, in einem Schritt installiert. |
| [Crossfader](#layers/crossfader-mixer) | Der Fader im Master-Fenster, der Bus A und Bus B mischt. Er hat vier Kurven. |
| [Cue](#sync/cues) | Eine Aktion, die zu einer Zeit des Timecodes auslöst. |
| [Dashboard](#modulation/dashboard) | Macht aus den acht Makros benannte Regler. Ein Regler bewegt bis zu 16 Steuerungen, jede mit eigenem Bereich und eigener Kurve. |
| [Deck](#decks/sixteen) | Ein vollständiges Raster aus bis zu 16 Layern mal 32 Spalten. Es gibt 16. |
| [DMX](#stage/stage-what) | Ein Lichtsteuersignal aus Kanälen mit Werten von 0 bis 255. |
| [DMX-Streifen](#stage/strip) | 120 mal 13 graue Blöcke am Rand des Ausgabebildes. Jeder Block zeigt einen Kanal, von Schwarz (0) bis Weiß (255). |
| [Durchscheinende Objekte](#models/translucent-objects) | 3D-Objekte, deren Material ein Alpha unter 1 hat oder überblendet ist. Sie werden nach den festen Teilen gezeichnet. |
| [DXV](#video/dxv) | Ein Videoformat von Resolume. Der Prozessor decodiert es mit hohem Aufwand, deshalb kann NyrexVJ HAP-Kopien anlegen. |
| [Effekt](#effects/slots) | Eine Veränderung am Bild eines Layers oder des Masters. Jeder hat bis zu vier Regler, und ein Layer hat vier Effekt-Slots. |
| [Feedback (Rückkopplung)](#effects/feedback-effects) | Ein Effekt, der das Bild von einem Moment zuvor ins nächste mischt. So entstehen Spuren, Echos und Tunnel. |
| [FFmpeg](#video/ffmpeg) | Die Bibliotheken, die Videodateien decodieren. Sie kodieren auch Aufnahmen. |
| [Frame-Lock](#outputs/frame-lock) | Zeichnet alle Ausgabefenster und tauscht sie direkt nacheinander, damit mehrere Bildschirme dasselbe Bild zeigen. Es ist Software, kein Genlock. |
| [Gate](#effects/effect-react) | Ein Modus der Audio-Reaktion: Der Effekt ist nur zu sehen, solange das Band laut ist. |
| [Genlock](#sync/genlock) | Eine Hardware-Sperre, die Bildschirme im Gleichschritt hält. Sie braucht eine professionelle Grafikkarte mit Sync-Board. NyrexVJ macht das nicht und hat es nie ausprobiert. |
| [GPU-Partikel](#generators/gpu-particles) | Partikel-Clips, die die Grafikkarte rechnet, von 1.024 bis 1.048.576 Partikeln. Experimentell, standardmäßig aus. |
| [Gruppe](#layers/crossfader-mixer) | Layer, die als einer wirken. Gruppe 1 und Gruppe 2 haben je einen eigenen Bus, Deckkraft, Mischmodus, Bypass und vier Effekt-Slots. |
| [HAP](#video/formats) | Ein Videoformat, das unverändert an die Grafikkarte geht. Es braucht am wenigsten Prozessorzeit und ist die sicherste Wahl für Shows. |
| [HDR und Tone Mapping](#color/color-hdr) | HDR-Videos wirken auf einem normalen Bildschirm flach. Tone Mapping macht daraus ein normales Bild. |
| [Hot-Standby](#sync/sync-failover) | Ein zweiter PC, der der Show folgt und sein Bild schwarz hält. Er kann übernehmen, wenn der erste PC ausfällt. |
| [ISF](#shaders/isf) | Interactive Shader Format, ein Shader-Dateiformat mit einem Kopf zwischen `/*{` und `}*/`. |
| [Kantenüberblendung](#outputs/blending) | Ein weicher Verlauf an den gemeinsamen Kanten überlappender Projektoren, damit sich beide Verläufe zur ursprünglichen Helligkeit addieren. |
| [Kick](#audio/how-it-hears) | Ein kurzer Puls, der bei einem Schlag im tiefen Bass (unter 200 Hz) auf 1 springt und von selbst abfällt. |
| [Komposition](#presets/own-presets) | Alle 16 Decks mit ihren Layern, Clips, Effekten und Farben. Ein Preset speichert sie, und ResoPort baut eine aus einer Resolume-Datei. |
| [Layer](#layers/stack) | Eine von vier Ebenen des Bildes in einem Deck. Layer 1 wird zuerst gezeichnet, höhere darüber. |
| [LFO](#modulation/lfos) | Niederfrequenz-Oszillator: eine sich wiederholende Bewegung, die Beats zählt und so im Tempo bleibt. |
| [Lineares Licht](#color/color-linear) | Mischt die Layer so, wie sich Licht addiert. Experimentell, standardmäßig aus. |
| [LTC](#sync/timecode) | Linear Timecode: Timecode, der als Audiosignal auf einem eigenen Eingang ankommt. |
| [LUT](#color/color-lut) | Eine Tabelle, die jede Farbe in eine andere umrechnet. NyrexVJ liest 3D-Tabellen im .cube-Format. |
| [Makro](#modulation/macros) | Ein Regler, der viele Werte auf einmal steuern kann. Es gibt acht. |
| [MIDI-Clock](#sync/midi-clock) | Ein Tempo-Signal über MIDI. NyrexVJ folgt Clock, Start, Stopp und Song-Position. |
| [Mischmodus](#layers/opacity-blend) | Wie sich ein Layer mit dem mischt, was darunter liegt. Es gibt 14, etwa Add, Screen und Multiply. |
| [Mixxx](#sync/mixxx) | Ein freies DJ-Programm. Ein kleines Skript darin schickt Tempo und Beat an NyrexVJ. |
| [NDI](#live-sources/ndi-input) | Sendet ein Bild über das Netzwerk. Es braucht die NDI-Runtime, die nicht mitgeliefert wird. Die echte Runtime wurde nie in einem Test geladen. |
| [Netzwerk-Sync](#sync/sync-network) | Zwei oder mehr PCs folgen einem Master: Beat, Tempo, Play und Pause, Timecode und der Clip auf jedem Layer. Standardmäßig aus. |
| [Node](#nodes/nodes-what) | Ein Baustein des Node-Editors. Verbundene Nodes werden zu einem Effekt-Shader. Es gibt 103. |
| [Offline-Render](#recording/record-offline) | Ein Video der Show, das Bild für Bild in eigenem Tempo entsteht, damit dieselbe Show zweimal dieselben Bilder gibt. |
| [Optischer Fluss](#video/video-flow) | Misst, wie sich ein Video zwischen zwei Bildern bewegt, um Zwischenbilder zu zeichnen. Experimentell, standardmäßig aus. |
| [OSC](#control/osc) | Ein Nachrichtenformat zur Fernsteuerung über das Netzwerk. Standardmäßig aus, Port 9010. |
| [Plugin](#plugins/plugin-what) | Eine Bibliothek mit kleiner C-Schnittstelle, die Modulations- und Bildquellen hinzufügt. Sie kann in einem eigenen Prozess laufen. |
| [Preset](#presets/own-presets) | Ein gespeicherter Look. Ein Preset, das du speicherst, enthält alle 16 Decks. |
| [Pro DJ Link](#sync/prodjlink) | Ein Netzwerksignal von DJ-Playern. NyrexVJ hört nur auf die Beats und sendet nichts. |
| [Quantisierung](#clip-grid/quantize) | Hält einen Start zurück, bis zum nächsten Beat, Takt, 2-Takt- oder 4-Takt-Schritt der Beat-Clock. |
| [ResoPort](#presets/resoport) | Liest eine von Resolume gespeicherte Komposition (.avc) und baut eine NyrexVJ-Komposition. Bisher nur aus zwei echten Dateien gelesen. |
| [Shader](#shaders) | Ein kleines Programm auf der Grafikkarte, das ein Bild zeichnet oder verändert. Eigene können Clips, Effekte und Übergänge werden. |
| [Show-Paket](#presets/show-packages) | Eine .nyxshow-Datei mit deiner Show und jeder Datei, die sie benutzt, zum Mitnehmen auf einen anderen Computer. |
| [Slice](#outputs/slices) | Ein Teil eines Ausgangs, der einen Teil des Bildes zeigt. Ein Ausgang hat bis zu acht. |
| [Soak-Lauf (Soak-Test)](#cli/cli-soak) | Ein Lauf, der das Programm eine festgelegte Zeit wie eine Show spielt und misst, um langsame Speicherlecks und Einfrieren zu finden. Für einen Testrechner, nie für eine Show. |
| [Spalte](#clip-grid/cells) | Ein Satz Zellen, eine pro Layer. Ein Klick auf den Spaltenkopf oder die Taste 1 bis 8 spielt alle auf einmal ab. |
| [Spout](#live-sources/spout-input) | Teilt ein Bild zwischen Programmen auf einem Windows-Computer. Noch kein Test hat es auf einem echten Windows-Computer laufen lassen. |
| [SRT und RTSP](#live-sources/network-streams) | Wege, einen Video-Stream über das Netzwerk zu senden: RTSP von IP-Kameras, SRT von Encodern und Computern. NyrexVJ empfängt und sendet beide. |
| [StageLinq](#sync/stagelinq) | Ein Netzwerksignal von Denon-DJ-Geräten. NyrexVJ listet nur die Geräte, die es hört. Mit einem echten Gerät nicht ausprobiert. |
| [Steuerziel](#modulation/control-targets) | Etwas, das von außen bewegt werden kann, etwa `master/level`: ein Regler, ein Schalter oder ein Trigger. MIDI, OSC, Webseite und Zeitleiste nutzen dieselben Namen. |
| [Timecode](#sync/timecode) | Ein Zeitsignal, das sagt, wo in einer Show du bist. Es kommt als LTC oder MTC. |
| [Token](#control/web) | Der Schlüssel, den jede Anfrage an die Web-Oberfläche braucht. Er steht auf der Einstellungsseite. |
| [Übergang](#decks/transitions) | Der Wechsel von einem Deck zum nächsten. Es gibt 15 eingebaute Arten. |
| [Venue-Setup](#outputs/venues) | Die gespeicherten Einstellungen aller Ausgänge eines Raums: Displays, Slices, Verzerrung, Masken, Überblendung und Farbe. |
| [VRSL](#stage/strip) | VR Stage Lighting, ein Weg, DMX in einem Video zu transportieren. Die Kanalreihenfolge wurde nicht an einer echten VRSL-Welt geprüft. |
| [Warp (Verzerrung)](#outputs/warp-masks) | Biegt das Bild eines Ausgangs, damit es auf eine Wand passt: Zieh die vier Ecken oder die Punkte eines Rasters. |
| [Web-Oberfläche](#control/web) | Ein kleiner Webserver mit einer Steuerseite für einen Browser. Standardmäßig aus, Port 9020. |
| [WebSocket-Stream](#control/web-stream) | Eine offene Verbindung, über die Werkzeuge der Show live folgen. Standardmäßig aus, nur lesend, bis du Änderungen erlaubst. |
| [Zero Copy](#video/video-path) | Eine Übergabe eines hardware-decodierten Bildes an OpenGL ohne Kopie. Sie ist nicht gebaut. Die Windows-Option Hardware-Bilder auf der Grafikkarte halten lässt eine Kopie innerhalb der Karte übrig. |
| [Zusammenarbeit](#sync/sync-collab) | Mehrere Leute bearbeiten ein Projekt von ihren eigenen Computern aus. Standardmäßig aus, nicht verschlüsselt. |
