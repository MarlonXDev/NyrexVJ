<!-- NyrexVJ-Handbuch, Deutsch. Quelle für das Handbuch-Fenster im Programm und für die Webseite. Regeln: docs/MANUAL.md -->

<!-- part: Hier anfangen {#start} -->

# Willkommen bei NyrexVJ {#welcome}

NyrexVJ ist ein Programm für Live-Visuals. Du spielst Clips, 3D-Szenen, Videos und eigene Shader, legst Effekte darüber, lässt alles auf die Musik reagieren und schickst das Bild nach VRChat, zu OBS, auf einen Projektor oder einen Bildschirm. Dieses Kapitel zeigt, was du damit machen kannst und wie du dich im Handbuch zurechtfindest. Dazu passen: [Installation und erster Start](#install), [Schnellstart in 10 Minuten](#first-show), [Was willst du tun?](#recipes).

## Wo du anfängst {#where-to-start}

| Du | Lies das |
| --- | --- |
| hast noch nie mit einem VJ-Programm gearbeitet | [Schnellstart in 10 Minuten](#first-show), danach [Dein erster Abend als VJ](#first-evening) |
| kennst Resolume | [Show aus Resolume übernehmen](#resolume-import), danach [Das Fenster im Überblick](#tour) |
| willst in eine VRChat-Welt streamen | [In eine VRChat-Welt streamen](#stream-to-vrchat), danach [VRSL-Licht durch das Bild](#vrsl-light) |
| spielst heute Abend | [Checklisten: vor und während des Events](#event-checklists) und [Spickzettel: Tasten und Handgriffe](#cheat-sheet) |
| suchst eine bestimmte Antwort | [Was willst du tun?](#recipes) oder das Suchfeld oben links |
| kommst nicht weiter | [Fehlersuche und häufige Fragen](#troubleshooting) oder [Wenn es ruckelt](#stutter) |

## Was NyrexVJ ist {#what-is}

Es ist für VRChat-Events und Partys gemacht. Es ist eine einzige Datei ohne Installer und startet in ein paar Sekunden. Wenn du Resolume Arena kennst, findest du dich schnell zurecht: Oben ist das Raster mit deinen Clips, darunter sind die Bilder und Einstellungen, und rechts ist der Browser. Jedes Fenster ist unter [Das Fenster im Überblick](#tour) benannt.

## Was du damit machen kannst {#what-you-can-do}

| Was | Wie viel | Wo |
| --- | --- | --- |
| Clips live spielen | Bis zu 32 Spalten, 16 Ebenen und 16 Decks, 20 Übergänge, 24 Mischmodi | [Das Clip-Raster](#clip-grid), [Decks und Übergänge](#decks) |
| Eingebautes benutzen | 162 Clips, 237 Effekte und 42 fertige Looks | [Die Bibliothek](#library), [Presets und Sitzungen](#presets) |
| Eigene Dateien spielen | Videos, Bilder, GIFs, glTF-Modelle, Shader | [Eigene Clips und 3D-Szenen](#own-content) |
| Der Musik folgen | Bass, Mitten, Höhen, Pegel, Kick und das Tempo bewegen jeden Regler | [Audio und Musik](#audio) |
| Dem DJ folgen | Pro DJ Link, Ableton Link, MIDI-Clock, Timecode, Mixxx, StageLinq | [Show-Sync und Timecode](#sync) |
| Das Bild hinausschicken | OBS, bis zu vier Ausgaben, NDI, Streams, Aufnahme | [Ausgaben, Mapping und OBS](#outputs) |
| Es an jede Fläche anpassen | Slices, Warp, Masken, Kantenüberblendung, LED-Pixel, Dome | [Projektor oder LED-Wand](#projector-led) |
| Licht steuern | DMX über Art-Net und sACN, der VRSL-Streifen, Laser | [Bühne: DMX, VRSL und VRChat](#stage) |
| Alles von außen steuern | MIDI, OSC, Gamepad, Stream Deck, Handy, Twitch-Chat | [Steuerung: MIDI, OSC und die Webseite](#control) |
| Teile von selbst laufen lassen | Autopilot, Zeitleiste, Regeln, DJ-Show-Automation | [Die Show-Zeitleiste](#timeline) |
| Eigenes bauen | 3D-Szenen, Knoten-Effekte, Shader, Text, Partikel, Plugins | [Der Clip Creator](#creator), [Der Knoten-Effekt-Editor](#nodes) |
| Sicher spielen | Reserve-PC, Rettung nach einem Absturz, Check vor der Show | [Ein Reserve-PC für den Abend](#backup-pc), [Checklisten: vor und während des Events](#event-checklists) |

Die Oberfläche gibt es in 45 Sprachen, siehe [Sprachen](#languages).

## So benutzt du dieses Handbuch {#how-to-use}

- **Öffnen** mit `F1` oder über Hilfe, Handbuch. Derselbe Text steht auf der Webseite.
- **Suchen** mit `Strg+F`. Die Suche findet Kapitel und Abschnitte, in denen jedes Wort vorkommt, das du eintippst.
- **Springen** mit einem Klick auf ein blaues Wort. Zurück über dem Text bringt dich wieder dorthin, wo du warst.
- **Die Teile** in der Liste links gehen von den ersten Schritten zu den Einzelheiten. Nachschlagen am Ende ist genau dafür da.

![Das Handbuch-Fenster mit dem Inhalt links und einem Kapitel rechts](manual-window.webp)

## Schreibweisen in diesem Handbuch {#conventions}

- **Menü, Eintrag** ist ein Weg durch die Menüs. Einstellungen, Audio ist die Seite Audio im Einstellungsfenster.
- **Knöpfe und Regler** heißen so wie auf dem Bildschirm.
- `Strg+Umschalt+R` in dieser Schrift ist eine Taste oder etwas, das du eintippst.
- Clip- und Effektnamen sind in jeder Sprache englisch.

> Tipp: Ein Tipp macht die Arbeit leichter.

> Hinweis: Ein Hinweis ergänzt ein Detail oder eine Grenze.

> Warnung: Eine Warnung nennt etwas, das dich eine Show kosten kann.

## Was ausprobiert wurde {#what-tried}

NyrexVJ ist jung. Sein Autor spielt damit VRChat-Events auf einem Windows-PC mit einer NVIDIA-Grafikkarte. Die meisten automatischen Tests laufen unter Linux ohne Grafikkarte.

Vieles wurde nur mit Programmen getestet, die das echte Gerät nachahmen: Projektoren und LED-Wände, Lampen, Laser, DJ-Geräte, viele Controller, NDI- und SDI-Karten, Grafikkarten von AMD und Intel und Macs. Die Kapitel sagen es, wo es eine Rolle spielt, und in docs/KNOWN_ISSUES.md stehen die offenen Grenzen.

> Hinweis: "Nicht ausprobiert" in einem Kapitel heißt, dass noch niemand diesen Teil mit dem echten Gerät ausprobiert hat. Probier ihn zu Hause, bevor du dich bei einer Show darauf verlässt, und sag uns, ob es klappt.

# Installation und erster Start {#install}

Dieses Kapitel bringt NyrexVJ auf deinen Rechner: Download, erster Start, FFmpeg für Videos und Updates. Unter Windows brauchst du dafür etwa fünf Minuten. Dazu passen: [Schnellstart in 10 Minuten](#first-show), [Dateien und der Datenordner](#files), [Fehlersuche und häufige Fragen](#troubleshooting).

## Windows {#windows}

Du brauchst Windows 10 oder neuer (64 Bit) und eine Grafikkarte mit aktuellem Treiber (OpenGL 3.3).

1. Öffne die [Releases-Seite](https://github.com/MarlonXDev/NyrexVJ/releases) auf GitHub und lad `NyrexVJ.exe` herunter.
2. Leg die Datei in einen eigenen Ordner, zum Beispiel `C:\NyrexVJ`. Einen Installer gibt es nicht.
3. Starte sie mit einem Doppelklick.
4. Vielleicht warnt Windows SmartScreen, weil das Programm nicht signiert ist. Klick auf Weitere Informationen und dann auf Trotzdem ausführen.
5. Richte [FFmpeg](#install/install-ffmpeg) ein, wenn du Videos abspielen, Kameras nutzen oder aufnehmen willst. Das ist ein Klick.

Texte zu klein oder zu groß? NyrexVJ übernimmt die Skalierung, die Windows für den Bildschirm einstellt. Unter Einstellungen, Aussehen, Skalierung gibt es dazu den Regler Oberflächengröße, und `Strg+=`, `Strg+-` und `Strg+0` tun dasselbe.

> Hinweis: Im Release liegt auch `NyrexVJ-windows-x64.zip` mit dem Programm, den Changelogs und den Readmes. Du brauchst nur eins von beiden.

## Linux {#linux}

Du brauchst glibc 2.35 oder neuer (Ubuntu 22.04, Debian 12, ein aktuelles Fedora oder Arch), eine X11- oder XWayland-Sitzung und einen Treiber mit OpenGL 3.3.

1. Lad `NyrexVJ-linux-x64` von der [Releases-Seite](https://github.com/MarlonXDev/NyrexVJ/releases) herunter, oder `NyrexVJ-linux-x64.tar.gz` mit den Lizenzen und Changelogs.
2. Mach die Datei ausführbar: `chmod +x NyrexVJ-linux-x64`.
3. Starte sie: `./NyrexVJ-linux-x64`.

Mehr braucht das Programm nicht. Diese Bibliotheken werden erst geladen, wenn du die Funktion benutzt, und fehlt eine, nennt NyrexVJ sie.

| Funktion | Was sie braucht |
| --- | --- |
| Ton vom Rechner, Mikrofon, LTC-Timecode | PulseAudio, oder PipeWire mit seinem PulseAudio-Server (`libpulse-simple.so.0`, `libpulse.so.0`) |
| MIDI-Eingang, MIDI-Clock und MTC | ALSA (`libasound.so.2`) |
| Videos, Kameras und Netzwerk-Streams | FFmpeg, siehe [FFmpeg für Video einrichten](#install/install-ffmpeg) |
| Updates und der FFmpeg-Download | `libcurl.so.4` |
| Ordner und Webseiten öffnen | `xdg-open` |
| NDI | Die NDI-Runtime (`libndi.so.6`, `libndi.so.5` oder `libndi.so`), die nicht zu NyrexVJ gehört |

> Hinweis: Spout gibt es nur unter Windows. Unter Linux bringst du das Bild mit einer Fensteraufnahme des Ausgabefensters oder per NDI nach OBS. Die Lichter an einem MIDI-Controller funktionieren unter Linux in dieser Version nicht.

## macOS {#macos}

Du brauchst macOS 11 (Big Sur) oder neuer. Eine App läuft auf Apple Silicon und auf Intel. FFmpeg steckt schon drin.

1. Lad `NyrexVJ-macos.zip` herunter, öffne sie und zieh NyrexVJ in den Ordner Programme.
2. Starte die App. macOS sagt, dass es sie nicht prüfen kann, weil sie nicht von Apple signiert ist.
3. Öffne Systemeinstellungen, Datenschutz & Sicherheit, scroll zur Meldung über NyrexVJ und wähl Trotzdem öffnen. Das machst du einmal. Auf älteren Versionen geht es auch mit Rechtsklick auf die App und Öffnen.

Wo dieses Handbuch `Strg` sagt, drückst du `Cmd`. Der Datenordner ist `~/Library/Application Support/NyrexVJ`.

| Funktion | Unter macOS |
| --- | --- |
| Mikrofon oder Interface | Jeder Core-Audio-Eingang. macOS fragt einmal um Erlaubnis |
| Ton anderer Programme | Braucht ein Loopback-Gerät wie BlackHole. Schick den Ton dorthin und wähl es als Eingang |
| Clip-Ton und Cue-Ausgang | Jeder Core-Audio-Ausgang |
| MIDI-Eingang, -Ausgang, Clock und MTC | Jeder Port, den macOS zeigt |
| Bild zu und von anderen Programmen | Syphon statt Spout. Der Schalter Per Spout an OBS senden sendet per Syphon, und OBS empfängt es mit der Quelle Syphon Client |
| Videos in Hardware dekodieren | VideoToolbox |
| Grafik | OpenGL 3.3 vom Grafikchip. Gibt es keinen, zeichnet NyrexVJ mit dem Prozessor, und das ist viel langsamer |
| NDI | Die NDI-Runtime oder das NDI SDK for Apple, die nicht zu NyrexVJ gehören |
| Verschlüsselte Zusammenarbeit | OpenSSL 3 aus Homebrew (`brew install openssl@3`) |

> Hinweis: Die macOS-App startet auf den Build-Maschinen von GitHub und besteht dort ihre Tests. Diese Maschinen haben keine echte Grafikkarte, kein Audiogerät und kein MIDI-Gerät. Probier sie zu Hause aus, bevor du dich auf sie verlässt.

## Der erste Start {#first-start}

NyrexVJ lädt einen Look namens Neon Club, damit sich gleich etwas bewegt, und öffnet das Fenster Willkommen bei NyrexVJ.

1. Wähl oben rechts deine Sprache. Hilfe, Sprache ändert sie später.
2. Lies den kurzen Schnellstart.
3. Schließ das Fenster mit Los geht's.
4. Mach weiter mit [Schnellstart in 10 Minuten](#first-show).

Nach jedem Update erscheint das Fenster wieder, dann als Was ist neu in NyrexVJ. Änderungen der neuen Version sind mit NEU markiert, und Hilfe, Was ist neu öffnet die Liste jederzeit.

| Art | Farbe | Bedeutung |
| --- | --- | --- |
| Neu | Grün | Etwas Neues |
| Änderung | Gelb | Funktioniert jetzt anders |
| Fix | Blau | Ein behobener Fehler |
| Entfernt | Hellrot | Herausgenommen |
| Hinweis | Grau | Grenzen, Tests, Dokumente |

Wurde das Programm beim letzten Mal nicht sauber beendet, öffnet der nächste Start Arbeit wiederherstellen statt der alten Sitzung. Siehe [Nach einem Absturz: Arbeit wiederherstellen](#interface/crash-recovery).

> Tipp: `--no-welcome` startet ohne das Fenster, `--fresh` ignoriert einmal die gespeicherte Sitzung. Siehe [Startoptionen](#cli/cli-common).

## FFmpeg für Video einrichten {#install-ffmpeg}

FFmpeg spielt Videodateien ab und nimmt sie auf. Unter macOS steckt es in der App. Unter Windows und Linux holt NyrexVJ es erst, wenn du es verlangst, weil es zu einem anderen Projekt gehört.

**Ohne FFmpeg** hast du keine Videoclips, keine Kameras, keine Netzwerk-Streams und keine Aufnahme. Bilder, Generatoren, Shader und 3D-Modelle funktionieren.

1. Öffne Einstellungen, Leistung und geh zum Abschnitt FFmpeg. Steht die Karte FFmpeg fehlt auf dem Bildschirm, klick stattdessen dort auf FFmpeg einrichten.
2. Drück FFmpeg herunterladen und einrichten.
3. Wart auf den Balken. Abbrechen stoppt jederzeit.
4. Der Abschnitt zeigt jetzt Funktioniert. Neu starten musst du nicht.

NyrexVJ prüft die Datei, bevor es sie benutzt, siehe [Was der Download prüft](#video/ffmpeg-checks). Ein FFmpeg, das schon auf deinem Rechner ist, bleibt unverändert.

| Knopf oder Karte | Was sie tun |
| --- | --- |
| Erneut prüfen | Sucht noch einmal nach den Bibliotheken |
| FFmpeg-Ordner öffnen | Öffnet den Ordner, in den sie gehören |
| Von Hand einrichten | Erklärt, wie du einen selbst gewählten Build benutzt |
| Jetzt nicht auf der Karte | Blendet die Karte für immer aus |

Willst du FFmpeg wieder loswerden, lösch den Ordner `ffmpeg` im Datenordner. Mehr unter [FFmpeg](#video/ffmpeg) und in docs/FFMPEG.md.

## Updates {#updates-intro}

NyrexVJ sucht beim Start nach einer neuen Version, lädt sie im Hintergrund und zeigt oben rechts eine Karte.

1. Auf der Karte steht Update installiert.
2. Klick auf Jetzt neu starten oder auf Später. Später macht aus der Karte das kleine Abzeichen Update bereit.
3. Nach dem nächsten Start läuft die neue Version.

> Warnung: Starte für ein Update nicht mitten in einer Show neu. Die Karte wartet auf dich.

### Einstellen, wie Updates kommen {#updates-options}

Alle Optionen stehen unter Einstellungen, Updates.

| Option | Was sie tut |
| --- | --- |
| Beim Start nach Updates suchen | Am Anfang an |
| Updates automatisch herunterladen | Am Anfang an. Aus: die Karte fragt mit Herunterladen und installieren |
| Kanal | Neuester Build (jeder Commit) ist der Standard und bekommt jede Änderung sofort. Stabile Releases bekommt nur fertige Versionen |
| Jetzt prüfen | Sucht sofort, wie Hilfe, Nach Updates suchen |
| Download-Seite öffnen | Erscheint, wenn ein Download scheitert |

> Tipp: Wähl Stabile Releases, wenn du Events spielst, und aktualisier zu Hause einen Tag vorher, nie vor Ort.

Ein Download wird nur installiert, wenn seine SHA-256-Summe zur Liste des Releases passt. Unter Linux braucht der Updater `libcurl.so.4`. Unter macOS muss die App in einem Ordner liegen, in den du schreiben darfst, etwa Programme.

### Zurück auf eine ältere Version {#updates-versions}

1. Öffne Einstellungen, Updates, Versionen und drück Versionsliste laden.
2. Wähl eine Version. Die, die gerade läuft, ist als aktuell markiert.
3. Drück den Knopf unter der Liste, zum Beispiel Zurück auf Version mit der Nummer.
4. Drück Jetzt neu starten.

NyrexVJ kopiert vorher deine Einstellungen nach `settings.before-<Version>.json` im Datenordner. Gehst du zurück, wird die automatische Suche nach Updates ausgeschaltet, sonst würde sich die alte Version sofort wieder aktualisieren. Schalt sie wieder ein, wenn du die neueste Version willst. Shows und Presets bleiben, aber eine ältere Version liest Dateien einer neueren nur so weit, wie sie sie kennt.

## Wohin deine Dateien kommen {#install-data}

Einstellungen, Presets, Shader, Kopien deiner Medien, Aufnahmen und das Protokoll liegen im Datenordner. Datei, Datenordner öffnen öffnet ihn. Updates ersetzen darin nie etwas.

| System | Datenordner |
| --- | --- |
| Windows | `%APPDATA%\NyrexVJ` |
| macOS | `~/Library/Application Support/NyrexVJ` |
| Linux | `~/.config/NyrexVJ`, oder `$XDG_CONFIG_HOME/NyrexVJ` |

[Dateien und der Datenordner](#files) listet alles darin auf und zeigt, wie du ihn sicherst.

## Prüf deinen Download {#install-checksums}

Du kannst prüfen, ob deine Datei vollständig und unverändert angekommen ist. `SHA256SUMS.txt` auf der Release-Seite enthält die richtige Summe für jede Datei.

| System | Befehl, im Ordner der Datei |
| --- | --- |
| Windows, PowerShell | `Get-FileHash .\NyrexVJ.exe -Algorithm SHA256` |
| Linux | `sha256sum NyrexVJ-linux-x64` |
| macOS, Terminal | `shasum -a 256 NyrexVJ-macos.zip` |

Sind die Summen verschieden, lösch die Datei und lad sie neu herunter. Der Updater macht diese Prüfung von selbst. Nimm die Dateien nur von der Releases-Seite des Projekts.

## Wenn das Programm nicht startet {#install-no-start}

| Was du siehst | Was du tust |
| --- | --- |
| Gar kein Fenster | Aktualisier den Grafiktreiber. NyrexVJ braucht OpenGL 3.3, und manche Remote-Desktops und virtuelle Maschinen haben es nicht. Im Protokoll steht dann "Could not create a window with an OpenGL 3.3 core context" |
| Das Antivirenprogramm blockiert die Datei | Es misstraut Dateien, die nicht signiert sind. Prüf die Summe wie oben. Stimmt sie, lass die Datei zu |
| Das Fenster erscheint und schließt sich wieder | Starte einmal mit `--fresh`, das ignoriert die gespeicherte Sitzung, oder mit `--reset-interface`, das auch die Fensteranordnung zurücksetzt. Siehe [Startoptionen](#cli/cli-common) |
| Es ist abgestürzt | Starte neu. NyrexVJ bietet an, deine Arbeit wiederherzustellen, siehe [Nach einem Absturz: Arbeit wiederherstellen](#interface/crash-recovery) |
| Es läuft, aber sehr langsam | Der Rechner zeichnet ohne seine Grafikkarte. Siehe [Wenn es ruckelt](#stutter) |

Das Protokoll ist `nyrexvj.log` im Datenordner, und `nyrexvj.previous.log` ist das vom Lauf davor. Unter Linux erscheinen dieselben Zeilen im Terminal.

# Schnellstart in 10 Minuten {#first-show}

Diese Seite bringt dich vom ersten Start zu einem Bild, das sich mit deiner Musik bewegt und den Rechner verlässt. Du brauchst NyrexVJ, einen Player mit Musik und sonst nichts. Ist dir ein Wort neu, schau ins [Glossar](#glossary). Danach geht es weiter mit [Dein erster Abend als VJ](#first-evening). Dazu passen: [Installation und erster Start](#install), [Das Fenster im Überblick](#tour), [Spickzettel: Tasten und Handgriffe](#cheat-sheet).

## Bevor du anfängst {#first-need}

- NyrexVJ ist installiert und startet, siehe [Installation und erster Start](#install).
- Auf demselben Rechner läuft Musik, im DJ-Programm, in einem Player oder im Browser.
- Für den letzten Schritt brauchst du OBS, einen zweiten Bildschirm oder einen Projektor. Du kannst ihn auch weglassen.

## Schritt für Schritt {#first-steps}

1. **Starte NyrexVJ.** Ein Look namens Neon Club ist geladen, du siehst also sofort ein Bild. Schließ das Willkommensfenster, wenn du es gelesen hast.
2. **Spiel einen Clip ab.** Klick oben im Raster auf eine Zelle. Der Clip läuft auf seiner Ebene. Mit den Tasten `1` bis `8` startest du eine ganze Spalte auf einmal.
3. **Wähl den Ton.** Öffne rechts den Reiter Status. Öffne im Abschnitt Audio-Eingang die Liste Audioquelle und wähl unter Systemaudio das Gerät, auf dem deine Musik läuft. Keine Musik da? Nimm Demo-Signal.
4. **Prüf den Ton.** Öffne den Reiter Audio. Die Anzeigen Bass, Mitten, Höhen und Pegel müssen sich bewegen.
5. **Tipp den Takt.** Drück `Leertaste` ein paar Mal im Takt der Musik. Das BPM-Feld unter dem Raster folgt dir.
6. **Leg einen Effekt drauf.** Öffne den Reiter Browser, dann Bibliothek, dann Effekte und klick auf Glow. Er landet in der Effektliste der gewählten Ebene. Beweg seine Regler und schau dir das Bild an.
7. **Lass es reagieren.** Öffne das Fenster Ebene. Öffne unter Audio-Reaktivität die erste Liste einer Zeile und wähl Kick, in der zweiten Liste Helligkeit, und zieh den Regler nach rechts. Die Ebene blitzt jetzt mit der Kick.
8. **Wechsel den Look.** Öffne im Browser den Reiter Presets und klick auf einen anderen Werks-Look. Er wird in das Deck geladen, auf dem du gerade bist.
9. **Behalte, was dir gefällt.** Tipp im selben Reiter unter Aktuellen Look speichern einen Namen ein und drück Speichern.
10. **Schick das Bild raus.** Windows und OBS: Hak im Menü Ausgabe Per Spout an OBS senden an. Zweiter Bildschirm oder Projektor: Öffne Ausgabe, Ausgänge und Mapping..., wähl in der Liste von Ausgabe 1 den Bildschirm und drück dann `F11`.

> Tipp: Alles, was du änderst, wird mit der Sitzung gespeichert. Der nächste Start macht dort weiter, wo du aufgehört hast.

## Das solltest du jetzt sehen {#first-check}

- Das Fenster Ausgabe unten links zeigt ein Bild, das mit der Kick springt.
- Die Statusleiste ganz unten zeigt eine grüne Bildrate und bei Audio den Namen deines Geräts mit einem kleinen Pegelbalken.
- Mit Spout steht Spout in der Statusleiste. Mit `F11` füllt das Bild den zweiten Bildschirm.

## Wenn etwas nicht klappt {#first-trouble}

| Was du siehst | Was du tust |
| --- | --- |
| Die Anzeigen stehen still | Du hast das falsche Gerät gewählt. Lass Musik laufen und probier die anderen Einträge unter Systemaudio, siehe [Es kommt kein Ton an](#troubleshooting/no-sound). |
| Das Bild ist schwarz | Drück einmal `B`. Damit schaltest du Blackout aus und an. Mehr unter [Das Bild ist schwarz](#troubleshooting/black-picture). |
| Der Takt läuft neben der Musik | Tipp noch einmal mit `Leertaste`, mindestens acht Schläge, siehe [Der Beat stimmt nicht](#troubleshooting/no-beat). |
| OBS zeigt nichts | OBS braucht einmal das Spout-Plugin, siehe [In eine VRChat-Welt streamen](#stream-to-vrchat/obs-way). |

## Wie es weitergeht {#first-next}

- Du spielst heute Abend: [Dein erster Abend als VJ](#first-evening) und die [Checklisten](#event-checklists).
- Du suchst eine bestimmte Aufgabe: [Was willst du tun?](#recipes)
- Du willst jedes Fenster kennen: [Das Fenster im Überblick](#tour)

# Dein erster Abend als VJ {#first-evening}

Diese Seite ist für dich, wenn du heute Abend ein paar Stunden Visuals spielen sollst und das noch nie gemacht hast. Sie zeigt dir einen einfachen Aufbau für das Raster, was deine Hände während eines Tracks tun und wie du das Set beendest. Dafür musst du nicht jedes Fenster kennen. Mach vorher den [Schnellstart in 10 Minuten](#first-show). Dazu passen: [Show bauen und speichern](#build-a-show), [Checklisten: vor und während des Events](#event-checklists), [Spickzettel: Tasten und Handgriffe](#cheat-sheet).

## Die Idee hinter dem Raster {#evening-idea}

Stell dir das Clip-Raster wie ein Mischpult für Bilder vor.

- Eine **Ebene** ist eine Zeile. Die Ebenen liegen übereinander, Ebene 1 ganz unten.
- Eine **Spalte** ist ein Look. Ihr Knopf oben oder eine Taste von `1` bis `8` startet alle Clips der Spalte auf einmal.
- Ein **Deck** ist ein ganzes Raster. Du hast 16 davon, und der Wechsel zwischen ihnen ist ein weicher Übergang.

Du baust also ein paar Spalten, die für sich gut aussehen. Am Abend wechselst du die Spalten und bewegst dazwischen einzelne Dinge.

## Am Nachmittag vorbereiten {#evening-prepare}

Plan ungefähr eine Stunde ein. Du darfst mit den Werks-Looks anfangen, das merkt niemand.

1. Öffne Datei, Neue leere Komposition, oder behalte Neon Club und bau ihn um.
2. Füll Ebene 1 mit ruhigen Hintergründen, zum Beispiel Plasma, Tunnel und Noise Flow. Zieh sie aus der Bibliothek in die unterste Zeile.
3. Füll Ebene 2 mit Sachen, die auf den Beat gehen, zum Beispiel Bars, Equalizer und Grid Pulse, und stell ihren Mischmodus auf Addieren. Schwarz zählt dann als nichts.
4. Lass die oberste Ebene frei für das Logo oder den Namen des DJs. Ein Text-Clip ist in einer Minute gemacht, siehe [Text-Clips](#generators/text-clips).
5. Probier jede Spalte mit `1` bis `8`. Jede muss allein funktionieren, und zwar mit Musik.
6. Leg einen zweiten Stil in Deck 2 und einen ganz ruhigen in Deck 3. Ein neues Deck bekommst du mit dem + neben den Deck-Reitern.
7. Wähl die Tonquelle und stell die Reaktionen ein, siehe [Visuals reagieren lassen](#audio/making-react).
8. Speicher alles als Preset: Reiter Presets, Aktuellen Look speichern.
9. Geh die Liste [Vor dem Event](#event-checklists/before-event) durch.

> Tipp: Drei gute Spalten, die du kennst, sind besser als acht, die du nie probiert hast.

## Während du spielst {#evening-play}

| Moment in der Musik | Was du tust | Wie |
| --- | --- | --- |
| Ruhiger Anfang, die Leute kommen | Eine ruhige Spalte, wenig Effekte | Taste `1`, Ebene 2 mit ihrem Fader V runter |
| Der Track baut sich auf | Mehr Ebenen, mehr Tempo | Fader V von Ebene 2 hoch, einen Effekt dazu |
| Break | Fast alles wegnehmen | Ebene 2 mit X in der Ebenenleiste stoppen oder zur ruhigen Spalte wechseln |
| Drop | Auf der Eins wechseln | Im Fenster Trigger Quantisierung auf Takt stellen und die Taste der starken Spalte kurz vorher drücken |
| Der nächste DJ übernimmt | Ein anderes Deck | `Bild ab` oder auf den Deck-Reiter klicken |
| Etwas sieht falsch aus | Zurück zu einer Spalte, die du kennst | Ihre Zahlentaste |
| Panik | Schwarz, dann eine saubere Spalte | `B`, Spalte starten, noch einmal `B` |

Ein Look darf zwei oder drei Minuten stehen. Wechsel, wenn der Track wechselt, und nicht alle zehn Sekunden. Heb dir den Strobe für die Momente auf, die ihn brauchen, manche Gäste vertragen kein Blitzlicht. Der Effekt Flash Guard in der Master-Kette begrenzt rote Blitze.

## Drei Dinge, die dir den Abend retten {#evening-safe}

- **Tempo.** Läuft das Bild neben dem Beat, tipp achtmal `Leertaste`. Stimmt nur der Takt nicht, drück im Fenster Trigger genau auf der Eins Takt beginnt hier.
- **Rückgängig.** `Strg+Z` nimmt eine Änderung an einem Clip oder Regler zurück. Der laufende Clip wird dabei nie gestoppt.
- **Bildrate.** Schau ab und zu auf die Statusleiste. Wird die Zahl orange, lies [Wenn es ruckelt](#stutter).

## Am Ende {#evening-end}

1. Zieh den Master-Pegel langsam runter, statt hart abzuschneiden. Das ist der Fader V im Block Komp über den Ebenen.
2. Beende die Aufnahme, falls eine läuft, und warte, bis die Statusleiste nicht mehr sagt, dass sie gespeichert wird.
3. Beende den Stream in OBS, bevor du NyrexVJ schließt.
4. Speicher dein Raster als Preset mit dem Datum im Namen.

## Wenn etwas schiefgeht {#evening-trouble}

Geh zu [Während des Events](#event-checklists/during-event). Die Seite ist mit Absicht kurz. Für alles andere gibt es die [Fehlersuche](#troubleshooting), sortiert nach dem, was du siehst.

# Was willst du tun? {#recipes}

Such hier deine Aufgabe und klick auf den Link. Der erste Teil ist eine Liste von Aufgaben mit der Seite, die sie von der Vorbereitung bis zur Fehlersuche erklärt. Der zweite Teil hat kurze Rezepte für kleine Dinge, die keine Minute dauern.

## Das Bild irgendwohin schicken {#tasks-picture}

| Ich will | Geh zu |
| --- | --- |
| In eine VRChat-Welt streamen | [In eine VRChat-Welt streamen](#stream-to-vrchat) |
| Mehrere Bildschirme einer Welt mit verschiedenen Bildern füllen | [Mehrere Welt-Bildschirme in einem Bild](#world-screens) |
| Das Bild auf einem Projektor oder einer LED-Wand zeigen | [Projektor oder LED-Wand](#projector-led) |
| Das Bild in OBS haben | [Das Bild an OBS schicken](#outputs/obs) |
| Das Set aufnehmen oder ein Video ohne verlorene Bilder rendern | [Set aufnehmen oder Video rendern](#record-render) |
| Das Bild an einen anderen Rechner schicken | [Netzwerk-Ausgabe: SRT und RTSP](#live-sources/network-output), [NDI pro Ausgabe](#outputs/ndi-output) |

## Musik und Beat {#tasks-music}

| Ich will | Geh zu |
| --- | --- |
| Dass die Visuals der Musik folgen | [Visuals reagieren lassen](#audio/making-react) |
| Nur ein Programm hören und nicht meinen Voicechat | [Nur den Ton eines Programms](#one-program-sound) |
| Den Beat richtig hinbekommen | [Der Beat stimmt nicht](#troubleshooting/no-beat), [Tempo und die Beat-Clock](#modulation/tempo) |
| Clips genau auf den Takt starten | [Auf dem Beat starten](#clip-grid/quantize) |
| Der DJ-Technik folgen | [Show-Sync und Timecode](#sync) |

## Licht und Steuerung {#tasks-control}

| Ich will | Geh zu |
| --- | --- |
| VRSL-Licht in einer Welt steuern | [VRSL-Licht durch das Bild](#vrsl-light) |
| Mit HNode arbeiten | [Licht mit HNode](#hnode) |
| Einen MIDI-Controller benutzen | [MIDI-Controller einrichten](#midi-controller) |
| Die Show vom Handy steuern | [NyrexVJ vom Handy steuern](#recipes/recipe-phone) |
| Ein Stream Deck benutzen | [Stream Deck](#control/stream-deck) |

## Der Abend {#tasks-evening}

| Ich will | Geh zu |
| --- | --- |
| Zum ersten Mal spielen | [Dein erster Abend als VJ](#first-evening) |
| Alles prüfen, bevor es losgeht | [Checklisten](#event-checklists) |
| Einen Abend mit mehreren DJs spielen | [Ein Abend mit mehreren DJs](#several-djs) |
| Einen DJ zeigen, der von zu Hause spielt | [DJs aus der Ferne über einen Stream](#remote-djs) |
| Einen zweiten PC bereithalten | [Ein Reserve-PC für den Abend](#backup-pc) |
| Das Ruckeln loswerden | [Wenn es ruckelt](#stutter) |

## Meine eigenen Sachen {#tasks-own}

| Ich will | Geh zu |
| --- | --- |
| Eine Show bauen und speichern | [Show bauen und speichern](#build-a-show) |
| Die Show auf einen anderen PC mitnehmen | [Show auf einen anderen PC bringen](#move-show) |
| Eigene Videos, Texte, Logos und 3D-Modelle benutzen | [Eigene Clips und 3D-Szenen](#own-content) |
| Eine Resolume-Komposition übernehmen | [Show aus Resolume übernehmen](#resolume-import) |
| Einen Shader schreiben oder einen Effekt bauen | [Deine eigenen Shader](#shaders), [Der Knoten-Effekt-Editor](#nodes) |

Die Abschnitte darunter sind die kurzen Rezepte. Jedes hat ein Ziel, ein paar Schritte und eine Zeile für den Fall, dass es nicht klappt.

## Dein eigenes Video abspielen {#recipe-own-video}

Ziel: ein eigenes Video oder Bild in eine Zelle bringen und abspielen.

1. Zieh die Datei aus deinem Dateimanager auf das NyrexVJ-Fenster. Sie wird in den Ordner media deines Datenordners kopiert, und eine Meldung sagt Hinzugefügt und den Namen der Datei.
2. Klick mit Strg auf eine Zelle im Clip-Raster. Das wählt die Zelle, ohne etwas abzuspielen.
3. Öffne den Reiter Bibliothek des Browsers und bleib bei Clips. Klick auf den Filter Medien. Tipp einen Teil des Dateinamens in Suchen ein, wenn die Liste lang ist.
4. Klick auf den Clip. Er kommt in die gewählte Zelle und spielt.

Wenn es nicht klappt: Videos brauchen die FFmpeg-Bibliotheken, ohne sie sagt das Clip-Fenster Laden fehlgeschlagen. Bilder, Videos und 3D-Modelle über 256 MiB werden übersprungen, und eine Meldung sagt es. Mehr unter [Dateien hinzufügen](#video/add-media) und [FFmpeg für Video einrichten](#install/install-ffmpeg).

## Einen Effekt im Takt der Musik pulsieren lassen {#recipe-effect-music}

Ziel: einen Effekt der Kick deiner Musik folgen lassen.

1. Wähl eine Tonquelle. Für einen schnellen Test nimm in der Menüleiste Audio, Demo-Signal. Für deine eigene Musik siehe [Eine Quelle wählen](#audio/sources).
2. Klick auf eine Zelle mit einem Clip, damit ihre Ebene die gewählte ist.
3. Wechsel im Reiter Bibliothek des Browsers zu Effekte und klick auf einen Effekt, zum Beispiel Glow. Er kommt in den ersten freien Slot der Ebene.
4. Schau unter die Regler des Slots. Die erste Liste der Reaktionszeile heißt Audio-Reaktion, solange sie aus ist. Wähl Kick.
5. Wähl in der Modus-Liste Parameter, such in der Liste daneben den Regler, der sich bewegen soll, und zieh den Regler Stärke hoch. Stell den gewählten Regler etwas unter seinen Höchstwert, damit er Platz zum Bewegen hat.
6. Für einen Blitz, der nur im Beat erscheint, wähl in der Modus-Liste stattdessen Gate. Der Regler Stärke heißt dann Empfindlichkeit.

Wenn es nicht klappt: Schau dir den Audio-Teil der Statusleiste an. Audio: Aus heißt, dass keine Quelle gewählt ist, und Kein Signal heißt, dass vom Gerät nichts ankommt. Mehr unter [Auf die Musik reagieren](#effects/effect-react).

## Einen Text auf den Bildschirm bringen {#recipe-text}

Ziel: einen Text-Clip machen, zum Beispiel einen Namen oder einen Titel, und abspielen.

1. Öffne Creator, Text und Partikel.... Das Fenster öffnet sich auf dem Reiter Text.
2. Tipp deinen Text in das große Feld. Wähl eine Schrift in der Liste und beweg Größe, Position X und Position Y, bis die Vorschau rechts gut aussieht.
3. Tipp unter Speichern einen Namen ins Feld und drück auf Als Clip speichern. Eine Zeile sagt Gespeichert. In der Bibliothek heißt der Clip `Text: Name`, mit deinem Namen.
4. Klick mit Strg auf eine leere Zelle im Clip-Raster. Such dann den Clip im Reiter Bibliothek (tipp seinen Namen in Suchen) und klick darauf.

Wenn es nicht klappt: Zeichen, die sich nicht zeigen lassen, werden übersprungen, und eine Zeile im Fenster sagt es dir. Eigene Schriften kommen in den Schriften-Ordner, den der Knopf Schriften-Ordner öffnen öffnet. Mehr unter [Text-Clips](#generators/text-clips) und [Schriften und Zeichen](#generators/text-fonts).

## Deinen Look speichern und zurückholen {#recipe-preset}

Ziel: behalten, was du gebaut hast, und es später wieder laden.

1. Bau das Bild, das dir gefällt.
2. Öffne den Reiter Presets des Browsers. Datei, Als Preset speichern... bringt dich dorthin. Tipp unter Aktuellen Look speichern einen Namen ein und drück auf Speichern.
3. Dein Look steht jetzt unter Meine Presets. Klick jederzeit darauf, um ihn zu laden. Er lädt die ganze Komposition mit allen Decks, ein Werks-Look dagegen lädt nur ins aktuelle Deck.
4. Mit Rechtsklick auf ein Preset bekommst du Mit aktuellem Look überschreiben oder Löschen.

Wenn es nicht klappt: Sagt ein Preset, dass Dinge darin nicht geladen werden konnten, steht in der Protokolldatei, welche. Mehr unter [Eigene Presets](#presets/own-presets).

## Das Bild sofort schwarz machen {#recipe-blackout}

Ziel: das ganze Bild mit einem Griff auf Schwarz bringen und wieder zurückholen.

1. Drück `B`. Das Bild wird schwarz, und das Programm läuft dahinter weiter.
2. Drück `B` noch einmal. Das Bild ist wieder da, wo du es gelassen hast.
3. Mit der Maus nimmst du den Knopf Blackout im Abschnitt Master-Pegel des Status-Fensters oder im Master-Fenster.
4. Für ein Pad am Controller ordnest du Blackout zu, wie in [MIDI-Controller einrichten](#midi-controller) gezeigt.

Wenn es nicht klappt: Ein Master-Pegel von 0 ist auch schwarz, schau also unter Pegel im Abschnitt Master-Pegel des Status-Fensters nach. Mehr unter [Pegel und Blackout](#master/level-blackout).

## NyrexVJ vom Handy steuern {#recipe-phone}

Ziel: die Show im Browser eines Handys oder Tablets im selben Netzwerk spielen.

1. Öffne Einstellungen, Steuerung. Hak im Bereich Web-Oberfläche Web-Oberfläche einschalten an. Eine grüne Zeile sagt Lauscht auf Port 9020.
2. Hak Andere Geräte im Netzwerk erlauben an. Lies die orange Warnung: Wer in deinem Netzwerk das Token hat, kann NyrexVJ steuern, und die Verbindung ist nicht verschlüsselt. Mach das nur in einem Netzwerk, dem du vertraust.
3. Öffne am Handy im Browser die Adresse dieses Computers mit dem Port, zum Beispiel `http://192.168.1.20:9020`. Die IP-Adresse ist die deines Computers.
4. Die Seite fragt nach dem Zugangstoken. Drück in NyrexVJ auf Anzeigen oder Token kopieren, tipp oder füg das Token in die Seite ein und drück Verbinden.
5. Die Seite hat Master-Pegel, Blackout, Tap-Tempo, die Decks, Spalten, Ebenen und Presets. Auf demselben Computer öffnet der Knopf Web-Oberfläche öffnen die Seite schon angemeldet.

Wenn es nicht klappt: Fehlt die grüne Zeile, sagt eine rote Meldung unter den Optionen warum, und Erneut versuchen startet die Oberfläche noch einmal. Ein echtes Handy wurde in einem Test nie benutzt. Mehr unter [Die Web-Oberfläche](#control/web).

# Spickzettel: Tasten und Handgriffe {#cheat-sheet}

Eine Seite zum Ausdrucken oder für den zweiten Bildschirm. Hier steht nur, was du beim Spielen brauchst, mit den Tasten, wie sie ausgeliefert werden. Die vollen Listen stehen unter [Tastenkürzel und Maus](#shortcuts), und die meisten Tasten kannst du unter Einstellungen, Tastenkürzel ändern. Dazu passen: [Checklisten: vor und während des Events](#event-checklists), [MIDI-Controller einrichten](#midi-controller).

## Tasten beim Spielen {#cheat-keys}

| Taste | Was passiert |
| --- | --- |
| `B` | Blackout an und aus |
| `Leertaste` | Tempo tippen |
| `1` bis `8` | Spalte 1 bis 8 starten |
| `Strg+Pfeil rechts`, `Strg+Pfeil links` | Nächste oder vorherige Spalte starten |
| `Bild ab`, `Bild auf` | Nächstes Deck, vorheriges Deck |
| `Strg+1` bis `Strg+8` | Deck 1 bis 8, mit `Umschalt` dazu Deck 9 bis 16 |
| `Strg+Entf` | Clip der gewählten Ebene stoppen |
| `Strg+Umschalt+Entf` | Alle Clips stoppen |
| `Strg+Umschalt` mit Pfeil links, runter, rechts | Crossfader nach A, in die Mitte, nach B |
| `Strg+B` | Den Takt neu zählen |
| `Strg+Z`, `Strg+Y` | Rückgängig, Wiederherstellen |

## Tasten für Fenster und Ausgaben {#cheat-windows}

| Taste | Was passiert |
| --- | --- |
| `F1` | Dieses Handbuch |
| `F2`, `F3`, `F7` | Clip Creator, Shader-Editor, Knoten-Effekt-Editor |
| `F4`, `F6` | Show-Zeitleiste, Medienverwaltung |
| `F8` | Ausgabefenster öffnen oder schließen |
| `F9` | Multiview: Programm, Vorschau und jede Ebene |
| `F11` | Ausgabefenster ins Vollbild und zurück |
| `Strg+Umschalt+I` | Fünf Sekunden lang eine Nummer auf jeder Ausgabe zeigen |
| `Strg+Umschalt+D` | Alle Ausgabefenster schließen |
| `Strg+Umschalt+R` | Aufnahme starten oder beenden |
| `Strg+Umschalt+M` | Ton der Clips stummschalten |
| `Strg+Umschalt+P` | Aktion finden: tipp ein, was du suchst |
| `Strg+,` | Einstellungen |
| `Esc` | Vorderes Fenster schließen, in einem Ausgabefenster das Vollbild verlassen |

## Die Maus im Raster {#cheat-mouse}

| Handgriff | Was passiert |
| --- | --- |
| Klick auf eine Zelle | Spielt den Clip |
| `Strg` und Klick auf eine Zelle | Zeigt ihn nur in der Vorschau |
| `Umschalt` und Klick | Wählt einen Bereich von Zellen |
| `Strg+Umschalt` und Klick | Nimmt eine Zelle zur Auswahl dazu |
| Klick auf einen Spaltenkopf | Startet die ganze Spalte |
| Zelle ziehen | Kopiert den Clip |
| Mit `Umschalt` eine Zelle ziehen | Verschiebt die Zelle mit ihren Einstellungen |
| Datei auf das Fenster ziehen | Nimmt sie in die Bibliothek auf |
| Rechtsklick | Ein Menü, auf Zellen, Spaltenköpfen, Ebenennamen, Deck-Reitern und Effekten |
| `Strg` und Mausrad | Macht die Zellen größer oder kleiner |

## Regler {#cheat-sliders}

| Handgriff | Was passiert |
| --- | --- |
| Ziehen | Bewegt den Wert |
| Rechtsklick | Zurück auf den Standardwert. In der Ebenenleiste geht ein Menü mit Zurücksetzen und MIDI lernen auf |
| Doppelklick oder `Strg` und Klick | Eine Zahl oder eine Rechnung wie `1920/3` eintippen |
| Das kleine - und + | Ein Prozent weniger oder mehr |

## Die Knöpfe in der Ebenenleiste {#cheat-strip}

| Knopf | Was er tut |
| --- | --- |
| X | Stoppt den Clip der Ebene |
| B neben X | Bypass: blendet die Ebene aus, der Clip läuft weiter |
| S | Solo: nur Ebenen mit Solo sind zu sehen |
| < und > | Voriger und nächster Clip der Ebene |
| M, A, V | Fader: Bild und Ton zusammen, Ton, Deckkraft |
| A und B unter den Fadern | Seite A oder Seite B des Crossfaders |
| Komp | Dasselbe für das ganze Bild. Das B dort ist der Blackout |

## Wenn etwas schiefgeht {#cheat-emergency}

1. Schlechtes Bild: Drück die Zahl einer Spalte, der du vertraust.
2. Immer noch schlecht: `B` für Schwarz, eine saubere Spalte starten, noch einmal `B`.
3. Beat weg: achtmal `Leertaste` tippen.
4. Mehr unter [Während des Events](#event-checklists/during-event).

# Das Fenster im Überblick {#tour}

Dieses Kapitel zeigt, wo alles ist. Lies es einmal von oben und komm danach zu den Tabellen zurück, wenn du ein Fenster oder einen Menüeintrag suchst. Dazu passen: [Dein erster Abend als VJ](#first-evening), [Oberfläche, Arbeitsbereiche und Barrierefreiheit](#interface), [Tastenkürzel und Maus](#shortcuts).

## Die Menüleiste {#menu-bar}

| Menü | Was du dort findest |
| --- | --- |
| Datei | Leer anfangen, einen Look speichern, Show-Pakete, Import aus Resolume, Community-Pakete, der Datenordner, Beenden |
| Bearbeiten | Rückgängig, Wiederherstellen, Kopieren, Einfügen |
| Ansicht | Arbeitsbereiche, Fenster ein und aus, Anordnung zurücksetzen, Größe der Oberfläche, Hoher Kontrast, Tastaturbedienung, Statusleiste |
| Ausgabe | Ausgabefenster, Mapping, Routing, Reserve-PC, Pixel-Mapping, Bühnenwerkzeuge, Aufnahme, Netzwerk-Ausgabe, Spout und NDI |
| Audio | Welchen Ton NyrexVJ hört |
| Zeitleiste | Die Show-Zeitleiste und alle Fenster, die während einer Show helfen |
| Einstellungen | Kein Menü, ein Klick öffnet das Einstellungsfenster |
| Creator | 3D-Szenen, Shader-Editor, Text und Partikel, Effektketten, Knoten-Effekt-Editor |
| Hilfe | Dieses Handbuch, Hilfe unter der Maus, Was ist neu, Sprache, Updates |

Jeder einzelne Eintrag steht unter [Jeder Menüeintrag](#tour/menu-reference). Wenn du den Namen von etwas kennst, aber nicht den Ort, drück `Strg+Umschalt+P` und tipp ihn ein.

![Das Hauptfenster von NyrexVJ mit dem Clip-Raster, den Deck-Knöpfen und der Transportleiste oben und Ausgabe, Vorschau, Master und Ebenen, Clip und Trigger und dem Browser darunter](main-window.webp)

## Jedes Fenster und wo es startet {#all-windows}

So sieht es beim ersten Start aus. Ansicht, Fensteranordnung zurücksetzen bringt dich hierher zurück.

| Fenster | Wo es ist | Was drin ist |
| --- | --- | --- |
| Deck | Oben, über die ganze Breite | Das Clip-Raster, die Deck-Reiter und die Transportleiste |
| Ausgabe | Unten links, über Vorschau | Das fertige Bild mit Größe, Bildrate und BPM |
| Vorschau | Unten links, unter Ausgabe | Die gewählte Zelle, bevor du sie abspielst |
| Master | Unten Mitte, Reiter neben Ebene | Das ganze Bild: Pegel, Blackout, Bildgröße, Farbkorrektur, Effekte |
| Ebene | Unten Mitte, Reiter neben Master | Alles zur gewählten Ebene |
| Clip | Unten Mitte, Reiter neben Trigger | Alles zum Clip in der gewählten Zelle |
| Trigger | Unten Mitte, Reiter neben Clip | Wann Clips starten, Deck-Übergänge, Beat-Raster und Tempo |
| Browser | Rechts | Werks-Looks, deine Presets, Clips, Effekte und Dateien |
| Audio | Rechts, Reiter neben Browser | Spektrum, Anzeigen, erkanntes Tempo und Analyse |
| Status | Rechts, Reiter neben Audio | Pegel, Audio-Eingang, Netzwerk, MIDI und OSC auf einen Blick |

> Tipp: Ein Fenster ist weg? Ansicht, Fenster holt einzelne Fenster zurück, und Ansicht, Fensteranordnung zurücksetzen stellt alles wieder an seinen Platz.

## Das Deck-Fenster {#deck-window}

Im großen Fenster oben spielst du. Von oben nach unten enthält es:

- **Die Spaltenknöpfe**, Spalte 1 bis Spalte 8. Ein Klick spielt die ganze Spalte.
- **Die Kompositionszeile** mit den Knöpfen und Fadern für das ganze Bild.
- **Die Ebenen.** Ebene 4 ist die oberste Zeile und Ebene 1 die unterste, genau so liegen sie auch im Bild.
- **Die Deck-Reiter und die Transportleiste.**

Vor jeder Ebene steht ihre Leiste:

| Teil | Was er tut |
| --- | --- |
| Ebenen-Kürzel | Wählt die Ebene. Es ist mintgrün, solange die Ebene gewählt ist |
| Mischmodus | Wie sich die Ebene mit den Ebenen darunter mischt |
| X, B, S | Clip stoppen, Ebene überspringen (Bypass), nur diese Ebene zeigen (Solo) |
| < und > | Vorheriger und nächster Clip der Ebene |
| M, A, V | Fader: Bild und Ton zusammen, Ton, Deckkraft |
| A und B | Der Crossfader-Bus. Ein Klick auf den leuchtenden stellt wieder Neutral ein |

Weiter geht es unter [Die Ebenenleiste neben dem Raster](#clip-grid/layer-row), [Das Clip-Raster](#clip-grid) und [Größere Raster](#clip-grid/grid-size), bis zu 32 Spalten und 16 Ebenen.

## Die Transportleiste {#transport-bar}

Zwei Zeilen direkt unter dem Raster. In der ersten sind die **Deck-Reiter**: ein Reiter für jedes benutzte Deck, ein Plus-Knopf für das nächste freie und < und > für das vorherige und das nächste. Ein Rechtsklick auf einen Reiter öffnet sein Menü. Passen die Reiter nicht nebeneinander, werden sie zu einem Knopf, der die Liste aller 16 Decks öffnet. Im Modus Hoher Kontrast sind es die Zahlen 1 bis 16.

Die zweite Zeile ist das **Tempo**:

| Bedienung | Was sie tut |
| --- | --- |
| BPM-Feld | Das Tempo, von 40 bis 240 |
| - und + | Ein BPM langsamer oder schneller |
| /2 und x2 | Halbes und doppeltes Tempo |
| Tap | Im Takt klicken, oder die `Leertaste` tippen |
| Neu sync | Die Beat-Zählung beginnt wieder bei 1 |
| Abspielen, Pause, Stopp | Uhr und alle Clips laufen lassen, einfrieren, oder anhalten und zurück auf Beat 1 |
| Beat-Anzeige | Der Beat im Takt, zum Beispiel Beat 3/4, und die Stelle innerhalb des Beats |
| Übergang, Beat-Sync, Auto-Wechsel | Dieselben Schalter wie im Trigger-Fenster |

In einem schmalen Fenster fallen Teile weg, zuerst die Schalter. Die dünne Linie am unteren Rand des Fensters zeigt, wie weit ein Deck-Übergang ist. Mehr unter [Die Transportleiste](#decks/transport-bar) und [Mit Decks arbeiten](#decks/deck-menu).

![Die Transportleiste mit den Deck-Knöpfen, den Tempo-Reglern, Abspielen, Pause und Stopp und der Beat-Anzeige](transport-bar.webp)

## Vorschau und Ausgabe {#preview-output}

**Ausgabe** zeigt das fertige Bild genau so, wie es NyrexVJ verlässt. **Vorschau** zeigt die gewählte Zelle, damit du einen Clip vor dem Publikum siehst.

1. `Strg+Klick` auf eine Zelle. Die Vorschau zeigt sie, und es startet nichts.
2. Drück Jetzt abspielen, um sie zu starten. Eine Zelle, die schon läuft, ist mit Live markiert.

Die Liste neben dem Knopf schaltet das Gizmo: Gizmo aus, Clip-Gizmo oder Ebenen-Gizmo. Damit ziehst du das Bild selbst, seine Ecken und den runden Griff, um es zu verschieben, zu vergrößern und zu drehen.

## Ebenen, Clip und Master {#layer-clip-master}

Die drei gehören zusammen. Sie wirken auf eine Ebene, auf einen Clip und auf das ganze Bild.

| Fenster | Kapitel |
| --- | --- |
| Ebene | [Ebenen und Mischmodi](#layers) |
| Clip | [Das Clip-Fenster](#clip-window) |
| Master | [Das Master-Fenster](#master) |

Die grauen Bänder in den Fenstern, zum Beispiel Audio-Reaktivität, Effekte oder Farbkorrektur, klappen mit einem Klick zu und auf.

## Das Trigger-Fenster {#trigger-window}

| Bereich | Was du einstellst |
| --- | --- |
| Clip-Start | Quantisierung: ob ein Clip sofort startet oder erst auf dem nächsten Beat oder Takt. Siehe [Auf dem Beat starten](#clip-grid/quantize) |
| Übergang | Wie ein Deck zum nächsten wechselt: Typ, Beat-Sync, Länge, Auto-Wechsel. Siehe [Übergänge](#decks/transitions) |
| Beat-Raster | Schläge pro Takt, Verschieben, Auf Schlag einrasten, Takt beginnt hier. Siehe [Das Beat-Raster](#modulation/beat-grid) |
| Tempo | BPM mit Audio synchronisieren, nur solange eine Audioquelle läuft |

## Das Audio-Fenster {#audio-window}

Es zeigt, was NyrexVJ hört: das Spektrum, die Anzeigen für Bass, Mitten, Höhen und Pegel, einen Punkt, der mit dem Kick aufleuchtet, und das erkannte Tempo mit dem Knopf Verwenden. Darunter stehen Verstärkung, Glättung und Beat-Schwelle.

Die Quelle wählst du nicht hier, sondern im Menü Audio, im Status-Fenster oder unter Einstellungen, Audio. Siehe [Audio und Musik](#audio).

## Der Browser {#browser-window}

Im Reiter Presets sind die Werks-Looks und deine eigenen Looks, siehe [Presets und Sitzungen](#presets). Im Reiter Bibliothek sind alle Clips, Effekte und Dateien, siehe [Die Bibliothek](#library).

## Das Status-Fenster {#status-window}

Ein Blick reicht, um zu sehen, ob alles verbunden ist.

| Abschnitt | Was er zeigt |
| --- | --- |
| Master-Pegel | Den Pegel-Regler, den Pegel in dB und Blackout |
| Audio-Eingang | Die Quelle, Geräte aktualisieren und eine Pegelanzeige |
| Netzwerk | Schalter für NDI und Spout und den Zustand des Netzwerk-Syncs |
| MIDI | Das Gerät, seinen Zustand und die letzte Nachricht |
| OSC | Den Schalter zum Empfangen, seinen Zustand und die letzte Nachricht |

> Tipp: Zieh den Reiter heraus und leg das Fenster unter die Bilder, wenn du es den ganzen Abend sehen willst.

![Das Status-Fenster mit den Abschnitten Master-Pegel, Audio-Eingang, Netzwerk, MIDI und OSC](status-window.webp)

## Die Statusleiste {#status-bar}

Von links nach rechts am unteren Rand:

| Teil | Bedeutung |
| --- | --- |
| Bildrate | Grün, solange sie das Ziel hält, orange, wenn sie darunter liegt |
| Warn-Zeichen | Das Programm hat dir etwas zu sagen. Braucht Warnungen in der Statusleiste zeigen |
| Zeiten in ms, CPU und RAM | Nur wenn du sie unter Einstellungen, Leistung einschaltest |
| Bildgröße, Tempo, Deck | Was gerade läuft, und wie weit ein Deck-Übergang ist |
| Audio | Aus, Kein Signal oder ein kleiner Pegelbalken mit dem Namen der Quelle |
| REC, Netzwerk-Ausgabe | Nur solange sie laufen |
| Spout, Ausgabe | Ob Spout sendet, wie viele Ausgaben offen sind, und eine Warnung, wenn ein Bildschirm abgezogen wurde |
| Ganz rechts | Deine Version, und Update verfügbar oder Update bereit |

Ansicht, Statusleiste anzeigen blendet sie aus.

## Fenster verschieben {#layout}

- **Verschieben:** Zieh ein Fenster am Titel. Es erscheinen Marken. Lass es auf einer los, um es anzudocken, oder auf der mittleren, um einen Reiter daraus zu machen.
- **Schweben lassen:** Zieh einen Reiter heraus und lass ihn neben den Marken los.
- **Behalten:** NyrexVJ merkt sich die Anordnung. Anordnungen mit Namen sind Arbeitsbereiche, siehe [Arbeitsbereiche](#interface/workspaces).
- **Zeitleiste:** Zeitleiste, Zeitleiste platzieren dockt sie unten oder rechts an.

## Jeder Menüeintrag {#menu-reference}

Menü für Menü, in der Reihenfolge des Programms. Ein Haken vor einem Eintrag heißt, dass sein Fenster offen oder sein Schalter an ist. Ein grauer Eintrag lässt sich gerade nicht benutzen.

### Datei {#menu-file}

| Eintrag | Was er tut |
| --- | --- |
| Neue leere Komposition | Fängt mit einer leeren Komposition an. Rückgängig holt die alte zurück |
| Als Preset speichern... | Öffnet Presets im Browser, dort tippst du einen Namen ein. Siehe [Eigene Presets](#presets/own-presets) |
| Show-Paket exportieren... | Deine Show mit allen Dateien in einer Datei. Siehe [Show-Pakete](#presets/show-packages) |
| Show-Paket importieren... | Öffnet so eine Datei |
| Resolume-Komposition importieren (ResoPort)... | Siehe [Import aus Resolume (ResoPort)](#presets/resoport) |
| Community-Paket installieren... | Installiert Looks, Shader oder Plugins von anderen. Siehe [Community-Pakete](#presets/community-packages) |
| Community-Pakete... | Zeigt, was installiert ist |
| Datenordner öffnen | Der Ordner mit deinen Presets, Medien und Einstellungen. Siehe [Wo er liegt](#files/data-where) |
| Beenden | Schließt NyrexVJ. Es fragt vorher, außer du hakst Nicht mehr fragen an |

### Bearbeiten {#menu-edit}

| Eintrag | Was er tut |
| --- | --- |
| Rückgängig | Nimmt die letzte Änderung an der Komposition zurück. Siehe [Rückgängig und Wiederherstellen](#presets/undo) |
| Wiederherstellen | Holt sie wieder |
| Kopieren | Kopiert die gewählte Zelle, die Ebene oder den Effekt. Siehe [Kopieren, einfügen und die Reihenfolge ändern](#presets/clipboard) |
| Einfügen | Fügt es ein. Grau, wenn nichts da ist |

### Ansicht {#menu-view}

| Eintrag | Was er tut |
| --- | --- |
| Arbeitsbereiche | Deine gespeicherten Anordnungen, Aktuelle Anordnung speichern unter... und Arbeitsbereiche verwalten.... Siehe [Arbeitsbereiche](#interface/workspaces) |
| Fenster | Ein Haken für jedes Hauptfenster, die Vorschau-Monitore, Animationen und Alle Fenster einblenden |
| Fensteranordnung zurücksetzen | Stellt jedes Fenster an seinen Platz und blendet alle ein |
| Größere Oberfläche, Kleinere Oberfläche, Normale Oberflächengröße | Größe von Texten und Knöpfen, `Strg+=`, `Strg+-` und `Strg+0` |
| Hoher Kontrast | Kräftigere Farben und Ränder |
| Tastaturbedienung | Mit der Tastatur durch die Bedienelemente gehen. Siehe [Tastaturbedienung](#interface/keyboard-nav) |
| Statusleiste anzeigen | Zeigt oder versteckt die Leiste am unteren Rand |

### Ausgabe {#menu-output}

| Eintrag | Was er tut |
| --- | --- |
| Ausgabefenster öffnen / Ausgabefenster schließen | Ein Eintrag, der seinen Namen wechselt. Siehe [Ausgabefenster](#outputs/output-windows) |
| Vollbild | Schaltet die offenen Ausgabefenster auf Vollbild und zurück, `F11` |
| Nummer jedes Ausgangs zeigen | Zeigt fünf Sekunden lang eine große Zahl auf jeder Ausgabe, damit du weißt, welcher Bildschirm welcher ist |
| Bildrate in den Ausgabefenstern | Zeigt die Bildrate in der Ausgabe. Schalt sie vor der Show aus |
| Ausgänge und Mapping... | Öffnet Einstellungen, Ausgabe. Siehe [Ausgaben, Mapping und OBS](#outputs) |
| Video-Routing... | Siehe [Video-Routing](#outputs/video-routing) |
| Neuer Vorschau-Monitor | Ein weiteres kleines Vorschaufenster, bis zu vier. Siehe [Monitore](#show-tools/monitors) |
| MIDI-, OSC- und DMX-Monitor... | Zeigt jede Nachricht, die ankommt. Hier schaust du zuerst, wenn ein Controller nichts tut |
| Hot-Standby... | Siehe [Hot-Standby: ein Reserve-PC, der übernimmt](#sync/sync-failover) |
| Pixel-Mapping... | Siehe [LED-Pixel-Mapping](#stage/pixelmap) |
| Bühnen-Simulator... | Siehe [Bühnen-Simulator](#stage/stagesim) |
| VRChat-Bühnenwerkzeug... | Siehe [VRChat-Bühnenwerkzeug](#stage/vrchat-toolkit) |
| Aufnahme starten / Aufnahme beenden | Nimmt das fertige Bild auf, `Strg+Umschalt+R`. Siehe [Starten und beenden](#recording/record-start) |
| Aufnahme-Einstellungen... | Öffnet Einstellungen, Aufnahme |
| Netzwerk-Ausgabe starten / Netzwerk-Ausgabe beenden | Streamt zu einem Server oder einem anderen Rechner. Grau, bis eine Adresse eingetragen ist. Siehe [Netzwerk-Ausgabe: SRT und RTSP](#live-sources/network-output) |
| Einstellungen der Netzwerk-Ausgabe... | Öffnet Einstellungen, Ausgabe |
| Schnappschuss als Clip | Legt das aktuelle Bild als Bild-Clip auf die gewählte Ebene. Siehe [Schnappschuss als Clip](#recording/snapshot) |
| Ausgabebild kopieren | Legt das aktuelle Bild in die Zwischenablage, zum Einfügen in einen Chat oder ein Bildprogramm |
| Offline-Render... | Siehe [Offline-Render](#recording/record-offline) |
| Zusammenarbeit... | Siehe [Zusammenarbeit: gemeinsam an einem Projekt arbeiten](#sync/sync-collab) |
| Per Spout an OBS senden | Startet oder beendet Spout. Grau, wo es kein Spout gibt. Siehe [Das Bild an OBS schicken](#outputs/obs) |
| Über NDI senden | Startet oder beendet NDI. Braucht die NDI-Runtime. Siehe [NDI pro Ausgabe](#outputs/ndi-output) |

### Audio {#menu-audio}

| Eintrag | Was er tut |
| --- | --- |
| Aus | Keine Analyse. Clips und Effekte folgen dem Tempo in BPM |
| Demo-Signal | Ein eingebautes Signal, das sich mit dem Beat bewegt, gut zum Bauen ohne Musik |
| Systemaudio: und ein Gerät | Hört, was dein Rechner abspielt |
| Eingang: und ein Gerät | Ein Mikrofon, ein Line-In oder ein Audio-Interface |
| Geräte aktualisieren | Sucht noch einmal nach Audiogeräten. Siehe [Eine Quelle wählen](#audio/sources) |

### Zeitleiste {#menu-timeline}

| Eintrag | Was er tut |
| --- | --- |
| Zeitleiste ausführen | Der Hauptschalter, am Anfang aus. Siehe [Einschalten](#timeline/timeline-on) |
| Fenster der Show-Zeitleiste anzeigen | Zeigt oder versteckt das Fenster |
| Zeitleiste platzieren | Unten andocken, Rechts andocken oder Als frei schwebendes Fenster |
| Show-Notizen... | Notizen, die mit der Komposition gespeichert werden. Siehe [Show-Notizen](#timeline/show-notes) |
| Clip-Uhr... | Eine große Uhr mit der Zeit eines Clips. Siehe [Clip-Uhr](#timeline/clip-clock) |
| Timecode... | Eine große Timecode-Anzeige |
| Pegelanzeige... | Pegel, Bass, Mitten und Höhen mit Spitzenwert |
| Rückgängig-Schritte... | Geht mehrere Schritte auf einmal zurück oder vor |
| Check vor der Show... | Prüft Medien, Ausgaben, Audio-Eingang, Timecode, Speicherplatz und Bildrate |
| QR-Code erstellen... | Macht aus einem Link oder Text ein Bild |
| Multiview... | Programm, Vorschau und jede Ebene nebeneinander |
| Auf die Ausgabe zeichnen... | Mit der Maus über das Bild zeichnen |
| Scopes... | Histogramm, Vektorskop und Wellenform |
| Gemeinsamer Abspielkopf... | Ein Clip führt die anderen. Siehe [Gemeinsamer Abspielkopf: ein Clip führt die anderen](#show-tools/shared-playhead) |
| Laser-Ausgabe... | Siehe [Laser-Ausgabe](#stage/laser) |
| Showplan... | Spalten mit geplanten Zeiten. Siehe [Showplan: Spalten mit geplanter Zeit](#show-tools/show-schedule) |
| Clip in allen Decks finden... | Durchsucht die Clips aller Decks |
| Aktion finden... | Sucht Fenster und Steuerungen, `Strg+Umschalt+P` |
| Oberfläche sperren... | Sperrt Maus und Tastatur mit einer PIN |
| Showübersicht exportieren | Schreibt Decks, Clips und Notizen als HTML- und CSV-Datei |
| Dashboard... | Deine eigenen Regler. Siehe [Dashboard: Regler mit Kurven](#modulation/dashboard) |
| Clip-Ton... | Der Ton deiner Videos. Siehe [Clip-Ton](#video/clip-sound) |
| Medienverwaltung... | Fehlende und verschobene Dateien. Siehe [Medienverwaltung](#video/media-manager) |
| Ereignis-Automatik... | Regeln, die auf Ereignisse reagieren. Siehe [Ereignis-Automatik](#timeline/timeline-events) |
| DJ-Show-Automation... | Ein Look für jeden Track. Siehe [DJ-Show-Automation](#timeline/timeline-dj-show) |
| Zeitleiste abspielen / Zeitleiste pausieren | Grau, solange Zeitleiste ausführen aus ist |
| Zeitleiste stoppen | Grau, solange Zeitleiste ausführen aus ist |
| Handeingriffe freigeben | Die Zeitleiste übernimmt wieder, was du von Hand bewegt hast. Siehe [Position, Schleife und Handeingriffe](#timeline/timeline-position) |

Die Fenster von Timecode bis Showübersicht exportieren sind unter [Fenster für die Show](#show-tools/show-windows) erklärt.

### Einstellungen {#menu-settings}

Ein einzelner Eintrag ohne Liste. Er öffnet das Einstellungsfenster, `Strg+,` tut dasselbe. Alle Seiten stehen unter [Einstellungen im Überblick](#settings).

### Creator {#menu-creator}

| Eintrag | Was er tut |
| --- | --- |
| Clip Creator öffnen | Siehe [Der Clip Creator](#creator) |
| Neue 3D-Szene | Öffnet ihn mit einer leeren Szene |
| Mit einer Vorlage starten | Öffnet ihn mit der Vorlage, die du wählst |
| Shader-Editor... | Siehe [Der Shader-Editor](#shaders/shader-editor) |
| Text und Partikel... | Siehe [Das Fenster](#generators/generators-window) |
| Effektketten... | Siehe [Effektketten](#generators/effect-chains) |
| Szenen-Ordner öffnen | Der Ordner mit deinen 3D-Szenen |
| Knoten-Effekt-Editor | Siehe [Der Knoten-Effekt-Editor](#nodes) |
| Ordner der Knoten-Effekte öffnen | Der Ordner mit deinen Knoten-Effekten |

### Hilfe {#menu-help}

| Eintrag | Was er tut |
| --- | --- |
| Hilfe unter der Maus | Ein kleines Fenster, das erklärt, worauf die Maus gerade zeigt. Gut für die ersten Tage |
| Handbuch | Öffnet oder schließt dieses Handbuch, `F1` |
| Was ist neu | Die Liste aller Änderungen |
| NyrexVJ auf GitHub | Die Projektseite in deinem Browser |
| Releases | Alle Versionen in deinem Browser |
| Sprache | Die Sprache der Oberfläche. Siehe [Sprachen](#languages) |
| Nach Updates suchen | Sucht jetzt nach einer neuen Version. Siehe [Updates](#install/updates-intro) |

<!-- part: Live spielen {#live} -->

# Das Clip-Raster {#clip-grid}

Das Clip-Raster ist der Ort, an dem du spielst. Jede Zelle enthält einen Clip, jede Zeile ist eine Ebene, und jede Spalte ist ein Look. Links sitzt eine Leiste mit den Reglern jeder Ebene, unter dem Raster die Transportleiste. Dieses Kapitel behandelt die Zellen, wie du sie füllst und auswählst, die Ebenenleiste und das Starten auf den Takt.

Dazu passen: [Das Clip-Fenster](#clip-window) für den einzelnen Clip, [Decks und Übergänge](#decks), [Ebenen und Mischmodi](#layers) und [Die Bibliothek](#library).

## Zellen, Zeilen und Spalten {#cells}

Ein Deck beginnt mit 4 Ebenen und 8 Spalten und kann auf 16 Ebenen und 32 Spalten wachsen, siehe [Größere Raster](#clip-grid/grid-size).

- **Zelle.** Enthält einen Clip. Ein Klick spielt ihn auf seiner Ebene ab, und die Ebene spielt ihn weiter, bis du eine andere Zelle derselben Ebene startest oder die Ebene stoppst.
- **Zeile.** Eine Ebene. Ebene 1 liegt unten, höhere Ebenen werden über niedrigere gezeichnet. Das Raster zeigt sie wie einen Stapel.
- **Spalte.** Eine Zelle pro Ebene. Ein Klick auf den Spaltenkopf oder die Taste `1` bis `8` startet alle Zellen dieser Spalte auf einmal. So wechselst du einen ganzen Look mit einer Taste: Bau deine Looks als Spalten.

Eine Zelle, bei der im Clip-Fenster Spalten-Trigger ignorieren gesetzt ist, macht bei einem Spaltenstart nicht mit, siehe [Folgeaktionen und Transport](#clip-window/clip-transport).

Die Zelle, die du anklickst, ist die gewählte Zelle. Ein kleines Dreieck in ihrer oberen linken Ecke zeigt sie, und das Clip-Fenster arbeitet an ihr. Die Spaltenköpfe und die Ebenenleiste bleiben sichtbar, wenn du ein Raster scrollst, das größer ist als sein Fenster.

![Das Clip-Raster mit vier Ebenen und acht Spalten](clip-grid.webp)

## Das Raster füllen {#filling}

| Du willst | So geht es |
| --- | --- |
| Einen Clip in eine Zelle legen | Zieh ihn aus der Bibliothek auf die Zelle, oder wähl die Zelle und klick den Clip in der Bibliothek an. Beim Klick spielt er auch gleich |
| Eine Zelle der gewählten Ebene in einer anderen Spalte füllen | Zieh den Clip auf den Spaltenkopf |
| Aus einer Liste wählen | Rechtsklick auf die Zelle, Clip zuweisen |
| Einen Clip kopieren | Zieh die Zelle auf eine andere. Das Ziel startet mit Standardwerten |
| Einen Clip mit seinen Einstellungen verschieben | Halt beim Ziehen Umschalt gedrückt |
| Einen Clip mit seinen Einstellungen kopieren | Rechtsklick, Zelle kopieren, dann in einer anderen Zelle Zelle einfügen. Die Tasten sind `Strg+C` und `Strg+V` |
| Eine Zelle leeren | Rechtsklick, Zelle leeren |
| Einen Effekt-Clip machen | Zieh einen Effekt aus der Bibliothek auf eine leere Zelle. Er wirkt auf alle Ebenen darunter, solange er läuft. Mit Alt kommt er mit Deckkraft 0 |
| Eine Tondatei mit einem Video spielen | Zieh die Tondatei auf die Video-Zelle. Das Video wird auf die Länge des Tons gedehnt. Das Zellenmenü entfernt den Ton wieder |

Legst du einen anderen Clip in eine Zelle, gehen ihre Einstellungen auf die Standardwerte zurück, denn sie gehören zur Zelle. [Kopieren, einfügen und die Reihenfolge ändern](#presets/clipboard) erklärt, was eine kopierte Zelle mitnimmt, und [Rückgängig und Wiederherstellen](#presets/undo), wie du eine Änderung zurücknimmst.

Ein Ordner mit nummerierten Bildern im Medien-Ordner (zum Beispiel shot_0001.png, shot_0002.png) erscheint als ein Video-Clip. Animierte GIFs laufen.

## Was eine Zelle zeigt {#cell-look}

Eine Zelle zeigt ein kleines Bild ihres Clips und unten den Namen. Hat die Zelle eine eigene Beschriftung, steht sie stattdessen da.

| Zeichen | Bedeutung |
| --- | --- |
| Rahmen in der Akzentfarbe, bewegtes Bild | Die Zelle spielt und zeigt das Live-Bild ihrer Ebene |
| Heller Rahmen | Die Maus ist über der Zelle |
| Kleines Dreieck oben links | Die gewählte Zelle |
| Blauer Rahmen und blaue Tönung | Die Zelle gehört zu einer Auswahl aus mehreren Zellen |
| Ring | Die Restzeit eines laufenden Videos |
| Punkt | Der Clip bleibt auf jedem Deck |
| Farbiger Streifen | Die Farbe, die du der Zelle gegeben hast |
| Rotes Band Datei fehlt | Der Clip hat im Moment keine Datei, siehe [Fehlende Dateien und die Medienverwaltung](#library/library-media) |
| Dunkles Feld | Eine leere Zelle |

Halt den Zeiger einen Moment über eine Zelle, dann siehst du einen Tooltip mit den Mausaktionen. Das Menü der Ebenenleiste schaltet den Ring und die Tempo-Regler ein und aus.

## Abspielen und Vorschau {#playing}

Ein normaler Klick spielt die Zelle ab. Strg+Klick zeigt sie nur im Fenster Vorschau, und Nur Vorschau, nicht abspielen im Zellmenü macht dasselbe. Damit siehst du dir den nächsten Clip an, bevor das Publikum ihn sieht, und drückst dann Jetzt abspielen. Beides wählt die Zelle, das Clip-Fenster zeigt sie also.

Wie sich der Klick verhält, hängt vom Auslösemodus des Clips ab. Bei Normal startet der Clip bei jedem Klick, bei Umschalter stoppt ihn der nächste Klick, und bei Piano spielt er nur, solange du die Maustaste hältst. Das Startverhalten legt fest, ob er neu startet oder weiterläuft. Beides stellst du im Clip-Fenster ein, siehe [Folgeaktionen und Transport](#clip-window/clip-transport). Ist das Start-Raster an, wartet ein Klick auf den Beat, siehe [Auf den Takt starten](#clip-grid/quantize).

## Viele Zellen auswählen und ändern {#cell-selection}

- **Umschalt+Klick** wählt das Rechteck von der zuletzt angeklickten Zelle bis zu dieser.
- **Strg+Umschalt+Klick** nimmt eine einzelne Zelle dazu oder wieder heraus.
- Ein normaler Klick geht zurück auf eine Zelle.

Gewählte Zellen haben einen blauen Rahmen. Eine Leiste unter dem Raster zeigt, wie viele es sind, und hat die Knöpfe Verschieben oder kopieren..., Gemeinsame Einstellungen... und Auswahl aufheben.

### Verschieben oder kopieren {#cell-move}

1. Drück Verschieben oder kopieren...
2. Wähl mit den Reglern Zelle oben links: Ebene und Zelle oben links: Spalte, wohin die obere linke Zelle der Auswahl kommt.
3. Wähl Verschieben oder Kopieren und drück Anwenden.

Die Clips nehmen ihre Schleifen-, Tempo- und Transport-Einstellungen und ihre Clip-Transformation mit. Passen die Zellen nicht ins Raster, ändert sich nichts, und das Fenster sagt, warum. Es sagt auch, wie viele Clips ersetzt werden und ob ein laufender Clip stoppt. Alles zusammen ist ein Rückgängig-Schritt.

Folgeaktionen speichern eine Spalte ihrer Ebene. Ein Verschieben ändert diese Zahlen nicht, prüf sie also, wenn du Zellen mit Folgeaktion verschoben hast.

### Einstellungen für alle gewählten Clips {#cell-shared}

Gemeinsame Einstellungen... öffnet ein Fenster mit Schleifenmodus, Clip-Tempo, Clip-Länge in Beats, Auslösemodus, Startverhalten, Quantisierung und Spalten-Trigger ignorieren. Hak eine Einstellung an, stell den Wert ein und drück Anwenden. Nur die angehakten Einstellungen ändern sich, leere Zellen werden übersprungen. Haben die Zellen verschiedene Werte, steht im Fenster Verschiedene Werte.

## Was die Menüs von Zellen, Spalten und Ebenen können {#grid-menus}

Klick mit rechts auf eine Zelle, einen Spaltenkopf, den Namen einer Ebene oder einen Deck-Reiter. Das sind alle Einträge.

### Zellenmenü {#menu-cell}

| Eintrag | Was er macht |
| --- | --- |
| Nur Vorschau, nicht abspielen | Zeigt den Clip nur im Vorschaufenster, wie `Strg+Klick` |
| Farbe | Ein farbiger Streifen auf der Zelle, siehe [Farben für Zellen](#clip-grid/cell-colors) |
| Angehängten Sound entfernen | Erscheint, wenn du eine Tondatei auf das Video gezogen hast. Danach spielt das Video wieder seinen eigenen Ton in seiner eigenen Länge |
| Einpassen | Wie das Bild in die Ausgabe passt: Originalgröße, Einpassen, Füllen oder Strecken. Sind mehrere Zellen gewählt, gilt es für alle |
| Hinweis | Eine Notiz, die erscheint, wenn die Maus auf der Zelle ruht |
| Diese Zelle speichern, Gespeicherte Zelle laden | Der Clip mit Effekten und Einstellungen als Datei im Ordner saved_cells. Du kannst sie in jede Show laden |
| Diese Zelle sperren | Die Zelle lässt sich nicht leeren, ersetzen, verschieben oder überschreiben. Sie spielt trotzdem |
| Zelle leeren | Macht die Zelle leer |
| Hier eine leere Zelle einfügen | Schiebt die anderen Clips der Zeile um eine Zelle nach rechts. Ein Clip, den du auf den linken Rand einer belegten Zelle ziehst, macht dasselbe |
| Zelle kopieren, Zelle einfügen | Der Clip mit allen Einstellungen, `Strg+C` und `Strg+V` |
| Bild aus der Zwischenablage einfügen | Nur auf einer leeren Zelle. Macht aus einem kopierten Bild, zum Beispiel einem Screenshot, einen Bild-Clip |
| Diesen Clip als Videodatei rendern... | Stellt den Clip in die Warteschlange des [Offline-Renders](#recording/record-offline) |
| Vorschaubild | Ein anderes kleines Bild für den Clip: Das aktuelle Ausgabebild nutzen, Das Bild dieser Ebene nutzen oder Ein Bild aus der Bibliothek nutzen. Zurück zum ursprünglichen Vorschaubild nimmt es wieder weg |
| Datei im Ordner zeigen | Öffnet den Ordner der Datei |
| Clip zuweisen | Wählt einen Clip aus einer Liste |

### Spaltenmenü {#menu-column}

| Eintrag | Was er macht |
| --- | --- |
| Name der Spalte, Farbe, Beliebige Farbe | Stehen auf dem Spaltenknopf |
| Hinweis | Erscheint, wenn die Maus auf dem Kopf ruht, und im Showplan |
| Geplante Zeit | Die Uhrzeit, zu der du die Spalte spielen willst, zum Beispiel 21:30, siehe [Showplan](#show-tools/show-schedule) |
| Quantisierung | Ein Start-Raster nur für diese Spalte |
| Diese Spalte speichern, Gespeicherte Spalte laden | Die Clips mit Effekten und Einstellungen als Datei im Ordner saved_columns. Beim Laden kommen sie in diese Spalte einer beliebigen Show |
| Spalte aus den gewählten Zellen bauen | Kopiert die markierten Zellen, eine pro Ebene, in eine neue Spalte am Ende |
| Diese Spalte stoppen | Stoppt ihre Clips. Der kleine Stopp-Knopf am Kopf macht dasselbe |
| Spalte davor einfügen, Spalte dahinter einfügen, Diese Spalte duplizieren | Bis zu 32 Spalten |
| Nach links, Nach rechts, Diese Spalte entfernen | Verschiebt die Spalte mit allem darin oder nimmt sie weg |

`Umschalt+Klick` auf mehrere Köpfe wählt sie zusammen aus. Dann hat das Menü Gewählte Spalten verdoppeln, Gewählte Spalten nach links, Gewählte Spalten nach rechts und Gewählte Spalten entfernen.

### Ebenen-Menü {#menu-layer}

Ein Rechtsklick auf den Namen einer Ebene oder auf ihre Leiste öffnet es.

| Eintrag | Was er macht |
| --- | --- |
| Name | Ein # im Namen wird zur Nummer der Ebene. Leer heißt L und die Nummer |
| Farbe, Beliebige Farbe | Färbt den Block der Ebene |
| Diese Ebene einklappen | Die Zeile wird ganz niedrig. Ein Doppelklick auf den Namen der Ebene klappt sie auch ein und aus |
| Ebene darüber einfügen, Ebene darunter einfügen, Diese Ebene duplizieren | Bis zu 16 Ebenen |
| Nach oben, Nach unten, Diese Ebene entfernen | Controller und Tasten folgen dem Platz: Ebene 2 ist immer die zweite von unten |
| Clip stoppen, Vorheriger Clip, Nächster Clip | Dasselbe wie die Knöpfe der Leiste |
| Inhalt sperren, Fader-Start, Ersten Clip beim Laden starten | Siehe [Sperren, Fader-Start und der erste Clip](#clip-grid/layer-lock) |
| Beim Deckwechsel behalten | Die Ebene bleibt mit Clips und Effekten, wenn das Deck wechselt, für ein Logo oder eine Kamera |
| Fader-Stopp | Der Clip pausiert, solange der Fader der Ebene auf null steht, und läuft an derselben Stelle weiter, wenn er hochkommt |
| Auflösung | 100, 75, 50 oder 25 Prozent oder eine eigene Größe. Eine kleinere Größe spart Grafikleistung, zum Beispiel bei einem weichen Hintergrund. Bei einer eigenen Größe wählst du Strecken, Einpassen oder Füllen |
| Spaltenauslöser ignorieren | Ein Spaltenstart lässt diese Ebene in Ruhe. Ein Klick auf eine Zelle startet sie weiterhin |
| Ebenen darunter maskieren, Nur die Ebene darunter maskieren | Die Ebene wird nicht gezeigt. Ihre Helligkeit stanzt aus, was darunter liegt, siehe [Die Ebenen darunter maskieren](#layers/layer-mask) |
| Crossfader-Bus | Neutral, A oder B |
| Auto Pilot | Aus, Nächster, Vorheriger, Zufall oder Mischen, jeder Clip einmal, siehe [Die Ebene von selbst laufen lassen](#clip-window/clip-autopilot) |
| Übergang | Ein Typ und eine Dauer von 0 bis 60 Sekunden, siehe [Der Ebenen-Übergang](#layers/layer-transition). Zufälliger Übergang nimmt bei jedem Wechsel einen anderen. Autopilot startet den nächsten Clip früher beginnt den Wechsel, bevor der Clip zu Ende ist |
| MIDI lernen | Wähl einen Regler der Leiste, dann beweg einen Regler oder drück eine Taste am Controller |
| Fader und Übergang zurücksetzen | Setzt M, A und V und den Übergang zurück |

### Deck-Reiter und mehr {#menu-more}

Das Menü eines Deck-Reiters:

| Eintrag | Was er macht |
| --- | --- |
| Umbenennen..., Farbe | Name und Farbstreifen des Reiters |
| Aktuelles Deck hierher kopieren | Ersetzt dieses Deck durch eine Kopie des laufenden |
| Mit Werks-Look füllen | Legt einen fertigen Look in dieses Deck |
| Deck aus einer gespeicherten Show holen | Kopiert ein Deck aus einer anderen Show-Datei. Das laufende Deck lässt sich nicht ersetzen, wechsel also vorher |
| Hier ein leeres Deck einfügen, Nach links, Nach rechts | Ändert die Reihenfolge |
| Deck leeren | Macht das Deck leer |
| Deck schließen | Blendet das Deck mit allem darin aus. Der Knopf Geschlossen neben den Reitern holt es zurück |
| Deck entfernen | Löscht es |

- Zieh eine Ebene oder einen Deck-Reiter am Namen, um sie zu verschieben.
- Ein Rechtsklick auf Stopp in der Transportleiste hat Alle Clips stoppen und auswerfen.
- `Strg` und das Mausrad zoomen das Raster.
- Zeitleiste, Clip in allen Decks finden... durchsucht jedes Deck.

## Farben für Zellen {#cell-colors}

Mit einer Farbe ordnest du deine Clips nach Stimmung, Songteil oder DJ. Das Bild ändert sie nicht.

1. Klick mit rechts auf eine Zelle und öffne Farbe. Sind mehrere Zellen ausgewählt, bekommen alle die Farbe.
2. Wähl eine der Farben, oder Keine Farbe, um sie zu entfernen. Die Zelle zeigt dann einen farbigen Streifen.

Gleiche Farbe für die ganze Ebene und Gleiche Farbe für die ganze Spalte färben eine ganze Zeile oder Spalte auf einmal. Ebenen und Spalten können mit Beliebige Farbe auch jede Farbe aus einem Farbwähler bekommen. Die Farben werden mit dem Deck gespeichert und mit der Zelle kopiert und eingefügt. Kommt ein anderer Clip in die Zelle oder wird sie geleert, verschwindet die Farbe.

## Die Ebenenleiste neben dem Raster {#layer-row}

Links neben dem Clip-Raster sitzt eine schmale Leiste mit einem Block für jede Ebene, in derselben Zeile wie die Ebene im Raster. Ein Bild gibt es darin nicht, denn das Raster zeigt schon, was läuft.

| Teil des Blocks | Was er macht |
| --- | --- |
| **L1**, **L2** und so weiter | Das Namenskürzel mit dem Mischmodus daneben. Ein Klick wählt die Ebene, und das Kürzel wird mintgrün |
| **X** | Stoppt den Clip der Ebene |
| **B** | Bypass, blendet die Ebene aus und behält ihren Clip |
| **S** | Solo, zeigt nur die Ebenen mit Solo |
| **M** (grauer Fader) | Deckkraft und Lautstärke zusammen, 1,0 ändert nichts |
| **A** (rosa Fader) | Die Lautstärke des Tons der Ebene, von stumm bis +12 dB, dieselbe wie im Audio-Fenster |
| **V** (grüner Fader) | Die Deckkraft der Ebene |
| **A** und **B** unter den Fadern | Legen die Ebene auf Crossfader-Bus A oder Bus B. Ein Klick auf den leuchtenden Knopf geht zurück auf Neutral |
| **<** und **>** | Der vorherige und der nächste Clip der Zeile. Leere Zellen werden übersprungen. Die Knöpfe leuchten, solange der Auto Pilot der Ebene läuft |

Der farbige Buchstabe eines Faders ist sein Griff. Ein Doppelklick setzt einen Fader zurück. Ein dünner farbiger Rand links am Block zeigt, ob die Ebene spielt, im Bypass ist oder Solo hat.

### Das Menü einer Ebene {#layer-strip-menu}

Ein Rechtsklick auf den Block, das Kürzel oder einen Knopf öffnet das [Ebenen-Menü](#clip-grid/menu-layer). Ein Rechtsklick auf einen Fader hat Wert eingeben..., Zurücksetzen und MIDI lernen für diesen Fader.

### Der Kompositions-Block {#composition-strip}

Der Block über den Ebenen trägt das Kürzel **Komp** und enthält die Regler der ganzen Komposition:

| Regler | Was er macht |
| --- | --- |
| **M** | Skaliert die Deckkraft jeder Ebene und die Lautstärke des ganzen Tons |
| **A** | Der Master-Pegel des Tons |
| **V** | Der Master-Pegel des Bildes |
| Crossfader | Blendet zwischen Bus A und Bus B. **A**, **-** und **B** schieben ihn auf A, in die Mitte und auf B |
| **X** | Stoppt alle Clips |
| **B** | Alles umgehen: schwärzt die Ausgabe und lässt jeden Clip weiterlaufen |
| **T** | Der Übergang zwischen Decks: Typ, Beat-Sync, Beats oder Sekunden |

Ein Rechtsklick auf das Kürzel oder einen Knopf öffnet ein Menü mit Alle Clips stoppen, Alles umgehen, Crossfader, Übergang, MIDI lernen und Fader zurücksetzen.

### Größe, Breite und Speichern {#layer-strip-settings}

Der Kopf der Leiste zeigt den Namen des Arbeits-Decks, einen kleinen Knopf, der die Leiste schmal macht, und einen Knopf mit drei Punkten. Schmal bleiben nur das Kürzel, X, B, S und ein dünner Deckkraft-Balken. Das Menü der drei Punkte hat:

- Schmale Leiste und Kompositionszeile zeigen
- Tempo-Regler zeigen und Restzeit auf laufenden Zellen
- die Breite (100 bis 240 Pixel) und die Größe (80 bis 125 Prozent)
- Ebenenleiste zurücksetzen

Diese Einstellungen gehören zum Arbeitsbereich und werden mit dem Layout gespeichert. Die Fader, der Bus, der Auto Pilot und der Übergang gehören zur Komposition und stehen in Presets, Decks und Shows.

### Die Leiste von außen bedienen {#layer-strip-ids}

Jeder Regler hat eine ID, so erreichen ihn MIDI, OSC, die Web-Oberfläche, die REST-API, die Zeitleiste und der Ereignisgraph:

- Für Ebene N: `layer/N/mix`, `layer/N/opacity`, `sound/layer/N/level`, `layer/N/bus-a`, `layer/N/bus-b`, `layer/N/previous`, `layer/N/next`, `layer/N/autopilot-next`, `layer/N/autopilot-previous`, `layer/N/autopilot-random` und `layer/N/transition-time`.
- Für die Komposition: `master/mix`, `master/level`, `sound/master/level` und `master/stop`.

> Tipp: Mit einem Rechtsklick setzt du einen Regler auf seinen Standardwert zurück. Das geht bei den meisten Reglern im Programm. Um einen Wert einzutippen, doppelklick die Zahl oder halt `Strg` und klick den Balken. `Enter` bestätigt, `Esc` bricht ab.

## Sperren, Fader-Start und der erste Clip {#layer-lock}

Drei Schalter im Rechtsklick-Menü einer Ebene ändern, wie die Ebene Clips startet und stoppt. Jeder zeigt eine kleine Markierung an der Ebene in der Leiste. Anfangs sind sie aus, und sie werden mit der Komposition gespeichert.

- **Inhalt sperren.** Die Ebene behält den Clip, der spielt. Kein anderer Clip startet darauf, weder per Klick, Spalte, Taste, MIDI, OSC, Web-Oberfläche noch per Folgeaktion, und der Clip lässt sich nicht stoppen. Deckkraft, Effekte und alles andere wirken weiter. Nimm es für ein Logo oder einen Hintergrund, der die ganze Show über bleiben muss.
- **Fader-Start.** Jedes Mal, wenn der Fader der Ebene von null hochkommt, startet der Clip wieder von vorn. Zieh den Fader runter, wart auf den Moment, schieb ihn hoch.
- **Ersten Clip beim Laden starten.** Wird eine Komposition oder ein Deck geladen, startet die Ebene den Clip in ihrer ersten belegten Zelle von selbst. Ohne den Schalter beginnt eine geladene Komposition mit leeren Ebenen.

## Größere Raster {#grid-size}

Eine Show beginnt mit 4 Ebenen und 8 Spalten und kann auf 16 Ebenen und 32 Spalten wachsen.

- Das + nach dem letzten Spaltenknopf fügt eine Spalte hinzu, + Ebene über der obersten Ebene eine Ebene.
- Das Rechtsklick-Menü eines Spaltenknopfs fügt Spalten ein, dupliziert, verschiebt oder entfernt sie. Das Menü eines Ebenen-Namens macht dasselbe mit Ebenen.
- Jedes Deck der Show ändert sich mit, ebenso die Ton-Kanalzüge, die Knöpfe und die Animationen, die auf eine Ebene zeigen. Ebene 2 ist immer die zweite von unten.

Eine Resolume-Komposition mit bis zu 16 Ebenen und 32 Spalten kommt ganz herein.

Auch die Deck-Reiter haben ein Menü, siehe [Deck-Reiter und mehr](#clip-grid/menu-more).

## Ebenen-Gruppen {#groups-four}

Es gibt acht Ebenen-Gruppen. Eine Ebene steckst du im Fenster Ebene mit der Liste Gruppe hinein. Im Master-Fenster, Bereich Gruppen, hat jede Gruppe:

| Regler | Was er macht |
| --- | --- |
| Bus, Deckkraft, Mischen | Wirken auf die ganze Gruppe, siehe [Mehrere Ebenen wie eine](#layers/layer-group-use) |
| **B** und **S** | Bypass und Solo: Nur Gruppen mit Solo werden gezeigt |
| Auswerfen | Stoppt die Clips jeder Ebene der Gruppe |
| Geschwindigkeit | Multipliziert das Tempo jeder Ebene der Gruppe, 0,1- bis 4-fach |
| Spaltenauslöser ignorieren | Ein Spaltenknopf des Decks startet keine Clips in dieser Gruppe |
| Spalte spielen | Startet eine Spalte nur auf den Ebenen dieser Gruppe |
| Effekte und Transformation | Wirken auf das Bild der Gruppe |
| Spalten-Autopilot | Lässt die Gruppe von selbst durch ihre Spalten laufen, siehe [Der Spalten-Autopilot](#show-tools/column-pilot) |

## Auf den Takt starten {#quantize}

Mit einem Start-Raster drückst du ein bisschen zu früh, und der Clip setzt trotzdem genau auf dem Beat ein.

1. Öffne das Trigger-Fenster und such im Bereich Clip-Start die Quantisierung.
2. Wähl Beat, Takt, 2 Takte, 4 Takte, 8 Takte, 16 Takte oder 32 Takte. Aus startet alles sofort.
3. Klick einen Clip, eine Spalte oder ein Deck an. Der Start wartet auf den nächsten Schritt des Rasters. Der kleine Zähler neben dem Menü zeigt, wie viele Starts warten.

Das Raster gilt für jeden Weg, etwas zu starten: Klick, die Tasten `1` bis `8`, Deck-Knopf, MIDI, OSC, Web-Oberfläche, Cues, Zeitleiste, Folgeaktionen und den Ebenen-Autopilot. Jetzt abspielen im Vorschau-Fenster und ein Klick auf einen Clip in der Bibliothek bleiben sofort, weil du den Clip dort ausdrücklich jetzt wolltest.

### Ein Raster für einen Clip {#quantize-clip}

Die Quantisierung im Clip-Fenster gibt einem einzelnen Clip sein eigenes Raster. Wie im Deck nimmt das Raster des Trigger-Fensters. Bei einer anderen Wahl wartet dieser Clip auf sein eigenes, ein Clip kann also auf dem Beat starten, während der Rest sofort startet, oder umgekehrt. Auch eine Spalte kann ihr eigenes Raster haben, im Menü ihres Spaltenkopfs.

### Gut zu wissen {#quantize-notes}

- Startest du dieselbe Ebene, Spalte oder dasselbe Deck vor dem Beat zweimal, zählt nur der letzte Start. Wer eine Ebene von Hand startet oder leert, bricht einen wartenden Start ab.
- Geht die Beat-Uhr verloren oder ist die Show pausiert, startet alles sofort. Nichts wartet auf einen Beat, der nicht kommt.
- Höchstens 32 Starts können warten. Der nächste startet sofort.

> Tipp: Nimm Takt, solange du spielst, und Aus beim Proben. Du kannst jederzeit umschalten.

# Decks und Übergänge {#decks}

Ein Deck ist ein vollständiger Satz aus Clips, Ebenen und Effekten, und du hast 16 davon. Dieses Kapitel zeigt, wie du zwischen ihnen wechselst, wie der Übergang zwischen zwei Decks funktioniert und wo du ihn in der Transportleiste und im Trigger-Fenster einrichtest.

Dazu passen: [Das Clip-Raster](#clip-grid), [Presets und Sitzungen](#presets), [Show bauen und speichern](#build-a-show) und [Ein Abend mit mehreren DJs](#several-djs).

## Sechzehn Decks {#sixteen}

Die Deck-Leiste wechselt die Decks. Sie ist die erste Zeile der Transportleiste direkt unter dem Clip-Raster. Jedes Deck ist ein vollständiger Satz: alle Ebenen und Spalten der Show, Effekte, Farben. Ein neues Deck übernimmt mit einem Übergang statt mit einem harten Schnitt.

- **Reiter.** In der Standard-Optik ist jedes benutzte Deck ein Reiter mit seinem Namen. Das Deck, auf dem du bist, leuchtet in der Akzentfarbe, und ein Deck, das gerade ausblendet, bleibt in einer abgedunkelten Akzentfarbe, bis der Übergang endet. Leere Decks haben keinen Reiter. Der Knopf **+** am Ende der Reiter startet das nächste freie Deck.
- **Auswahl.** Passen die Reiter nicht in die Breite, klappen sie zu einem Knopf zusammen, Deck und die Nummer. Er öffnet eine Auswahl mit allen 16 Decks in zwei Reihen zu acht. Leere Decks sind dort abgedunkelt und starten leer, wenn du sie anklickst.
- **Hoher Kontrast.** Mit der Optik Hoher Kontrast zeigt die Leiste statt der Reiter 16 nummerierte Knöpfe und die Beschriftung Decks und klappt zur Auswahl zusammen, wenn das Fenster schmal ist.
- **Vorheriges und nächstes.** Die Knöpfe **<** und **>** gehen zum vorherigen und nächsten benutzten Deck. Hältst du den Zeiger über ein Deck, siehst du seinen Namen und den Hinweis, dass ein Klick weich dorthin wechselt.

| Gehört zu einem Deck | In jedem Deck gleich |
| --- | --- |
| Die Ebenen mit ihren Clips und allen Einstellungen | Tempo und Beat-Raster |
| Die acht Ebenen-Gruppen | Übergangs-Einstellungen und Crossfader |
| Der Master: Pegel, Farbkorrektur, Audio-Reaktionen, Effekte, Transformation | Makros, LFOs, Auflösung und der Ton-Mixer |

## Decks wechseln {#deck-switch}

| Weg | Was er macht |
| --- | --- |
| Klick auf einen Reiter | Wechselt mit dem Übergang |
| `Bild auf`, `Bild ab` | Das vorherige und das nächste benutzte Deck |
| `Strg+1` bis `Strg+8` | Decks 1 bis 8 |
| `Strg+Umschalt+1` bis `Strg+Umschalt+8` | Decks 9 bis 16 |
| MIDI, OSC, Web-Oberfläche und die anderen Steuerwege | Jedes Deck |

Ein Deck-Wechsel ist ein Start wie jeder andere. Ist im Trigger-Fenster ein Raster unter Quantisierung an, wartet ein Klick auf ein Deck bis zum nächsten Beat oder Takt. Decks und Spalten benutzen immer dieses eine Raster. Siehe [Auf den Takt starten](#clip-grid/quantize).

Während des Übergangs spielt das alte Deck weiter, und das neue blendet darüber ein. Die Ebenen des neuen Decks starten ihre Uhren bei null, der Ebenen-Autopilot beginnt von vorn, und Rückkopplungs-Effekte starten mit einem sauberen Bild. Ein Übergang unter 0,05 Sekunden ist ein Schnitt.

> Tipp: Füll deine Decks vor dem Event, eins pro Stimmung oder DJ, und wechsle auf dem Drop. Wie das geht, steht unter [Show bauen und speichern](#build-a-show).

## Übergänge {#transitions}

| Übergang | Aussehen |
| --- | --- |
| Ausblenden (Fade) | Weiche Überblendung |
| Auflösen (Dissolve) | Körniges Durchbrennen mit leuchtender Kante |
| Zoom | Zieht durch das alte Bild ins neue |
| Wischen (Wipe) | Weiche diagonale Wischblende |
| Kreis (Radial) | Ein Kreis, der sich von der Mitte aus öffnet |
| Rotation (Spin) | Beide Bilder drehen sich ineinander |
| Schieben (Slide) | Das neue Deck schiebt sich von der Seite herein |
| Pixel (Pixelate) | Das Bild zerfällt beim Wechsel in grobe Blöcke und setzt sich wieder zusammen |
| Glitch | Zerrissene Streifen mit Farbversatz, einige zeigen schon das neue Deck |
| Jalousie (Blinds) | Senkrechte Streifen, die sich wie eine Jalousie öffnen |
| Wellen (Ripple) | Eine Welle läuft von der Mitte nach außen und trägt das neue Bild herein |
| Blitz (Flash) | Ein weißer Blitz deckt den Schnitt |
| Weichzeichner (Blur) | Das alte Bild verwischt, das neue wird scharf |
| Schachbrett (Checker) | Ein Raster aus Kacheln kippt in einer diagonalen Welle vom alten ins neue Bild |
| Frost | Das Bild friert zu und taut ins neue auf |
| RGB verschieben (Shift RGB) | Rot, Grün und Blau driften auseinander und finden im neuen Bild wieder zusammen |
| Über Weiß (To White) | Das alte Bild blendet nach Weiß, dann kommt das neue aus dem Weiß |
| Würfel (Cube) | Beide Bilder sitzen auf zwei Seiten eines Würfels, der sich zum neuen dreht |
| Twitch | Nervöse Sprünge und kleine Zooms zwischen beiden Bildern |
| MultiTask | Beide Bilder gleiten vorbei wie die Karten beim Umschalten zwischen Programmen |

1. Öffne das Trigger-Fenster, Bereich Übergang, oder nimm die Liste Übergang in der Transportleiste.
2. Wähl den Typ. Anfangs ist es Ausblenden.
3. Stell die Länge in Sekunden ein (0 bis 10, anfangs 1,5), oder hak Beat-Sync an und zähl in Beats (1 bis 32, anfangs 4), dann folgt der Wechsel dem Tempo. Bei 128 BPM sind 4 Beats 1,875 Sekunden.

Wechselst du mitten in einem Übergang noch einmal, friert NyrexVJ das Bild ein, das du gerade siehst, und blendet von dort weiter. Es gibt also nie einen Sprung.

Die Übergangs-Einstellungen werden mit dem Projekt gespeichert und gelten für jedes Deck. Eine einzelne Ebene kann auch für sich von einem Clip zum nächsten überblenden, siehe [Der Ebenen-Übergang](#layers/layer-transition).

## Eigene Übergänge {#custom-transitions}

Du kannst Übergänge dazunehmen, die jemand anderes gemacht hat oder die du selbst schreibst:

- **Eine Shader-Datei** mit der Zeile `#pragma nyrexvj transition` oder eine ISF-Datei mit den Eingängen `startImage` und `endImage`. Leg sie in den Shader-Ordner, siehe [Deine eigenen Shader](#shaders).
- **Aus Knoten gebaut**, ohne Code, siehe [Übergänge aus Knoten](#nodes/nodes-transitions).

Er steht dann in der Übergangsliste unter Deine Übergänge, in der Transportleiste und im Trigger-Fenster. Seine eigenen Regler erscheinen unter Shader-Regler im Trigger-Fenster und werden mit den Deck-Einstellungen gespeichert.

![Das Trigger-Fenster mit einem eigenen Übergang, seinen Reglern und der Vorschau](trigger-window.webp)

Unter den Reglern steht eine Vorschau mit einem Fortschritts-Regler. Sie zeigt zwei Beispielbilder, nicht deine Show. Beispiel-Übergang erstellen schreibt eine kleine funktionierende Datei in den Shader-Ordner, und Im Shader-Editor bearbeiten öffnet sie. In der Datei ist `colFrom(vUv)` das Bild des ausgehenden Decks, `colTo(vUv)` das Bild des eingehenden Decks, und `uProgress` läuft von 0 bis 1.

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

Im Reiter Presets lädt ein Klick auf einen Werks-Look ihn ins aktuelle Deck, und der Knopf Decks mit Werks-Looks füllen legt 16 Looks auf einen Schlag in die 16 Decks.

Decks werden mit einem Preset und mit der Sitzung gespeichert. [Presets und Sitzungen](#presets) erklärt, was genau abgelegt wird. Das Kopieren und Einfügen einer einzelnen Zelle, einer Ebene oder eines Effekts und Rückgängig stehen unter [Kopieren, einfügen und die Reihenfolge ändern](#presets/clipboard) und [Rückgängig und Wiederherstellen](#presets/undo).

## Die Transportleiste {#transport-bar}

Unter dem Clip-Raster, und unter der Leiste für gewählte Zellen, sitzt die Transportleiste. Ihre erste Zeile ist die oben beschriebene Deck-Leiste. Die zweite Zeile hat von links:

- **BPM**: ein Feld, das du ziehst oder in das du tippst (40 bis 240, anfangs 128), **-** und **+** für ein BPM und, wenn Platz ist, **/2** und **x2**. Die Knöpfe halten den Wert zwischen 40 und 240.
- **Tap** stellt das Tempo aus deinen Taps ein, auch mit der Leertaste. **Neu sync** beginnt die Beat-Zählung wieder bei 1.
- **Abspielen** lässt den Tempo-Takt und alle Clip-Bewegung laufen. **Pause** hält beides an. **Stopp** hält an und beginnt die Beat-Zählung wieder bei 1.
- **Beat 2/4**, der Schlag im Takt, mit kleinen Strichen, die sich mit dem Schlag füllen, und **Phase**, die Position im Schlag von 0 bis 1.
- **Übergang**, **Beat-Sync** und **Auto-Wechsel**, wie im Trigger-Fenster.

Die Leiste passt sich der Breite des Fensters an. Ist es schmal, fallen rechts Regler weg, zuerst Beat-Sync und Auto-Wechsel. Im Trigger-Fenster ist immer alles da. Während ein Übergang läuft, zeigt eine dünne Linie am unteren Rand des Fensters seinen Fortschritt. Mehr zu Tempo und Beat-Uhr steht unter [Tempo und Beat-Clock](#modulation/tempo).

## Das Trigger-Fenster {#trigger-window}

Das Trigger-Fenster enthält die Einstellungen dafür, wie Dinge starten und wechseln. Von oben nach unten:

- **Clip-Start**: Quantisierung mit Aus, Beat, Takt und 2, 4, 8, 16 oder 32 Takten. Eine Zahl neben der Liste sagt, wie viele Starts warten. Die Wahl wird mit deinen Einstellungen gespeichert.
- **Übergang**: Typ, der Haken Beat-Sync, Länge (Sekunden, oder Beats mit Beat-Sync), der Haken Auto-Wechsel und sein Regler alle. Darunter kommen die Regler und die Vorschau eines eigenen Übergangs, oben beschrieben.
- **Beat-Raster**: Schläge pro Takt (2 bis 8, anfangs 4). **<<** und **>>** schieben das Raster um einen Sechzehntel-Schlag nach früher oder später. **-** und **+** machen die Beat-Uhr langsamer oder schneller, solange du sie hältst, wie wenn du eine Platte bremst oder anschiebst. Wie viel, steht unter Einstellungen, Allgemein, Standardwerte bei Tempo-Nudge, am Anfang 8 Prozent. **Auf Schlag einrasten** richtet das Raster am nächsten Schlag aus, ohne die Zählung zu ändern, und **Takt beginnt hier** macht den nächsten Schlag zum ersten des Takts. Siehe [Das Beat-Raster](#modulation/beat-grid).
- **Tempo**: der Haken BPM mit Audio synchronisieren, daneben das erkannte BPM. Dieser Teil erscheint nur, solange ein Audio-Eingang aktiv ist.

# Ebenen und Mischmodi {#layers}

Eine Ebene ist eine Zeile des Clip-Rasters: ein Clip, der über oder unter den anderen Zeilen gezeichnet wird. In diesem Kapitel geht es darum, was eine Ebene kann: Deckkraft und Mischmodus, Bypass und Solo, Masken, die Busse und Gruppen mit dem Crossfader, den Ebenen-Übergang, das Verschieben und Drehen des Bildes und das Reagieren auf die Musik.

Dazu passen: [Zellen, Zeilen und Spalten](#clip-grid/cells), [Effekte](#effects), [Das Master-Fenster](#master) und [Makros, LFOs und das Beat-Raster](#modulation).

## Der Ebenen-Stapel {#stack}

Ein Deck beginnt mit vier Ebenen und kann bis zu sechzehn haben. Der Knopf + Ebene über der obersten Ebene des Rasters fügt eine hinzu. NyrexVJ zeichnet Ebene 1 zuerst und jede höhere Ebene darüber.

Jede Ebene hat ihren eigenen Clip, Deckkraft, Mischmodus, Geschwindigkeit, Skalierung, Farben, Farbkorrektur, Audio-Reaktionen und eine Kette von Effekten. Die Effekte einer Ebene verändern nur diese Ebene. Die Master-Effekte verändern alles.

Klick auf das Kürzel L1, L2 und so weiter in der Ebenenleiste oder auf eine der Zahlen oben im Fenster Ebene, um eine Ebene zu wählen. Die Fenster Ebene und Clip zeigen dann ihre Einstellungen. Das Master-Fenster ändert sich nicht mit der Ebene, es geht immer um das ganze Bild.

## Das Fenster Ebene {#layer-window}

Das Fenster Ebene arbeitet an der gewählten Ebene. Von oben nach unten hat es:

- Einen Knopf mit Nummer für jede Ebene des Decks und daneben den Namen des Clips, der auf der gewählten spielt, oder kein Clip.
- Den Bereich **Video** mit **Deckkraft** (0 bis 1, anfangs 1), der Liste **Mischen** (anfangs Normal), der Liste **Gruppe** (Keine Gruppe oder Gruppe 1 bis Gruppe 8) und der Liste **Bus** (Neutral, Bus A oder Bus B). Solange die Ebene in einer Gruppe ist, ist Bus ausgegraut und zeigt den Bus der Gruppe.
- Die Knöpfe **B** für Bypass, **S** für Solo und **Cue**, der den Ton der Ebene auf dem Cue-Ausgang spielt, siehe [Der Cue-Ausgang](#video/sound-outputs).
- **Audio-Reaktivität**, siehe [Auf Musik reagieren](#layers/layer-mods).
- **Effekte**, die Effekt-Slots der Ebene, siehe [Das Effekt-Rack einer Ebene](#layers/layer-effects).
- **Transformation**, siehe [Bilder verschieben, skalieren und drehen](#layers/transform).

Audio-Reaktivität und Effekte sind offen, wenn du das Fenster zum ersten Mal siehst, Transformation ist zugeklappt. Geschwindigkeit, Skalierung, die Farben und die Farbkorrektur einer Ebene stehen nicht hier, sie sind im [Clip-Fenster](#clip-window/look). Der Fader M, der Übergang und die anderen Regler der Leiste stehen unter [Die Ebenenleiste neben dem Raster](#clip-grid/layer-row).

## Deckkraft und Mischmodus {#opacity-blend}

Deckkraft blendet die Ebene von unsichtbar bis voll sichtbar ein. Du stellst sie mit dem Regler Deckkraft im Fenster Ebene oder mit dem Fader V in der Ebenenleiste ein, es ist derselbe Wert. Der Fader M der Leiste multipliziert sie. Eine Ebene bei null wird gar nicht gezeichnet, eine verborgene Ebene kostet also nichts.

Der Mischmodus bestimmt, wie sich die Ebene mit dem Bild darunter mischt. Du wählst ihn im Fenster Ebene und in der Ebenenleiste. Die Menüs zeigen die üblichen Modi zuerst und den Rest unter Weitere Blend-Modi. Das sind alle 24, in Klammern steht der englische Name:

| Modus | Was er macht |
| --- | --- |
| Normal | Die Ebene deckt das Bild darunter ab, entsprechend ihrer Deckkraft |
| Addieren (Add) | Addiert das Licht beider, ein Leuchten, das nie dunkler wird |
| Aufhellen (Screen) | Hellt auf wie zwei Projektoren auf derselben Leinwand |
| Multiplizieren (Multiply) | Dunkelt ab, Schwarz bleibt Schwarz, Weiß ändert nichts |
| Subtrahieren (Subtract) | Zieht die Helligkeit der Ebene vom Bild darunter ab |
| Differenz (Difference) | Zeigt, wie stark sich die beiden Bilder unterscheiden, gut für Konturen |
| Ausschluss (Exclusion) | Eine weichere Differenz mit weniger Kontrast |
| Überlagern (Overlay) | Verstärkt den Kontrast des Bildes darunter, die Ebene dient als Muster |
| Weiches Licht (Soft Light) | Eine sanfte Version von Überlagern |
| Hartes Licht (Hard Light) | Eine kräftige Version von Überlagern |
| Heller (Lighten) | Behält an jeder Stelle das hellere von beiden |
| Dunkler (Darken) | Behält an jeder Stelle das dunklere von beiden |
| Abwedeln (Color Dodge) | Hellt das Bild darunter stark auf, wo die Ebene hell ist |
| Linear nachbelichten (Linear Burn) | Dunkelt das Bild darunter stark ab, wo die Ebene dunkel ist |
| Farbig nachbelichten (Color Burn) | Dunkelt das Bild darunter stark ab, wo die Ebene dunkel ist, mit mehr Kontrast als Linear nachbelichten |
| Differenz I (Difference I) | Die umgekehrte Differenz: Wo sich die Bilder gleichen, wird es hell |
| Ausschneiden (Cut) | Ein harter Wechsel: Über halber Deckkraft deckt die Ebene das Bild darunter, darunter ist sie weg |
| Luma-Key (Luma Key) | Die Deckkraft ist eine Schwelle: Teile der Ebene, die heller sind, erscheinen voll, dunklere fallen weg |
| Luma-Key I (Luma Key I) | Wie Luma-Key, nur umgekehrt: Dunkle Teile erscheinen, helle fallen weg |
| Luma als Alpha (Luma is Alpha) | Die Helligkeit der Ebene wird zu ihrer Durchsichtigkeit, Schwarz ist durchsichtig, Weiß deckt |
| Verschieben (Displace) | Verschiebt das Bild darunter zur Seite, je nach Helligkeit der Ebene, statt sie einzumischen |
| 50-Maske (50 Mask) | Die erste Hälfte der Deckkraft nutzt die Helligkeit der Ebene als Maske für das Bild darunter, die zweite Hälfte blendet die Ebene selbst ein |
| RGB | Tauscht beim Hochziehen der Deckkraft erst den Rot-, dann den Grün-, dann den Blaukanal der Ebene ein |
| Video Bumper | Schattiert das Bild darunter mit der Helligkeit der Ebene, als wäre sie ein Relief |

> Tipp: Schwarz zählt bei Addieren und Aufhellen als nichts. Ein heller Clip auf schwarzem Grund zeigt mit Addieren nur seine hellen Teile, und genau das willst du bei den meisten Neon-Looks.

- Auch jede Gruppe, der Master und jeder Effekt in einem Slot hat eine Liste Mischen und einen Regler Deckkraft.
- Ein Clip kann seinen eigenen Mischmodus mitbringen, siehe [Clip-Mischung](#clip-window/clip-mixing).
- Ein Mischmodus wirkt innerhalb des Busses oder der Gruppe der Ebene, siehe [Busse, Gruppen und der Crossfader](#layers/crossfader-mixer).

## Die Ebenen darunter maskieren {#layer-mask}

Ebenen darunter maskieren im Rechtsklick-Menü einer Ebene macht aus der Ebene eine Maske. Die Ebene selbst ist nicht zu sehen. Seine Helligkeit stanzt das Bild von allem darunter aus: Wo die Maske weiß ist, bleiben die Ebenen darunter, wo sie schwarz ist, werden sie schwarz, und Grau dunkelt sie ab. Ein Text-Clip, eine Form aus dem Clip Creator oder ein Schwarzweiß-Video sind gute Masken.

- Die Ebenen über der Maske bleiben unberührt, du kannst also einen Rahmen oder ein Logo über das ausgestanzte Bild legen.
- Die Deckkraft der Masken-Ebene bestimmt, wie stark sie stanzt: Bei null wird nichts ausgestanzt.
- Die Effekte der Masken-Ebene verändern die Maske, ein Weichzeichner gibt ihr zum Beispiel weiche Kanten.
- Solange der Schalter an ist, wird der Mischmodus der Ebene nicht benutzt. Schalt sie aus, und die Ebene wird wieder mit ihrem Mischmodus gezeichnet.

Nur die Ebene darunter maskieren im selben Menü stanzt nur die Ebene direkt unter der Masken-Ebene aus. Diese Ebene wird dort durchsichtig, wo die Maske dunkel ist, und behält ihre eigene Deckkraft und ihren Mischmodus, und die Ebenen weiter unten bleiben, wie sie sind, und scheinen durch. So kannst du ein Video in die Form eines Textes stanzen und den Hintergrund darunter behalten. Auf Ebene 1, der untersten Ebene, ist der Eintrag grau, weil darunter nichts zum Ausstanzen liegt.

Der Schalter wird mit der Komposition gespeichert. Eine Komposition ohne Maske wird wie bisher gespeichert. Ein Programm vor 0.123 kennt Nur die Ebene darunter maskieren nicht und zeichnet eine solche Ebene als normalen Ebenen.

## Bypass, Solo und Stopp {#bypass-solo}

Bypass überspringt eine Ebene, als wäre sie nicht da, samt allen Effekten, und behält ihren Clip. Solo zeigt nur die Ebenen mit Solo, und du kannst mehr als einen auf Solo setzen. Stopp nimmt den laufenden Clip von der Ebene. Bypass und Solo sind die Knöpfe **B** und **S** im Fenster Ebene und in der Ebenenleiste, Stopp ist der Knopf **X** in der Leiste. Alle drei sind auch per OSC und MIDI erreichbar.

## Busse, Gruppen und der Crossfader {#crossfader-mixer}

Anfangs liegen alle Ebenen in einem Stapel, und du siehst sie alle. Willst du zwei Seiten gegeneinander spielen, leg Ebenen auf einen Bus. Willst du mehrere Ebenen wie eine behandeln, steck sie in eine Gruppe. Nichts ändert sich, bis du eins davon benutzt.

### Zwei Seiten mit dem Crossfader {#crossfader-two-sides}

1. Wähl eine Ebene und stell sie im Fenster Ebene auf Bus A, oder drück A in ihrer Ebenenleiste.
2. Leg eine andere Ebene auf Bus B.
3. Beweg den Crossfader im Block Komp der Ebenenleiste oder im Master-Fenster, Bereich Mixer. Ganz links siehst du nur A, ganz rechts nur B.

Ebenen auf Neutral berührt der Crossfader nicht, sie liegen über der Mischung, zum Beispiel ein Logo. Mit dem Haken Neutrale Ebenen unter A und B im Bereich Mixer liegen sie stattdessen darunter. Der Haken Monitor im selben Bereich zeigt kleine Bilder von A, B und der Mischung. Sie werden nur gezeichnet, solange er an ist.

Die Kurve bestimmt, wie stark A und B unterwegs sind. Mit x als Position des Crossfaders von 0 (A) bis 1 (B):

| Kurve | Anteil von A | Anteil von B | Gut für |
| --- | --- | --- | --- |
| Linear | 1 - x | x | Die Summe bleibt 1 |
| Konstante Leistung | cos(x pi/2) | sin(x pi/2) | Kein Loch in der Mitte, wenn A und B verschiedene Bilder sind |
| Beide in der Mitte | min(1, 2 (1 - x)) | min(1, 2 x) | In der Mitte beide voll, eine Seite geht weg, wenn sich der Fader entfernt |
| Harter Schnitt | 1 unter 0,5, sonst 0 | 0 unter 0,5, sonst 1 | Ein Umschalten in der Mitte |

Im Menü des Blocks Komp, Crossfader, steht die Wahl Wie A und B gemischt werden. Überblenden ist der normale Weg. Mit einem der Mischmodi liegt B über A, und der Crossfader stellt ein, wie stark.

### Mehrere Ebenen wie eine {#layer-group-use}

Wähl für eine Ebene im Fenster Ebene Gruppe 1 bis Gruppe 8. Im Master-Fenster, Bereich Gruppen, hat jede Gruppe einen Bus, eine Deckkraft, einen Mischmodus, einen Bypass-Schalter und eigene Effekt-Slots. Diese Effekte wirken auf die Ebenen der Gruppe zusammen, nicht auf die Ebenen außerhalb. Eine Ebene in einer Gruppe übernimmt den Bus der Gruppe, und die Gruppe wird dort gezeichnet, wo ihre erste Ebene liegt. Mehr zu Solo, Tempo und Spalten einer Gruppe steht unter [Ebenen-Gruppen](#clip-grid/groups-four).

### Gut zu wissen {#crossfader-notes}

- Ein Mischmodus wirkt innerhalb des Busses oder der Gruppe der Ebene. Leg eine Ebene mit Multiplizieren auf denselben Bus wie die Ebenen, auf die sie wirken soll.
- Der Crossfader ändert den Deck-Übergang nicht. Ein Deck blendet wie immer ins nächste, und solange das läuft, werden die Busse und Gruppen beider Decks benutzt.
- Position und Kurve sind in jedem Deck gleich, die Gruppen gehören zum Deck.
- Das Bild eines Busses ist durchsichtig, wo keine Ebene gezeichnet wurde. Eine Ebene allein auf ihrem Bus sieht also genauso aus wie in der einfachen Mischung.
- Crossfader, Crossfader auf A und Crossfader auf B stehen wie jedes andere Ziel in der Liste unter Einstellungen, Steuerung. Du kannst sie also auf einen Controller legen.

## Die Tasten A, - und B {#crossfader-buttons}

Die Tasten A, - und B am Crossfader schieben ihn auf A, in die Mitte oder auf B. Wie sie das tun, stellst du im Rechtsklick-Menü der Komposition ein, Crossfader, unter Die Tasten A, - und B. Im selben Menü stehen Zu A, Mitte und Zu B.

| Wahl | Was ein Druck macht |
| --- | --- |
| Springen | Der Crossfader springt sofort zur Taste. |
| Springen und zurück | Der Crossfader bleibt bei der Taste, solange du sie hältst, und geht beim Loslassen dorthin zurück, wo er war. Gut für ein kurzes Aufblitzen der anderen Seite. |
| Sprung, zweiter Klick geht zurück | Der erste Klick springt zur Taste. Ein zweiter Klick auf dieselbe Taste geht dorthin zurück, wo der Crossfader war. |
| Ausblenden | Der Crossfader gleitet in der Blendzeit zur Taste, 0,05 bis 30 Sekunden, anfangs 1 Sekunde. Bewegst du ihn von Hand, hört das Gleiten auf. |

`Strg+Umschalt+Pfeil links`, `Strg+Umschalt+Pfeil runter` und `Strg+Umschalt+Pfeil rechts` drücken A, - und B von der Tastatur aus und folgen derselben Wahl. Wahl und Blendzeit werden mit der Komposition gespeichert.

## Der Ebenen-Übergang {#layer-transition}

Eine Ebene kann von ihrem alten Clip in den neuen überblenden, wenn der Clip wechselt. Das ist der Ebenen-Übergang, und er ist nicht der Deck-Übergang.

1. Klick mit rechts auf den Block der Ebene in der Ebenenleiste und öffne Übergang.
2. Wähl Aus, einen der 20 Übergangstypen der Decks oder Zufälliger Übergang, der bei jedem Clip-Wechsel einen auslost.
3. Stell die Dauer ein, von 0 bis 60 Sekunden. Bei 0 wechselt der Clip sofort.

Über 0 blendet das letzte Bild der Ebene, nach ihren Effekten aufgenommen, mit dem gewählten Typ in den neuen Clip, so wie ein Deck in das nächste überblendet. Mit Autopilot startet den nächsten Clip früher im selben Menü beginnt der nächste Clip eine Übergangsdauer vor dem Ende des laufenden.

Solange eine Ebene eine Dauer über 0 hat, hält sie für die Überblendung zwei zusätzliche Bilder in der Größe der Komposition und gibt sie nach 300 Bildern ohne Überblendung wieder frei. Eine Ebene mit Dauer 0 hält nichts und kostet keinen Durchlauf. Der Übergang wird mit der Ebene gespeichert, Presets, Decks und Shows tragen ihn also mit. Seine Dauer kannst du über MIDI, OSC und die anderen Steuerungen als `layer/N/transition-time` spielen. Die Typen sind unter [Decks und Übergänge](#decks/transitions) erklärt.

## Das Effekt-Rack einer Ebene {#layer-effects}

Jede Ebene hat ihre eigene Kette von Effekten. Sie beginnt mit vier Slots und wächst mit dem Knopf + Effekt-Slot auf bis zu 32. Die Slots wirken von oben nach unten auf das Bild der Ebene, nach ihrer Clip-Transformation und ihrer Ebenen-Transformation.

- In jedem Slot wählst du einen Effekt. Er hat eigene Regler, eine Deckkraft, eine Liste Mischen und eine Zeile für die Reaktion auf die Musik.
- **B** umgeht einen Effekt, **X** leert den Slot. Zieh einen Slot auf einen anderen, um die Reihenfolge zu ändern.
- Ein Rechtsklick auf die Effekt-Liste bietet Effekt kopieren, Effekt einfügen, Nach oben, Nach unten und Diesen Effekt entfernen.
- Behält einer der Effekte sein letztes Bild (ein Rückkopplungs-Effekt), zeigt das Rack den Haken Rückkopplung einfrieren und den Knopf Rückkopplung zurücksetzen. Sie wirken auf alle Rückkopplungs-Effekte, nicht nur auf diese Ebene.

Der Master und die Gruppen haben dasselbe Rack. Die Regler, die Reaktion auf die Musik und die einzelnen Effekte stehen unter [Effekte](#effects), die Zwischenablage unter [Kopieren, einfügen und die Reihenfolge ändern](#presets/clipboard).

## Effekte auf andere Ebenen {#effects-to-layers}

Das Rechtsklick-Menü einer Ebene hat Effekte auf andere Ebenen. Damit wandern Effektketten zwischen Ebenen, ohne die Clips anzufassen.

- **Diese Effekte auf alle Ebenen kopieren.** Jede Ebene bekommt dieselben Effekte mit denselben Werten wie diese Ebene. Die Effekte, die die anderen Ebenen vorher hatten, werden ersetzt.
- **Nur die Effekte hier einfügen.** Nach Kopieren auf einer Ebene nimmt das nur die Effekte der kopierten Ebene. Die Clips dieser Ebene bleiben.
- **Nur die Effekte in alle Ebenen einfügen.** Dasselbe für alle Ebenen auf einmal.

Jeder davon ist ein Schritt für Rückgängig. Liegt statt einer Ebene eine Zelle oder ein Effekt in der Zwischenablage, sind die beiden Einfügen-Punkte ausgegraut.

## Bilder verschieben, skalieren und drehen {#transform}

Jeder Clip, jede Ebene, jede Gruppe und der Master lassen sich verschieben, skalieren und drehen. Solange du das nicht benutzt, ändert sich nichts.

| Was du bewegst | Wo du es findest |
| --- | --- |
| Einen Clip | Clip-Fenster, Clip-Transformation. Sie gehört zur gewählten Zelle |
| Eine ganze Ebene, nach ihrem Clip | Fenster Ebene, Transformation |
| Eine Gruppe | Master-Fenster, Gruppen, der Abschnitt Transformation der Gruppe |
| Das ganze Bild | Master-Fenster, Transformation |

Die Werte sind überall dieselben:

| Wert | Bereich |
| --- | --- |
| Position X und Y | Minus 200 bis 200 Prozent des Bildes. Positives Y geht nach oben |
| Skalierung | 0,05 bis 8, mit Skalierung koppeln für gleiche Proportionen |
| Drehung | Minus 360 bis 360 Grad |
| Anker | 0 bis 1, der Punkt, um den sich das Bild dreht und skaliert. 0,5 ist die Mitte |

Ein Rechtsklick auf einen Regler setzt ihn zurück, Transformation zurücksetzen setzt alle zurück. Zuerst kommt die Clip-Transformation, dann die Ebenen-Transformation, dann die Effekte der Ebene. Eine Gruppe und der Master machen es genauso vor ihren eigenen Effekten.

### Mit der Maus {#transform-mouse}

Im Vorschau-Fenster schaltet das Feld neben der Beschriftung ein Gizmo für den Clip oder die Ebene ein. Zieh im Rahmen zum Verschieben, an einer Ecke zum Skalieren und am runden Griff zum Drehen (Umschalt rastet auf 15 Grad ein). Am grünen Kreis verschiebst du den Anker. Ein Doppelklick setzt alles zurück.

### Anpassung {#transform-fit}

Nur die Clip-Transformation hat eine Anpassung. Sie bestimmt, wie ein Bild, ein Video oder ein Eingang in die Ausgabe passt:

- **Einpassen** zeigt das ganze Bild.
- **Füllen** deckt alles ab und schneidet zu.
- **Strecken** ignoriert die Proportionen.
- **Originalgröße** zeigt die Pixel eins zu eins.

Ein Shader-Clip wird in der Größe der Ausgabe gezeichnet, bei ihm sehen alle vier gleich aus.

### Transformation als Effekt {#transform-effects}

Drei Effekte bewegen das Bild an ihrer Stelle der Kette:

- **Transform** bewegt es genau dort, zum Beispiel vor einem Rückkopplungs-Effekt oder nach einem Farb-Effekt.
- **Slice Transform** setzt das Bild in eine Slice einer Ausgabe, mit der Anpassung des Effekts und zugeschnitten von der Maske der Slice. Der Effekt findet die Slice über eine Nummer, die sich nie ändert. Er funktioniert also weiter, wenn du Slices verschiebst, umbenennst oder umsortierst. Wird die Slice gelöscht, zeigt der Effekt eine Warnung, und das Bild läuft unverändert durch.
- **Smooth Transform** arbeitet wie Transform, aber das Bild gleitet zu neuen Werten, statt zu springen. Gleiten ist die Zeit für den halben Weg: 0 folgt sofort, 1 sind vier Sekunden. Es zählt echte Sekunden, sieht also bei 30 und 144 Bildern pro Sekunde gleich aus, und es bleibt stehen, solange die Show pausiert. Anker und Anpassung werden nicht geglättet.

Jede Transformation, die nicht neutral ist, kostet einen weiteren Bilddurchlauf, etwa so viel wie ein einfacher Effekt. Starke Verkleinerungen können rau aussehen. Für die Werte gibt es keine MIDI- oder OSC-Ziele und keine Reaktion auf Ton.

## Auf Musik reagieren {#layer-mods}

Das Fenster Ebene hat unter Audio-Reaktivität zwei Modulations-Slots. Ein Slot nimmt eine Quelle (ein Frequenzband der Musik, ein Makro, einen LFO, den Beat), ein Ziel (Deckkraft, Skalierung, Geschwindigkeit, Farbton, Helligkeit oder Sättigung) und eine Stärke. [Audio und Musik](#audio) und [Makros, LFOs und das Beat-Raster](#modulation) erklären die Quellen.

Die Quelle steht anfangs auf Aus, dann tut der Slot nichts. Die Stärke geht von 0 bis 1 und startet bei 0,5. Die beiden Slots wirken auf die Ebene, zu der sie gehören, jede Ebene kann also auf ihre eigene Weise reagieren. Der Master hat zwei Slots derselben Art mit den Zielen Pegel, Farbton, Helligkeit und Sättigung, siehe [Reaktionen, Makros und LFOs](#master/master-react). Auch jeder Effekt in einem Slot hat seine eigene Reaktion auf die Musik, siehe [Auf die Musik reagieren](#effects/effect-react).

## Grenzen und Kosten {#layer-limits}

- Ein Deck hat bis zu 16 Ebenen und 8 Gruppen. Eine Ebene ist höchstens in einer Gruppe, und eine Gruppe kann keine andere enthalten.
- Der Crossfader ist global, und die Gruppen gehören zum Deck. Decks haben kein eigenes A und B.
- Der Netzwerk-Sync sendet die Position des Crossfaders, aber nicht den Bus oder die Gruppe einer Ebene. Ein Follower muss dieselbe Show laden, um dieselben Busse zu haben, siehe [Show-Sync und Timecode](#sync).
- Ein Bus, eine Gruppe und ein Ebenen-Übergang brauchen je zusätzliche Bilder in der Größe der Komposition. Sie werden angelegt, wenn du sie zum ersten Mal benutzt, und nach 300 Bildern ohne Benutzung wieder freigegeben.
- Gemessen ohne Grafikkarte, nur mit dem Prozessor, bei 960 x 540 und vier Ebenen: 23,4 ms ohne Busse, 29,7 ms mit zwei Ebenen auf A und zwei auf B, 37,9 ms mit zwei Gruppen aus je zwei Ebenen. Die Zahlen zeigen das Verhältnis, nicht wie lange deine Grafikkarte braucht.

# Das Clip-Fenster {#clip-window}

Im Clip-Fenster richtest du einen Clip in einer Zelle ein: wie er platziert ist, wie und wann er startet, was danach folgt und welche Farben und welchen Look die Ebene hat. Manche Clips bringen eigene Regler mit.

Dazu passen: [Das Clip-Raster](#clip-grid), [Video- und Bild-Clips](#video), [Text, Partikel und Effektketten](#generators) und [Effekte](#effects).

## Der gewählte Clip {#selected-clip}

Das Clip-Fenster zeigt den Clip der gewählten Zelle. Ist die Zelle leer, aber die Ebene spielt etwas, zeigt es, was die Ebene spielt. Ist kein Clip gewählt, bittet dich das Fenster, einen im Deck zu wählen oder einen Clip in der Bibliothek anzuklicken.

Oben siehst du ein Bild des Clips und seinen Namen. Darunter stehen der Ort der Zelle, zum Beispiel Ebene 2, Spalte 5, und die Art des Clips in der Akzentfarbe, zum Beispiel Videodatei, Bilddatei, Shader-Datei, 3D-Szene, Text-Clip, NDI-Eingang oder Kamera oder Capture-Karte. Ein Shader mit mehreren Durchläufen zeigt auch die Zahl seiner Puffer, und ein Shader, der Alpha schreibt, zeigt Alpha-Ausgabe.

![Das Clip-Fenster mit Geschwindigkeit, Skalierung, Farben und Farbkorrektur](clip-window.webp)

## Was das Fenster zeigt {#clip-order}

Das Fenster ist eine Spalte aus Bereichen. Welche du siehst, hängt von der Art des Clips ab. Von oben nach unten:

| Teil | Zu sehen bei |
| --- | --- |
| Video oder Bild, mit den Angaben zur Datei | Video- und Bilddateien |
| Wiedergabe | Videodateien |
| Clip-Transformation | jedem Clip |
| Clip-Effekte | jedem Clip, siehe [Effekte eines einzelnen Clips](#clip-window/clip-effects) |
| Transport und Clip-Mischung | jedem Clip |
| Beat-Schleife | dem Clip, der gerade spielt |
| Folgeaktion, Ebenen-Autopilot und Spalten-Autopilot | jedem Clip |
| Bearbeiten... und Ordner öffnen | Text- und Partikel-Clips |
| Ein Hinweis, dass die Datei fehlt | einem Clip, dessen Datei weg ist |
| Shader-Meldungen und Shader-Regler | Shader-Dateien |
| Spout-Eingang, NDI-Eingang, Kamera oder Capture-Karte, Netzwerk-Stream-Eingang, Plugin-Quelle | den passenden Live-Quellen |
| Kamera, Glas und Gemeinsame 3D-Welt | 3D-Modellen und 3D-Szenen |
| Look, Farbe und Farbkorrektur | jedem Clip |

Einiges davon gehört zur Zelle, einiges zur Ebene. Das ist wichtig, wenn du Dinge kopierst oder ersetzt.

- **Die Zelle** behält Wiedergabe (mit den Werten der Shader-Regler), Clip-Transformation, Transport und Folgeaktion. Derselbe Clip in zwei Zellen kann verschiedene Werte haben. Ein anderer Clip in der Zelle setzt sie auf die Standardwerte zurück. Wie du die Einstellungen mitnimmst, steht unter [Das Raster füllen](#clip-grid/filling).
- **Die Ebene** behält Ebenen-Autopilot, Kamera, Gemeinsame 3D-Welt, Look, Farbe und Farbkorrektur. Sie bleiben, wenn du den Clip auf dieser Ebene wechselst. Der Zufallswert gehört zur ganzen Komposition.

## Clip-Transformation {#clip-transform}

Die Clip-Transformation verschiebt, skaliert und dreht das Bild dieses Clips, bevor etwas anderes damit passiert. Die Reihenfolge ist die Clip-Transformation, dann die Ebenen-Transformation, dann die Effekte der Ebene.

- **Position X** und **Position Y** gehen von minus 200 bis 200 Prozent der Bildgröße. Ein positives Y bewegt nach oben. Ein Rechtsklick auf den Regler setzt ihn auf 0 zurück.
- **Skalierung** geht von 0,05 bis 8 und startet bei 1. Solange **Skalierung koppeln** angehakt ist, skaliert ein Regler beide Richtungen. Nimm den Haken weg, um Skalierung X und Skalierung Y zu bekommen. Der Haken ist eine Einstellung des Programmfensters und nicht des Clips.
- **Drehung** geht von minus 360 bis 360 Grad. **Drehung X** und **Drehung Y** (ebenfalls minus 360 bis 360) kippen das Bild nach hinten und drehen es zur Seite, mit Perspektive, als stünde es auf einer Karte im Raum. Ein Rechtsklick auf einen Regler setzt ihn auf 0 zurück.
- **Anker X** und **Anker Y** gehen von 0 bis 1 und starten bei 0,5, der Mitte. Um diesen Punkt dreht und skaliert sich das Bild.
- **Anpassung** legt fest, wie der Clip in die Ausgabe eingepasst wird: Originalgröße, Einpassen, Füllen oder Strecken. Einpassen ist der Standard. Ein Shader-Clip wird in der Größe der Ausgabe gezeichnet, die vier Modi sehen für ihn also gleich aus.
- **Transformation zurücksetzen** setzt alles zurück, auch die Anpassung.

Die Auswahl im Vorschaufenster neben der Beschriftung schaltet ein Gizmo ein: Gizmo aus, Clip-Gizmo oder Ebenen-Gizmo. Mit dem Clip-Gizmo ziehst du das Bild, seine Ecken, den runden Griff und den Anker direkt. Mehr zu Transformationen, zum Effekt Slice Transform und zu Smooth Transform steht unter [Bilder verschieben, skalieren und drehen](#layers/transform).

## Folgeaktionen und Transport {#clip-transport}

Unter Transport legt das Clip-Fenster fest, wie der gewählte Clip gestartet wird und was danach passiert.

- **Auslösemodus.** Normal startet den Clip bei jedem Klick. Umschalter stoppt ihn mit dem nächsten Klick auf denselben Clip. Piano spielt ihn nur, solange du das Pad, die Taste oder die Maustaste hältst; ein MIDI Note Off oder ein OSC-Wert unter 0,5 zählt als Loslassen. Die Web-Oberfläche und Cues starten einen Clip nur.
- **Startverhalten.** Neustart spielt den Clip bei jedem Trigger ab dem In-Punkt. Fortsetzen lässt einen Clip in Ruhe, der schon auf der Ebene läuft. Weiterspielen macht dort weiter, wo der Clip war, als ein anderer Clip der Ebene übernommen hat, und Weiterspielen wie im Hintergrund macht dort weiter, wo er wäre, wenn er im Hintergrund weitergelaufen wäre. Beide lassen einen Clip, der schon läuft, ebenfalls in Ruhe.
- **Quantisierung.** Wie im Deck nimmt das Raster, das du im Trigger-Fenster gewählt hast. Mit Beat, Takt oder 2 bis 32 Takte wartet nur dieser Clip auf dieses Raster. Aus startet ihn sofort, auch wenn das Deck auf den Takt wartet. Siehe [Auf den Takt starten](#clip-grid/quantize).
- **Spalten-Trigger ignorieren.** Der Clip bleibt bei einem Spalten-Trigger draußen. Ein Klick auf den Clip selbst startet ihn trotzdem.
- **Spielt auf.** Eigene Ebene spielt den Clip dort, wo er liegt. Ausgewählte Ebene und Erste freie Ebene legen eine Kopie in eine leere Zelle dieser Ebene, solange er spielt, siehe [Wo ein Clip spielt](#show-tools/clip-target).
- **Bleibt auf jedem Deck.** Der Clip bleibt auf jedem Deck in seiner Zelle, auf dem diese leer ist, und spielt beim Deckwechsel weiter. Gut für ein Logo.
- **Deckkraft und Bypass der Quelle folgen.** Nur bei den Routing-Clips der Bibliothek. Aus zeigt das Bild einer Ebene oder Gruppe auch dann, wenn sie ausgeblendet oder überbrückt ist. An lässt es mit ihr verblassen.

### Was danach kommt {#clip-follow}

Unter Folgeaktion legst du fest, was die Ebene als Nächstes spielt und wann.

| Einstellung | Auswahl |
| --- | --- |
| Danach spielen | Wie die Ebene, Nichts tun, Nächster Clip, Vorheriger Clip, Zufälliger Clip, Mischen, jeder Clip einmal, Erster Clip, Letzter Clip oder Clip-Nummer (eine Spalte) |
| Nach | Ende des Clips, Beats (1 bis 128) oder Clip-Frames (1 bis 512) |
| Wiederholungen | 1 bis 64. So oft läuft die Zeit ab, bevor die Aktion auslöst |

- Leere Zellen werden übersprungen.
- Ein Ende des Clips gibt es nur bei Videoclips, weil andere Clips nie fertig werden. Gemeint ist ein voller Durchlauf zwischen Startpunkt und Endpunkt. Bei Ping-Pong zählt jede Richtung als ein Durchlauf.
- Clip-Frames zählen mit der Bildrate eines Videos und mit 30 pro Sekunde bei anderen Clips.

### Die Ebene von selbst laufen lassen {#clip-autopilot}

Der Ebenen-Autopilot bietet dieselbe Liste für die ganze Ebene. Er gilt für jeden Clip, dessen Folgeaktion auf Wie die Ebene steht. Ein Start von Hand, das Leeren der Ebene oder ein Deckwechsel starten die Zeit neu.

Der Zufallswert ist ein Zahlenfeld unter dem Autopilot. Er wird im Preset gespeichert, derselbe Wert ergibt also nach demselben Start dieselbe Reihenfolge. Transport zurücksetzen erscheint, wenn etwas von den Standardwerten abweicht, und setzt den Transport und die Folgeaktion dieses Clips zurück.

## Clip-Mischung {#clip-mixing}

Der Abschnitt Clip-Mischung ändert, wie die Ebene mischt, solange dieser Clip spielt.

| Einstellung | Was sie macht |
| --- | --- |
| Blendmodus des Clips | Ersetzt den Mischmodus der Ebene. Wie die Ebene behält ihn |
| Übergang des Clips | Der Übergang in diesen Clip |
| Eigene Übergangszeit | Die Länge dieses Übergangs. So kann ein einzelner Clip hart schneiden, während die anderen überblenden |
| Ton dieses Clips stummschalten | Behält das Bild, stoppt den Ton |
| Bild dieses Clips ausblenden | Der Clip und sein Ton laufen weiter, aber das Bild wird nicht in die Ebene gemischt |
| Effekte der Ebene auslassen | Solange dieser Clip spielt, fallen die Effekte seiner Ebene weg. Die Effekte des Clips selbst, der Gruppe und des Masters laufen weiter |
| Kanäle R, G, B, A | Jeder Knopf nimmt Rot, Grün, Blau oder die Transparenz aus dem Clip. Ist A aus, hat der Clip keine durchsichtigen Flächen mehr |
| Alpha-Art | Vormultipliziert oder Gerade. Probier Gerade, wenn weiche Ränder eines Clips einen dunklen oder hellen Saum zeigen |

## Effekte eines einzelnen Clips {#clip-effects}

Ein Clip kann eigene Effekte haben. Sie wandern mit dem Clip und laufen vor seiner Transformation und vor den Effekten der Ebene.

1. Wähl die Zelle und öffne im Clip-Fenster den Bereich Clip-Effekte.
2. Zieh einen Effekt aus der Bibliothek dorthin oder direkt auf die Zelle im Raster.
3. Stell die Regler ein, wie in jedem [Effekt-Slot](#effects/slots).

**Clip-Deckkraft** im selben Bereich blendet nur diesen Clip aus, zusätzlich zur Deckkraft der Ebene. Ein Rechtsklick auf den Regler stellt ihn auf 1 zurück.

## Beat-Schleife {#beat-loop}

Die Beat-Schleife erscheint, solange der gewählte Clip spielt. Sie ist gut für einen Aufbau vor dem Drop.

1. Drück 1/4, 1/2, 1, 2, 4 oder 8. Der Clip wiederholt ab diesem Moment so viele Beats im Takt der Beat-Uhr, solange der Knopf leuchtet.
2. Drück den leuchtenden Knopf noch einmal oder Schleife beenden, um loszulassen.

Mit Aufholen macht der Clip danach dort weiter, wo er ohne die Schleife wäre, er bleibt also im Takt der Musik. Ohne Aufholen geht er ab der Schleife weiter. Ein neuer Clip auf der Ebene, ein Deckwechsel oder das Laden einer Show beendet die Schleife.

## Mischen, jeder Clip einmal {#follow-bag}

Zufall kann denselben Clip zweimal hintereinander wählen und einen Clip lange auslassen. Mischen, jeder Clip einmal spielt jede belegte Zelle der Ebene einmal in gemischter Reihenfolge, und erst wenn alle gespielt haben, mischt es neu. Der Clip, der gerade gespielt hat, ist nie der erste der neuen Runde, an der Nahtstelle wiederholt sich also nichts.

Du findest die Wahl im Ebenen-Autopilot und in den Folgeaktionen. Die Runde gilt pro Ebene, solange das Programm läuft.

## Tempo und Richtung aller Clips {#all-clips-speed}

Klick mit rechts auf die Kompositionszeile und öffne Tempo aller Clips. Die Einstellung wirkt zusätzlich zum Tempo jeder Ebene und Clips, die Clips behalten also ihr Tempo im Verhältnis zueinander.

- **<<** spielt alle Clips rückwärts, **||** hält alle an und **>>** spielt sie wieder vorwärts.
- **Geschwindigkeit** geht von 0 bis zum Vierfachen. Normal setzt sie auf 1 zurück.
- Solange das Tempo nicht normal ist, sagt das der Tooltip der Kompositionszeile, und sie zeigt eine kleine Markierung.

Es wirkt auf Videos, Bildfolgen und jeden Clip, der auf der Uhr der Ebene läuft, etwa Shader, Text und 3D-Szenen. Live-Quellen wie Kameras und NDI werden nicht gebremst. Die Einstellung wird mit der Komposition gespeichert, eine mit normalem Tempo wie bisher.

## Look und Farbe {#look}

Diese Einstellungen gehören zur Ebene. Sie bleiben, wenn du einen anderen Clip auf ihr spielst.

| Bereich | Regler | Was er macht |
| --- | --- | --- |
| Look | Geschwindigkeit | Wie schnell sich der Clip bewegt, 0,1- bis 4-fach |
| Look | Skalierung | Zoomt den Clip, 0,25- bis 4-fach |
| Farbe | A, B und Tauschen | Die zwei Farben, in denen generative Clips gezeichnet werden, anfangs Orange und Cyan |
| Farbe | Regenbogen | Regenbogenfarben statt der beiden |
| Farbe | Palette | Ein fertiges Farbpaar. Ein Klick färbt einen ganzen Look um und schaltet Regenbogen aus |
| Farbe | Durch deine Farben laufen | Lässt A und B im Takt durch deine gespeicherten Farben laufen. Beats pro Farbe legt fest, wie lange jede bleibt, Zwischen Farben überblenden macht den Wechsel weich |
| Farbkorrektur | Farbton, Sättigung, Helligkeit, Kontrast | Farbkorrektur der Ebene. Farbkorrektur zurücksetzen erscheint, sobald etwas geändert ist |

Die Paletten heißen Orange / Cyan, Neon Pink / Blue, Synthwave, Toxic, Ice, Sunset, Acid, Gold, Violet und Mono. Die vier Regler der Farbkorrektur gibt es auch für das ganze Bild, siehe [Das Master-Fenster](#master).

### Pipette und eigene Farben {#own-colours}

Neben jedem Farbfeld in NyrexVJ sitzen zwei kleine Knöpfe:

- **Pipette** nimmt eine Farbe aus dem Fenster. Drück sie, dann klick irgendwohin, zum Beispiel in die Ausgabe-Vorschau. Esc oder ein Rechtsklick bricht ab.
- **Palette** öffnet deine eigenen Farben, bis zu 32, und fünf fertige Reihen: Neon, Feuer, Eis, Pastell und Grau. Ein Klick nimmt eine Farbe.

In der Palette hebt Diese Farbe hinzufügen die aktuelle Farbe auf, und Set hinzufügen übernimmt eine ganze Reihe. Ein Rechtsklick auf eine deiner Farben ersetzt sie durch die aktuelle, entfernt sie, sortiert alle nach Helligkeit oder Farbton oder dreht die Reihenfolge um. Deine Sets hebt deine Farben unter einem Namen auf, bis zu 16 Sets.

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

Schalt Kamerabewegung in 3D-Szenen in den Einstellungen aus, um diese drei Werte zu ignorieren.

Gemeinsame 3D-Welt legt mehrere Ebenen in einen Raum:

1. Wähl in der Liste 3D-Welt auf jeder Ebene, die dazugehört, Welt 1 bis Welt 4. Eigene Szene ist der normale Weg.
2. Platzier die Ebene mit Weltposition X, Y und Z (minus 4 bis 4, in Einheiten der Größe der untersten Ebene), Weltdrehung (minus 180 bis 180 Grad) und Weltgröße (0,1 bis 4).

Die Objekte dieser Ebenen verdecken sich dann dort, wo sie sich überlappen. Die unterste sichtbare Ebene bestimmt Kamera, Lichter und Himmel, die anderen werden relativ dazu platziert. Alle Ebenen einer Welt müssen dieselbe Auflösung haben. Kamera- und Weltwerte gehören zur Ebene und werden mit ihr gespeichert. Mehr dazu steht unter [Gemeinsame 3D-Welten](#creator/shared-worlds).

## Was nicht in diesem Fenster ist {#clip-elsewhere}

Einiges, das nach Clip-Einstellung klingt, liegt woanders:

- Der Ton eines Videos oder Audio-Clips wird im Fenster Zeitleiste, Clip-Ton... gemischt, siehe [Clip-Ton](#video/clip-sound).
- Der optische Fluss, die glattere Bewegung zwischen Videobildern, ist ein Schalter unter Einstellungen, Leistung, siehe [Flüssigere Bewegung mit optischem Fluss](#video/video-flow).
- Deckkraft, Mischmodus, Bus, Gruppe, Bypass, Solo und die Effekte der Ebene sind im Fenster Ebene und in der Ebenenleiste, siehe [Ebenen und Mischmodi](#layers).
- Person Key und Person Cutout sind Effekte, die du in einen Effekt-Slot legst, siehe [Personen im Kamerabild finden](#live-sources/person-detection).
- Die Audio-Reaktion der Ebene steht unter Audio-Reaktivität im Fenster Ebene, siehe [Auf Musik reagieren](#layers/layer-mods).

# Die Bibliothek {#library}

Die Bibliothek ist der Reiter des Browsers, in dem du alles findest, was du abspielen kannst: Clips für die Zellen, Effekte für die Effekt-Slots und die Dateien, die deine eigenen Szenen nutzen. Du durchsuchst und filterst sie, markierst Favoriten, versiehst Clips mit Tags und ersetzt einen Clip in allen Zellen auf einmal.

Dazu passen: [Das Clip-Raster](#clip-grid), [Video- und Bild-Clips](#video), [Eigene Clips und 3D-Szenen](#own-content) und [Show auf einen anderen PC bringen](#move-show).

## Clips, Effekte und Dateien {#library-modes}

Die drei Knöpfe oben im Reiter Bibliothek wechseln die Ansicht:

- **Clips** listet alles auf, was du in eine Zelle legen kannst.
- **Effekte** listet alles auf, was du in einen Effekt-Slot legen kannst.
- **Dateien** zeigt die Dateien, die deine eigenen Szenen nutzen können.

Das Suchfeld daneben findet Einträge über ihren Namen, in der Ansicht Clips auch über Tags. Halt den Zeiger über das Feld, um einen Hinweis zu den Suchwörtern zu sehen. Eine Zeile unten sagt, wie viele Einträge gezeigt werden, zum Beispiel 12 / 162 Clips.

![Der Reiter Bibliothek in der Ansicht Clips](library.webp)

## Clips filtern {#filters}

In der Ansicht Clips grenzt eine Reihe von 12 Filter-Knöpfen die Liste ein: Alle, 2D, 3D, Modelle, Szenen, Spout, Medien, Shader, Live, Generatoren, Favoriten und Routing. Die Reihe bricht um, wenn der Reiter schmal ist. Das Suchfeld arbeitet zusätzlich zum Filter, ein Filter und ein Suchwort zusammen zeigen also nur Clips, die zu beidem passen.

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

Audiodateien aus dem Medien-Ordner erscheinen in Alle und 2D, und in Favoriten, wenn du sie markiert hast. Medien zeigt nur Bilder und Videos.

## Was eine Kachel zeigt {#library-tiles}

Jeder Clip ist eine Kachel mit seinem Bild und seinem Namen. Es sind so viele Kacheln pro Zeile, wie in den Reiter passen. Auf der Kachel siehst du vielleicht:

- Eine kleine Markierung **neu** neben dem Namen, oder bei langem Namen in einer Ecke, bei Clips, die mit der aktuellen Version gekommen sind. Sie verschwindet mit der nächsten Nebenversion.
- Ein **Abzeichen** oben rechts, das die Art nennt: Spout, NDI, Kamera, Plugin, Stream, Audio, Video, Bild, Text, Partikel, Routing oder Rückkopplung, oder 3D bei 3D-Clips.
- Eine kleine **Raute** oben links bei einem Favoriten.
- Ein rotes Band **Datei fehlt**, wenn der Clip einen Pfad hat, die Datei aber weg ist.
- Einen blauen Rahmen, wenn die Kachel zu einer Auswahl gehört, siehe [Mehrere Clips auswählen](#library/library-select).

Halt den Zeiger einen Moment über eine Kachel, dann siehst du einen Tooltip mit dem Namen, den Tags, den Angaben zur Datei oder Szene (Größe, Bildrate, Dauer, Codec) und vier Erinnerungen: Ein Klick legt den Clip in die gewählte Zelle und spielt ihn ab, Strg+Klick oder Umschalt+Klick wählt mehrere Clips aus, du kannst ihn in eine beliebige Zelle oder Spalte ziehen, und ein Rechtsklick bietet mehr.

## Einen Clip benutzen {#using-clips}

Ein Klick auf einen Clip legt ihn in die gewählte Zelle und spielt ihn ab. Dieser Start ist immer sofort: das Start-Raster des Trigger-Fensters hält ihn nicht zurück, denn du wolltest den Clip ausdrücklich jetzt. Du kannst ihn auch auf eine beliebige Zelle ziehen oder auf einen Spaltenkopf, um ihn in die gewählte Ebene dieser Spalte zu legen. Eine Zelle, die auf diese Weise einen anderen Clip bekommt, startet mit den Standardwerten für Wiedergabe, Transport und Transformation.

Ein Rechtsklick auf eine Kachel öffnet ein Menü:

- **In die gewählte Zelle legen** nennt die Zelle, zum Beispiel Ebene 2, Spalte 5.
- **In die nächste freie Zelle legen von** listet die Ebenen von oben nach unten und nimmt die erste leere Zelle dieser Ebene von links. Hat die Ebene keine freie Zelle, bekommst du eine Meldung.
- **Zu Favoriten hinzufügen** oder **Aus Favoriten entfernen**, **Tags bearbeiten** und **Diesen Clip überall ersetzen**, unten beschrieben.
- **Im Clip Creator bearbeiten** bei Szenen, die du selbst gemacht hast.

## Favoriten und Tags {#favorites-tags}

Klick mit rechts auf einen Clip und wähl Zu Favoriten hinzufügen. Favoriten zeigen eine kleine Raute in der Liste und stehen alle im Filter Favoriten. Für eigene Wörter wähl Tags bearbeiten:

1. Tipp im Feld Neuer Tag ein Wort ein, zum Beispiel `intro` oder `rot`, und drück `Eingabe` oder den Knopf daneben.
2. Oder klick ein Wort unter Tags in deiner Bibliothek an. Dort stehen bis zu 16 Tags, die andere Clips schon benutzen.
3. Klick auf einen Tag des Clips, um ihn zu entfernen.

Ein Clip hat bis zu 8 Tags mit bis zu 24 Zeichen. Sie werden in Kleinbuchstaben gespeichert, Leerzeichen werden zu Bindestrichen, und ein `#` am Anfang, Anführungszeichen und Backslashes fallen weg. Aus `Rotes Glühen` wird also `rotes-glühen`.

Das Suchfeld kennt die Tags:

| Du tippst | Es findet |
| --- | --- |
| `rot glow` | Clips, bei denen jedes Wort Teil des Namens oder eines Tags ist. Groß- und Kleinschreibung spielt keine Rolle |
| `tag:rot` | Clips mit einem Tag, der mit `rot` anfängt |
| `is:fav` oder `is:favorite` | Nur Favoriten |
| `is:fav tag:intro glow` | Alles davon zusammen |

Favoriten und Tags stehen in `library_meta.json` im Datenordner und nicht in Presets, für höchstens 4.096 Clips. Sie gehören zum Namen des Clips, eine umbenannte Datei fängt also ohne sie an. Eine Datei, die sich nicht lesen lässt, bleibt als `library_meta.json.damaged` erhalten, und du fängst mit einer leeren Liste an.

## Mehrere Clips auswählen {#library-select}

Strg+Klick fügt in der Bibliothek einen Clip hinzu oder nimmt ihn heraus, Umschalt+Klick wählt den Bereich ab dem zuletzt angeklickten Clip, in der Reihenfolge der Liste, wie sie gerade gefiltert ist. Gewählte Kacheln bekommen einen blauen Rahmen. Eine Leiste unter der Liste sagt, wie viele Clips gewählt sind, zum Beispiel 3 Clips ausgewählt, und bietet diese Knöpfe:

- **Als Favorit markieren** und **Favorit entfernen** für alle gewählten Clips.
- **Auswahl aufheben**.
- Ein Feld **Tag** mit dem Knopf **Tag allen hinzufügen**. Eine Meldung sagt, wie viele Clips ein Tag bekommen haben.

Ein normaler Klick hebt die Auswahl auf und legt den Clip wie bisher in die gewählte Zelle. Ein Clip, den das Projekt nennt, der aber weder Pfad noch Datei hat, steht hier nicht, du findest ihn in der [Medienverwaltung](#video/media-manager).

## Einen Clip überall ersetzen {#replace-clip}

Tauschst du ein Video gegen eine bessere Fassung, musst du nicht jede Zelle anfassen. Klick mit rechts auf den Clip in der Bibliothek, wähl Diesen Clip überall ersetzen und such den neuen Clip aus. Jede Zelle in jedem Deck, die den alten Clip spielt, spielt dann den neuen. Ebenen-, Effekt- und Mischeinstellungen bleiben.

Der Menüpunkt öffnet ein kleines Fenster mit einer kurzen Erklärung, dem Haken Wiedergabe-Einstellungen der Zellen behalten, einem Suchfeld und einer Liste der anderen Clips. Das Suchfeld versteht dieselben Wörter, `tag:` und `is:fav` wie die Bibliothek, und die Liste zeigt alle Clips, welcher Filter-Knopf auch an ist. Ein Klick auf einen Clip führt den Austausch aus und schließt das Fenster.

Hak Wiedergabe-Einstellungen der Zellen behalten an, wenn Tempo, Schleife und Start jeder Zelle so bleiben sollen, wie sie sind. Ohne Haken starten die Zellen, die sich ändern, mit den Standardwerten für Wiedergabe, Transport und Transformation. Die Meldung danach sagt, wie viele Zellen jetzt den neuen Clip spielen. Rückgängig (`Strg+Z`) nimmt den ganzen Austausch in einem Schritt zurück.

Das Ersetzen ist für einen Clip gedacht, den du noch hast. Ist eine Datei weg, kann die Medienverwaltung dem Clip eine neue Datei zuordnen, siehe [Fehlende Dateien und die Medienverwaltung](#library/library-media).

## Zuletzt gespielt, Diashow und überwachte Ordner {#library-more}

| Funktion | Was sie macht |
| --- | --- |
| Zuletzt | Zeigt die Clips, die du zuletzt gespielt hast |
| Beim Drüberfahren abspielen | Zeigt einen Clip laufend in seinem Tooltip |
| In eine Reihe legen | Legt die gewählten Clips in die nächsten leeren Zellen einer Ebene |
| Als Diashow | Legt Bilder in eine Reihe, die nach einer Zahl an Beats weitergehen und ineinander überblenden |
| Ordner beobachten | Holt neue Dateien von selbst herein |
| Neueste zuerst | Sortiert die Presets nach Datum |

## Clip-Listen: mehrere Clips als einer {#clip-lists}

Eine Clip-Liste ist ein Clip in der Bibliothek, der bis zu 16 andere enthält.

1. Wähl die Clips in der Bibliothek mit `Strg` oder `Umschalt`, klick mit rechts und öffne Clip-Liste.
2. Wähl Als ein Clip, der sie nacheinander spielt. Jeder Clip läuft dann so viele Beats, wie bei ihm steht, und 0 spielt ein Video einmal bis zum Ende.
3. Oder wähl Als ein Clip, der sie übereinander zeigt. Dann hat jeder Clip seine eigene Deckkraft und seinen eigenen Mischmodus.

Willst du die Liste später ändern, klick sie mit rechts an und wähl Clip-Liste bearbeiten.... Das Fenster zeigt ihre Clips vom ersten bis zum letzten. Beats, oder Deckkraft und Mischmodus, gehören zu jedem Clip, Nach oben schiebt ihn nach vorn und Entfernen nimmt ihn heraus. Die gewählten Bibliotheks-Clips hinzufügen hängt weitere an. Drück am Ende Speichern.

## Die Ansicht Effekte {#library-effects}

Die Ansicht Effekte listet in einer Spalte jeden Effekt auf, der in einen Effekt-Slot passt. Was die Effekte tun, steht unter [Effekte](#effects).

| Du machst | Was passiert |
| --- | --- |
| Klick | Der Effekt kommt in den ersten freien Slot der gewählten Ebene |
| `Umschalt+Klick` | Das Vorschaufenster zeigt den Effekt über dem Ausgabebild. Das Publikum sieht nichts. Ein zweiter `Umschalt+Klick` oder Effektvorschau beenden hört damit auf |
| Ziehen | Lass ihn auf einem Slot einer Ebene, einer Gruppe, eines Clips oder des Masters los, oder auf einer Zelle. Halt dabei `Alt`, dann kommt er mit Deckkraft 0 dazu, und du blendest ihn ein, wann du willst |
| Rechtsklick | In der Vorschau zeigen, **Zu Ebene hinzufügen 4** bis **Zu Ebene hinzufügen 1**, **Zum Master hinzufügen**, und **Im Knoten-Editor bearbeiten** bei einem Effekt aus Knoten |
| Klick auf den Stern | Markiert einen Favoriten. Nur Favoriten zeigt nur diese |
| Klick auf den Pfeil vor einem Namen | Zeigt die Presets dieses Effekts. Klick eins an oder zieh es auf einen Slot |

- Das Suchfeld filtert nach Namen.
- Ein Effekt, der sich nicht kompilieren lässt, ist rot, und sein Tooltip sagt, warum.
- Effekte der aktuellen Version tragen die kleine Marke **neu**, und 3D-Effekte rechts ein **3D**.
- Die Zeile unten sagt, wie viele Effekte gezeigt werden, zum Beispiel 40 / 120 Effekte.

## Die Ansicht Dateien {#library-assets}

Dateien zeigt deine Lieblingsordner und die Dateien, die deine eigenen Szenen und Clips nutzen können:

- **Lieblingsordner**: bis zu 8 Ordner, die du oft brauchst. Trag den Pfad ein oder drück ..., dann den Knopf daneben. Ein Klick auf einen Ordner zeigt seine Bilder, Videos und Sounds, höchstens 500, und ein Klick auf eine Datei legt sie in die gewählte Zelle. Eine Datei, die noch nicht in der Bibliothek ist, wird erst aufgenommen, klick sie dann noch einmal an. Das x nimmt einen Ordner aus der Liste, der Ordner selbst bleibt.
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

Ein Clip behält seinen Platz im Projekt, wenn seine Datei weg ist. In der Bibliothek zeigt seine Kachel Datei fehlt, und im Clip-Fenster sagt es ein orangefarbener Hinweis. Die Zelle behält ihre Einstellungen und spielt wieder, sobald eine Datei mit diesem Namen zurück im Medien-Ordner ist. Ein Clip, den das Projekt nennt, der aber nie einen Pfad hatte, steht in der Bibliothek gar nicht.

Die Medienverwaltung findest du unter Zeitleiste, Medienverwaltung.... Sie hat vier Reiter:

| Reiter | Was er tut |
| --- | --- |
| Fehlt | Listet Clips ohne Datei mit ihren Einsatzorten und ordnet ihnen eine Datei oder einen ganzen Ordner voller Dateien zu |
| Duplikate | Findet Dateien, die gleich sind, und lässt dich einen Clip überall verwenden |
| Sammeln | Prüft und kopiert die Medien des Projekts in einen Ordner, zum Beispiel für einen USB-Stick |
| Ordner | Fügt bis zu 8 zusätzliche Ordner hinzu, in denen nach Bildern, Videos und Audiodateien gesucht wird |

Die Reiter, die Grenzen und die Sicherheitsregeln (nichts wird je gelöscht, verschoben oder überschrieben) stehen unter [Medienverwaltung](#video/media-manager). Die beiden Leisten für viele Clips und viele Zellen sind unter [Mehrere Clips auswählen](#library/library-select) und unter [Viele Zellen auswählen und ändern](#clip-grid/cell-selection) beschrieben.

## Pakete und Shows {#library-packs}

Ein Community-Paket bringt Presets, Shader, Knoten-Effekte, Masken, Venue-Setups oder ein Plugin mit, das jemand für andere gemacht hat, und ein Show-Paket bringt deine ganze Show mit ihren Medien mit. Wie du sie installierst, exportierst und importierst, steht unter [Community-Pakete](#presets/community-packages) und [Show-Pakete](#presets/show-packages).

# Presets und Sitzungen {#presets}

Ein Preset speichert, wie deine Decks aussehen, und die Sitzung ist das, was NyrexVJ dir zwischen zwei Starts aufhebt. Dieses Kapitel behandelt auch die Pakete, die eine Show oder die Arbeit anderer auf deinen Computer bringen: Show-Pakete, Community-Pakete und den Import einer Resolume-Komposition (ResoPort). Am Ende stehen Rückgängig, Kopieren und Einfügen.

Dazu passen: [Show bauen und speichern](#build-a-show), [Show auf einen anderen PC bringen](#move-show), [Show aus Resolume übernehmen](#resolume-import) und [Dateien und der Datenordner](#files).

## Werks-Looks {#factory-looks}

Der Reiter Presets beginnt mit 42 fertigen Looks. Jeder ist ein ganzes Deck mit Clips, Effekten und Reaktionen auf die Musik. Du kannst also sofort spielen und dir abschauen, wie sie gebaut sind.

| Du willst | So geht es |
| --- | --- |
| Einen Look ausprobieren | Klick ihn an. Er lädt ins aktuelle Deck und stellt das Tempo auf das Tempo des Looks |
| Ihn in ein Deck legen, ohne das Tempo anzufassen | Rechtsklick, In aktuelles Deck laden oder In Deck laden |
| Alle Decks auf einmal füllen | Drück Decks mit Werks-Looks füllen. Das legt 16 Looks in die 16 Decks, von Hyperdrive in Deck 1 bis Cyber Rain in Deck 16 |
| Es zurücknehmen | `Strg+Z`. Das Tempo bleibt, wie es ist |

Diese Looks gibt es: Neon Club, Reactor Room, Riot Glitch, Brick Voxel, Neon Signal, Primal Worlds, Hangar Flight, Hyperdrive, Neon Cathedral, Chrome Meltdown, Shatter Storm, Mandala Machine, Terrain Flight, Tesseract Club, Feedback Galaxy, Milky Red, Crystal Cavern, Crystal Lines, Acid Rainbow, Deep Space, Synthwave Night, Laser Show, Minimal Mono, 3D Showcase, Warp Tunnel, Audio Reactor, Fractal Dream, Cyber Rain, Inferno, 3D Worlds, Crystal Cube, Pop Art, Fractal Overdrive, Reactor Control, Neon Underground, Orbit Station, Glitch Riot Club, Mirror Ball Party, Hologram Lab, Voxel Dreams, Infinite Mirrors und Storm Chaser.

> Warnung: Decks mit Werks-Looks füllen ersetzt alle 16 Decks der offenen Komposition und fragt vorher nicht. Sichere deine eigene Arbeit als Preset, bevor du es benutzt.

![Der Reiter Presets mit den Werks-Looks](presets.webp)

## Deine eigenen Presets {#own-presets}

1. Öffne im Browser den Reiter Presets.
2. Tipp unter Aktuellen Look speichern einen Namen ein und drück Speichern. Die Liste Meine Presets zeigt, was du gespeichert hast.
3. Ein Klick auf ein Preset lädt es. Ein Rechtsklick bietet Mit aktuellem Look überschreiben und Löschen.

> Warnung: Speicherst du unter einem Namen, den es schon gibt, ersetzt das dieses Preset ohne Nachfrage.

| Ein Preset enthält | Es enthält nicht |
| --- | --- |
| Jedes benutzte Deck mit Ebenen, Zellen, Effekten, Farben, Gruppen und Master | Die Mediendateien. Es kennt einen Clip nur über seinen Namen |
| Makros, LFOs, Crossfader und den Clip-Ton-Mixer | Die Bibliothek, die Zeitleiste und die Cue-Liste |
| Tempo, Schläge pro Takt und Bildgröße | Den Aufbau der Ausgaben. Das ist ein [Venue-Setup](#outputs/venues) |

Ein Preset ist eine kleine Datei im Ordner `presets`, du kannst sie also auf einen anderen Computer kopieren. Fehlt dort eine Mediendatei in der Bibliothek, zeigt ihre Zelle einen fehlenden Clip, der wieder spielt, sobald du die Datei verknüpfst. Die Meldung nach dem Laden sagt, wie viele Dinge nicht geladen werden konnten, und das Protokoll nennt sie. Willst du die Dateien gleich mitnehmen, nimm ein [Show-Paket](#presets/show-packages).

Das Laden ersetzt die offene Komposition. Rückgängig bringt Decks und Ebenen zurück, aber nicht Name, Tempo oder Bildgröße. Ein Preset aus einer neueren Version von NyrexVJ wird abgelehnt.

## Die Sitzung {#session}

Die Sitzung ist der Zustand des Programms, wie du ihn verlassen hast. Beim nächsten Start öffnet es sich genau so, außer du schaltest Letzte Sitzung beim Start wiederherstellen unter Einstellungen, Allgemein aus oder startest mit `--fresh`.

- Sie wird beim Schließen des Programms und alle 30 Sekunden in `autosave.json` geschrieben, solange sich etwas geändert hat. Ein Offline-Render und ein zweites NyrexVJ, das nebenher läuft, schreiben sie nicht.
- Die letzten zehn automatischen Sicherungen liegen im Ordner `recovery`, ein neuer höchstens alle zwei Minuten. Eine Clip-Creator-Szene, die du nicht gespeichert hast, wird dort ebenfalls aufgehoben.
- Nach einem Absturz wird die alte Sitzung nicht von selbst geladen. Stattdessen öffnet sich das Fenster Arbeit wiederherstellen, siehe [Autosave und Wiederherstellung](#files/data-autosave).

## Show-Pakete {#show-packages}

Ein Show-Paket ist eine einzelne Datei mit deiner aktuellen Show und allen Dateien, die sie benutzt. Sie endet auf `.nyxshow`. Presets und Sitzungen merken sich Clips nur über ihren Namen, ein Paket bringt die Clips selbst mit. Die Anleitung mit allen Schritten für einen Umzug ist [Show auf einen anderen PC bringen](#move-show).

![Das Fenster Show-Paket](show-packages.webp)

### Ein Paket erstellen {#show-package-make}

1. Öffne Datei, Show-Paket exportieren... Das Fenster öffnet sich im Reiter Exportieren.
2. Gib der Show einen Namen und, wenn du magst, Hinweise für alle, die das Paket öffnen.
3. Wähl, wohin gespeichert wird. Ort vorschlagen trägt eine Datei im Ordner shows des Datenordners ein.
4. Öffne Presets, die mitgepackt werden und Venue-Setups, die mitgepackt werden und hak an, was mitreisen soll. Cue-Liste mitpacken, Zeitleiste mitpacken und Meine Steuerung einpacken (MIDI-, OSC- und DMX-Zuordnungen und Tastenkürzel) nehmen diese dazu.
5. Drück Prüfen, was hineinkommt. NyrexVJ listet jede Datei, die die Show benutzt, mit Art und Größe.
6. Drück Paket erstellen. Abbrechen stoppt und lässt keine halbe Datei zurück.

Dateien, die fehlen, zu groß sind oder einen unbrauchbaren Namen haben, werden aufgelistet und weggelassen, und du siehst, warum. Eingebaute Clips und Effekte werden nicht eingepackt, weil jedes NyrexVJ sie hat. Plugins kommen nie hinein, nur ihre Namen stehen in der Liste. Live-Quellen wie Spout, NDI und Kameras kommen vom anderen Computer.

NyrexVJ kann nicht wissen, ob du eine Datei weitergeben darfst. Schreib in die letzte Spalte, woher sie stammt oder welche Lizenz sie hat. Wer das Paket importiert, sieht das.

### Ein Paket öffnen {#show-package-open}

1. Zieh die `.nyxshow`-Datei auf das Fenster, oder öffne Datei, Show-Paket importieren..., tipp den Pfad ein und drück Paket prüfen.
2. Lies die Liste. Sie sagt für jede Datei, was passieren würde: wird hinzugefügt, schon da und gleich, du hast eine andere Datei, nicht im Paket oder der Name kann nicht verwendet werden. Noch ändert sich nichts.
3. Wähl, was passiert, wenn du eine andere Datei mit demselben Namen hast, siehe Tabelle.
4. Drück Importieren. Geht mittendrin etwas schief, wird alles so zurückgelegt, wie es war.
5. Drück Show öffnen.

| Wahl | Was sie macht |
| --- | --- |
| Meine behalten | Lässt deine Datei in Ruhe. Das ist die Voreinstellung |
| Beide behalten | Kopiert die neue Datei unter einem Namen wie `loop (2).mp4` und stellt die Show darauf um |
| Meine ersetzen, vorher sichern | Kopiert deine Datei in den Ordner `show_backups` und ersetzt sie dann |

Auch meine Cue-Liste ersetzen, Auch meine Zeitleiste ersetzen und Auch meine Steuerung ersetzen sind anfangs aus. Eine ersetzte Cue-Liste oder Zeitleiste gilt nach dem nächsten Start.

### Clips, die fehlen {#show-package-missing}

Ist ein Clip oder Effekt weder im Paket noch auf deinem Computer, bleibt seine Zelle leer, und das Fenster listet ihn auf. NyrexVJ setzt nie einen anderen Clip an seine Stelle. Liegen die Dateien auf einem Laufwerk, das du hast, nimm Fehlende Dateien suchen und gib einen Ordner an. Dateien, die genau denen aus dem Paket entsprechen, sind angehakt. Eine Datei, die nur gleich heißt, wird gezeigt, aber nicht angehakt, da entscheidest du. Markierte Dateien kopieren holt sie herein.

### Ist das sicher? {#show-package-safe}

Ein Paket besteht nur aus Daten. Jede Datei hat eine Prüfsumme, den Ordner bestimmt die Art der Datei, und nur die üblichen Endungen werden angenommen. Ein Paket kann beim Öffnen nie ein Programm starten und nie außerhalb des Datenordners schreiben. Es enthält höchstens 4.096 Dateien und 16 GiB. Ein beschädigtes, abgeschnittenes oder zu neues Paket wird abgelehnt, und auf deinem Computer ändert sich nichts.

## Community-Pakete {#community-packages}

Ein Community-Paket ist eine einzelne Datei, die auf `.nyxpack` endet. Jemand hat Presets, Shader, Knoten-Effekte, Masken, Venue-Setups oder ein Plugin hineingepackt, damit du sie in einem Schritt installieren, später aktualisieren und wieder entfernen kannst. Für deine eigene Show nimmst du stattdessen ein [Show-Paket](#presets/show-packages).

![Das Fenster Community-Pakete](community-packages.webp)

### Ein Paket installieren {#community-install}

1. Zieh die `.nyxpack`-Datei auf das Fenster, oder öffne Datei, Community-Paket installieren..., tipp den Pfad ein und drück Paket prüfen.
2. Lies den oberen Teil der Seite: Name, Version, Bild, Autor, Lizenz, für welche NyrexVJ-Versionen es gemacht wurde und den Fingerabdruck der Datei. Hat der Autor einen Fingerabdruck veröffentlicht, vergleich ihn. Ein anderer Wert heißt, dass es nicht die Datei des Autors ist.
3. Schau dir Was passieren wird an. Dort steht jede Datei und was damit geschehen würde. Noch ändert sich nichts.
4. Lies die Hinweise über der Tabelle. Rote Hinweise stoppen die Installation und sagen, was zu tun ist. Gelbe brauchen deine Zustimmung oder sind gut zu wissen.
5. Drück Paket installieren.

Hast du schon eine Datei mit demselben Namen, aber anderem Inhalt, wähl Meine Dateien behalten, den Rest installieren oder Meine Dateien ersetzen, meine werden vorher gesichert. Das Zweite verschiebt deine in den Ordner `package_backups`.

### Was eine Installation stoppen kann {#community-blocked}

- Das Paket wurde für andere Versionen von NyrexVJ gemacht.
- Es braucht ein anderes Paket oder eine neuere Version davon, oder es würde ein Paket kaputt machen, das du hast.
- Eine Datei gehört einem anderen Paket.
- Ein Plugin darin heißt wie eins von deinen, ist noch eingeschaltet, oder der Plugin-Ordner ist voll (höchstens 16).
- Eine neuere Version des Pakets ist schon installiert. Hak Die ältere Version trotzdem installieren an, wenn du sie wirklich willst.

Das Fenster erklärt jeden dieser Fälle in einfachen Worten, und installiert wird erst, wenn er gelöst ist. Installierst du eine neuere Version, bleiben Dateien, die du selbst geändert hast, wo sie sind.

### Plugins in einem Paket {#community-plugins}

Ein Plugin ist ein Programm, das mit denselben Rechten wie NyrexVJ läuft. Deshalb bittet dich das Fenster, Ich vertraue dem Autor und will dieses Plugin installieren anzuhaken. Auch dann wird das Plugin nur kopiert. Es bleibt aus, bis du es unter Einstellungen, Plugins einschaltest. Ein Paket kann das nie von selbst.

### Ein Paket entfernen {#community-remove}

Datei, Community-Pakete... öffnet den Reiter Installiert mit jedem Paket, seiner Version, dem Autor, der Lizenz und den Dateien. Entfernen... verschiebt die Dateien in den Ordner `package_backups`, statt sie zu löschen. Eine Datei, die du nach der Installation geändert hast, bleibt. Sicherungsordner öffnen zeigt, was verschoben wurde.

### Ein Paket erstellen {#community-make}

1. Mach einen Ordner mit den Unterordnern `presets`, `shaders`, `nodes`, `masks`, `venues` und `plugin`, soweit du sie brauchst. Eine `preview.png` und eine `LICENSE.txt` können daneben liegen.
2. Leg eine `pack.json` hinein, siehe das Beispiel.
3. Öffne den Reiter Erstellen, trag den Ordner ein und wohin das Paket soll, und drück Paket erstellen. Probleme werden aufgelistet, und geschrieben wird erst, wenn sie behoben sind.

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

Die Kennung besteht aus Kleinbuchstaben, Ziffern und `-`, `_` oder `.`. Die Version hat bis zu vier Zahlen. Ein Paket enthält höchstens 256 Dateien und 256 MiB. Videos und Modelle kommen nicht hinein, nimm dafür ein Show-Paket.

> Hinweis: Pakete sind nicht signiert. Der Fingerabdruck zeigt, dass eine Datei die ist, die jemand veröffentlicht hat, nicht, dass ihr Inhalt gut ist. Einen Online-Katalog gibt es nicht.

## Import aus Resolume (ResoPort) {#resoport}

ResoPort liest eine Komposition, die Resolume gespeichert hat (eine Datei mit der Endung `.avc`), und baut daraus eine NyrexVJ-Komposition. Die Datei und die Medien werden nur gelesen, nie geschrieben. Die Anleitung mit allen Schritten und der Arbeit danach ist [Show aus Resolume übernehmen](#resolume-import). Dieser Abschnitt sagt genau, was gelesen wird.

### Das Fenster {#resoport-window}

1. Öffne Datei, Resolume-Komposition importieren (ResoPort)... oder zieh eine `.avc`-Datei auf das Fenster. Liegen die Medien woanders, trag diesen Ordner im zweiten Feld ein und drück Datei prüfen. Noch ändert sich nichts.
2. Lies den Bericht. Er sagt, wie viele Clips importiert werden und was nicht. Die Liste Konflikte, nicht gesetzte Zellen und Werte, die nur über den Namen übernommen werden nennt alles, was nicht genau herüberkommt.
3. Nimm unter Decks zum Importieren den Haken bei Decks weg, die du nicht brauchst.
4. Wähl den Modus, siehe Tabelle, und drück Importieren. Abbrechen stoppt das Kopieren und entfernt nur die Dateien, die dieser Import angelegt hat.

| Modus | Was er macht |
| --- | --- |
| Offene Komposition ersetzen | Die Voreinstellung. Solange der Haken an ist, wird die offene Komposition vorher als Preset `ResoPort backup <Datum Zeit>` gesichert. Die neuesten fünf bleiben |
| Decks zur offenen Komposition hinzufügen | Legt die gewählten Decks in freie Plätze und behält dein Tempo und deine Bildgröße. Gibt es nicht genug freie Decks, wird nichts hinzugefügt |
| Als neues Preset speichern, offene Komposition behalten | Lässt die offene Komposition in Ruhe |

Ein Rückgängig nimmt den Import zurück. Komposition von vor dem Import wiederherstellen macht das auch später noch, bis zum nächsten Import. Medien, die in die Bibliothek kopiert wurden, bleiben.

### Was übernommen wird {#resoport-what}

| Art | Was passiert |
| --- | --- |
| Video- und Bild-Clips | An derselben Ebene und Spalte, mit ihren Namen als Beschriftung. Bis zu 16 Ebenen, 32 Spalten und 16 Decks |
| Deckkraft und Mischmodus der Ebenen | Werden übernommen. Aus echten Dateien sind nur Alpha und Add bekannt, die anderen Modi werden über ihren Namen gefunden und als angenähert markiert |
| Ebenen-Gruppen | Bis zu acht, mit Deckkraft und Mischmodus |
| Namen der Decks und der Komposition | Werden übernommen, Deck-Namen auf 40 Byte gekürzt |
| Tempo | Wenn die Datei eins zwischen 40 und 240 BPM hat |
| Bildgröße | Wenn NyrexVJ dieselbe Größe hat |
| Position X, Skalierung und Text-Clips | Nur wenn du Auch Werte übernehmen, die nur angenähert sind (Position, Skalierung, Text-Clips) anhakst. Von einem Text kommen nur die Wörter |

### Was nicht übernommen wird {#resoport-not}

- Effekte. Sie stehen mit ihren Werten im Bericht. Ein Effekt aus einem FFGL-Plugin wird genannt, und du kannst ihn über die [FFGL-Plugins](#shaders/ffgl-plugins) wieder dazunehmen.
- Generatoren außer Text und Clips aus anderen Quellen.
- Position Y, Drehung und Anker, Parameter-Hüllkurven.
- Clip-Einstellungen wie Transport, Schleife, Tempo, Rückwärts, Quantisierung, Auslösen und Anpassung.
- Ausgaben, Slices, MIDI, OSC und DMX.

Nichts wird geraten. Alles, was wegbleibt, wird im Bericht gezählt.

### Mediendateien {#resoport-media}

ResoPort sucht jede Datei neben der `.avc`-Datei, am Pfad, den Resolume aufgezeichnet hat, und im zusätzlichen Ordner. Eine Datei, die nicht gefunden wird, lässt einen fehlenden Clip in ihrer Zelle. Heißen mehrere Dateien gleich, zeigt das Fenster bis zu 16 Kandidaten, und du wählst. Eine Datei außerhalb dieser Ordner wird nur kopiert, wenn du Auch Medien von außerhalb des Kompositionsordners kopieren anhakst.

DXV-Filme werden kopiert und dann umgewandelt, siehe [DXV-Videos](#video/dxv). Die Bibliothek wandelt sie im Hintergrund um, ein Clip kann also schon in der Bibliothek stehen, bevor er abspielbereit ist.

### Der Bericht {#resoport-report}

Nach jedem Import und mit Bericht speichern entsteht ein Bericht, als `.txt` und `.json` im Ordner `resoport-reports` des Datenordners. Die neuesten 20 bleiben. Er nennt jede Art von Objekt, jede Zelle und jeden Effekt mit seinen Werten. Er enthält auch die Pfade deiner Medien, und die können deinen Benutzernamen enthalten. Lies ihn also, bevor du ihn weitergibst. Was aus jedem Feld wird, steht in docs/RESOPORT.md, docs/RESOPORT_MAPPING.md und docs/RESOPORT_EFFECTS.md.

`NyrexVJ --resoport-check "show.avc"` schreibt denselben Bericht ohne Fenster und importiert nichts. Mit `--resoport-media "Ordner"` gibst du weitere Ordner an, mit `--resoport-out "Ordner"` den Platz für den Bericht.

### Archive, .pack und .avc2 {#resoport-archives}

ResoPort nimmt auch ein `.zip`, `.tar`, `.tar.xz` oder `.txz`, das genau eine `.avc` enthält. Es wird in einen vorübergehenden Ordner entpackt, der danach wieder verschwindet, und die Medien darin werden gefunden. Ein Archiv mit mehr als 1 GiB entpackt, mehr als 20.000 Einträgen oder unsicheren Pfaden wird abgelehnt.

Eine `.pack`- oder `.avc2`-Datei wird nie entpackt, weil ihr Format nicht dokumentiert ist. Öffne sie in Resolume und speicher die Komposition als `.avc`. Inhalt auflisten (es wird nichts importiert) zeigt die Dateien in einem Archiv.

> Hinweis: ResoPort wurde nach zwei echten Resolume-Dateien und einigen Beispieldateien von Arena 7.22 geschrieben. Prüf das Ergebnis, bevor du dich darauf verlässt, und sag den Maintainern, was es falsch gemacht hat.

## Rückgängig und Wiederherstellen {#undo}

`Strg+Z` nimmt eine Änderung zurück, `Strg+Y` oder `Strg+Umschalt+Z` holt sie wieder. Dieselben Befehle stehen im Menü Bearbeiten. Die Meldung sagt, was geändert wurde.

| Rückgängig nimmt zurück | Rückgängig lässt in Ruhe |
| --- | --- |
| Regler, Clips in Zellen, Effekte, Gruppen, LFOs, Deck-Einstellungen und Decks | Einen Clip abspielen, eine Spalte starten, eine Ebene leeren |
| Aktionen an vielen Zellen, als einen Schritt | Crossfader, Makro-Regler, Ton-Mixer und Tempo |
| Das Laden eines Presets, eines Looks oder einer Show, außer Name, Tempo und Bildgröße | Einstellungen, Zuordnungen und gespeicherte Presets |

- **Ein Schritt** sind die Änderungen zwischen zwei Pausen von 0,35 Sekunden.
- **Nur, was du geändert hast.** Rückgängig setzt einen Teil nur zurück, wenn er noch den Wert dieses Schritts hat. Ein Teil, der später noch einmal geändert wurde, von dir oder von jemand anderem in einer gemeinsamen Sitzung, bleibt, wie er ist, und die Meldung sagt es.
- **Die Show läuft weiter.** Rückgängig startet oder stoppt nie einen Clip.
- **Dateien bleiben unberührt.** Rückgängig löscht, verschiebt oder benennt keine Datei um.
- **Wie weit zurück.** Bis zu 64 Schritte und etwa 16 MB Speicher. Beim Schließen des Programms ist der Verlauf weg.
- **Wo es wirkt.** In den Fenstern Deck, Ebene, Master und Bibliothek. Die Zeitleiste, der Knoten-Editor und der Clip Creator haben ihren eigenen Verlauf, solange sie den Fokus haben. MIDI, OSC und DMX haben kein Ziel für Rückgängig, ein Controller kann deine Arbeit also nie aus Versehen zurücknehmen.

## Kopieren, einfügen und die Reihenfolge ändern {#clipboard}

| Was | Kopieren | Einfügen |
| --- | --- | --- |
| Eine Zelle mit Clip, Schleife, Tempo, Auslöse-Einstellungen und Clip-Transformation | Rechtsklick auf die Zelle, Zelle kopieren, oder `Strg+C` | Rechtsklick auf eine andere Zelle, Zelle einfügen, oder `Strg+V` |
| Eine ganze Ebene mit Clips, Einstellungen und Effekten | Rechtsklick auf den Namen der Ebene, Ebene kopieren | Ebene einfügen. Das ersetzt die gewählte Ebene |
| Einen Effekt | Rechtsklick auf die Effekt-Liste eines Slots, Effekt kopieren | Effekt einfügen ersetzt diesen Slot. `Strg+V` nimmt den ersten leeren Slot der gewählten Ebene |

- **Reihenfolge der Effekte.** Zieh das Häkchen eines Slots auf einen anderen Slot, oder nimm Nach oben und Nach unten im Rechtsklick-Menü.
- **Eine Zelle verschieben.** Zieh sie mit gehaltener `Umschalt`-Taste, dann nimmt sie ihre Einstellungen mit. Was in der Zielzelle war, wird ersetzt, und eine laufende Zelle stoppt.
- **Zwischen Projekten.** In der Zwischenablage liegt reiner Text mit den Namen der Clips, keine Dateien. Eine Zelle bleibt leer, wenn ihr Clip nicht in der Bibliothek des anderen Projekts ist.

# Das Master-Fenster {#master}

Das Master-Fenster enthält die Regler, die auf das ganze Bild eines Decks wirken: den Pegel und Blackout, die Größe des Bildes, den Crossfader und die Ebenen-Gruppen, eine Farbkorrektur, Audio-Reaktionen, Makros und LFOs, die Master-Effekte und eine Transformation.

Dazu passen: [Ebenen und Mischmodi](#layers), [Effekte](#effects), [Makros, LFOs und das Beat-Raster](#modulation) und [Ausgaben, Mapping und OBS](#outputs).

## Pegel und Blackout {#level-blackout}

Pegel oben ist die Helligkeit des fertigen Bildes von 0 bis 1, ein Master-Fader. Blackout macht das ganze Bild auf einen Schlag schwarz und wieder zurück, auch mit der Taste `B`. Er ist die Notbremse deiner Show und auch per MIDI und OSC erreichbar.

Pegel, Farbkorrektur und Blackout wirken zuletzt, nach den Master-Effekten. Das Programm zeichnet weiter, solange Blackout an ist, Clips und Rückkopplungsspuren laufen also weiter, und das Bild ist wieder da, wo du es verlassen hast, wenn du Blackout ausschaltest.

Dieselben beiden Regler gibt es an weiteren Stellen, und es sind dieselben Werte:

- Der Fader **V** und der Knopf **B** im Block **Komp** der Ebenenleiste, siehe [Der Kompositions-Block](#clip-grid/composition-strip). Im Menü dieses Blocks heißt der Knopf Alles umgehen.
- Der Abschnitt **Master-Pegel** des Status-Fensters: ein Regler Pegel, der Wert in dB (das Wort -inf bei Pegel 0) und ein Knopf Blackout.
- Die Regler-IDs `master/level` und `master/blackout`, für MIDI, OSC, die Web-Oberfläche, die Zeitleiste und den Ereignisgraph.

Auch der Fader **M** im Block Komp wird mit dem Master gespeichert. Er multipliziert die Deckkraft jeder Ebene und die Lautstärke des ganzen Tons, 1,0 ändert nichts.

![Das Master-Fenster mit Pegel, Blackout, Auflösung und der Farbkorrektur](master-window.webp)

## Auflösung {#resolution}

Die Liste Auflösung legt fest, wie groß NyrexVJ das Bild zeichnet. Die Ausgabefenster skalieren es auf ihre eigene Größe.

| Größe | Gut für |
| --- | --- |
| 960 x 540 oder 1280 x 720 | Eine schwache Grafikkarte, oder wenn VRChat daneben läuft |
| 1920 x 1080 | Der Standard. Die richtige Größe für einen Stream nach VRChat |
| 2560 x 1440 | Einen Projektor oder Bildschirm mit dieser Größe, auf einer starken Karte |
| 3840 x 2160 | Viermal so viele Pixel wie 1920 x 1080 und etwa viermal so viel Grafikspeicher und Arbeit. Probier es vor der Show aus |

## Farbkorrektur, Reaktionen und Effekte {#master-sections}

Unter Pegel, Blackout und Auflösung hat das Fenster sieben Bereiche. Klick auf eine Überschrift, um sie zu öffnen oder zu schließen. Audio-Reaktivität und Effekte sind offen, wenn du das Fenster zum ersten Mal siehst.

| Bereich | Anfangs offen | Was drin ist |
| --- | --- | --- |
| Mixer | nein | Der Crossfader zwischen Bus A und Bus B, sein Verlauf und der Monitor |
| Gruppen | nein | Gruppe 1 bis Gruppe 8 mit eigenem Bus, Deckkraft, Mischmodus, Bypass, Solo und Effekten |
| Farbkorrektur | nein | Farbton, Sättigung, Helligkeit und Kontrast für das ganze Bild und Farbkorrektur zurücksetzen |
| Audio-Reaktivität | ja | Zwei Slots, die den Master-Pegel oder die Farbkorrektur mit der Musik bewegen |
| Makros und LFOs | nein | Die Makro-Regler und die vier LFOs |
| Effekte | ja | Die Master-Effekte |
| Transformation | nein | Das ganze Bild verschieben, skalieren und drehen |

Pegel, Farbkorrektur, Audio-Reaktivität, Effekte, Transformation und die Gruppen werden mit dem Deck gespeichert, jedes Deck hat also seine eigenen. Die Auflösung, der Crossfader sowie Makros und LFOs sind in jedem Deck dieselben.

Die Bereiche, die mehr Platz brauchen, werden unten einzeln beschrieben.

## Mixer {#master-mixer}

Der Bereich Mixer blendet zwei Gruppen von Ebenen gegeneinander. Leg Ebenen im Fenster Ebene auf Bus A oder Bus B, siehe [Busse, Gruppen und der Crossfader](#layers/crossfader-mixer).

- **Crossfader** ist ein Regler von 0 bis 1 und startet bei 0,5. Links ist nur Bus A zu sehen, rechts nur Bus B. Ebenen auf dem neutralen Bus bleiben unberührt. Die Knöpfe **Zu A** und **Zu B** setzen ihn sofort auf 0 oder auf 1.
- **Verlauf** hat vier Möglichkeiten: Linear, Konstante Leistung, Beide in der Mitte und Harter Schnitt. Linear steht an erster Stelle und ist der Standard.
- **Neutrale Ebenen unter A und B** schiebt die neutralen Ebenen von über der Mischung unter sie.
- **Monitor** zeigt drei kleine Bilder, A, B und Mischung. Sie werden nur gezeichnet, solange der Haken gesetzt ist. Solange die Mischung nicht gebraucht wird, weil keine Ebene auf Bus A oder B liegt, fordert dich der Bereich stattdessen auf, Ebenen zuzuweisen.

Die Position und der Verlauf gehören zur ganzen Komposition und ändern sich nicht, wenn du das Deck wechselst. Ein Deck-Übergang und der Crossfader sind getrennte Dinge.

## Gruppen {#master-groups}

Gruppe 1 bis Gruppe 8 sind zugeklappte Überschriften. Alles darin wirkt auf die Ebenen der Gruppe zusammen. Eine Ebene tritt im Fenster Ebene einer Gruppe bei. Die Gruppen gehören zum Deck, anders als der Crossfader.

Was jeder Regler macht, steht unter [Ebenen-Gruppen](#clip-grid/groups-four), und wie eine Gruppe in die Mischung passt, unter [Mehrere Ebenen wie eine](#layers/layer-group-use).

## Reaktionen, Makros und LFOs {#master-react}

**Audio-Reaktivität** hat zwei Slots. Jeder Slot nimmt eine Quelle, ein Ziel und eine Stärke von 0 bis 1. Beim Master sind die Ziele Pegel, Farbton, Helligkeit und Sättigung. Die Quellen sind die Bänder der Musik, die LFOs, die Makros, Beat, Takt und mehr, siehe [Audio und Musik](#audio) und [Makros, LFOs und das Beat-Raster](#modulation).

**Makros und LFOs** hat zwei Teile:

- **Makros** sind Regler von 0 bis 1. Ein Makro tut nichts, bis du es als Quelle eines Reaktions-Slots wählst, beim Master, bei einer Ebene oder in einem Effekt. Dann bewegt ein Knopf alles, was ihn benutzt. Makros zurücksetzen setzt sie auf 0.
- **LFOs** bewegen sich von selbst. Jeder der vier hat eine Form (Sinus, Dreieck, Sägezahn, Rechteck, Zufall, Weicher Zufall, Fallende Rampe, Kurzer Puls, Hüpfen, Exponentieller Anstieg, Weich ein- und auslaufen oder Schritte), eine Rate von 1/4 Schlag bis 32 Schläge und eine Phase. Der kleine Balken zeigt den Wert im Moment.

Makros und LFOs sind in jedem Deck dieselben.

## Master-Effekte und Transformation {#master-fx-transform}

Die Master-Effekte wirken auf die fertige Mischung des Decks, nach den Ebenen und vor Pegel und Farbkorrektur. Es ist dasselbe Rack wie bei den Ebenen-Effekten, siehe [Effekt-Slots](#effects/slots).

Transformation verschiebt, skaliert und dreht das ganze Bild vor den Master-Effekten. Die Werte sind unter [Bilder verschieben, skalieren und drehen](#layers/transform) erklärt.

> Tipp: Nutz die Master-Effekte für Dinge, die immer an sein sollen, wie einen leichten Bloom oder eine Vignette, und die Ebenen-Effekte für die Looks, die du während der Show wechselst.

# Show bauen und speichern {#build-a-show}

Eine Show ist ein Satz aus Decks, Spalten und Einstellungen, den du zu Hause vorbereitest und später spielst. Hier geht es vom leeren Raster bis zur gespeicherten Show mit Sicherung. Dazu passen: [Das Clip-Raster](#clip-grid), [Decks und Übergänge](#decks), [Presets und Sitzungen](#presets), [Eigene Clips und 3D-Szenen](#own-content).

## Erst planen {#build-plan}

Nimm dir fünf Minuten und ein Blatt Papier.

- Welche Stile laufen, und wie viele DJs gibt es? Ein Deck pro Stil oder DJ ist ein guter Anfang.
- Welche Logos und Namen müssen erscheinen, und wann?
- Wohin geht das Bild? Davon hängen die Größe und die freien Ränder ab, siehe [Mehrere Welt-Bildschirme in einem Bild](#world-screens).

## Das erste Deck bauen {#build-deck}

1. Datei, Neue leere Komposition. Stell zuerst im Fenster Master die Auflösung ein, 1920 x 1080 passt fast immer.
2. Rechtsklick auf den Deck-Reiter, Umbenennen..., und gib ihm den Namen des Stils.
3. Leg Hintergründe auf Ebene 1, bewegte Sachen auf Ebene 2 und 3, Logo und Text auf die oberste Ebene. Ein Name pro Ebene hilft: Rechtsklick auf den Ebenennamen.
4. Stell die Mischmodi ein. Addieren und Aufhellen für Sachen auf Schwarz, Normal für volle Bilder.
5. Bau Spalten, die allein funktionieren. Mit Rechtsklick auf den Spaltenkopf bekommt eine Spalte Namen und Farbe.
6. Leg Effekte auf die Ebenen und nur einen oder zwei auf den Master, zum Beispiel Neon Bloom ganz am Ende.
7. Stell die Reaktionen ein. Zwei oder drei klare sehen besser aus als zehn.
8. Gib den Ebenen einen kurzen Übergang von etwa einer Sekunde, damit Wechsel nicht hart schneiden: Rechtsklick in die Ebenenleiste, Übergang.
9. Schalt für das Logo im Menü seiner Ebene Inhalt sperren oder Beim Deckwechsel behalten ein.

> Tipp: Leg die Werte, die du am häufigsten brauchst, auf Makros. Ein Regler macht dann den ganzen Look ruhiger oder wilder, siehe [Makros](#modulation/macros).

## Weitere Decks {#build-more}

1. Rechtsklick auf ein freies Deck, Aktuelles Deck hierher kopieren, und bau die Kopie um. Das geht schneller, als neu anzufangen.
2. Ein Deck aus einer anderen Show holst du mit Deck aus einer gespeicherten Show holen im Menü des Deck-Reiters.
3. Stell den Deck-Übergang im Fenster Trigger ein. Ausblenden mit 4 Beats passt zu fast jeder Musik.
4. Lass ein ruhiges Deck frei für Ansagen, Pausen und Pannen.

## Dreimal speichern {#build-save}

| Kopie | Wie | Wofür |
| --- | --- | --- |
| Preset | Reiter Presets, Aktuellen Look speichern, zum Beispiel Club 2027-01 | Auf diesem PC mit einem Klick laden |
| Show-Paket | Datei, Show-Paket exportieren..., siehe [Show auf einen anderen PC bringen](#move-show) | Enthält auch die Mediendateien. Leg es auf einen USB-Stick |
| Kopie des Datenordners | Kopier den Ordner, den Datei, Datenordner öffnen zeigt | Alles, auch Einstellungen und MIDI-Profile |

Speicher unter einem neuen Namen, wenn du etwas Großes änderst. NyrexVJ selbst schreibt alle 30 Sekunden eine Sicherung und behält die letzten zehn.

## Proben {#build-rehearse}

1. Spiel die Show eine halbe Stunde mit echter Musik, mit laufendem Stream oder Ausgabe, und mit VRChat, falls es später auf demselben PC läuft.
2. Schau auf die Bildrate in der Statusleiste. Jede Spalte muss sie halten.
3. Öffne Zeitleiste, Check vor der Show... und arbeite ab, was er findet.
4. Schreib unter Zeitleiste, Show-Notizen... auf, was du nicht vergessen darfst. Die Notizen werden mit der Show gespeichert.

## Wenn es nicht klappt {#build-trouble}

| Was du siehst | Was du tust |
| --- | --- |
| Nach dem Laden steht in Zellen Datei fehlt | Die Datei wurde verschoben. Verknüpf sie in der [Medienverwaltung](#video/media-manager) |
| Ein Preset sieht anders aus als gespeichert | Es lädt in alle Decks und ersetzt die offene Show. Rückgängig holt die alte zurück |
| Ein Clip startet mit anderen Einstellungen, als du ihm gegeben hast | Die Einstellungen gehören zur Zelle. Ein anderer Clip in der Zelle fängt mit den Standardwerten an |
| Nur in einer Spalte bricht die Bildrate ein | Such den schweren Clip oder Effekt, siehe [Wenn es ruckelt](#stutter/stutter-find) |

<!-- part: Ton und Beat {#sound} -->

# Audio und Musik {#audio}

NyrexVJ hört auf die Musik und lässt das Bild mitgehen. Dieses Kapitel zeigt, wie du den Ton wählst, auf den es hört, wie du die Analyse einstellst und was du tust, wenn die Anzeigen stillstehen.

Dazu passen: [Nur den Ton eines Programms](#one-program-sound), [Makros, LFOs und das Beat-Raster](#modulation), [Show-Sync und Timecode](#sync) für ein Tempo aus einem DJ-Programm und [Clip-Ton](#video/clip-sound) für den Ton, den deine eigenen Clips machen.

## Eine Quelle wählen {#sources}

Wähl die Quelle im Abschnitt Audio-Eingang des Status-Fensters, oder unter Einstellungen, Audio, oder im Menü Audio.

| Quelle | Worauf sie hört |
| --- | --- |
| Systemaudio | Alles, was dein Computer abspielt, zum Beispiel Rekordbox, Serato, Spotify oder ein Browser. Unter Linux ist das Systemaudio (Standardausgabe) und jede Monitor-Quelle von PulseAudio oder PipeWire |
| Eingang | Ein Mikrofon oder ein Line-In. Unter Linux der Standardeingang und jede andere PulseAudio- oder PipeWire-Quelle |
| Demo-Signal | Ein eingebauter Beat, damit du Looks ohne Musik bauen kannst |
| Aus | Nichts. Clips und Effekte folgen stattdessen dem BPM-Takt |

Das Audio-Fenster ist ein Reiter in der Reiterleiste des Browsers. Es zeigt das Live-Spektrum, die Anzeigen für Bass, Mitten, Höhen und Pegel, die Beat-Erkennung und ein erkanntes Tempo. Liefert das gewählte Gerät einige Sekunden lang keinen Ton, sagen das das Status-Fenster und die Statusleiste und schlagen vor, etwas abzuspielen oder eine andere Quelle zu wählen.

![Das Audio-Fenster mit Spektrum und den Anzeigen für Bass, Mitten, Höhen und Pegel](audio-tab.webp)

## Geräte auf jedem System {#devices}

Dieselbe Liste erscheint im Abschnitt Audio-Eingang des Status-Fensters, unter Einstellungen, Audio und im Menü Audio. Ein Eintrag heißt Systemaudio: und ein Name für das, was ein Gerät abspielt, und Eingang: und ein Name für das, was es aufnimmt. Geräte aktualisieren im Menü Audio sucht neu, zum Beispiel nachdem du ein Interface angesteckt hast. Das Gerät, das du wählst, kommt beim nächsten Start wieder.

| System | Was du wählen kannst |
| --- | --- |
| Windows | Jedes Wiedergabegerät als Systemaudio, ohne Kabel, und jedes Aufnahmegerät als Eingang |
| Linux | Alles, was PulseAudio oder PipeWire anbietet. Eine Quelle, deren Name auf `.monitor` endet, zählt als Systemaudio. Diese Namen bleiben auch in einer deutschen Oberfläche englisch |
| macOS | Eingänge wie ein Mikrofon, ein Audio-Interface oder ein virtuelles Audiokabel |

Das Demo-Signal ist ein eingebauter Beat, der dem BPM-Feld folgt. Es macht keinen Ton und wird nicht gemerkt. Starte mit `--audio-demo`, wenn du es jedes Mal haben willst, siehe [Die Befehlszeile](#cli/cli-common).

Sagt die Meldung unter Linux, dass PulseAudio nicht da ist, installier PulseAudio oder PipeWire mit seinem PulseAudio-Server. Die Umgebungsvariable `NYREXVJ_PULSE_LIB` kann die Bibliotheksdatei nennen, die stattdessen benutzt wird. ASIO ist nicht eingebaut, weil die Lizenz nicht passt, und die Abtastrate ist 48 kHz.

## Analyse-Einstellungen {#analysis}

Du findest die Einstellungen im Audio-Fenster und unter Einstellungen, Audio.

| Einstellung | Was sie macht | Wann du sie änderst |
| --- | --- | --- |
| Verstärkung | Hebt oder senkt den Pegel, den die Analyse sieht | Senk sie, wenn die Anzeigen dauernd oben anschlagen |
| Glättung | Macht die Bänder ruhiger | Heb sie, wenn das Bild zu nervös ist |
| Beat-Schwelle | Wie leicht ein Beat gefunden wird | Senk sie, wenn in jedem Geräusch ein Beat gefunden wird |

### Das Tempo aus der Musik {#analysis-tempo}

Erkanntes Tempo zeigt die Schätzung, und Verwenden übernimmt sie einmal. BPM mit Audio synchronisieren hält das Tempo dauerhaft am erkannten Beat. Das klappt am besten mit Musik mit klarer Kick. Für eine gleichmäßige Show mit einem DJ ist es oft besser, das Tempo selbst zu tappen oder einer Clock zu folgen, siehe [Woher das Tempo kommt](#audio/beat-sources).

### Ein ruhigerer Beat mit Verbessert {#analysis-improved}

Das Feld Beat-Verfolgung wählt das Verfahren. Klassisch ist der Standard. Verbessert findet das Tempo aus jedem Schlag der letzten zehn Sekunden, eine fehlende Kick bringt es also nicht aus dem Takt. Es läuft durch eine kurze Pause weiter und hält nach anderthalb Sekunden Stille an.

- **Audio-Latenz** (minus 250 bis plus 250 ms, nur bei Verbessert) verschiebt die Beats mit einem positiven Wert nach früher und mit einem negativen nach später. Schau aufs Bild und hör auf den Ton, bis beides passt.
- **Trennung Bass und Mitten** und **Trennung Mitten und Höhen** verschieben die Grenzen der drei Bänder, anfangs 150 Hz und 2000 Hz.
- **Kanal** wählt Mischung, Links oder Rechts bei einem Gerät mit zwei Kanälen. Das hilft, wenn ein DJ auf einer Seite die Musik und auf der anderen das Vorhören schickt.

> Hinweis: Der Tracker wurde mit künstlichen Stücken getestet, nicht mit vielen echten DJ-Mixen. Musik ohne gleichmäßigen Beat bekommt eine niedrige Sicherheit, dann kommen die Beats wieder vom klassischen Erkenner.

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

Das Spektrum und die drei Bänder passen sich der Lautstärke der Musik an, sie füllen also bei einem leisen und bei einem lauten Stück denselben Bereich. Die Verstärkung wirkt auf sie weniger als auf den Pegel, der ihr direkt folgt. Ein Band steigt binnen etwa 12 ms und fällt je nach Glättung langsamer zurück.

Bei Klassisch zählen zwei Kicks, die weniger als etwa eine Viertelsekunde auseinanderliegen, als einer. Bei Verbessert feuert Kick, solange der Tracker eingerastet ist, auf seinem gleichmäßigen Raster und nicht auf einzelne Schläge und behält so durch eine kurze Pause seinen Takt.

Beide Verfahren suchen ein Tempo zwischen etwa 80 und 180 BPM. Langsamere oder schnellere Musik erscheint mit halbem oder doppeltem Tempo. Mit /2 oder x2 neben dem BPM-Feld korrigierst du das. Klassisch braucht mindestens sieben Kicks und zeigt ein Tempo erst, wenn es sich zu mindestens 50 Prozent sicher ist. Verbessert rastet bei 40 Prozent ein, und die Beat-Clock übernimmt sein Tempo erst über 55 Prozent.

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
| Steuert die Show | Eingang 1 bis 8, Mix aller Eingänge oder Sound der Clips | Eingang 1 |
| Quelle der Aufnahme | Eingang 1 bis 8, Mix aller Eingänge oder Sound der Clips | Eingang 1 |
| Verlorene Geräte wieder verbinden | an oder aus | an |

## Mehrere Eingänge und ein Mix {#multi-input}

Bis zu acht Audio-Eingänge können gleichzeitig laufen, zum Beispiel das Mischpult des DJs, ein Mikrofon und das Systemaudio.

1. Öffne Weitere Eingänge und Mix im Audio-Fenster oder unter Einstellungen, Audio.
2. Wähl ein Gerät für Eingang 2 und stell seine Verstärkung ein. Aus schaltet einen Eingang ab. Eingang 1 ist der, den du schon benutzt.
3. Wähl unter Steuert die Show, welchem Eingang das Bild folgt, oder den Mix aller Eingänge. Auch das Tempo der Show kommt von dort.
4. Wähl unter Quelle der Aufnahme, welcher Eingang in eine Aufnahme geht. Solange eine Aufnahme läuft, lässt sich das nicht ändern.

Jeder Eingang hat außerdem fünf eigene Quellen, zum Beispiel Audio 2 Bass oder Audio 3 Kick. Sie stehen in jeder Quellenliste und folgen immer ihrem eigenen Eingang. So kann ein Mikrofon einen Effekt bewegen, während die Musik einen anderen bewegt. Ein Eingang, der aus oder verloren ist, liefert 0.

### Der Mix {#multi-input-mix}

Im Mix bestimmt, ob ein Eingang in den Mix geht. Zwei Geräte laufen nie auf genau demselben Takt, deshalb macht das Programm eines davon ein wenig schneller oder langsamer. Für die Analyse ist das gut genug. Für den besten Klang in einer Aufnahme wähl einen einzelnen Eingang als Quelle der Aufnahme.

### Wenn ein Gerät verschwindet {#multi-input-lost}

Ist Verlorene Geräte wieder verbinden an (Standard), sucht das Programm ein verlorenes Gerät, während die Show weiterläuft, und verbindet es, sobald es zurück ist. Das Bild wartet nie darauf. Solange der Eingang fehlt, der die Show steuert, folgt die Show dem BPM-Takt. Ein Gerät aus der letzten Sitzung, das gerade nicht angesteckt ist, bleibt gewählt und verbindet sich, sobald es auftaucht.

> Hinweis: Mehrere Eingänge wurden mit simulierten Geräten getestet, nicht mit mehreren echten Interfaces. Probier deinen Aufbau vor der Show aus.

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

Videoclips und Audiodateien können ihren eigenen Ton über deine Soundkarte abspielen. Das ist etwas anderes als der Audio-Eingang: Es ist ein Ausgang, er ist anfangs aus, und die Analyse hört ihn nicht von selbst. Den Mixer öffnest du mit Zeitleiste, Clip-Ton.... Alles dazu steht in [Clip-Ton](#video/clip-sound).

Soll das Bild auf den Ton deiner Clips reagieren, wähl unter Steuert die Show Sound der Clips, siehe [Mehrere Eingänge und ein Mix](#audio/multi-input).

## Visuals reagieren lassen {#making-react}

Die Reaktivität stellst du an drei Stellen ein:

- Das Fenster Ebene hat zwei Slots, die Deckkraft, Skalierung, Geschwindigkeit, Farbton, Helligkeit oder Sättigung mit einem Band bewegen.
- Das Master-Fenster hat dieselben Slots für das fertige Bild.
- Jeder Effekt-Slot hat ein Band und einen Modus, siehe [Effekte](#effects/effect-react).

Bass, Mitten, Höhen und Pegel sind die Stärke dieser Teile des Spektrums von 0 bis 1, Kick ist ein kurzer Puls auf den Bass-Beats. Nimm Bass für langsames Atmen, Kick für Schläge, Höhen für Funkeln.

Manche Clips zeichnen den echten Ton: Bars, Equalizer, Spectrum Circle, Oscilloscope, Spectrum Warp und der Effekt Oscilloscope zeigen das echte Spektrum oder die echte Wellenform. Ohne Audioquelle laufen sie auf einem virtuellen Beat, der dem BPM folgt.

> Warnung: Die Aufnahme von Systemaudio hört alles, was dein Computer abspielt, auch Benachrichtigungen. Schließ Chat-Programme und schalt Systemklänge stumm, bevor eine Show beginnt.

## Wenn etwas nicht geht {#audio-problems}

- **Die Anzeigen bewegen sich nicht.** Nach etwa drei Sekunden Stille auf einem Gerät sagt der Abschnitt Audio-Eingang des Status-Fensters: "Auf diesem Gerät kommt kein Ton an. Spiele etwas über diesen Ausgang ab oder wähle eine andere Quelle." und die Statusleiste zeigt in Orange Audio: Kein Signal. Bei Systemaudio spiel etwas genau über diesen Ausgang ab, nicht über einen anderen. Bei einem Eingang prüf den Pegel des Eingangs im System und ob er stummgeschaltet ist. Wähl dann Demo-Signal: Bewegen sich die Anzeigen dort, ist das Programm in Ordnung und das Gerät die Ursache.
- **Das Gerät ist weg.** Der Abschnitt Audio-Eingang des Status-Fensters sagt "Das Audiogerät ist nicht mehr verfügbar." für Eingang 1 und "Warte auf das Gerät. Es verbindet sich von selbst wieder." für die anderen. Ist Verlorene Geräte wieder verbinden an, versucht NyrexVJ es erneut, siehe [Mehrere Eingänge und ein Mix](#audio/multi-input).
- **Beim Tempo steht Warte auf den Beat....** Klassisch braucht mindestens sieben Kicks, bevor es ein Tempo nennt, und nur, wenn es sich zur Hälfte sicher ist. Musik ohne klare Kick im tiefen Bass oder nur mit einem weichen Pad bekommt vielleicht nie eines. Probier Verbessert, heb die Beat-Schwelle an oder tappe das Tempo.
- **Das Tempo ist halb oder doppelt.** Die Analyse sucht zwischen etwa 80 und 180 BPM. Drück /2 oder x2 neben dem BPM-Feld.
- **In jedem Geräusch wird ein Beat gefunden.** Senk die Beat-Schwelle.
- **Der Beat kommt zu früh oder zu spät.** Ändere bei Verbessert die Audio-Latenz. Um die ganze Beat-Clock zu verschieben, egal woher sie kommt, nimm Latenz unter Einstellungen, Sync.
- **Die Wahl von Links oder Rechts ändert nichts.** Das Feld ist beim Demo-Signal und bei Eingängen, die Kanäle nicht trennen können, grau. Nach einer Änderung startet die Aufnahme des Geräts neu.
- **Alles reagiert auf einen Benachrichtigungston.** Systemaudio hört alles. Wähl stattdessen einen Eingang oder schalt die Systemklänge stumm.

> Tipp: Wenn ein Look nicht reagiert, prüf zuerst eine Quelle im Slot, dann die Menge, dann das Audio, siehe [Was ein Slot tut](#modulation/slots). Ein Slot mit der Menge 0 oder der Quelle Aus tut nichts.

# Nur den Ton eines Programms {#one-program-sound}

Systemaudio hört alles, was dein Rechner abspielt: die Musik, aber auch den Voicechat, VRChat und jede Benachrichtigung. Deine Visuals springen dann, wenn jemand redet. Hier steht, wie NyrexVJ nur die Musik hört, zum Beispiel nur den Browser mit YouTube Music oder nur das DJ-Programm. Dazu passen: [Audio und Musik](#audio), [Visuals reagieren lassen](#audio/making-react).

## Welcher Weg {#oneprog-which}

| Weg | Passt, wenn |
| --- | --- |
| Die anderen Programme wegschieben | Die Musik auf deinen Lautsprechern läuft und nur der Voicechat stört. In einer Minute gemacht, nichts zu installieren |
| Virtuelles Kabel | Du genau ein Programm willst und es auch selbst hören möchtest |
| Eingang eines Audio-Interfaces | Das DJ-Signal als Kabel ankommt. Das ist der sauberste Weg |

## Die anderen Programme wegschieben {#oneprog-move}

1. Öffne in Windows Einstellungen, System, Sound, Lautstärkemixer.
2. Gib dem Voicechat und VRChat ein anderes Ausgabegerät, zum Beispiel dein Headset. Die Musik bleibt auf dem Hauptgerät.
3. Öffne in NyrexVJ den Reiter Status, Abschnitt Audio-Eingang, und wähl Systemaudio mit dem Namen des Geräts, auf dem die Musik läuft.
4. Sprich im Voicechat. Die Anzeigen im Reiter Audio müssen stehen bleiben. Spiel dann Musik, jetzt müssen sie sich bewegen.

## Mit einem virtuellen Kabel {#oneprog-cable}

Ein virtuelles Kabel ist eine Soundkarte, die es nur als Software gibt. Was ein Programm hineinspielt, kommt am anderen Ende heraus. VB-CABLE ist ein kostenloses für Windows, BlackHole eines für macOS. Unter Linux legst du dir mit PipeWire oder PulseAudio selbst eins an.

1. Installier das virtuelle Kabel und starte den Rechner neu.
2. Öffne in Windows Einstellungen, System, Sound, Lautstärkemixer und stell das Ausgabegerät des Browsers oder des DJ-Programms auf das Kabel.
3. Drück in NyrexVJ im Abschnitt Audio-Eingang auf Geräte aktualisieren und wähl Systemaudio mit dem Namen des Kabels.
4. Damit du die Musik selbst hörst, öffne in Windows die Soundeinstellungen, Weitere Soundeinstellungen, Reiter Aufnahme, das Kabel, Eigenschaften, Abhören, und hak Dieses Gerät als Wiedergabequelle verwenden mit deinem Kopfhörer als Gerät an.
5. Spiel Musik ab und schau auf die Anzeigen.

> Tipp: Viele DJ-Programme können auf zwei Geräten gleichzeitig ausgeben, den Master auf deine Lautsprecher und eine Kopie auf das Kabel. Dann brauchst du Schritt 4 nicht und verlierst keine Tonqualität.

## Mit einem Audio-Interface {#oneprog-interface}

1. Verbinde den Rec-Ausgang oder einen freien Master-Ausgang des DJ-Mixers mit einem Line-Eingang deines Interfaces.
2. Wähl in NyrexVJ den Eintrag Eingang mit dem Namen des Interfaces.
3. Trägt nur eine Seite die Musik, wähl unter Einstellungen, Audio bei Kanal Links oder Rechts.
4. Stell Verstärkung so ein, dass Pegel an lauten Stellen etwa drei Viertel erreicht.

## Das solltest du sehen {#oneprog-check}

- Die Anzeigen bewegen sich mit der Musik und bleiben stehen, wenn jemand redet oder eine Nachricht kommt.
- Die Statusleiste zeigt den Namen des gewählten Geräts.
- Nach einem Neustart nimmt NyrexVJ dasselbe Gerät wieder.

## Wenn es nicht klappt {#oneprog-trouble}

| Was du siehst | Was du tust |
| --- | --- |
| Nach der Änderung bewegt sich keine Anzeige | Das Programm spielt noch auf dem alten Gerät. Viele Browser musst du nach einer Änderung im Lautstärkemixer neu starten |
| Das Kabel steht nicht in der Liste | Drück Geräte aktualisieren. Starte den Rechner neu, wenn du es gerade erst installiert hast |
| Du hörst nichts mehr | Die Musik läuft jetzt ins Kabel. Mach Schritt 4 beim Weg mit dem Kabel |
| Die Musik knackst | Stell das Kabel und deine Soundkarte auf dieselbe Rate, 48000 Hz |
| Das Bild reagiert zu spät | Stell unter Einstellungen, Audio Beat-Verfolgung auf Verbessert und beweg Audio-Latenz, bis es passt |

# Makros, LFOs und das Beat-Raster {#modulation}
Das Bild muss nicht nur der Musik folgen. Auch ein Regler, eine langsame Welle, der Beat oder ein Ereignis kann einen Wert bewegen. Dieses Kapitel erklärt Makros, LFOs, das Dashboard, die Namen, die jede Steuerung hat, und die Beat-Uhr, die alles im Takt hält.

Dazu passen: [Audio und Musik](#audio), [Steuerung: MIDI, OSC und die Webseite](#control) für MIDI und OSC, [MIDI-Controller einrichten](#midi-controller) und [Show-Sync und Timecode](#sync).
## Quellen außer der Musik {#more-sources}

Jede Stelle, die Bass, Mitten, Höhen, Pegel oder Kick folgen kann, also die zwei Slots einer Ebene, der Master und jeder Effekt-Slot, kann drei weiteren Arten von Quellen folgen.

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
| Audio-Eingänge | Audio 1 Bass bis Audio 8 Kick | Dieselben fünf Werte für jeden Eingang, siehe [Mehrere Eingänge und ein Mix](#audio/multi-input) | Bei einem Eingang, der eingeschaltet ist |
| Tonhöhe | Pitch, Note | Die Tonhöhe der Musik | Immer |
| Bewegung | LFO 1 bis 4, Makro 1 bis 8 | Die LFOs und die Makros weiter unten | Immer |
| Clip-Ton | Gruppe 1 Ton bis Gruppe 8 Ton | Der Pegel einer Gruppe im Mixer des Clip-Tons | Solange der Clip-Ton an ist |
| Crossfader | Crossfader | Die Position des Crossfaders | Immer |
| Beat | Beat, Takt | Eine Rampe von 0 bis 1 über einen Beat und über einen Takt. Der Takt ist so lang wie Schläge pro Takt im Trigger-Fenster | Immer |
| Timecode | TC-Sekunde, TC-Minute | Eine Rampe von 0 bis 1 über jede Sekunde und über jede Minute des Timecodes. 0, solange kein Timecode läuft | Immer |
| Plugins | Plugin 1 bis 8 | Eine Zahl von 0 bis 1, die ein Plugin liefert, siehe [Plugins](#plugins) | Bei einem Slot, dem unter Einstellungen, Plugins eine Quelle zugeordnet ist |
| Personen | Person anwesend, Person X, Person Y, Personengröße, Personenbewegung, Personenanzahl | Die sechs Zahlen der Personenerkennung, siehe [Personen im Kamerabild finden](#live-sources/person-detection) | Solange die Personenerkennung an ist |
| Mixxx | Mixxx-Crossfader, Mixxx spielt, Mixxx-Cue | Werte eines Mixxx-Decks, siehe [Mixxx](#sync/mixxx) | Solange Mixxx folgen an ist |

Spektrum-Skala unter Einstellungen, Audio wählt, wie das Spektrum aufgeteilt wird: Logarithmisch, Linear oder Mel. Die Animation eines Werts hat noch mehr Quellen, zum Beispiel die Maus und einen laufenden Übergang, siehe [Was den Wert antreibt](#effects/animation-sources).

## Was ein Slot tut {#slots}

Jede Ebene hat in ihrem Fenster zwei Slots für die Audio-Reaktivität, und das Master-Fenster hat zwei für das fertige Bild. Ein Slot hat eine Quelle, ein Ziel und eine Stärke von 0 bis 1.

Der Regler, den du von Hand einstellst, ist die Basis. Der Slot multipliziert die Quelle mit der Stärke und addiert das Ergebnis. Er schiebt den Wert also nur nach oben, nie nach unten. Steht die Quelle auf Aus oder die Stärke auf 0, tut der Slot nichts.

| Ziel | Was addiert wird | Das Ergebnis bleibt zwischen |
| --- | --- | --- |
| Deckkraft (am Master Pegel genannt) | der Wert | 0 und 1 |
| Skalierung | das 1,5-Fache des Werts | 0,25 und 4 |
| Geschwindigkeit | das 3-Fache des Werts | 0,1 und 6 |
| Farbton | das 0,5-Fache des Werts | minus 0,5 und plus 0,5 |
| Helligkeit | das 0,4-Fache des Werts | minus 0,5 und plus 0,5 |
| Sättigung | der Wert | 0 und 2 |

Ein Beispiel: Der Deckkraft-Regler einer Ebene steht auf 0,6, der Slot sagt Kick, Deckkraft und eine Stärke von 0,4. Bei jedem Kick springt die Deckkraft auf 1,0 und fällt auf 0,6 zurück. Der Master hat weder Skalierung noch Geschwindigkeit.

Verzögerung schiebt den Slot an eine spätere Stelle im LFO-Zyklus. Auf die Ebenen verteilen gibt jeder Ebene eine gleichmäßige Verzögerung, dann läuft eine Welle über sie. Effekte haben ein eigenes Band und einen eigenen Modus, siehe [Effekte](#effects/effect-react).

## Makros {#macros}

Ein Makro ist ein Regler, der viele Werte auf einmal bewegt.

1. Öffne das Master-Fenster, Bereich Makros und LFOs.
2. Wähl Makro 1 als Quelle eines Slots, auf einer Ebene, beim Master oder in einem Effekt. Mach das an so vielen Stellen, wie du willst.
3. Beweg den Regler Makro 1. Alles, was ihn benutzt, geht mit.

Jedes Makro lässt sich unter Einstellungen, Steuerung einem MIDI-Controller zuordnen oder per OSC unter `/nyrex/macro/1` und so weiter setzen. Die ersten acht Makros können Quelle eines Slots sein. Im Dashboard gibt es 64 Regler. Makros zurücksetzen stellt sie zurück.

## Dashboard: Regler mit Kurven {#dashboard}

Das Dashboard macht aus den Makros benannte Regler. Ein Regler bewegt bis zu 16 Steuerungen auf einmal, jede mit eigenem Bereich, eigener Richtung und eigenem Verlauf. Es gibt 64 Regler in Seiten zu acht. Es sind dieselben Makros wie im Master-Fenster.

### Einen Regler einrichten {#dashboard-knob}

1. Öffne Zeitleiste, Dashboard...
2. Gib dem Regler einen Namen mit bis zu 24 Zeichen.
3. Drück Steuerung hinzufügen... und wähl, was er bewegt. Die Liste hat ein Suchfeld.
4. Stell für jede Steuerung Ausgang von und Ausgang bis ein. Das ist der Bereich, durch den sie bewegt wird. Invertieren dreht ihn um.
5. Beweg den Schieber Wert und schau aufs Bild.

+ Drehregler im Ebenen-, Gruppen- und Clip-Fenster legt einen Regler an, der dorthin gehört und in diesem Fenster erscheint.

### Einstellungen eines Reglers {#dashboard-settings}

| Einstellung | Was sie macht |
| --- | --- |
| Quelle | Hand, MIDI, OSC oder Zeitleiste lässt den Regler dort, wo du oder ein Controller ihn hinstellt. Ein Band der Musik oder ein LFO lässt den Regler folgen |
| Eingang von, Eingang bis | Der Teil des Reglers, der zählt. Unter dem ersten Wert bleiben die Steuerungen am Anfang, über dem zweiten am Ende |
| Bereich | Projekt wirkt immer. Deck wirkt nur, solange dieses Deck gezeigt wird. Ebene bewegt nur diese Ebene, Master nur den Master und den Mixer |
| Verlauf | Beginnt als gerade Linie. Zieh einen Punkt, um ihn zu biegen, Doppelklick fügt einen Punkt hinzu, Rechtsklick entfernt ihn. Halten, Linear oder Weich ist der Weg zum nächsten Punkt. Höchstens 8 Punkte |
| Drehbereich | Lässt einen Regler mehrere Steuerungen nacheinander bewegen |

### Wer gewinnt {#dashboard-wins}

1. Deine Hand. Eine Steuerung, die du bewegst, heißt Von Hand bewegt und bleibt bei dir, bis du Zurückgeben oder Alle zurückgeben drückst.
2. Die Show-Zeitleiste. Eine Steuerung, die eine Spur hält, heißt Die Zeitleiste bewegt sie.
3. Die Regler.

Ein Wechsel des Decks oder eine Änderung am Regler gibt alle Steuerungen zurück.

### Was ein Regler ablehnt {#dashboard-refuse}

- Ein anderes Makro oder einen Regler, der ihn zurückbewegen würde, denn das wäre eine Schleife.
- Eine Steuerung, die schon ein anderer Regler bewegt, oder dieselbe Steuerung zweimal.
- Trigger und das Tempo.

Eine Steuerung eines Decks, das nicht gezeigt wird, wartet auf ihr Deck. Ein PC, der im Netzwerk einem anderen PC folgt, bewegt keine Steuerungen mit Reglern. Die Regler werden in Presets und im Projekt gespeichert und gelten für alle Decks. Rückgängig lässt sie in Ruhe.

## Steuerziele {#control-targets}

Ein Steuerziel ist etwas, das von außen bewegt werden kann: ein Regler, ein Schalter oder ein Trigger. Jedes hat einen Namen aus Teilen mit Schrägstrichen, etwa `master/level` oder `layer/2/opacity`. MIDI, OSC, die Web-Oberfläche, die Show-Zeitleiste, die Cue-Liste, die Ereignis-Automatik, die DJ-Show-Automation und das Dashboard bewegen alle dieselben Steuerziele.

Die OSC-Adresse eines Steuerziels ist sein Name mit `/nyrex/` davor, zum Beispiel `/nyrex/layer/2/opacity`. Einstellungen, Steuerung listet sie alle auf, siehe [Steuerung: MIDI, OSC und die Webseite](#control).

Es gibt drei Arten. Ein **Regler** nimmt einen Wert von 0 bis 1. Ein **Schalter** ist ab der Hälfte an. Ein **Trigger** löst einmal aus und hat keinen Wert.

| Familie | Namen | Art |
| --- | --- | --- |
| Master | `master/level`, `master/mix`, `master/bpm`, `master/hue`, `master/saturation`, `master/brightness`, `master/contrast` | Regler |
| Master-Schalter | `master/blackout`, `master/feedback-freeze` | Schalter |
| Master-Trigger | `master/tap`, `master/resync`, `master/stop`, `master/feedback-reset` | Trigger |
| Makros | `macro/1` bis `macro/64` | Regler |
| Decks und Spalten | `deck/1` bis `deck/16`, `deck/next`, `deck/previous`, `column/1` bis `column/32`, `column/next`, `column/previous`, `column/N/stop` | Trigger |
| Ebenen-Regler | `layer/L/opacity`, und dasselbe für `speed`, `scale`, `mix`, `transition-time`, `hue`, `saturation`, `brightness`, `contrast`, `camera-orbit`, `camera-tilt`, `camera-fov`, `world-x`, `world-y`, `world-z` und `world-yaw` | Regler |
| Ebenen-Schalter | `layer/L/bypass`, `solo`, `bus-a`, `bus-b`, `autopilot-next`, `autopilot-previous`, `autopilot-random` | Schalter |
| Ebenen-Trigger | `layer/L/clear`, `layer/L/previous`, `layer/L/next`, `layer/L/clip/1` bis `layer/L/clip/32` | Trigger |
| Effekte | `layer/L/fx/S/enable` (Schalter), `layer/L/fx/S/opacity` und `layer/L/fx/S/param/P` (Regler), dasselbe unter `master/fx/S/` | Schalter und Regler |
| Mixer | `mixer/crossfader` (Regler), `mixer/to-a` und `mixer/to-b` (Trigger) | Regler und Trigger |
| Clip-Ton | `sound/layer/L`, `sound/group/G` und `sound/master`, jeweils mit `level`, `mute` und (nicht am Master) `solo`, dazu die Effekt-Einstellungen, siehe [Clip-Ton](#video/clip-sound) | Regler und Schalter |

L ist die Ebene von 1 bis 16, G die Gruppe von 1 bis 8, S der Effekt-Slot von 1 bis 32 und P der Parameter von 1 bis 16. Ein Regler des Dashboards und eine Spur der Show-Zeitleiste können keinen Trigger bewegen, und keine Spur und keine Regel kann `master/bpm` bewegen.

## LFOs {#lfos}

Ein LFO ist eine Bewegung, die sich wiederholt, wie eine langsame Welle. NyrexVJ hat vier. Sie zählen Beats, also bewegen Tap, Neu sync, Pause und das Tempo sie mit, und ein Sweep läuft nie vom Beat weg. Wähl LFO 1 bis 4 als Quelle eines Slots, um einen zu benutzen.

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
| Fallende Rampe | Beginnt bei 1 und fällt gerade auf 0 |
| Kurzer Puls | 1 im ersten Achtel des Zyklus, dann 0. Ein kurzer Blitz |
| Hüpfen (Bounce) | Steigt auf 1 und hüpft wie ein Ball, bis er dort zur Ruhe kommt |
| Exponentieller Anstieg | Erst langsam, dann immer schneller hoch auf 1 |
| Weich ein- und auslaufen (Ease in and out) | Hoch und runter mit weichen Enden |
| Schritte (Steps) | Dein eigenes Muster aus 4, 8 oder 16 Schritten, eingestellt im kleinen Editor darunter |

Die Rate ist die Länge eines Zyklus in Beats: 1/4, 1/2, 1, 2, 4 (der Startwert), 8, 16 oder 32 Schläge. Phase von 0 bis 1 verschiebt den Start im Zyklus, 0,25 beginnt also ein Viertel weit drin.

Jeder LFO hat seine eigene Zufallsfolge, zwei LFOs kopieren sich also nie. Nach Neu sync beginnt die Folge wieder mit ihrem ersten Wert.

## Tempo und Beat-Clock {#tempo}

Die Beat-Uhr treibt alles an, was dem Tempo folgt. Ihre Regler sitzen in der Transportleiste:

| Regler | Was er macht |
| --- | --- |
| BPM, **-**, **+**, **/2**, **x2** | Stellen das Tempo von Hand ein |
| **Tap** oder `Leertaste` | Stellt das Tempo aus deinen Taps ein |
| **Neu sync** | Startet die Beat-Zählung wieder bei 1. Hilft, wenn das Bild um einen Beat daneben liegt |
| **Abspielen** | Lässt die Uhr wieder laufen |
| **Pause** | Friert die Uhr und alle Clip-Bewegung ein |
| **Stopp** | Hält an und beginnt die Beat-Zählung wieder bei 1 |

Das Tempo kann auch vom Audio, von MIDI-Clock, von Timecode, von Pro DJ Link oder von Ableton Link kommen, siehe [Show-Sync und Timecode](#sync).

## Tap, Neu sync und die Tempo-Grenzen {#tempo-details}

Das Tempo liegt immer zwischen 40 und 240 BPM. Das gilt für das BPM-Feld, für die Knöpfe Minus und Plus (ein BPM pro Klick), für /2 und x2 (sie bleiben an den Grenzen stehen) und für jede Sync-Quelle. Meldet eine Quelle ein Tempo außerhalb dieses Bereichs, wird ihrem Tempo nicht gefolgt.

Tap benutzt deine letzten Taps, höchstens fünf, und nimmt den mittleren Abstand zwischen ihnen. Zwei Taps geben ein erstes Tempo, mehr Taps machen es ruhiger. Eine Pause von mehr als 2 Sekunden beginnt eine neue Reihe. Jeder Tap setzt außerdem die Beat-Zählung auf den nächsten ganzen Beat.

Neben den Knöpfen zeigt die Leiste zum Beispiel Beat 3/4 (der Schlag im Takt und die Schläge pro Takt) und Phase, die Position im Beat von 0 bis 1. In einem schmalen Fenster verschwinden Teile der Leiste.

## Das Beat-Raster {#beat-grid}

Das Beat-Raster steht im Trigger-Fenster unter Beat-Raster.

- Schläge pro Takt, von 2 bis 8, legt fest, wie lang ein Takt ist.
- Verschieben mit den Knöpfen für früher und später bewegt das Raster um eine Sechzehntel-Note eines Beats. Nutz sie, wenn dein Beat leicht neben der Musik liegt.
- Auf Schlag einrasten richtet das Raster am nächsten Beat aus, ohne die Zählung zu ändern.
- Takt beginnt hier macht den nächsten Beat zum ersten Beat eines Takts.

> Tipp: Wenn die Visuals an der falschen Stelle des Takts treffen, drück Takt beginnt hier genau auf der Eins deiner Musik.

## Mehr im Trigger-Fenster {#trigger-more}

Schläge pro Takt gehört zum Projekt und wird in einer Zusammenarbeit geteilt. Quantisierung unter Clip-Start hält einen Clip, eine Spalte oder ein Deck bis zum Beat zurück, siehe [Auf den Takt starten](#clip-grid/quantize). Solange eine Audioquelle an ist, zeigt ein Bereich Tempo die Option BPM mit Audio synchronisieren und das erkannte Tempo. Alle Quellen für das Tempo stehen unter [Woher das Tempo kommt](#audio/beat-sources).

## Regeln, die auf Ereignisse reagieren {#event-rules}

Eine Quelle folgt die ganze Zeit einem Wert. Eine Regel wartet erst auf ein Ereignis und bewegt dann eine Steuerung.

- Nimm eine Quelle in einem Slot, wenn ein Wert einem Signal folgen soll, etwa eine Ebene, die mit dem Bass atmet.
- Nimm eine Regel, wenn zu einem Zeitpunkt etwas passieren soll, etwa das nächste Deck in jedem vierten Takt.

Die Ereignis-Automatik (Zeitleiste, Ereignis-Automatik...) beobachtet Ereignisse wie jeden Beat, jeden Takt, einen Regler, der sich ändert, einen Beat aus dem Audio oder einen verlorenen Timecode. Dann bewegt sie eine Steuerung, nach einer Verzögerung, einer Bedingung, einem Gate oder einem Zähler. Die Regeln sind aus, bis du den Modus auf Probelauf oder Live stellst. Mehr steht unter [Ereignis-Automatik](#timeline/timeline-events).

<!-- part: Bild und Effekte {#picture} -->

# Effekte {#effects}

Effekte verändern das Bild. Jeder Clip, jede Ebene, jede Gruppe und der Master hat eine eigene Kette von Effekten. NyrexVJ hat 237 davon, und du kannst eigene hinzufügen. Dieses Kapitel zeigt, wie die Slots funktionieren, wie ein Effekt auf die Musik reagiert und was mit transparenten Flächen passiert. Danach listet es die Effekte mit ihren Reglern auf, Gruppe für Gruppe.

Dazu passen: [Ebenen und Mischmodi](#layers), [Visuals reagieren lassen](#audio/making-react), [Effektketten](#generators/effect-chains) und [Wenn es ruckelt](#stutter).

## Effekt-Slots {#slots}

Eine Kette beginnt mit vier leeren Slots. Der Knopf + Effekt-Slot fügt weitere hinzu, bis zu 32. Die Effekte laufen vom ersten Slot bis zum letzten, die Reihenfolge ist also wichtig: Ein Blur vor einer Farbänderung sieht anders aus als eine Farbänderung vor einem Blur. Die Effekte einer Ebene verändern nur diese Ebene, die Effekte des Masters das fertige Bild.

| Teil eines Slots | Was er macht |
| --- | --- |
| Kleines Dreieck | Klappt den Slot zu und auf. Zieh es auf einen anderen Slot, um die Reihenfolge zu ändern |
| Liste | Wählt den Effekt. Tipp hinein, um zu suchen. Effekte, die dreidimensional zeichnen, tragen die Markierung [3D] |
| **B** | Umgeht den Effekt. Der Knopf leuchtet, und die Regler werden grau |
| **X** | Leert den Slot |
| Regler | Die Werte des Effekts, bis zu 16 |
| **Deckkraft** | Wie viel vom Effekt über dem Bild davor zu sehen ist. Bei 0 ändert er nichts |
| **Mischen** | Wie der Effekt über dieses Bild gelegt wird, mit den Mischmodi einer Ebene. Normal zeigt nur den Effekt |
| Audio-Reaktion | Lässt den Effekt mit der Musik gehen, siehe [Auf die Musik reagieren](#effects/effect-react) |
| Zufallswerte, Standardwerte | Würfelt neue Werte oder setzt sie zurück |

Ein Rechtsklick auf die Effekt-Liste öffnet das Menü des Slots:

| Eintrag | Was er tut |
| --- | --- |
| Effekt kopieren, Effekt einfügen | Der Effekt mit Werten, Reaktionen und Animationen, auch in eine andere Kette |
| Umbenennen..., Farbe | Ein eigener Name und eine farbige Marke, damit du den Effekt in einer langen Kette findest |
| Ab hier ein Rack bilden | Siehe [Effekt-Racks](#effects/effect-racks) |
| Presets dieses Effekts | Siehe [Presets eines Effekts](#effects/effect-presets) |
| Nach oben, Nach unten | Ändert die Reihenfolge |
| Leeren Slot oberhalb einfügen, Diesen Slot entfernen | Schafft Platz mitten in der Kette oder nimmt einen Slot weg |
| Diesen Effekt entfernen | Macht den Slot leer |

Effekte kopieren, Effekte einfügen und Effekte hinzufügen über der Kette wirken auf die ganze Kette, siehe [Effektketten kopieren](#show-tools/copy-chains). Bei eingeschaltetem hohen Kontrast tritt ein Häkchen an die Stelle von B, X und Dreieck.

Die Deckkraft lässt sich wie ein Regler über MIDI, OSC und die API als `fx/N/opacity` spielen, N ist der Slot. Die drei [Transform-Effekte](#effects/transform-effects) haben keine Deckkraft und kein Mischen.

## Effekte hinzufügen {#adding-effects}

- Öffne die Bibliothek, wechsel zu Effekte und klick einen Effekt an: Er kommt in den ersten freien Slot der gewählten Ebene.
- Zieh einen Effekt aus der Bibliothek auf einen Slot, um ihn genau dort abzulegen.
- Klick mit rechts auf einen Effekt in der Bibliothek, um ihn zu einer gewählten Ebene oder zum Master hinzuzufügen.
- Wähl einen Effekt aus der Liste im Slot selbst.

![Der Reiter Bibliothek in der Ansicht Effekte](effects-library.webp)

## Presets eines Effekts {#effect-presets}

Eine Einstellung eines Effekts, die dir gefällt, kannst du als Preset dieses Effekts behalten und auf jeder Ebene, jedem Clip oder dem Master wieder benutzen. Klick mit rechts auf den Effekt-Slot und öffne Presets dieses Effekts.

- Tipp unter Aktuelle Werte als Preset speichern einen Namen ein und drück Speichern oder `Eingabe`. Das Preset behält alles, was Effekt kopieren kopieren würde: die Werte, die Musikreaktionen und den Bypass.
- Darüber stehen die Presets des Effekts. Ein Klick lädt eines in den Slot, als ein Schritt für Rückgängig.
- Klick mit rechts auf ein Preset in der Liste und wähl Dieses Preset löschen, um seine Datei zu entfernen.

Ein Name hat bis zu 40 Buchstaben, Zahlen, Leerzeichen, - oder _. Speichern unter einem vorhandenen Namen ersetzt dieses Preset. Jeder Effekt hat seine eigene Liste mit bis zu 200 Presets, ein Preset von Blur erscheint also nur bei Blur. Die Dateien liegen im Ordner `effect_presets` des Datenordners, ein Ordner pro Effekt, mit der Endung `.nyxfxp`, und lassen sich auf einen anderen Rechner kopieren.

## Effekt-Racks: eine Gruppe von Effekten in einer Zeile {#effect-racks}

Ein Rack ist eine Gruppe von Effekten mit einer gemeinsamen Kopfzeile. So blendest oder schaltest du die ganze Gruppe mit einem Griff.

1. Klick mit rechts auf den ersten Effekt der Gruppe und wähl Ab hier ein Rack bilden, dann, wie viele Effekte dazugehören.
2. Tipp einen Namen in die Kopfzeile.
3. Stell mit dem Regler in der Zeile ein, wie viel vom Rack zu sehen ist, und mit der Liste daneben, wie es gemischt wird.

Das Häkchen vor der Zeile schaltet das ganze Rack ein und aus. Der Knopf ... hat Als Kette speichern, damit bleibt das Rack für andere Ebenen und Shows, und Rack auflösen, Effekte behalten. Eine gespeicherte Kette kommt mit Als Rack hinzufügen im Fenster [Effektketten](#generators/effect-chains) als Rack herein.

## Auf die Musik reagieren {#effect-react}

Unter den Reglern eines Slots findest du eine Band-Liste, einen Modus und ein Ziel. Wähl Bass, Mitten, Höhen, Pegel oder Kick (oder ein Makro, einen LFO, Beat oder Bar) als Band. [Alle Quellen in den Listen](#modulation/all-sources) nennt alle Möglichkeiten. Solange das Band aus ist, zeigt die Zeile nur die Worte Audio-Reaktion. Dann bestimmst du, wie es wirkt:

- **Parameter** bewegt einen Wert des Effekts, den du als Ziel wählst. Der Regler Stärke sagt, wie viel: Der Pegel des Bandes mal Stärke wird zum Regler addiert, und das Ergebnis bleibt zwischen 0 und 1. Ein Regler, der schon auf 1 steht, kann nicht weiter nach oben, stell ihn also etwas tiefer, um Platz zu lassen.
- **Gate** zeigt den Effekt nur, solange das Band laut ist, und blendet ihn in der Stille aus. Der Regler Empfindlichkeit bestimmt, wie empfindlich das Gate ist. Es ist eine Überblendung und kein harter Schalter: Bei Empfindlichkeit 0 zeigt selbst ein voller Pegel nur 40 % des Effekts, und ab etwa 0,23 zeigt ein voller Pegel den ganzen Effekt.

> Tipp: Leg einen langsamen LFO auf einen Parameter und Kick auf einen zweiten Effekt. Das Bild hat dann eine ruhige Bewegung und einen Puls zugleich.

## Einen Wert animieren {#effect-animation}

Jeder Wert eines Effekts kann sich auch von selbst bewegen.

1. Öffne Animation unter den Reglern eines Slots. Dort stehen die Werte des Effekts, jeder mit einer Liste, die auf Aus steht.
2. Wähl, was den Wert antreibt. Der Regler wird grau und zeigt ~, weil ihn jetzt die Animation setzt.
3. Stell den Bereich ein, die zwei Zahlen, zwischen denen sich der Wert bewegt.
4. Aus beendet die Animation. Der Regler hat dann wieder den Wert von vorher.

### Was den Wert antreibt {#animation-sources}

| Quelle | Was den Wert bewegt |
| --- | --- |
| Zeit | Eine Uhr. Sekunden pro Durchlauf legt fest, wie lange ein Durchlauf dauert, von 0,05 bis 60 Sekunden |
| Beats | Das Beat-Raster. Beats pro Durchlauf legt die Länge fest, von 0,25 bis 64 Beats |
| Clip-Position | Der Abspielkopf des Videos auf der Ebene, von seinem In- bis zu seinem Out-Punkt. Ein Clip ohne Abspielkopf hält den Wert dort, wo die Kurve beginnt |
| Musik | Der Pegel eines Bandes wie Bass oder Kick, aus derselben Liste wie die Musik-Reaktion |
| Musik bestimmt die Geschwindigkeit | Eine Uhr, die schneller läuft, wenn das Band laut ist, und langsamer, wenn es leise ist |
| Crossfader | Der Crossfader, von A nach B |
| Maus X, Maus Y | Die Stelle der Maus im Fenster |
| Übergang des Clips | Der Wechsel von einem Deck zum nächsten, solange er läuft |

### Wie es läuft {#animation-run}

| Einstellung | Was sie tut |
| --- | --- |
| Schleife, Hin und her, Einmal, Zufall | Von vorn beginnen, zurücklaufen, am Ende stehen bleiben oder bei jedem Durchlauf auf einen neuen Wert springen |
| Läuft die ganze Zeit, Startet mit dem Clip, Startet beim Laden der Show, Beginnt, wenn eine Spalte ausgelöst wird | Ab wann die Animation zählt |
| Phasen-Sperre | Nur bei Beats und nicht bei Läuft die ganze Zeit. An bleibt die Animation auf dem Beat-Raster. Aus startet sie genau im Moment des Starts und behält nur das Tempo |
| Rückwärts | Läuft andersherum |
| Eigener Bereich | Nur bei Musik. Nimmt statt eines Bandes den Pegel eines Teils des Spektrums, den du auswählst |
| Verstärkung | Lässt ein leises Band den Wert weiter bewegen |
| Abfall | Nur bei Musik. Wie langsam der Wert nach einer Spitze sinkt, bis zu 4 Sekunden. Aus folgt der Musik sofort |

### Die Kurve und Presets {#animation-curve}

- Die Kurve unter den Einstellungen formt den Durchlauf von links nach rechts. Ohne Punkte ist sie eine gerade Linie.
- Klick in die Kurve, um einen Punkt hinzuzufügen (bis zu 16), und zieh einen Punkt, um ihn zu verschieben. Ein Rechtsklick auf einen Punkt löscht ihn oder legt fest, wie die Kurve zu ihm kommt: Linear, Weich, Sinus, Elastisch, Hüpfen, Halten, und In-, Out- und In/Out-Fassungen davon und von Quadratic, Circular, Exponential und Back.
- Gerade Linie entfernt alle Punkte.
- Presets hebt eine Animation unter einem Namen auf und legt sie auf jeden anderen Wert, auch eines anderen Effekts. Die Dateien liegen im Ordner `animation_presets` des Datenordners, bis zu 200.

In den Effekten einer Ebene zählt Zeit ab dem Moment, in dem der Clip gestartet ist. Überall sonst, zum Beispiel auf dem Master, zählt sie die Laufzeit des Programms. Ein animierter Wert reagiert nicht zusätzlich auf die Musik. Die Animation wird mit dem Effekt, seinen Presets und der Komposition gespeichert.

## Transparente Flächen {#effect-alpha}

Eine Ebene kann transparente Flächen haben, zum Beispiel eine 3D-Szene mit Transparenter Hintergrund oder ein Bild mit Alphakanal. Ein Effekt auf so einer Ebene macht dort eins von drei Dingen.

| Was der Effekt mit einer transparenten Fläche macht | Beispiele |
| --- | --- |
| Behält sie | Verzerrungen, Spiegel und Unschärfen bewegen das Objekt samt seiner Transparenz. Farbeffekte wie Posterize oder Vibrance ändern nur das Objekt |
| Bringt Licht oder Kopien hinein | Glow, Light Rays, Anamorphic Streak, Star Burst und Line Art fügen dort mit Absicht Licht hinzu. Time Echo, Radial Blur, Prism und Shatter wiederholen oder verschmieren das Objekt dort |
| Schneidet selbst aus | Channel Mask, Chroma Key, Edge Mask, Mask Blend, Depth Mask, Auto Mask und Person Cutout machen Teile des Bildes transparent |

Die Regel dahinter: Wo die Ebene leer ist, wird die hellste Farbe, die der Effekt zeichnet, zu seiner Deckkraft. Farbe macht die Stelle sichtbar, Schwarz lässt sie transparent.

> Tipp: Füllt ein Effekt die leere Fläche und du willst das nicht, leg ihn auf eine Ebene darunter oder in die Master-Kette. Die Live-Ausgaben zeigen transparente Flächen in jedem Fall schwarz.

## Effekt-Referenz {#effect-ref}

Die nächsten Abschnitte listen jeden eingebauten Effekt in Gruppen auf. Effektnamen bleiben in jeder Sprache englisch.

- Jeder Regler geht von 0 bis 1, und die Tabellen sagen, was der echte Bereich ist, zum Beispiel "von 2 bis 16".
- Beat-Puls und Beat-Blitz fügen mit jedem Schlag der [Beat-Uhr](#modulation/tempo) eine kurze Bewegung hinzu.
- Deckkraft, Mischen und die Musikreaktion sind für jeden Effekt gleich und stehen nicht in den Tabellen.

Alles in den Tabellen wurde aus dem Programmcode gelesen. Kein Effekt wurde mit einem ähnlichen Effekt eines anderen Programms verglichen, und das Aussehen der Effekte wurde nicht auf einer Grafikkarte geprüft.

## Farbe und Ton {#ref-colour}

Diese Effekte verändern Farben und Töne und lassen die Form des Bildes in Ruhe. Vibrance gehört auch hierher und steht in [Vibrance, Channel Mask und Slit Scan](#effects/vibrance-mask-slit).

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Invert | Wandelt die Farben in ihr Gegenteil um. | **Stärke:** 0 lässt das Bild, 1 invertiert es ganz. **Beat-Blitz:** Invertiert das Bild mit jedem Beat kurz. Je höher der Wert, desto stärker der Blitz. |
| Posterize | Verringert die Zahl der Farbstufen, sodass das Bild wie ein Plakat aussieht. | **Stufen:** Anzahl der Stufen pro Farbe, von 2 bis 12. |
| Stufen (Levels) | Setzt Schwarzpunkt und Weißpunkt, Gamma und den Ausgabebereich, für alle Farben oder einen Kanal. | **Schwarz, Weiß:** Eingangswerte, die zu Schwarz und Weiß werden. **Gamma:** Mitteltöne unter 0,5 dunkler, darüber heller. **Ausgabe Schwarz, Ausgabe Weiß:** Der dunkelste und hellste Wert, der herauskommt. **Kanal:** Alle, Rot, Grün oder Blau. |
| Belichtung (Exposure) | Hellt das Bild in Blendenstufen auf oder dunkelt es ab, wie die Belichtung einer Kamera, und lässt Schwarz schwarz. | **Belichtung:** -3 bis +3 Blendenstufen, 0,5 lässt das Bild, wie es ist. **Lichter:** Hebt die hellen Teile stärker an. **Gamma:** Mitteltöne unter 0,5 dunkler, darüber heller. |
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

Diese Effekte bauen aus dem flachen Bild einen dreidimensionalen Look. Sie tragen in der Effektliste die Markierung [3D]. Sie laden kein Modell und keine 3D-Szene: Jeder von ihnen ist ein Shader, der auf das Bild seines Slots zeichnet. Viele zeigen außerhalb der Form, die sie zeichnen, Schwarz. Leg sie also dorthin, wo Schwarz in Ordnung ist, zum Beispiel auf die unterste Ebene.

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

Ein Rückkopplungs-Effekt merkt sich das Bild, das er einen Moment vorher gemacht hat, und mischt es in das nächste. So entstehen Schweife, Echos und Tunnel.

### Einfrieren und zurücksetzen {#feedback-freeze}

Hat eine Ebene oder der Master einen Rückkopplungs-Effekt, zeigt das Effekt-Rack zwei Bedienelemente. Sie wirken auf alle Rückkopplungs-Effekte zugleich und lassen sich als `master/feedback-freeze` und `master/feedback-reset` auf MIDI und OSC legen.

- **Rückkopplung einfrieren** hält jedes Rückkopplungsbild, wo es ist, während das Live-Bild weiter darübergezeichnet wird. Es wird nicht mit der Show gespeichert.
- **Rückkopplung zurücksetzen** löscht sie sofort.

### Wie lange ein Schweif hält {#feedback-time}

Ein Schweif hält bei 30, 60 oder 144 Bildern pro Sekunde gleich lang und bleibt stehen, solange die Show pausiert. Die beiden ältesten Effekte, Trails und Hue Feedback, zählen stattdessen Bilder, außer du schaltest unter Einstellungen, Leistung Trails und Hue Feedback verblassen nach Zeit ein. Ein langsames Trails kann statt Schwarz ein schwaches Grau hinterlassen. Genaue Abnahme nach Zeit an derselben Stelle nimmt das weg, aber das Bild unterscheidet sich dann etwas von älteren Shows.

### Speicher {#feedback-memory}

Jeder Rückkopplungs-Effekt hält ein Bild in der Größe seiner Ebene. Das Rückkopplungs-Budget unter Einstellungen, Leistung ist das Meiste, das sie zusammen verbrauchen dürfen: am Anfang 256 MB, mindestens 64 MB, 0 schaltet es ab. Ist es aufgebraucht, wird ein neues Bild kleiner gehalten, und der Effekt funktioniert weiter. Passt selbst das nicht, zeigt der Effekt das Live-Bild ohne Schweife.

> Warnung: Mit dem Standardbudget können die Schweife bei einer Show mit vier Ebenen in 4K kleiner als das Bild laufen. Erhöh das Budget, wenn du den Speicher hast, oder senk die Auflösung der Ebenen.

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Trails | Behält die hellsten Teile der früheren Bilder, sodass bewegte Dinge einen Schweif hinterlassen. | **Rückkopplung:** Wie viel vom alten Bild bleibt. 0 heißt kein Schweif. **Zoom:** 0,5 ist neutral. Darüber wächst der Schweif mit jedem Bild nach außen, darunter schrumpft er zur Mitte. Höchstens 6 % pro Bild. **Drehen:** 0,5 ist neutral. Dreht den Schweif mit jedem Bild, bis zu etwa 3 Grad. |
| Hue Feedback | Ein Rückkopplungs-Effekt: Er behält die früheren Bilder und dreht ihre Farben bei jedem Bild ein wenig, sodass Schweife die Farbe wechseln. | **Rückkopplung:** Wie viel vom alten Bild bleibt. 0 heißt kein Schweif. **Zoom:** 0,5 ist neutral. Darüber wächst der Schweif nach außen, darunter schrumpft er zur Mitte. **Verdrehung:** 0,5 ist neutral. Dreht den Schweif und verbiegt ihn mit einem langsamen Wackeln. **Farbdrift:** 0,5 ist neutral. Dreht die Farbe des Schweifs bei jedem Bild, bis zu etwa 10 Grad Farbton. |
| Time Echo | Ein Rückkopplungs-Effekt: Er lässt von allem, was sich bewegt hat, eine verblassende Kopie zurück. | **Halbwertszeit:** Zeit, in der die Kopie auf die Hälfte verblasst, von 0,04 bis 3 Sekunden. **Abstand:** Wie weit die Kopie weggeschoben wird, bis zu 10 % des Bildes. **Winkel:** Richtung der Verschiebung, eine volle Drehung über den Regler. **Weichheit:** Verwischt die Kopie ein wenig. |
| Motion Smear | Ein Rückkopplungs-Effekt: Er mischt das Bild langsam zum neuen hin, sodass schnelle Bewegung verschmiert. | **Verschmieren:** Halbwertszeit des Verschmierens, von 0,01 bis 1,2 Sekunden. **Schieben:** Wie weit das alte Bild rutscht, bis zu 3 % des Bildes pro Bild bei 60 Bildern pro Sekunde. **Winkel:** Richtung des Rutschens, eine volle Drehung über den Regler. **Detail:** Lässt mehr vom scharfen Live-Bild durch. |
| Feedback Transform | Ein Rückkopplungs-Effekt, der einen Tunnel macht: Das alte Bild wird bei jedem Bild gezoomt, gedreht und verschoben. | **Halbwertszeit:** Zeit, in der die Schweife auf die Hälfte verblassen, von 0,05 bis 4 Sekunden. **Zoom:** 0,5 ist neutral. Darüber wachsen die Schweife nach außen, darunter schrumpfen sie zur Mitte. Ein Kick gibt einen kleinen Zoom dazu. **Drehen:** 0,5 ist neutral. Dreht die Schweife. **Drift:** 0,5 ist neutral. Schiebt die Schweife in eine Richtung, die sich langsam dreht. |
| Accumulate | Ein Rückkopplungs-Effekt, der Licht über die Zeit sammelt, wie bei einer langen Belichtung. | **Belichtung:** Länge des Zeitfensters, von 0,1 bis 10 Sekunden. **Modus:** Drei gleiche Teile: mitteln, das Hellste halten und belichten (baut sich auf und kann Weiß erreichen). **Verstärkung:** Macht das Bild bis zu dreimal heller, bevor es gesammelt wird. **Kick-Leeren:** Wie stark ein Kick das Gesammelte wegwischt. 0 heißt nie. |

## Vibrance, Channel Mask und Slit Scan {#vibrance-mask-slit}

Vibrance fügt Farbe hinzu, wo wenig ist, und lässt kräftige Farben in Ruhe. Das Bild wird also lebendiger, ohne grell zu werden.

Channel Mask schneidet das Bild nach seinen eigenen Werten zu. Was abgeschnitten ist, wird transparent, die Ebenen darunter scheinen also durch. Auf der untersten Ebene oder in der Master-Kette erscheint es schwarz.

Slit Scan schiebt eine Spalte des Bildes über den Bildschirm. Er beginnt schwarz, füllt sich in den ersten Sekunden und bleibt stehen, solange die Show pausiert. Wie die Rückkopplungs-Effekte hält er ein Bild pro Slot und folgt dem Rückkopplungs-Budget. Verwischen die Streifen schnell, erhöh das Budget oder senk die Auflösung der Ebene.

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Vibrance | Fügt Farbe hinzu, wo wenig ist, und lässt kräftige Farben in Ruhe. | **Dynamik:** 0,5 ändert nichts, höher fügt Farbe hinzu, niedriger nimmt sie weg. **Hauttöne schützen:** 0 behandelt Hauttöne wie jede andere Farbe, 1 lässt sie, wie sie sind. **Mischung:** Mischt das Ergebnis mit dem Bild davor. |
| Channel Mask | Schneidet das Bild nach einem seiner eigenen Werte zu. Was abgeschnitten ist, wird transparent. | **Kanal:** Fünf gleiche Teile: Helligkeit, Rot, Grün, Blau und Alpha. **Schwellwert:** Wo der Schnitt liegt. **Weichheit:** Wie weich die Kante des Schnitts ist. **Invertieren:** Ab 0,5 tauschen der behaltene und der abgeschnittene Teil die Plätze. |
| Slit Scan | Liest eine Spalte des Bildes und schiebt sie über den Bildschirm, sodass Bewegung als Streifen gezeichnet wird. | **Schlitz:** Wo die Spalte (oder die Zeile) gelesen wird. **Geschwindigkeit:** Geschwindigkeit des Laufs, von 0,02 bis 2 Bildbreiten pro Sekunde. **Richtung:** Vier gleiche Teile: links, rechts, oben und unten. |

## Chroma Key und Edge Mask {#chroma-key-edge-mask}

Beide Effekte schneiden das Bild zu, auf dem sie sitzen, und machen das Abgeschnittene transparent, die Ebenen darunter scheinen also durch.

Chroma Key nimmt eine Farbe heraus, zum Beispiel das Grün eines Greenscreens. Er beurteilt die Farbe ohne ihre Helligkeit, ein dunkles und ein helles Grün werden also gleich geschnitten. Die Kante säubert er nicht, eine Person kann also einen grünen Saum behalten. Heb dann Weichheit und Toleranz ein wenig an.

Edge Mask behält nur die Linien eines Bildes.

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Chroma Key | Schneidet eine Farbe aus dem Bild aus. Was abgeschnitten ist, wird transparent. | **Farbton:** Die Farbe, die ausgeschnitten wird, rund um den Farbkreis. 0,33 ist Grün, 0,66 ist Blau, 0 ist Rot. **Toleranz:** Wie weit ein Teil von dieser Farbe entfernt sein darf, bevor er stehen bleibt. **Weichheit:** Wie weich die Kante zwischen Abgeschnittenem und Behaltenem ist. **Invertieren:** Behält nur diese Farbe und schneidet den Rest ab. |
| Edge Mask | Behält das Bild nur dort, wo es Kanten hat. Flache Flächen werden transparent. | **Schwellwert:** Wie stark eine Kante sein muss, um zu bleiben. **Weichheit:** Wie weich die Grenze ist. **Breite:** Wie weit die verglichenen Punkte auseinanderliegen, von 1 bis 6 Pixeln bei 1080p. Die Breite sieht bei anderen Größen gleich aus. **Invertieren:** Behält alles außer den Kanten. |

## Person Key und Person Cutout {#person-effects}

Zwei Effekte nutzen die Maske der Personenerkennung, siehe [Personen im Kamerabild finden](#live-sources/person-detection). Ohne Personenerkennung lassen beide das Bild unverändert durch.

- **Person Key** setzt die Person auf einen Hintergrund oder den Hintergrund auf die Person. Die Fläche außerhalb ist nicht transparent, sie ist der Hintergrund.
- **Person Cutout** macht echte Transparenz. Die Ebene ist nur dort sichtbar, wo die Person ist, und die Ebenen darunter scheinen überall sonst durch.

Nutz sie auf einer Kamera-Ebene ohne Skalierung, denn die Maske folgt dem Kamerabild. Sie kann bis zu etwa eine Fünftelsekunde hinterherhängen.

| Effekt | Was er tut | Regler |
| --- | --- | --- |
| Person Key | Nutzt die Personenmaske der Personenerkennung, um die Person zu behalten, zu ersetzen oder zu umranden. Er braucht die eingeschaltete Personenerkennung, sonst läuft das Bild unverändert durch. | **Modus:** Vier gleiche Teile: das Bild nur dort, wo die Person ist, das Bild nur dort, wo die Person nicht ist, die Person als flache Farbe und der Umriss der Person. **Weichheit:** Weichheit der Maskenkante. Im Umrissmodus legt sie auch die Breite der Linie fest. **Hintergrundfarbe:** Von Schwarz (0) bis zu einem dunklen Farbton (1) für die Fläche, die nicht gezeigt wird. Die Fläche ist nicht transparent. **Farbe:** Der Farbton, gewählt rund um den Farbkreis. Er färbt den Hintergrund, die flache Person und den Umriss. |
| Person Cutout | Behält die Ebene nur dort, wo die Person ist. Überall sonst wird sie transparent, sodass die Ebenen darunter durchscheinen. Er braucht die eingeschaltete Personenerkennung. | **Weichheit:** Weichheit der Kante des Schnitts. **Invertieren:** Zeigt die Ebene überall außer dort, wo die Person ist. |

> Hinweis: Beide Effekte wurden nur mit am Computer erzeugten Bildern und Software-Rendering ausprobiert, nicht mit einer echten Kamera, echten Bühnenlichtern oder einer Grafikkarte.

## Transform-Effekte {#transform-effects}

Transform, Slice Transform und Smooth Transform bewegen das Bild, statt es umzufärben. Es ist dieselbe Transformation, die ein Clip, eine Ebene, eine Gruppe und der Master haben, in einen Effekt-Slot gelegt, du kannst sie also an jede Stelle der Kette setzen, zum Beispiel vor einen Rückkopplungs-Effekt. [Bilder verschieben, skalieren und drehen](#layers/transform) beschreibt die Werte, die Anpassungsmodi und den Gizmo, und die Datei docs/TRANSFORM.md des Projekts hat die Einzelheiten.

Sie zeigen Felder mit echten Werten statt Reglern von 0 bis 1, und sie haben weder Deckkraft noch Mischen noch eine Zeile für die Musikreaktion. Die Werte haben keine MIDI- oder OSC-Ziele. Eine Transformation, die auf ihren neutralen Werten steht, zeichnet nichts und kostet nichts. Jeder Wert, der nicht neutral ist, kostet einen weiteren Bilddurchlauf.

| Effekt | Was er tut | Werte |
| --- | --- | --- |
| Transform | Verschiebt, skaliert und dreht das Bild an dieser Stelle der Kette. | **Position X** und **Position Y** gehen von -200 % bis 200 % des Bildes, positives Y bewegt nach oben. **Skalierung** geht von 0,05 bis 8 (bei ausgeschalteter Skalierung koppeln gibt es Skalierung X und Skalierung Y). **Drehung** geht von -360 bis 360 Grad. **Anker X** und **Anker Y** (0 bis 1) legen den Punkt fest, um den gedreht und skaliert wird. Das sind Felder mit echten Werten, keine Regler von 0 bis 1. |
| Slice Transform | Setzt das Bild an dieser Stelle der Kette in das Rechteck einer Slice einer Ausgabe. | **Slice** wählt die Slice, aufgeführt als Ausgabe 1 / Name der Slice. **Anpassung** ist Einpassen, Füllen, Strecken oder Originalgröße. Darunter stehen dieselben Felder wie bei Transform. |
| Smooth Transform | Der Transform-Effekt mit Verzögerung: Das Bild gleitet zu den Werten, statt zu springen. | **Gleiten:** **Gleiten** ist die Halbwertszeit des Gleitens, von 0 bis 4 Sekunden (4 Sekunden mal das Quadrat des Reglers): 0 folgt sofort, 0,25 sind 0,25 Sekunden, 0,5 ist 1 Sekunde und 1 sind 4 Sekunden. Darunter stehen dieselben Felder wie bei Transform. |

- Slice Transform wirkt auf eine Slice, auf mehrere Slices einer Ausgabe (mit B und S pro Slice) oder auf die ganze Ausgabe, und hat vier Spiegelungen und die Modi Maske und Invertierte Maske.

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

Auto Mask macht die dunklen Teile eines Bildes von selbst durchsichtig, so liegt ein Clip auf Schwarz ohne Key über den Ebenen darunter. Schwellwert stellt ein, wie hell ein Teil sein muss, um zu bleiben, Weichheit, wie weich die Kante ist, Invertieren behält stattdessen die dunklen Teile, und Farbe behalten auf 0 macht das, was bleibt, weiß, als Maske für die nächste Ebene.

Wie jeder Effekt kann er auf die Musik reagieren, siehe [Auf die Musik reagieren](#effects/effect-react). Er wird in einem Durchgang gezeichnet.

## Mask Blend {#mask-blend-effect}

Mask Blend stanzt das Bild mit einem Schwarzweiß-Bild aus. Weiß lässt das Bild stehen, Schwarz macht es durchsichtig, und Grau lässt es teilweise durchscheinen. Leg die Bilder in den Ordner `masks` des Datenordners (PNG oder JPEG, je bis zu 16 MB). Die Schaltfläche Masken-Ordner unter den Reglern öffnet ihn, und die Liste daneben wählt das Bild.

| Regler | Was er tut |
| --- | --- |
| Stärke | Wie stark das Bild ausstanzt. Bei null wird nichts ausgestanzt |
| Invertieren | Tauscht Schwarz und Weiß |
| Weichheit | Macht den Rand der Maske weich |
| Skalierung | Macht die Maske um die Bildmitte kleiner oder größer. Bei 0,50 füllt sie das Bild, und außerhalb einer kleineren Maske wird das Bild weggestanzt |

Das Bild wird mit seinem Dateinamen gespeichert. Auf einem anderen Computer muss die Datei auch dort im Masken-Ordner liegen. Bis dahin zeigt der Effekt Dieses Bild liegt nicht im Masken-Ordner und lässt das Bild durch. Wie du eine andere Ebene statt eines Bildes als Maske nimmst, steht unter [Die Ebenen darunter maskieren](#layers/layer-mask).

## Der Text-Effekt {#text-effect}

- Der Text-Effekt animiert pro Zeichen, Wort oder Zeile, vom Anfang, vom Ende, von der Mitte oder zufällig, mit Abstand zwischen den Teilen, und hat Hineindrehen, Hineinzoomen, Hineinfallen und Drehung.

## Motion Mask und Beat Stutter {#motion-mask}

- Motion Mask lernt den ruhigen Hintergrund und behält nur, was sich bewegt. Lernen stellt ein, wie schnell es Änderungen folgt, Maske zeigen zeigt die Maske schwarz-weiß.
- Beat Stutter wiederholt einzelne Bilder, keinen Abschnitt des Videos.

## Tiefen-Effekte {#depth-effects}

Die Effekte, deren Name mit Depth beginnt, nutzen, wie weit jeder Teil des Bildes entfernt ist. NyrexVJ berechnet das aus dem flachen Bild mit einem kleinen KI-Modell, MiDaS v2.1 small. Das ist experimentell und anfangs aus. Solange es aus ist, lassen diese Effekte das Bild unverändert durch.

1. Öffne Einstellungen, Leistung, Tiefe für Effekte und hak Tiefe für die Tiefen-Effekte berechnen (experimentell) an.
2. Das Modell ist nicht Teil von NyrexVJ, es hat 64 MB und die MIT-Lizenz. Hak Ich bin einverstanden, dass NyrexVJ sich einmal mit github.com verbindet, um diese Datei herunterzuladen an.
3. Drück Modell herunterladen. NyrexVJ prüft die Größe und eine feste Prüfsumme und nimmt keine Datei, die nicht passt. Nichts von deinem Computer wird gesendet.
4. Leg einen der Effekte auf eine Ebene.

| Effekt | Was er tut |
| --- | --- |
| Depth Blur | Hält einen Abstand scharf und macht unscharf, was davor oder dahinter liegt. Fokus ist der scharfe Abstand, Bereich, wie tief die scharfe Zone ist, Stärke, wie stark die Unschärfe wird, Qualität, wie glatt sie ist |
| Depth Fog | Legt einen Nebel über die Teile, die weit weg sind. Abstand legt fest, wo der Nebel beginnt, Dichte, wie dicht er wird, Farbton und Helligkeit seine Farbe |
| Depth Displace | Verschiebt nahe und ferne Teile in verschiedene Richtungen, was einem flachen Bild etwas Raum gibt. Stärke ist die Kraft, Richtung der Winkel, Mitte der Abstand, der an seinem Platz bleibt, Weich, wie sanft die Verschiebung ist |
| Depth Mask | Behält nur die Teile zwischen zwei Abständen und macht den Rest durchsichtig. Nah und Fern legen die beiden Abstände fest, Weichheit den Rand, Invertieren tauscht innen und außen |
| Depth View | Zeigt die Tiefe selbst, nah hell und fern dunkel. Kontrast spreizt sie, Farben macht aus dem Grau eine Farbskala, Mischung mischt sie mit dem Bild |
| Depth Pixelation | Pixelt nahe und ferne Teile mit verschieden großen Zellen. Zellen nah und Zellen fern stellen die beiden Größen ein, Mitte, wo nah in fern übergeht, Weich, wie weich die Tiefe genommen wird |
| Depth Shift | Verschiebt das Bild nach seiner Tiefe, auf Wunsch mit Farbversatz. Stärke sagt, wie weit, Richtung ist der Winkel, Trennlinie der Abstand, der stillsteht, Farbversatz zieht Rot und Blau auseinander |

- Die Tiefe ist relativ. Der nächste Teil jedes Bildes ist 1 und der fernste 0, derselbe Abstand kann also einen anderen Wert bekommen, wenn etwas näher an die Kamera kommt.
- Tiefenbilder pro Sekunde (1 bis 30, anfangs 5) legt fest, wie oft ein neues entsteht. Bis dahin bleibt das letzte stehen, etwas Schnelles hängt also nach.
- Das Modell läuft auf dem Prozessor in einem eigenen Thread, auf einer Kopie von 256 x 256 Pixeln. Die Seite zeigt, wie lange das letzte Tiefenbild gedauert hat. Auf einem Test-Computer mit 2 Kernen waren es etwa 0,46 Sekunden.
- Es gibt ein Tiefenbild für alle. Mit Tiefen-Effekten auf mehreren Ebenen entscheidet der erste, der gezeichnet wird, leg sie also auf eine Ebene oder auf den Master.

> Hinweis: Die Tiefen-Effekte wurden nur mit computererzeugten Bildern und einem Software-Renderer auf einem Linux-Computer ausprobiert. Sie wurden nicht auf einer Grafikkarte, unter Windows, mit einer Kamera oder in einem Offline-Rendering ausprobiert, und wie gut die Tiefe in einer Show aussieht, ist nicht bekannt.

## Die weiteren Effekte {#effects-more}

Die Tabellen oben erklären die älteren Effekte Regler für Regler. Die Effekte hier kamen später dazu, die meisten mit 0.128, 0.129 und 0.131. Jede Zeile sagt, was der Effekt macht, und nennt seine Regler. Alle Regler gehen von 0 bis 1, und ein Regler mit Beat oder Kick im Namen gibt Bewegung auf dem Beat dazu.

### Neon, Licht und Leuchten {#fx-neon}

| Effekt | Was er macht | Regler |
| --- | --- | --- |
| Neon Bloom | Das weiche, weite Leuchten von Neon-Footage. Am besten als letzter Effekt auf dem Master oder auf einer Ebene. | Schwellwert, Radius, Intensität, Tönung, Sättigung, Streifen, Beat-Puls |
| Audio Bloom | Ein Leuchten, das mit der Musik wächst. | Stärke, Radius, Schwellwert, Tönung |
| Neon Contour | Zeichnet die Umrisse als Neonlinien, deren Farbe wandern kann. | Schwellwert, Dicke, Glühen, Farbton, Farbton-Tempo, Beat-Blitz, Bild behalten, Sättigung |
| Reactor Glow | Ein warmes, flackerndes Leuchten, das mit der Kick pumpt. | Schwellwert, Intensität, Radius, Wärme, Kick-Puls, Flackern |
| Laser Grid | Legt ein Gitter aus Laserlinien, das zum Horizont läuft, über das Bild. | Dichte, Geschwindigkeit, Farbton, Breite, Horizont, Glühen, Beat-Blitz |
| Light Sweep | Ein Lichtband, das über das Bild wandert, auf Wunsch im Takt. | Winkel, Geschwindigkeit, Breite, Intensität, Farbton, Beat-Sync |
| Eclipse Ring | Eine dunkle Scheibe mit leuchtendem Ring vor dem Bild. | Größe, Glühen, Dunkelheit, Farbe |
| SearchLight | Dunkles Bild, über das Suchscheinwerfer wandern. | Anzahl, Größe, Geschwindigkeit, Dunkelheit, Weichheit, Tönung |
| Lens Flare | Linsenreflexe, die von den hellen Teilen ausgehen. | Intensität, Schwellwert, Geister, Tönung, Streifen |
| Bokeh | Unschärfe mit runden Lichtpunkten, wie bei offener Blende. | Größe, Lichter, Schwellwert, Mischung |
| Sparkle | Kleine Sterne funkeln auf den hellen Teilen. | Stärke, Schwellwert, Größe, Geschwindigkeit, Farbton |
| Haze | Leuchtender Dunst im unteren Teil des Bildes. | Stärke, Höhe, Farbe, Glühen |
| Hologram | Macht aus dem Bild ein flackerndes blaues Hologramm. | Farbton, Scanlines, Flackern, Jitter, Kantenglühen, Durchsichtig, Rauschen |
| Sci-Fi HUD | Ringe, Skalen und Fadenkreuz einer Anzeige über dem Bild. | Größe, Farbton, Ringe, Ticks, Datenbalken, Fadenkreuz, Rotation, Deckkraft |

### Glitch, Streifen und Blöcke {#fx-break}

| Effekt | Was er macht | Regler |
| --- | --- | --- |
| Glitch Riot | Harter Glitch aus Blöcken, Farbsprüngen und Linien, mit Ausbruch auf dem Beat. | Stärke, Blockgröße, Rate, RGB-Split, Farbwechsel, Scanlines, Beat-Burst, Rauschen |
| Meltdown | Blöcke verrutschen und brennen aus, mit jedem Beat mehr. | Chaos, Blöcke, Farbig nachbelichten, Beat |
| Bit Crush | Wenig Pixel und wenig Farben, wie ein alter Computer. | Auflösung, Farben, Jitter, Beat |
| Block Blur | Macht das Bild Block für Block unscharf. | Blockgröße, Weichzeichner, Kanten, Beat |
| Datamosh | Verschmiert bewegte Teile wie eine kaputte Videodatei. | Halten, Blockgröße, Drift, Beat-Reset |
| Pixel Sort | Sortiert helle Pixel zu Streifen. | Schwellwert, Länge, Richtung, Rückwärts |
| Beat Drops | Tropfen treffen auf dem Beat ins Bild und machen Ringe. | Stärke, Tropfen-Anzahl, Größe, Geschwindigkeit |
| Snake Slices | Streifen kriechen wie eine Schlange durch das Bild. | Streifen, Länge, Geschwindigkeit, Lücke |
| Frame Slices | Ineinanderliegende Rahmen, die sich gegeneinander drehen. | Rahmen, Schrumpfen, Rotation, Beat-Stoß |
| Melt | Das Bild läuft wie Wachs nach unten. | Stärke, Tropfen, Geschwindigkeit, Glanz |
| Prism Shards | Splitter, die das Bild versetzen und in Farben zerlegen. | Splitter, Versatz, Drehung, Regenbogen, Beat-Shuffle, Mischung |
| Shattered Pane | Eine zerbrochene Scheibe, deren Teile mit der Kick verrutschen. | Zellen, Versatz, Kantenglühen, Verschiebung, Beat-Kick |
| Static | Rauschen und laufende Streifen eines Fernsehers ohne Signal. | Stärke, Größe, Rollen, Mono |
| Interlace | Zeilen und Versatz eines alten Halbbildes. | Linien, Versatz, Dunkelheit, Geschwindigkeit |
| Rolling Shutter | Verbiegt das Bild wie eine wackelnde Handykamera. | Stärke, Geschwindigkeit, Wackeln, Beat-Stoß |
| Delay RGB | Rot, Grün und Blau ziehen jeweils eine eigene Spur. | Rot, Grün, Blau, Mischung |
| UV Offset | Verschiebt das ganze Bild oder einen Farbkanal. | Position X, Position Y, Kanal, Stärke |

### Kacheln, Mosaike und Kaleidoskope {#fx-tiles}

| Effekt | Was er macht | Regler |
| --- | --- | --- |
| Fractal Kaleido | Ein Kaleidoskop, das sich immer wieder in sich selbst faltet. | Faltungen, Zoom, Drehung, Geschwindigkeit, Versatz, Beat-Stoß |
| Bendoscope | Ein rundes Kaleidoskop mit gebogenen Keilen. | Segmente, Verdrehung, Drehung, Zoom, Rotation |
| Circles | Schneidet das Bild in Ringe, die sich gegeneinander drehen. | Ringe, Lücke, Mitte X, Mitte Y, Rotation |
| Grid Cloner | Ein Raster aus Kopien, die auf dem Beat die Plätze tauschen. | Anzahl, Lücke, Zoom, Drehung, Versatz, Beat-Shuffle |
| Linear Cloner | Kopien in einer Reihe. | Anzahl, Abstand, Größe, Winkel, Scrollen |
| Radial Cloner | Kopien im Kreis. | Anzahl, Radius, Größe, Rotation, Zur Mitte drehen |
| Triangle Mosaic | Mosaik aus Dreiecken. | Größe, Kanten, Beat-Puls |
| Image Mosaic | Mosaik aus kleinen Bildern aus dem Masken-Ordner. | Kacheln, Tönung, Lücke, Variation |
| Split Flap | Klappen drehen sich wie an einer alten Anzeigetafel. | Spalten, Zeilen, Umklappen alle, Shading |
| LED Screen | Zeigt das Bild als Wand aus LED-Punkten. | Tonhöhe, Punktgröße, Lückendunkelheit, Glühen |
| Hex Bevel Pixels | Sechseckige Kacheln mit beleuchteter Kante. | Größe, Fase, Lichtwinkel, Lücke, Beat-Blitz |
| ASCII | Zeichnet das Bild aus Buchstaben und Zeichen. | Größe, Farbe, Kontrast, Hintergrund |
| Droste Spiral | Das Bild windet sich in einer endlosen Spirale in sich selbst. | Zoom, Geschwindigkeit, Verdrehung, Wiederholen, Drehung |
| Tiny Planet | Biegt das Bild zu einem kleinen Planeten. | Zoom, Rotation, Mitte, Verdrehung, Beat-Stoß |
| Echo Zoom Burst | Kopien schießen mit der Kick auf dich zu. | Echos, Zoom, Abklingen, Rotation, Farbtonverschiebung, Beat-Kick |

### Biegen und schieben {#fx-warp}

| Effekt | Was er macht | Regler |
| --- | --- | --- |
| Suckr | Saugt das Bild in einen Punkt. | Stärke, Radius, Mitte X, Mitte Y, Verdrehung, Beat-Puls |
| Bulge Pinch | Eine Beule oder eine Delle im Bild. | Stärke, Radius, Position X, Position Y, Beat-Stoß |
| Blow | Behält die Mitte und zieht sie nach außen bis zum Rand. | Stärke, Richtung, Beat-Stoß |
| Goo | Das Bild fließt wie Schleim. | Stärke, Geschwindigkeit, Größe, Detail |
| Twist | Verdreht das Bild um seine Längsachse. | Stärke, Achse, Geschwindigkeit, Beat-Stoß |
| Kick Shockwave | Eine Druckwelle mit jeder Kick. | Stärke, Breite, Geschwindigkeit, Farbversatz, Mitte X, Mitte Y |
| Flag Wave | Das Bild hängt an einem Mast und weht im Wind. | Stärke, Wellen, Geschwindigkeit, Shading, Mast |
| Reeded Glass | Hinter geriffeltem Glas. | Rippen, Brechung, Weichzeichner, Glanzlicht, Winkel |
| Rain Glass | Hinter einer Scheibe mit laufenden Regentropfen. | Tropfen-Anzahl, Größe, Geschwindigkeit, Brechung, Nebel, Glanz |
| Displace Map | Verschiebt das Bild nach einem Bild aus dem Masken-Ordner. | Stärke, Richtung, Skalierung, Scrollen |
| Keystone | Verschiebt die vier Ecken einzeln. | Oben links X, Oben links Y, Oben rechts X, Oben rechts Y, Unten links X, Unten links Y, Unten rechts X, Unten rechts Y |
| Bounce | Das Bild prallt von den Rändern ab wie ein alter Bildschirmschoner. | Größe, Geschwindigkeit, Farbwechsel, Spur |

### Mehr 3D-Körper und Räume {#fx-3dmore}

| Effekt | Was er macht | Regler |
| --- | --- | --- |
| Cube Screen 3D | Das Bild auf einem drehenden Würfel mit Hintergrund. | Größe, Geschwindigkeit, Neigung, Abstand, Glühen, Beat-Kick, Hintergrundfarbe |
| Sphere Screen 3D | Das Bild auf einer Kugel. | Größe, Geschwindigkeit, Neigung, Glühen, Hintergrundfarbe, Beat-Stoß |
| Torus Screen 3D | Das Bild auf einem Ring. | Größe, Geschwindigkeit, Neigung, Wiederholen, Glühen, Hintergrundfarbe |
| Twisted Pillar 3D | Das Bild um eine verdrehte Säule. | Verdrehung, Geschwindigkeit, Breite, Glühen, Hintergrundfarbe |
| Video Wall 3D | Eine Wand aus vielen kleinen Bildschirmen. | Zellen, Neigung, Lücke, Flackern, Farbtonverschiebung, Beat-Blitz |
| Screen Tunnel 3D | Du fliegst durch Rahmen, die das Bild zeigen. | Geschwindigkeit, Größe, Lücke, Glühen, Nebel, Verdrehung |
| Square Tunnel Map | Ein eckiger Tunnel mit dem Bild auf den Wänden. | Tiefe, Geschwindigkeit, Drehung, Seiten, Nebel, Beat-Sprung |
| Vortex Funnel 3D | Das Bild wirbelt einen Trichter hinunter. | Verdrehung, Geschwindigkeit, Tiefe, Wiederholen, Glühen, Beat-Stoß |
| Hologram Stage 3D | Ein gekipptes Hologramm über einer Bühne. | Farbton, Scanlines, Flackern, Neigung, Glühen, Jitter |
| Mirror Ball 3D | Eine Spiegelkugel, die das Bild im Raum verteilt. | Größe, Facetten, Rotation, Lichtpunkte, Glanz, Beat-Blitz |
| Mirror Floor 3D | Das Bild steht auf einem glänzenden Boden. | Größe, Neigung, Spiegelung, Horizont, Glühen, Rotation |
| Water Mirror 3D | Das Bild steht über Wasser. | Horizont, Wellen, Geschwindigkeit, Spiegelung, Tönung |
| Voxel City 3D | Helle Teile werden zu Türmen einer Stadt. | Höhe, Größe, Neigung, Drehung, Glühen, Beat-Stoß |
| Voxelize | Das Bild aus Würfeln mit Licht von der Seite. | Größe, Tiefe, Lichtwinkel, Kanten, Beat-Stoß, Farbstufen |
| Luma Mesh 3D | Ein Netz, dessen Höhe der Helligkeit folgt. | Höhe, Dichte, Neigung, Rotation, Glühen, Bild behalten |
| Luma Waves | Linien, deren Höhe der Helligkeit folgt. | Höhe, Linien, Neigung, Dicke, Bild behalten, Geschwindigkeit |
| Point Cloud 3D | Das Bild als Punktwolke im Raum. | Dichte, Tiefe, Rotation, Neigung, Größe, Beat-Stoß, Glühen |
| Point Grid | Ein Raster aus Punkten mit Tiefe. | Dichte, Größe, Tiefe, Neigung, Rotation, Bild behalten |
| Pixels In Space | Blöcke schweben im Raum, höher, wo es hell ist. | Größe, Höhe, Neigung, Rotation, Lichtwinkel, Lücke |
| Pixel Explode 3D | Blöcke fliegen mit der Kick auseinander. | Blöcke, Explosion, Tiefe, Rotation, Beat-Kick, Lücke |
| Shard Burst 3D | Splitter fliegen mit der Kick auf dich zu. | Splitter, Explosion, Rotation, Tiefe, Beat-Kick, Kantenglühen |
| Flip Tiles 3D | Kacheln drehen sich in einer Welle um. | Zellen, Drehung, Geschwindigkeit, Streuung, Beat-Blitz, Tiefe |
| Cube Tiles | Viele kleine drehende Würfel. | Anzahl, Zoom, Neigung X, Neigung Y, Rotation, Beat-Shuffle |
| Fragment | Drehende Kopien des Bildes im Raum. | Kopien, Radius, Größe, Neigung, Rotation |
| Iterate | Kopien hintereinander, jede etwas kleiner und gedreht. | Kopien, Zoom, Drehen, Position X, Position Y, Ausblenden |
| Layer Dive 3D | Du tauchst durch Kopien des Bildes. | Ebenen, Geschwindigkeit, Streuung, Ausblenden, Rotation, Beat-Stoß |
| Slice Depth 3D | Streifen stehen in verschiedenen Tiefen. | Streifen, Tiefe, Geschwindigkeit, Neigung, Beat-Kick, Farbversatz |
| Accordion Fold 3D | Das Bild faltet sich wie ein Akkordeon. | Faltungen, Winkel, Geschwindigkeit, Schatten, Beat-Stoß |
| Ribbon Twist 3D | Das Bild auf einem sich drehenden Band. | Verdrehung, Geschwindigkeit, Breite, Glanz, Hintergrundfarbe, Beat-Stoß |
| Cloth Wave 3D | Das Bild auf bewegtem Stoff. | Stärke, Frequenz, Geschwindigkeit, Licht, Neigung, Beat-Stoß |
| Crystal Prism 3D | Ein drehendes Prisma, das das Bild in Farben zerlegt. | Größe, Brechung, Streuung, Rotation, Glanz, Beat-Stoß |
| Glass Orbs 3D | Mehrere Glaskugeln schweben vor dem Bild. | Anzahl, Größe, Brechung, Geschwindigkeit, Glanz, Beat-Stoß |
| Spike Sphere | Eine Kugel mit Stacheln aus dem Bild. | Größe, Stacheln, Länge, Rotation |
| Sphere Dots 3D | Jeder Bildpunkt ist eine kleine beleuchtete Kugel. | Größe, Lichtwinkel, Glanz, Lücke, Beat-Puls |
| Anaglyph Depth 3D | Bild in Rot und Cyan für 3D-Brillen aus Papier. | Tiefe, Versatz, Mono, Beat-Stoß, Kontrast |

### Farbe und Zeichenstile {#fx-colourmore}

| Effekt | Was er macht | Regler |
| --- | --- | --- |
| Colorize | Färbt das Bild in einer Farbe. | Farbton, Sättigung, Mischung |
| Colour Pass | Behält eine Farbe, der Rest wird grau. | Farbton, Toleranz, Weichheit, Invertieren |
| Recolour | Legt eine von acht Paletten über das Bild und kann sie durchlaufen. | Palette, Zyklus, Geschwindigkeit, Kontrast, Mischung |
| Add Subtract | Gibt Rot, Grün und Blau dazu oder nimmt sie weg. | Rot, Grün, Blau, Mischung |
| Temperature | Wärmeres oder kälteres Licht. | Wärme, Tönung, Stärke |
| Colour Match | Übernimmt die Farben eines Bildes aus dem Masken-Ordner. | Stärke, Kontrast angleichen, Helligkeit halten |
| Heat | Falschfarben wie bei einer Wärmebildkamera. | Kontrast, Versatz, Mischung |
| Night Vision | Grünes Bild eines Nachtsichtgeräts. | Verstärkung, Rauschen, Zeilen, Vignette |
| X-Ray | Umgekehrtes, bläuliches Bild wie eine Röntgenaufnahme. | Kontrast, Farbton, Kanten, Mischung |
| Old Film | Kratzer, Staub und Sepia. | Kratzer, Staub, Flackern, Sepia, Jitter, Vignette |
| Cartoon | Wenige Farben mit dunklen Umrissen. | Stufen, Kanten, Kantenbreite, Sättigung |
| Watercolour | Verläuft wie Wasserfarbe auf Papier. | Fluss, Kanten, Papier, Verlauf |
| Crosshatch | Mit dem Stift in gekreuzten Linien gezeichnet. | Abstand, Linienbreite, Farbe, Papier |
| Kuwahara | Glatte Flächen wie bei einem Ölbild. | Größe, Mischung |
| Emboss | Erhabenes Bild, wie in Metall geprägt. | Stärke, Winkel, Farbe, Mischung |
| Dilate | Helle oder dunkle Teile wachsen. | Größe, Modus, Mischung |
| Pixel High Pass | Behält nur feine Einzelheiten. | Rot, Grün, Blau, Verstärkung, Mischung |
| Snow | Schnee fällt über das Bild. | Dichte, Größe, Geschwindigkeit, Bild behalten, Schwanken |
| Warp Stars | Sterne fliegen vorbei, mit der Kick schneller. | Geschwindigkeit, Dichte, Zoom, Mischung, Kick-Puls |

### Masken, Rahmen und Transparenz {#fx-masks}

| Effekt | Was er macht | Regler |
| --- | --- | --- |
| Soft Crop | Schneidet die Ränder ab, auf Wunsch weich. | Links, Rechts, Oben, Unten, Weichheit, Rundung |
| Shape Mask | Behält nur einen Kreis, einen Stern oder eine andere Form. | Form, Größe, Weichheit, Position X, Position Y, Breite, Winkel, Invertieren |
| Wipe Mask | Deckt das Bild nach und nach auf. | Fortschritt, Form, Weichheit, Winkel, Beat-Sync, Invertieren |
| Letterbox | Schwarze Balken für ein anderes Bildformat. | Seitenverhältnis, Position, Weichheit, Senkrecht |
| Frame | Ein leuchtender Rahmen mit umlaufendem Licht. | Dicke, Rand, Rundung, Farbton, Helligkeit, Lauflicht, Lichttempo |
| Edge Blur | In der Mitte scharf, am Rand unscharf. | Stärke, Fokusgröße, Form, Dunkler |
| Drop Shadow | Ein Schatten hinter einem freigestellten Bild. | Abstand, Winkel, Weichheit, Dunkelheit |
| Long Shadow | Ein langer harter Schatten, gut für Logos. | Länge, Winkel, Dunkelheit, Ausblenden |
| Alpha Outline | Ein Umriss um ein freigestelltes Bild. | Breite, Farbton, Helligkeit, Nur Umriss |
| Alpha Glow | Ein Leuchten um ein freigestelltes Bild. | Größe, Intensität, Farbton, Sättigung |
| Alpha Feather | Macht den Rand eines freigestellten Bildes weich. | Weichheit, Schrumpfen |
| Depth Field | Behält die Teile in einer bestimmten Entfernung und macht den Rest grau oder lässt sie leuchten. Braucht [Tiefe für Effekte](#effects/depth-effects). | Modus, Abstand, Dicke, Dunkelheit, Glühen, Farbton, Invertieren |

### Zeit und Sicherheit {#fx-time}

| Effekt | Was er macht | Regler |
| --- | --- | --- |
| Freeze | Hält das ganze Bild oder Blöcke davon fest. | Stärke, Blockgröße, Rate |
| Stop Motion | Weniger Bilder pro Sekunde, auf Wunsch im Takt. | Rate, Beat-Sync, Jitter |
| Slice Delay | Streifen des Bildes kommen immer später. | Streifen, Abklingen, Richtung |
| Beat Stutter | Wiederholt einzelne Bilder in einem Raster auf dem Beat. | Raster, Halten, Jeden Takt |
| Flash Guard | Begrenzt schnelle Wechsel, Helligkeit und rote Blitze. Leg ihn ans Ende der Master-Kette. | Höchste Änderung, Höchste Helligkeit, Rotblitz-Grenze |
| Guide Grid | Raster, sicherer Bereich und Mitte zum Einrichten. | Raster, Sicherer Bereich, Mitte, Kreis, Helligkeit, Farbton |

## Optischer Fluss und Fluss-Effekte {#effect-flow}

Zwei Dinge haben mit Fluss zu tun, und sie machen Verschiedenes:

| Name | Was es ist |
| --- | --- |
| Flow Displace | Ein Effekt. Er schiebt das Bild mit einem Rauschfeld herum, das sich von selbst bewegt. Der Bewegung im Bild folgt er nicht |
| Optischer Fluss | Eine Einstellung für Videos. Er misst, wie sich ein Video zwischen zwei Bildern bewegt, und kann die Bilder dazwischen zeichnen, Bewegungsunschärfe hinzufügen oder die Bewegung zeigen. Er ist experimentell und anfangs aus, siehe [Flüssigere Bewegung mit optischem Fluss](#video/video-flow) |

Kein Effekt in der Liste misst die Bewegung eines Videos.

## Eigene Effekte {#own-effects}

Neben den eingebauten Effekten gibt es Effekte, die du selbst baust oder installierst: Knoten-Effekte aus dem Knoten-Editor (angezeigt als Node: Name) und ISF-Filter aus deinem Shader-Ordner (angezeigt als ISF: Name). Siehe [Der Knoten-Effekt-Editor](#nodes) und [Deine eigenen Shader](#shaders). Ein Plugin kann auch Video-Effekte hinzufügen, siehe [Video-Effekte](#plugins/plugin-effects). Um mehrere Effekte zusammenzuhalten, speicher sie als Kette, siehe [Effektketten](#generators/effect-chains).

# Video- und Bild-Clips {#video}

Bilder und Videos sind Clips wie alle anderen: Sie passen in jede Zelle, nehmen Effekte und Mischmodi an und reagieren auf die Musik. Dieses Kapitel sagt, welche Dateien funktionieren, was FFmpeg damit zu tun hat, was die Wiedergabe-Regler machen, wie ein Video auf den Bildschirm kommt, wie viel Videospeicher es braucht und was du prüfst, wenn eine Datei nicht abspielt.

Dazu passen: [Eigene Clips und 3D-Szenen](#own-content) für den kurzen Weg, [Die Bibliothek](#library), [Wenn es ruckelt](#stutter) und [HDR-Videos](#color/color-hdr).

## Dateien hinzufügen {#add-media}

Zieh Bilder und Videos auf das NyrexVJ-Fenster. Sie werden im Hintergrund in den Medien-Ordner kopiert und erscheinen in der Bibliothek unter Medien. Große Dateien kopierst du schneller selbst hinein: Medien-Ordner öffnen in der Bibliothek öffnet ihn, und Neu einlesen schaut noch einmal hinein.

Eine zweite Datei mit demselben Namen, aber anderem Inhalt bekommt eine Nummer, etwa `name (2).png`. Dieselbe Datei zweimal wird nur einmal hinzugefügt.

| Art | Dateitypen | Clip-Name |
| --- | --- | --- |
| Bild | PNG, JPG, JPEG, BMP, TGA, TIF, TIFF, GIF (animierte laufen) | `Image: ` und der Dateiname ohne Endung |
| Video | MP4, MOV, M4V, MKV, AVI, WEBM | `Video: ` und der Dateiname ohne Endung |
| Audio | WAV, MP3, FLAC, OGG, Opus, M4A, AAC | `Audio: ` und der Dateiname ohne Endung |

Die Endung des Dateinamens entscheidet über die Art, Groß- und Kleinschreibung spielt keine Rolle. Es werden höchstens 128 Medien-Clips aufgelistet und davon getrennt 128 Audio-Clips. Ein Preset merkt sich den Namen des Clips, es funktioniert also wieder, sobald eine Datei mit diesem Namen im Medien-Ordner liegt. Audio-Clips haben einen Ton und kein Bild, siehe [Clip-Ton](#video/clip-sound).

Bilder mit Transparenz behalten sie, ein Logo mit weichen Kanten liegt also ohne Rand über den Ebenen darunter. Das Bild wird mit seinen eigenen Proportionen in die Ebene eingepasst, nichts wird gestreckt. Der Regler Skalierung zoomt es. Der Ton von Videos spielt nur, wenn du [Clip-Ton](#video/clip-sound) einschaltest.

## Formate und Codecs {#formats}

Die Endung eines Dateinamens sagt nur, dass eine Datei ein Video ist. Ob es abspielt, hängt vom Codec darin ab und von den Bibliotheken von [FFmpeg](#video/ffmpeg) auf deinem Computer.

| Codec | So läuft er | Gut zu wissen |
| --- | --- | --- |
| HAP, HAP Alpha, HAP Q | Die komprimierten Bilder gehen unverändert an die Grafikkarte | Der günstigste Weg: fast keine Prozessorzeit und wenig Videospeicher. Er braucht eine Grafikkarte mit S3TC-Texturen, was NyrexVJ beim Start prüft. HAP Q mit Transparenz wird nicht unterstützt |
| H.264, HEVC (auch 10 Bit), AV1 | Die Grafikkarte oder der Prozessor decodiert, siehe [Den Video-Decoder wählen](#video/decoder) | Mit Testclips ausprobiert, 8 bis 16 Bit und die Chroma-Formate 4:2:0, 4:2:2 und 4:4:4 werden verarbeitet |
| VP9 | Wie H.264 | Spielt, wenn dein FFmpeg-Build es decodiert. Ein VP9-Clip war nicht unter den Testclips |
| ProRes (auch 4444 mit Alpha) | Der Prozessor decodiert | Die Grafikkarte wird nie gefragt. Mit einem Clip mit Alpha ausprobiert |
| DXV (Resolume) | Der Prozessor decodiert | Kostet viel Prozessorzeit, mach also eine HAP-Kopie, siehe [DXV-Videos](#video/dxv) |
| DNxHD, DNxHR, CineForm | Der Prozessor decodiert | Die Grafikkarte wird nie gefragt. Ob sie spielen, hängt von deinem FFmpeg-Build ab |

- **Größe.** Das Bild, das in die Effekte geht, ist an seiner längeren Seite höchstens 1920 Pixel breit. Ein größeres Video wird vollständig decodiert und herunterskaliert. Über 16384 Pixel an einer Seite wird es abgelehnt.
- **Farbe.** Farbmatrix (601, 709 oder 2020), Bereich (limited oder full) und Bittiefe kommen aus der Datei. Ohne Kennzeichnung gilt ein Bild ab 720 Zeilen als 709 und ein kleineres als 601. Was mit HDR-Dateien passiert, steht unter [HDR-Videos](#color/color-hdr).
- **Bildrate.** Sie kann konstant oder wechselnd sein. Ein Video mit 30 Bildern pro Sekunde zeigt auf einer 60-Hz-Ausgabe jedes Bild zweimal, siehe [Flüssigere Bewegung mit optischem Fluss](#video/video-flow).

> Tipp: Für Shows ist HAP die sicherste Wahl. Es braucht am wenigsten Prozessorzeit und läuft günstig rückwärts. Benutzt du H.264 oder HEVC, exportier in der Größe deiner Ausgabe. Für Rückwärtswiedergabe und Scrubben setz mindestens alle 12 Bilder einen Keyframe, zum Beispiel `ffmpeg -i in.mp4 -c:v libx264 -g 12 out.mp4`.

## FFmpeg {#ffmpeg}

Videoclips, die Umwandlung von DXV-Videos, die Aufnahme und Kameras brauchen die FFmpeg-Bibliotheken. NyrexVJ enthält sie nicht, und alles andere geht auch ohne sie. Fehlen sie, sagt das Clip-Fenster eines Videos "Video-Clips brauchen die FFmpeg-Bibliotheken" und bietet FFmpeg einrichten, FFmpeg-Ordner öffnen und Erneut prüfen an.

### NyrexVJ herunterladen lassen {#ffmpeg-download}

1. Öffne Einstellungen, Leistung und geh zu FFmpeg.
2. Drück FFmpeg herunterladen und einrichten. Ein Balken zeigt jeden Schritt, und du kannst abbrechen.
3. Spiel ein Video ab. Du musst nicht neu starten.

Der Bereich zeigt dann für die FFmpeg-Bibliotheken, den DXV-Decoder, den HAP-Encoder und den QuickTime-(MOV-)Schreiber, dass sie funktionieren, dazu die Version, die Lizenz und woher sie geladen wurden.

Ohne Druck auf den Knopf wird nichts heruntergeladen, nicht nach einem Update und nicht, wenn NyrexVJ ein DXV-Video findet. Ein FFmpeg, das schon installiert ist, wird nie angefasst. Um die Bibliotheken zu entfernen, lösch den Ordner `ffmpeg` im Datenordner.

### Was der Download prüft {#ffmpeg-checks}

| Prüfung | Was sie bedeutet |
| --- | --- |
| Quelle | Ein fertiges LGPL-Build aus dem Release des Projekts [BtbN FFmpeg-Builds](https://github.com/BtbN/FFmpeg-Builds) auf GitHub, über HTTPS, höchstens 400 MB. Eine andere Adresse wird nicht angenommen |
| Prüfsumme | Der SHA-256 muss zum veröffentlichten Wert passen. Sonst wird nichts installiert |
| Entpacken | Nur die fünf Bibliotheken und die Lizenzdatei werden herausgenommen. Unsichere Pfade, Links und verschlüsselte Einträge werden abgelehnt |
| Lizenz | Die Lizenzdatei muss der LGPL-Text sein, und das Build darf keine GPL- oder Non-free-Teile enthalten |
| Ort | Der Ordner `ffmpeg` im Datenordner. War schon einer da, bleibt er als `ffmpeg.previous` erhalten |

> Hinweis: Die Prüfsumme zeigt, dass die Datei die ist, die das Release aufführt. Sie beweist nicht, dass der Herausgeber ehrlich ist, und die Builds sind nicht signiert. Ist dir das wichtig, richte es von Hand mit einem Build ein, das du selbst geprüft hast. Die Einzelheiten stehen in docs/FFMPEG.md.

### Von Hand einrichten {#ffmpeg-by-hand}

1. Besorg dir ein Shared-LGPL-Build von FFmpeg 8.1.
2. Drück unter Einstellungen, Leistung, FFmpeg auf Von Hand einrichten, dann auf FFmpeg-Ordner öffnen. Kopier die Bibliotheken in diesen Ordner. Neben dem Programm geht auch.
3. Drück Erneut prüfen.

Unter Windows werden diese fünf Dateien gebraucht. Die Zahlen in den Namen müssen zu dem passen, womit NyrexVJ gebaut wurde, deshalb listet das Clip-Fenster eines Videos immer die genauen Namen.

```
avutil-60.dll  swscale-9.dll  avcodec-62.dll  avformat-62.dll  swresample-6.dll
```

Unter Linux sucht NyrexVJ in dem Ordner, den `NYREXVJ_FFMPEG_DIR` nennt, dann in `ffmpeg` im Datenordner, in `ffmpeg` neben dem Programm, im Ordner des Programms und zuletzt im Bibliothekspfad des Systems. Die Pakete deiner Distribution gehen, wenn ihre Nummern zur Liste im Clip-Fenster passen.

> Hinweis: Den fertigen Download gibt es für FFmpeg 8.1, für Windows und Linux auf x64 und ARM64. Ein NyrexVJ, das gegen ein älteres FFmpeg gebaut wurde, sagt, dass kein Build passt, dann richte es von Hand ein. Ausprobiert wurde der Download nur unter Linux x64.

## Wiedergabe-Regler {#playback}

Jede Video-Zelle hat ihren eigenen Abspielkopf. Die Einstellungen gehören zur Zelle, dasselbe Video kann also in einer Spalte vorwärts und in einer anderen rückwärts laufen, und sie werden im Preset gespeichert. Im Clip-Fenster findest du sie im Bereich Wiedergabe:

| Regler | Was er macht |
| --- | --- |
| Abspielen und Pause | Startet und stoppt das Video. Pause setzt das Clip-Tempo auf 0 und behält das Bild, Abspielen setzt es auf 1 |
| Ein Bild zurück und Ein Bild vor | Springt um ein Bild |
| Der Positionsregler | Zeigt Zeit und Bildnummer. Ziehen springt genau zu diesem Bild und nicht zum nächsten Keyframe |
| Startpunkt und Endpunkt | Begrenzen den Teil des Videos, der spielt. Zieh die Werte, oder drück Hier setzen, um die aktuelle Position zu übernehmen |
| Schleifenmodus | Schleife, Ping-Pong (vorwärts, dann rückwärts), Einmal, letztes Bild halten, Einmal, danach ausblenden oder Zufällige Sprünge |
| Springen alle, Sprungweite | Nur bei Zufällige Sprünge: wie oft er springt, von einem Viertel-Beat bis 64 Beats, und wie weit, als Anteil des Bereichs von In bis Out |
| Loop-Überblendung | Blendet bis zu 10 Sekunden vom Ende in den Anfang, damit die Schleife nicht springt. Nur bei Videos, die vorwärts laufen |
| Clip-Tempo und Rückwärts | Von minus 4 bis plus 4. Negative Werte spielen rückwärts, Rückwärts dreht das Vorzeichen um |
| Clip-Länge in Beats | Aus oder 0,25 bis 128 Beats. Der Bereich von Start bis Ende spielt dann in genau dieser Zahl Beats und folgt dem Tempo |
| Dauer | Solange Clip-Länge in Beats aus ist: wie lange ein Durchlauf dauert. Tipp eine Zeit ein, dann stellt sich das Clip-Tempo danach |
| Wiedergabe zurücksetzen | Zurück zu den Standardwerten für diese Zelle. Es erscheint nur, wenn etwas geändert wurde |

- Ein Clip beginnt wieder an seinem Startpunkt, wenn du ihn auslöst. Die Geschwindigkeit der Ebene, Tap und Pause bewegen ihn weiterhin, und das Clip-Tempo wird mit der Ebenen-Geschwindigkeit multipliziert.
- Mit Clip-Länge in Beats bleibt das Video im Takt, wenn du die BPM änderst, tippst oder schiebst.
- Nur Videoclips haben diese Regler. Bilder, Shader-Clips und 3D-Szenen haben keinen Abspielkopf.

### Rückwärts abspielen {#playback-backwards}

- HAP und andere Formate mit einem ganzen Bild in jedem Frame laufen leicht rückwärts.
- H.264, HEVC, AV1 und VP9 speichern ein ganzes Bild nur an ihren Keyframes. Der Decoder muss dorthin springen, vorwärts decodieren und die Bilder umgekehrt zeigen. Bei einem Keyframe alle 10 Sekunden kommt ein langsamerer Computer nicht mit.
- Kommt er nicht mit, bleibt das nächstliegende Bild stehen, und die Show läuft weiter. Am Wendepunkt von Ping-Pong siehst du vielleicht ein kurzes Ruckeln.
- Für Clips, die du rückwärts spielst oder scrubbst, nimm HAP oder exportier mit vielen Keyframes, siehe den Tipp unter [Formate und Codecs](#video/formats).

### Dasselbe Video zweimal {#playback-twice}

Ein Clip, der auf mehreren Ebenen gleichzeitig läuft, teilt sich einen Decoder. Bei gleichen Einstellungen und gleicher Startzeit schadet das nicht. Bei verschiedenen Positionen oder Richtungen können die Bilder springen. Für zwei Positionen gleichzeitig leg zwei Kopien der Datei mit verschiedenen Namen in den Medien-Ordner.

## Clip-Ton {#clip-sound}

Videoclips und Audiodateien können ihren Ton über NyrexVJ abspielen. Das ist anfangs aus und ändert weder das Bild noch die Analyse deiner Musik.

### Einschalten {#clip-sound-on}

1. Öffne Zeitleiste, Clip-Ton... und hak Ton von Clips abspielen an.
2. Wähl die Tonausgabe. Standardausgabe folgt der Wahl deines Systems. Ein gerade erst angestecktes Gerät erscheint nach Aktualisieren.
3. Spiel ein Video ab. Du hörst seinen Ton, solange es auf einer sichtbaren Ebene läuft.

Eine Audiodatei im Medien-Ordner (WAV, MP3, FLAC, OGG, Opus, M4A oder AAC) erscheint in der Bibliothek als `Audio: Name`. Leg sie in eine Zelle wie jeden anderen Clip. Sie spielt ihren Ton und zeigt kein Bild. Ohne die FFmpeg-Bibliotheken spielen nur WAV-Dateien. Mit Simulierte Ausgabe (kein Tongerät) kannst du alles ohne Soundkarte ausprobieren.

### Der Ton folgt dem Clip {#clip-sound-follow}

Position, Tempo, Schleife, Startpunkt, Endpunkt und Pause des Clips bestimmen, wo der Ton ist. Ein Clip mit doppeltem Tempo klingt eine Oktave höher. Ein Clip, der rückwärts läuft, pausiert, zu Ende ist oder auf einer verdeckten Ebene liegt, ist stumm.

Kommt der Ton zu spät, etwa bei Bluetooth-Lautsprechern, erhöh Ausgangsverzögerung ausgleichen, bis Ton und Bild zusammenpassen. Senk den Wert, wenn der Ton zu früh kommt.

### Der Mixer {#clip-sound-mixer}

Das Fenster hat einen Kanalzug für jede der 16 Ebenen, die acht Gruppen und den Master.

| Regler | Was er macht |
| --- | --- |
| Pegel | Von stumm bei -60 dB bis +12 dB. 0 dB lässt den Ton, wie er ist |
| Panorama | Schiebt den Ton nach links oder rechts. Ein Doppelklick setzt ihn zurück in die Mitte |
| Mute, Solo | Solo auf einer Ebene macht die anderen Ebenen stumm, Solo auf einer Gruppe die Ebenen außerhalb. Der Master hat kein Solo |
| Tiefen, Mitten, Höhen | Der Equalizer, plus oder minus 12 dB |
| Filter | Tiefpass oder Hochpass mit einer Grenzfrequenz |
| Effekte | Kompressor, Verzögerung und Hall, anfangs alle aus. Reihenfolge legt fest, in welcher Reihenfolge sie laufen, Dry/Wet, wie viel du hörst, Bypass schaltet die ganze Kette ohne Knacken aus |
| Zu hören auf | Nur bei Ebenen. Wählt die Tonausgabe, auf der die Ebene spielt, siehe [Weitere Tonausgänge](#video/sound-outputs) |
| Limiter | Nur beim Master. Hält die Summe unter seiner Obergrenze, damit ein lauter Mix nicht übersteuert. Er verzögert um 2 ms |
| Metronom | Ein Klick auf jedem Beat, auf dem ersten im Takt höher, mit eigener Lautstärke. Er wird nicht aufgenommen |

Unter Details siehst du für jede Ebene, wie weit der Ton vom Bild abweicht, wie viele Aussetzer es gab und wie stark der Mixer ausgelastet ist. Statistik zurücksetzen fängt neu an zu zählen.

### Die drei Effekte {#clip-sound-effects}

| Effekt | Seine Regler |
| --- | --- |
| Kompressor | Macht laute Stellen leiser. Schwellwert ist der Pegel, ab dem er arbeitet, Verhältnis, wie stark er bremst. Attack-Zeit und Release-Zeit sagen, wie schnell er zupackt und wieder loslässt. Knee macht den Einsatz weicher, Makeup hebt den Pegel wieder an. Absenkung zeigt, wie viel er gerade wegnimmt |
| Verzögerung | Wiederholt den Ton. Zeit ist der Abstand zwischen den Echos, bis 2 Sekunden, Rückkopplung, wie viele zurückkommen. Klang macht sie dumpfer. Ping-Pong wirft sie von links nach rechts |
| Hall | Fügt einen Raum hinzu. Größe legt fest, wie groß er ist, Dämpfung, wie schnell die Höhen verklingen, Vorverzögerung, wie lange der Raum mit der Antwort wartet |

### MIDI, OSC und die Zeitleiste {#clip-sound-control}

Jeder Pegel, jedes Mute und Solo und jede Effekt-Einstellung hat eine Steuer-ID, zum Beispiel `sound/layer/1/level` oder `sound/master/fx/compressor/threshold`. Mit einem Rechtsklick auf einen Regler oder Schalter lernst du einen MIDI-Regler an und siehst die OSC-Adresse. Auch die Show-Zeitleiste und das Dashboard können sie bewegen.

### Audio-Plugins {#clip-sound-plugins}

Jede Ebene, jede Gruppe und der Master können einen CLAP- oder VST3-Audioeffekt eines anderen Herstellers laufen lassen. Das ist experimentell und anfangs aus.

1. Schalt CLAP-Audio-Plugins laden auf der Seite Plugins der Einstellungen ein.
2. Leg `.clap`-Dateien in den Ordner `clap` (CLAP-Ordner öffnen) oder `.vst3`-Dateien und -Bundles in den Ordner `vst3` (VST3-Ordner öffnen) des Datenordners.
3. Drück Neu einlesen und wähl das Plugin unter Audio-Plugin in einem Kanalzug. Seine ersten 24 Regler erscheinen darunter.

Es gehen nur 64-Bit-Effekte mit Stereo- oder Mono-Ton. Instrumente werden gelistet, lassen sich aber nicht wählen, und das eigene Fenster eines Plugins wird nicht geöffnet.

> Warnung: Ein Plugin läuft in NyrexVJ selbst, ein fehlerhaftes kann das Programm also abstürzen lassen. Probier es zu Hause aus, nicht auf dem Event.

### Gut zu wissen {#clip-sound-notes}

- Soll das Bild auf den Ton der Clips reagieren, wähl unter Steuert die Show Sound der Clips, siehe [Mehrere Eingänge und ein Mix](#audio/multi-input).
- Das Fenster warnt dich, wenn ein Audio-Eingang die Ausgabe abhört, auf der der Clip-Ton läuft, denn das kann rückkoppeln.
- Der Mixer wird im Projekt gespeichert. Rückgängig nimmt Änderungen an den Effekt-Einstellungen zurück, nicht am Mixer.
- Die Effekte sind nicht Teil von Aufnahmen und Offline-Renderings.

## Weitere Tonausgänge und der Cue-Ausgang {#sound-outputs}

| Du willst | So geht es |
| --- | --- |
| Eine Ebene erst im Kopfhörer hören | Zeitleiste, Clip-Ton...: Wähl ein zweites Gerät als Cue-Ausgang. Dann drück den Cue-Knopf der Ebene. Der Cue-Ausgang spielt sie in voller Lautstärke |
| Ebenen auf verschiedene Tongeräte schicken | Clip-Ton, Weitere Tonausgaben: bis zu vier weitere, jede mit einem Gerät, einem Kanalpaar, einem Pegel und Mute. Zu hören auf wählt die Ausgabe einer Ebene |
| Andere Kanäle einer großen Soundkarte benutzen | Kanäle der Hauptausgabe legt die Hauptausgabe auf jedes Kanalpaar |
| Die Soundkarte anpassen | Clip-Ton, Abtastrate: 48 kHz, oder 44,1 kHz, wenn dein Audio-Interface oder dein DJ-Setup damit läuft |
| Aussetzer loswerden | Erhöh Tonpuffer. Automatisch passt für die meisten Geräte, ein kleinerer Wert ist schneller, ein größerer sicherer |

Abtastrate und Tonpuffer gelten erst, wenn die Ausgabe neu startet. Schalt nach einer Änderung also Ton von Clips abspielen aus und wieder an.

Eine Ebene auf einer Ausgabe ohne Gerät spielt auf der Hauptausgabe. Audio-Plugins auf einer Ebene laufen nur auf der Hauptausgabe. Der Cue-Ausgang läuft mit eigener Uhr, er kann also über lange Zeit leicht gegen die Hauptausgabe wandern. Soundkarten mit vielen Kanälen und Dante wurden nicht ausprobiert.

## Medienverwaltung {#media-manager}

Die Medienverwaltung (Zeitleiste, Medienverwaltung...) hält die Bilder, Videos und Audiodateien deines Projekts in Ordnung. Sie löscht nie eine Datei und verschiebt nie eine. Kopien gehen erst in eine temporäre Datei und werden umbenannt, wenn sie vollständig sind, eine vorhandene Datei wird nie überschrieben, und jeder Auftrag hat eine Abbrechen-Schaltfläche. Die Dateien werden im Hintergrund bearbeitet, das Bild wartet also nicht auf ein langsames Laufwerk.

**Ein Clip ohne Datei.** Ein Projekt merkt sich einen Clip über seinen Namen. Liegt die Datei beim Laden des Projekts nicht im Medien-Ordner, bleibt der Clip erhalten. Seine Zellen behalten ihre Einstellungen und zeigen Datei fehlt, und das Abspielen einer solchen Zelle tut nichts. Sobald eine Datei mit diesem Namen im Medien-Ordner liegt, funktioniert der Clip wieder, auch während das Programm läuft. NyrexVJ schaut alle 10 Sekunden nach, Jetzt prüfen schaut sofort nach.

**Fehlt** listet jeden Clip ohne Datei und sagt, wo er benutzt wird.

1. Für einen Clip wähl ihn aus, drück ... neben dem Feld, such die Datei aus und drück Verknüpfen.
2. Für viele such genauso einen Ordner aus und drück Suchen. NyrexVJ sucht im Ordner und seinen Unterordnern nach Dateien mit den Namen der fehlenden Clips und hakt die Treffer an.
3. Drück Ausgewählte verknüpfen. Die Dateien werden in den Medien-Ordner kopiert. Nichts wird überschrieben, und die Originale bleiben, wo sie sind.

**Duplikate.** Duplikate suchen vergleicht Dateien nach Größe, dann nach ihrem Anfang und Ende, dann über einen SHA-256-Hash der ganzen Datei. Wähl in einer Gruppe den Clip, der bleiben soll, und drück Markierten Clip überall benutzen: Jede Zelle in jedem Deck, die einen der anderen benutzt hat, benutzt dann den markierten Clip. Rückgängig nimmt es zurück, und keine Datei wird gelöscht.

**Sammeln.** Tipp einen Ordner ein und drück Prüfen. Die Liste zeigt, was kopiert wird, was schon da ist, was fehlt oder gesperrt ist, die Größe und den freien Platz. Dateien kopieren kopiert die Medien des Projekts in diesen Ordner, zum Beispiel für einen USB-Stick. Modelle, Szenen-Pakete und Shader gehören nicht dazu, dafür nimmst du ein [Show-Paket](#presets/show-packages).

**Ordner.** Bis zu 8 zusätzliche Ordner, zum Beispiel auf einem anderen Laufwerk, werden nach Bildern, Videos und Audiodateien durchsucht. Trag einen ein und drück Ordner hinzufügen. Ihre Dateien erscheinen als Clips und werden nur gelesen, nie verändert. Liegt derselbe Name im Medien-Ordner, wird diese Datei benutzt. Ist ein Laufwerk beim Start des Programms nicht angeschlossen, drück Ordner neu durchsuchen, sobald es da ist.

Viele Zellen und Clips auszuwählen steht unter [Viele Zellen auswählen und ändern](#clip-grid/cell-selection) und [Mehrere Clips auswählen](#library/library-select). Die Einzelheiten und Grenzen stehen in docs/MEDIA_MANAGER.md.

## Saubere Clip-Wechsel {#prewarm}

Der nächste Clip jeder Ebene wird im Hintergrund vorbereitet, ein Clip-Wechsel zeigt also kein leeres Bild. Solange sich nichts ändert, öffnet NyrexVJ die nächste gefüllte Spalte jeder Ebene und decodiert ihr erstes Bild. Wenn du den Clip auslöst, ist dieses Bild schon da.

Es kostet einen weiteren Decoder und etwa 14,5 MB Videospeicher für jeden vorbereiteten 1080p-Clip, und es gibt höchstens einen vorbereiteten Clip pro Ebene. Es ist standardmäßig an. Unter Einstellungen, Leistung, Videowiedergabe schaltet Nächsten Clip jeder Ebene vorbereiten es aus. Ist ein Speicherbudget gesetzt, sind vorbereitete Videos die ersten Clips, die NyrexVJ entlädt, wenn die Schätzung über dem Budget liegt, siehe [Grafikspeicher und Warnungen](#performance/perf-memory).

Ein Video, das 6 Sekunden auf keiner Ebene liegt, wird freigegeben und bei Bedarf wieder geladen. Ein Bild wird nach zwei Minuten freigegeben.

## Bild-Clips und Bildsequenzen {#image-clips}

Ein Bild-Clip ist ein Standbild. Er nimmt Effekte, Mischmodi und den Regler Skalierung an wie jeder andere Clip und hat keinen Abspielkopf. Er wird mit seinen eigenen Proportionen in die Ebene eingepasst, und die leeren Bereiche sind transparent. In der Bibliothek erscheinen transparente Bereiche der Vorschau als Schachbrett.

| Format | Gut zu wissen |
| --- | --- |
| PNG, TGA | Behalten ihre Transparenz |
| JPEG, BMP | Spielen, wie sie sind |
| GIF | Animierte spielen mit ihren eigenen Zeiten, immer wieder von vorn |
| TIFF | Unkomprimiert oder mit LZW, Deflate oder PackBits gepackt, in Grau, RGB, RGBA oder mit Palette, 1 bis 16 Bit. CMYK, YCbCr und Gleitkomma werden abgelehnt |
| WebP, SVG und andere | Werden nicht als Clips aufgelistet. Wandle sie zuerst in PNG um |

Eine Datei darf höchstens 256 MiB groß sein und ein Bild höchstens 8192 Pixel an einer Seite haben. Lädt eins nicht, sagen das Clip-Fenster und der Tooltip in der Bibliothek Laden fehlgeschlagen und den Grund, in beiden Oberflächensprachen auf Englisch, zum Beispiel "image dimensions exceed the limit" oder "image could not be decoded". Erneut versuchen lädt die Datei noch einmal.

### Ein Ordner mit nummerierten Bildern {#image-sequences}

Ein Ordner im Medien-Ordner mit nummerierten Bildern, zum Beispiel `shot_0001.png`, `shot_0002.png` und so weiter, wird ein Videoclip mit dem Namen des Ordners. Er läuft mit 30 Bildern pro Sekunde und hat alle Regler eines Videos, du kannst sein Tempo also ändern.

- Die Namen müssen bis zur Nummer gleich sein, mit gleich vielen Ziffern und derselben Endung. Liegen mehrere Reihen in einem Ordner, spielt die längste.
- Das braucht die FFmpeg-Bibliotheken, und jedes Bild wird beim Abspielen von der Platte gelesen. Mach aus einer langen Reihe oder aus großen Bildern ein HAP-Video mit dem [Stapelkonverter](#video/batch-converter). Dort stellst du auch die Bildrate ein.

> Tipp: Zieh nie Hunderte einzelne Bilder auf das Fenster. Jedes würde ein eigener Clip, und die Bibliothek listet höchstens 128 Medien-Clips.

## Videos mit Transparenz {#video-alpha}

Ein Video kann einen Alphakanal haben, der sagt, wie durchsichtig jeder Pixel ist. NyrexVJ behält ihn: HAP Alpha, ProRes 4444 und andere Formate, deren Bilder eine Alphaebene haben, funktionieren. Jede Ebene wird mit vormultipliziertem Alpha gemischt, ein Clip mit weichen Kanten liegt also ohne Rand über den Ebenen darunter. Das Clip-Fenster sagt "Hat Transparenz" für ein solches Video.

- H.264- und HEVC-Dateien haben keinen Alphakanal. Für Transparenz nimm HAP Alpha, das auch am günstigsten zu spielen ist, oder ProRes 4444.
- HAP Q hat keine Transparenz, und HAP Q mit Transparenz wird nicht unterstützt, weder zum Abspielen noch für die Umwandlung von DXV-Videos. Ein DXV-Video mit Alpha wird zu HAP Alpha.
- Ein Video mit Alphaebene decodiert immer der Prozessor, auch mit Hardware bevorzugen. Die Bilder eines Hardware-Decoders haben keine Alphaebene. Der Bericht über den Videoweg nennt diesen Grund `alpha-plane`, siehe [Der Bericht über den Videoweg](#video/video-path).
- Ob die Transparenz in einer Aufnahme ankommt, hängt vom Aufnahmeformat ab, siehe [Offline-Render](#recording/record-offline).

> Hinweis: Transparenz wurde mit Testclips (HAP Alpha, ProRes 4444 und ein FFV1-Clip mit Alpha) mit Software-Rendering ausprobiert, nicht auf einer echten Grafikkarte. Probier jede neue Datei vor der Show mit ihrem echten Hintergrund aus.

## DXV-Videos {#dxv}

DXV-Videos aus Resolume kosten viel Prozessorzeit, weil nur der Prozessor sie dekodieren kann. NyrexVJ macht im Hintergrund HAP-Kopien davon und spielt die Kopien. Eine HAP-Kopie braucht fast keine Prozessorzeit und viel weniger Videospeicher.

1. Öffne Einstellungen, Leistung, DXV-Videos in HAP umwandeln.
2. Wähl den Importmodus. Am Anfang steht er auf Nachfragen: Eine Karte zeigt die DXV-Videos in deiner Bibliothek, und du entscheidest mit Umwandeln oder Jetzt nicht.
3. Arbeite weiter. Das Original spielt, bis die Kopie fertig ist, dann wechselt der Clip ohne Lücke.

> Warnung: Wandle vor der Show um, nicht währenddessen. Jedes Video kostet einmal Prozessorzeit, und auf einem schwachen Rechner sieht man das im Bild.

| Einstellung | Was sie tut |
| --- | --- |
| Importmodus | Aus wandelt nie um, Nachfragen wartet auf deine Antwort, Automatisch wandelt jedes DXV-Video um, das es findet. Angesehen werden nur `.mov`-Dateien |
| Bibliothek jetzt umwandeln | Sieht noch einmal die ganze Bibliothek an, egal welcher Modus gilt |
| HAP-Format | Automatisch nimmt HAP für Videos ohne Transparenz, HAP Q für High Quality und HAP Alpha für Videos mit Transparenz. Eine eigene Wahl gilt nur, wenn sie das Bild so erhält, wie es ist |
| Größenlimit des Zwischenspeichers | Am Anfang 4 GB. Ist er voll, werden die am längsten nicht benutzten Kopien zuerst gelöscht. Eine Kopie, die spielt, wird nie gelöscht |
| Zwischenspeicher-Ordner öffnen, Zwischenspeicher leeren | Zeigt die Kopien (`cache/hap` im Datenordner) oder löscht sie alle. Dann spielen wieder die Originale |

### Gut zu wissen {#dxv-notes}

- Originale werden nur gelesen und nie verändert. Eine verschobene oder umbenannte Datei findet ihre Kopie wieder, eine geänderte nicht.
- Die Kopie behält Größe, jedes Bild mit seiner Zeit, die Transparenz und die Farben. NyrexVJ prüft sie gegen das Original, bevor es sie benutzt.
- Scheitert eine Umwandlung oder lässt sich eine Kopie nicht abspielen, spielt das Original weiter.
- Dafür braucht es ein FFmpeg mit DXV-Decoder, HAP-Encoder und MOV-Schreiber. Einstellungen, Leistung, FFmpeg zeigt, ob deins sie hat, siehe [FFmpeg](#video/ffmpeg).
- Für Tests gab es nur eine kleine DXV-Datei ohne Transparenz. Zeigt ein Video falsche Farben oder verliert es seine Transparenz, wandle es in deinem Schnittprogramm in HAP um.

## Stapelkonverter: viele Videos zu HAP {#batch-converter}

Der Stapelkonverter macht aus vielen Videos auf einmal HAP-Dateien, alle mit denselben Einstellungen. Die Originale werden nie verändert.

1. Öffne Einstellungen, Leistung und drück Stapelkonverter....
2. Stell ein, wohin die Kopien kommen und wie sie aussehen, siehe Tabelle. Neue Videos in der Liste übernehmen diese Einstellungen.
3. Tipp unter Videodatei oder Ordner einen Pfad ein oder such ihn aus und drück den Knopf zum Hinzufügen daneben. Ein Ordner bringt alle seine Videos mit. Ein Ordner mit nummerierten Bildern wird zu einem Video.
4. Drück Start. Stopp beendet es, Liste leeren macht die Liste leer.

| Einstellung | Was sie tut |
| --- | --- |
| Speichern in | Neben jedes Video, In diesen Ordner oder In einen Unterordner mit dem Namen des Presets |
| Dateiname | {name} ist der Name des Videos, {preset} das Preset und {size} die Größe, zum Beispiel {name}_{size}. Die Datei endet auf .mov |
| Größe | Größe beibehalten, 3840 x 2160, 1920 x 1080, 1280 x 720 oder Eigene Größe |
| Strecken, Einpassen, Füllen | Einpassen behält das ganze Bild und ergänzt durchsichtige Balken, Füllen deckt die ganze Größe ab und schneidet die Ränder ab |
| Format | Automatisch, HAP, HAP Alpha oder HAP Q |
| Start bei, Ende bei | Nimmt nur einen Teil jedes Videos |
| Bildrate von Bildfolgen | Wie schnell nummerierte Bilder laufen |
| Preset speichern, Preset laden... | Hebt das alles unter einem Namen auf |

Ein Rechtsklick auf ein Video in der Liste wandelt es noch einmal mit einem anderen Preset um. Die Kopien behalten den Ton, wenn eine MOV-Datei sein Format aufnehmen kann, sonst steht im Protokoll, warum eine Datei stumm ist.

## Den Video-Decoder wählen {#decoder}

Ein Video kann der Prozessor oder die Grafikkarte decodieren. Die Startwerte passen für die meisten Computer. Du findest sie unter Einstellungen, Leistung, Videowiedergabe:

| Einstellung | Was sie macht | Start |
| --- | --- | --- |
| Video-Decoder | Automatisch lässt die Grafikkarte H.264, HEVC, AV1 und VP9 ab 1280 x 720 decodieren und hält kleine Videos und leichte Codecs auf dem Prozessor, wo sie weniger kosten. Hardware bevorzugen versucht immer zuerst die Grafikkarte. Software erzwingen benutzt sie nie, gut zum Vergleichen oder wenn ein Treiber Probleme macht | Automatisch |
| Grafikkarte für die Decodierung | Automatisch probiert jede Karte, die mit dem meisten Speicher zuerst. Wählst du eine, wird nur diese benutzt, und der Prozessor übernimmt, was sie nicht decodieren kann. Welche Karte das Bild zeichnet, ändert das nicht | Automatisch |
| Videofarben auf der Grafikkarte umrechnen | Spart viel Prozessorzeit. Schalt es nur aus, wenn ein Video falsche Farben zeigt | An |
| HAP-Videos komprimiert hochladen | HAP geht unverändert an die Grafikkarte, der günstigste Weg, Video abzuspielen. Kann die Karte keine komprimierten Texturen nehmen, macht der Prozessor die Arbeit | An |

Hardware-Decodierung testen spielt ein winziges Testvideo mit H.264, HEVC und AV1 auf jeder Schnittstelle jeder Grafikkarte. Die Tabelle sagt für jede Funktioniert, Nicht unterstützt oder Fehlgeschlagen, und mit der Maus auf einem Eintrag siehst du, warum. Karte und Treiber entscheiden, was geht, diese Tabelle ist also die Liste für deinen Computer.

### Videos, die auf dem Prozessor bleiben {#decoder-never}

- DXV, ProRes, DNxHD, DNxHR und CineForm, weil keine Grafikkarte sie decodiert.
- Videos mit Transparenz, weil die Bilder eines Hardware-Decoders keine haben.
- Jedes Video, bei dem der Hardware-Decoder scheitert. Das Clip-Fenster listet dann jede Schnittstelle und Karte auf, die probiert wurde, mit dem Grund.

Der Test benutzt winzige 8-Bit-Videos. Ein 10-Bit-Video oder ein sehr großes kann also scheitern, wo die Tabelle Funktioniert sagt. VP9 hat kein Testvideo und wird erst probiert, wenn eins spielt.

### Die Reihenfolge der Schnittstellen {#decoder-order}

| System | Reihenfolge |
| --- | --- |
| Windows | Direct3D 11 (D3D11VA), DXVA2, NVIDIA CUDA, Intel QSV |
| Linux | NVIDIA CUDA (NVDEC), VA-API, Intel QSV, VDPAU |

Mit einer gewählten Karte werden nur die Schnittstellen benutzt, die auf ihr laufen: Direct3D 11 und VA-API auf jeder Karte, CUDA und VDPAU auf NVIDIA, QSV auf Intel. DXVA2 kann keine Karte benennen und wird dann übersprungen.

> Warnung: Die Hardware-Decodierung wurde in den Tests auf keiner echten Grafikkarte gemessen. Scheitert etwas, übernimmt der Prozessor. Probier deine eigenen Dateien vor einer Show aus, mit Hardware-Decodierung testen und im Video-Monitor.

## Der Bericht über den Videoweg {#video-path}

Jedes Video sagt, welchen Weg es zum Bildschirm nimmt und warum. Schau dort nach, wenn ein Video mehr kostet, als du erwartest, oder wenn du ein Problem meldest.

| Wo | Was du siehst |
| --- | --- |
| Clip-Fenster | Weg und Grund |
| Einstellungen, Leistung, Videos, Tooltip eines Videos | Dasselbe, dazu die Zeiten, die Grafikkarten und die Kopien |
| Bericht über den Videoweg kopieren unter dieser Tabelle | Legt alles in die Zwischenablage, auf Englisch, für einen Fehlerbericht |

Es gibt drei Wege:

| Weg | Was mit einem Bild passiert | Kopien eines Bildes |
| --- | --- | --- |
| Der Prozessor decodiert, das Bild wird aus dem Speicher hochgeladen | Der Prozessor decodiert. Die Farbebenen gehen an die Grafikkarte, die sie umrechnet. Ein Video, das die Shader nicht kennen, oder mit ausgeschalteter Farbumrechnung, rechnet der Prozessor nach RGBA um | 2 |
| Die Grafikkarte decodiert, das Bild wird in den Arbeitsspeicher kopiert und erneut hochgeladen | Die Grafikkarte decodiert, das Bild wird als NV12 oder P010 in den Arbeitsspeicher kopiert, erneut hochgeladen und auf der Grafikkarte umgerechnet | 3 |
| Komprimierte HAP-Bilder werden unverändert hochgeladen | Die komprimierten Blöcke gehen an die Grafikkarte, ohne entpackt zu werden | 2, aus komprimierten Daten |

Die Zeile Grund nennt die Ursache, zum Beispiel:

- Software erzwingen ist gewählt, die Grafikkarte decodiert nicht.
- Automatisch lässt Bilder unter 1280 x 720 oder einen leichten Codec auf dem Prozessor, weil das Zurückkopieren mehr kosten würde, als der Decoder spart.
- Keine Grafikkarte decodiert diesen Codec, zum Beispiel DXV oder ProRes, oder das Video hat einen Alphakanal.
- Ein HAP-Video geht über den Prozessor, weil HAP-Videos komprimiert hochladen aus ist, die Grafikkarte keine komprimierten Texturen anzeigen kann oder die Datei eine Variante hat, die der direkte Weg nicht nimmt.
- Auf diesem Computer hat kein Hardware-Decoder funktioniert, oder er ist während der Wiedergabe ausgefallen.

### Die Zahlen im Tooltip {#video-path-numbers}

| Zahl | Was sie bedeutet |
| --- | --- |
| Latenz entlang des Wegs | Die Zeit, die der Computer pro Bild zum Decodieren, Kopieren und Hochladen braucht. Es ist nicht die Zeit, bis das Bild auf dem Bildschirm ist |
| Decodierende und zeichnende Grafikkarte | Ob dieselbe Karte beides macht, verschiedene Karten oder nicht feststellbar |
| Kopien | Wie oft die Bilder kopiert wurden |
| Änderung des Videospeichers | Was das Öffnen des Videos belegt hat. Nur mit NVIDIA- und AMD-Treibern |
| Upload-Zeiten | Median, 95. und 99. Perzentil und schlechtester Wert der letzten 120 Bilder |

### Das Bild auf der Grafikkarte lassen {#video-on-card}

Normalerweise wird ein Bild eines Hardware-Decoders über den Arbeitsspeicher kopiert, etwa 3 MB bei 1080p und 12 MB bei 4K mit 8 Bit. Unter Windows gibt es in Einstellungen, Leistung, Videowiedergabe die Option **Hardware-Bilder auf der Grafikkarte lassen (experimentell)**, anfangs aus, die diese Kopie spart.

- Sie wirkt bei 8-Bit-Videos, die eine NVIDIA-Karte decodiert, und nur, wenn dieselbe Karte auch zeichnet.
- 10-Bit-Videos, AMD- und Intel-Karten, Linux, Videos mit Transparenz und Videos mit optischem Fluss bleiben beim normalen Weg.
- Geht etwas schief, kehrt das Video von selbst zum normalen Weg zurück, und der Tooltip nennt den Grund.
- Beim Umschalten werden die laufenden Videos neu geöffnet, mach das also nicht während einer Show.

> Hinweis: Diese Option wurde ohne Windows-Computer und ohne NVIDIA-Karte gebaut, und keine Zahl eines Hardware-Decoders wurde je an einer echten Grafikkarte genommen. Spiel deine Videos vor einer Show einmal mit und einmal ohne sie und vergleich die Bilder.

## Videospeicher und das Budget {#video-memory}

Jedes Video braucht Speicher auf der Grafikkarte, und eine Show mit vielen Ebenen kann ihn aufbrauchen. Der Video-Monitor unter Einstellungen, Leistung, Videos zeigt für jedes eine Schätzung, zum Beispiel:

| Video | Geschätzter Videospeicher |
| --- | --- |
| H.264, 1080p | 13,8 MB |
| 4 Videos H.264, 1080p | 55,4 MB |
| H.264, 4K | 31,6 MB |
| HAP, 1080p | 2,0 MB |
| HAP Alpha oder HAP Q, 1080p | 4,0 MB |
| HAP, 4K | 7,9 MB |

Der Monitor teilt ihn in Bilder, Farbebenen, Komprimiert (HAP) und Upload-Puffer auf. Was der Treiber von sich aus dazulegt und die Bilder in einem Hardware-Decoder sind nicht dabei.

Ist der Speicher knapp, hilft das hier, das Stärkste zuerst:

1. Nimm HAP. Vier HAP-Videos in 1080p brauchen weniger als ein H.264-Video.
2. Stell unter Einstellungen, Leistung ein Speicherbudget (0 = aus) ein. Liegt die Schätzung darüber, werden Clips entladen, die nicht spielen: zuerst vorbereitete Videos, dann Bilder, dann 3D-Szenen. Ein Clip, der spielt, wird nie entladen. Andere Programme wie VRChat sieht das Budget nicht, siehe [Grafikspeicher und Warnungen](#performance/perf-memory).
3. Schalt Nächsten Clip jeder Ebene vorbereiten aus. Es hält etwa 14,5 MB für jeden vorbereiteten 1080p-Clip.
4. Senk die Ebenen-Auflösung, siehe [Renderqualität](#performance/perf-quality).
5. Schalt Videofarben auf der Grafikkarte umrechnen aus. Das spart Speicher und kostet Prozessorzeit.

> Hinweis: Die Zahlen stammen von einem Testcomputer mit Software-Rendering. Auf einer echten Karte entscheidet der Treiber. Nur NVIDIA- und AMD-Treiber melden eigene Zahlen, und die Seite Leistung zeigt sie, wenn es sie gibt.

## Proxy-Kopien für einen schwachen Laptop {#proxy-copies}

Mit kleinen Kopien deiner Videos bereitest du eine Show auf einem schwachen Laptop vor. Der Show-Rechner spielt die Originale.

1. Öffne Einstellungen, Leistung, Proxy-Kopien.
2. Stell die Breite der Kopien ein und drück Proxy-Kopien aller Videos erstellen.
3. Setz das Häkchen bei Proxy-Kopien abspielen. Jetzt laufen die kleinen Kopien statt der Originale.
4. Nimm auf dem Show-Rechner das Häkchen weg. Proxy-Kopien löschen gibt den Speicherplatz wieder frei.

## Wenn eine Datei nicht lädt oder beschädigt ist {#video-failures}

Eine schlechte Datei stoppt nie die Show. Ein Clip, der nicht spielen kann, zeigt nichts, und das Programm sagt, warum. Das Clip-Fenster zeigt "Laden fehlgeschlagen" mit einem Text, und der Tooltip des Bibliothekseintrags zeigt dasselbe. Erneut versuchen lädt die Datei noch einmal. Die Texte von Laden fehlgeschlagen sind in beiden Oberflächensprachen auf Englisch.

| Was du siehst | Was es bedeutet | Was du tun kannst |
| --- | --- | --- |
| Die Zelle zeigt Datei fehlt | Die Datei des Clips liegt nicht im Medien-Ordner. Der Clip und die Einstellungen seiner Zellen bleiben erhalten, und das Abspielen der Zelle tut nichts | Leg eine Datei mit demselben Namen zurück. NyrexVJ schaut alle 10 Sekunden nach. Oder verknüpf eine Datei in der Medienverwaltung, siehe [Medienverwaltung](#video/media-manager) |
| "FFmpeg is not available" | Die FFmpeg-Bibliotheken fehlen | Richte FFmpeg ein, siehe [FFmpeg](#video/ffmpeg) |
| "the video file cannot be opened" oder "the video has no readable streams" | Die Datei ist leer, hat ihren Index verloren oder ist keine Datei, die FFmpeg öffnen kann | Kopier oder exportier die Datei neu |
| "the file contains no video picture" | Die Datei hat keine Videospur, sie hat zum Beispiel nur Ton | Nimm einen Audioclip oder exportier das Video neu |
| "this FFmpeg has no decoder for" und ein Codec-Name | Dein FFmpeg-Build kann diesen Codec nicht decodieren | Exportier das Video als HAP oder H.264, oder nimm ein FFmpeg-Build mit dem Decoder |
| "the video size is not supported" | Das Video ist an einer Seite größer als 16384 Pixel | Exportier es kleiner |
| "the file is cut short or damaged, no picture could be read" | Die Datei endet vor ihrem ersten Bild, zum Beispiel eine Kopie, die auf halbem Weg stehen blieb, oder ein Download, der nicht fertig wurde. Bei Hardware-Decodierung wird zuerst der Prozessor-Decoder gefragt und sagt dasselbe | Kopier die Datei noch einmal vollständig |
| Der Video-Monitor sagt "die Datei ist abgeschnitten oder beschädigt, nur ein Teil lässt sich lesen" | Die Datei gibt einige Bilder und endet dann zu früh. Der Clip spielt, was da ist, und läuft darüber in einer Schleife | Kopier die Datei noch einmal vollständig |

So beurteilt NyrexVJ eine Datei:

- Eine Datei, die gar kein Bild gibt, stoppt den Clip. Die Ebene zeigt nichts, und das Protokoll nennt die Datei und den Fehler.
- Eine Datei, deren letztes Bild viel früher kommt, als sie angibt, gilt als abgeschnitten.
- Lässt sich eine Datei nicht mehr lesen, etwa weil ein Laufwerk verschwunden ist, erscheint der Hinweis, und NyrexVJ schaut weiter nach. Der Clip läuft weiter, sobald die Datei zurück ist.

Spielt ein Video, ruckelt aber, schau in den Video-Monitor unter Einstellungen, Leistung, Videos. Verworfen zählt Bilder, die übersprungen wurden, um mitzuhalten, und Zu spät zählt Bilder, die nicht rechtzeitig fertig waren. Die üblichen Abhilfen sind eine HAP-Version der Datei, eine Grafikkarte, die decodiert, siehe [Den Video-Decoder wählen](#video/decoder), oder ein kleineres Video.

> Tipp: Spiel vor einer Show jedes Video einmal ganz auf dem Computer ab, der die Show fährt. Eine Datei auf einem USB-Stick oder einem Netzlaufwerk kann erst scheitern, wenn das Laufwerk langsam oder getrennt ist. Kopier die Dateien auf den Computer oder benutz Sammeln in der Medienverwaltung.

## Flüssigere Bewegung mit optischem Fluss {#video-flow}

Ein Video mit 30 Bildern pro Sekunde zeigt auf einer 60-Hz-Ausgabe jedes Bild zweimal, und Zeitlupe zeigt jedes Bild viele Frames lang. Der optische Fluss misst, wie sich das Bild zwischen zwei Videobildern bewegt, und zeichnet die Bilder dazwischen. Er ist experimentell und anfangs aus.

Öffne Einstellungen, Leistung, Optischer Fluss (experimentell) und wähl einen Modus:

| Modus | Was er macht |
| --- | --- |
| Bilder dazwischenrechnen | Erzeugt ein neues Bild für die Zeit zwischen zwei echten. Ein Clip mit 30 Bildern pro Sekunde läuft bei 60 Hz flüssig, und Zeitlupe ruckelt nicht mehr |
| Bewegungsunschärfe | Zieht das Bild entlang seiner Bewegung. Verschluss (%) legt fest, wie stark, 0 ist keine, 100 die ganze Zeit zwischen zwei Bildern, 50 der Startwert |
| Bewegungsvektoren anzeigen | Zeichnet die gemessene Bewegung als Farbe, nur zum Prüfen |

| Einstellung | Was sie macht |
| --- | --- |
| Qualität | Schnell, Ausgewogen (am Anfang) oder Fein. Feiner findet kleine und schnelle Bewegungen besser und braucht mehr Prozessorzeit. Kommt der Computer nicht mit, geht NyrexVJ von selbst eine Stufe herunter und schaltet es für dieses Video zuletzt ab |
| Grafikspeicher-Grenze (MB) | Für alle Videos zusammen, 32 bis 2048, anfangs 256. Ein Video, das mehr braucht, wird ohne optischen Fluss gezeigt |
| Schnelle Blenden und Belichtungswechsel nicht als Szenenschnitt werten | Anfangs aus. Behält die Bewegung bei einer Blende, einem Blitz oder einem Belichtungssprung |

Die Liste unter den Einstellungen zeigt jedes laufende Video mit seinem Zustand, seiner Stufe, der Zeit und dem Speicher, den es braucht. Die Zeile Grund sagt, warum ein Video normal gezeigt wird.

### Was du erwarten kannst {#video-flow-expect}

- Ein Bild, das genau auf einem echten Bild liegt, bleibt unverändert. Nur die Bilder dazwischen sind neu.
- Ein harter Schnitt bleibt ein Schnitt. Eine schnelle Abblende auf Schwarz kann als Schnitt gelesen werden und hält dann das Bild.
- Wo sich die Bewegung nicht gut messen lässt, zum Beispiel am Rand eines bewegten Objekts, wird das näherliegende echte Bild gezeigt, und ein weicher Hof kann zu sehen sein.
- Videos, die rückwärts laufen, direkt hochgeladene HAP-Videos und Lücken in den Bildzeiten werden wie vorher gezeigt.

> Hinweis: Der optische Fluss wurde nur mit erzeugten Clips und Software-Rendering getestet. Probier ihn mit deinen eigenen Clips und deiner eigenen Grafikkarte aus, bevor du ihn in einer Show benutzt.

## Eine Person ausschneiden {#person-cutout}

NyrexVJ kann Personen in einem Live-Kamerabild finden und daraus ausschneiden. Das Bild muss von einer Kamera, einer NDI-Quelle oder einem Netzwerk-Stream kommen, nicht aus einer Videodatei.

1. Schalt es unter Einstellungen, Leistung, Personenerkennung (experimentell) ein.
2. Wähl das Verfahren. Hintergrund-Differenz (ohne Modell) lernt in den ersten Momenten die leere Szene und braucht eine Kamera, die sich nicht bewegt. KI-Modell (einmaliger Download nötig) geht auch vor einem wechselnden Hintergrund, markiert aber die auffälligsten Dinge, also manchmal auch einen Stuhl.
3. Leg den Effekt Person Cutout auf die Ebene der Kamera. Die Ebenen darunter scheinen überall durch, wo keine Person ist. Person Key setzt dort stattdessen einen Hintergrund ein.

> Warnung: Die Maske folgt dem Kamerabild, so wie es hereinkommt. Lass die Kamera-Ebene in ihrer normalen Größe und Lage. Die Maske kann bis zu eine Fünftelsekunde hinterherhängen, eine schnelle Bewegung zieht also nach.

Alle Einstellungen, der Download und die Grenzen stehen unter [Personen im Kamerabild finden](#live-sources/person-detection).

## Kameras, Capture-Karten und Streams {#capture-clips}

Auch Kameras, Capture-Karten, NDI, Spout und Netzwerk-Streams sind Clips, aber keine Dateien. Sie haben ein eigenes Kapitel: [Kameras und Capture-Karten](#live-sources/cameras), [Netzwerk-Streams](#live-sources/network-streams), [NDI-Eingang](#live-sources/ndi-input) und [Spout-Eingang](#live-sources/spout-input).

# Farbe: LUTs, HDR-Videos und die Anzeige {#color}

Für die meisten Shows brauchst du dieses Kapitel nie. Das normale Bild von NyrexVJ ist 8 Bit sRGB, und das passt für VRChat, Monitore und die meisten Projektoren. Hier findest du die Werkzeuge drumherum: einen Look aus einer LUT-Datei, das Umrechnen von HDR-Videos, eine Anzeige-Einstellung für jede Ausgabe, 10 Bit und HDR-Signale und eine Komposition der Ebenen in linearem Licht.

Dazu passen: [Ausgaben, Mapping und OBS](#outputs), [Video- und Bild-Clips](#video) und [Das Master-Fenster](#master) für die normale Farbkorrektur.

## Wie NyrexVJ mit Farbe umgeht {#color-model}

Jedes Bild in NyrexVJ liegt auf dieselbe Art vor. Es ist 8-Bit-RGBA mit der sRGB-Kurve und den Rec.-709-Farben (dasselbe wie sRGB), und Weiß ist 1,0. Ebenen, die Komposition und das Hauptbild werden so gemacht, und Ebenen werden in diesen gespeicherten Werten gemischt. Ein Video wird mit seiner eigenen Farbmatrix und seinem Wertebereich in dieses Bild umgerechnet. Die Seite docs/COLOR.md listet Weg für Weg auf, was welche Bittiefe behält.

Keines der Werkzeuge unten ist nötig, und sind alle aus, sieht eine Show genauso aus wie vorher. Die Tabelle sagt, wofür jedes Werkzeug da ist und worauf es anfangs steht.

| Du willst | Nimm | Wo | Anfangs |
| --- | --- | --- | --- |
| Einen Look aus einem Grading-Programm | Farbstufe mit LUT (experimentell) | Einstellungen, Leistung, Farbe | Aus |
| Weichere Verläufe nach einer LUT | LUT-Ausgabe mit Dithering | Einstellungen, Leistung, Farbe, unter LUT-Stärke | Aus |
| Flaue, graue HDR-Videos normal aussehen lassen | HDR-Videos auf SDR abbilden (Tone Mapping) | Einstellungen, Leistung, Farbe | An nach einer Neuinstallation, aus bei einer Einstellungsdatei, die früher geschrieben wurde |
| Spitzenhelligkeit und Farben eines HDR-Videos aus seiner Datei nehmen | Spitzenhelligkeit und Primärfarben aus der Videodatei übernehmen | Einstellungen, Leistung, Farbe, unter Spitzenhelligkeit des Videos (Nits) | Aus |
| Überblendungen und Add, die sich wie Licht verhalten | Komposition in linearem Licht (experimentell) | Einstellungen, Leistung, Farbe | Aus |
| Einen Bildschirm oder Projektor, der auf Display P3, Rec. 2020 oder Gamma 2.4 steht | Anzeige dieses Ausgangs | Einstellungen, Ausgabe, in der Farbe der Ausgabe | Rec. 709 und sRGB, das ändert nichts |

Die Farbstufe, die HDR-Optionen und das lineare Licht sind Einstellungen des Programms. Ein Preset oder ein Show-Paket trägt sie nicht, eine Show, die du auf einen anderen Computer mitnimmst, sieht also so aus, wie die Einstellungen dieses Computers es sagen. Die Anzeige einer Ausgabe gehört zum Venue-Setup, siehe [Venue-Setups](#outputs/venues).

> Hinweis: Damit zwei Projektoren zueinander passen, nimm die Farbregler der Ausgabe und der Slice, siehe [Kantenüberblendung und Farbe](#outputs/blending). Die Werkzeuge in diesem Kapitel tun das nicht.

## Ein Look aus einer .cube-Datei {#color-lut}

Eine LUT ist eine Tabelle, die jede Farbe in eine andere umrechnet. Grading-Programme geben damit einen Look an andere Programme weiter. NyrexVJ liest 3D-Tabellen im `.cube`-Format, das DaVinci Resolve, Adobe-Programme und viele andere ausgeben.

1. Hak unter Einstellungen, Leistung, Farbe Farbstufe mit LUT (experimentell) an. Darunter erscheinen die LUT-Regler.
2. Drück LUT-Ordner öffnen, kopier deine `.cube`-Datei in den Ordner und drück Liste aktualisieren.
3. Wähl die Datei bei LUT-Datei. Der erste Eintrag, Keine LUT, lässt die Stufe ohne Look an.
4. Stell LUT-Stärke von 0 bis 1 ein. 0 ist das Originalbild, 1 der volle Look.

- **Wo sie wirkt:** einmal auf das fertige Hauptbild, nach dem Deck-Übergang und vor den Ausgaben, NDI, Spout und der Aufnahme. Alles, was das Programm verlässt, hat sie also. Die Transparenz bleibt, wie sie ist. Es gibt eine LUT für das ganze Programm.
- **Eine neue Fassung der Datei:** Hat sie denselben Namen, schalt die Stufe aus und wieder ein, oder wähl eine andere Datei und dann wieder die erste.
- **Was sie kostet:** Zusätzlicher Grafikspeicher zeigt es, ein Bild mehr plus die Tabelle. LUT geladen nennt die Größe der Tabelle, zum Beispiel 33 x 33 x 33. Ist die Stufe aus, wird nichts gehalten.
- **LUT-Ausgabe mit Dithering** fügt ein festes, feines Muster hinzu, damit weiche Verläufe in 8 Bit weniger Streifen zeigen. Das Muster bewegt sich nicht, eine Aufnahme rauscht also nicht. Es ist anfangs aus.

> Tipp: Die Tabelle wirkt auf das Bild, wie es ist, in 8-Bit-sRGB-Werten. Nimm eine Tabelle, die für ein normales sRGB- oder Rec.-709-Bild gemacht wurde.

### Was eine Datei enthalten darf {#color-lut-file}

- Gelesen werden nur 3D-Tabellen, mit `LUT_3D_SIZE` von 2 bis 65 Punkten pro Seite. Weniger Punkte geben ein gröberes Ergebnis, 33 sind üblich.
- `DOMAIN_MIN`, `DOMAIN_MAX` und `LUT_3D_INPUT_RANGE` werden gelesen, und `TITLE` bleibt erhalten. Kommentarzeilen, die mit `#` beginnen, und eine Byte-Order-Mark sind erlaubt.
- Die erste Zeile der Tabelle ist Rot 0, Grün 0, Blau 0, und Rot ändert sich am schnellsten, wie in den Dateien von Adobe und Resolve. Jeder Wert muss zwischen -16 und 16 liegen.
- Eine Datei darf bis zu 64 MB groß sein, und die Liste zeigt höchstens 256 Dateien. Ein Name, der `/`, `\`, `:` oder `..` enthält, länger als 120 Bytes ist oder nicht auf `.cube` endet, fehlt darin.

## Wenn eine LUT abgelehnt wird {#color-lut-errors}

Kann eine LUT nicht benutzt werden, zeigen die Regler eine farbige Zeile, und das Bild ändert sich nicht. Der Grund kommt vom Dateileser. Er bleibt auch in der deutschen Oberfläche auf Englisch, und die Zeilennummer folgt in Klammern, wenn der Leser sie kennt, zum Beispiel (line 12).

| Du siehst | Was es heißt | Was du tun kannst |
| --- | --- | --- |
| Die LUT konnte nicht geladen werden: 1D LUTs are not supported, use a 3D LUT | Die Datei ist eine 1D-Tabelle | Gib aus deinem Grading-Programm eine 3D-Tabelle als `.cube` aus |
| Die LUT konnte nicht geladen werden: LUT_3D_SIZE must be between 2 and 65 | Die Tabelle hat weniger oder mehr Punkte pro Seite als erlaubt | Gib sie mit einer Größe von 2 bis 65 neu aus, zum Beispiel 33 |
| Die LUT konnte nicht geladen werden: the table has ... lines but LUT_3D_SIZE ... needs ... | Es fehlen Zeilen oder es sind zu viele, die Datei ist vielleicht abgeschnitten | Kopier die Datei noch einmal oder gib sie neu aus |
| Die LUT konnte nicht geladen werden: a table value is outside the range of -16 to 16 | Eine Zahl in der Tabelle ist zu groß oder zu klein | Gib die Tabelle neu aus |
| Die LUT konnte nicht geladen werden: the file is larger than 64 MB | Die Tabelle ist zu groß | Gib sie mit weniger Punkten pro Seite aus |
| Die LUT konnte nicht geladen werden: unknown line: ... | Die Datei hat eine Zeile, die der Leser nicht kennt | Öffne die Datei in einem Texteditor und schau dir die genannte Zeile an, oder gib sie neu aus |
| Farbstufe nicht verfügbar: die Grafikkarte konnte das Ziel für die Farbstufe nicht erzeugen | Auf der Grafikkarte ist kein Platz für das zusätzliche Bild | Gib Grafikspeicher frei, zum Beispiel indem du andere Programme schließt, die die Grafikkarte nutzen |

## Der Effekt LUT {#lut-effect}

Der Effekt LUT legt einen `.cube`-Look auf eine Ebene, einen Clip oder den Master statt auf eine ganze Ausgabe. Füg ihn wie jeden anderen Effekt hinzu. Unter seinen Reglern zeigt eine Liste die `.cube`-Dateien des LUT-Ordners, wähl eine unter .cube-Datei wählen. Stärke blendet zwischen dem Bild ohne den Look (0) und dem vollen Look (1).

- LUT-Ordner öffnet den Ordner `luts` im Datenordner. Leg die `.cube`-Dateien aus deinem Grading-Programm dort ab, und sie erscheinen sofort in der Liste.
- Die Datei wird mit denselben Regeln und Grenzen gelesen wie eine LUT einer Ausgabe, siehe [Wenn eine LUT abgelehnt wird](#color/color-lut-errors). Eine Datei, die sich nicht lesen lässt, lässt das Bild, wie es ist.
- Der Slot merkt sich nur den Namen der Datei. Öffnest du die Komposition auf einem Rechner, auf dem die Datei fehlt, zeigt der Effekt Diese .cube-Datei liegt nicht im LUT-Ordner und lässt das Bild unverändert durch. Kopier die Datei dort in den LUT-Ordner.
- Mehrere LUT-Effekte können dieselbe Datei benutzen. Sie wird nur einmal geladen.

## HDR-Videos {#color-hdr}

Manche Videos sind für HDR-Bildschirme gemacht. Auf einem normalen Bildschirm sehen sie flau und grau aus. NyrexVJ kann daraus ein normales Bild machen, während die Grafikkarte die Farben des Videos umrechnet.

1. Öffne Einstellungen, Leistung, Farbe und hak HDR-Videos auf SDR abbilden (Tone Mapping) an. Nach einer Neuinstallation ist es an. Eine Einstellungsdatei von vor dieser Option oder eine beschädigte lässt es aus.
2. Vergleich eine Datei, die du kennst, mit einem anderen Player.
3. Ist Weiß zu dunkel oder zu hell, ändere Referenzweiß und Spitzenhelligkeit des Videos.

| Regler | Was er macht | Bereich und Start |
| --- | --- | --- |
| Referenzweiß (Nits) | Wie hell normales Weiß im Video ist. Kleinere Werte machen das Bild heller | 80 bis 400, Start bei 203 |
| Spitzenhelligkeit des Videos (Nits) | Der hellste Wert, für den das Video gemacht wurde. Dort erreicht das Bild Weiß | 400 bis 4000, Start bei 1000 |
| Spitzenhelligkeit und Primärfarben aus der Videodatei übernehmen | Liest den hellsten Wert (MaxCLL, sonst das Mastering-Display) und die Primärfarben aus der Datei und nimmt sie für dieses Video statt des Reglers. Eine Spitze unter 400 Nits zählt als 400, unsinnige Werte werden ignoriert | Aus |
| Tone Mapping | Weiche Schulter lässt alles bis 80 Prozent von normalem Weiß in Ruhe und rundet die hellsten Teile ab. Filmic hat mehr Kontrast | Weiche Schulter |

### Bei welchen Videos es wirkt {#color-hdr-which}

Es wirkt auf Videos, deren Datei PQ (SMPTE ST 2084) oder HLG (ARIB STD-B67) sagt, solange Videofarben auf der Grafikkarte umrechnen an ist, wie am Anfang. HAP-Videos und Videos, die der Prozessor umrechnet, bleiben, wie sie sind. Rechne so eine Datei also vor der Show nach SDR um. Ein normales Video sieht mit der Option gleich aus.

Der Video-Monitor unter Einstellungen, Leistung, Videos und der Tooltip eines Clips in der Bibliothek sagen, was mit einem Video passiert:

| Text | Bedeutung |
| --- | --- |
| Wird ohne Tone Mapping gezeigt, die Farben wirken deshalb flach | Die Option ist aus |
| Auf der Grafikkarte auf SDR abgebildet | Es wirkt. Dahinter stehen die Spitze in Nits und ob sie aus der Datei oder aus der Einstellung kommt |
| Tone Mapping ist an, aber der Prozessor wandelt dieses Video um | Es wird ohne Tone Mapping gezeigt |

Sieht ein HDR-Clip noch flau aus, lies [Ein Video sieht flau und grau aus](#troubleshooting/hdr-flat).

### Was mit jedem Pixel passiert {#color-hdr-pixel}

1. Das Video wird mit seiner eigenen Matrix und seinem Wertebereich von YCbCr in RGB umgerechnet, wie jedes Video.
2. Die Kurve wird aufgehoben. PQ wird zu Nits. HLG wird mit seinem System-Gamma geformt, die Spitze ist dabei auf 400 bis 2000 Nits begrenzt.
3. Der Wert wird durch das Referenzweiß geteilt, normales Weiß ist dann 1,0.
4. Die Helligkeit läuft durch die gewählte Kurve, und die Farbe wird mit demselben Faktor skaliert, Farbton und Sättigung bleiben also.
5. Die Farben werden nach Rec. 709 umgerechnet, aus Rec. 2020 oder, wenn die Datei das sagt, aus Display P3 oder BT.709. Eine Farbe, die nicht hineinpasst, wird zum Grau gleicher Helligkeit geschoben und nicht abgeschnitten.

Es ist eine vernünftige Umrechnung, keine kalibrierte.

## Was die Datei über ihre Farben sagt {#color-tags}

Eine HDR-Datei kann Zahlen darüber mitbringen, wie sie gemastert wurde. NyrexVJ zeigt sie im Video-Monitor und im Tooltip eines Clips in der Bibliothek, zum Beispiel HDR-Video (PQ, BT.2020, 900 nit), den hellsten Pixel (MaxCLL), das Durchschnittsbild (MaxFALL) und Helligkeit und Farben des Mastering-Displays. Das Anzeigen ändert nichts am Bild. Nur Spitzenhelligkeit und Primärfarben aus der Videodatei übernehmen benutzt sie.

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

## Die Anzeige einer Ausgabe {#color-display}

Öffne unter Einstellungen, Ausgabe den Reiter der Ausgabe. Anzeige dieses Ausgangs sagt NyrexVJ, was der Bildschirm oder Projektor an dieser Ausgabe erwartet. Der Abschnitt steht unter Farbe dieses Ausgangs und hat zwei Regler, ein Häkchen und eine Schaltfläche.

| Regler | Auswahl | Anfangs |
| --- | --- | --- |
| Farbraum | Rec. 709, Display P3, Rec. 2020 | Rec. 709, dasselbe wie sRGB |
| Übertragungskurve | sRGB, Gamma 2.2, Gamma 2.4, Gamma 2.6, PQ, HLG | sRGB |
| 10 Bit pro Kanal anfordern | an oder aus | aus |

Mit den Standardwerten wird nichts umgerechnet. Mit anderen Werten wird nur das Bild dieser Ausgabe umgerechnet, nach der Farbkorrektur von Slice und Ausgabe und vor der Kantenüberblendung. Das Testbild und die Sync-Balken bleiben, wie sie sind. Die NDI-Quelle dieser Ausgabe zeigt das umgerechnete Bild.

Wähl eine Einstellung nur, wenn Bildschirm oder Projektor wirklich so eingestellt ist, zum Beispiel ein Projektor im Display-P3-Modus. Eine falsche Einstellung macht Farben matt oder zu kräftig. Anzeige zurücksetzen bringt die Standardwerte zurück und ist grau, solange sie eingestellt sind. Die Einstellung steht im Venue-Setup und nur dann, wenn sie nicht der Standard ist, siehe [Venue-Setups](#outputs/venues).

Das Bild von NyrexVJ selbst bleibt 8 Bit SDR. Die Umrechnung setzt voraus, dass es auf einem Rec.-709-sRGB-Bildschirm stimmt. NyrexVJ liest weder das Farbprofil noch die EDID eines Bildschirms, du stellst es also von Hand ein.

### Ein HDR-Signal: PQ und HLG {#color-hdr-out}

PQ und HLG machen das Fenster dieser Ausgabe zu einem HDR-Signal, und der Farbraum geht dabei auf Rec. 2020. Normales Weiß liegt bei 203 Nits.

NyrexVJ kann weder dem System noch dem Bildschirm sagen, dass das Signal HDR ist. Nimm PQ oder HLG also nur für einen Bildschirm, einen LED-Prozessor oder ein Capture-Gerät, das du an diesem Eingang von Hand auf PQ oder HLG stellst. Auf einem normalen Desktop sieht das Bild blass aus.

### 10 Bit pro Kanal {#color-10bit}

10 Bit pro Kanal anfordern öffnet das Fenster dieser Ausgabe neu mit einem 10-Bit-Framebuffer, wenn der Treiber einen hergibt. Fensterformat und Signal dieses Fensters darunter sagen, was du wirklich bekommen hast. Eine HDR-Kurve in 8 Bit zeigt in weichen Verläufen Stufen.

Einen echten Gewinn gibt es erst mit einem tieferen Bild: Schalt unter Einstellungen, Leistung, Farbe Komposition mit 16 Bit pro Kanal ein, siehe [Komposition mit 16 Bit pro Kanal](#show-tools/deep-compose). Spout, NDI und Aufnahmen bleiben bei 8 Bit.

> Tipp: Die meisten Monitore nutzen sRGB. Viele Projektoren und Fernseher nutzen Gamma 2.4. Schau dir das Bild nach jeder Änderung auf dem echten Bildschirm an.

## Ebenen in linearem Licht {#color-linear}

Normalerweise werden die Ebenen in den gespeicherten sRGB-Werten gemischt. So hat NyrexVJ schon immer ausgesehen, und deshalb wirkt eine Überblendung auf halbe Deckkraft dunkler als das halbe Licht und werden zwei helle Ebenen beim Addieren so schnell weiß. Die Komposition in linearem Licht (experimentell) mischt die Ebenen stattdessen so, wie sich Licht addiert. Du schaltest sie unter Einstellungen, Leistung, Farbe ein.

- Die Ebenen werden in lineares Licht umgerechnet, in zwei 16-Bit-Float-Bildern gemischt und im letzten Schritt wieder in das normale 8-Bit-Bild verwandelt. Normal, Add, Screen und Multiply und die Deckkraft jeder Ebene folgen dann dem echten Licht. Eine Überblendung sieht heller aus als vorher, ein Add wirkt weicher und behält Farben, die früher in Weiß gelaufen sind.
- Werte über Weiß bleiben bis zu diesem letzten Schritt erhalten. Werte über Weiß bestimmt, was dort mit ihnen passiert. Clip, der Startwert, schneidet sie ab, wie es das normale Bild ohnehin tut. Weiche Schulter und Filmic holen sie in den Bereich zurück und behalten das Farbgleichgewicht. Weißpunkt (Vielfaches von Weiß) legt fest, das Wievielfache von normalem Weiß das Tone Mapping auf Weiß herunterholt. Er reicht von 1,5 bis 16, startet bei 4 und erscheint nur mit Weicher Schulter und Filmic.
- Alles nach der Komposition ist wie vorher: die Master-Effekte, die Farbkorrektur, der Übergang, die Farbstufe, die Ausgaben, NDI, Spout und die Aufnahme. Das Bild, das NyrexVJ verlässt, ist weiterhin 8 Bit.
- Die Effekte einer Ebene und die Modi ab Subtract rechnen weiterhin mit Werten zwischen 0 und 1, und die Ebenenbilder selbst sind 8 Bit. Ein HDR-Video wird per Tone Mapping abgebildet oder abgeschnitten, bevor es die Komposition erreicht.
- Sie braucht zwei Bilder mehr Grafikspeicher, 31,6 MiB bei 1920 x 1080, und mehr Grafikzeit. Mit dem Software-Renderer der Tests brauchten vier Ebenen bei 1920 x 1080 132 ms statt 72 ms pro Bild. Eine echte Grafikkarte dürfte deutlich besser sein, das wurde aber nicht gemessen. Zusätzlicher Grafikspeicher zeigt die Zahl, und schaltest du die Option aus, wird nichts mehr gehalten, und das Bild ist genau so, als wäre sie nie an gewesen.

In einem Beispiel aus den Tests ergab eine Ebene mit der Farbe 51 / 153 / 204 bei 50 Prozent über Schwarz 26 / 76 / 102 mit der normalen Mischung und 35 / 111 / 149 in linearem Licht. Zu sich selbst addiert, ergab dieselbe Ebene normal 102 / 255 / 255 und in linearem Licht mit Clip 73 / 209 / 255.

NyrexVJ geht auf den normalen Weg zurück, solange der Crossfader, die Gruppen oder die Busse A und B mischen und solange ein Routing-Clip ein Bild aus der Mitte des Ebenen-Stapels braucht. Zwei Zähler in den Reglern zeigen, wie viele Bilder welchen Weg genommen haben. Hat die Grafikkarte keinen Platz für die zwei zusätzlichen Bilder, schaltet sich lineares Licht für den Rest der Sitzung ab.

Das lineare Licht ist eine Einstellung des Programms und nicht der Show. Ein Preset, ein Show-Paket oder ein Venue-Setup trägt es nicht. Eine Show, die mit der normalen Mischung gebaut wurde, ändert ihren Look, wenn du das einschaltest. Entscheide es also, bevor du einen Look baust, nicht während der Show.

## Was die Grafikkarte meldet {#color-depth}

Einstellungen, Leistung, Farbe endet mit Format des Hauptbilds. Das ist, was die Grafikkarte für das Hauptbild meldet, zum Beispiel 8/8/8/8 Bit. Auf der Ausgabe-Seite der Einstellungen zeigt jede Ausgabe das Format ihres Fensters als Fensterformat, gefolgt von einem Urteil, und eine Zeile Treiber bietet mit den Erweiterungen, die der Treiber für Pixelformate, Float-Formate, sRGB-Framebuffer und Farbräume auflistet.

Das Urteil ist unbekannt, 8 Bit, 10-Bit-Bild gemeldet oder Float-Bild gemeldet. Es sagt nur, was das Fenster beim Öffnen bekommen hat, nicht was Kabel, Bildschirm oder Projektor daraus machen.

## Was Farbmanagement nicht kann {#color-limits}

- **Spout, NDI, die Netzwerk-Ausgabe und Aufnahmen sind 8 Bit SDR.** Eine Aufnahme in einem 10-Bit-Format wie ProRes enthält trotzdem ein 8-Bit-Bild. Aufnahmen sind als Rec. 709 gekennzeichnet.
- **HDR-Metadaten** werden nirgends geschrieben. Die Zahlen einer Videodatei werden gelesen und gezeigt, aber nicht weitergegeben.
- **Das Profil eines Bildschirms wird nicht gelesen.** Farbraum und Kurve einer Ausgabe stellst du von Hand ein.
- **Eine LUT für das ganze Programm** in der Farbstufe. Für eine einzelne Ebene, einen Clip oder eine Gruppe nimm den Effekt LUT. 1D-Tabellen und `.3dl`- oder `.look`-Dateien gehen nicht.
- **Ein SDR-Video mit weiten Farben** (BT.2020 oder Display P3) wird nicht nach Rec. 709 umgerechnet, seine Farben sehen also weniger kräftig aus, siehe [Was die Datei über ihre Farben sagt](#color/color-tags).

Das HDR-Bild ist eine vernünftige Umrechnung, keine kalibrierte. Die Anzeige-Einstellung setzt voraus, dass der Bildschirm wirklich im gewählten Farbraum und mit der gewählten Kurve arbeitet, und die Spitze aus einer Datei ist nur so richtig wie das Werkzeug, das sie geschrieben hat. Ein Event, das eine echte 10-Bit- oder HDR-Kette braucht, lässt sich mit diesem Programm nicht machen, siehe docs/KNOWN_ISSUES.md.

## Was getestet wurde und was nicht {#color-tested}

Die Farbrechnung wurde mit veröffentlichten Referenzwerten und mit einer zweiten Rechnung auf dem Prozessor verglichen. Der größte Unterschied war eine Stufe von 255 bei der LUT. Die Kommandozeilenoption `--color-selftest` wiederholt diese Prüfungen, siehe [Selbsttests](#cli/cli-selftests).

Noch nicht gemessen: HDR-Dateien aus Kameras und von Streamingdiensten, Dolby-Vision-Dateien, HDR-Displays, Projektoren mit großem Farbraum und Capture-Karten. docs/HDR_DISPLAY_MEASUREMENT.md beschreibt, wie man ein HDR-Display misst.

> Warnung: Schau dir das Bild vor der Show auf dem echten Bildschirm oder Projektor an. Keine Rechnung ersetzt den Blick darauf.

# Live-Quellen: Spout, NDI und Kameras {#live-sources}

Eine Live-Quelle ist ein Clip, dessen Bild von außen kommt: aus einem anderen Programm, von einer Kamera, einer Capture-Karte oder einem Stream aus dem Netzwerk. Du legst sie wie jeden anderen Clip in eine Zelle. Dieses Kapitel behandelt auch den Weg hinaus ins Netzwerk und das Finden von Personen im Kamerabild.

| Quelle | Woher das Bild kommt | Du brauchst |
| --- | --- | --- |
| Spout Input 1 bis 4 | Ein Programm auf demselben Windows-Computer | Nichts weiter |
| NDI Input 1 bis 4 | Ein Programm oder Computer im Netzwerk | Die kostenlose NDI-Runtime |
| Camera 1 bis 4 | Eine Webcam, eine Capture-Karte, ein Bildschirm oder ein Fenster | Die FFmpeg-Bibliotheken |
| Stream Input 1 bis 4 | Ein RTSP-, SRT- oder UDP-Stream | Die FFmpeg-Bibliotheken |

Dazu passen: [DJs aus der Ferne über einen Stream](#remote-djs), [In eine VRChat-Welt streamen](#stream-to-vrchat) und [Ausgaben, Mapping und OBS](#outputs).

## Spout-Eingang {#spout-input}

Spout reicht das Bild eines anderen Programms auf demselben Computer an NyrexVJ weiter, fast ohne Verzögerung. Es geht mit Unreal Engine, TouchDesigner, OBS mit dem Spout-Plugin und vielen Spielen. Spout gibt es nur unter Windows.

1. Leg den Clip Spout Input 1 in eine Zelle und wähl ihn aus.
2. Such im Clip-Fenster unter Spout-Sender den Sender aus. Automatisch nimmt den ersten, der nicht NyrexVJ selbst ist. Die Liste aktualisiert sich etwa einmal pro Sekunde von selbst.
3. Kommt das Bild auf dem Kopf an, hak Bild vertikal spiegeln an. Das gilt für alle vier Spout-Clips.

Unter der Liste liest du den Zustand. Verbunden mit, dazu Name, Größe und Bildrate, heißt, dass Bilder ankommen. Solange kein Sender da ist, zeigt der Clip einen Platzhalter und verbindet sich von selbst, wenn einer zurückkommt.

> Hinweis: Der Sender und NyrexVJ müssen dieselbe Grafikkarte benutzen. Hat dein Laptop zwei, stell in den Windows-Grafikeinstellungen für beide Programme dieselbe ein. Probier deinen Sender vor der Show aus.

Wie das Bild von NyrexVJ an OBS geht, steht unter [Das Bild an OBS schicken](#outputs/obs).

## NDI-Eingang {#ndi-input}

NDI schickt Bilder von einem Computer zum anderen über das Netzwerk. NyrexVJ liest nur das Bild, nicht den Ton.

1. Installier die kostenlosen NDI Tools von ndi.video, denn NyrexVJ liefert die NDI-Runtime nicht mit. Das Clip-Fenster hat einen Knopf zur Download-Seite.
2. Leg den Clip NDI Input 1 in eine Zelle und wähl ihn aus. NyrexVJ sucht dann nach Sendern.
3. Wähl Automatisch oder einen Namen aus der Liste. Quellen im Netzwerk: zeigt, wie viele es gefunden hat.

Ein Name, der gespeichert ist, aber gerade nicht im Netzwerk auftaucht, bleibt gewählt und wird immer wieder gesucht. Das Bild kommt also zurück, sobald der Sender wieder da ist. Die Wahl steht in den Programmeinstellungen und nicht im Preset, weil die Namen von Computer zu Computer verschieden sind. Eine Quelle mit Transparenz behält sie.

Sagt das Clip-Fenster NDI-Runtime nicht gefunden, listet es die Dateien auf, nach denen es gesucht hat. Die Variable `NYREXVJ_NDI_LIB` kann die Datei nennen, wenn sie woanders liegt. Die Zeile NDI-Runtime: unter Einstellungen, Ausgabe zeigt die Version.

16-Bit-Bilder nehmen fragt nach feineren Farben, wenn ein Sender sie hat. Es gilt, sobald sich die Eingänge neu verbinden.

### Eine NDI-Kamera bewegen {#ndi-ptz}

Ist der Sender eine Kamera mit Motor, erscheint unter dem Zustand Kamerasteuerung (PTZ):

- Panorama, Neigung und Zoom bewegen die Kamera, Autofokus lässt sie selbst scharf stellen.
- Acht Nummern merken sich Positionen. Ein Rechtsklick auf eine Nummer speichert, wohin die Kamera gerade schaut, ein Klick fährt sie wieder dorthin.

> Hinweis: NDI wurde mit einer Ersatz-Bibliothek geprüft, nicht mit jedem echten Sender und nicht mit jeder Kamera. Teste deine vor der Show.

## Kameras und Capture-Karten {#cameras}

Vier Clips, Camera 1 bis 4, zeigen eine Webcam, eine Capture-Karte, einen deiner Bildschirme oder unter Windows ein offenes Fenster. Sie brauchen die [FFmpeg-Bibliotheken](#video/ffmpeg).

1. Steck das Gerät zuerst an.
2. Leg den Clip Camera 1 in eine Zelle, wähl ihn aus und such im Clip-Fenster das Gerät. Aktualisieren sucht sofort noch einmal.
3. Stell Auflösung und Bildrate ein. 1280 x 720 bei 30 fps ist der Startwert, Auto überlässt die Wahl dem Gerät.

Eine Kamera bietet nur feste Modi und antwortet mit dem nächstliegenden. Das Clip-Fenster zeigt die Größe, die wirklich ankommt. Auflösung und Bildrate gelten für alle vier Kamera-Clips. Die Wahl der Kamera steht in den Programmeinstellungen und nicht im Preset.

| Wenn | Dann |
| --- | --- |
| Das Bild bei Bewegung feine Streifen zeigt | Schalt Deinterlacing ein |
| Die Farben blass oder zu hart aussehen | Ändere Farbbereich oder Farbmatrix |
| Zwei Kameras an einem USB-Anschluss ruckeln | Wähl eine kleinere Größe, oder steck eine an einen anderen Anschluss |

> Hinweis: Für die Tests war keine echte Kamera oder Capture-Karte da. Prüf deine vor der Show mit dem Clip.

## Netzwerk-Streams: RTSP, SRT und UDP {#network-streams}

Vier Clips, Stream Input 1 bis 4, zeigen einen Video-Stream aus dem Netzwerk, zum Beispiel von einer IP-Kamera, von OBS auf einem anderen Computer oder von einem DJ, der ein Bild schickt. Die Anleitung für den letzten Fall ist [DJs aus der Ferne über einen Stream](#remote-djs).

1. Leg den Clip Stream Input 1 in eine Zelle und wähl ihn aus.
2. Hak im Clip-Fenster Netzwerk-Stream-Eingänge erlauben an. Solange der Haken fehlt, wird keine Verbindung aufgebaut und kein Port geöffnet.
3. Tipp die Adresse in das Feld Adresse und drück Enter.
4. Wähl das Profil. In einem schwachen Netz nimm Weich.

| Adresse | Was sie macht |
| --- | --- |
| `rtsp://192.168.1.20:8554/live` | Liest von einer IP-Kamera oder einem Streaming-Server, bei Bedarf mit Benutzername und Passwort in der Adresse |
| `srt://host:9000` | Verbindet sich mit einem SRT-Sender, der wartet |
| `srt://192.168.1.5:9000?mode=listener` | Öffnet einen Port und wartet auf einen SRT-Sender |
| `udp://@192.168.1.5:5000` | Öffnet einen Port und wartet auf MPEG-TS-Pakete |

Alles andere, etwa eine Datei oder eine Webseite, wird mit einer Meldung abgelehnt.

| Profil | Erlaubter Rückstand vor einem Aufholsprung | SRT-Latenz |
| --- | --- | --- |
| Niedrige Latenz | 0,4 s | 120 ms |
| Ausgewogen | 1 s | 250 ms |
| Weich | 2 s | 800 ms |

Fällt der Stream zu weit zurück, springt NyrexVJ zum nächsten Keyframe und zählt einen Aufholsprung. Hört der Sender auf, bleibt das letzte Bild stehen, und der Eingang verbindet sich von selbst neu. Ein Stream bringt hier keinen Ton mit, nur das Bild. Seine längere Seite darf bis zu 8192 Pixel haben, und er wird als 8-Bit-Video gezeigt.

### Adressen, die einen Port öffnen {#stream-ports}

Eine Adresse mit `mode=listener` und eine UDP-Adresse öffnen einen Port an diesem Computer. Wer ihn erreicht, kann ein Bild schicken. Nutz sie also nur in einem Netzwerk, dem du vertraust, und gib den Port in der Firewall bewusst frei. Das Clip-Fenster zeigt den Port in Orange.

Schreib die Adresse einer Netzwerkkarte hinein, oder 127.0.0.1, wenn der Sender auf diesem Computer läuft. Eine Adresse ohne Host, etwa `udp://@:5000`, würde auf jeder Netzwerkkarte lauschen und wird abgelehnt. Der Knopf Nur dieser Computer korrigiert sie, der Haken Auf allen Netzwerkadressen lauschen erlaubt sie.

### Passwörter {#stream-passwords}

Ein Passwort in der Adresse wird im Fenster und im Protokoll versteckt. Es steht in der Datei `stream_secrets.json` im Datenordner, als Klartext. Gib diese Datei nicht weiter.

### Wenn ein Stream nicht kommt {#stream-trouble}

Das Clip-Fenster sagt, warum. Bei SRT hängt es einen Hinweis an:

| Meldung | Was du prüfst |
| --- | --- |
| Kein SRT-Sender hat rechtzeitig geantwortet | Adresse, Port, Firewall und Netzwerk |
| Die SRT-Verbindung ist sofort fehlgeschlagen | Den Namen des Computers und die Passphrase |
| Die SRT-Verbindung wurde sofort abgelehnt | Die Passphrase muss auf beiden Seiten gleich sein, oder keine Seite benutzt eine |
| Server returned 401 Unauthorized | Benutzername und Passwort der RTSP-Kamera oder des Servers |

Ist NyrexVJ der Listener, zeigt eine falsche Passphrase gar nichts, weil der Sender still abgelehnt wird. `mode=rendezvous` wird nicht unterstützt.

> Hinweis: Die Stream-Eingänge wurden mit erzeugten Sendern auf einem Computer getestet, nicht mit echten Kameras oder Hardware-Encodern. Teste deinen Stream vor der Show. Die Einzelheiten stehen in docs/STREAMS.md des Projekts.

## Netzwerk-Ausgabe: SRT und RTSP {#network-output}

NyrexVJ kann das Bild der Hauptausgabe als Video-Stream an einen anderen Computer oder an einen Streaming-Server schicken. Das startet nie von selbst. Den Weg in eine VRChat-Welt mit allen Schritten findest du unter [In eine VRChat-Welt streamen](#stream-to-vrchat).

1. Öffne Einstellungen, Ausgabe und such Netzwerk-Ausgabe (SRT, RTSP).
2. Tipp die Adresse in das Feld Adresse und drück Enter.
3. Stell Größe, Bildrate, Codec, Qualität und Profil ein. Die Seite zeigt die Bitrate, mit der du rechnen musst.
4. Drück Netzwerk-Ausgabe starten. Derselbe Eintrag steht im Menü Ausgabe.

| Adresse | Was sie macht |
| --- | --- |
| `srt://empfaenger:9000` | Verbindet sich mit einem Empfänger, der schon wartet |
| `srt://:9000?mode=listener` | Öffnet den Port und wartet, bis sich ein Empfänger verbindet. Nur in einem Netzwerk, dem du vertraust |
| `rtsp://server:8554/live` | Sendet an einen RTSP-Server, der schon läuft, zum Beispiel MediaMTX. Die Adresse braucht einen Pfad |

NyrexVJ startet selbst keinen RTSP-Server. Sollen Zuschauer das Bild abholen, schick es an einen Server und lass sie den Server öffnen. Ein Passwort in der Adresse steht in `stream_secrets.json` und wird im Fenster und im Protokoll versteckt.

| Profil | SRT-Latenz | Keyframe | Gut für |
| --- | --- | --- | --- |
| Niedrige Latenz | 120 ms | Jede halbe Sekunde | Ein Kabel im selben Haus |
| Ausgewogen | 250 ms | Jede Sekunde | Die meisten Fälle |
| Weich | 800 ms | Alle zwei Sekunden | Eine schwache oder weite Verbindung |

Der Stream enthält das Hauptbild ohne Transparenz und ohne Ton. Codecs, die auf diesem Computer nicht gehen, stehen nicht in der Liste.

### Wenn die Verbindung abbricht {#network-output-lost}

NyrexVJ läuft weiter und versucht es von selbst neu, zuerst nach einer halben Sekunde und höchstens alle 10 Sekunden. Die Show wird dabei nicht langsamer. Die Seite zeigt den Zustand (Verbinde, Warte auf einen Empfänger, Sendet), die Zahl der Neuverbindungen und wie viele Bilder nicht gesendet wurden.

### SDI mit einer DeckLink-Karte {#sdi-output}

Dieselbe Seite kann das Bild über eine DeckLink-Karte schicken. Das braucht ein FFmpeg, das mit DeckLink-Unterstützung gebaut wurde. Das FFmpeg, das NyrexVJ herunterlädt, hat sie nicht, weil die Lizenz die Weitergabe so eines Builds nicht erlaubt. Mit einem passenden FFmpeg zeigt der SDI-Abschnitt Nach SDI-Geräten suchen, SDI-Modus (720p, 1080i, 1080p und 2160p) und SDI-Ausgabe starten. Ton geht nicht über SDI.

> Hinweis: Die Netzwerk-Ausgabe wurde mit FFmpeg und einem kleinen Testserver auf einem Computer getestet, die SDI-Ausgabe nur mit einem Ersatz. Teste deinen Empfänger vor der Show. Die Zahlen stehen in docs/STREAM_OUTPUT.md des Projekts.

## Virtuelle Quellen in NyrexVJ {#virtual-sources}

Nicht jedes Live-Bild kommt von außen. Zwei Arten von Clips holen sich ihr Bild aus dem Programm oder aus deinem eigenen Code.

- Route-Clips und Feedback-Clips spielen das Bild einer anderen Ebene, mehrerer Ebenen zusammen oder des Masters. Du findest sie in der Bibliothek unter dem Filter Routing. Die Einzelheiten stehen unter [Video-Routing](#outputs/video-routing).
- Plugin Source 1 bis Plugin Source 4 zeigen das Bild eines Video-Quellen-Plugins: 1280 x 720, etwa 30-mal pro Sekunde. Die Einzelheiten stehen unter [Was ein Plugin ist](#plugins/plugin-what).

Die Plugin-Source-Clips nutzen denselben Live-Weg wie die anderen Quellen, mit denselben Zuständen, demselben Platzhalter und denselben drei Sekunden, bevor eine Quelle geschlossen wird. Ein Route-Clip öffnet kein Gerät. Er kopiert nur ein Bild auf der Grafikkarte.

## Personen im Kamerabild finden {#person-detection}

Die Personenerkennung schaut auf das Bild einer Kamera, einer NDI-Quelle oder eines Streams und findet, wo Menschen stehen. Sie liefert dir eine Maske für einen Effekt und Zahlen, die alles bewegen können, was auf Musik reagiert. Sie ist experimentell und anfangs aus.

### Einrichten {#person-setup}

1. Leg den Kamera-Clip in eine Zelle und prüf, dass sein Bild ankommt.
2. Öffne Einstellungen, Leistung, Personenerkennung (experimentell) und wähl das Verfahren.
3. Wähl die Bildquelle, zum Beispiel Camera 1.
4. Lass bei der Hintergrund-Differenz alle aus dem Bild gehen und drück Hintergrund jetzt neu lernen.
5. Schau dir die kleine Vorschau der Maske an. Weiß ist eine Person, Schwarz der Hintergrund.

| Verfahren | Gut | Schlecht |
| --- | --- | --- |
| Hintergrund-Differenz (ohne Modell) | Schnell, kein Download | Braucht eine Kamera, die sich nicht bewegt. Alles, was von der leeren Szene abweicht, zählt, auch ein Stuhl oder ein Schatten |
| KI-Modell (einmaliger Download nötig) | Geht vor einem wechselnden Hintergrund | Langsamer, etwa 5 Bilder pro Sekunde. Markiert das auffälligste Objekt, nicht nur Menschen |

Die Datei des KI-Modells (4,4 MB) wird nur dann von github.com geladen, wenn du das Kästchen anhakst und Modell herunterladen drückst. Von deinem Computer wird nichts gesendet.

### Einstellungen {#person-settings}

| Einstellung | Was sie macht |
| --- | --- |
| Qualität | Schnell, Ausgewogen oder Fein. Kommt der Computer nicht mit, senkt NyrexVJ sie von selbst, statt die Show auszubremsen |
| Analyse-Rate (pro Sekunde) | Wie oft ein Bild analysiert wird, 2 bis 30 |
| Empfindlichkeit | Höher findet schwächere Unterschiede, aber auch mehr Rauschen und Schatten |
| Weichheit | Macht den Rand der Maske weicher |
| Stabilität | Hält die Maske länger fest, dann flackert sie weniger |
| Geisterbilder entfernen und stehende Person behalten | Nur bei der Hintergrund-Differenz. Nimmt eine Stelle, an der beim Lernen jemand stand, in den Hintergrund auf |

### Die Maske benutzen {#person-mask}

Leg den Effekt Person Cutout auf die Ebene der Kamera, dann siehst du nur die Person, oder Person Key, dann steht sie vor einem Hintergrund, siehe [Person Key und Person Cutout](#effects/person-effects). Die Maske folgt dem Kamerabild, lass Größe und Lage der Kamera-Ebene also, wie sie sind.

### Die Zahlen benutzen {#person-numbers}

Wähl sie als Quelle eines Slots: Person anwesend, Person X (von links), Person Y (von unten), Personengröße, Personenbewegung und Personenanzahl. Körper links, Körper rechts und Körper oben geben die Ränder der Person. Sie stehen nur in den Listen, solange die Personenerkennung an ist. X, Y und die Größe behalten ihren letzten Wert, wenn niemand zu sehen ist, nimm also zusätzlich Person anwesend.

### Was du erwarten kannst {#person-limits}

- Eine Person, die in eine leere, ruhige Szene läuft, wird innerhalb einer Sekunde gefunden.
- Wer im Bild steht, während der Hintergrund gelernt wird, wird Teil davon. Lern neu, wenn die Bühne leer ist und wenn sich Kamera oder Licht geändert haben.
- Eine Kamera, die bewegte Projektionen oder Bühnenlicht sieht, findet falsche Personen. Sperr ihre Belichtung, richte sie weg von der Projektion und senk die Empfindlichkeit.
- Probier es mit deiner eigenen Kamera und deinem Licht aus, bevor du dich darauf verlässt. Getestet wurde mit am Computer erzeugten Bildern. Die Einzelheiten stehen in docs/PERSON.md des Projekts.

## Zustand und Wiederverbinden {#live-state}

Das Clip-Fenster zeigt den Zustand einer Live-Quelle:

| Zustand | Was er bedeutet |
| --- | --- |
| Suche | Es gibt noch keine passende Quelle: Der Sender ist nicht im Netzwerk, oder die Kamera wird nicht gefunden |
| Verbinde | Die Quelle wurde gefunden und wird geöffnet |
| Live | Bilder kommen an |
| Signal verloren | Seit 1,5 Sekunden ist kein Bild angekommen |
| Verbinde neu | Die Verbindung wurde geschlossen, und es gibt einen neuen Versuch |
| Inaktiv | Keine Ebene zeigt diesen Clip, die Quelle ist also geschlossen |

Solange der Zustand Live ist, zeigt das Fenster auch die Größe, die Bildrate, die Latenz und die übersprungenen Bilder. Latenz ist die Zeit innerhalb von NyrexVJ. Kamera, Kabel und Bildschirm kommen noch dazu. Willst du die ganze Kette messen, film mit dem Handy eine Stoppuhr neben dem Bildschirm.

Eine verlorene Quelle wird von selbst wieder gesucht, zuerst nach einer halben Sekunde und dann mit wachsenden Pausen bis zu 10 Sekunden. Eine Quelle wird geöffnet, wenn eine Ebene ihren Clip zeigt, und drei Sekunden nach der letzten Nutzung geschlossen. Solange du sie nicht brauchst, kostet sie also nichts.

> Tipp: Eine verlorene Quelle lässt ihr letztes Bild auf der Ebene stehen, damit ein gezogenes Kabel keinen Platzhalter auf die Bühne blitzen lässt. Willst du eine Warnung, schalt Ausgabebild überwachen unter [Einstellungen, Leistung](#settings/settings-performance) ein. Bewegt sich auf der Ausgabe nichts mehr, steht nach 5 Sekunden AUSGABE EINGEFROREN in der Menüleiste.

<!-- part: Ausgabe und Streaming {#output} -->

# In eine VRChat-Welt streamen {#stream-to-vrchat}

Diese Seite bringt das Bild von NyrexVJ auf den Videoplayer einer VRChat-Welt. Der übliche Weg geht über OBS, weil OBS das Bild zusammen mit dem Ton des DJs sendet. Der zweite Weg schickt das Bild direkt aus NyrexVJ. Dazu passen: [Mehrere Welt-Bildschirme in einem Bild](#world-screens), [VRSL-Licht durch das Bild](#vrsl-light), [Ausgaben, Mapping und OBS](#outputs).

## Welchen Weg das Bild nimmt {#stream-how}

NyrexVJ, dann OBS, dann ein Streaming-Server, dann der Videoplayer der Welt. VRChat spricht nie mit deinem Rechner. Jeder Gast lädt den Stream vom Server, der Server muss also so viele Zuschauer tragen, wie Gäste in allen Instanzen sind.

| Teil | Seine Aufgabe | Wo du es einrichtest |
| --- | --- | --- |
| NyrexVJ | Macht das Bild | Einstellungen, Ausgabe |
| OBS | Setzt Bild und Ton zusammen und sendet beides | OBS, Einstellungen, Ausgabe und Stream |
| Streaming-Server | Verteilt den Stream an alle, zum Beispiel VRCDN, TopazChat oder ein eigener MediaMTX | Die Seite des Dienstes |
| Videoplayer in der Welt | Zeigt den Link | In VRChat am Bedienfeld des Players |

## Das brauchst du {#stream-need}

- Einen Zugang bei einem Streaming-Dienst, seine Server-Adresse, seinen Stream-Schlüssel und den Link für Zuschauer.
- Die Grenzen des Dienstes: höchste Bitrate und Bildgröße. Frag vor dem Event nach.
- Eine Welt, deren Videoplayer Livestreams abspielt. In VRChat ist das der AVPro-Player, an vielen Bedienfeldern heißt der Schalter Stream oder Live.
- OBS auf demselben Rechner, für den ersten Weg.
- Einen Upload, der mindestens anderthalb Mal so groß ist wie die Bitrate, gemessen zur Uhrzeit des Events.

## Mit OBS {#obs-way}

1. Öffne in NyrexVJ Einstellungen, Ausgabe und stell Auflösung auf 1920 x 1080 und die Bildratenbegrenzung auf 60.
2. Hak im Menü Ausgabe Per Spout an OBS senden an. Die Seite Ausgabe zeigt Sendet als und den Sendernamen.
3. Installier in OBS einmal das obs-spout2-plugin. Der Knopf OBS-Spout-Plugin auf der Seite Ausgabe öffnet seine Seite. Starte OBS danach neu.
4. Füg in OBS eine Quelle der Art Spout2 Capture hinzu und wähl den Sender NyrexVJ.
5. Rechtsklick auf die Quelle, Transformieren, An Bildschirm anpassen. Das Bild muss die Fläche genau füllen.
6. Hol den Ton dazu: eine Quelle Anwendungsaudioaufnahme für das DJ-Programm oder das Gerät, an dem das DJ-Signal ankommt. Schalt im Mixer von OBS alles andere stumm.
7. Öffne die Einstellungen von OBS und nimm die Werte aus der Tabelle unten.
8. Trag unter Stream den Server und den Schlüssel deines Dienstes ein. Zeig diese Seite nie in einem Stream.
9. Drück Stream starten und schau eine Minute lang auf die verlorenen Bilder unten in OBS.
10. Gib in der Welt den Link für Zuschauer in den Videoplayer ein und warte bis zu 15 Sekunden.

| Einstellung in OBS | Wert | Warum |
| --- | --- | --- |
| Basis- und Ausgabeauflösung | 1920 x 1080 | NyrexVJ und VRSL arbeiten mit dieser Größe, nichts wird skaliert |
| Bildrate | 30 | Mehr können die meisten Dienste und viele Headsets nicht. 60 braucht doppelt so viele Bits |
| Encoder | NVIDIA NVENC H.264 oder der deiner Karte | Er kostet die Show fast nichts |
| Ratenkontrolle | CBR | Eine gleichmäßige Rate, die Player in VRChat brauchen das |
| Bitrate | Was dein Dienst erlaubt, oft 2000 bis 6000 kbit/s | Mehr als erlaubt heißt, dass der Stream abgeschnitten wird |
| Keyframe-Intervall | 1 s | Wer dazukommt, sieht schneller ein Bild |
| B-Frames | 0 bis 2 | Weniger heißt weniger Verzögerung |
| Ton | 48 kHz, Stereo, AAC mit 160 bis 320 kbit/s | Wegen der Musik sind die Leute da |

## Ohne OBS {#direct-way}

NyrexVJ kann das Bild selbst als SRT oder RTSP senden. Das passt für einen eigenen Server und als zweiter Weg, wenn OBS Ärger macht.

> Hinweis: Die Netzwerk-Ausgabe sendet das Bild ohne Ton, und sie kann kein RTMP. Ein Dienst, der nur RTMP annimmt, braucht OBS.

1. Öffne Einstellungen, Ausgabe und geh zu Netzwerk-Ausgabe (SRT, RTSP).
2. Tipp die Adresse in Adresse ein und drück `Eingabe`, zum Beispiel `rtsp://mein-server:8554/live` für einen MediaMTX.
3. Stell Profil auf Ausgewogen, Größe auf 1920 x 1080 und Bildrate auf 30. Wähl unter Codec den Eintrag der Grafikkarte, falls es einen gibt.
4. Die Zeile unter Qualität nennt die Bitrate, mit der du rechnen musst. Beweg Qualität, bis sie zu deinem Server passt.
5. Drück Netzwerk-Ausgabe starten. Nach einem Moment steht auf der Seite Sendet.
6. Gib der Welt den Link des Servers, bei einem MediaMTX `rtspt://mein-server:8554/live`.

Alle Optionen und Meldungen stehen unter [Netzwerk-Ausgabe: SRT und RTSP](#live-sources/network-output).

## Das solltest du sehen {#stream-check}

- In NyrexVJ zeigt die Statusleiste Spout oder den Zustand der Netzwerk-Ausgabe.
- In OBS bewegt sich das Bild, der Tonpegel schlägt aus und die verlorenen Bilder bleiben bei null.
- In der Welt kommt das Bild nach ein paar Sekunden. Eine Verzögerung zwischen dir und den Gästen ist normal: ungefähr ein bis drei Sekunden mit einem Link `rtspt://`, zehn Sekunden und mehr mit einem Link auf `.m3u8`.

> Tipp: Geh mit einem zweiten Konto in die Welt oder lass jemanden nachsehen. Was du auf deinem eigenen Rechner siehst, sagt nichts darüber, was bei den Gästen ankommt.

## Wenn es nicht klappt {#stream-trouble}

| Was du siehst | Wahrscheinliche Ursache | Was du tust |
| --- | --- | --- |
| Spout2 Capture ist schwarz | Kein Sender gewählt, oder OBS läuft auf einer anderen Grafikkarte | Wähl den Sender NyrexVJ. Stell auf einem Laptop beide Programme in den Windows-Grafikeinstellungen auf dieselbe Karte |
| In OBS gibt es kein Spout2 Capture | Das Plugin fehlt | Installier es und starte OBS neu |
| Die Welt sagt, dass der Link nicht erlaubt ist | Die Adresse steht nicht auf der Liste von VRChat | Jeder Gast muss in den Einstellungen von VRChat Allow Untrusted URLs einschalten, oder du nimmst einen Dienst, der auf der Liste steht |
| Der Player lädt ewig | Der Player steht auf normale Videos, oder es ist der Link zum Senden | Stell ihn auf AVPro oder Stream und nimm den Link für Zuschauer |
| Das Bild ist da, der Ton fehlt | OBS sendet keinen Ton, oder der Player ist stumm | Schau auf die Pegel in OBS und dann auf die Lautstärke des Players |
| Das Bild zerfällt oder steht | Der Upload reicht nicht, oder die Bitrate liegt über der Grenze | Senk die Bitrate um ein Drittel |
| Du hörst die Musik doppelt | VRChat läuft auf demselben Rechner und OBS nimmt den ganzen Systemton auf | Nimm in OBS die Anwendungsaudioaufnahme nur für das DJ-Programm |
| Es ruckelt, seit der Stream läuft | Die Grafikkarte ist voll | Siehe [Wenn es ruckelt](#stutter) |

Eine längere Liste nach Symptomen steht unter [Der Stream erscheint nicht in VRChat](#troubleshooting/no-vrchat-stream).

# Mehrere Welt-Bildschirme in einem Bild {#world-screens}

Viele Club-Welten haben mehr als einen Bildschirm: einen großen hinter dem DJ, zwei an den Seiten, einen Boden, einen Ring. Alle lesen aus demselben Videostream, und jeder Bildschirm zeigt seinen eigenen Teil des Bildes. Hier steht, wie du das richtige Bild in den richtigen Teil bekommst. Dazu passen: [In eine VRChat-Welt streamen](#stream-to-vrchat), [Slices und Bildausschnitt](#outputs/slices), [Clip-Transformation](#clip-window/clip-transform).

## Die Idee {#screens-idea}

Wer die Welt gebaut hat, teilt das Bild von 1920 x 1080 in Flächen auf und sagt jedem Bildschirm, welche Fläche er zeigt. Den Plan dieser Flächen nennt man Template oder UV-Layout. Du brauchst diesen Plan als Bild. Frag danach, von außen kannst du ihn nicht herausfinden.

Es gibt zwei Wege, die Flächen in NyrexVJ zu füllen:

| Weg | Passt, wenn | Wie |
| --- | --- | --- |
| Slices auf einer Ausgabe | Alle Bildschirme Teile desselben Looks zeigen und du frei spielen willst, ohne an die Flächen zu denken | Du mischst wie immer. Die Ausgabe zerschneidet das fertige Bild und legt die Teile an ihren Platz |
| Ebenen an ihrem Platz | Jeder Bildschirm eigene Clips hat, zum Beispiel ein Logo an der Seite und ein Muster am Boden | Eine Ebene oder eine Gruppe für jeden Bildschirm, in ihre Fläche geschoben und skaliert |

## Das brauchst du {#screens-need}

- Das Template der Welt als PNG in 1920 x 1080.
- Den Rand, an dem der VRSL-Streifen liegt, falls die Welt VRSL-Licht hat. Dort darf keine Fläche liegen.
- Ungefähr eine halbe Stunde vor dem Event und jemanden in der Welt, der dir sagt, was er sieht.

## Mit Slices auf einer Ausgabe {#screens-slices}

1. Öffne Ausgabe, Ausgänge und Mapping.... Bleib auf dem Reiter Ausgabe 1.
2. Klapp Hilfsbild und LED-Raster auf, drück ... neben dem Feld und such das Template aus. Der Plan liegt jetzt hinter dem Editor. Nur du siehst ihn, er wird nie gesendet.
3. Hak Ganzes Fenster füllen an.
4. Stell für den ersten Bildschirm unter Bildausschnitt den Teil deines Bildes ein, den er zeigen soll, zum Beispiel Ganzes Bild. Zieh dann die vier Ecken der Slice auf die Fläche des Templates.
5. Drück Slice hinzufügen für den nächsten Bildschirm und mach dasselbe. Bis zu 16 Slices gehen.
6. Soll ein Bildschirm nur eine Ebene zeigen, wähl diese Ebene im Abschnitt der Slices unter Bild von.
7. Klapp auf demselben Reiter Spout-Ausgabe auf und hak Diese Ausgabe mit Spout senden an. Öffne das Ausgabefenster, es muss offen sein.
8. Wähl in OBS in der Quelle Spout2 Capture diesen neuen Sender und nicht den des Hauptbilds.
9. Speicher die Arbeit: Tipp unter Venue-Setups den Namen der Welt ein und drück Speichern unter.

> Hinweis: Der Spout-Sender des Hauptbilds und die Netzwerk-Ausgabe tragen keine Slices. Das tun nur das Ausgabefenster, sein eigener Spout-Sender und sein NDI.

## Mit Ebenen an ihrem Platz {#screens-layers}

1. Lad das Template in die Bibliothek, leg es auf die oberste Ebene und stell die Deckkraft der Ebene auf ungefähr 0,4. Das ist dein Plan, solange du einrichtest.
2. Nimm eine Ebene für jeden Bildschirm. Öffne das Fenster Ebene, Abschnitt Transformation.
3. Stell Skalierung und Position X und Y so ein, dass die Ebene auf ihrer Fläche liegt. Ohne Haken bei Skalierung koppeln kannst du sie auch verzerren.
4. Spiel auf jeder Ebene einen Testclip, zum Beispiel Test Card, und prüf die Ränder.
5. Stopp das Template mit X in der Ebenenleiste. Vergiss das nicht vor der Show.
6. Speicher den Look als Preset mit dem Namen der Welt.

Die Transformation gehört zur Ebene, jeder Clip darauf landet also in derselben Fläche.

## Das solltest du sehen {#screens-check}

- Mit dem Testclip Test Card zeigt jeder Bildschirm in der Welt die ganze Karte oder den Teil, den du willst, mit geraden Rändern.
- Am Rand eines Bildschirms ist nichts vom Bild des Nachbarn zu sehen.
- Der VRSL-Streifen ist frei, falls es einen gibt.

## Wenn es nicht klappt {#screens-trouble}

| Was du siehst | Was du tust |
| --- | --- |
| Eine dünne Linie vom Nachbarbild am Rand | Zieh die Slice ein oder zwei Pixel kleiner. Die Kompression des Streams mischt die Farben an der Grenze |
| Das Bild auf einem Seitenbildschirm ist spiegelverkehrt | Manche Welten drehen die Fläche. Nimm für diese Slice Horizontal spiegeln |
| Alles sitzt ein Stück neben der Fläche | OBS skaliert die Quelle. Nimm An Bildschirm anpassen und stell Basis- und Ausgabeauflösung auf 1920 x 1080 |
| Das Licht spinnt, sobald das Bild hell wird | Eine Slice liegt über dem VRSL-Streifen, siehe [VRSL-Licht durch das Bild](#vrsl-light) |
| Die Welt zeigt das alte Bild ohne Flächen | OBS liest noch den Sender des Hauptbilds |

# Projektor oder LED-Wand {#projector-led}

Hier kommt das Bild auf einen Projektor, auf zwei Projektoren nebeneinander oder auf eine LED-Wand. Für einen Bildschirm reicht der erste Abschnitt. Dazu passen: [Ausgaben, Mapping und OBS](#outputs), [Kantenüberblendung und Farbe](#outputs/blending), [LED-Pixel-Mapping](#stage/pixelmap).

## Das brauchst du {#proj-need}

- Das Kabel steckt im PC, bevor du NyrexVJ startest. In den Anzeigeeinstellungen von Windows muss der Bildschirm auf Erweitern stehen und nicht auf Duplizieren.
- Die echte Auflösung des Projektors oder des LED-Prozessors.
- Zugriff auf den Projektor: Seine eigene Trapezkorrektur und seine Bildverbesserer sollten aus sein, sie machen Verzögerung.

## Ein Bildschirm oder Projektor {#proj-one}

1. Öffne Ausgabe, Ausgänge und Mapping.... Der Reiter Ausgabe 1 ist offen.
2. Wähl den Bildschirm in der Liste der Anzeigen.
3. Drück Öffnen und dann Vollbild. Das Bild füllt den Bildschirm.
4. Hak Testbild an. Stell Schärfe und Lage des Projektors so ein, dass die äußere Linie auf allen Seiten zu sehen ist.
5. Steht der Projektor schräg, zieh im Editor die vier Ecken auf die Ecken der Wand. Mit den Verzerrungspunkten biegst du das Bild für eine runde Wand.
6. Nimm den Haken bei Testbild wieder weg.
7. Tipp unter Venue-Setups den Namen des Ortes ein und drück Speichern unter.

> Tipp: `Strg+Umschalt+I` zeigt fünf Sekunden lang eine große Zahl auf jeder offenen Ausgabe. So siehst du sofort, welcher Bildschirm welcher ist.

## Zwei oder mehr Projektoren für ein breites Bild {#proj-two}

1. Gib jedem Projektor eine Ausgabe: Schalt Ausgabe 2 mit Diesen Ausgang verwenden ein und wähl ihre Anzeige.
2. Stell unter Ausgänge anordnen Spalten auf 2, Zeilen auf 1 und Überlappung auf ungefähr 15 Prozent und drück Ausgänge anordnen. NyrexVJ stellt die Bildausschnitte und die weichen Kanten ein.
3. Öffne alle Ausgaben im Vollbild und schalt auf beiden das Testbild ein.
4. Beweg die Projektoren oder die Ecken, bis die Linien der Überlappung aufeinanderliegen.
5. Schalt das Testbild aus und spiel ein helles, gleichmäßiges Bild. Ist die Überlappung zu hell oder zu dunkel, ändere Kurve und Gamma im Abschnitt der Kantenüberblendung.
6. Ist die Überlappung bei einem schwarzen Bild heller, heb Schwarzwert ein wenig an.
7. Speicher das Venue-Setup.

Bis zu vier Ausgaben gehen. Nimm Bildschirme mit derselben Bildwiederholrate, sonst reißt ein bewegtes Bild an der Naht.

## LED-Wand mit Prozessor {#proj-led}

Ein LED-Prozessor ist für den PC ein Bildschirm. Die Wand zeigt davon oft nur einen Teil, von der linken oberen Ecke an.

1. Schließ den Prozessor an und wähl ihn als Anzeige einer Ausgabe.
2. Frag nach der Größe der Wand in Pixeln, zum Beispiel 1536 x 768.
3. Zieh die Slice in die linke obere Ecke und gib ihr genau diese Größe. Die Felder der Ecken nehmen Zahlen und Rechnungen wie `1536/1920`.
4. Stell Bildausschnitt auf den Teil des Bildes, der die Form der Wand hat, damit nichts gestaucht wird.
5. Klapp Hilfsbild und LED-Raster auf, dann siehst du im Editor die Grenzen der einzelnen Panels.
6. Stell die Helligkeitsgrenze der Ausgabe unter das Maximum. Ein weißes Bild mit voller Leistung ist hart für die Augen und für das Netzteil.
7. Speicher das Venue-Setup.

LED-Streifen und Matrizen ohne Prozessor, die über Art-Net laufen, gehören zum [LED-Pixel-Mapping](#stage/pixelmap).

## Das solltest du sehen {#proj-check}

- Mit dem Testbild sind alle Linien gerade, und der Kreis ist rund.
- Die Statusleiste zeigt, wie viele Ausgabefenster offen sind.
- Nach einem Neustart findet NyrexVJ dieselbe Anzeige wieder, auch wenn sich ihre Nummer geändert hat.

## Wenn es nicht klappt {#proj-trouble}

| Was du siehst | Was du tust |
| --- | --- |
| Das Bild ist auf dem falschen Bildschirm | Verlass das Vollbild mit `Esc`, wähl in der Liste die richtige Anzeige und drück Vollbild |
| Bildschirm fehlt | Kabel ab oder Projektor aus. Das Fenster wartet und geht von allein zurück, wenn die Anzeige wieder da ist |
| Statt des Bildes ist der Desktop zu sehen | Das Fenster ist nicht im Vollbild. Drück darin `F11` |
| Der Kreis ist ein Ei | Die Auflösung des Projektors passt nicht, oder Ganzes Fenster füllen ist bei einem anderen Format an |
| Das Bild ruckelt nur auf dem Projektor | Seine Bildwiederholrate ist anders als die des Hauptbildschirms. Stell beide auf 60 Hz |
| Die Farben sind blass | Wähl die richtige Einstellung unter [Die Anzeige einer Ausgabe](#color/color-display) |

# Ausgaben, Mapping und OBS {#outputs}

Eine Ausgabe ist ein Fenster mit dem fertigen Bild für einen Projektor, eine LED-Wand oder ein anderes Programm. Dieses Kapitel behandelt die Wege aus NyrexVJ hinaus: OBS, Ausgabefenster, Slices und Mapping für Projektoren, NDI und OMT fürs Netzwerk und was du gegen Verzögerung tust. Dazu passen: [Projektor oder LED-Wand](#projector-led), [In eine VRChat-Welt streamen](#stream-to-vrchat), [Mehrere Welt-Bildschirme in einem Bild](#world-screens).

| Du willst | Dann geh zu |
| --- | --- |
| In eine VRChat-Welt streamen | [In eine VRChat-Welt streamen](#stream-to-vrchat) |
| Das Bild auf einem Projektor oder einer LED-Wand zeigen | [Projektor oder LED-Wand](#projector-led) |
| Mehrere Bildschirme einer Welt aus einem Bild füllen | [Mehrere Welt-Bildschirme in einem Bild](#world-screens) |
| Alles zu einem einzelnen Teil | Die Abschnitte hier unten |

## Das Bild an OBS schicken {#obs}

### Unter Windows mit Spout {#obs-spout}

Spout reicht das fertige Bild ohne Bildschirmaufnahme und fast ohne Last an OBS weiter.

1. Hak in NyrexVJ im Menü Ausgabe oder unter Einstellungen, Ausgabe Per Spout an OBS senden an und wähl einen Sendernamen. Die Seite sagt dann Sendet als und den Namen.
2. Installier in OBS einmal das obs-spout2-plugin. Der Knopf OBS-Spout-Plugin öffnet seine Seite.
3. Füg in OBS eine Quelle namens Spout2 Capture hinzu und wähl den Sender aus der Liste.

### Andere Wege {#obs-other}

- **NDI.** Über NDI senden im Menü Ausgabe schickt das Hauptbild über das Netzwerk, an OBS mit dem NDI-Plugin, an Resolume, vMix oder NDI Studio Monitor. Das geht auf jedem System und auch von einem Computer zum anderen.
- **Fensteraufnahme.** Öffne das Ausgabefenster und nimm es in OBS auf. Das geht immer, kostet aber mehr.

Spout und NDI des Hauptbilds starten beim nächsten Mal wieder, wenn sie beim Schließen von NyrexVJ an waren. Sie enthalten die Komposition oder die Ebene, die du unter [Video-Routing](#outputs/video-routing) wählst, nicht das Mapping eines Ausgabefensters. Für das gemappte Bild hat jede Ausgabe ihr eigenes Spout (Windows) und NDI, siehe [NDI und Spout pro Ausgabe](#outputs/ndi-output).

## Video-Routing {#video-routing}

Ein Route-Clip spielt das Bild einer anderen Ebene, mehrerer Ebenen zusammen oder des Masters in einer eigenen Ebene. So benutzt du ein Bild zweimal, zum Beispiel groß im Hintergrund und klein mit einem Effekt davor.

1. Öffne die Bibliothek, Filter Routing, und leg einen Route-Clip in eine Zelle.
2. Spiel ihn wie jeden anderen Clip. Seine Effekte, Deckkraft, Mischmodus und Farbkorrektur wirken auf das geroutete Bild.
3. Ausgabe, Video-Routing... zeigt jede Quelle mit einer kleinen Live-Vorschau und wer sie benutzt.

| Clip | Was er zeigt |
| --- | --- |
| Route: eine Ebene | Das Bild der Ebene nach ihren Effekten, vor Deckkraft und Mischmodus |
| Route: die ersten Ebenen zusammen | Die Mischung dieser Ebenen |
| Route: Master | Das Bild nach den Master-Effekten, vor Master-Pegel und Farbkorrektur |
| Feedback | Dieselben Quellen, aber ein Bild später. Eine Ebene kann sogar ihr eigenes Bild benutzen |

- Eine Wahl, die eine Schleife ergäbe, wird gesperrt. Die Ebene zeichnet nichts, und das Fenster sagt Gesperrt, das wäre eine Schleife. Nimm einen Feedback-Clip, wenn du mit Absicht eine Schleife willst.
- Läuft die Quelle nicht, ist der Route-Clip durchsichtig.

### Nur eine Ebene an OBS schicken {#video-routing-send}

Unter Bilder, die an andere Programme gehen, haben Spout, NDI und Aufnahme je eine Wahl: Master, eine Ebene, die ersten Ebenen zusammen oder Ausgewählte Ebene. Alles außer Master geht ohne Master-Effekte, Pegel und Farbkorrektur hinaus. Die Ausgabefenster zeigen immer den Master. Fügst du Ebenen ein, entfernst oder verschiebst du sie, folgt die Wahl ihrer Ebene.

> Tipp: Soll OBS nur den Hintergrund bekommen, wähl für Spout Ebene 1 und lass die Ausgabefenster auf dem Master.

## Ausgabefenster {#output-windows}

Einstellungen, Ausgabe hat einen Reiter für jede von bis zu vier Ausgaben. Ausgabe 1 ist immer in Benutzung, die anderen schaltest du mit Diesen Ausgang verwenden ein.

1. Wähl den Bildschirm der Ausgabe.
2. Drück Öffnen. Das Fenster öffnet sich als normales Fenster mit Titelleiste. Zieh es dorthin, wo du es haben willst.
3. Drück `F11`. Im Hauptfenster schaltet das alle offenen Ausgaben auf Vollbild, jede auf dem Bildschirm, der für sie gewählt ist. In einem Ausgabefenster geht genau dieses Fenster ins Vollbild, auf dem Bildschirm, auf dem es liegt.
4. `Esc` oder `F11` verlässt das Vollbild.

Alle öffnen, Alle schließen, Vollbild und Fenster über den Reitern wirken auf jede Ausgabe. Zwei Ausgaben auf demselben Bildschirm bekommen eine Warnung, weil sie übereinander liegen würden. Soll das Fenster zusammen mit dem Programm aufgehen, hak Ausgabefenster beim Start öffnen unter Einstellungen, Allgemein an. Es kommt dann so zurück, wie es war, auch im Vollbild.

![Die Seite Ausgabe in den Einstellungen](settings-output.webp)

### Mehr für jede Ausgabe {#output-window-more}

| Einstellung | Was sie macht |
| --- | --- |
| Einfrieren | Hält das Bild dieser Ausgabe, während du etwas änderst |
| Helligkeitsgrenze | Hält jede Farbe dieser Ausgabe unter einem Wert |
| Testbild | Zeigt ein Raster statt des Bildes, siehe [Testbild](#outputs/test-pattern) |
| Bildrate in den Ausgabefenstern | Im Menü Ausgabe. Zeigt die Bildrate auf der Ausgabe, gut für einen Test |
| Nummer jedes Ausgangs zeigen | Im Menü Ausgabe oder mit `Strg+Umschalt+I`. Zeigt auf jedem Bildschirm, welche Ausgabe er ist |
| Anzeigeinfo | Name, Größe und die Bildgrößen, die der Bildschirm anbietet |

`Strg+Umschalt+D` schließt alle Ausgaben auf einmal.

### Wenn ein Bildschirm verschwindet {#output-display-lost}

Eine Ausgabe merkt sich ihren Bildschirm über Name, Größe und Nummer, sie findet ihn also wieder, wenn sich die Reihenfolge deiner Bildschirme ändert. Verliert ein Projektor den Strom oder fällt ein Kabel heraus, verlässt die Ausgabe das Vollbild und wartet in einem Fenster. Die Statusleiste zeigt in Orange Ausgabe-Bildschirm fehlt. NyrexVJ schiebt eine Vollbild-Ausgabe nie von selbst auf einen anderen Bildschirm. Ist der Bildschirm zurück, geht das Fenster dort wieder ins Vollbild.

Zwei Bildschirme desselben Modells heißen gleich. Wird der falsche genommen, bekommen beide die Warnung Gleicher Bildschirm wie, und du wählst in der Liste den richtigen.

## Wenn das Fenster minimiert oder verschoben wird {#minimized}

Das Bild bleibt nicht stehen, wenn du das Hauptfenster minimierst. Die Engine und jede Ausgabe laufen weiter: die Ausgabefenster, Spout, NDI, die Aufnahme, der Netzwerk-Sync, MIDI und OSC. Nur die Oberfläche wird nicht gezeichnet, das spart Arbeit.

Unter Windows laufen die Ausgaben auch weiter, während du das Fenster ziehst, seine Größe änderst oder ein Menü offen hältst. Danach steht im Protokoll eine Zeile mit der längsten Lücke. Bleibt eine Ausgabe beim Verschieben doch einmal stehen, sag den Maintainern Bescheid und häng diese Zeile an.

## Testbild {#test-pattern}

Testbild im Reiter einer Ausgabe zeigt statt des Bildes ein Raster mit Diagonalen, einen Kreis, ein Kreuz und einen Verlauf. Es wird mit den Slices, Ecken, der Verzerrung, den Masken und der Überblendung der Ausgabe gezeichnet, aber ohne die Farbe der Ausgabe. Nimm es, um Projektoren auszurichten, bevor die Türen aufgehen. Die Option `--output-pattern` startet NyrexVJ mit eingeschaltetem Testbild, siehe [Die Befehlszeile](#cli). Sync-Balken sind ein zweites Testbild, siehe [Frame-Lock und Verzögerung](#outputs/frame-lock).

## Wenn sich der Grafiktreiber zurücksetzt {#driver-reset}

Einstellungen, Leistung, Grafiktreiber hat die Option Grafiktreiber-Resets erkennen. Sie ist anfangs aus und gilt ab dem nächsten Start. Ist sie an, speichert NyrexVJ nach einem Reset des Grafiktreibers die Sitzung und startet sich selbst neu. Siehe [Leistung](#performance/perf-memory).

> Warnung: Für Neustarts hintereinander gibt es keine Grenze. Meldet ein Treiber direkt nach jedem Start einen Reset, schalt die Option wieder aus. Probier sie zu Hause aus, bevor du dich darauf verlässt.

## Slices und Bildausschnitt {#slices}

Eine Slice zeigt einen Teil des Bildes in einem Teil der Ausgabe. Du brauchst Slices, wenn eine Ausgabe mehrere Flächen füttert oder wenn sich mehrere Projektoren ein Bild teilen. Eine Ausgabe hat bis zu 16.

1. Öffne den Reiter der Ausgabe und drück Slice hinzufügen. Duplizieren und Entfernen stehen daneben.
2. Stell den Bildausschnitt ein. Das ist der Teil der Komposition, den die Slice zeigt, als Links, Oben, Breite und Höhe in Prozent oder mit den Knöpfen Ganzes Bild und den vier Hälften.
3. Zieh die Slice auf der Zeichenfläche an ihren Platz. Die anderen Slices siehst du dort in Blau.
4. Gib ihr einen Namen. Diese Slice anzeigen schaltet sie ein und aus.

- **Ganzes Fenster füllen** streckt das Bild über das Fenster. Ist es aus, behält das Bild seine Proportionen und bekommt schwarze Balken.
- **Horizontal spiegeln** und Vertikal spiegeln drehen es für Rückprojektion um.
- Spätere Slices werden über frühere gezeichnet. Wo eine Slice eine Maske hat, scheint die darunter durch.
- Die erste Slice bestimmt den Rahmen des Fensters. Entfernst du sie, wird die zweite zur ersten.
- **Alles für diesen Ausgang zurücksetzen** entfernt alle zusätzlichen Slices, die Maske und die Farbe.

## Mehr Werkzeuge im Ausgabe-Editor {#output-editor}

| Werkzeug | Was es macht |
| --- | --- |
| Rückgängig, Wiederherstellen | Oben in den Ausgabe-Einstellungen, oder `Strg+Z` und `Strg+Y`, solange das Fenster vorne ist. Der Editor hat eine eigene Liste mit 64 Schritten |
| Wiederholen (`Strg+D`) | Kopiert die Slice neben sich selbst, versetzt um ihre eigene Breite im Bild und auf der Ausgabe. Gut für eine Reihe gleicher Bildschirme |
| Auf Ausgang verschieben... | Verschiebt die Slice samt Mapping auf eine andere Ausgabe |
| Mitte, Links/rechts spiegeln, Oben/unten spiegeln | Setzen die Slice an ihren Platz auf der Ausgabe |
| Eingang übernehmen | Gibt der Slice auf der Ausgabe denselben Platz und dieselbe Größe wie ihrem Bildausschnitt |
| Nach links drehen, Nach rechts drehen | Drehen das Bild der Slice um 90 Grad, für einen hochkant stehenden Bildschirm |
| Pfeile | Ändern die Zeichenreihenfolge |
| Slice-Gruppen | Neue Gruppe mit dem gewählten Slice legt eine Gruppe an. An und Aus schalten alle ihre Slices, Gleiche Farbe gibt ihnen die Farbe der gewählten Slice |
| Bild von | Lässt eine Slice eine Ebene, eine Gruppe, die Vorschau oder das Bild einer anderen Ausgabe zeigen statt der Komposition |
| Ganzes Bild, Linke Hälfte, Rechte Hälfte, Obere Hälfte, Untere Hälfte | Setzen den Bildausschnitt mit einem Klick |
| Drehung | Dreht den Bildausschnitt um seine Mitte, für Bildschirme, die schräg hängen |
| Slice-Raster | Spalten, Zeilen und Slice-Raster erstellen ersetzen alle Slices durch ein Raster gleich großer |
| Hilfsbild und LED-Raster | Ein Foto oder Plan der Bühne unter der Fläche mit einer Deckkraft des Hilfsbilds, und die Ränder der LED-Panels, zum Beispiel 8 quer und 4 nach unten. Beides ist nur im Editor zu sehen |
| An anderen Slices einrasten | Punkte rasten an den Kanten anderer Slices ein. Mit Umschalt setzt du einen Punkt frei |

Jedes Zahlenfeld rechnet auch, zum Beispiel `1920/3`.

## Polygon-Slices und virtuelle Screens {#polygon-slices}

**Polygon-Slice** ist eine Slice mit bis zu 32 Punkten. Fang mit Dreieck, Fünfeck, Sechseck, Stern oder Kreis an und zieh die Punkte. Jeder Punkt hat einen Platz im Bild und einen Platz in der Ausgabe. Ausgang wie Eingang setzt alle Punkte dorthin, wo sie im Bild sind, und Zurück zum Rechteck macht wieder eine normale Slice daraus. Verzerrung und Kantenüberblendung gehen bei Polygon-Slices nicht, Weiche Kante schon.

**Virtueller Screen** ist eine Ausgabe ohne Fenster und mit eigener Größe, möglich für die Ausgaben 2 bis 4. Andere Ausgaben nehmen ihr fertiges Bild mit Bild von, Ausgabe N. So baust du ein kompliziertes Bild einmal und benutzt es auf mehreren Ausgaben. Es kann ein Bild später ankommen.

## Slice-Layouts {#slice-layouts}

Ein Slice-Layout ist ein gespeicherter Satz von Bildausschnitten, den du auf jeder Ausgabe wieder benutzen kannst, zum Beispiel links, Mitte und rechts.

1. Öffne Einstellungen, Ausgabe, Slice-Layouts.
2. Wähl ein Layout. Eingebaut sind Ganzes Bild, Links und rechts, Oben und unten, Drei Spalten, Drei Zeilen, Vier Viertel und Mitte und zwei Seiten.
3. Drück Bildausschnitte verwenden. Das setzt Bildausschnitt, Name und Sichtbarkeit der Slices und fügt Slices hinzu, wenn das Layout mehr braucht. Verwenden und andere Slices entfernen nimmt den Rest auch weg.

Ecken, Verzerrung, Masken, Farbe und Kantenüberblendung der Slices bleiben, wie sie sind. Slices als Layout speichern hebt deine eigene Anordnung unter einem Namen auf.

## Ecken, Verzerrung und Masken {#warp-masks}

### Das Bild auf eine Wand anpassen {#warp-corners}

Die Zeichenfläche zeigt die Ausgabe so, wie der Projektor sie zeichnet. Schalt dabei das [Testbild](#outputs/test-pattern) ein.

1. Zieh an den Quadraten an den vier Ecken, bis das Bild gerade auf der Wand liegt.
2. Bei einer gekrümmten Fläche zieh an den runden Punkten. Verzerrungspunkte stellt das Raster von 2 x 2 bis 17 x 17 ein. Bieg in kleinen Schritten, denn ein Punkt, der zu weit wandert, faltet das Bild über sich selbst.
3. Für eine runde Kurve setz das Häkchen bei Bezier-Griffe, klick einen Punkt oder eine Ecke an und zieh an den blauen Griffen, um die Linien durch ihn zu biegen.

Ecken zurücksetzen und Verzerrung zurücksetzen gehen zurück zum einfachen Rechteck.

### Eine Form ausschneiden {#mask-shape}

Eine Maske schneidet eine Slice auf eine Form zu, zum Beispiel um einen Pfeiler oder ein Bühnenbild herum. Sie liegt im Raum der Ausgabe, bleibt also, wo sie ist, wenn das Bild wechselt.

| Art | So geht es |
| --- | --- |
| Polygon | Schalt Maske verwenden ein und wähl Maske über der Zeichenfläche. Rechteck, Ellipse, Dreieck und Sechseck sind gute Anfänge. Zieh an den grünen Punkten, Doppelklick setzt einen dazu, Rechtsklick nimmt einen weg. Bis zu 32 Punkte |
| Gekrümmte Kanten | Kanten glätten macht aus den Ecken Kurven mit je zwei blauen Griffen. Mit Alt bewegst du einen Griff allein. Gerade Kanten geht zurück |
| Freihand | Drück, zeichne um die Fläche herum und lass los. Der Strich wird eine normale Maske, die du bearbeiten kannst |
| Bild | Such mit ... die Bilddatei aus und drück Bild verwenden. PNG, JPG, BMP, TGA und SVG gehen, bis 8192 Pixel. Weiße oder deckende Teile zeigen die Slice |

- **Weiche Kante** verwischt den Rand um bis zu 25 Prozent der Bildhöhe, **Invertieren** versteckt das Innere statt des Äußeren.
- **Maske hinzufügen** legt eine weitere Maske für die Slice an. Du bearbeitest immer Maske Nummer 1, und **Nächster** tauscht sie mit der nächsten. Alle Masken schneiden die Slice gemeinsam aus, eine umgekehrte Maske macht also ein Loch. **Diese Maske entfernen** nimmt eine weg.
- NyrexVJ kopiert ein Maskenbild in seinen eigenen Ordner. Fehlt es später, bleibt die Slice versteckt, und die Seite sagt, warum. Bild neu laden versucht es noch einmal.

## Kantenüberblendung und Farbe {#blending}

### Zwei Projektoren, ein Bild {#blending-edges}

Wo sich zwei Projektoren überlappen, leuchten beide. Die Kantenüberblendung blendet dort jeden von ihnen aus, dann sieht die Überlappung aus wie der Rest.

1. Lass die beiden Bilder überlappen, etwa 10 bis 20 Prozent. [Ausgänge anordnen](#outputs/arrange) richtet das für dich ein.
2. Stell bei beiden Nachbarn dieselbe Breite ein, an der Kante, die sie teilen: Links, Rechts, Oben oder Unten.
3. Schau dir ein graues Bild an. Ist die Überlappung heller oder dunkler als der Rest, ändere Verlauf und Gamma. 2,2 passt zu den meisten Projektoren. Luminanz und Gamma R/G/B sind für die Feinarbeit.
4. Heb den Schwarzwert, wenn ein schwarzes Bild in der Überlappung heller aussieht als daneben.

Weiche Kante blendet das Bild zum Umriss einer Slice jeder Form aus, auch bei Polygonen und Kreisen.

### Die Farben angleichen {#blending-colour}

Jede Slice hat ihre eigene Farbkorrektur, und die ganze Ausgabe auch. Damit gleichst du Projektoren unterschiedlichen Alters an.

| Regler | Bereich |
| --- | --- |
| Verstärkung für Rot, Grün und Blau | 0 bis 150 % |
| Sättigung | 0 bis 200 % |
| Kontrast | 25 bis 200 % |
| Gamma | 0,4 bis 2,5 |
| Schwarzanhebung | 0 bis 30 % |

Farbe dieser Slice wirkt zuerst, dann Farbe dieses Ausgangs, die beiden addieren sich also. Auf dem Testbild siehst du keine von beiden. Farbe zurücksetzen geht zurück. Anzeige dieses Ausgangs sagt NyrexVJ, was der Projektor erwartet, siehe [Die Anzeige einer Ausgabe](#color/color-display).

## Mehrere Projektoren auf einmal {#arrange}

Ausgänge anordnen richtet ein Raster aus überlappenden Projektoren mit einem Klick ein.

1. Trag die Zahl der Spalten und Zeilen ein, zum Beispiel 2 x 1, 3 x 1 oder 2 x 2. Bis zu vier Ausgaben sind möglich.
2. Trag die Überlappung in Prozent des ganzen Bildes ein.
3. Drück Ausgänge anordnen. NyrexVJ schaltet die Ausgaben ein und setzt ihre Bildausschnitte und die Kantenüberblendung.
4. Richte die Ecken aus, dann die Farben.

Ecken, Verzerrung, Helligkeit, Masken, Schwarzwert und Farben, die du vorher eingestellt hast, bleiben.

## 3D-Mapping auf Flächen {#spatial}

Ecken und Verzerrung passen ein Bild auf einen flachen Bildschirm an. 3D-Mapping ist für einen Raum mit echten Dingen darin, etwa einer Wand, einem Pfeiler oder einem Quader: Du sagst NyrexVJ, wo der Projektor steht und wo die Flächen sind, und das Bild wird mit der richtigen Perspektive darauf gezeichnet. Es ist aus, bis du es einschaltest, es gilt pro Slice, und die anderen Slices und Ausgaben bleiben flach, ein Venue kann also beides mischen.

Öffne Einstellungen, Ausgabe, wähl die Ausgabe und such den Block 3D-Mapping. Hak 3D-Mapping für diese Slice verwenden an. NyrexVJ beginnt mit einem Projektor und einer Wand davor. Solange es an ist, werden die Ecken und die Verzerrung dieser Slice nicht benutzt; die Maske, die Kantenüberblendung und die Farbe gelten weiter.

### Den Raum beschreiben {#spatial-room}

Jede Position ist in Metern: X nach rechts, Y nach oben, Z zum Publikum. Stehen alle Winkel auf null, blickt ein Projektor entlang minus Z, also vom Publikum weg. Positives Gieren dreht ihn nach links, positives Nicken nach oben, positives Rollen hebt seine rechte Seite. Der Block zeigt das über den Reglern.

Trag zuerst den Projektor ein:

| Wert | Was er bedeutet |
| --- | --- |
| Position, Winkel | Wo der Projektor steht und wohin er zeigt. Auf die Projektionsflächen ausrichten dreht ihn zur Mitte der Flächen |
| Sichtfeld, Projektionsverhältnis | Wie weit das Objektiv öffnet. Beides ist dieselbe Einstellung, das Verhältnis steht im Datenblatt |
| Seitenverhältnis | Muss zur Ausgabe passen |
| Lens-Shift | Für Projektoren, die nach oben werfen |
| Nah und fern | Zwischen diesen beiden Abständen werden die Flächen gezeichnet |

Dann füg die Projektionsflächen hinzu, also die echten Dinge, die der Projektor beleuchtet. Wand hinzufügen und Quader hinzufügen geben dir einen Anfang, und bis zu 16 Flächen passen hinein.

- Eine Fläche hat vier Ecken in Metern. Von vorn gesehen ist die Reihenfolge oben links, oben rechts, unten rechts, unten links.
- Die Vorderseite muss zum Projektor zeigen. Die Rückseite wird nur mit Beide Seiten gezeichnet.
- Bildausschnitt ist der Teil des Bildes auf dieser Fläche, von 0 bis 1. Ganzes Bild zeigen setzt ihn zurück.
- Unterteilungen machen die Fläche feiner. Eine ebene braucht sehr wenige.

Zwei Auswahlknöpfe unter dem Haken bestimmen, was die Flächen zeigen:

| Wahl | Was du bekommst |
| --- | --- |
| Bild auf den Projektionsflächen | Jede Fläche zeigt ihren eigenen Ausschnitt des Bildes |
| Bild aus Sicht eines Betrachters | Eine virtuelle Kamera steht im Raum, der Betrachter. Jede Fläche zeigt, was er dort sehen würde. Nimm das für erzwungene Perspektive, bei der ein Bild nur von einem Punkt aus richtig aussieht |

### Von Hand kalibrieren {#spatial-calibrate}

Die Kalibrierung findet aus Punkten, die du kennst, heraus, wo der Projektor wirklich steht. Du brauchst ein Maßband und etwas Geduld.

1. Such Punkte aus, die du im Raum wiederfindest, etwa Ecken und Markierungen auf den Flächen, und miss sie in denselben Koordinaten wie die Flächen. Vier Punkte sind das Minimum, und sie dürfen nicht auf einer Linie liegen. Verteil sie über die Flächen und nimm mehr für ein besseres Ergebnis.
2. Füg sie unter Kalibrierung mit Punkt hinzufügen oder Ecken der gewählten Projektionsfläche hinzufügen ein. Gib die Position unter Ort im Raum ein.
3. Hak Punkte auf der Ausgabe anzeigen an und schalt das Testbild ein. Jeder Punkt zeigt ein grünes Kreuz, wo das Licht landen soll, und ein oranges X, wo ihn die aktuelle Lage des Projektors hinsetzt.
4. Verschieb für jeden Punkt das grüne Kreuz, mit der Maus oder mit den Pfeiltasten (ein Pixel bei 1920 Breite, zehn mit Umschalt), bis das Licht auf der echten Markierung landet. Kreuz dorthin setzen, wo die Lage den Punkt hinsetzt zeigt dir, was die Lage gerade sagt.
5. Drück Lage des Projektors berechnen. Das Ergebnis zeigt den mittleren und den größten Fehler in Pixeln bei 1920 Breite, und die Liste zeigt den Fehler jedes Punktes. Ein Punkt mit großem Fehler ist meist falsch gemessen oder das Kreuz sitzt auf der falschen Markierung.
6. Wenn die Zahlen gut aussehen, drück Auf den Projektor anwenden. Rückgängig bringt die alte Lage zurück. Ein Ergebnis, das nicht passt, wird gemeldet und ändert nichts.

Lass Sichtfeld mitberechnen aus, wenn du das Objektiv kennst; mit der Option brauchst du sechs Punkte, und die Lage wird unruhiger.

> Tipp: Schau auf die Zeile unter dem Titel des Blocks. Sie zählt die Dreiecke, die gezeichnet werden, die abgewandt sind, die hinter dem Projektor liegen, die an der Nahebene abgeschnitten werden und die außerhalb des Bildes liegen. Daran siehst du schnell, warum eine Fläche dunkel bleibt.

### Gut zu wissen {#spatial-limits}

- Ein Pfeiler vor einer Wand verdeckt sie, wie im echten Raum.
- Gib bei mehreren Projektoren jeder Ausgabe ihren eigenen Projektor, kalibrier jeden einzeln und stell die Kantenüberblendung bei beiden wie gewohnt ein. Die Überblendung weiß nicht, auf welche Fläche das Licht trifft.
- Die Markierungen werden auf das Ausgabefenster gezeichnet, nicht in NDI.
- Ausgabe, Bühnen-Simulator... zeigt dir, was deine Flächen und Projektoren abdecken, ohne dass du im Raum bist, siehe [Bühnen-Simulator](#stage/stagesim).
- Nicht gebaut: Kalibrierung mit einer Kamera, Linsenverzerrung, Flächen, die keine ebenen Rechtecke sind, und ein Projektor, der sich während der Show bewegt.

> Warnung: 3D-Mapping wurde gegen ein Rechenmodell von Projektor und Raum getestet, nicht mit einem echten Projektor. Kalibrier vor der Show mit echten Punkten und prüf das Ergebnis mit einem Maßband.

## Kuppel: ein Fulldome-Bild auf einer Halbkugel {#dome}

Für ein Planetarium oder ein Zelt mit Kuppel. Das Bild muss ein Domemaster sein, ein rundes Fischaugen-Bild mit dem Zenit in der Mitte.

1. Öffne den Block 3D-Mapping der Ausgabe, geh zu Kuppel und setz das Häkchen bei Fulldome.
2. Trag Mitte und Radius der Kuppel in Metern ein.
3. Gib jedem Projektor seinen Platz, wie unter [Den Raum beschreiben](#outputs/spatial-room). Beamer auf den Zenit richten ist ein guter Anfang.
4. Jede Ausgabe zeigt jetzt ihren Teil der Kuppel.

| Einstellung | Was sie tut |
| --- | --- |
| Neigung | Kippt die Kuppel zum Publikum |
| Rotation | Dreht das Bild um den Zenit, damit seine Vorderseite zum Publikum zeigt |
| Abdeckung | 180 für eine Halbkugel, mehr für ein Fischauge, das unter den Horizont reicht |

## Venue-Setups {#venues}

Ein Venue-Setup speichert alle Ausgaben eines Raums in einer kleinen Datei: Bildschirme, Slices, Ecken, Verzerrung, Masken, Überblendung, Farbe und die NDI-Einstellungen. Du baust das Mapping einmal in einem Club und lädst es beim nächsten Mal mit einem Klick.

1. Richte deine Ausgaben und Slices ein.
2. Tipp unter Venue-Setups einen Namen und drück Speichern unter. Überschreiben ersetzt ein Setup, das es schon gibt.
3. Wähl das Setup beim nächsten Mal in der Liste und drück Laden, dann öffne die Ausgaben. `--venue NAME` lädt eins schon beim Start.

Duplizieren, Löschen und Ordner öffnen verwalten die Liste. Exportieren schreibt ein Setup in eine Datei, Importieren liest eins, und du kannst eine Setup-Datei auch auf das Fenster ziehen.

> Tipp: Hast du ein Setup von einem anderen Computer geladen, schau zuerst auf die Liste der Bildschirme. Ein Setup kennt nur die Nummer eines Bildschirms, es kann also auf einen zeigen, der nicht da ist. Auch seine Maskenbilder müssen im Masken-Ordner dieses Computers liegen, ein [Show-Paket](#presets/show-packages) nimmt sie mit.

## NDI und Spout pro Ausgabe {#ndi-output}

Jede Ausgabe kann ihr eigenes Bild an ein anderes Programm schicken, genau wie das Fenster es zeigt, mit Slices, Masken, Verzerrung und Farbe.

1. Öffne das Ausgabefenster. Der Sender läuft nur, solange es offen ist.
2. Hak im Reiter der Ausgabe Diese Ausgabe mit Spout senden (Windows, derselbe Computer) oder Diesen Ausgang als NDI senden (Netzwerk) an und tipp einen Namen.
3. Wähl den Namen im anderen Programm.

Für NDI installier zuerst die kostenlosen NDI Tools, denn NyrexVJ liefert die NDI-Bibliothek nicht mit. Der Reiter zeigt Verbundene Empfänger oder dass er auf einen Empfänger wartet. Eine NDI-Quelle, die niemand ansieht, kostet nichts. Für NDI darf das Fenster höchstens 4096 Pixel breit und hoch sein, und das Bild kommt ein Bild später an.

- **Speicher.** Der Reiter zeigt unter Ausgangsspeicher, wie viel von 384 MiB belegt ist. Braucht ein Setup mehr, zum Beispiel vier 4K-Ausgaben mit NDI und langer Verzögerung, wird das NDI der letzten abgelehnt, und die Ausgaben selbst laufen weiter.
- **In 16 Bit senden** sendet feinere Stufen. Sie sind so fein wie das Ausgabefenster, siehe [10 Bit pro Kanal](#color/color-10bit).
- **Mit Transparenz senden** macht die Flächen außerhalb der Slices und die maskierten Teile durchsichtig. Das geht nur, wenn der Grafiktreiber dem Ausgabefenster einen Alphakanal gibt.

Das ist getrennt von Über NDI senden für das Hauptbild, und beides kann zusammen laufen.

## OMT: Video über das Netzwerk ohne NDI {#omt}

Open Media Transport (OMT) ist ein offener Weg, Video über das Netzwerk zu schicken, ähnlich wie NDI.

1. Hol dir libomt und libvmx von der Release-Seite von OMT. Leg sie neben NyrexVJ oder in den Ordner omt des Datenordners und drück unter Einstellungen, Ausgabe, OMT Erneut suchen.
2. Über OMT senden schickt das Hauptbild. Diesen Ausgang als OMT senden im Reiter einer Ausgabe schickt diese Ausgabe, mit Namen und Qualität.
3. Zum Empfangen nimm einen Stream-Input-Clip und wähl eine Quelle unter OMT-Quelle, oder tipp `omt://host:port` als Adresse.

Das Bild wird nur zurückgelesen, solange ein Empfänger verbunden ist. OMT wurde mit einer Ersatz-Bibliothek getestet, probier es also erst mit deinem Empfänger aus.

## Virtuelle Webcam {#virtual-webcam}

Unter Linux kann das Bild in anderen Programmen als Webcam erscheinen, zum Beispiel in einem Videoanruf.

1. Lad das Modul einmal: `sudo modprobe v4l2loopback video_nr=10 exclusive_caps=1`.
2. Öffne Einstellungen, Ausgabe, Virtuelle Webcam und trag das Webcam-Gerät ein, zum Beispiel /dev/video10.
3. Wähl einen Webcam-Modus und drück Virtuelle Webcam starten.

Unter Windows und macOS schickst du die Ausgabe mit Spout, Syphon oder NDI an OBS und startest dort die virtuelle Kamera.

## Frame-Lock und Verzögerung {#frame-lock}

Mehrere Bildschirme sollen im selben Moment wechseln. Zwei Einstellungen helfen dabei.

- **Auf allen Ausgängen dasselbe Bild zeigen** ist anfangs an. Es zeichnet erst alle Ausgabefenster und tauscht sie dann direkt nacheinander.
- **Verzögerung** hält eine Ausgabe um 0 bis 8 Bilder zurück, zum Beispiel wenn ein LED-Prozessor langsamer ist als die anderen. Die Seite zeigt, wie viele Millisekunden das sind.

### Prüfen {#frame-lock-check}

1. Schalt die Sync-Balken ein. Jede offene Ausgabe zeigt einen Bildzähler, einen Blitz und einen wandernden Balken.
2. Film alle Bildschirme zusammen mit dem Handy, am besten in Zeitlupe.
3. Erhöh die Verzögerung des Bildschirms, der zu früh ist, bis alle dasselbe zeigen.

Die Tabelle Bildwiederholrate und Tausch-Zeiten nennt die Bildwiederholrate jedes Bildschirms und wie gleichmäßig er bedient wird. Ein orangefarbener Hinweis erscheint, wenn die Bildschirme verschiedene Raten haben. Die kann das Programm nicht im Gleichschritt halten, stell also im System dieselbe Rate ein. Die Zahlen sind Zeiten im Programm, erst der Film zeigt, was die Bildschirme wirklich tun.

### Genlock {#genlock}

Die Zeile Genlock sagt immer, dass es nicht aktiv ist, und warum, denn NyrexVJ steuert keine Sync-Karten. Mit einer professionellen Grafikkarte und einer Sync-Karte kannst du eine Ausgabe der Swap Group des Treibers beitreten lassen, siehe [Hardware-Frame-Lock und Genlock](#sync/genlock).

## Das Bild über das Netzwerk schicken {#output-network}

Das Hauptbild kann auch als SRT- oder RTSP-Stream an einen anderen Computer oder einen Streaming-Server gehen, siehe [Netzwerk-Ausgabe: SRT und RTSP](#live-sources/network-output). Derselbe Abschnitt behandelt den Weg über eine DeckLink-Karte. Den Weg in eine VRChat-Welt findest du unter [In eine VRChat-Welt streamen](#stream-to-vrchat).

Diese Wege enthalten das Hauptbild, nicht das Mapping eines Ausgabefensters. Die Aufnahme kann auch eine gemappte Ausgabe nehmen, siehe [Was aufgenommen wird](#recording/record-what).

## Ersatz-Ausgabe und Übernahme {#output-backup}

Zwei PCs können dieselbe Show fahren. Einer ist der Haupt-PC. Der andere steht bereit, folgt der Show und hält seine Ausgaben schwarz. Fällt der Haupt-PC aus, übernimmt der zweite. Projektoren und Videokabel schaltet NyrexVJ nicht um, du brauchst also einen Bildmischer oder Umschalter davor. Alle Schritte stehen unter [Ein Reserve-PC für den Abend](#backup-pc).

## Transparenz auf Ausgaben {#output-alpha}

Die Ausgabefenster, Spout, das NDI des Hauptbilds, die Netzwerk-Ausgabe und eine Live-Aufnahme schreiben ein deckendes Bild. Durchsichtige Teile einer Szene sehen dort schwarz aus. Nur ein Offline-Render mit Transparenter Hintergrund behält die Transparenz, siehe [Transparenz im Render](#recording/offline-alpha).

## Was nie ausprobiert wurde {#outputs-tried}

Das Mapping entstand mit Testbildern und einem Software-Renderer. Diese Dinge haben die Maintainer nicht mit echter Hardware ausprobiert, teste sie also vor der Show in der Location:

- Mehrere echte Projektoren mit Überlappung und 3D-Mapping in einem echten Raum.
- Einen Bildschirm während der Show abziehen.
- Die echten Bibliotheken von NDI und OMT mit einem echten Empfänger und die virtuelle Webcam.
- Sync-Karten und Bildschirme mit verschiedenen Bildwiederholraten.

# Set aufnehmen oder Video rendern {#record-render}

Es gibt zwei Wege zu einer Videodatei. Die **Aufnahme** läuft mit, während du spielst, und nimmt, was rausgeht. Der **Offline-Render** macht aus einer vorbereiteten Show ein Video, Bild für Bild und so langsam, wie es nötig ist, damit nichts verloren geht. Alle Einzelheiten stehen unter [Aufnahme](#recording). Dazu passen: [Video- und Bild-Clips](#video).

## Welcher Weg {#recrender-which}

| Du willst | Nimm |
| --- | --- |
| Den ganzen Abend, so wie er war | Aufnahme |
| Einen sauberen Loop oder ein kurzes Video für einen Post | Offline-Render |
| Nur den Ton des Abends | Aufnahme, Nur den Ton aufnehmen |
| Einen Clip, der ohne NyrexVJ läuft | Diesen Clip als Videodatei rendern, siehe [Einen Clip rendern](#recording/offline-clip) |

## Beim Spielen aufnehmen {#recrender-record}

**Vorher.** Du brauchst die FFmpeg-Bibliotheken, siehe [FFmpeg für Video einrichten](#install/install-ffmpeg). Eine Stunde H.264 in 1920 x 1080 mit Qualität 70 braucht bei 30 Bildern pro Sekunde ungefähr 4,5 GB und bei 60 Bildern 9 GB. Nimm auf eine schnelle Platte auf und nicht auf die, von der deine Videos laufen.

1. Öffne Ausgabe, Aufnahme-Einstellungen....
2. Stell Format auf H.264 MP4 (GPU), wenn es in der Liste steht, sonst auf H.264 MP4.
3. Lass Größe auf Wie die Ausgabe und stell Bildrate für einen langen Abend auf 30.
4. Hak Ton aufnehmen an. Es ist der Ton der Audioquelle, das Demo-Signal wird nicht aufgenommen.
5. Lass Datei nach einem Absturz lesbar halten an.
6. Mach einen Test: Drück `Strg+Umschalt+R`, warte zehn Sekunden, drück es noch einmal. Öffne die Datei über Ordner öffnen und prüf Bild und Ton.
7. Starte richtig, mit denselben Tasten. Die Statusleiste zeigt REC und die Zeit.
8. Drück am Ende die Tasten noch einmal und warte, bis die Statusleiste nicht mehr Aufnahme wird gespeichert... sagt.

> Warnung: Schalt den Rechner nicht aus, solange die Aufnahme gespeichert wird.

## Ein Video rendern {#recrender-render}

**Vorher.** Bau die Show so, dass sie von allein läuft: Clips in Zellen, die Zeitleiste oder eine Automation. Der Render hört nicht auf einen Live-Eingang. Bring die Musik als WAV-Datei mit.

1. Öffne Ausgabe, Offline-Render... und hak Offline-Rendern erlauben an.
2. Tipp auf dem Reiter Neuer Job einen Namen ein und wähl Format, Größe und Bildrate. Zum späteren Schneiden nimm ProRes, fürs Netz H.264.
3. Stell den Start und die Länge in Sekunden ein.
4. Wähl beim Ton WAV-Datei und tipp den Pfad deiner Musik ein. Die Visuals reagieren auf diese Datei, und sie wird der Ton des Videos.
5. Hak Zeitleiste abspielen an, wenn du sie benutzt.
6. Drück Zur Warteschlange hinzufügen und dann Die Warteschlange Job für Job abarbeiten, oder starte den einzelnen Job in der Warteschlange.
7. Probier zuerst fünf Sekunden. Stimmen sie, render die ganze Länge.

> Hinweis: Die Ausgabefenster zeigen den Render, während er läuft, und die Show ist gesperrt. Mach das nicht während eines Auftritts.

## Das solltest du sehen {#recrender-check}

- Bei der Aufnahme bleiben die verworfenen Bilder auf der Seite Aufnahme bei null.
- Die Datei läuft in einem normalen Player, ist so lang wie das Set und hat Ton.
- Der Bericht eines Render-Jobs nennt bei den Befunden nichts.

## Wenn es nicht klappt {#recrender-trouble}

| Was du siehst | Was du tust |
| --- | --- |
| Für die Aufnahme wird FFmpeg gebraucht, es wurde aber nicht gefunden | Richte es unter Einstellungen, Leistung ein und drück dann Erneut prüfen |
| Die Zahl der verworfenen Bilder wächst | Nimm das Format der Grafikkarte, 30 Bilder pro Sekunde oder eine kleinere Größe. ProRes und FFV1 sind am schwersten |
| Die Datei hat keinen Ton | Wähl einen echten Eingang oder Systemaudio. Aus und Demo-Signal geben keinen Ton |
| Die Aufnahme hat von allein aufgehört | Die Platte war fast voll, bei 256 MB frei hört sie sauber auf |
| Die Show ruckelt, seit du aufnimmst | Siehe [Wenn es ruckelt](#stutter). Nimm 30 Bilder oder einen zweiten PC |
| Der Render zeigt ein schwarzes Bild | Kameras, NDI, Spout und Streams werden als nichts gerendert |

# Aufnahme {#recording}

NyrexVJ kann die Show aufnehmen, während du spielst, einen Moment als Standbild festhalten und ein Video Bild für Bild ausrechnen, wenn die Qualität wichtiger ist als die Zeit. Die kurze Anleitung mit allen Schritten ist [Set aufnehmen oder Video rendern](#record-render). Dieses Kapitel erklärt die Optionen. Dazu passen: [Ausgaben, Mapping und OBS](#outputs).

| Du willst | Nimm |
| --- | --- |
| Den Abend festhalten | [Eine Aufnahme](#recording/record-start) |
| Ein sauberes Video mit jedes Mal demselben Bild, oder Transparenz | [Einen Offline-Render](#recording/record-offline) |
| Einen erzeugten Clip als Videodatei | [Einen Clip rendern](#recording/offline-clip) |
| Ein Standbild als Clip | [Einen Schnappschuss](#recording/snapshot) |

## Starten und stoppen {#record-start}

1. Prüf einmal Format und Größe unter Einstellungen, Aufnahme. Steht dort, dass FFmpeg fehlt, siehe [FFmpeg](#video/ffmpeg).
2. Drück `Strg+Umschalt+R` oder nimm Ausgabe, Aufnahme starten. Die Statusleiste zeigt REC, die aufgenommene Zeit und in Orange die verworfenen Bilder.
3. Dieselben Tasten stoppen wieder. Beim Stoppen wird die Datei gespeichert.

Die Dateien liegen im Ordner Recordings des Datenordners und heißen nach Datum und Uhrzeit, zum Beispiel `NyrexVJ_2026-11-25_20-15-00.mp4`. Ordner öffnen öffnet ihn. Schließt du das Programm während einer Aufnahme, speichert es die Datei zuerst. Abbrechen und löschen stoppt sofort und löscht die Datei.

### Auf dem Beat starten, von selbst stoppen {#record-timing}

| Einstellung | Auswahl |
| --- | --- |
| Start | Sofort, Beim nächsten Beat, Beim nächsten Takt oder wenn ein Clip startet |
| Länge | Bis du sie stoppst, eine Zahl von Sekunden, eine Zahl von Beats oder bis die Clips einmal durchgelaufen sind |
| Aufnahme in eine leere Zelle der gewählten Ebene legen | Bringt die gespeicherte Datei in die Bibliothek und ins Raster, du kannst deine eigene Show also gleich loopen |

## Was aufgenommen wird {#record-what}

Normalerweise nimmt die Aufnahme das Hauptbild, dasselbe, das in die Vorschau, an Spout und an NDI geht. Bild von bietet mehr:

- eine Ausgabe mit ihren Slices, ihrer Verzerrung und ihren Masken. Die Ausgabe muss offen sein.
- Crossfader-Bus A oder Crossfader-Bus B.
- Wie im Video-Routing eingestellt, zum Beispiel eine einzelne Ebene, siehe [Nur eine Ebene an OBS schicken](#outputs/video-routing-send).

Eine Live-Aufnahme ist immer deckend. Für ein durchsichtiges Video nimm einen [Offline-Render](#recording/offline-alpha).

## Formate {#record-formats}

NyrexVJ probiert jedes Format mit einem kleinen Testbild und listet nur die auf, die auf deinem Computer funktionieren. Das Kodieren macht FFmpeg.

| Format | Datei | Gut für |
| --- | --- | --- |
| H.264 | MP4 | Teilen und kleine Dateien, der Prozessor arbeitet |
| H.264 auf der Grafikkarte | MP4 | Dasselbe, die Grafikkarte arbeitet |
| HEVC auf der Grafikkarte | MP4 | Kleinere Dateien als H.264 |
| ProRes 422 HQ und 4444 | MOV | Videoschnittprogramme |
| HAP, HAP Alpha und HAP Q | MOV | VJ-Programme, sehr leicht abzuspielen |
| Motion JPEG | MOV | Einfach und robust |
| FFV1 | MKV | Verlustfreie Archive |
| VP9 | MKV | Das Web, langsam zu kodieren |

MP4- und VP9-Dateien bekommen AAC-Ton, die anderen unkomprimierten Ton. HAP braucht eine Bildgröße, die ein Vielfaches von 4 ist, jedes andere Format ein Vielfaches von 2, und die Größe wird abgerundet.

> Tipp: Nimm eine lange Show mit H.264 auf der Grafikkarte und mäßiger Qualität auf. ProRes und FFV1 füllen eine Platte schnell.

## Größe, Bildrate und Qualität {#record-size}

| Einstellung | Auswahl |
| --- | --- |
| Größe | Wie die Ausgabe, 1280 x 720, 1920 x 1080, 2560 x 1440, 3840 x 2160 oder Benutzerdefiniert, insgesamt bis zu 3840 x 2160 Pixel |
| Bildrate | 24, 25, 30, 48, 50, 60, 90 oder 120. Die Show selbst behält ihr eigenes Tempo |
| Qualität | Die Bitrate von H.264, HEVC und VP9. Die anderen Formate haben eine feste Qualität |

Eine H.264-Aufnahme mit 1920 x 1080 braucht bei der Qualität, die anfangs eingestellt ist, etwa 4,5 GB pro Stunde bei 30 Bildern pro Sekunde und etwa 9 GB bei 60. Dazu kommt Arbeitsspeicher, etwa 110 MB bei 1920 x 1080 und etwa 380 MB bei 3840 x 2160. Einstellungen, Aufnahme zeigt beides.

Ändert sich die Größe der Ausgabe während einer Aufnahme, behält die Datei ihre Größe, und das Bild wird skaliert.

## Ton {#record-sound}

Hak Ton aufnehmen an. Der Ton kommt aus der Audioquelle unter Einstellungen, Audio oder aus dem Eingang, den du als Quelle der Aufnahme wählst, siehe [Mehrere Eingänge und ein Mix](#audio/multi-input). Dort kannst du auch Sound der Clips wählen.

- Das Demo-Signal wird nicht aufgenommen. Ohne echte Quelle hat die Datei keine Tonspur, und die Seite sagt es.
- Ton und Bild bleiben im Takt. Hängt ein Audiogerät, wird Stille eingefügt, läuft es voraus, wird etwas Ton verworfen. Ton korrigiert zeigt, wie viel.

## Die Show geht vor {#record-safe}

Die Aufnahme lässt die Show nie warten. Ist der Encoder langsamer als die Show, werden Bilder verworfen und gezählt, statt das Bild anzuhalten. Die Datei hält Echtzeit, Video und Ton bleiben also im Takt, auch wenn die Show stockt.

| Zahl unter Einstellungen, Aufnahme | Was sie dir sagt |
| --- | --- |
| Aufgenommene Bilder, Dateigröße | Was bis jetzt in der Datei ist |
| Auslastung des Encoders, Warteschlange | Wie beschäftigt der Encoder ist |
| Zeit im Render-Durchlauf | Was die Kopie die Show kostet, in Millisekunden |
| Verworfene Bilder | Der Encoder ist zu langsam. Nimm die Grafikkarte, eine kleinere Größe oder weniger Qualität |
| Wiederholte Bilder | Die Show ist zu langsam, nicht der Encoder. Siehe [Wenn es ruckelt](#stutter) |
| Ton aufgenommen, Ton korrigiert | Sekunden Ton und wie viel eingefügt oder verworfen wurde |

## Wenn etwas schiefgeht {#record-failures}

Ein Problem mit der Aufnahme hält die Show nie an.

| Situation | Was passiert |
| --- | --- |
| Weniger als 256 MiB frei auf der Platte | Die Aufnahme endet sauber. Die Datei ist fertig und lässt sich abspielen |
| Ein Plattenfehler oder ein entferntes Laufwerk | Die Aufnahme hält mit einer Meldung an, und der Teil bis dahin bleibt |
| Der Encoder schlägt fehl | Dasselbe, und der Text von FFmpeg steht im Protokoll |
| FFmpeg fehlt oder kein Dateiname ist frei | Nichts startet, und die Meldung sagt, warum |
| Das Programm oder der Computer bleibt stehen | Mit Datei nach einem Absturz lesbar halten (anfangs an, für MP4 und MOV) lässt sich alles bis kurz vorher noch abspielen |

## Schnappschuss als Clip {#snapshot}

Ausgabe, Schnappschuss als Clip nimmt das Bild, das gerade hinausgeht, und macht daraus einen Bild-Clip. Er landet in der Bibliothek und in der ersten freien Zelle der gewählten Ebene, und eine Meldung nennt den Platz. Das Bild ist eine PNG-Datei im Ordner `snapshots` des Datenordners oder im Snapshot-Ordner, den du unter Einstellungen, Aufnahme wählst.

Nimm ihn, um einen guten Moment eines Rückkopplungs-Effekts festzuhalten und später als Standbild zurückzuholen.

## Offline-Render {#record-offline}

Eine Aufnahme hält die Show fest, während sie läuft. Ein Offline-Render rechnet ein Video in seinem eigenen Tempo aus, Bild für Bild. Kein Bild geht verloren, und dieselbe Show ergibt zweimal dasselbe Video. Solange er läuft, ist die Show gesperrt, mach das also nicht während eines Auftritts.

### Schritt für Schritt {#offline-steps}

1. Öffne Ausgabe, Offline-Render... und hak Offline-Rendern erlauben an.
2. Wähl auf dem Reiter Neuer Job den Namen, das Format, die Größe, die Bildrate, die Qualität sowie Start und Länge in Sekunden.
3. Wähl den Ton. WAV-Datei bewegt die Reaktionen und wird der Ton des Videos. Demo-Signal geht nur mit dem Beat. Stille gibt den Reaktionen nichts.
4. Wähl die Optionen aus der Tabelle unten.
5. Drück Zur Warteschlange hinzufügen. Der Job behält eine Kopie der Show, wie sie jetzt ist, du kannst also weiterarbeiten.
6. Drück Die Warteschlange Job für Job abarbeiten, oder starte einen einzelnen Job in der Warteschlange.

Ein kleines Fenster zeigt Fortschritt, Restzeit und Speicher, mit Pause, Fortsetzen und Rendern abbrechen.

| Option | Was sie macht |
| --- | --- |
| Zeitleiste abspielen | Spielt deine Keyframes und Cues ab der Startzeit |
| Shadern einen Timecode geben | Lässt einen Timecode ab der Startzeit laufen, für Shows, deren Zeitleiste, Shader oder Regler dem Timecode folgen |
| Einlauf-Bilder | Bilder vor dem Start, 0 bis 600, damit Rückkopplung und Partikel gefüllt sind. Sie werden nicht gespeichert |
| Transparenter Hintergrund | Behält die Transparenz, braucht ProRes 4444, HAP Alpha, FFV1 oder VP9 |
| Auch rendern, wenn Dateien fehlen | Fehlende Dateien bleiben leer. Ohne den Haken startet der Job nicht |

> Tipp: Probier zuerst einen kurzen Job von ein paar Sekunden. Das Fenster zeigt die geschätzte Dateigröße und warnt, wenn die Platte vielleicht zu klein ist.

## Einen Clip rendern {#offline-clip}

Klick mit rechts auf eine Zelle mit einem Clip und wähl Diesen Clip als Videodatei rendern.... NyrexVJ stellt einen Auftrag in die Offline-Warteschlange, der nur diesen Clip mit den Effekten seiner Ebene auf einer sonst leeren Komposition rendert. Das Fenster Offline-Render öffnet sich auf dem Reiter Warteschlange, und der Auftrag läuft wie jeder andere.

- Die Länge ist die Länge des Clips geteilt durch sein Tempo. Ein Clip ohne feste Länge, etwa ein Shader oder ein Text, rendert 10 Sekunden.
- Format, Größe, Bildrate und Ordner kommen aus dem Fenster Offline-Render, so wie sie dort eingestellt sind.
- Nimm es, um einen erzeugten Clip in ein Video zu verwandeln, das auf einem Rechner ohne NyrexVJ läuft, oder um schwere Effekte in eine Datei zu backen.

## Was ein Rendern wiederholbar macht {#offline-same}

Auf demselben Computer, derselben Grafikkarte und demselben Treiber ergibt dieselbe Show dieselben Bilder. Dafür bestimmt der Render die Uhr, wartet, bis jeder Text, jedes Bild, jede 3D-Szene und jedes Videobild bereit ist, und stellt den Beat auf das Tempo der Show.

| Was | Was passiert |
| --- | --- |
| Clips von NDI, Kamera, Stream oder Spout | Übersprungen. Sie werden als nichts gerendert und im Bericht gezählt |
| Plugin-Quellen, Personenerkennung, optischer Fluss | Nicht Teil des Versprechens, Personenerkennung und optischer Fluss sind während des Jobs aus |
| MIDI, OSC, die Web-Oberfläche, Netzwerk-Sync und die DJ-Show | Warten, bis der Job fertig ist |
| Ein Video mit variabler Bildrate | Ein Bild kann auf einem Nachbarn landen. Der Bericht zählt das |
| Eine andere Grafikkarte oder ein anderer Treiber | Farben und Partikel können etwas abweichen |
| Ein Encoder auf der Grafikkarte | Die Bilder sind gleich, die Bytes der Datei können abweichen |

Eine WAV-Datei, die kürzer ist als der Job, endet in Stille.

## Transparenz im Render {#offline-alpha}

Mit Transparenter Hintergrund behält das Video die Transparenz deiner Ebenen. Ebenen im normalen Mischmodus behalten ihre Transparenz und ihre Deckkraft. Diese Dinge schreiben trotzdem deckende Pixel, und der Bericht sagt es:

- Die Mischmodi ab Subtrahieren.
- Deck-Übergänge.
- Die Farbkorrektur des Masters.
- Effekte, die die leere Fläche füllen, siehe [Transparente Flächen](#effects/effect-alpha).

## Die Warteschlange im Detail {#offline-queue}

- Die Zustände sind Wartet, Wird gerendert, Pausiert, Fertig, Fehlgeschlagen, Abgebrochen und Unterbrochen.
- Ein Job lässt sich verschieben, entfernen und erneut versuchen. Fertige Jobs entfernen löscht die fertigen.
- Die Warteschlange wird gespeichert. Nach einem Absturz oder Stromausfall kommt ein laufender Job als Unterbrochen zurück, und Erneut versuchen startet ihn beim ersten Bild.
- Jeder Job hat einen Bericht mit Zustand, Renderzeit, Datei, Zählern und Fehlertext.
- Solange eine Live-Aufnahme läuft, startet kein Job. Schlägt ein Job fehl, wird die Teildatei entfernt, und der nächste läuft.

## Offline-Grenzen und Einstellungen {#offline-limits}

| Grenze | Wert |
| --- | --- |
| Speicher | Der Job bricht ab, wenn das Programm mehr belegt als die Speichergrenze in MB: anfangs 3.072, 512 bis 65.536 |
| Platte | Der Job bricht ab, wenn weniger als 256 MiB frei sind |
| Länge | Der Start bis zu 24 Stunden, die Länge 0,05 Sekunden bis 6 Stunden, höchstens 1.500.000 Bilder |
| Größe | Höchstens 3840 x 2160 Pixel insgesamt |
| Warteschlange | Höchstens 64 Jobs, einer läuft zur Zeit |

Die Dateien kommen in den Ordner `offline` im Datenordner, außer du wählst einen anderen. Eine vorhandene Datei wird nie überschrieben. Die Einstellungen stehen in `settings.json` unter diesen Schlüsseln:

| Schlüssel | Standard | Bedeutung |
| --- | --- | --- |
| `offlineEnabled` | `false` | Erlaubt Jobs |
| `offlineTickMs` | 24 | Arbeit pro Schritt in Millisekunden (4 bis 200), bevor das Fenster dran ist |
| `offlineMemoryMb` | 3072 | Die Speichergrenze in Megabyte |
| `offlineFolder` | leer | Der Ordner für die Dateien |

## Was nicht ausprobiert wurde {#record-tried}

Die Formate wurden auf einem Computer ohne Grafikkarte getestet, und die Dateien wurden mit FFmpeg abgespielt. Die Encoder der Grafikkarte, eine sehr lange Aufnahme und ein Laufwerk, das während der Aufnahme abgezogen wird, haben die Maintainer nicht ausprobiert. Nimm vor dem Event ein paar Minuten mit deiner echten Show auf und spiel die Datei in dem Programm ab, in dem du sie brauchst.

<!-- part: Licht und Steuerung {#light} -->

# VRSL-Licht durch das Bild {#vrsl-light}

Welten mit VR Stage Lighting (VRSL) lesen ihr Licht aus dem Videostream. Ein schmaler Streifen aus grauen Blöcken am Rand des Bildes trägt die DMX-Kanäle, ein Block für jeden Kanal. NyrexVJ kann diesen Streifen selbst zeichnen, deine Lampen bewegen sich dann mit demselben Bass, denselben Makros und LFOs wie deine Visuals. Hier steht der Weg vom ersten Kanal bis zum Licht in der Welt. Dazu passen: [Bühne: DMX, VRSL und VRChat](#stage), [Licht mit HNode](#hnode), [In eine VRChat-Welt streamen](#stream-to-vrchat).

## Streifen oder HNode {#vrsl-which}

| Du hast | Nimm |
| --- | --- |
| Visuals und Licht in einer Hand, ein paar Lampen, die der Musik folgen | Den Streifen von NyrexVJ, diese Seite |
| Jemanden am Licht mit einem Pult oder einem anderen DMX-Programm | [Licht mit HNode](#hnode). Es zeichnet den Streifen aus Art-Net, und OBS legt ihn über dein Bild |

## Das brauchst du {#vrsl-need}

- Den Patch der Welt: welche Lampe in welchem Universum auf welchem Kanal liegt. Frag, wer die Welt gebaut hat.
- Den Rand, an dem die Welt den Streifen liest, Oberer Rand oder Unterer Rand.
- Ein Bild in 1920 x 1080 von NyrexVJ bis zum Server. Die Blöcke sind 16 Pixel breit, jede Skalierung verwischt sie.
- Eine Bitrate, die nicht zu klein ist, ab 3500 kbit/s.

## Schritt für Schritt {#vrsl-steps}

1. Öffne Einstellungen, Ausgabe und stell Auflösung auf 1920 x 1080.
2. Öffne Einstellungen, Bühne und geh zu DMX-Streifen im Video (VRSL). Hak Streifen ins Video zeichnen an.
3. Stell Position auf den Rand, den die Welt benutzt.
4. Stell Kanalanordnung auf 40 Spalten pro Universum (520 Zellen). Diese Reihenfolge benutzen VRSL und HNode. Für Universum 1 ergeben beide Möglichkeiten denselben Streifen, ab Universum 2 passt nur diese.
5. Teste, bevor du etwas baust: Wähl unter Testmuster Alle 255. Alle Lampen der Welt müssen voll angehen. Lauflicht schaltet danach einen Kanal nach dem anderen ein.
6. Stell Testmuster zurück auf Aus.
7. Drück Kanal hinzufügen. Gib der Zeile einen Namen und trag Universum und Kanal aus dem Patch ein.
8. Wähl die Quelle: Fest für einen Wert, der bleibt, zum Beispiel den Dimmer einer Lampe, Kick oder Bass für einen Puls, LFO 1 für eine langsame Bewegung, Makro 1 für einen Regler in deiner Hand.
9. Die zwei Zahlen neben der Quelle setzen den kleinsten und den größten Wert. 0,2 und 0,8 halten eine Lampe zwischen 20 und 80 Prozent.
10. Mach das für jeden Kanal. Ein Kanal ohne Zeile sendet 0.
11. Schau dir das fertige Bild im Fenster Ausgabe an. Der Streifen liegt am gewählten Rand, und seine Blöcke ändern sich mit der Musik.
12. Schick das Bild raus wie unter [In eine VRChat-Welt streamen](#stream-to-vrchat). In OBS darf nichts über dem Streifen liegen, und nichts darf ihn skalieren.

> Tipp: Leg die Helligkeit aller Lampen auf ein Makro und dieses Makro auf einen Fader deines Controllers. Dann hast du das Licht jederzeit in der Hand.

## Das Bild für die Gäste sauber halten {#vrsl-crop}

Der Streifen ist ein Teil des Videos, ein Gast würde ihn also auf dem Bildschirm der Welt sehen. Meistens schneidet die Welt selbst den Rand ab. Für einen zweiten Stream, zum Beispiel zu Twitch, schneidest du die Quelle in OBS zu: Halt `Alt` und zieh den Rand der Quelle über den Streifen. Er ist bei 1920 x 1080 genau 208 Pixel hoch.

## Das solltest du sehen {#vrsl-check}

- Mit Alle 255 ist der Streifen weiß und alle Lampen sind an. Mit Aus und ohne Zeilen ist er schwarz und alle Lampen sind aus.
- Das Werkzeug unter Ausgabe, VRChat-Bühnenwerkzeug..., Reiter Übersicht, nennt kein Problem mit deinen Kanälen. Sein Reiter Streifen zeigt für jede Zeile den Block, in dem sie landet.
- In der Welt folgt eine Lampe einem Makro mit der Verzögerung des Streams und nicht sofort.

## Wenn es nicht klappt {#vrsl-trouble}

| Was du siehst | Wahrscheinliche Ursache | Was du tust |
| --- | --- | --- |
| Keine Lampe reagiert auf Alle 255 | Der Streifen liegt am falschen Rand, oder die Welt liest diesen Stream nicht | Ändere Position. Schau dir den Stream selbst an: Ist der Streifen darin zu sehen? |
| Lampen reagieren auf Lauflicht, aber die falschen | Der Patch ist anders, oder die Anordnung stimmt nicht | Vergleich Universum und Kanal. Stell Kanalanordnung auf 40 Spalten pro Universum (520 Zellen) |
| Universum 1 stimmt, Universum 2 ist verschoben | Die Anordnung steht auf Universen direkt hintereinander (512 Zellen) | Stell sie auf 40 Spalten pro Universum (520 Zellen) |
| Kanäle am Ende von Universum 3 sind tot | Der Streifen hat Platz für 1560 Blöcke. Mit 40 Spalten pro Universum passen die Kanäle 497 bis 512 von Universum 3 nicht mehr hinein | Leg diese Lampen auf kleinere Kanäle |
| Das Licht flackert ohne Musik | Der Stream ist zu stark komprimiert, oder der Streifen wurde skaliert | Mehr Bitrate, Basis- und Ausgabeauflösung auf 1920 x 1080 |
| Das Licht springt, wenn sich das Bild schnell ändert | Eine Slice oder eine andere Quelle liegt über dem Streifen, oder der Player der Welt glättet das Bild | Halt den Rand frei. Schau in die Einstellungen des Players |
| Der Streifen fehlt in OBS | Spout sendet eine Ebene statt des Masters | Öffne Ausgabe, Video-Routing... und stell Spout auf Master |
| Lampen bleiben nach der Show an | Im Player steht noch das letzte Bild | Zieh alle Lampen auf 0, bevor du den Stream beendest, und warte ein paar Sekunden |

# Licht mit HNode {#hnode}

HNode ist ein freies Programm, das DMX als Art-Net empfängt und als VRSL-Bild zeichnet. Nimm es, wenn jemand anderes das Licht fährt oder wenn das Licht von einem Pult, aus QLC+ oder aus einem anderen DMX-Programm kommt. Hier stehen zwei Wege, damit zusammenzuarbeiten. Dazu passen: [VRSL-Licht durch das Bild](#vrsl-light), [Art-Net im Detail](#stage/artnet-details), [DMX-Eingang](#control/dmx-in).

## Welcher Weg {#hnode-which}

| Lage | Weg |
| --- | --- |
| Jemand spielt das Licht, du spielst das Bild | HNode und OBS: zwei Quellen übereinander |
| Du willst einzelne Lampen aus NyrexVJ mit der Musik bewegen, der Rest kommt vom Pult | NyrexVJ sendet zusätzlich Art-Net an HNode |

## Das brauchst du {#hnode-need}

- HNode auf dem PC, auf dem OBS läuft, denn es gibt sein Bild per Spout weiter.
- Die Adresse dieses PCs im Netzwerk und die Universen, die die Welt benutzt.
- Einen Art-Net-Port für jedes Programm: Nur ein Programm auf einem PC kann auf Port 6454 empfangen.

## HNode und NyrexVJ in OBS {#hnode-obs}

1. Starte HNode. Lass den Serializer auf VRSL, den Art-Net-Port auf 6454 und die Auflösung auf 1920 x 1080.
2. Das Lichtprogramm sendet Art-Net an den PC mit HNode. Schau auf die Vorschau von HNode: Bewegt sich ein Fader, leuchten Blöcke auf.
3. Nimm in NyrexVJ unter Einstellungen, Bühne den Haken bei Streifen ins Video zeichnen weg. Zwei Streifen würden sich überdecken.
4. Füg NyrexVJ in OBS als Spout2 Capture hinzu, wie unter [In eine VRChat-Welt streamen](#stream-to-vrchat).
5. Füg eine zweite Spout2 Capture hinzu und wähl den Sender HNode Output. In der Quellenliste muss sie über NyrexVJ stehen.
6. Schneid die zweite Quelle zu, bis nur der Streifen übrig ist: Halt `Alt` und zieh die Ränder hinein. Der Streifen ist 1920 x 208 Pixel groß.
7. Prüf, ob der Streifen an dem Rand liegt, den die Welt liest. HNode lässt sich auf oben oder unten stellen.

## NyrexVJ sendet Art-Net an HNode {#hnode-artnet}

1. Öffne Einstellungen, Bühne, Art-Net-Ausgabe und hak Art-Net senden an.
2. Tipp die Adresse des PCs mit HNode ein. Auf demselben PC ist das 127.0.0.1. Lass den Port auf 6454 und Net auf 0.
3. Erstes Universum ist die Nummer, die Universum 1 von NyrexVJ bekommt. HNode zählt ab 0, 0 ist also das erste.
4. Leg Kanäle an wie unter [VRSL-Licht durch das Bild](#vrsl-light/vrsl-steps).
5. Sprecht ab, wem welches Universum gehört. Senden zwei Programme dasselbe Universum, springen die Lampen zwischen beiden.

## Das solltest du sehen {#hnode-check}

- Unter Art-Net-Ausgabe steht grün Sendet an und die Adresse, und die Zahl der Pakete wächst.
- Die Vorschau von HNode zeigt denselben Block, den der Reiter Streifen im VRChat-Bühnenwerkzeug für deine Zeile nennt.
- In OBS liegt der Streifen über dem Bild, und in der Welt folgen die Lampen.

## Wenn es nicht klappt {#hnode-trouble}

| Was du siehst | Wahrscheinliche Ursache | Was du tust |
| --- | --- | --- |
| Bei HNode kommt nichts an | Falsche Adresse, oder die Windows-Firewall blockiert | Prüf die Adresse und erlaub HNode in der Firewall für das Netzwerk, in dem du bist |
| HNode meldet, dass der Port belegt ist | Ein anderes Programm auf diesem PC empfängt Art-Net, zum Beispiel der DMX-Eingang von NyrexVJ | Nimm unter Einstellungen, Steuerung den Haken bei DMX über Art-Net empfangen weg oder ändere dort den Port |
| Der richtige Block, die falsche Lampe | Das Universum ist um eins verschoben | Ändere Erstes Universum um eins |
| Die Blöcke beider Programme flackern | Zwei Programme senden dasselbe Universum | Gib jedem Programm eigene Universen |
| Der Streifen ist da, die Lampen bewegen sich nicht | OBS skaliert die Quelle | Stell Basis- und Ausgabeauflösung auf 1920 x 1080, keine Transformation auf dem Streifen |

> Hinweis: Die Art-Net-Ausgabe hält sich an den Standard und wird von Tests geprüft. Mit HNode wurde sie im Code verglichen, ein Durchlauf mit deinem eigenen Aufbau vor dem Event bleibt Pflicht.

# Bühne: DMX, VRSL und VRChat {#stage}

NyrexVJ kann nicht nur Bilder bewegen, sondern auch Licht. Derselbe Bass, dieselben Makros und LFOs, die deine Visuals bewegen, gehen als DMX an Lampen, als Streifen im Video in eine VRChat-Welt, als Farben an LED-Panels, als Werte an einen Avatar und sogar an einen Laser. Jeder Teil arbeitet für sich und ist anfangs aus. Dazu passen: [VRSL-Licht durch das Bild](#vrsl-light), [Licht mit HNode](#hnode), [Steuerung: MIDI, OSC und die Webseite](#control).

| Du willst | Dann geh zu |
| --- | --- |
| Licht in einer VRChat-Welt mit VRSL | [VRSL-Licht durch das Bild](#vrsl-light) |
| Licht aus einem DMX-Programm in die Welt bringen | [Licht mit HNode](#hnode) |
| Lampen über Art-Net oder sACN | [Ein erster Test](#stage/stage-first) |
| LED-Panels und LED-Streifen, die das Bild zeigen | [LED-Pixel-Mapping](#stage/pixelmap) |
| Einen Plan des Raums mit Projektoren | [Bühnen-Simulator](#stage/stagesim) |
| Einen Laser | [Laser-Ausgabe](#stage/laser) |

## Was das macht {#stage-what}

Alles beginnt unter Einstellungen, Bühne. Dort legst du eine Liste von Kanälen an, und drei Sender können sie benutzen:

- **Art-Net und sACN** schicken die Kanäle über das Netzwerk, zum Beispiel an HNode, QLC+ oder ein Lichtpult.
- **Der DMX-Streifen** zeichnet dieselben Kanäle als Reihe grauer Blöcke ins Bild. So liest VRSL Licht aus einem Videostream.
- **VRChat-Parameter** schicken Werte über OSC an deinen Avatar.

![Die Seite Bühne in den Einstellungen](settings-stage.webp)

## Ein erster Test {#stage-first}

Am Anfang ist hier nichts eingeschaltet. So siehst du auf kürzestem Weg einen Kanal ankommen:

1. Öffne Einstellungen, Bühne und setz das Häkchen bei Art-Net senden. Die Adresse steht am Anfang auf 127.0.0.1, was auf diesem Rechner bleibt. Tipp stattdessen die Adresse deines Nodes ein oder die des PCs, auf dem QLC+ läuft. Lass den Port auf 6454, Net auf 0, Erstes Universum auf 0 und Pakete pro Sekunde auf 30.
2. Drück Kanal hinzufügen. Die neue Zeile heißt Kanal 1, liegt auf Universum U1 und Kanal 1 und hat die Quelle Fest. Wähl Pegel, Kick oder ein Makro als Quelle.
3. Schau unter die Art-Net-Einstellungen. Eine grüne Zeile sagt Sendet an und die Adresse, mit einem Paketzähler, der wächst. Eine rote Zeile ist ein Fehler, zum Beispiel eine Adresse, die nicht gültig ist.
4. Stell den Empfänger auf das passende Art-Net-Universum ein, mit den Anfangswerten ist das 0 (siehe Art-Net im Detail), und schau dir Kanal 1 an.
5. Wähl das Testmuster Lauflicht, um einen Kanal durch Universum 1 laufen zu sehen, und Aus, um zurückzugehen.

## Kanäle {#channels}

Jede Zeile der Liste ist ein DMX-Kanal. Du kannst bis zu 128 Zeilen in vier Universen anlegen.

| Teil einer Zeile | Was er macht |
| --- | --- |
| Name | Bis zu 48 Zeichen, zum Beispiel Wash links Dimmer |
| Universum, Kanal | 1 bis 4 und 1 bis 512, aus dem Patch der Lampe |
| Quelle | Fest mit einem Wert, den du einstellst, oder etwas, das sich bewegt: ein Band der Musik, ein LFO, ein Makro, Beat, Takt und die anderen [Quellen](#modulation/all-sources) |
| Zwei Zahlen | Was die Zeile bei Quelle 0 und bei Quelle 1 sendet. 0,2 und 0,8 halten eine Lampe zwischen 20 und 80 Prozent |
| Invertieren | Dreht die Quelle um |
| 16 Bit | Nimmt den gewählten Kanal und den nächsten für feinere Schritte, gut für Pan und Tilt |

Ein Kanal ohne Zeile sendet 0. Der kleine graue Text rechts zeigt, in welchem Block des Streifens der Kanal landet. Ein Makro bewegt eine Lampe genauso wie einen Effekt, ein Regler kann also beides bewegen.

## Art-Net {#artnet}

| Einstellung | Was sie macht |
| --- | --- |
| Art-Net senden | Schaltet es ein |
| Adresse | Die IP-Adresse des Nodes oder des PCs mit dem DMX-Programm. Alle Nodes finden listet jeden Art-Net-Node im Netzwerk |
| Port | 6454, der normale Art-Net-Port |
| Net, Erstes Universum | Wohin Universum 1 von NyrexVJ geht. Die nächsten folgen |
| Pakete pro Sekunde | 1 bis 44, anfangs 30 |
| Netzwerkkarte | Sendet über die Karte, die du wählst, wenn das Licht ein eigenes Netzwerk hat |

Die Zeile darunter sagt Sendet an und zählt die Pakete, oder sie sagt in Rot, was nicht stimmt.

## Art-Net im Detail {#artnet-details}

- **Nummern der Universen.** Das Art-Net-Universum ist Net mal 256 plus Erstes Universum plus das Universum der Zeile minus 1. Mit den Startwerten geht Universum 1 von NyrexVJ als Art-Net-Universum 0 hinaus, Universum 2 als 1 und so weiter. Viele Programme zählen ab 1, schau also zuerst dort nach, wenn nichts ankommt.
- **Was gesendet wird.** Ein Paket mit 512 Kanälen für jedes Universum, das eine Zeile hat. Solange ein Testmuster läuft, gehen alle vier Universen hinaus.
- **Adresse.** Die Adresse eines einzelnen Geräts ist die sichere Wahl. Eine Broadcast-Adresse wie 2.255.255.255 geht auch. Nimm nur Adressen in einem Netzwerk, dem du vertraust.
- **Grenzen.** Vier Universen mit 512 Kanälen. Für mehr nimm [LED-Pixel-Mapping](#stage/pixelmap), das bis zu 64 benutzen kann.

Das Senden geht nur in eine Richtung. Willst du NyrexVJ von einem Lichtpult oder QLC+ aus bewegen, siehe [DMX-Eingang](#control/dmx-in).

## sACN und ArtSync {#sacn}

NyrexVJ kann dieselben Kanäle als sACN (E1.31) senden, neben Art-Net oder statt Art-Net. Die Einstellungen stehen unter Einstellungen, Bühne, unter sACN-Ausgabe (E1.31).

| Einstellung | Was sie macht |
| --- | --- |
| sACN senden | Schaltet es ein. Es nutzt die Paketrate von Art-Net und den UDP-Port 5568 |
| Multicast | Anfangs an. Jeder Empfänger im Netzwerk, der auf ein Universum hört, bekommt es. Aus schickt alles an eine Adresse |
| Erstes Universum | Das sACN-Universum für Universum 1 von NyrexVJ. Mit 10 gehen die vier als 10 bis 13 hinaus |
| Priorität | 0 bis 200, 100 ist normal. Der Empfänger nimmt die Quelle mit der höheren Zahl |

sACN kann eine eigene Netzwerkkarte benutzen, Art-Net und sACN können also in zwei getrennten Netzwerken laufen.

**ArtSync.** ArtSync nach jedem Bild senden, in den Art-Net-Einstellungen, lässt Empfänger alle Universen im selben Moment zeigen. Nimm es, wenn eine Lampe oder ein Panel über zwei Universen geht und reißt.

> Hinweis: Beides wurde in Tests gegen die Standards geprüft, nicht mit echter Lichttechnik.

## Der Streifen im Video {#strip}

Streifen ins Video zeichnen setzt 120 mal 13 graue Blöcke an den oberen oder unteren Rand des Bildes. Jeder Block ist ein Kanal, von Schwarz für 0 bis Weiß für 255. Bei 1920 x 1080 hat jeder Block genau 16 x 16 Pixel, und der Streifen ist 208 Pixel hoch. Er verdeckt das Bild darunter, halt diesen Rand in deinen Visuals also frei. Alle Schritte für eine VRChat-Welt stehen unter [VRSL-Licht durch das Bild](#vrsl-light).

## Anordnung und Größe des Streifens {#strip-layouts}

| Kanalanordnung | Wie die Kanäle liegen | Wofür |
| --- | --- | --- |
| 40 Spalten pro Universum (520 Zellen) | Jedes Universum bekommt 40 Spalten mit 13 Blöcken. Universum 1 ist Spalte 1 bis 40, Universum 2 Spalte 41 bis 80, Universum 3 Spalte 81 bis 120. Universum 4 passt nicht | VRSL und HNode. Das ist die Anordnung, die sie benutzen |
| Universen direkt hintereinander (512 Zellen) | Kanal 1 von Universum 2 folgt direkt auf Kanal 512 von Universum 1. Für Universum 4 ist Platz für 24 Kanäle | Ein eigenes Lesegerät |

Bei Universum 1 sind beide gleich. In beiden laufen die Blöcke zuerst eine Spalte hinunter: Kanal 1 ist Spalte 1 Zeile 1, Kanal 2 ist Spalte 1 Zeile 2, Kanal 14 ist Spalte 2 Zeile 1. Von Universum 3 passen die letzten 16 Kanäle, 497 bis 512, nicht in die 40 Spalten.

- **Position** setzt den Streifen an den oberen oder unteren Rand. Nimm den, den die Welt liest.
- **Größe.** Der Streifen ist so breit wie das Bild und 13/120 dieser Breite hoch. Die Seite warnt, wenn die Breite kein Vielfaches von 120 ist, weil die Blöcke dann keine ganzen Pixel sind.
- **Wohin er geht.** Die Vorschau, die Ausgabefenster, Spout, NDI und der Stream enthalten den Streifen.

Ein Stream mit zu wenig Bitrate verschiebt die Grauwerte, und die Lampen flackern, halt die Bitrate also hoch. Ein RGB-Streifen und ein senkrechter Streifen sind nicht gebaut.

## VRChat-Parameter {#vrchat}

Werte können an deinen eigenen Avatar gehen, zum Beispiel damit er mit der Kick leuchtet.

1. Schalt in VRChat im Aktionsmenü unter Options, OSC, Enabled OSC ein.
2. Hak unter Einstellungen, Bühne An VRChat senden an. Adresse 127.0.0.1 und Port 9000 sind richtig, wenn beides auf demselben PC läuft.
3. Drück Parameter hinzufügen, tipp den Namen genau so, wie er im Avatar steht, und wähl den Typ und die Quelle.
4. Schau auf deinen Avatar. Der Reiter Übersicht im [Werkzeug](#stage/vrchat-toolkit) zeigt den Wert, der hinausgeht.

## VRChat im Detail {#vrchat-details}

| Typ | Was gesendet wird |
| --- | --- |
| Float | 0 bis 1 |
| Int | 0 bis 255 |
| Bool | Wahr ab 0,5 |

- Der Name geht als `/avatar/parameters/` und der Name hinaus. Erlaubt sind Buchstaben, Ziffern, `_`, `-` und `.`, höchstens 64 Zeichen. Ein ungültiger Name zeigt in Rot Ungültiger Name.
- Ein Wert geht hinaus, wenn er sich ändert, und alle Werte einmal pro Sekunde. Updates pro Sekunde gehen von 1 bis 60, anfangs 30. Es kann 32 Parameter geben.
- VRChat entscheidet, welche Parameter bewegt werden dürfen und wie andere Spieler sie sehen. Einen Namen, den der Avatar nicht hat, ignoriert es.

## Testmuster {#stage-test}

Ein Testmuster ersetzt alle Kanäle, auf Art-Net, auf sACN und im Streifen, bis du Aus wählst. Damit prüfst du Kabel und Welt, bevor du eine Show baust.

| Muster | Was du sehen solltest |
| --- | --- |
| Alle 255 | Jede Lampe voll an |
| Rampe | Werte von 0 bis 255 über die 512 Kanäle jedes Universums |
| Lauflicht | Ein Kanal nach dem anderen in Universum 1, 24 pro Sekunde, etwa 21 Sekunden für eine Runde |

Solange ein Muster läuft, sagt die Seite, dass die Kanäle darunter ignoriert werden. Bei jedem Start ist das Muster aus.

## VRChat-Bühnenwerkzeug {#vrchat-toolkit}

Das Werkzeug hilft dir herauszufinden, warum kein Licht ankommt. Von selbst sendet es nichts, es schaut auf die Einstellungen der Seite Bühne. Öffne es mit Ausgabe, VRChat-Bühnenwerkzeug...

| Reiter | Wofür er gut ist |
| --- | --- |
| Übersicht | Zeigt den Zustand von Art-Net, Streifen und VRChat und eine Liste von Prüfungen: zwei Zeilen auf einem Kanal, eine Zeile ohne Block im Streifen, eine eingeschaltete Ausgabe ohne etwas zu senden, ein Testmuster, das noch läuft |
| Streifen | Zeichnet den Streifen in beiden Anordnungen und markiert deine. Halt die Maus über einen Block, um Universum, Kanal, Wert und Zeile zu sehen |
| Testmuster | Die Muster der Seite Bühne und drei weitere: Einzelkanal, Sektor und Streifenecken. Er zeigt, welcher Block leuchten sollte |
| Verbindung | Einen ArtPoll senden fragt den Node unter deiner Adresse, ob er da ist. Alle Nodes finden fragt das ganze Netzwerk und listet jeden Node, der innerhalb von drei Sekunden antwortet, mit DMX hierher senden daneben. Zuhören zeigt, was VRChat auf Port 9001 sendet, und Nur meine Parameter blendet den Rest aus. Hak Auch von anderen Rechnern annehmen an, wenn VRChat auf einem anderen PC läuft. Einmal senden schickt einen Testwert an VRChat |
| Profile | Hebt Kanalzeilen, Anordnung und VRChat-Parameter unter einem Namen auf, bis zu 32, zum Beispiel eins für jede Welt |

So vergleichst du mit HNode:

1. Nimm in HNode und in NyrexVJ dasselbe Art-Net-Universum.
2. Wähl Einzelkanal, schick denselben Kanal aus HNode und schau, welcher Block des Streifens leuchtet.
3. Ist es ein anderer Block, probier unter Einstellungen, Bühne die andere Kanalanordnung. Stimmt keine von beiden, öffne ein Issue mit einem Bild beider Streifen.

Bei den Profilen legt Aktuelle Einstellungen als neues Profil speichern eins an, Mit aktuellen Einstellungen aktualisieren ersetzt eins, und Anwenden benutzt es. Ein Profil anzuwenden schaltet nie einen Sender ein, und es ändert deine Adressen nur, wenn du Adressen und Ports im Profil behalten angehakt hast. Auswahl exportieren und Importieren bringen Profile von einem Rechner zum anderen. Sie liegen in `stageprofiles.json` im Datenordner.

## LED-Pixel-Mapping {#pixelmap}

Pixel-Mapping schickt das fertige Bild über Art-Net an LED-Panels, LED-Streifen und einzelne Lampen. Jede Fixture liest ihren eigenen Teil des Bildes, an den Punkten, an denen ihre Pixel sitzen. Es ist getrennt von der Kanalliste der Seite Bühne.

### Schritt für Schritt {#pixelmap-steps}

1. Öffne Ausgabe, Pixel-Mapping... und wähl den Modus Offline-Test. Noch wird nichts gesendet.
2. Drück Matrix hinzufügen, Streifen hinzufügen oder Ring hinzufügen und stell Größe und Platz im Bild ein.
3. Stell die Verkabelung ein: die Ecke, an der das Kabel beginnt, entlang der Zeilen oder der Spalten, und Serpentine, wenn jede zweite Linie zurückläuft.
4. Stell den Patch ein: das Art-Net-Universum, den Ersten Kanal und den Fixture-Typ, zum Beispiel RGB oder GRB.
5. Tipp die Art-Net-Adresse des Controllers ein. Diese Adresse gehört nur zum Pixel-Mapping.
6. Stell das Leistungslimit deutlich unter 1. Es schützt dein Netzteil, aber NyrexVJ weiß nicht, was das Netzteil aushält.
7. Wähl den Modus Live und das Testmuster Lauflicht entlang des Kabels. Prüf Reihenfolge und Farben, dann schalt das Muster aus.

Verlässt du Live oder schließt das Programm, gehen die LEDs zuerst dunkel.

### Fixtures {#pixelmap-fixtures}

| Teil | Was du einstellst |
| --- | --- |
| Dieses Fixture senden, Gruppe | Ob es Daten bekommt und welche der acht Gruppen es dimmt |
| Anordnung | Matrix, Streifen oder Ring oder Punkte, die Zahl der Spalten und Zeilen, wo das Kabel anfängt und in welche Richtung es läuft. Serpentine: Jede zweite Zeile läuft zurück, wie bei den meisten LED-Panels |
| Drehung des Panels, Links und rechts spiegeln, Oben und unten spiegeln | Wie das Panel hängt. Das Bild wird genauso gedreht gelesen |
| Platz im Bild | Links, Oben, Breite, Höhe und Winkel des Bildteils, den das Fixture liest |
| Patch | Art-Net-Universum und Erster Kanal. DIP-Schalter zeigt den Kanal als Schalterstellung der Lampe |
| Am Ende eines Universums | Nur ganze Pixel beginnt einen Pixel im nächsten Universum, wenn er nicht mehr passt. Über die Grenze hinweg weiterlaufen teilt ihn auf. 170 RGB-Pixel passen in ein Universum |
| Fixture-Typ | Was jeder Kanal eines Pixels tut |
| Fixture-Helligkeit | Der Pegel nur dieses Fixtures |

Es kann 64 Fixtures geben, 4.096 Pixel in jedem, 8.192 Pixel insgesamt und 64 Universen. Das Fenster hat ein eigenes Rückgängig und Wiederherstellen mit 64 Schritten.

### Ringe und freie Formen {#pixelmap-points}

Für einen Ring wähl Ring oder Punkte, trag Pixel im Ring ein und drück Ring erzeugen. Für jede andere Form öffne Punkte platzieren und setz jeden Pixel von Hand:

| Du willst | So geht es |
| --- | --- |
| Einen Punkt hinzufügen | Doppelklick auf eine leere Stelle |
| Punkte bewegen | Zieh sie oder nimm die Pfeiltasten. `Strg` wählt mehrere, Ziehen auf einer leeren Stelle wählt eine Gruppe. Ist ein Punkt gewählt, setzen Punkt links und Punkt oben seinen Platz als Zahl |
| Viele auf einmal ändern | Alle wählen oder eine Gruppe wählen, dann Punkte kopieren, Punkte löschen, Links und rechts spiegeln, Oben und unten spiegeln, Um 90 Grad drehen, Größer oder Kleiner. Keine wählen lässt sie los |
| Es ordentlich machen | Punkte einrasten setzt sie aufs Raster, Punkte ausrichten in eine Linie, Gleichmäßig in der Breite verteilen und Gleichmäßig in der Höhe verteilen machen gleiche Abstände |
| Das Kabel umdrehen | Kabelreihenfolge umkehren. Der erste Punkt ist der erste Pixel am Kabel |

### Mehrere Fixtures auf einmal {#pixelmap-many}

Mit `Strg` und Klick wählst du mehrere Fixtures. Gewählte Fixtures gemeinsam bearbeiten hat dann Diese senden, Diese nicht senden, Gruppe setzen, Helligkeit setzen, Typ setzen, Knöpfe zum Verschieben und Fixtures einrasten. Nacheinander patchen gibt jedem gewählten Fixture Kanal 1 eines eigenen Universums, in der Reihenfolge der Liste.

### Eigene Fixture-Typen {#pixelmap-types}

Die üblichen Farbreihenfolgen und Dimmer-Belegungen sind eingebaut. Für eine andere Lampe:

1. Drück Neuer Fixture-Typ und trag den Namen des Typs ein.
2. Drück für jeden Kanal der Lampe Kanal hinzufügen und wähl, was er tut: eine Farbe, Helligkeit (L), Dimmer, Fester Wert oder Nicht benutzt.
3. Erhöh Gamma, wenn dunkle Stellen zu hell wirken. 1 sendet die Werte, wie sie sind.
4. Setz das Häkchen bei Auch in der Bibliothek aufheben, um ihn in anderen Layouts zu benutzen, und drück Typ speichern.

Benutzt ein Layout von einem anderen Rechner einen Typ, den du nur in deiner Bibliothek hast, holt Aus der Bibliothek übernehmen ihn herein.

### Pegel und Tempo {#pixelmap-levels}

| Einstellung | Was sie macht |
| --- | --- |
| Helligkeit | Dimmt alles zusammen |
| Höchster Pegel | Keine Farbe geht darüber |
| Leistungslimit | Senkt alle Pixel gemeinsam, wenn die Summe aller Kanäle diesen Anteil von vollem Weiß überschreiten würde |
| Gamma | 1,0 lässt das Bild, wie es ist, 2,2 ist bei LEDs üblich |
| Weiß aus der Farbe herausnehmen | Für RGBW-Pixel |
| Gruppen | Acht Gruppen, die mehrere Fixtures zusammen dimmen |
| Bilder pro Sekunde | 1 bis 44. Sinkt von selbst, wenn es zu viele Pakete wären |
| Bilddetail (Breite) | Die Größe des kleinen Bildes, das die Fixtures lesen, 64 bis 512 |

### Testmuster und Prüfungen {#pixelmap-tests}

| Muster | Was es prüft |
| --- | --- |
| Alles weiß, rot, grün, blau | Die Farbreihenfolge |
| Lauflicht, Rampe, Erste Pixel | Die Verkabelung und die Zahl der Pixel |
| Farbbalken, Eckmarkierungen, Wandernder Balken | Wo die Fixtures im Bild sitzen |

- Bei jedem Start sind die Muster aus.
- Die Liste der Prüfungen nennt alles, was nicht passt, zum Beispiel Kanäle, die sich zwei Fixtures teilen.
- Status zeigt die Pakete pro Sekunde, was gesendet wird und ob das Leistungslimit gerade die Helligkeit senkt.
- Das Layout wird in `pixelmap.json` im Datenordner gespeichert.

> Warnung: Pixel-Mapping wurde ohne echten LED-Controller getestet. Fang mit wenigen Pixeln an und prüf die Verkabelung mit den Mustern, bevor du ein Bild schickst.

## Bühnen-Simulator {#stagesim}

Der Bühnen-Simulator ist ein 3D-Raum, der zeigt, was deine Ausgaben abdecken würden: die Flächen, die Projektoren mit ihren Kegeln, LED-Wände und Podeste. Er benutzt deine echten Einstellungen aus dem 3D-Mapping, den Venue-Setups und dem Pixel-Mapping. Er ist ein Plan, echte Helligkeit zeigt er nicht.

### Den Raum ansehen {#stagesim-look}

1. Richte zuerst das [3D-Mapping](#outputs/spatial) deiner Ausgaben ein. Eine Ausgabe ohne 3D-Mapping hat keinen Platz im Raum.
2. Öffne Ausgabe, Bühnen-Simulator... und wähl die Quelle: Aktuelle Ausgänge oder ein gespeichertes Setup unter Venue-Vorschau.
3. Wähl die Kamera: Freie Kamera, Publikum, Draufsicht, Seitenansicht oder die Sicht eines Projektors. Ziehen dreht, Ziehen mit rechts verschiebt, das Mausrad zoomt. Aktuelle Kamera speichern hebt eine Ansicht unter einem Namen auf, bis zu 8. Als aktuelle Kamera verwenden geht zu ihr zurück, Aktuelle Kamera ablegen ersetzt sie durch das, was du gerade siehst.
4. Wähl unter Bild auf den Projektionsflächen Programmausgabe für das Live-Bild, oder Raster, Farbbalken oder Eckmarkierungen, um zu sehen, wo Kanten landen.
5. Drück Abdeckung prüfen. Das zeigt die Fläche, die kein Projektor erreicht, die einer erreicht, die mehrere erreichen und wo eine Überlappung keine Überblendung hat.

Projektionskegel, Namen und Bodenraster im Bereich Vorschau schalten die Linien und Texte im Raum ein und aus. Eine kleinere Vorschaugröße und eine niedrigere Vorschaurate sparen Grafikleistung. Die LED-Wände bleiben dunkel, solange das Pixel-Mapping aus ist, und Offline-Test einschalten macht es an, ohne etwas zu senden.

### Den Raum bauen {#stagesim-build}

- Stell die Größe des Raums in Metern ein. +X geht nach rechts, +Y nach oben.
- Podest hinzufügen setzt einen Quader, bis zu 16.
- LED-Wand hinzufügen setzt eine Wand, bis zu 8. Verbinde sie mit einer Fixture des Pixel-Mappings, dann zeigen ihre Pixel die Farben, die hinausgehen.

Der Status listet auf, was nicht passt, zum Beispiel einen Projektor außerhalb des Raums oder eine Fläche, die kein Licht erreicht.

### Exportieren {#stagesim-export}

Plan exportieren schreibt eine Datei mit dem Venue, dem Pixel-Layout, dem Raum, jedem Projektor und der Abdeckung. Layout importieren holt Raum, Podeste, LED-Wände und Ansichten aus so einer Datei zurück. Bild speichern schreibt die Vorschau als PNG. Der Raum wird in `stagesim.json` im Datenordner gespeichert.

Zeigt ein Podest Streifen auf dem Boden, ändere im Bereich Vorschau die Tiefenreihenfolge. Das ändert nur die Vorschau.

## Laser-Ausgabe {#laser}

> Warnung: Ein Laser kann Menschen blenden. NyrexVJ ersetzt kein Sicherheitssystem. Lass jemanden mit dem nötigen Wissen den Laser einrichten, halt den Strahl über den Köpfen und hab einen Not-Aus an der Hardware griffbereit.

1. Öffne Zeitleiste, Laser-Ausgabe... und wähl den DAC: einen Ether Dream (im Netzwerk gefunden oder als Adresse getippt) oder einen Helios am USB.
2. Wähl die Quelle. Ausgabebild zeichnet die Umrisse von allem nach, was heller ist als der Schwellwert. Form zeichnet einen Kreis, ein Quadrat, ein Dreieck, einen Stern, eine Linie, eine Lissajous-Figur oder eine Spirale, die sich mit Geschwindigkeit bewegt.
3. Stell unter Bereich und Sicherheit Größe, Position, Drehung, Spiegelung und eine niedrige Helligkeitsgrenze ein.
4. Schau auf die Vorschau. Sie zeigt die Punkte, die der DAC bekommt.
5. Drück Laser scharf schalten. Laser stoppen oder Blackout macht ihn dunkel. Nach einem Start von NyrexVJ ist der Laser nie scharf.

| Einstellung | Was sie tut |
| --- | --- |
| Detail, Glättung, Kürzeste Linie | Nur bei Ausgabebild: wie fein die Umrisse nachgezeichnet werden, wie stark sie geglättet werden und ab welcher Länge eine Linie überhaupt gezeichnet wird |
| Farben des Bildes | Aus nimmt die eine Farbe, die du wählst |
| Punkte pro Sekunde | Die Geschwindigkeit, für die deine Scanner gebaut sind, zum Beispiel 30000. Zu schnell kann sie beschädigen |
| Bilder pro Sekunde | 10 bis 60 |
| Blank-Punkte | Punkte mit ausgeschaltetem Strahl auf dem Weg von einer Linie zur nächsten. Mehr, wenn du Fäden zwischen den Linien siehst |
| Verweilpunkte | Wie lange der Strahl am Anfang und am Ende einer Linie wartet. Mehr, wenn Linien zu spät anfangen |
| Eckenverweilen | Wie lange er an einer Ecke wartet. Mehr macht scharfe Ecken, weniger runde |
| Größter Schritt | Wie weit zwei Punkte auseinander sein dürfen. Kleiner zeichnet geradere Linien und braucht mehr Punkte |

10 Sekunden als ILDA speichern schreibt die nächsten 10 Sekunden als ILDA-Datei in den Ordner exports, für andere Laser-Programme.

Ein Helios braucht libusb, das NyrexVJ nicht mitliefert. Leg unter Windows libusb-1.0.dll neben NyrexVJ und gib dem Helios den WinUSB-Treiber, zum Beispiel mit Zadig. Unter Linux und macOS installier libusb aus der Paketverwaltung.

> Hinweis: Die Laser-Ausgabe wurde mit einem simulierten DAC getestet, nicht mit einem echten Laser.

## Grenzen und was nicht gebaut ist {#stage-limits}

- **Vier Universen** in der Kanalliste. Für mehr nimm das LED-Pixel-Mapping.
- **Keine Bibliothek für Moving Lights.** Pan, Tilt und Gobo stellst du Kanal für Kanal ein.
- **VRSL.** Ein RGB-Streifen, ein senkrechter Streifen und Licht für BinaryStageFlight sind nicht gebaut.
- **VRChat.** NyrexVJ fragt VRChat nicht nach den Namen der Parameter, du tippst sie also ein.

Die Maintainer haben den Bühnenteil mit Programmen getestet, die für die echten Geräte einspringen. Ein Lichtpult, ein LED-Controller und ein langer Abend in einer VRSL-Welt kamen in diesen Tests nicht vor. Prüf deine Kette vor jedem Event mit den [Testmustern](#stage/stage-test).

# MIDI-Controller einrichten {#midi-controller}

Mit einem Controller spielst du, ohne die Maus zu suchen. Hier schließt du das Gerät an, legst die ersten Regler darauf und speicherst alles als Profil. Alle Modi und Grenzen stehen unter [MIDI](#control/midi) und [MIDI-Modi und Farben der Rückmeldung](#show-tools/midi-modes). Dazu passen: [Steuerung: MIDI, OSC und die Webseite](#control), [Spickzettel: Tasten und Handgriffe](#cheat-sheet).

## Das brauchst du {#midi-need}

- Einen Controller, den Windows als MIDI-Gerät kennt. Installier den Treiber des Herstellers, falls es einen gibt.
- Kein anderes Programm, das das Gerät festhält. Ein DJ-Programm mit demselben Controller behält ihn meistens für sich.

## Anschließen {#midi-connect}

1. Steck den Controller an und öffne Einstellungen, Steuerung, Abschnitt MIDI.
2. Drück Geräte aktualisieren und wähl den Controller unter Gerät. Eine grüne Zeile sagt Empfängt von und den Namen.
3. Beweg einen Fader. Die Zeile Letzte Nachricht zeigt, was angekommen ist. Ändert sie sich, stimmt die Verbindung.
4. Schau unter Fertige Profile nach. Für Akai APC mini, APC40 mk2 und Korg nanoKONTROL2 gibt es eine Belegung, die du mit einem Klick lädst. Sie ersetzt deine Zuordnungen.

## Etwas auf einen Regler legen {#midi-map}

Es gibt zwei Wege, und beide enden in derselben Tabelle.

**Aus dem Raster.** Rechtsklick auf einen Fader oder Knopf in der Ebenenleiste, MIDI lernen wählen und den Regler am Controller bewegen.

**Aus der Liste.**

1. Drück im Abschnitt Zuordnungen auf Zuordnung hinzufügen.
2. Tipp einen Teil des Namens in das Suchfeld, zum Beispiel Blackout, und klick auf den Eintrag.
3. Die Seite sagt Bewege einen Regler oder drücke eine Taste für und den Namen. Mach das am Controller.
4. Die neue Zeile zeigt den Regler als `CC 7  ch 1` oder die Taste als Note. Invertieren dreht die Richtung um, Lernen nimmt einen anderen Regler, Entfernen löscht die Zeile.

## Was du zuerst belegst {#midi-first}

| Am Controller | Steuert in NyrexVJ | Warum |
| --- | --- | --- |
| Das größte Pad | Blackout | Das findest du auch im Dunkeln |
| Vier Fader | Ebene 1 bis 4, Deckkraft | Damit mischst du das Bild |
| Eine Reihe Pads | Spalte 1 bis 8 | Ein Look pro Pad |
| Zwei Pads | Vorheriges Deck, Nächstes Deck | Für den nächsten Stil oder den nächsten DJ |
| Ein Regler | Crossfader | Wenn du mit Seite A und B spielst |
| Ein Regler | Makro 1 | Er kann vieles auf einmal bewegen, siehe [Makros](#modulation/macros) |
| Ein Pad | Tempo tippen | Wenn der Beat davonläuft |

> Tipp: Fang damit an. Mehr Zuordnungen, als du dir merken kannst, helfen dir im Dunkeln nicht.

## Lichter und Motorfader {#midi-lights}

1. Hak Rückmeldung an den Controller senden an.
2. Wähl das Rückmelde-Gerät. Es heißt oft genauso wie der Eingang.
3. Starte einen Clip. Sein Pad muss aufleuchten.
4. Stimmen die Farben nicht, stell in der Zeile der Zuordnung die drei Werte für leer, geladen und spielt ein. Die Zahlen stehen im Handbuch des Controllers.

## Speichern {#midi-save}

1. Tipp im Abschnitt Controller-Profile einen Namen ein, zum Beispiel APC Club.
2. Drück Profil speichern. Die Datei liegt im Ordner `midi_profiles` des Datenordners, du kannst sie auf einen anderen Rechner kopieren.
3. Leg ein zweites Profil an, wenn du mit einem anderen Controller spielst, und lad vor der Show das richtige.

## Wenn es nicht klappt {#midi-trouble}

| Was du siehst | Was du tust |
| --- | --- |
| Keine MIDI-Geräte gefunden | Prüf Kabel und Treiber, drück Geräte aktualisieren |
| Das Gerät ist da, aber es kommt keine Nachricht an | Ein anderes Programm hält es fest. Schließ dieses Programm oder nimm einen zweiten MIDI-Port des Controllers |
| Ein Regler springt, wenn du ihn anfasst | Der Wert auf dem Bildschirm und die Stellung des Reglers passen nicht zusammen. Dreh einmal langsam durch den Wert |
| Ein Endlosregler läuft sofort bis zum Anschlag | Stell den Modus der Zuordnung auf Endlosregler |
| Ein Pad geht aus, sobald du loslässt | Stell den Modus auf Umschalter |
| Die Lichter bleiben dunkel | Hak die Rückmeldung an und prüf das Rückmelde-Gerät. Manche Controller brauchen für Licht von außen einen eigenen Modus |
| Nach dem Abziehen des Kabels geht nichts mehr | Wähl das Gerät unter Gerät neu aus |

# Steuerung: MIDI, OSC und die Webseite {#control}

Alles, was du mit der Maus tust, kann auch von einem MIDI-Controller, einem Stream Deck, einem Handy, einem Lichtpult oder einem anderen Programm kommen. Den kurzen Weg für einen Controller mit allen Schritten findest du unter [MIDI-Controller einrichten](#midi-controller). Dieses Kapitel erklärt jeden Weg. Dazu passen: [Makros, LFOs und das Beat-Raster](#modulation), [Bühne: DMX, VRSL und VRChat](#stage).

| Du hast | Abschnitt |
| --- | --- |
| Einen MIDI-Controller mit Pads und Fadern | [MIDI](#control/midi) |
| Ein Gamepad | [Seiten, Kurven und Gamepads](#control/midi-pages) |
| Ein Stream Deck | [Stream Deck](#control/stream-deck) |
| Ein Handy oder Tablet | [Die Web-Oberfläche](#control/web) |
| TouchOSC, TouchDesigner, Unreal oder ein Skript | [OSC-Eingang](#control/osc) und [OSC-Ausgabe](#control/osc-out) |
| Ein Lichtpult oder QLC+ | [DMX-Eingang](#control/dmx-in) |
| Zuschauer in einem Twitch-Chat | [Twitch-Chat als Auslöser](#control/twitch-chat) |
| Ein eigenes Programm oder einen KI-Assistenten | [REST-API](#control/web-api) und [KI-Assistenten über MCP](#control/mcp) |

## Wo es liegt {#control-where}

Alles steht unter Einstellungen, Steuerung. Von oben nach unten hat die Seite Netzwerkzugriff, OSC, Web-Oberfläche, OSC-Ausgabe, MIDI, Controller-Profile, Zuordnungen und DMX-Eingang.

![Die Seite Steuerung in den Einstellungen](settings-control.webp)

Eine MIDI-Taste, eine OSC-Adresse, ein DMX-Kanal und ein Klick in der Web-Oberfläche führen alle zur selben Liste von Steuerungen. Was zuletzt bewegt wurde, gilt. Die Steuerungen gehören zum Arbeits-Deck, also dem Deck, das du im Clip-Raster siehst.

## Steuer-IDs und Arten {#control-targets}

Jede Steuerung hat eine ID, zum Beispiel `master/level` oder `layer/2/fx/1/param/3`. MIDI-Zuordnungen, OSC-Adressen (`/nyrex/` und dann die ID), DMX-Zuordnungen, die REST-API und der WebSocket-Stream benutzen alle diese IDs. Das Suchfeld in den Listen findet eine Steuerung über ihren Namen oder ihre ID.

| Art | Wie sie sich verhält |
| --- | --- |
| Wert | Folgt einer Zahl von 0 bis 1 |
| An / aus | Ist ab 0,5 an |
| Auslöser | Löst aus, wenn der Wert 0,5 oder mehr erreicht |

In der Tabelle ist L die Ebene von 1 bis 16, C die Spalte von 1 bis 32, S der Effekt-Slot von 1 bis 32, P der Parameter von 1 bis 16 und G die Gruppe von 1 bis 8.

| ID | Art | Was sie steuert |
| --- | --- | --- |
| `master/level`, `master/mix`, `master/bpm` | Wert | Master-Pegel, der Master-Fader für Bild und Ton zusammen, Tempo (0 bis 1 entspricht 40 bis 240 BPM) |
| `master/hue`, `master/saturation`, `master/brightness`, `master/contrast` | Wert | Die Farbe des Masters |
| `master/blackout`, `master/feedback-freeze` | an / aus | Blackout, Rückkopplung einfrieren |
| `master/tap`, `master/resync`, `master/stop`, `master/feedback-reset` | Auslöser | Tempo tappen, Beat neu starten, alle Clips stoppen, Rückkopplung zurücksetzen |
| `macro/1` bis `macro/64` | Wert | Die Regler des Dashboards. Die ersten acht sind die Makros |
| `deck/1` bis `deck/16`, `deck/next`, `deck/previous` | Auslöser | Das Deck wechseln |
| `column/C`, `column/C/stop`, `column/next`, `column/previous` | Auslöser | Eine Spalte starten oder stoppen, durch die Spalten gehen |
| `layer/L/opacity`, `speed`, `scale`, `hue`, `saturation`, `brightness`, `contrast`, `mix`, `transition-time` | Wert | Einstellungen einer Ebene |
| `layer/L/camera-orbit`, `camera-tilt`, `camera-fov`, `world-x`, `world-y`, `world-z`, `world-yaw` | Wert | Kamera und Weltposition eines 3D-Clips |
| `layer/L/bypass`, `solo`, `bus-a`, `bus-b`, `autopilot-next`, `autopilot-previous`, `autopilot-random` | an / aus | Schalter einer Ebene, die beiden Seiten des Crossfaders und der Auto Pilot |
| `layer/L/clear`, `clip/C`, `previous`, `next` | Auslöser | Die Ebene stoppen, den Clip der Spalte C starten, zum vorherigen oder nächsten Clip gehen |
| `layer/L/blend-select`, `blend-next`, `blend-previous`, `blend-random`, `loop-select`, `loop-next`, `reverse`, `clip-select`, `column-select` | Wert, Auslöser | Mischmodus, Schleifenmodus, Richtung und Clip von außen wählen |
| `selected/...`, `selected-clip/trigger`, `opacity`, `speed` | Wert, Auslöser | Dasselbe für die Ebene oder den Clip, der gerade gewählt ist |
| `layer/L/fx/S/enable`, `master/fx/S/enable` | an / aus | Effekt-Slot S an oder aus |
| `layer/L/fx/S/opacity`, `layer/L/fx/S/param/P`, und dasselbe unter `master/fx/S/` | Wert | Deckkraft und Parameter P des Effekts in Slot S |
| `mixer/crossfader`, `mixer/to-a`, `mixer/to-b` | Wert, Auslöser | Der Crossfader und der Weg auf Seite A oder B |
| `sound/layer/L/`, `sound/group/G/` und `sound/master/` mit `level`, `mute`, `solo` | Wert, an / aus | Die Kanalzüge des Clip-Tons. Der Master hat kein `solo`. Die Audio-Effekte haben Steuerungen unter `fx/` |

## MIDI {#midi}

MIDI funktioniert unter Windows, Linux und macOS.

1. Steck den Controller an und wähl ihn unter Gerät. Geräte aktualisieren sucht noch einmal.
2. Drück Zuordnung hinzufügen und such aus, was er steuern soll. Die Seite sagt dann Bewege einen Regler oder drücke eine Taste für und den Namen.
3. Dreh am Controller den Regler oder drück die Taste. Ab diesem Moment sind die beiden verbunden.

| Bedienelement am Controller | Was es macht |
| --- | --- |
| Regler oder Fader (CC) | Bewegt einen Wert über seinen ganzen Bereich |
| Taste oder Pad (Note) | Löst etwas aus oder schaltet es ein, solange du sie hältst |

Jede Zeile zeigt, was sie gehört hat, zum Beispiel `CC 7  ch 1`. Invertieren dreht einen Fader um, Lernen gibt der Zeile einen neuen Regler, und Entfernen löscht sie. Ein Regler kann mehrere Steuerungen bewegen, wenn du ihn mehrmals zuordnest. Die Zuordnungen stehen in `controls.json` im Datenordner. MIDI-Clock ist keine Zuordnung, sie geht an die Beat-Uhr, siehe [MIDI-Clock](#sync/midi-clock).

> Tipp: Leg den Blackout-Schalter zuerst auf ein großes Pad. Ihn willst du am dringendsten, wenn etwas schiefgeht.

> Hinweis: Unter Windows kann immer nur ein Programm einen Controller öffnen. Fehlt er in der Liste, schließ das DJ-Programm oder die Software des Herstellers.

## Rückmeldung an den Controller {#midi-feedback}

Leuchtende Pads und Motor-Fader können zeigen, was NyrexVJ gerade tut. Das geht unter Windows und macOS, unter Linux noch nicht.

1. Hak unter dem MIDI-Gerät Rückmeldung an den Controller senden an.
2. Wähl das Rückmelde-Gerät. Oft heißt es genauso wie der Eingang.

Ein Pad leuchtet, solange sein Clip spielt, solange in seiner Spalte ein Clip spielt, solange sein Deck das Arbeits-Deck ist oder solange sein Schalter an ist. Ein Fader folgt seinem Wert. Solange du selbst drehst, wartet NyrexVJ bis kurz nach deiner letzten Bewegung, damit der Controller nicht gegen deine Hand arbeitet.

> Hinweis: NyrexVJ sendet einfache Noten und Control Changes mit den Werten 0 und 127. Manche Controller wollen für eine Farbe einen anderen Wert oder eine besondere Startnachricht und bleiben dann dunkel.

## Controller-Profile {#midi-profiles}

Ein Profil hebt alle deine Zuordnungen unter einem Namen auf. Nimm eins für jeden Controller oder jede Art von Show und wechsle, bevor du anfängst.

- Fertige Profile für Akai APC mini, APC40 mk2 und Korg nanoKONTROL2 stehen in der Liste.
- Für ein eigenes tippst du neben Profilname einen Namen und drückst Profil speichern.
- Laden ersetzt die aktuellen Zuordnungen durch das gewählte Profil.

Profile sind einfache Dateien im Ordner `midi_profiles` im Datenordner, du kannst eins also auf einen anderen Computer kopieren oder einem Freund schicken. Ein Name darf 48 Buchstaben, Zahlen, Leerzeichen, Punkte, Bindestriche und Unterstriche haben. Eine beschädigte Datei oder eine aus einer neueren Version wird abgelehnt, und deine Zuordnungen bleiben, wie sie waren.

## Seiten, Kurven und Gamepads {#midi-pages}

- **Seiten.** Zuordnungen und Tastenkürzel können auf einer von 8 Seiten liegen, so erledigt ein kleiner Controller viele Aufgaben. Die Steuerungen MIDI-Seite und Tastenseite wechseln zwischen ihnen. Eine Zuordnung auf Alle Seiten wirkt immer.
- **Kurve.** Ein Wert von 0,2 bis 5 macht einen Regler unten oder oben feiner.
- **Gamepads und Joysticks.** Setz auf der Seite Steuerung unter Gamepad das Häkchen bei Gamepads und Joysticks nutzen. Bis zu vier schicken MIDI-Nachrichten auf Kanal 16, du ordnest sie also zu wie einen Controller: Knöpfe sind Noten, Sticks und Schultertasten sind Controller. Gamepad 1 benutzt die Noten 0 bis 14 und die Controller 0 bis 5, Gamepad 2 beginnt bei Note 16 und Controller 8, und so weiter.
- **Notennamen.** Die Zeilen zeigen Noten mit ihrem Namen. Notennamen wählt, ob das mittlere C C3 oder C4 heißt.

## Stream Deck {#stream-deck}

NyrexVJ spricht selbst mit dem Stream Deck, ohne die Software von Elgato.

1. Schließ die Software von Elgato, denn immer nur ein Programm kann das Stream Deck benutzen.
2. Öffne Einstellungen, Steuerung, Stream Deck und schalt es ein.
3. Wähl, was die Tasten zeigen.

| Wahl | Was die Tasten tun |
| --- | --- |
| Clip-Raster | Jede Taste zeigt einen Clip mit seinem Bild, ein grüner Rahmen markiert, was läuft. Untere Reihe ist Ebene legt die unterste Reihe fest. Ab fünf Spalten blättert die rechte Spalte vor und zurück |
| Eigene Tasten | Jede Taste bekommt einen Namen und eine Steueradresse, wie bei OSC ohne den ersten Schrägstrich, zum Beispiel `layer/1/clear` |

Die vier Drehregler des Stream Deck + drehen eine Steuerung und drücken eine andere. Bekannt sind die Modelle MK.2, Original V2, XL, Mini, Neo und +. Unter Linux braucht es eine udev-Regel, die deinem Benutzer Zugriff auf den Hersteller 0fd9 gibt.

## OSC-Eingang {#osc}

1. Hak OSC-Nachrichten empfangen an. NyrexVJ hört auf Port 9010.
2. Kommen die Nachrichten von einem Handy oder einem anderen Computer, hak Nachrichten von anderen Computern annehmen an. Dann kann jeder in deinem Netzwerk NyrexVJ steuern, mach das also nur in einem Netzwerk, dem du vertraust.
3. Schick eine Zahl von 0 bis 1 an eine Adresse. Die Seite zeigt unter Letzte Nachricht, was wirklich ankommt.

Eine Adresse ist `/nyrex/` und dann eine [Steuer-ID](#control/control-targets). Die Seite listet alle auf, und ein Klick kopiert eine. Ein paar Beispiele:

| Adresse | Bedeutung |
| --- | --- |
| `/nyrex/master/level` | Master-Pegel, 0 bis 1 |
| `/nyrex/master/blackout` | Blackout, an ab 0,5 |
| `/nyrex/master/bpm` | Tempo, 0 bis 1 entspricht 40 bis 240 BPM |
| `/nyrex/deck/1` | Zu Deck 1 wechseln |
| `/nyrex/column/3` | Spalte 3 starten |
| `/nyrex/layer/2/clip/5` | Den Clip von Ebene 2 in Spalte 5 starten |
| `/nyrex/layer/2/opacity` | Deckkraft von Ebene 2 |
| `/nyrex/layer/2/fx/1/param/1` | Der erste Regler des ersten Effekts von Ebene 2 |
| `/nyrex/macro/1` | Das erste Makro |

- Gelesen werden Zahlen, wahr, falsch und Texte wie `5s`, `1200ms`, `40%` und `on`. Eine Nachricht ohne Wert löst einen Auslöser aus oder schaltet einen Schalter um.
- VRChat benutzt Port 9000, deshalb nimmt NyrexVJ einen anderen. Lässt sich der Port nicht öffnen, nennt die Seite den Grund.
- Im Netzwerk bekannt geben (Zeroconf/Bonjour) lässt NyrexVJ in der Liste von Apps wie TouchOSC auftauchen. Das geht nur, solange Nachrichten von anderen Rechnern angenommen werden.
- OSCQuery: alle Steuerungen anderen Apps zeigen nennt Apps wie TouchOSC, Chataigne oder Vezér jede Steuerung, auf Port 9012.

## OSC-Ausgabe {#osc-out}

NyrexVJ kann anderen Programmen sagen, was Musik und Show gerade tun, zum Beispiel Unreal Engine, TouchDesigner oder Max.

1. Hak unter OSC-Ausgabe OSC-Daten senden an.
2. Stell Adresse und Port ein. Anfangs sind es `127.0.0.1` und 9011. Nimm nur Adressen in einem Netzwerk, dem du vertraust.
3. Für eigene Werte drück unter Zu sendende Parameter Parameter hinzufügen, wähl die Steuerung, der er folgt, und gib ihm einen Namen mit bis zu 32 Zeichen. Es kann 16 geben.

Updates pro Sekunde geht von 10 bis 120, anfangs 60.

| Adresse | Wann | Was sie enthält |
| --- | --- | --- |
| `/nyrex/out/hello` | Dreimal nach dem Start, dann alle 2 Sekunden | Der Programmname, die Schema-Nummer (1), die Programmversion und der Port des OSC-Eingangs (0, wenn der Eingang aus ist) |
| `/nyrex/out/bye` | Einmal, wenn das Senden aufhört | Die Schema-Nummer |
| `/nyrex/out/audio` | Bei jedem Update | Bass, Mitten, Höhen, Pegel und Kick, je 0 bis 1 |
| `/nyrex/out/spectrum` | Bei jedem Update, abschaltbar | 32 Bänder von tief nach hoch, je 0 bis 1 |
| `/nyrex/out/clock` | Bei jedem Update | Tempo, Nummer des ganzen Beats und die Position im Beat (0 bis 1) |
| `/nyrex/out/beat` | Einmal pro Beat | Die Nummer des Beats und der Beat in einem Vierertakt (0 bis 3) |
| `/nyrex/out/onset` | Einmal pro erkanntem Beat des Audios | Ein laufender Zähler der erkannten Beats |
| `/nyrex/out/param/<name>` | Bei jedem Update | Einer deiner eigenen Werte, 0 bis 1 |
| `/nyrex/out/layer/N/live` | Einschaltbar | Die Live-Werte einer Ebene |
| `/nyrex/out/pong` | Als Antwort auf einen Ping | Die Nummer des Pings, unverändert |

Darunter lässt sich mehr einschalten:

| Option | Was sie sendet |
| --- | --- |
| Clip-Starts und Abspielposition senden | `/nyrex/out/layer/N/clip` mit der Spalte bei jedem Start (0, wenn die Ebene stoppt), und `/nyrex/out/layer/N/position` von 0 bis 1 bei Videos |
| Live-Werte der Ebenen senden | `/nyrex/out/layer/N/live` mit Deckkraft, Skalierung und Geschwindigkeit, wie sie gezeichnet werden, nach LFOs, Musik-Reaktion und Überblendungen |
| Jede Änderung einer Steuerung senden | `/nyrex/out/` und den Namen der Steuerung, zum Beispiel `/nyrex/out/layer/1/opacity`, sobald sich ein Wert ändert. So folgen Controller mit Motorfadern oder leuchtenden Tasten der Show |
| Die Nachrichten eines Bildes in ein Bundle packen | Am Anfang an. Schalt es aus, wenn ein Empfänger keine OSC-Bundles liest |

OSC kennt keine Verbindung, werte fünf Sekunden ohne `/nyrex/out/hello` also als verlorene Verbindung.

Um den Weg in beide Richtungen zu testen, schick `/nyrex/ping` mit einer ganzen Zahl an den OSC-Eingang. NyrexVJ antwortet mit `/nyrex/out/pong` und derselben Zahl. Die ganze Tabelle steht in docs/UNREAL.md des Projekts.

## DMX-Eingang {#dmx-in}

Ein Lichtpult, eine DMX-Faderbox oder ein Programm wie QLC+ kann NyrexVJ so bewegen wie ein MIDI-Controller.

1. Hak DMX über Art-Net empfangen an. Der Port ist 6454.
2. Ist das Pult ein anderes Gerät, hak Pakete von anderen Computern annehmen an. Mach das nur in einem Netzwerk, dem du vertraust.
3. Drück DMX-Zuordnung hinzufügen, such aus, was sie steuern soll, und beweg einen Fader am Pult. NyrexVJ nimmt den ersten Kanal, der sich bewegt. Mit Per Nummer hinzufügen tippst du Universum und Kanal selbst.
4. Invertieren dreht den Fader um, 16 Bit nimmt zwei Kanäle zusammen.

Die Statuszeile zeigt, wie viele Pakete ankamen und wie viele Steuerungen sich geändert haben. Du kannst bis zu 256 Zuordnungen haben, sie stehen in `dmxinput.json` im Datenordner.

- Das erste Paket sagt NyrexVJ nur, wo die Fader stehen, das Bild springt also nicht, wenn du das Pult einschaltest.
- Zwei Zuordnungen können nicht denselben Kanal für dieselbe Steuerung nehmen. Ein Kanal für zwei Steuerungen ist erlaubt und wird als Warnung gezeigt.
- Der DMX-Eingang ist getrennt vom Art-Net-Ausgang unter Einstellungen, Bühne. Schickt dein eigener Art-Net-Ausgang an den Port des Eingangs, bleibt der Eingang zu, und das Fenster sagt, warum.

> Hinweis: Der DMX-Eingang wurde mit Paketen eines Programms auf demselben Computer getestet, nicht mit einem echten Lichtpult.

## Der MIDI-, OSC- und DMX-Monitor {#control-monitor}

Ausgabe, MIDI-, OSC- und DMX-Monitor... zeigt jede Nachricht, die ankommt und hinausgeht. Schau zuerst dort nach, wenn ein Controller nichts tut: Ist die Nachricht da, stimmt die Zuordnung nicht, ist sie nicht da, liegt es am Kabel oder am Gerät. Du kannst die Nachrichten kopieren, zum Beispiel für eine Frage an die Maintainer.

## Twitch-Chat als Auslöser {#twitch-chat}

Zuschauer können mit einer Nachricht im Twitch-Chat etwas in deiner Show auslösen.

1. Öffne Einstellungen, Steuerung, Twitch-Chat, setz das Häkchen bei Chat darf Aktionen auslösen und tipp den Namen des Kanals ein.
2. Drück Befehl hinzufügen, tipp ihn ein, zum Beispiel `!drop`, und wähl, was er auslöst. Es gehen nur Steuerungen, die etwas auslösen oder schalten.
3. Stell die Wartezeit zwischen zwei Aufrufen ein, damit niemand deine Show überfluten kann.

NyrexVJ liest den Chat, ohne sich anzumelden, und sendet nichts.

## Die Web-Oberfläche {#web}

Eine Seite im Browser, die die Show steuert, auch vom Handy aus.

1. Öffne Einstellungen, Steuerung, Web-Oberfläche und hak Web-Oberfläche einschalten an.
2. Klick auf Web-Oberfläche öffnen. Die Seite geht in deinem Browser auf, auf `127.0.0.1` Port 9020.
3. Fürs Handy hak Andere Geräte im Netzwerk erlauben an, öffne auf dem Handy die Adresse, die die Seite zeigt, und tipp das Token ein. Token kopieren kopiert es.

Die Seite hat den Master-Pegel, Blackout, Tap-Tempo, die Decks, die Spalten, das Clip-Raster mit Deckkraft, Bypass, Solo und Leeren, die Werks-Looks, deine eigenen Looks und die Ausgaben.

> Warnung: Wer das Token hat, kann deine Show steuern. Zeig es nicht in einem Stream. Neues Token ersetzt es und meldet jede offene Seite ab. Die Verbindung ist nicht verschlüsselt, nimm das Handy also nur in einem Netzwerk, dem du vertraust.

### Welche Teile für andere Computer offen sind {#web-access}

Der Abschnitt Netzwerkzugriff ganz oben unter Einstellungen, Steuerung listet jeden Teil von NyrexVJ auf, der gerade Verbindungen von anderen Computern annimmt, mit Port und Schutz. Eine eigene Verschlüsselung hat nur die Zusammenarbeit. Für die anderen nimm in einem fremden Netz ein VPN oder einen SSH-Tunnel, siehe [Fernzugriff hinter einem TLS-Proxy](#control/web-remote).

### Eine eigene Webseite {#web-own}

Hostest du eine Steuerseite unter einer anderen Adresse, tipp diese Adresse unter Erlaubte Web-Origins ein, mehrere mit Leerzeichen dazwischen. Das Token wird trotzdem gebraucht. Eine Seite in der Liste darf alles, was das Token darf, trag also nur deine eigenen ein.

### WebSocket-Stream {#web-socket}

Werkzeuge, die der Show live folgen wollen, brauchen den Haken bei WebSocket-Stream einschalten und verbinden sich mit demselben Token mit `ws://127.0.0.1:9020/api/v1/ws`. Der Stream kann nur lesen, bis du Änderungen über den WebSocket erlauben anhakst. Die Nachrichten stehen unter [Der WebSocket-Stream im Detail](#control/web-stream).

## REST-API {#web-api}

Der Server der Web-Oberfläche antwortet auch Skripten unter `/api/v1/`. Jede Anfrage braucht den Header `Authorization: Bearer <token>`, und eine Anfrage mit Inhalt braucht `Content-Type: application/json`. Die Antworten sind JSON, und ein Fehler sieht so aus: `{"error":{"code":"cell_empty","message":"This cell has no clip"}}`. Das Token steht in der Datei `api_token` im Datenordner.

| Anfrage | Was sie tut |
| --- | --- |
| `GET /api/v1/status` | Programm- und API-Version, Komposition, Tempo, aktives Deck, Blackout, Master-Pegel, Bildrate und Ausgabegröße |
| `GET /api/v1/controls` | Jede Steuer-ID mit Art und Wert, oder nur die, die mit einem Präfix beginnen, wie in `?prefix=layer/1` |
| `GET /api/v1/controls/{id}` | Eine Steuerung, zum Beispiel `master/level` |
| `PUT` oder `POST /api/v1/controls/{id}` | Eine Steuerung setzen mit `{"value": 0.5}` oder `{"value": true}`. Ein Auslöser braucht keinen Inhalt |
| `GET /api/v1/layers` | Die Ebenen der Show (anfangs 4, bis zu 16) mit Einstellungen, Clips und Effekt-Slots. Eine Ebene ist `/api/v1/layers/{n}` |
| `POST /api/v1/layers/{n}/clips/{c}/trigger` | Den Clip in dieser Zelle starten |
| `POST /api/v1/layers/{n}/clear` | Die Ebene stoppen |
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

- Die REST-API hat Animationen von Reglern, Monitorbilder, Audio-Effekte, eine Dateiprüfung, die Medienliste und das Verschieben und Tauschen von Ebenen, Spalten und Zellen (docs/API.md).

## KI-Assistenten über MCP {#mcp}

Derselbe Server beantwortet unter `POST /api/v1/mcp` das Model Context Protocol (MCP). Ein KI-Assistent, der MCP spricht, kann dann den Zustand von NyrexVJ lesen und Clips starten, Steuerungen setzen und Decks wechseln, nach denselben Regeln wie die REST-API. Die Anfrage braucht denselben Token wie jede andere API-Anfrage.

| Werkzeug | Was es tut |
| --- | --- |
| `get_status` | Tempo, aktives Deck, welcher Clip auf jeder Ebene spielt und die Ausgabe |
| `list_clips`, `list_effects`, `list_presets` | Die Clip-Bibliothek, die Effekt-Bibliothek und die Preset-Namen |
| `list_controls`, `get_control`, `set_control` | Jede Steuerung mit ihrer Id und ihrem Bereich, eine Steuerung oder ein neuer Wert für eine Steuerung |
| `trigger_clip`, `clear_layer`, `trigger_column` | Einen Clip in einer Zelle starten, eine Ebene stoppen, eine Spalte auslösen. Ebenen und Spalten zählen ab 1 |
| `activate_deck` | Zu einem Deck wechseln |
| `load_preset` | Ein Werks- oder eigenes Preset laden |
| `set_cell`, `clear_cell` | Einen Clip aus der Bibliothek in eine Zelle legen, über seine Nummer aus `list_clips` oder seinen Namen, oder eine Zelle leeren |
| `set_effect`, `clear_effect` | Einen Effekt mit seinen Standardwerten in einen Slot einer Ebene, einer Gruppe, eines Clips oder des Masters legen oder den Slot leeren |
| `set_blend_mode` | Den Mischmodus einer Ebene über seinen Namen setzen |

Der Endpunkt spricht JSON-RPC 2.0 mit den Methoden `initialize`, `ping`, `tools/list` und `tools/call` und beantwortet jede Anfrage mit einfachem JSON. Er sendet keinen Strom von Server-Ereignissen, ein Assistent, der sich nur mit Server-Sent Events verbindet, kann ihn also nicht nutzen. Trag im Assistenten die Adresse der Web-Oberfläche mit `/api/v1/mcp` am Ende ein und den Header `Authorization: Bearer` mit dem Token.

```
curl -X POST -H "Authorization: Bearer $TOKEN" -H "Content-Type: application/json" \
     -d '{"jsonrpc":"2.0","id":1,"method":"tools/list"}' http://127.0.0.1:9020/api/v1/mcp
```

> Warnung: Ein Assistent mit dem Token kann während einer Show Clips starten und stoppen. Gib ihm den Token nur, wenn du das willst, und lass die Web-Oberfläche auf dem eigenen Rechner oder hinter dem TLS-Proxy, der weiter unten beschrieben ist.

Drei Knöpfe unter Einstellungen, Steuerung, Web-Oberfläche richten es für dich ein:

| Knopf | Was er tut |
| --- | --- |
| Paket für Claude Desktop speichern | Schreibt NyrexVJ.mcpb in den Datenordner. Öffne die Datei mit Claude Desktop. Sie enthält dein Token, gib sie also nicht weiter |
| Befehl für Codex kopieren | Kopiert einen Befehl für Codex. Er braucht Node.js |
| Einstellungen für andere Apps kopieren | Kopiert einen Block mit Einstellungen für Apps, die ihre MCP-Server aus einer JSON-Datei lesen |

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
| `layers` | Die Ebenen der Show, wie in der REST-API |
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
- Das Token sind 256 zufällige Bits vom Betriebssystem, gespeichert in der Datei `api_token` im Datenordner und nicht in `settings.json`, und es wird nie ins Protokoll geschrieben. Es läuft nicht ab. Neues Token ersetzt es und meldet jede offene Seite ab.
- Wer das Token hat, kann alles, was die API kann, auch mitten in einer Show einen Look laden. Ein Programm, das als du läuft, kann die Token-Datei lesen.
- Eine Browserseite muss vom Server selbst kommen. Der Host-Header muss `localhost`, `127.x.x.x` oder `[::1]` mit dem richtigen Port sein (oder die IPv4-Adresse dieses Computers, wenn andere Geräte erlaubt sind), und ein Origin einer anderen Seite wird mit 403 abgelehnt, wenn du ihn nicht unter Erlaubte Web-Origins eingetragen hast. So kann eine Webseite in deinem Browser keine Knöpfe in deiner Show drücken.
- Eine Anfrage braucht auch von einem eingetragenen Origin ein gültiges Token. Eine eingetragene Seite kann alles, was das Token kann, trag also nur Seiten ein, die du selbst kontrollierst.
- Eine Adresse darf 40 Anfragen pro Sekunde senden (im Schub 80). Fünf falsche Token innerhalb einer Minute sperren diese Adresse für eine Minute. Es sind höchstens 32 Verbindungen und 8 pro Adresse offen, und ein Anfrage-Inhalt über 64 KiB wird abgelehnt.
- Der Server läuft auf einem zusätzlichen Thread mit Hintergrund-Priorität und berührt nie das Bild. Er liest einen Schnappschuss, den der Haupt-Thread macht, und gibt Befehle an eine Warteschlange. Ein hängender Haupt-Thread kann den Server nicht blockieren, und der Server kann das Bild nicht blockieren. Eine Anfrage, die länger als eine Sekunde wartet, wird mit 503 beantwortet.
- Es gibt keine Verschlüsselung. In einem gemeinsamen Netzwerk kann jemand das Token und alles, was gesendet wird, mitlesen.

## Fernzugriff hinter einem TLS-Proxy {#web-remote}

Die Web-Oberfläche hat keine eigene Verschlüsselung. Willst du sie aus der Ferne erreichen, nimm ein VPN oder einen SSH-Tunnel. Das ist der einfache Weg.

Willst du `https://`, setz auf demselben Computer einen Reverse-Proxy mit TLS davor:

- Lass Andere Geräte im Netzwerk erlauben aus, damit nur der Proxy das Programm erreicht.
- Der Proxy muss `Host: 127.0.0.1:<port>` senden.
- Der Proxy muss den Origin der Seite selbst prüfen und eine Seite von einer anderen Site ablehnen, bevor er den Origin umschreibt. Oder trag den Origin der Seite unter Erlaubte Web-Origins ein und lass den Proxy ihn unverändert weitergeben.
- Alle hinter dem Proxy sehen aus wie `127.0.0.1`. Wer falsche Tokens rät, sperrt alle für 60 Sekunden aus.
- Schreib den Authorization-Header nicht ins Protokoll, und pack das Token nicht in einen Link.

docs/API.md hat ein Beispiel für nginx und eins für Caddy. Sie wurden nach der Dokumentation der beiden Programme geschrieben und nie damit ausgeführt, prüf sie also, bevor du sie benutzt. Ein falsch eingerichteter Proxy kann das Programm unsicherer machen als ohne.

## Zusammenarbeit {#control-collab}

Mehrere Leute können ein Projekt von ihren eigenen Computern aus bearbeiten, siehe [Zusammenarbeit: gemeinsam an einem Projekt arbeiten](#sync/sync-collab). Der Port dafür ist nur offen, solange jemand eine Sitzung ausrichtet. Er steht unter Netzwerkzugriff, und mit TLS, das anfangs an ist, ist die Verbindung verschlüsselt. Ohne TLS gilt derselbe Rat wie für die Web-Oberfläche: ein Netzwerk, dem du vertraust, ein VPN oder ein SSH-Tunnel und kein weitergeleiteter Port am Router.

## Was aus Berichten draußen bleibt {#control-redact}

Die Protokolldatei, der Absturzbericht und der Text unter Details für Fehlerberichte im Wiederherstellungsfenster laufen durch einen Filter. Er verbirgt Einladungen (`nvjc1-...`), die Schlüssel, die NyrexVJ hält, das Token der Web-Oberfläche, Stream-Passwörter, Authorization-Header und Werte wie `password=`, `token=` oder `passphrase=` in einer Adresse oder Zeile. Er schreibt `[hidden]` an ihre Stelle.

- Der Filter arbeitet auf Text. Ein Geheimnis in einer Form, die er nicht kennt, zum Beispiel eine auf zwei Zeilen verteilte Einladung, käme durch.
- Die Kopier-Schaltflächen (Token kopieren, eine Einladung, der Schlüssel des Netzwerk-Syncs) kopieren genau den einen Wert, den du verlangt hast, und werden absichtlich nicht gefiltert.
- Passwörter und Passphrasen von Stream-Adressen stehen nicht in `settings.json`. Sie stehen im Klartext in `stream_secrets.json` im Datenordner. Das Token der Web-Oberfläche steht in `api_token`, und die Einladungen stehen in `collab_users.json`. Gib diese Dateien nicht weiter, und gib auch kein Backup des ganzen Datenordners weiter.

## Was nicht ausprobiert wurde {#control-tried}

Die meisten Wege wurden mit Programmen getestet, die für das echte Gerät einspringen: MIDI-Rückmeldung mit Pads, Gamepads, das Stream Deck, ein Lichtpult, TouchOSC, Unreal Engine und der Twitch-Chat. Probier dein eigenes Gerät mit deinen eigenen Zuordnungen zu Hause aus, bevor du es zu einem Event mitnimmst.

<!-- part: DJs und Events {#events} -->

# Checklisten: vor und während des Events {#event-checklists}

Listen zum Abhaken. Die ersten beiden sind für die Tage und die Stunde davor, die dritte ist für den Moment, in dem etwas schiefgeht. Druck die Seite aus oder lass sie auf dem Handy offen. Dazu passen: [Spickzettel](#cheat-sheet), [Wenn es ruckelt](#stutter), [Fehlersuche](#troubleshooting).

## Am Tag davor {#day-before}

- Aktualisier NyrexVJ, den Grafiktreiber, OBS und Windows heute und nicht morgen. Starte den PC danach einmal neu.
- Schalt unter Einstellungen, Updates das Häkchen Updates automatisch herunterladen aus oder wähl Stabile Releases. Dann ändert sich am Abend nichts.
- Spiel die ganze Show einmal mit laufendem Stream oder laufender Ausgabe durch.
- Speicher sie als Preset und exportier ein Show-Paket auf einen USB-Stick.
- Frag nach dem Ablauf, den Namen und Logos der DJs und den Startzeiten.
- Frag nach der Server-Adresse, dem Stream-Schlüssel und dem Link für Zuschauer. Teste den Link in der Welt.
- Teste das Licht: Alle 255 in der Welt, dann Aus.
- Lad das Headset und alles andere mit Akku, und pack ein zweites Kabel für den Controller ein.

## Vor dem Event {#before-event}

**Eine Stunde vorher**

- Starte den PC neu. Öffne nur, was du brauchst: NyrexVJ, OBS, die DJ-Programme, VRChat.
- Windows: Energieprofil auf beste Leistung, Ruhezustand aus, Benachrichtigungen aus mit Nicht stören.
- Schließ den Browser mit seinen vielen Reitern, die Launcher und alles, was sich selbst aktualisiert.
- Steck das Netzteil in den Laptop. Im Akkubetrieb wird die Grafikkarte langsamer.
- NyrexVJ: Lad die Show und öffne dann Zeitleiste, Check vor der Show....

**Was der Check ansieht**

| Er prüft | Wenn er meckert |
| --- | --- |
| Mediendateien | Verknüpf die fehlenden Dateien in der Medienverwaltung |
| Ausgaben | Öffne das Ausgabefenster oder wähl die richtige Anzeige |
| Audio-Eingang | Spiel Musik und wähl das Gerät neu |
| Timecode | Nur wichtig, wenn du ihn benutzt |
| Speicherplatz | Mach Platz, bevor du aufnimmst |
| Bildrate | Siehe [Wenn es ruckelt](#stutter) |

**Zehn Minuten vorher**

- Ton: Die Anzeigen bewegen sich mit dem DJ und stehen still, wenn du redest.
- Beat: einmal getippt, oder die Quelle der Clock zeigt Eingerastet.
- Bild: Eine ruhige Spalte läuft, Blackout ist aus, der Master-Pegel steht auf 1.
- Ausgabe: Das Bild ist in OBS, auf dem Projektor oder in der Welt. Jemand anders hat es bestätigt.
- Licht: Ein Makro bewegt die Lampen in der Welt.
- Controller: Die ersten vier Fader und Blackout gehen.
- Testmuster und Testbild sind aus, die Template-Ebene ist aus, die Notizen sind offen.
- Die Aufnahme läuft, falls du eine willst.
- Sperr die Oberfläche, wenn andere Leute am PC stehen: Zeitleiste, Oberfläche sperren....

## Während des Events {#during-event}

Schau alle paar Minuten auf vier Dinge: Bildrate, Audio-Anzeigen, verlorene Bilder in OBS und das Bild, wie es ein Gast sieht.

| Was passiert | Erster Griff | Danach |
| --- | --- | --- |
| Hässliches oder falsches Bild | Zahlentaste einer sicheren Spalte | In Ruhe nach dem Grund suchen |
| Bild schwarz | Einmal `B`, Master-Pegel hoch | [Das Bild ist schwarz](#troubleshooting/black-picture) |
| Bild steht | Eine andere Spalte starten | [Schwarze Ausgabe](#troubleshooting/black-output) |
| Es ruckelt | Oberste Ebene mit X stoppen, dann Ebenen-Auflösung auf Ausgewogen | [Wenn es ruckelt](#stutter/stutter-now) |
| Die Visuals reagieren nicht | Auf die Anzeigen sehen, Audiogerät neu wählen | [Es kommt kein Ton an](#troubleshooting/no-sound) |
| Der Beat ist daneben | Achtmal `Leertaste`, dann auf der Eins Takt beginnt hier | [Der Beat stimmt nicht](#troubleshooting/no-beat) |
| Stream in der Welt weg | In OBS nachsehen: Sendet es noch? Stream neu starten | [Der Stream erscheint nicht in VRChat](#troubleshooting/no-vrchat-stream) |
| Licht hängt oder ist falsch | Licht-Makro runter, Testmuster aus | [Das Licht stimmt nicht](#troubleshooting/light-wrong) |
| Controller tot | Mit Maus und Tasten weiterspielen | [Der Controller tut nichts](#troubleshooting/controller-dead) |
| NyrexVJ hat sich geschlossen | Starten, im Fenster Arbeit wiederherstellen die erste Zeile wählen, Auswahl wiederherstellen | [Das Programm ist abgestürzt](#troubleshooting/crash) |

> Tipp: Auf der Tanzfläche kennt niemand deinen Plan. Ein ruhiges Bild für eine Minute ist kein Fehler.

## Nach dem Event {#after-event}

1. Blende das Bild aus und zieh dann alle Lampen auf 0.
2. Beende die Aufnahme und warte, bis die Datei gespeichert ist.
3. Beende den Stream in OBS.
4. Speicher die Show mit dem Datum und schreib auf, was gefehlt hat.
5. Ist etwas abgestürzt, öffne Einstellungen, Fehlerbericht und erstell die Datei, solange du noch weißt, was passiert ist.

# Ein Abend mit mehreren DJs {#several-djs}

Mehrere DJs hintereinander heißt: andere Namen, andere Logos, andere Stile und Wechsel, die im richtigen Moment passieren müssen. Hier steht, wie du die Decks aufbaust, wie der Wechsel läuft und wie du den Plan im Blick behältst. Dazu passen: [Decks und Übergänge](#decks), [Showplan](#show-tools/show-schedule), [DJs aus der Ferne über einen Stream](#remote-djs).

## Das brauchst du {#djs-need}

- Den Ablauf mit den Startzeiten.
- Von jedem DJ den Namen, wie er ihn schreibt, ein Logo als PNG mit durchsichtigem Hintergrund und zwei Farben. Frag früh danach.
- Ein Wort zum Stil: hart, melodisch, Bass.

## Die Decks vorbereiten {#djs-decks}

1. Bau ein Deck, das dir gefällt, mit der Ebene für das Logo ganz oben.
2. Rechtsklick auf den Deck-Reiter, Umbenennen..., und gib ihm den Namen des ersten DJs.
3. Zieh sein Logo auf das NyrexVJ-Fenster. Es erscheint in der Bibliothek. Leg es auf die oberste Ebene.
4. Mach für die ersten Minuten einen Text-Clip mit dem Namen: Creator, Text und Partikel..., Als Clip speichern.
5. Stell im Clip-Fenster unter Farbe die zwei Farben des DJs ein. Die generierten Clips richten sich danach.
6. Rechtsklick auf das nächste Deck, Aktuelles Deck hierher kopieren, umbenennen, Logo, Namen und Farben ändern. Mach das für jeden DJ.
7. Leg ein Deck namens Wechsel an, mit einem neutralen Look und dem Logo des Events.
8. Für ein Logo, das den ganzen Abend zu sehen sein muss, zum Beispiel das des Clubs, nimm eine eigene Ebene und schalt in ihrem Menü Beim Deckwechsel behalten ein.

## Die Zeiten im Blick {#djs-plan}

1. Rechtsklick auf den ersten Spaltenkopf jedes Decks und trag eine Geplante Zeit ein, zum Beispiel 21:30.
2. Öffne Zeitleiste, Showplan.... Er zeigt die Uhr, die nächste geplante Spalte mit einem Countdown und wie spät du dran bist.
3. Schreib die Reihenfolge unter Zeitleiste, Show-Notizen... auf, mit dem letzten Track jedes DJs, wenn du ihn kennst.

## Der Wechsel {#djs-change}

1. Sprich etwa fünf Minuten vorher mit dem nächsten DJ: Fängt er mit einem Intro an, will er Schwarz?
2. Geh im letzten Track des alten DJs auf das Deck Wechsel oder lass das Bild ruhiger werden.
3. Wenn der neue DJ anfängt, drück `Bild ab` oder klick auf sein Deck. Die Decks blenden ineinander.
4. Tipp das Tempo neu. Der neue DJ spielt fast nie dieselben BPM.
5. Schau auf die Audio-Anzeigen. Ein neuer DJ ist oft lauter oder leiser. Ändere Verstärkung unter Einstellungen, Audio, wenn Pegel unten oder oben klebt.
6. Zeig den Namen eine oder zwei Minuten lang und nimm ihn dann weg.

> Tipp: Nimm jeden DJ in eine eigene Datei auf: Beende die Aufnahme beim Wechsel mit `Strg+Umschalt+R` und starte sie neu. Die Uhrzeit steht im Dateinamen.

## Das solltest du sehen {#djs-check}

- Jeder Deck-Reiter trägt einen Namen, und mit `Bild auf` und `Bild ab` gehst du sie in der Reihenfolge des Abends durch.
- Nach dem Wechsel sind Logo, Name und Farben die des neuen DJs.
- Der Showplan zeigt den nächsten DJ und die Minuten bis dahin.

## Wenn es nicht klappt {#djs-trouble}

| Was du siehst | Was du tust |
| --- | --- |
| Nach dem Wechsel steht das falsche Logo da | Eine Ebene hat Beim Deckwechsel behalten an. Nur die Ebene, die bleiben soll, darf das haben |
| Die Decks haben die falsche Reihenfolge | Verschieb sie mit Nach links und Nach rechts im Menü des Deck-Reiters |
| Das neue Deck fängt schwarz an | Darin läuft noch kein Clip. Drück die Taste einer Spalte oder schalt in den Ebenenmenüs Ersten Clip beim Laden starten ein |
| Der Wechsel ist zu hart oder zu lang | Typ und Länge im Fenster Trigger, zum Beispiel Ausblenden mit 8 Beats |

# DJs aus der Ferne über einen Stream {#remote-djs}

Der DJ spielt zu Hause, du machst bei dir das Bild, und die Gäste sind in VRChat. Dafür muss der Ton des DJs zuerst zu dir kommen, und Bild und Ton gehen dann zusammen raus. Hier steht der Aufbau. Dazu passen: [In eine VRChat-Welt streamen](#stream-to-vrchat), [Netzwerk-Streams: RTSP, SRT und UDP](#live-sources/network-streams), [Ein Abend mit mehreren DJs](#several-djs).

## Wie alles zusammenhängt {#remote-idea}

1. Der DJ sendet seinen Ton, mit oder ohne Kamera, an einen Server.
2. Du empfängst diesen Stream. NyrexVJ hört den Ton und zeigt die Kamera, wenn du willst.
3. Du sendest das Bild und den Ton des DJs als einen Stream in die Welt.

Weil Bild und Ton zusammen rausgehen, passen sie, egal wie lang der Weg vom DJ zu dir ist. Sendet der DJ direkt in die Welt und du nur ein Bild, laufen beide um mehrere Sekunden auseinander.

> Hinweis: Link, Pro DJ Link, MIDI-Clock und StageLinq gehen nur innerhalb eines Netzwerks. Über das Internet bekommst du vom DJ kein Tempo. Nimm den Ton.

## Das brauchst du {#remote-need}

- Einen Server, der den Stream des DJs annimmt, zum Beispiel deinen Streaming-Dienst mit einem zweiten Schlüssel oder einen eigenen MediaMTX.
- Für den DJ: OBS, 48 kHz, Stereo, 192 kbit/s oder mehr, dazu den Server mit seinem Schlüssel. Schick ihm die Werte als Text und nicht als Bild.
- Für dich: den Link für Zuschauer dieses Streams.
- Einen zweiten Weg zum Reden, zum Beispiel einen Voicechat mit eigenem Ausgabegerät, siehe [Nur den Ton eines Programms](#one-program-sound).

## Den Ton holen {#remote-sound}

1. Öffne den Stream des DJs in einem Player auf deinem PC, zum Beispiel in VLC oder als Medienquelle in OBS.
2. Lass diesen Player auf ein eigenes Gerät spielen, am besten auf ein virtuelles Kabel, siehe [Nur den Ton eines Programms](#one-program-sound/oneprog-cable).
3. Wähl in NyrexVJ dieses Gerät unter Systemaudio.
4. Stell unter Einstellungen, Audio Beat-Verfolgung auf Verbessert und schalt BPM mit Audio synchronisieren ein. Springt das Tempo, tipp es lieber von Hand.

## Die Kamera des DJs zeigen {#remote-picture}

1. Leg den Clip Stream Input 1 in eine Zelle und wähl sie aus.
2. Hak im Clip-Fenster Netzwerk-Stream-Eingänge erlauben an.
3. Tipp die Adresse ein und drück `Eingabe`: `rtsp://server:8554/name` oder `srt://server:9000`. Schreib `rtsp://`, die Form `rtspt://` ist nur für VRChat.
4. Wähl das Profil Weich für eine Verbindung über das Internet.
5. Starte die Zelle. Das Clip-Fenster zeigt den Zustand Live mit Größe und Bildrate.

Sendet der DJ an einen Dienst, der nur Weblinks hat, öffne seinen Stream in OBS und hol das Bild per Spout oder NDI nach NyrexVJ.

> Tipp: Ein Kamerabild sieht mit einem Effekt besser aus, zum Beispiel mit Duotone in den Farben des Abends. Das versteckt auch eine schwache Kamera.

## Rausschicken {#remote-out}

1. Nimm in OBS das Bild von NyrexVJ per Spout und den Ton des DJs aus demselben Player, den NyrexVJ hört.
2. Schalt im Mixer von OBS alles andere stumm.
3. Mach weiter wie unter [In eine VRChat-Welt streamen](#stream-to-vrchat).

## Der Wechsel zum nächsten DJ {#remote-change}

- Gib jedem DJ einen eigenen Stream-Namen oder Schlüssel. Dann kann sich der nächste verbinden und testen, während der erste noch spielt.
- Hör dir seinen Ton zehn Minuten vorher über Kopfhörer an, ohne ihn rauszuschicken.
- Starte beim Wechsel zuerst den Player des neuen Streams, blende über und schließ dann den alten.
- Halt einen eigenen Track bereit, falls eine Verbindung abbricht.

## Wenn es nicht klappt {#remote-trouble}

| Was du siehst | Was du tust |
| --- | --- |
| Stream Input bleibt auf Verbinde | Teste die Adresse in VLC. Prüf Port und Firewall des Servers |
| Die Adresse wird abgelehnt | NyrexVJ nimmt nur `rtsp://`, `srt://` und `udp://` |
| Bild und Ton passen nicht zusammen | Beide müssen aus demselben Stream kommen. Nimmst du die Kamera in NyrexVJ und den Ton aus einem Player, ist der Player später oder früher dran. Stell in OBS beim Ton einen Synchronisationsversatz ein |
| Die Kamera ruckelt | Profil Weich. Bitte den DJ um 30 Bilder pro Sekunde und eine kleinere Bitrate |
| Die Visuals reagieren auf deinen Voicechat | Siehe [Nur den Ton eines Programms](#one-program-sound) |
| Die Verbindung zum DJ ist weg | Das letzte Bild bleibt stehen. Wechsel die Spalte, starte deinen eigenen Track, ruf ihn an |

# Ein Reserve-PC für den Abend {#backup-pc}

Fällt ein PC aus, ist das Bild weg. Mit einem zweiten PC gibt es drei Stufen der Sicherheit, vom USB-Stick bis zum PC, der von allein übernimmt. Nimm die, die zum Abend passt. Die technische Seite steht unter [Hot-Standby](#sync/sync-failover). Dazu passen: [Checklisten: vor und während des Events](#event-checklists), [Show auf einen anderen PC bringen](#move-show).

## Welche Stufe {#backup-which}

| Stufe | Was sie braucht | Wie lange das Bild weg ist |
| --- | --- | --- |
| Ein zweiter PC mit der Show, aus oder im Leerlauf | Ein Show-Paket, zehn Minuten Vorbereitung | Ein paar Minuten |
| Ein zweiter PC, der mitspielt, Netzwerk-Sync | Beide PCs in einem Netzwerk, dieselben Dateien | Ein paar Sekunden, du schaltest von Hand um |
| Hot-Standby | Dasselbe, dazu beide Bildwege an einem Umschalter oder als zwei Quellen in OBS | Etwa fünf Sekunden, von allein, wenn du es erlaubst |

## Das brauchst du {#backup-need}

- Zwei PCs mit derselben Version von NyrexVJ und derselben Show, siehe [Show auf einen anderen PC bringen](#move-show).
- Ein Netzwerk mit Kabel. WLAN geht, ist aber das schwächste Glied der Kette.
- Einen Weg, das Bild umzuschalten: einen Videoumschalter vor dem Projektor oder zwei Quellen in OBS.

## Den zweiten PC mitspielen lassen {#backup-sync}

1. Öffne auf dem Haupt-PC Einstellungen, Sync, Netzwerk-Sync und stell Rolle auf Master. Hak Andere PCs im Netzwerk zulassen an. Drück Schlüssel kopieren.
2. Erlaub den UDP-Port 9030 in der Firewall des Haupt-PCs.
3. Stell auf dem zweiten PC Rolle auf Follower, tipp die Adresse des Haupt-PCs ein, füg den Schlüssel ein und drück Diesen Schlüssel benutzen.
4. Vergleich den Prüfcode des Schlüssels auf beiden. Er muss gleich sein.
5. Warte auf Synchron. Starte auf dem Haupt-PC einen Clip: Der zweite muss ihn auch spielen.
6. Lies auf dem zweiten PC die Liste der Unterschiede. Ein Clip, den es dort nicht gibt, läuft nicht.

## Hot-Standby einschalten {#backup-standby}

1. Öffne auf beiden PCs Ausgabe, Hot-Standby... und hak Hot-Standby verwenden an.
2. Öffne auf beiden PCs die Ausgabe. Der zweite hält sein Bild schwarz.
3. Schau auf dem zweiten PC auf die Tabelle Bereitschaft dieses PCs, bis dort Bereit steht.
4. Entscheide, wer umschaltet. Von Hand: Übernehmen... auf dem zweiten PC. Von allein: Automatisch übernehmen, wenn der Primär-PC verloren geht anhaken.
5. Prob es: Schließ NyrexVJ auf dem Haupt-PC und übernimm. Stell dann den Umschalter oder die Quelle in OBS um.

> Warnung: NyrexVJ schaltet weder das Kabel noch den Projektor noch OBS um. Jemand muss das Bild auf den zweiten PC legen. Übt das einmal, bevor es losgeht.

## Das solltest du sehen {#backup-check}

- Der zweite PC zeigt Synchron und Bereit, und sein Bild an der Ausgabe ist schwarz.
- Nach einer Übernahme kommt sein Bild innerhalb weniger Sekunden, und der Beat läuft weiter.
- Kommt der Haupt-PC zurück, ist er der Standby und bleibt schwarz.

## Wenn es nicht klappt {#backup-trouble}

| Was du siehst | Was du tust |
| --- | --- |
| Das Verbinden hört nicht auf | Prüf Adresse, Port und Firewall. Beide PCs müssen im selben Netzwerk sein |
| Nur Takt (andere Version) | Die Versionen sind verschieden. Bring beide auf denselben Stand |
| Nicht bereit, Clips fehlen | Importier das Show-Paket auf dem zweiten PC |
| Beide PCs zeigen ein Bild | Das Netzwerk zwischen ihnen ist weg. Der Umschalter entscheidet, was das Publikum sieht |
| Der Controller tut nach der Übernahme nichts | Steck ihn an den zweiten PC. MIDI wandert nicht von allein mit |

# Show-Sync und Timecode {#sync}

Sync hält NyrexVJ im Takt mit etwas anderem: mit dem DJ-Programm, den Playern im Booth, einem Timecode, einem zweiten PC. Dieses Kapitel behandelt jede Quelle für Beat und Tempo, mehrere PCs in einer Show, einen Reserve-PC, die Arbeit zu mehreren an einem Projekt und die Cue-Liste. Dazu passen: [Ein Reserve-PC für den Abend](#backup-pc), [DJs aus der Ferne über einen Stream](#remote-djs), [Die Show-Zeitleiste](#timeline).

| Du willst | Dann geh zu |
| --- | --- |
| Den Beat von einem DJ-Player oder DJ-Programm | [Quellen und Priorität](#sync/sync-sources) |
| Dasselbe Tempo wie Ableton, Rekordbox oder ein anderes Link-Programm | [Die Link-Brücke](#sync/link-bridge) |
| Zwei PCs, die dasselbe zeigen | [Netzwerk-Sync](#sync/sync-network) |
| Einen PC, der übernimmt, wenn der erste ausfällt | [Ein Reserve-PC für den Abend](#backup-pc) |
| Mit Freunden an einer Show arbeiten | [Zusammenarbeit](#sync/sync-collab) |
| Clips zu festen Zeiten eines Timecodes | [Die Cue-Liste](#sync/cues) |

## Eine Beat-Uhr {#sync-clock}

Eine einzige Beat-Uhr treibt alles an, was dem Beat folgt. Unter Einstellungen, Sync wählst du, woher sie ihren Beat bekommt.

1. Öffne Einstellungen, Sync. Lass die Clock-Quelle auf Automatisch, oder wähl eine feste Quelle.
2. Schau auf den Zustand. Eingerastet heißt, dass die Uhr mit der Quelle läuft.
3. Schau aufs Bild und hör hin. Ist das Bild etwas zu früh oder zu spät, stell die Latenz ein, von minus 500 bis plus 500 ms. Positive Werte schieben den Beat nach vorn.

Automatisch nimmt die beste Quelle, die da ist, und geht zur nächsten, wenn sie verschwindet. Kleine Fehler gleicht die Uhr nach und nach aus, das Bild ruckelt also nicht.

![Die Seite Sync in den Einstellungen](settings-sync.webp)

## Quellen und Priorität {#sync-sources}

Automatisch geht diese Tabelle von oben nach unten durch und nimmt die erste Quelle, die da ist. Die Seite zeigt bei jeder Vorhanden oder Nicht vorhanden.

| Priorität | Quelle | Gilt als vorhanden, solange | Liefert |
| --- | --- | --- | --- |
| 1 | Netzwerk | die Uhr des Masters lebt | Tempo, Beat, Sprünge |
| 2 | Pro DJ Link | in den letzten 2 Sekunden ein Beat-Paket ankam | Tempo, Schlag im Takt, Phase |
| 3 | Mixxx | das Skript antwortet und das gewählte Deck spielt | Tempo, Position im Schlag |
| 4 | Timecode | in der letzten halben Sekunde eine Timecode-Position ankam | Position, also Phase und Takt |
| 5 | Plugin-Sync | das gewählte Plugin ein Tempo meldet | was das Plugin zu haben behauptet |
| 6 | Ableton Link | mindestens ein anderes Programm verbunden ist | Tempo, Position im Takt |
| 7 | MIDI-Clock | in der letzten Sekunde ein Clock-Tick ankam | Tempo, Phase nach einem Start |
| 8 | Audio | das Audio läuft und BPM mit Audio synchronisieren an ist, oder Audio die gewählte Quelle ist | Tempo und einen Schubs zum Beat hin |
| 9 | Manuell | immer | Tap-Tempo, das BPM-Feld, Neu sync |

| Zustand | Bedeutung |
| --- | --- |
| Freilaufend | Keine Quelle ist da, nur die Uhr von Hand läuft |
| Suche | Eine feste Quelle ist gewählt und wurde noch nie gesehen |
| Erfasse | Eine Quelle ist da, aber die Uhr sitzt noch nicht darauf |
| Eingerastet | Die Uhr läuft mit der Quelle |
| Verloren | Eine feste Quelle war da und ist weg |

- Die Uhr nimmt Tempos von 40 bis 240 BPM. Dem Tempo einer Quelle außerhalb davon wird nicht gefolgt.
- Quellen, die die Position im Takt kennen, setzen auch den Taktanfang. Schalt Am Taktanfang ausrichten aus, um nur Tempo und Beat zu folgen.
- Die Uhr springt nur, wenn eine Quelle meldet, dass ihre Position gesprungen ist, zum Beispiel bei einem Start oder einem Timecode-Sprung.

## Timecode {#timecode}

Ein Timecode ist eine Uhr, die mit der Show läuft, zum Beispiel aus einem Player oder einer DAW. Er bewegt die Beat-Uhr, die Cue-Liste, die Show-Zeitleiste und die beiden Quellen TC-Sekunde und TC-Minute.

| Art | Wie er ankommt |
| --- | --- |
| LTC | Als Ton an einem eigenen Audio-Eingang. Nimm einen Line-Eingang, auf dem nur der Timecode liegt |
| MTC | Über MIDI, auf dem Gerät, das du auf der Seite Steuerung gewählt hast |

Laufen beide, wird LTC benutzt.

## Timecode einrichten {#timecode-setup}

1. Öffne Einstellungen, Sync, Timecode. Wähl für LTC das Gerät unter LTC-Eingang. Für MTC wähl das MIDI-Gerät auf der Seite Steuerung.
2. Starte den Timecode. Die Seite zeigt Signal erkannt und die Position.
3. Stell die BPM des Songs ein und lass sie fest. Die Uhr rechnet Sekunden in Beats um, ein Tempowechsel mitten in der Show würde also jede spätere Position verschieben.

- Gelesen werden 24, 25, 29,97 Drop Frame und 30 Bilder pro Sekunde. 29,97 ohne Drop Frame erscheint als 30 und driftet um 0,1 Prozent. LTC, das rückwärts läuft, geht nicht.
- Verschwindet das Audiogerät, während LTC läuft, stell den Eingang auf Aus und wieder auf das Gerät.

## MIDI-Clock {#midi-clock}

Viele DJ-Programme, Drumcomputer und DAWs können MIDI-Clock senden.

1. Lass das andere Programm MIDI-Clock an einen Port senden, den dieser Computer hört.
2. Wähl dieses MIDI-Gerät auf der Seite Steuerung der Einstellungen.
3. Starte das andere Programm. Die Seite Sync zeigt, dass die Clock ankommt.

NyrexVJ folgt dem Tempo und nach einem Start oder Continue auch der Position im Takt. Schaltest du es ein, während die Musik schon läuft, sagt die Seite Unbekannt, nur Tempo. Stopp und starte dann den Sender einmal, oder drück Neu sync auf dem ersten Schlag eines Takts.

## Pro DJ Link {#prodjlink}

Player wie CDJs sprechen über Pro DJ Link miteinander. NyrexVJ kann ihre Beats mithören.

1. Häng den PC in dasselbe Netzwerk wie die Player.
2. Hak unter Einstellungen, Sync Auf Pro-DJ-Link-Beats hören an.
3. Lass Player folgen auf Automatisch, oder wähl den Player. Die Seite zeigt die Player, die sie hört, das Tempo und den Schlag im Takt.

NyrexVJ hört nur auf UDP-Port 50001 zu und meldet sich nie an, es stört die Player also nicht. Es bekommt die Beats, nicht den Titel und nicht, welcher Player der Master ist. Kommt nichts an, sperrt wahrscheinlich die Firewall den Port, oder der PC sitzt hinter einem Router.

## StageLinq {#stagelinq}

Hak Auf StageLinq-Geräte hören an, um zu sehen, welche Denon-DJ-Geräte in deinem Netzwerk sind, mit Name, Version und Adresse. Das ist nur eine Liste. Einen Beat bekommt NyrexVJ daraus **nicht**, nimm für das Tempo von Denon-Geräten also MIDI-Clock oder die Audio-Analyse. Es hört auf UDP-Port 51337 und sendet nichts.

## Ableton Link {#ableton-link}

Ableton Link hält Tempo und Beat zwischen Programmen im selben Netzwerk im Takt. Die offiziellen Downloads von NyrexVJ enthalten das Link-SDK nicht, weil seine Lizenz (GPL) nicht passt. Sie benutzen deshalb ein kleines Hilfsprogramm, siehe [Die Link-Brücke](#sync/link-bridge). Die Einstellungen sind bei beiden Wegen gleich.

| Einstellung | Was sie macht |
| --- | --- |
| Ableton Link folgen | Tritt der Link-Sitzung deines Netzwerks bei. Link gilt als Quelle, solange mindestens ein anderes Programm verbunden ist |
| Schläge pro Takt | Die Länge des Takts in der Sitzung. Stell dieselbe Zahl ein wie im anderen Programm, meist 4 |
| Mein Tempo an Link senden | Teilt dein Tempo, wenn du es änderst. Anfangs aus. Für einen PC, der das Tempo vorgibt, nimm eine feste Clock-Quelle, nicht Automatisch |
| Play und Pause teilen | Verbindet Abspielen und Pause mit Start und Stopp der anderen Programme. Anfangs aus |
| Halbes und doppeltes Tempo | Die Beat-Uhr läuft von 40 bis 240 BPM. Automatisch folgt einer langsameren oder schnelleren Sitzung mit doppeltem oder halbem Tempo. Halbes Tempo und Doppeltes Tempo tun das immer, zum Beispiel 174 BPM mit 87. Aus übergeht so eine Sitzung |

Die Seite zeigt, ob die Uhr folgt (Eingerastet), das Tempo der Sitzung und wie viele Programme verbunden sind.

Wird ein anderes Programm nicht gefunden, prüf, ob beide PCs im selben Netzwerk sind, ob die Firewall UDP durchlässt und ob das WLAN Multicast sperrt.

Willst du NyrexVJ selbst mit Link bauen, klon das SDK (`git clone --recurse-submodules https://github.com/Ableton/link`) und konfigurier mit `-DNYREXVJ_ABLETON_LINK=ON -DNYREXVJ_ABLETON_LINK_DIR=<der Ordner>`. Ein so gebautes Programm steht unter der GPL.

## Die Link-Brücke {#link-bridge}

Die Link-Brücke ist ein kleines eigenes Programm, das für NyrexVJ der Link-Sitzung beitritt. Sie hat ihre eigene Lizenz (GPL) und ihr eigenes Repository, https://github.com/MarlonXDev/nyrexvj-link-bridge.

### Installieren {#link-bridge-install}

1. Öffne Einstellungen, Sync, Ableton Link und drück Ableton Link installieren....
2. Lies die Lizenz, hak Ich akzeptiere die GNU GPL v2 oder später für die Link-Brücke an und drück Akzeptieren und installieren. NyrexVJ lädt etwa 220 KB herunter und prüft die Datei gegen eine feste Prüfsumme.
3. Ableton Link benutzen ist jetzt an. Lass die Clock-Quelle auf Automatisch, oder wähl Plugin-Sync.
4. Starte das andere Link-Programm. Die Seite zeigt die Teilnehmer und das Tempo.

### Gut zu wissen {#link-bridge-notes}

- Die Brücke startet und stoppt mit NyrexVJ. Nimm den Haken bei Ableton Link benutzen weg, um sie zu stoppen, Link-Brücke entfernen löscht sie.
- Anfangs hört sie nur zu. Mein Tempo an das Plugin senden und Play und Pause teilen unter Plugin-Sync lassen NyrexVJ die Sitzung ändern.
- Sie spricht mit NyrexVJ nur auf `127.0.0.1` Port 20812, bei jedem Start mit einem neuen geheimen Token (Zugriffsprüfung: An).
- Link-Brücke aktualisieren... installiert die Version, für die dieses NyrexVJ gemacht wurde. Nach einer neueren Link-Brücke suchen fragt GitHub und bietet nur signierte Versionen an, die passen. Stoppt eine neue dreimal hintereinander, geht NyrexVJ auf die alte zurück.
- Es gibt eine Brücke für Windows, Linux und macOS. Die Startoptionen `--port`, `--quantum`, `--tempo`, `--allow-tempo` und `--start-stop` stehen in ihrer README.

> Hinweis: Die Brücke wurde unter Linux mit einem echten Link-Teilnehmer ausprobiert. Unter Windows und macOS wurde sie automatisch gebaut und getestet, nicht mit Ableton Live. Prüf sie vor dem Event mit deinem DJ-Programm.

## Mixxx {#mixxx}

Mixxx ist ein kostenloses DJ-Programm. NyrexVJ kann dem Tempo und dem Beat seiner Decks folgen, über ein kleines Skript in Mixxx (ab 2.4) und einen virtuellen MIDI-Port.

1. Kopier `NyrexVJ-Bridge.midi.xml` und `NyrexVJ-Bridge-scripts.js` aus dem Ordner Mixxx des NyrexVJ-Downloads in den Ordner controllers von Mixxx: `%LOCALAPPDATA%\Mixxx\controllers` unter Windows, `~/.mixxx/controllers` unter Linux, `~/Library/Application Support/Mixxx/controllers` unter macOS.
2. Leg einen virtuellen MIDI-Port an. Unter Windows nimm ein kostenloses Programm wie loopMIDI, unter Linux den Port `Midi Through`. Nimm nicht den Port deines DJ-Controllers.
3. Öffne in Mixxx Preferences, Controllers, wähl den virtuellen Port, nimm die Zuordnung NyrexVJ Bridge und hak Enabled an.
4. Öffne in NyrexVJ Einstellungen, Sync, hak Mixxx folgen an und wähl unter MIDI-Port denselben Port.
5. Wähl das Deck. Automatisch folgt dem Deck, das am lautesten ist.
6. Spiel in Mixxx einen Track. Die Seite wechselt von Warte auf Mixxx zu Folgt.

- Mixxx liefert nur den Beat, nicht den Takt. Drück Neu sync auf dem ersten Schlag eines Takts.
- Der Ton verlässt Mixxx etwas nach der Position, die es meldet. Stell die Latenz ein, bis das Bild auf dem Beat sitzt.
- Mixxx-Crossfader, Mixxx spielt und Mixxx-Cue können Quellen eines Slots sein, solange Mixxx folgen an ist. NyrexVJ schickt nichts an Mixxx, und Mixxx gibt keinen Titel her.

## Wenn Mixxx sich nicht verbindet {#mixxx-help}

Der Mixxx-Block der Seite zeigt eine Zeile mit einem Rat, wenn er erkennt, was fehlt.

| Was du siehst | Was du tust |
| --- | --- |
| Der Port lässt sich nicht öffnen | Prüf, ob es den Port noch gibt und ob ihn kein anderes Programm offen hat, oder wähl einen anderen |
| Der Port ist offen, aber es kommt nichts an | Öffne in Mixxx Preferences, Controllers und prüf, ob NyrexVJ Bridge auf diesem Port eingeschaltet ist |
| MIDI kommt an, aber keins vom Skript | Ein anderes Gerät benutzt diesen Port. Wähl den, an den die Zuordnung sendet |
| Falsche Skriptversion | Kopier die beiden Dateien dieses NyrexVJ noch einmal und lad den Controller in Mixxx neu |
| Verloren, neuer Versuch | Mixxx wurde geschlossen oder der Controller ausgeschaltet. NyrexVJ versucht es weiter |
| Ein Deck fehlt | Lad den Controller in Mixxx neu, wenn du die Zahl der Decks geändert hast |
| Verbunden, kein Deck spielt | Lad einen Track und starte ihn |
| Ein Deck spielt, hat aber kein brauchbares Tempo | Der Track hat kein Beatgrid. Analysier ihn zuerst in Mixxx |

Mixxx-Diagnose zeigt die Nachrichten und Zeiten, und Diagnose kopieren kopiert sie für einen Fehlerbericht. Der Text enthält den Namen deines MIDI-Ports.

## Plugin-Sync {#plugin-sync}

Ein Plugin der Kategorie sync.provider kann der Beat-Uhr Tempo, Beat-Position und Abspielzustand eines anderen Programms oder Geräts geben. So arbeitet auch die Link-Brücke.

1. Schalt das Plugin unter Einstellungen, Plugins ein, siehe [Plugins](#plugins).
2. Wähl seine Quelle unter Einstellungen, Sync, Plugin-Sync, bei Sync-Anbieter.
3. Lass die Clock-Quelle auf Automatisch, oder wähl Plugin-Sync.

- Die Quelle zählt nur, solange das Plugin ein Tempo und mindestens einen anderen Teilnehmer meldet.
- Mein Tempo an das Plugin senden und Play und Pause teilen sind anfangs aus und gehen nur, wenn das Plugin sie unterstützt.
- Antwortet das Plugin nicht mehr, zeigt die Seite Keine Antwort, und die Uhr geht ohne Sprung zur nächsten Quelle. Ein Plugin, das in seinem eigenen Prozess abstürzt, wird neu gestartet, höchstens 3-mal pro Minute.

## Netzwerk-Sync: mehrere PCs {#sync-network}

Zwei oder mehr PCs mit NyrexVJ können einem Master folgen: Beat, Tempo, Abspielen und Pause, Timecode, Pegel, Farben, Effekte, Makros, Blackout, das Deck und der Clip, der auf jeder Ebene läuft. Nimm es für eine zweite Ausgabe, für einen Computer, der eine schwere Ebene trägt, oder als Reserve. Ein Master bedient bis zu 8 Follower.

### Einrichten {#sync-network-setup}

1. **Auf dem Master** öffne Einstellungen, Sync, Netzwerk-Sync und wähl die Rolle Master. Hak Andere PCs im Netzwerk zulassen an und drück Schlüssel kopieren.
2. Gib den UDP-Port 9030 in der Firewall des Masters frei.
3. **Auf jedem Follower** wähl die Rolle Follower, tipp die IPv4-Adresse des Masters ein, zum Beispiel `192.168.1.20`, füg den Schlüssel ein und drück Diesen Schlüssel benutzen.
4. Vergleich auf beiden den Prüfcode des Schlüssels. Er ist kurz, du kannst ihn laut vorlesen, und er muss auf jedem PC gleich sein.
5. Wart auf Synchron. Starte auf dem Master einen Clip, die Follower müssen ihn auch spielen.

Reglern folgen, Decks und Clips folgen und Takt, Tempo und Timecode folgen bestimmen, was ein Follower übernimmt. Solange er den Reglern folgt, pausieren seine eigene Zeitleiste und Cue-Liste.

### Dieselben Dateien auf jedem PC {#sync-network-files}

Der Sync schickt keine Mediendateien, nur Namen. Ein Follower listet auf, was anders ist: ein Clip, den nur der Master hat, eine Zelle mit einem anderen Clip, ein Deck, das nicht benutzt wird. Ein Clip mit anderem Namen wird nicht gestartet, ein falsches Bild läuft also nie aus Versehen.

- Der sichere Weg ist ein [Show-Paket](#presets/show-packages) auf jedem PC.
- Oder drück Fehlende Medien holen unter Fehlende Medien vom Master. Dafür muss auf dem Master die Web-Oberfläche an und fürs Netzwerk offen sein.

### Wenn die Verbindung abbricht {#sync-network-lost}

Der Follower sagt Master verloren, letzter Zustand wird gehalten. Er behält die letzten Werte und das Tempo und verbindet sich von selbst neu. Passen die beiden Versionen nicht zusammen, zeigt er Nur Takt (andere Version) und folgt allein dem Beat.

> Warnung: Der Netzwerk-Sync ist signiert, aber nicht verschlüsselt. Ohne Schlüssel kommt niemand hinein, aber jemand in deinem Netzwerk kann mitlesen. Zeig den Schlüssel nicht in einem Stream. Neuer Schlüssel trennt jeden Follower, bis er den neuen hat.

Jeder PC zeichnet in seinem eigenen Takt, zwei Ausgaben können also um etwa ein Bild abweichen. Getestet wurde auf einem Computer und mit simulierten Netzwerken, prob also mit deinen eigenen PCs.

## Netzwerk-Sync im Detail {#sync-network-details}

Das hier ist für alle, die wissen wollen, was über das Kabel geht.

- **Pakete.** UDP-Datagramme mit höchstens 1200 Byte, jedes mit einer HMAC-SHA256-Signatur aus dem Schlüssel. Ein Paket mit falscher Signatur bekommt keine Antwort.
- **Was wann gesendet wird.** Änderungen höchstens 30-mal pro Sekunde, der ganze Zustand alle 5 Sekunden und auf Nachfrage, die Uhr alle 0,1 Sekunden und die Namen der Decks und Clips alle 5 Sekunden.
- **Der Zustand.** 150 Steuerungen (Master, Ebenen, Farben, Effekte, Makros und Blackout), das Deck und für jede Ebene die laufende Spalte. Auslöser und das Tempo-Feld gehören nicht dazu.
- **Die Uhr.** Der Follower fragt einmal pro Sekunde nach und rechnet den Versatz aus den schnellsten Antworten.
- **Ein verlorener Master.** Nach 3 Sekunden ohne Pakete gilt er als verloren, und der Follower versucht es alle 0,5 bis 5 Sekunden neu.
- **Der Schlüssel** liegt in der Datei `netsync_key` im Datenordner. Er steht nicht in Einstellungen, Presets, Paketen oder im Protokoll.
- **Datenmenge.** Etwa 1 bis 3 kB pro Sekunde für jeden Follower.

## Wie gut die Uhren halten {#sync-drift}

Zwei Computer laufen nie auf genau derselben Uhr. In simulierten Läufen von zehn Minuten blieb der Beat des Followers nah am Master:

| Fall | Mittlerer Fehler | Größter Fehler |
| --- | --- | --- |
| Keine Drift, beide mit 60 Bildern pro Sekunde | 1,0 ms | 2,9 ms |
| Uhr des Followers 200 ppm zu schnell | 3,4 ms | 8,2 ms |
| Follower mit 30 Bildern pro Sekunde, 80 ppm zu schnell | 5,6 ms | 12,5 ms |
| WLAN: 2 bis 40 ms Verzögerung, 5 Prozent Verlust | 3,6 ms | 8,9 ms |
| Schlechtes Netz: 5 bis 120 ms Verzögerung, 10 Prozent Verlust | 4,4 ms | 14,3 ms |

Zwei Programme auf einem Computer lagen im Mittel 2 bis 17 ms auseinander. Echte Computer in einem echten Netzwerk wurden nicht gemessen. Wie das geht, steht unter [Das Messprotokoll](#sync/measurements).

## Hot-Standby: ein Reserve-PC, der übernimmt {#sync-failover}

Hot-Standby nutzt zwei PCs für eine Show. Der **Primär-PC** fährt die Show. Der **Standby** folgt ihm über den Netzwerk-Sync und hält sein Bild schwarz. Fällt der Primär-PC aus, gibt der Standby sein Bild frei und wird zum Master. Alle Schritte vom Kabel bis zur Probe stehen unter [Ein Reserve-PC für den Abend](#backup-pc).

| Einstellung unter Ausgabe, Hot-Standby... | Was sie macht |
| --- | --- |
| Hot-Standby verwenden | Hak es auf beiden PCs an. Der Netzwerk-Sync muss schon laufen |
| Ausgänge des Standby schwarz halten | Anfangs an |
| Der Primär-PC gilt als verloren nach (Sekunden) | 3 bis 60, anfangs 5 |
| Automatisch übernehmen, wenn der Primär-PC verloren geht | Anfangs aus |
| Port als Leader | 0 heißt Port des Primär-PCs, richtig für zwei PCs |

### Von Hand oder von selbst {#sync-failover-how}

**Von Hand** drückst du auf dem Standby Übernehmen... und dann Jetzt übernehmen. Antwortet der Primär-PC noch, sagt das Fenster es, weil dann kurz beide PCs ein Bild senden können.

**Von selbst** übernimmt der Standby nur, wenn er vorher zehn Sekunden bereit war, der Primär-PC so lange nicht antwortet wie eingestellt und nicht mit Absicht geschlossen wurde, und wenn auf dem Standby alles in Ordnung ist. Das passiert einmal. Erneut scharf schalten macht ihn für ein weiteres Mal bereit.

Kommt der alte Primär-PC zurück, tritt er zurück und wird zum neuen Standby, mit schwarzem Bild.

> Warnung: NyrexVJ schaltet **keine** Projektoren, Videokabel oder Streams um. Ein Bildmischer vor den Projektoren oder eine Quelle in OBS muss auf den Standby wechseln. Ohne das sieht das Publikum von der Übernahme nichts. Er entscheidet auch, welches Bild gilt, wenn das Netzwerk zwischen den PCs getrennt ist und beide glauben, dass sie führen.

Es gehen nur zwei PCs. Eine Übernahme öffnet keine Ausgabefenster, startet weder NDI noch Spout noch eine Aufnahme und nimmt deinen MIDI-Controller, OSC und die Web-Oberfläche nicht mit auf den anderen PC.

## Hot-Standby: die Prüfungen und die Zahlen {#sync-failover-numbers}

Die Tabelle Bereitschaft dieses PCs hat elf Prüfungen. Eine, die durchfällt, macht den Standby Nicht bereit und sperrt die automatische Übernahme.

| Prüfung | Fällt durch, wenn | Warnt, wenn |
| --- | --- | --- |
| Verbindung zum Primär-PC | es keinen Master gibt oder er noch nicht synchron ist | nie |
| Gleiche Programmversion | die Versionen nicht zusammenpassen | nie |
| Uhr | es keinen brauchbaren Versatz gibt | der Umlauf über 50 ms oder der Jitter über 15 ms liegt |
| Show-Zustand ist aktuell | der neueste Zustand älter als 1 Sekunde ist | nie |
| Clips passen zum Primär-PC | ein Clip des Masters hier fehlt | in einer Zelle ein anderer Clip liegt oder ein Deck hier nicht benutzt wird |
| Clip-Dateien auf diesem PC | eine Clip-Datei auf der Platte fehlt | nie |
| Gleiche Show wie der Primär-PC | die Namen von Decks und Clips abweichen | der Primär-PC sie noch nicht meldet |
| Ausgänge | Ausgaben gewünscht sind und keine offen ist | weniger offen sind als gewünscht, oder keine gewünscht ist |
| Laufende Clips funktionieren | ein laufender Clip sich nicht öffnen oder abspielen ließ | nie |
| Der Primär-PC meldet keinen Fehler | nie | der Primär-PC einen eigenen Fehler meldet |
| Sitzungs-Sicherung | nie | es noch keine gibt oder sie älter als 150 Sekunden ist |

Die Prüfungen vergleichen Namen, zwei Dateien mit gleichem Namen und anderem Inhalt gehen also durch. Nimm auf beiden PCs dieselbe Auflösung, Bildwiederholrate und dasselbe Mapping, sonst springt das Bild beim Umschalten.

Mit 3 Sekunden Verlustzeit war der Standby in einem Test mit zwei Programmen auf einem Computer 3,2 bis 3,6 Sekunden nach dem Ausfall am Start. Letzte Übernahme (gemessen, nicht versprochen) zeigt die Zahlen deiner eigenen PCs. Medien, Presets, Einstellungen und die Position der Zeitleiste werden nicht auf den Standby kopiert.

## Zusammenarbeit: gemeinsam an einem Projekt arbeiten {#sync-collab}

Zwei oder mehr Leute können dasselbe Projekt von ihren eigenen Computern aus bearbeiten: Einer baut die Decks, ein anderer arbeitet an den Effekten, eine dritte schreibt die Cues. Das ist für die Vorbereitung gemacht, nicht für die Show selbst.

Die **Show** ist, was gerade auf deinem Computer läuft. Das **Projekt** ist, was alle bearbeiten: die Decks mit Ebenen, Effekten und Modulation, die Cues, die LFOs und die Übergangs-Einstellungen. Das aktive Deck, der laufende Clip, der Master, das Tempo, die Makros und alles zu Ausgaben, Audio und MIDI bleiben auf deinem Computer.

### Eine Sitzung ausrichten {#collab-host}

1. Öffne Ausgabe, Zusammenarbeit... und hak Zusammenarbeit erlauben an.
2. Tipp auf dem Reiter Nutzer einen Namen, wähl Bearbeiter oder Betrachter und drück Einladen. Ein Bearbeiter kann das Projekt ändern, ein Betrachter nur zuschauen und Änderungen übernehmen.
3. Drück Einladung anzeigen und schick den Text dieser Person in einer privaten Nachricht. Er wirkt wie ein Passwort.
4. Trag auf dem Reiter Sitzung Dein Name in der Sitzung ein, hak Andere Computer dürfen beitreten an und drück Ausrichten starten. Gib den Port 9040 in deiner Firewall frei.

Sitzung verlassen beendet sie. Auf dem Reiter Personen schickt Aus der Sitzung entfernen eine Person hinaus, und Letzte Ereignisse zeigt, wer kam, ging und was geändert hat.

### Einer Sitzung beitreten {#collab-join}

1. Öffne den Reiter Sitzung, tipp die Adresse des Gastgebers und den Einladungstext ein und drück Beitreten.
2. Das geteilte Projekt in meine Show übernehmen ist anfangs an. Es ersetzt deine Decks, die nicht live sind, durch die geteilten. Speicher deine eigene Show, bevor du beitrittst.

### Was mit einer Änderung passiert {#collab-changes}

- Eine Änderung an einem Deck, das **nicht** live ist, geht sofort in deine Show. Du siehst sie, wenn du zu diesem Deck wechselst.
- Eine Änderung am **Live-Teil** wartet auf dem Reiter Änderungen, bis du In die Show übernehmen drückst. So kann niemand dein Bild während einer Show verändern. Dafür sorgt die Option Das Live-Deck unverändert lassen, am Anfang an.
- Deine eigenen Änderungen bleiben bei dir, bis du Meine Änderungen teilen drückst. Meine Änderungen automatisch teilen macht das sofort.
- Haben zwei Leute denselben Wert geändert, stehen beide unter Konflikte zu klären. Ihre nehmen oder Meine behalten entscheidet.
- Meine letzte Änderung zurücknehmen nimmt deine eigenen geteilten Änderungen zurück, nie die von anderen, und Wiederherstellen holt sie zurück.

Der Reiter Personen zeigt, wer online ist und in welchem Deck jeder arbeitet. Bricht die Verbindung ab, verbindet sich NyrexVJ von selbst neu und führt zusammen, was inzwischen passiert ist. Geht der Gastgeber, endet die Sitzung, und jeder behält, was er hat.

> Hinweis: Mediendateien werden nicht geschickt. Jeder Computer braucht dieselben Medien in derselben Reihenfolge, am besten über ein [Show-Paket](#presets/show-packages).

## Zusammenarbeit: Netzwerk, TLS und Grenzen {#collab-limits}

### Verschlüsselung {#collab-tls}

Verbindung mit TLS verschlüsseln ist anfangs an. Gäste von anderen Computern müssen es dann benutzen, und jede Einladung trägt den Fingerabdruck des Zertifikats, das NyrexVJ des Gasts prüft also, dass es wirklich mit deinem Computer spricht. Die Zeile Verbindung zeigt auf beiden Seiten Mit TLS verschlüsselt.

TLS braucht OpenSSL 3. Unter Linux ist es meist da. Unter Windows leg `libssl-3-x64.dll` und `libcrypto-3-x64.dll` neben NyrexVJ. Ohne das ist die Sitzung nicht verschlüsselt, und die Seite sagt es. Eine Einladung mit Fingerabdruck geht nicht in Versionen vor 0.121.0.

NyrexVJ macht sich sein Zertifikat selbst. Mit einem eigenen Zertifikat trag Zertifikatsdatei und Schlüsseldatei ein, beides PEM-Dateien, und gib die Schlüsseldatei nie weiter. TLS auch ohne Fingerabdruck in der Einladung nutzen ist für einen Gastgeber hinter einem TLS-Proxy mit Domainnamen.

> Warnung: Leite den Port ohne TLS nicht auf einem Router ins Internet weiter. Die Einladung schützt, wer beitreten darf, aber jeder auf dem Weg kann das Projekt mitlesen.

### Über das Internet {#collab-internet}

| Weg | Was du tust |
| --- | --- |
| VPN | Beide Computer sind im selben VPN. Der Gast tippt die Adresse, die das VPN dem Gastgeber gibt |
| SSH-Tunnel | Der Gast öffnet `ssh -N -L 9040:127.0.0.1:9040 du@host.example.org` und tritt `127.0.0.1` bei |
| Cloudflare | Der Gastgeber drückt Öffentliche Adresse öffnen unter Öffentliche Adresse über Cloudflare. NyrexVJ fragt, bevor es das Hilfsprogramm cloudflared herunterlädt. Der Gast tippt die Adresse, die erscheint, zum Beispiel `some-words.trycloudflare.com`. Öffentliche Adresse schließen beendet es |

Ist TLS an, sprechen Gäste, deren Einladung den Fingerabdruck trägt, durch Cloudflare hindurch mit deinem Computer, ohne dass Cloudflare das Projekt lesen kann. Ohne TLS kann es das. Die Adresse ist jedes Mal neu und kann jederzeit wegfallen. Eine eigene Kopie von cloudflared nennst du in `NYREXVJ_CLOUDFLARED`. Die Maintainer haben die drei Wege nicht mit einem echten VPN oder dem echten Cloudflare-Netz ausprobiert.

### Grenzen {#collab-numbers}

| Was | Grenze |
| --- | --- |
| Personen | 8 eingeladene Personen und 16 Verbindungen gleichzeitig |
| Falsche Anmeldungen | Fünf in einer Minute sperren die Adresse für eine Minute |
| Änderungen | 400 pro Sekunde für jede Person |
| Projekt | 1 MiB |

Änderungen von anderen zu übernehmen kann ein Bild kosten. Die Einladungen liegen in der Datei `collab_users.json` im Datenordner, halt sie privat. Nach einem Neustart bist du in keiner Sitzung.

## Die Unreal-Verbindung {#unreal}

Unreal Engine, TouchDesigner oder ein eigenes Spiel kann neben NyrexVJ laufen und in beide Richtungen mit ihm sprechen.

- **Bild an NyrexVJ.** Das andere Programm schickt sein Bild über Spout, und NyrexVJ zeigt es als Clip, siehe [Spout-Eingang](#live-sources/spout-input). Das ist für Windows, und beide müssen dieselbe Grafikkarte benutzen. Unreal braucht für Spout ein Community-Plugin.
- **Musik- und Steuerdaten von NyrexVJ.** Hak unter Einstellungen, Steuerung bei OSC-Ausgabe OSC-Daten senden an. Schalt in Unreal das eingebaute OSC-Plugin ein, leg einen OSC-Server auf `127.0.0.1` Port 9011 an und binde Ereignisse an die Adressen, die mit `/nyrex/out/` beginnen. Der Rückweg ist `/nyrex/...` auf Port 9010, siehe [OSC-Ausgabe](#control/osc-out) und [OSC-Eingang](#control/osc).

Der Ordner `integrations/unreal/NyrexVJ` des Projekts enthält ein experimentelles Unreal-Plugin mit Blueprint-Nodes für Pegel, Spektrum, Tempo und deine eigenen Werte. Kopier ihn in dein Projekt, oder starte `python3 scripts/package_unreal_plugin.py stage --out <Ordner>` für eine saubere Kopie.

> Hinweis: Das Plugin wurde nie mit einer echten Unreal Engine kompiliert, rechne also mit Fehlern beim Kompilieren. Die Rezepte für Blueprints stehen in docs/UNREAL.md.

## Hardware-Frame-Lock und Genlock {#genlock}

Dieser Abschnitt ist für Leute mit einer professionellen Grafikkarte und einer Sync-Karte. Alle anderen nehmen den [Frame-Lock](#outputs/frame-lock) im Programm.

NyrexVJ steuert keinen Genlock und sagt das auch: Die Zeile Genlock unter Einstellungen, Ausgabe steht immer auf nicht aktiv, mit dem Grund. Die Sync-Karte selbst richtest du in der Systemsteuerung des Treibers ein.

| Schalter | Was er macht |
| --- | --- |
| Einer Hardware-Swap-Group beitreten | Das erste offene Ausgabefenster tritt Swap Group 1 des Treibers bei. Geht unter Windows und unter Linux mit X11 |
| Die Gruppe an die Barriere der Sync-Karte binden | Verbindet sie auch mit den anderen Computern im selben Sync-Netz. Schalt es auf jedem Computer ein, der gemeinsam wechseln soll |

Beide sind anfangs aus. Die Zeilen Swap Group, Bildtakt, Swap-Sync und Genlock zeigen, was der Treiber geantwortet hat. Lehnt er etwas ab, macht der Frame-Lock im Programm weiter, und das Protokoll sagt, warum. Nur ein Fenster tritt bei, die anderen Ausgaben bleiben beim Frame-Lock im Programm.

Bildschirme mit verschiedenen Bildwiederholraten laufen auseinander, egal was das Programm tut. 60 und 59,94 Hz verschieben sich etwa alle 17 Sekunden um ein Bild. Stell auf allen Bildschirmen dieselbe Rate ein.

> Warnung: Der Beitritt zu einer Swap Group wurde nie auf Hardware ausprobiert, die ihn anbietet.

## Das Messprotokoll {#measurements}

Hast du die Hardware und willst wissen, wie gut Bildschirme oder PCs zusammen laufen, beschreibt docs/GENLOCK.md ein Protokoll. Die Maintainer haben davon noch nichts durchgeführt, deine Zahlen helfen also.

- **Mehrere Bildschirme an einem Computer.** Öffne alle Ausgaben, schalt die Sync-Balken ein und film die Bildschirme 5 Minuten lang mit einer Kamera, die mindestens doppelt so schnell läuft wie sie.
- **Zwei Computer.** Starte Master und Follower mit `--netsync-report` und `--run-seconds`, für 10 Minuten und für 1 Stunde.
- **Das Ergebnis lesen.** `scripts/genlock_evaluate.py` liest die Zähler aus den Kamerabildern (`bars`) oder die beiden Berichtsdateien (`netsync`) und sagt, ob sie im Gleichschritt waren.

## Die Cue-Liste {#cues}

Die Cue-Liste löst zu einer festen Zeit des Timecodes etwas aus: einen Clip, eine Spalte, ein Deck oder einen Wert.

1. Lass den Timecode laufen, oder halt ihn dort an, wo der Cue sitzen soll.
2. Drück Cue hinzufügen. Das legt einen Cue beim aktuellen Timecode an.
3. Wähl die Aktion. Jedes [Steuerziel](#modulation/control-targets) ist möglich. Ein Auslöser braucht keinen Wert, ein Schalter ist an oder aus, ein Regler nimmt einen Wert von 0 bis 1.
4. Drück Test, um ihn sofort auszulösen.
5. Hak Cues ausführen an. Ab jetzt löst jeder Cue einmal aus, wenn der Timecode seine Zeit passiert.

Zeiten schreibt man wie `00:01:12:05`. Nach einem Sprung oder einer Lücke von mehr als einer halben Sekunde werden die Cues dazwischen übersprungen und unter Nach Sprüngen übersprungen gezählt. Ein Gang durch den Timecode löst also nicht alles aus. Die Liste fasst bis zu 512 Cues und liegt in `cues.json` im Datenordner. Die [Die Show-Zeitleiste](#timeline) zeichnet dieselbe Liste auf ihr Lineal.

> Hinweis: Pro DJ Link, LTC und MTC wurden mit erzeugten Signalen getestet, nicht mit jedem echten Player oder Mischpult. Teste deine Kette in der Location.

# Die Show-Zeitleiste {#timeline}

Die Show-Zeitleiste spielt eine vorbereitete Show auf einer Zeitachse ab. Du legst Clips, Ton, Effekte und Spalten auf Spuren wie im Videoschnitt, bewegst Regler mit Keyframes und löst Cues an einer festen Stelle aus. Sie ist aus, bis du sie einschaltest, und du kannst sie nur für ein Intro nehmen oder für den ganzen Abend.

Dazu passen: [Show-Sync und Timecode](#sync), [Ein Abend mit mehreren DJs](#several-djs), [Makros, LFOs und das Beat-Raster](#modulation), [Show bauen und speichern](#build-a-show), [Mehr Kontrolle für große Shows](#show-tools)

## Wofür sie da ist {#timeline-what}

| Du willst | Nimm |
| --- | --- |
| Die Show mit einem Countdown oder Intro öffnen, ohne eine Zelle zu belegen | Eine Clip-Spur und eine Tonspur, siehe [Spuren und Blöcke](#timeline/timeline-tracks) |
| Eine Ebene oder den Master über einen ganzen Song blenden | Eine Regler-Spur mit Keyframes, siehe [Regler-Spuren und Keyframes](#timeline/timeline-lanes) |
| Einen Clip, eine Spalte oder ein Preset auf die Sekunde genau starten | Einen Cue, siehe [Cues auf der Zeitleiste](#timeline/timeline-cues) |
| Alles nach dem Timecode von DJ oder Lichtpult fahren | Die Positionsquelle, siehe [Woher die Position kommt](#timeline/timeline-time) |
| Auf etwas reagieren, das passiert, statt auf eine Zeit | Die [Ereignis-Automatik](#timeline/timeline-events) |
| Jedem Song eines DJ-Sets eigene Looks geben | Die [DJ-Show-Automation](#timeline/timeline-dj-show) |

![Die Show-Zeitleiste mit drei Spuren, Keyframes und Cues](timeline.webp)

## Einschalten {#timeline-on}

1. Wähl Zeitleiste, Fenster der Show-Zeitleiste anzeigen.
2. Bereite Spuren, Keyframes und Cues vor. Das geht auch, solange die Zeitleiste aus ist. Eine orange Zeile im Fenster erinnert dich daran, dass noch nichts läuft.
3. Setz das Häkchen Zeitleiste ausführen, im Fenster oder im Menü Zeitleiste.
4. Drück Abspielen oder die Leertaste. Der Zustand neben der Uhr wechselt auf Läuft.

Das Häkchen bleibt gespeichert. Hast du das Programm mit eingeschalteter Zeitleiste geschlossen, ist sie beim nächsten Start wieder an.

Zeitleiste, Zeitleiste platzieren dockt das Fenster unten oder rechts an oder lässt es frei schweben. Der Platz wird mit der Fensteranordnung gespeichert, und Ansicht, Fensteranordnung zurücksetzen nimmt es wieder heraus. Im Menü stehen außerdem Zeitleiste abspielen, Zeitleiste stoppen und Handeingriffe freigeben. Sie bleiben grau, bis Zeitleiste ausführen an ist.

## Das Fenster {#timeline-window}

| Teil | Was er macht |
| --- | --- |
| Transport | Zum Anfang, Abspielen oder Pause, Stopp und ein Knopf ans Ende des letzten Blocks. Daneben stehen die Position und der Zustand, zum Beispiel Läuft, Folgt dem Timecode oder Timecode verloren, Position wird gehalten. |
| Handeingriffe freigeben | Erscheint mit einer Zahl, sobald du einen Regler bewegt hast, den eine Spur steuert. Der Knopf gibt ihn an die Zeitleiste zurück. |
| Showlänge | Wie lang die Show ist, mit 10 min, 30 min, 1 h, 2 h und An die Blöcke anpassen. Der Bereich nach dem Ende ist schattiert. Schiebst du einen Block über das Ende, wird die Show länger. |
| Zoom, Einpassen | Näher heran, weiter weg oder die ganze Show zeigen. |
| Einrasten | Blöcke rasten am Raster, an der Abspielposition und an anderen Blöcken ein. Mit Alt beim Ziehen machst du das Gegenteil. |
| Mitlaufen | Die Ansicht läuft mit der Abspielposition mit. |
| Trennlinie | Teilt die gewählten Blöcke an der Abspielposition. |
| Spur hinzufügen, Regler-Spur hinzufügen, Cue hinzufügen | Spur hinzufügen macht eine Spur mit Blöcken, Regler-Spur hinzufügen eine Spur für einen Regler. Cue hinzufügen setzt einen Cue an die Abspielposition. |
| Schleife | Wiederholt den Bereich, den du auf dem Lineal markiert hast. |
| Bibliothek, Inspektor | Blenden die Listen links und die Werte rechts ein und aus. Die Linien zwischen den Teilen lassen sich ziehen. |
| Einstellungen | Öffnet die Einstellungen der Zeitleiste in einem eigenen Fenster: Aussehen, Spurhöhe, Spurfarben, Einrasten, Positionsquelle, Handeingriffe und die Zähler. |
| Rückgängig, Wiederherstellen | Gelten nur für die Zeitleiste. |

Abspielen und Stopp sind grau, solange ein Timecode die Position bestimmt und solange die Zeitleiste aus ist.

Unter der Werkzeugleiste liegen das Lineal, die Cue-Zeile, die Spuren mit Blöcken und darunter die Regler-Spuren. Mit der Leiste ganz unten scrollst du die Zeit.

## Spuren und Blöcke {#timeline-tracks}

### Die erste Spur bauen {#timeline-first-track}

1. Klick auf Spur hinzufügen und wähl Clip-Spur, Tonspur, Effekt-Spur oder Spalten-Spur.
2. Öffne in der Bibliothek den passenden Reiter: Clips, Ton, Effekte oder Spalten.
3. Zieh einen Eintrag auf die Spur. Mit einem Doppelklick landet er an der Abspielposition. Gibt es noch keine passende Spur, wird eine angelegt.
4. Zieh den Block an seinen Platz. An der linken oder rechten Kante änderst du seine Länge.
5. Bei einem Effekt-Block ziehst du die kleinen Griffe an den oberen Ecken für Einblenden und Ausblenden. Andere Blöcke haben keine Blende.
6. Klick einen Block an, dann zeigt der Inspektor alle seine Werte.

Tut der Block nichts, hilft [Was schiefgehen kann](#timeline/timeline-trouble).

### Was die Blöcke machen {#timeline-blocks}

| Spur | Was ein Block macht |
| --- | --- |
| Clip-Spur | Spielt einen Clip der Bibliothek auf der Ebene seiner Spur, solange die Abspielposition im Block steht. Er belegt keine Zelle im Raster: Er nutzt eine freie Spalte außerhalb des sichtbaren Rasters und gibt sie am Ende wieder frei. Startest du mitten im Block, beginnt der Clip an der passenden Stelle. |
| Tonspur | Spielt den Ton eines Clips aus der Bibliothek und zeigt seine Wellenform. |
| Effekt-Spur | Legt einen Effekt in einen freien Platz einer Ebene oder des Masters, solange der Block dauert. Ebene 0 ist der Master. |
| Spalten-Spur | Startet eine Spalte des Decks, wenn der Block beginnt. |

Ein Clip- oder Tonblock bekommt die Länge der Datei. Blöcke auf einer Spur überlappen sich nie. Clips und Effekte, die ein Block eingesetzt hat, werden nicht mit der Show gespeichert und sind kein Schritt im Rückgängig-Verlauf.

### Blöcke bearbeiten {#timeline-block-edit}

| Das machst du | Das passiert |
| --- | --- |
| Umschalt oder Strg und Klick | Nimmt einen Block zur Auswahl dazu oder wieder heraus |
| Auf einer leeren Stelle einen Rahmen ziehen | Wählt alle Blöcke darin |
| Einen gewählten Block ziehen | Bewegt alle gewählten Blöcke, auch auf eine andere Spur derselben Art |
| Doppelklick auf eine leere Stelle einer Spur | Setzt dort einen Block, du wählst, was er spielt |
| Rechtsklick auf einen Block | Name, Farbe oder Spurfarbe verwenden, Am Abspielkopf teilen, Dahinter duplizieren, Kopieren, Abspielposition an den Anfang des Blocks, Block löschen |
| Rechtsklick auf eine leere Stelle | Hier einen Block hinzufügen, Hier einfügen, Abspielposition hierher setzen |
| Ersetzen... im Inspektor | Setzt einen anderen Clip, Effekt oder eine andere Spalte in den Block und behält seinen Platz |

Am Kopf einer Spur schaltet das Auge die Spur aus, das Schloss hält ihre Blöcke fest und das X löscht sie. Ein Doppelklick auf den Namen benennt sie um. Der Rechtsklick hat mehr:

| Eintrag | Was er tut |
| --- | --- |
| Ebene (0 = Master), Farbe | Wo die Blöcke der Spur spielen und welche Farbe sie haben |
| Allen Blöcken die Spurfarbe geben | Nimmt einzelne Farben zurück |
| Block am Abspielkopf hinzufügen | Du wählst, was er spielt |
| Alle Blöcke dieser Spur wählen | Um die ganze Spur zu bewegen oder zu kopieren |
| Spur nach oben, Spur nach unten, Spur verdoppeln, Spur löschen | Ändert die Reihenfolge und die Zahl der Spuren |

### Wie die Blöcke aussehen {#timeline-look}

Einstellungen in der Werkzeugleiste öffnet die Einstellungen der Zeitleiste:

| Einstellung | Was sie tut |
| --- | --- |
| Spurhöhe | Klein, Mittel oder Groß |
| Überblendungen auf den Blöcken anzeigen, Länge auf den Blöcken anzeigen | Zeichnet die Blenden und die Länge |
| Streifen in den Blöcken, Eine Vorschau in den Blöcken zeigen | Leichter zu unterscheiden, oder ein kleines Bild des Clips |
| Zähler anzeigen | Eine Zeile unten im Fenster: Sprünge, ausgelöste und übersprungene Cues |
| Blöcke am Raster, an der Abspielposition und an anderen Blöcken einrasten lassen | Dasselbe wie Einrasten in der Werkzeugleiste |
| Mit der Abspielposition mitscrollen | Dasselbe wie Mitlaufen |
| Spurfarben | Eine Farbe für jede Spur |

Eine Zeitleiste fasst bis zu 16 Spuren mit je 512 Blöcken.

### Was schiefgehen kann {#timeline-trouble}

| Was du siehst | Das hilft |
| --- | --- |
| Es bewegt sich gar nichts | Setz das Häkchen Zeitleiste ausführen und drück dann Abspielen. |
| Ein Clip-Block bleibt dunkel | Die Ebene braucht eine freie Spalte außerhalb des sichtbaren Rasters. Mach das Raster kleiner oder nimm eine andere Ebene. |
| Ein Effekt-Block tut nichts | Die Ebene oder der Master braucht einen freien Effektplatz. |
| Ein Tonblock zeigt Tondatei fehlt | Leg die Datei wieder in den Medien-Ordner. |
| Eine Regler-Spur zeigt Von Hand bewegt | Drück Freigeben an der Spur. |
| Cues lösen nicht aus | Setz das Häkchen Cues ausführen unter Einstellungen, Sync. |

## Maus und Tasten {#timeline-keys}

Die Tasten gelten, solange das Fenster der Zeitleiste den Fokus hat und du nichts eintippst. Überall sonst bleibt die Leertaste Tap-Tempo, und Strg+Z und Strg+Y gelten für die Komposition. Alle Tasten lassen sich unter Einstellungen, Tastenkürzel ändern, nur Strg+Umschalt+Z und Esc sind fest. Ist nichts gewählt, zeigt der Inspektor die Tasten, die gerade gelten.

| Taste | Was passiert |
| --- | --- |
| Leertaste | Abspielen oder Pause |
| Pos1 | Stopp und zurück zum Anfang |
| Ende | Ans Ende des letzten Blocks |
| Links, Rechts | Abspielposition 1 Sekunde zurück oder vor |
| Umschalt+Links, Umschalt+Rechts | Abspielposition 10 Sekunden zurück oder vor |
| Hoch, Runter | Abspielposition zur vorigen oder nächsten Kante eines Blocks |
| Strg+K | Gewählte Blöcke an der Abspielposition teilen |
| Strg+A | Alle Blöcke wählen |
| Strg+C, Strg+X, Strg+V | Kopieren, ausschneiden und an der Abspielposition einfügen |
| Strg+D | Gewählte Blöcke dahinter duplizieren |
| Entf oder Rücktaste | Gewählte Blöcke, den Keyframe oder den Cue löschen |
| Komma, Punkt | Gewählte Blöcke einen Rasterschritt nach links oder rechts |
| M | Cue an der Abspielposition setzen |
| N | Einrasten an oder aus |
| Gleich, Minus, F | Näher heran, weiter weg, die ganze Show zeigen |
| Strg+Z | Rückgängig |
| Strg+Y oder Strg+Umschalt+Z | Wiederherstellen |
| Esc | Auswahl aufheben |

| Maus | Was passiert |
| --- | --- |
| Klick oder Ziehen auf dem Lineal | Bewegt die Abspielposition |
| Umschalt und Ziehen auf dem Lineal | Markiert die Schleife |
| Rechtsklick auf das Lineal | Schleifenanfang hier setzen, Schleifenende hier setzen, Schleife entfernen, Abspielposition hierher setzen, Show hier enden lassen |
| Mausrad | Scrollt die Zeit |
| Umschalt und Mausrad oder das Rad über den Spurnamen | Scrollt die Spuren |
| Strg und Mausrad | Zoomt um den Mauszeiger |
| Mit der rechten oder mittleren Taste ziehen | Verschiebt die Ansicht |

## Regler-Spuren und Keyframes {#timeline-lanes}

Eine Regler-Spur bewegt einen Regler über die Zeit. Sie ist eine Kurve mit Keyframes.

1. Klick auf Regler-Spur hinzufügen und such den Regler aus, zum Beispiel die Deckkraft von Ebene 2. Das Suchfeld filtert die Liste.
2. Doppelklick auf die Spur, wo die Bewegung beginnen soll. Das setzt einen Keyframe mit dieser Zeit und diesem Wert.
3. Setz einen zweiten Keyframe, wo sie enden soll.
4. Zieh einen Keyframe, um ihn zu verschieben. Umschalt behält den Wert, Strg behält die Zeit.
5. Rechtsklick auf einen Keyframe wählt Linear, Weich oder Halten.

| Form | Griff | Was sie macht |
| --- | --- | --- |
| Linear | Raute | Geht geradeaus zum nächsten Keyframe |
| Weich | Kreis | Läuft sanft an und aus |
| Halten | Quadrat | Behält den Wert bis zum nächsten Keyframe |

Die Form gehört zu dem Keyframe, an dem sie beginnt, und gilt bis zum nächsten. Der Rechtsklick auf einen Keyframe hat auch Keyframe löschen. Der Rechtsklick auf die Spur hat Keyframe hier hinzufügen und Keyframe an der Abspielposition hinzufügen. Er nimmt den Wert, den der Regler gerade hat, und geht nur, solange die Zeitleiste an ist.

## Was eine Regler-Spur kann {#timeline-lane-rules}

Eine Regler-Spur kann alles bewegen, was auf der Seite Steuerung einen Wert hat: die Deckkraft einer Ebene, den Master-Pegel, einen Effektwert, ein Makro, einen Farbregler oder einen Schalter wie Blackout. Es ist dieselbe Liste wie unter [Steuerziele](#modulation/control-targets).

- **Eine Spur pro Regler.** Hat ein Regler schon eine Spur, ist er in der Liste grau.
- **Auslöser sind Cues.** Clips, Spalten, Decks und Presets haben keinen Wert, dem man folgen kann. Sie gehören in die Cue-Zeile.
- **Das Tempo bekommt keine Spur**, weil es der Beat-Clock und ihren Quellen gehört.
- **Schalter** kippen genau am Keyframe, egal welche Form er hat. Ab der Hälfte gelten sie als an.
- **Shader-Clips:** Ihre eigenen Regler gehen noch nicht. Die Regler eines ISF-Filters gehen.

Das Häkchen links schaltet die Spur stumm, das X entfernt sie. Der Status sagt dir, was los ist:

| Status | Bedeutung |
| --- | --- |
| Folgt | Die Zeitleiste schreibt den Regler |
| Stumm | Die Spur ist ausgeschaltet |
| Von Hand bewegt | Du hast übernommen, mit Freigeben gibst du ihn zurück |
| Wartet | Gerade gibt es nichts zu schreiben |
| Nicht verfügbar | Dieses Programm kennt den Regler nicht. Die Spur bleibt, geschrieben wird nichts |

Grenzen: 32 Regler-Spuren, 2048 Keyframes pro Spur, 16.384 Keyframes insgesamt und Zeiten bis 24 Stunden.

## Position, Schleife und Handeingriffe {#timeline-position}

- **Position:** Klick auf das Lineal, um die Abspielposition zu bewegen. Mit einem Timecode folgt sie stattdessen dem Timecode.
- **Schleife:** Halt Umschalt und zieh auf dem Lineal, dann setz das Häkchen Schleife. Ohne markierten Bereich macht Schleife einen von 8 Sekunden ab der Abspielposition. Genaue Zeiten stehen in den Einstellungen der Zeitleiste unter Schleifenanfang (s) und Schleifenende (s). Die kürzeste Schleife dauert 0,05 Sekunden.
- **Handeingriffe:** Bewegst du einen Regler selbst, lässt die Zeitleiste ihn los. Handeingriffe freigeben gibt alles zurück.

Eine Schleife wiederholt sich nur, solange die Zeitleiste mit ihrem eigenen Transport läuft, nie mit einem Timecode. Cues in der Schleife lösen bei jedem Durchlauf aus.

## Woher die Position kommt {#timeline-time}

Die Position kommt immer nur von einer Stelle. In den Einstellungen der Zeitleiste entscheidet das die Positionsquelle:

| Auswahl | Was passiert |
| --- | --- |
| Automatisch | Folgt einem Timecode, wenn einer da ist, sonst Abspielen und Stopp. So ist es am Anfang eingestellt. |
| Nur Timecode | Wartet auf einen Timecode und zeigt so lange Warte auf Timecode. |
| Nur eigener Transport | Ignoriert einen Timecode. |

Timecode heißt LTC, MTC oder Netzwerk, siehe [Timecode](#sync/timecode). Solange er läuft, tun Abspielen und Stopp nichts.

Was bei einer Lücke passiert, legst du mit Wenn der Timecode verloren geht fest. Position halten bleibt stehen und wartet, so ist es am Anfang eingestellt. Auf dem eigenen Transport weiterlaufen macht von dort aus weiter. Kommt der Timecode zurück, springt die Position zu ihm.

Ändert sich die Position zwischen zwei Bildern um mehr als eine halbe Sekunde, gilt das als Sprung. Die Cues dazwischen werden übersprungen und nicht alle auf einmal ausgelöst. Regler-Spuren überspringen nichts: Sie nehmen sofort den Wert der neuen Position.

Eine eigene Uhr hat die Zeitleiste nicht. Ohne Timecode läuft sie auf der Beat-Clock und steht still, solange das Programm pausiert.

## Cues auf der Zeitleiste {#timeline-cues}

Die Cue-Zeile zeigt und bearbeitet die normale Cue-Liste aus Einstellungen, Sync, siehe [Die Cue-Liste](#sync/cues). Es gibt nur diese eine Liste.

- **Hinzufügen:** M oder Cue hinzufügen setzt einen Cue an die Abspielposition, ein Doppelklick auf eine leere Stelle der Cue-Zeile setzt ihn dort. Danach wählst du, was der Cue auslöst.
- **Verschieben:** Zieh die Raute.
- **Testen oder löschen:** Rechtsklick auf die Raute, Diesen Cue jetzt auslösen oder Cue löschen.

Cues lösen nur aus, solange Cues ausführen unter Einstellungen, Sync angehakt ist. Ist es aus, steht das in den Einstellungen der Zeitleiste. In die Liste passen bis zu 512 Cues.

Mit einem Timecode löst das Sync-System die Cues aus, mit dem eigenen Transport die Zeitleiste. Nie beide. Ein PC, der im Netzwerk-Sync einem anderen PC folgt, pausiert seine Zeitleiste und seine Cues.

## Handeingriffe und wer gewinnt {#timeline-hand-moves}

Deine Hand gewinnt immer, egal ob mit Maus, MIDI, OSC oder Webseite. Die Spur zeigt Von Hand bewegt und schreibt nicht mehr. Wie lange ein Handeingriff gilt in den Einstellungen der Zeitleiste hat zwei Möglichkeiten:

| Auswahl | Wann die Spur wieder übernimmt |
| --- | --- |
| Bis zum nächsten Keyframe-Segment | Wenn die Abspielposition den nächsten Keyframe erreicht oder nach einem Sprung. So ist es am Anfang eingestellt. |
| Bis ich ihn freigebe | Erst wenn du Freigeben an der Spur oder Handeingriffe freigeben drückst. |

Schreiben mehrere Dinge im selben Bild auf einen Regler, gilt diese Reihenfolge: deine Hand, dann die DJ-Show, dann die Ereignisregeln, dann die Zeitleiste. Eine Ausnahme gibt es: Eine Regel lässt einen Regler in Ruhe, solange ihn eine Spur hält, die nicht stumm ist, auch nach Stopp.

Deine Handbewegung wird nie als Keyframe aufgezeichnet.

## Rückgängig und Wiederherstellen {#timeline-undo}

Änderungen an Spuren, Keyframes und Cues haben einen eigenen Verlauf mit bis zu 64 Schritten. Zwei Dinge solltest du wissen:

- Ein Rückgängig in der Zeitleiste stellt auch die Cue-Liste auf diesen Schritt zurück. Was du zwischendurch in der Tabelle unter Einstellungen, Sync geändert hast, kann dabei verloren gehen.
- Was eine Spur in eine Ebene oder einen Effekt schreibt, ist kein Schritt im normalen Rückgängig. Strg+Z außerhalb der Zeitleiste lässt so einen Wert in Ruhe.

## Speichern {#timeline-save}

Du musst nichts speichern. Spuren und Schleife landen eine halbe Sekunde nach der letzten Änderung in `timeline.json` im Datenordner und noch einmal beim Schließen. Stürzt das Programm mitten im Schreiben ab, bleibt die alte Datei heil.

- **Presets enthalten die Zeitleiste nicht.** Lädst du einen Look, ändern sich deine Spuren nicht.
- **Ein Show-Paket kann sie enthalten.** Setz beim Packen das Häkchen Zeitleiste mitpacken. Beim Import wird deine eigene Zeitleiste nur mit Auch meine Zeitleiste ersetzen ausgetauscht, nach dem nächsten Start. Siehe [Show-Pakete](#presets/show-packages).
- **Eine kaputte Datei** bleibt als `timeline.json.damaged` liegen. Das Protokoll sagt es, und die Zeitleiste startet leer.

Das Format und die Namen der Einstellungen stehen in docs/TIMELINE.md des Projekts.

## Grenzen, Kosten und was nicht ausprobiert wurde {#timeline-limits}

Ausgeschaltet kostet die Zeitleiste nichts, was du messen könntest. Die größte Belegung (32 Regler-Spuren mit je 512 Keyframes) brauchte auf dem Build-Rechner etwa 6 Mikrosekunden pro Bild.

Das gibt es noch nicht: Abspielen, Stopp und Springen per MIDI, OSC oder Webseite, mehrere Zeitleisten mit Namen, Handbewegungen als Keyframes aufnehmen und Keyframes in Beats statt in Sekunden.

Nicht von den Entwicklern ausprobiert: eine Show über mehrere Stunden, echte LTC- und MTC-Quellen, echte Soundkarten für die Wellenform und eine DAW als Quelle. Lass deine Show vor dem Abend einmal ganz durchlaufen.

## Show-Notizen {#show-notes}

Zeitleiste, Show-Notizen... öffnet ein Textfenster für die Komposition. Schreib den Ablauf auf, die Namen der DJs, Cues für das Lichtpult oder alles, was du nicht vergessen darfst. Die Notizen werden mit der Komposition gespeichert und wandern deshalb auch in einem Show-Paket mit.

Das Fenster zählt die Zeichen, und Leeren macht es leer. Eine Notiz darf bis zu 64 KiB lang sein, das ist weit mehr als ein paar Seiten Text.

## Clip-Uhr {#clip-clock}

Zeitleiste, Clip-Uhr... öffnet eine große Uhr für eine Ebene, die du auch aus der Entfernung lesen kannst. Sie zeigt den Namen des Clips, die Zeit in großen Ziffern, einen Balken für die ganze Länge, die Länge des Clips und die Uhrzeit.

- Die Liste oben wählt die Ebene. Ausgewählte Ebene folgt der Ebene, die du ausgewählt hast.
- Restzeit zeigt stattdessen, wie viel noch übrig ist, mit einem Minus. In den letzten 10 Sekunden werden die Ziffern rot.
- Ein Clip ohne feste Länge, etwa ein Shader oder eine Kamera, zeigt die Zeit seit seinem Start.
- Die Uhr beachtet In- und Out-Punkt und das Tempo des Clips, auch rückwärts.

## Ereignis-Automatik {#timeline-events}

Mit der Ereignis-Automatik reagieren Regeln auf etwas, das passiert, und bewegen dann einen Regler. Zwei Beispiele: Wenn der Kick ein Makro über die Hälfte drückt, geht zwei Beats später eine Ebene aus. Wenn der Timecode verloren geht, springt der Master-Pegel auf einen sicheren Wert. Die Regeln erreichen dasselbe wie MIDI, OSC und die Zeitleiste. Sie sind aus, bis du sie einschaltest.

### Deine erste Regel {#events-first}

Diese Regel startet bei jedem Takt die nächste Spalte.

1. Wähl Zeitleiste, Ereignis-Automatik....
2. Stell Regeln ausführen auf Probelauf. Jetzt wird nichts bewegt, das Fenster schreibt nur auf, was passieren würde.
3. Klick auf Knoten hinzufügen... und wähl Ereignis. Stell es auf Jeder Takt.
4. Füg eine Aktion hinzu. Wähl den ersten Knoten als Eingang und als Steuerung Nächste Spalte.
5. Schau ins Protokoll. Bei jedem Takt sollte eine Zeile für die Aktion kommen.
6. Stell Regeln ausführen auf Live.

Der Modus bleibt gespeichert. Hast du das Programm in Live geschlossen, startet es wieder in Live.

### Die Knoten {#events-nodes}

| Knoten | Was er macht |
| --- | --- |
| Ereignis | Beginnt eine Kette: Eine Steuerung ändert sich, jeder Beat, jeder Takt, ein Beat aus dem Audio, ein Zeitsprung, Timecode gefunden oder verloren oder die Regeln starten. Bei einer Steuerung wählst du, ob Jeder, Von Hand oder Aus der Zeitleiste zählt. Kürzester Abstand (Sekunden) fasst schnellere Ereignisse zusammen und behält den neuesten Wert. |
| Vergleichen | Gibt ein Ereignis weiter, wenn sein Wert größer, kleiner, mindestens, höchstens, gleich oder ungleich einer Zahl ist. |
| Bedingung | Verknüpft zwei Schalter. Ergebnis ist an, wenn Beide sind an, Mindestens einer ist an, Genau einer ist an oder Der Schalter ist aus. Sie löst aus, wenn sich ihr Ergebnis ändert. |
| Verzögerung | Gibt ein Ereignis später weiter, nach Sekunden oder Beats. Beats stehen still, solange die Uhr pausiert. Ein Zeitsprung verwirft wartende Ereignisse. |
| Gate | Lässt Ereignisse nur durch, solange ein Schalter an ist. Ereignisse durchlassen, solange der Schalter aus ist dreht das um. |
| Zustand | Merkt sich etwas: Ein Speicher bleibt an, bis er zurückgesetzt wird, ein Umschalter kippt bei jedem Ereignis, ein Zähler löst bei jedem n-ten Ereignis aus (2 bis 64). |
| Aktion | Bewegt eine Steuerung: Wert setzen, Wert weitergeben oder Umschalten. Einen Auslöser löst sie aus. Webadresse aufrufen schickt eine GET-Anfrage, zum Beispiel an eine Lampe in deiner Hausautomation. |

Eine Aktion läuft wahlweise bei Ereignissen mit einem Wert ab der Hälfte, bei den übrigen oder immer. Das Tempo darf eine Regel nicht bewegen.

Das Fenster zeigt dieselben Regeln als Liste und als Zeichenfläche. Die Zeichenfläche hat Suche, Kommentare, Rahmenauswahl, Kopieren und Einfügen, Knoten anordnen und Alles anzeigen. Ein Knoten mit einem Problem ist rot oder gelb markiert. Debug-Ansicht zählt die Ereignisse jedes Knotens und zeigt den letzten Wert und wie lange er her ist.

### Wer gewinnt {#events-wins}

Deine Hand gewinnt, dann kommt die Zeitleiste, dann die Regeln. Im Protokoll steht, warum eine Regel nichts getan hat:

| Zeile | Bedeutung |
| --- | --- |
| Von der Zeitleiste blockiert | Eine Spur hält den Regler |
| Von Handbewegung blockiert | Du hast den Regler bewegt. Steuerungen zurückgeben überlässt ihn wieder den Regeln |
| Schon auf dem Wert | Der Regler hat den Wert schon |

Was eine Regel schreibt, löst nie ein Ereignis aus. Eine Regel kann sich also nicht selbst starten.

### Grenzen und der Stopp {#events-limits}

- Ein Regelwerk hat bis zu 64 Knoten, und Ketten sind bis zu 16 Knoten lang.
- Pro Bild ändern sich höchstens 16 Regler, höchstens 256 verzögerte Ereignisse warten, und 400 Ereignisse pro Sekunde kommen durch.
- Was nicht passt, wird unter Wegen Limits verworfen gezählt. Hält das zwei Sekunden an, stoppen die Regeln mit Gestoppt: zu viele Ereignisse. Such nach zwei Regeln, die sich gegenseitig füttern, und drück dann Neu starten.
- Eine Regel mit einer Schleife, einem fehlenden Eingang oder einem Regler, den es nicht gibt, läuft nicht. Die Liste der Probleme nennt den Knoten.

Ein PC, der im Netzwerk-Sync einem anderen PC folgt, pausiert seine eigenen Regeln.

Die Regeln liegen in `events.json` im Datenordner. Sie gehören nicht zu Presets oder Show-Paketen. Eine kaputte Datei bleibt als `events.json.damaged` liegen. Einzelheiten stehen in docs/adr/0066 des Projekts.

## DJ-Show-Automation {#timeline-dj-show}

Die DJ-Show-Automation folgt einem DJ-Set. Jeder Song bekommt einen Auslöser, den du aussuchst, und ein Cue-Set: eine Liste von Reglern, die sich auf bestimmten Beats bewegen, gezählt ab dem Start des Songs. Sie ist aus, bis du sie einschaltest.

> Hinweis: NyrexVJ erkennt keine Musik. Ein Song startet, weil du seinen Knopf drückst, weil sein Auslöser kommt, weil der Titel des Tracks passt oder weil der Timecode in seinem Fenster liegt. Ein ähnliches Tempo startet nie einen Song, es wird nur als Hinweis gezeigt.

### Ein Set einrichten {#dj-show-first}

1. Wähl Zeitleiste, DJ-Show-Automation.... Das Fenster hat die Reiter Live, Sets und Protokoll.
2. Klick unter Sets auf Neues Set, dann auf Song hinzufügen. Gib einen Namen ein.
3. Klick auf Cue-Set hinzufügen. Geh den Song durch und setz mit Cue bei diesem Beat hinzufügen Cues: ein Beat, eine Steuerung und ein Wert.
4. Such beim Song das Cue-Set aus.
5. Gib dem Song einen Auslöser, siehe Tabelle unten. MIDI- oder OSC-Nachricht lernen wartet auf die nächste Nachricht deines Controllers. OSC-Auslöser hinzufügen, Titel-Auslöser hinzufügen und Timecode-Fenster hinzufügen machen einen, den du eintippst.
6. Schau auf die Prüfungen unter den Listen. Sie nennen Songs ohne Auslöser, doppelte Auslöser und Cues auf fehlenden Steuerungen.
7. Wähl es unter Live als Aktives Set und stell Show laufen lassen auf Probelauf. Starte die Songs und schau ins Protokoll.
8. Stell Show laufen lassen auf Live.

Der Modus und das Set bleiben gespeichert. Hast du das Programm in Live geschlossen, startet es wieder in Live.

### Auslöser für einen Song {#dj-show-triggers}

| Auslöser | So funktioniert er |
| --- | --- |
| MIDI | Eine Note, ein Programmwechsel oder ein Controller ab dem Wert 64, auf einem Kanal oder auf jedem Kanal |
| OSC | Eine Adresse, zum Beispiel `/show/song1`. Eine Nachricht mit dem Wert 0 tut nichts |
| Timecode-Fenster | Von einer Sekunde des Timecodes bis zu einer anderen |
| Tracktitel enthält | Startet, wenn der Titel des laufenden Tracks deinen Text enthält. Groß- und Kleinschreibung ist egal |
| Knopf | Jeder Song hat einen Knopf auf dem Reiter Live |

Ein Song hat bis zu vier Auslöser.

Der Tracktitel kommt aus einer Textdatei oder über OSC. Viele Now-Playing-Tools für DJ-Software schreiben den aktuellen Track in eine Datei. Trag diese Datei unter Tracktitel ein, dann liest NyrexVJ einmal pro Sekunde ihre erste Zeile. Über OSC schickst du den Titel als Text an `/nyrexvj/dj/title`. Pro DJ Link liefert nur Beats und Tempo, und StageLinq liefert der DJ-Show nichts.

### Wann ein Song startet {#dj-show-start}

- **Am nächsten Takt:** Der Song wartet auf den nächsten Takt der Beat-Clock und zählt seine Beats von dort. Ist die Clock nicht brauchbar oder würde das Warten länger als 30 Sekunden dauern, startet er sofort.
- **Sofort:** Der Song startet in dem Moment, in dem er gewählt wird.
- Der Song, der schon läuft, startet nicht noch einmal. Dafür gibt es den Befehl Song neu starten. Ein zweiter Song innerhalb einer halben Sekunde wird ignoriert, ein prellendes Pedal macht also nichts kaputt.
- **Clips und Spalten genau auf dem Beat starten** (am Anfang an) lässt einen Cue auf seinem eigenen Beat landen. Ohne diese Option folgt er der Start-Quantisierung wie deine Hand und kann bis zu einen Takt später kommen.

### Befehle {#dj-show-commands}

Jeder Befehl hat einen Knopf unter Live. Unter Sets gibt ihm Befehl hinzufügen: Auslöser lernen einen eigenen MIDI- oder OSC-Auslöser, zum Beispiel ein Pedal für den nächsten Song.

| Befehl | Was er macht |
| --- | --- |
| Nächster Song, Vorheriger Song, Song neu starten | Geht durch das Set |
| Halten | Schreibt nichts mehr. Fällige Cues werden übersprungen |
| Fortsetzen | Schreibt wieder |
| Handbewegungen zurückgeben | Die Show darf die Regler wieder bewegen, die du bewegt hast |
| Nur manuell | Songs starten nur über Knöpfe und Befehle |
| Wieder automatisch | Auslöser und Timecode zählen wieder |

### Deine Hand und die Show {#dj-show-hand}

Bewegst du einen Regler, den die Show bewegt hat, lässt sie ihn in Ruhe. Sie nimmt ihn wieder, wenn du Handbewegungen zurückgeben drückst oder wenn der nächste Song startet. Willst du ihn länger behalten, setz das Häkchen Handbewegungen über Songs hinweg behalten, bis du sie zurückgibst. Ein Cue, der einen Clip oder eine Spalte startet, wird nie blockiert.

### Wenn die Beat-Clock weg ist {#dj-show-lost}

Die Cues laufen mit dem letzten Tempo so lange weiter, wie unter Anhalten, wenn die Clock weg ist (s) steht, am Anfang 20 Sekunden. Danach zeigt der Status Angehalten: die Clock ist weg, und fällige Cues werden übersprungen, nie verspätet gespielt. Ohne die Clock weitermachen läuft mit der freien Uhr weiter. Kommt die Clock zurück, findet die Show ihre Stelle wieder, ohne viele Cues auf einmal nachzuholen.

Springt der DJ weit im Track, werden die Cues dazwischen übersprungen. Ein Sprung zurück spielt sie von dort noch einmal.

### Grenzen und Speichern {#dj-show-limits}

Es ist Platz für 16 Sets. Ein Set hat bis zu 64 Songs, 32 Cue-Sets mit je 256 Cues und 16 Befehle. Das Tempo darf ein Cue nicht bewegen. Ein Set lässt sich in eine Datei exportieren und wieder importieren. Ein Import bekommt einen freien Namen und wird nie von selbst eingeschaltet.

Die Sets liegen in `djshow.json` im Datenordner. Sie gehören nicht zu Presets oder Show-Paketen. Eine kaputte Datei bleibt als `djshow.json.damaged` liegen. Das Protokoll ist nach dem Schließen wieder leer. Einzelheiten stehen in docs/adr/0070 des Projekts.

# Mehr Kontrolle für große Shows {#show-tools}

Hier stehen die Werkzeuge, die helfen, wenn eine Show größer wird: Fenster, die den Abend im Blick behalten, Clips und Spalten, die von selbst laufen, und mehr Wege, einen Regler unter die Finger zu bekommen. Für eine erste Show brauchst du nichts davon. Nimm das, was dein Problem löst.

Dazu passen: [Die Show-Zeitleiste](#timeline), [Steuerung: MIDI, OSC und die Webseite](#control), [Ein Abend mit mehreren DJs](#several-djs), [Checklisten: vor und während des Events](#event-checklists)

## Was wo steht {#show-tools-list}

| Du willst | Schau hier |
| --- | --- |
| Die Ausgabe, eine Ebene oder den Crossfader in einem eigenen kleinen Fenster sehen | [Monitore](#show-tools/monitors) |
| Wissen, welche Spalte wann als Nächstes kommt | [Showplan](#show-tools/show-schedule) |
| Vor dem Einlass alles einmal prüfen | [Fenster für die Show](#show-tools/show-windows) |
| Spalten von selbst wechseln lassen | [Der Spalten-Autopilot](#show-tools/column-pilot) |
| Ein Video alle anderen führen lassen | [Gemeinsamer Abspielkopf](#show-tools/shared-playhead) |
| In einem Video an feste Stellen springen | [Cue-Punkte](#show-tools/cue-points) |
| Eine Taste der Tastatur auf einen Regler legen | [Tasten auf Reglern](#show-tools/keys) |
| Einen Regler von selbst laufen lassen | [Animationen auf jedem Regler](#show-tools/animations) |
| Songs nach ihrem Titel starten | [Auslöser für einen Song](#timeline/dj-show-triggers) |

## Fenster für die Show {#show-windows}

Alle stehen im Menü Zeitleiste. Es sind normale Fenster: Du kannst sie verschieben, andocken oder auf einen zweiten Bildschirm legen.

| Fenster | Wofür es gut ist |
| --- | --- |
| Timecode... | Der laufende Timecode in großen Ziffern, mit seiner Quelle |
| Pegelanzeige... | Pegel, Bass, Mitten und Höhen des Tons mit Spitzenmarken. Der schnellste Blick, wenn nichts auf die Musik reagiert |
| Rückgängig-Schritte... | Mehrere Schritte auf einmal zurück oder vor. Bis zu 64 Schritte bleiben erhalten |
| Check vor der Show... | Eine Liste mit OK oder ! für fehlende Medien, offene Ausgabefenster, den Audioeingang, freien Speicherplatz (ab 5 GB OK), die Bildrate der Oberfläche und Alles umgehen |
| Multiview... | Das Programm, die Vorschau und jede Ebene als Kacheln mit dem Namen des Clips |
| Scopes... | Histogramm, Vektorskop und Wellenform der Ausgabe oder einer Ebene. So siehst du ausgefressenes Weiß und falsche Farben |
| Showplan... | Spalten mit geplanter Zeit, siehe [Showplan](#show-tools/show-schedule) |
| Clip in allen Decks finden... | Sucht in jedem Deck. Ein Klick springt zum Deck und wählt die Zelle |
| Aktion finden... | `Strg+Umschalt+P`. Tipp ein Wort, wähl mit den Pfeiltasten, drück Enter. Öffnet Fenster und löst Schalter und Trigger aus |
| Oberfläche sperren... | Maus und Tastatur tun nichts mehr, bis du die PIN mit mindestens 4 Ziffern eingibst. Ausgabe, MIDI, OSC und Webseite laufen weiter |
| Showübersicht exportieren | Schreibt Ebenen, Clips und Spalten als Webseite und Tabelle in den Ordner `exports` im Datenordner |

### Einen QR-Code machen {#qr-code}

1. Wähl Zeitleiste, QR-Code erstellen... und tipp einen Link ein, zum Beispiel deine Discord-Einladung.
2. Wähl die Größe: 512, 1024 oder 2048 Pixel.
3. Drück Im Medien-Ordner speichern. Der Code ist jetzt ein Clip in der Bibliothek.
4. Leg ihn auf eine Ebene über allem anderen und scanne ihn vor der Show mit deinem Handy. Liest ein Handy ihn nicht, lass Weiß auf Schwarz aus.

### Auf die Ausgabe zeichnen {#draw-output}

Zeitleiste, Auf die Ausgabe zeichnen... öffnet das Ausgabebild mit einem Stift. Zeichne mit der linken Maustaste. Oben stehen Farbe, Linienbreite und Ausblenden; bei 0 bleibt eine Linie stehen, bis du sie löschst. Linie zurück nimmt die letzte Linie weg.

> Warnung: Die Zeichnung ist Teil der Ausgabe, der Aufnahme, von Spout und von NDI, solange das Fenster offen ist. Schließ das Fenster, dann ist sie aus dem Bild verschwunden.

## Monitore {#monitors}

Es gibt zwei Arten von Monitorfenstern:

| Art | So öffnest du sie | Das können sie zeigen |
| --- | --- | --- |
| Monitor 1 bis 4 | Ansicht, Fenster, Monitore | Die Komposition, den gewählten Clip, Crossfader-Seite A oder B, den Crossfader-Mix, eine Ebene oder eine Ebenen-Gruppe |
| Vorschau-Monitor, bis zu 4 | Ausgabe, Neuer Vorschau-Monitor | Die Ausgabe, die Vorschau, die ausgewählte Ebene oder eine Route |

Jeder offene Monitor kostet etwas Grafikzeit. Schließ die, auf die du nicht schaust.

## Showplan: Spalten mit geplanter Zeit {#show-schedule}

1. Klick mit rechts auf den Kopf einer Spalte und tipp neben Geplante Zeit eine Zeit ein, zum Beispiel 21:30.
2. Mach das für jede Spalte mit einer festen Zeit, etwa für den Anfang jedes DJs.
3. Wähl Zeitleiste, Showplan....

Das Fenster zeigt die Uhrzeit, wie früh oder spät die letzte Spalte gestartet ist, einen Countdown zur nächsten geplanten Spalte und eine Tabelle des ganzen Abends. Jetzt starten löst die nächste Spalte aus. Der Showplan erinnert dich nur: Von selbst startet keine Spalte.

## Der Spalten-Autopilot {#column-pilot}

Der Spalten-Autopilot startet eine Spalte nach der anderen auf allen Ebenen. So bleibt das Bild in Bewegung, wenn du kurz vom Pult weg bist.

1. Öffne das Clip-Fenster und dort den Bereich Spalten-Autopilot.
2. Setz das Häkchen Spalten selbstständig abspielen.
3. Wähl die Reihenfolge: Nächster, Vorheriger, Zufall, Zufällig, nicht dieselbe oder Zufällig, jede einmal.
4. Wähl Wechseln nach: Sekunden, Beats oder ein Clip der Spalte, der einmal durchlaufen muss, zum Beispiel Längster Clip oder Clip einer Ebene. Eine Spalte ohne Video nimmt die Beats.
5. Lass Nach der letzten Spalte von vorn beginnen an, wenn es endlos laufen soll.

Regeln pro Spalte legt für einzelne Spalten fest, was danach kommt (Nächster, Vorheriger, Erste, Letzte, Zufall, Zu Spalte oder Bleiben) und wie lange sie stehen. Länge 0 nimmt die Zeit von oben.

Jede Ebenen-Gruppe hat unter Master, Gruppen einen eigenen Spalten-Autopiloten. Er spielt nur die Ebenen seiner Gruppe.

## Gemeinsamer Abspielkopf: ein Clip führt die anderen {#shared-playhead}

Nimm das, wenn mehrere Videos zusammengehören, zum Beispiel drei Teile eines breiten Bildes.

1. Wähl Zeitleiste, Gemeinsamer Abspielkopf....
2. Such die Führende Ebene aus.
3. Spul, pausiere oder wiederhole den Clip auf dieser Ebene. Alle anderen Ebenen folgen ihm.

Den Abspielkopf bewegen geht, wenn der führende Clip ein Video ist. Spielt auf der führenden Ebene nichts, laufen die Ebenen für sich.

## Wo ein Clip spielt und Clips, die weiterlaufen {#clip-target}

Diese beiden Einstellungen stehen im Clip-Fenster im Bereich Transport.

| Einstellung | Was sie macht |
| --- | --- |
| Spielt auf | Eigene Ebene spielt den Clip dort, wo er liegt. Ausgewählte Ebene und Erste freie Ebene legen für die Spieldauer eine Kopie in eine leere Zelle dieser Ebene. Gut zusammen mit Piano. Ohne leere Zelle spielt der Clip auf seiner eigenen Ebene |
| Bleibt auf jedem Deck | Der Clip bleibt auf jedem Deck in seiner Zelle, auf dem diese leer ist, und läuft beim Deckwechsel an derselben Stelle weiter |

Bei einem Clip, der als Kopie spielt, sagt das Clip-Fenster, dass er Gast von einer anderen Ebene ist. Er verschwindet, wenn er stoppt.

## Cue-Punkte {#cue-points}

Ein Video-Clip hat im Clip-Fenster acht Cue-Punkte unter seinem Abspielkopf.

- Klick auf einen leeren setzt ihn an die aktuelle Stelle.
- Klick auf einen gesetzten springt dorthin.
- Mit Rechtsklick verschiebst oder entfernst du ihn, oder du hakst Hier pausieren an.

Mit Hier pausieren hält der Clip an dieser Stelle, wenn er vorwärts läuft, und wartet. Weiter geht es mit Fortsetzen im Clip-Fenster oder mit der Steuerung Ebene / Nach einer Pausenmarke fortsetzen.

MIDI, OSC und DMX erreichen die Punkte als Ebene / Cue-Punkt 1 bis 8, auch für die ausgewählte Ebene.

## Clips, die dem Timecode folgen {#clip-timecode}

Der Clip springt an die Stelle, die zum Timecode passt, und spielt von dort weiter.

| Einstellung im Clip-Fenster | Was sie macht |
| --- | --- |
| Timecode folgen | Timecode 1 ist der Timecode des Sync-Fensters (LTC, MTC oder Netzwerk). Timecode 2 ist ein zweiter LTC-Eingang, der nur solche Clips steuert |
| Beginnt bei Timecode | Der Timecode, bei dem der Clip anfängt. Jetzt nimmt den, der gerade läuft |
| Verzögerung in Bildern | Verschiebt den Clip gegen den Timecode, um einen Projektor oder LED-Prozessor auszugleichen |

Soll die ganze Show nach einem Timecode laufen, nimm die [Zeitleiste](#timeline/timeline-time).

## Spuren und Blöcke in der Zeitleiste {#tracks}

Spuren für Clips, Ton, Effekte und Spalten stehen unter [Spuren und Blöcke](#timeline/timeline-tracks).

## Songs nach Tracktitel starten {#dj-titles}

Ein Song der DJ-Show kann starten, wenn der Titel des laufenden Tracks deinen Text enthält. Wie du das einrichtest, steht unter [Auslöser für einen Song](#timeline/dj-show-triggers).

## Tasten auf Reglern {#keys}

Du kannst jede Taste der Computertastatur auf jeden Regler legen, auch ohne MIDI-Controller.

1. Öffne Einstellungen, Steuerung und dort den Abschnitt Tasten auf Reglern.
2. Drück Taste hinzufügen und dann die Taste, die du willst.
3. Wähl den Regler in der Liste daneben. Du kannst einen Teil seines Namens tippen.
4. Wähl den Modus.

| Modus | Was die Taste macht |
| --- | --- |
| Drücken | Löst den Regler aus |
| Umschalter | Schaltet ihn an und aus |
| Halten | An, solange du die Taste hältst |
| Wert setzen | Setzt einen festen Wert |
| Maus X, Maus Y | Bewegt den Regler mit der Maus, solange du die Taste hältst |

Mit einem Rechtsklick legst du eine Taste nur auf eine Tastenseite. Die Steuerungen MIDI-Seite und Tastenseite wechseln die Seiten.

## MIDI-Modi und Rückmeldefarben {#midi-modes}

Jede MIDI-Zuordnung hat einen Modus. Ein Rechtsklick auf den Modus zeigt weitere Einstellungen.

| Modus | Dafür nimmst du ihn |
| --- | --- |
| Automatisch | Drehregler setzen den Wert, Tasten drücken. Mit Anschlagstärke nutzen zählt, wie fest du anschlägst |
| Umschalter | Jeder Druck wechselt zwischen an und aus |
| Halten | An, solange die Taste gehalten wird |
| Wert setzen | Ein Druck setzt einen festen Wert |
| Endlosregler | Relative Encoder ohne Anschlag |
| Durchschalten | Jeder Druck startet das nächste von mehreren Zielen |

Die Farben für die Lichter des Controllers (leer, geladen, spielt) stellst du je Zuordnung ein. Mit Alle Geräte als Eingang hören die Zuordnungen auf jeden MIDI-Controller.

## Animationen auf jedem Regler {#animations}

Eine Animation bewegt einen Regler von selbst: Deckkraft, Tempo, Farbe, Transformation, Schalter, den Crossfader und mehr.

1. Wähl Ansicht, Fenster, Animationen.
2. Such oben im Feld einen Regler und klick ihn an.
3. Wähl die Quelle, zum Beispiel Beats, und wie lange ein Durchlauf dauert.
4. Stell den Bereich und die Kurve ein und wann sie startet: die ganze Zeit, mit dem Clip, beim Laden der Show oder wenn eine Spalte ausgelöst wird.

Sie funktioniert wie die [Animation eines Effektwerts](#effects/effect-animation), mit denselben Quellen, und kann auch der Maus folgen. Phasen-Sperre hält sie am Beat-Raster. Eine Animation schreibt ihren Regler in jedem Bild. Von Hand bewegst du ihn erst wieder, wenn du die Animation entfernst.

## Knöpfe für Gruppen und Clips {#knob-scopes}

Ein Drehregler des Dashboards kann zum Projekt, zu einem Deck, einer Ebene, dem Master, einer Ebenen-Gruppe oder einem Clip gehören. Regler einer Gruppe oder eines Clips stehen auch oben in dieser Gruppe oder diesem Clip. Siehe [Einstellungen eines Reglers](#modulation/dashboard-settings).

## Effektketten kopieren {#copy-chains}

Die Knöpfe über einer Effektreihe gelten für die ganze Kette:

- Effekte kopieren nimmt alle Effekte mit Werten, Namen, Farben und Animationen.
- Effekte einfügen ersetzt damit die Effekte einer anderen Ebene, einer Gruppe oder des Masters.
- Effekte hinzufügen setzt sie in die freien Plätze und lässt stehen, was da ist.

## Der Effekt Text und zehn weitere Effekte {#more-effects}

Der Effekt Text schreibt einen Text über das Bild. Ein `|` beginnt eine neue Zeile. Alles dazu steht unter [Der Text-Effekt](#effects/text-effect), und alle Effekte findest du unter [Effekte](#effects/effect-ref).

## Komposition mit 16 Bit pro Kanal {#deep-compose}

Dunkle Verläufe und langsame Blenden zeigen Stufen, weil ein normales Bild nur 256 Werte pro Farbe hat. Einstellungen, Leistung, Farbe, Komposition mit 16 Bit pro Kanal mischt Ebenen, Gruppen, Decks und Blenden in 16-Bit-Bildern, und auch das Bild für die Ausgaben hat dann 16 Bit. Diese Bilder brauchen doppelt so viel Grafikspeicher. Spout, NDI und Aufnahmen bleiben bei 8 Bit.

[Ebenen in linearem Licht](#color/color-linear) ist eine eigene Einstellung. Beides kann gleichzeitig an sein.

## Ausgaben: Einrasten, Keys und Ecken {#output-tools}

Der Ausgabe-Editor hat ein paar Helfer für genaues Arbeiten:

- Punkte rasten an einem Raster und an anderen Slices ein.
- Zieh einen Rahmen um mehrere Maskenpunkte, beweg sie mit den Pfeiltasten und entferne sie mit Entf.
- Ecken aus dem Eingabebereich und Eingabebereich aus den Ecken übertragen eine Form auf die andere.
- Schwarzer Hintergrund lässt eine Slice verdecken, was unter ihr liegt, auch wo ihr Bild durchsichtig ist.
- Ist Key versteckt die Slice und nimmt ihr Bild als Maske für die Slices darunter.

Die Grundlagen stehen unter [Slices und Bildausschnitt](#outputs/slices).

## DMX: Farbkanäle, Bereiche und ArtPoll {#dmx-more}

Geräteprofile kennen Kanäle für Cyan, Magenta, Gelb, Amber und Helligkeit und ein Gamma für die Farbkanäle. Jede Zuordnung des DMX-Eingangs hat einen eigenen Bereich. NyrexVJ antwortet auf ArtPoll, ein Lichtpult findet es also im Netzwerk. Siehe [LED-Pixel-Mapping](#stage/pixelmap) und [DMX-Eingang](#control/dmx-in).

## NDI-Kameras {#ptz}

Eine NDI-Quelle, die sich steuern lässt, zeigt im Live-Fenster Kamerasteuerung (PTZ): Schwenken, Neigen, Zoom, Fokus mit Autofokus und Positionen, die du mit einem Rechtsklick speicherst.

## Nur den Ton aufnehmen {#sound-only}

Nur den Ton aufnehmen im Aufnahme-Fenster schreibt den Ton des Rekorders ohne Bild in eine WAV-Datei. Woher der Ton kommt, wählst du unter Einstellungen, Audio. Siehe [Ton](#recording/record-sound).

## Standardwerte und kleine Helfer {#defaults}

Einstellungen, Allgemein, Standardwerte legt fest, was neue Clips und Ebenen bekommen. Schon gefüllte Zellen behalten ihre Einstellungen.

| Einstellung | Was sie macht |
| --- | --- |
| Schleifenmodus für neue Clips | Schleife, Ping-Pong, Einmal, letztes Bild halten, Einmal, danach ausblenden oder Zufällige Sprünge |
| Startmodus für neue Clips | Neustart, Fortsetzen, Weiterspielen oder Weiterspielen wie im Hintergrund |
| Auslösemodus für neue Clips | Normal, Umschalter oder Piano |
| Neue Clips spielen auf | Eigene Ebene, die ausgewählte Ebene oder die erste freie Ebene |
| Startverzögerung des Clips | Jeder Clip startet um diese Zeit weiter hinten, um einen langsamen Controller oder lange Kabel auszugleichen |
| Vor dem Beenden nachfragen | Aus schließt das Programm sofort, für feste Installationen |
| Mischmodus für neue Ebenen | Der Mischmodus jeder neuen Ebene |
| Tempo-Nudge | Wie stark die Nudge-Knöpfe das Tempo ändern, solange du sie hältst |

Ein `#` im Namen einer Ebene wird zu ihrer Nummer. Zehn Farblooks, zum Beispiel NyrexVJ Warm, stehen vom ersten Start an in der LUT-Liste.

## Vorschaubilder, REST und eine eigene Webseite {#web-more}

- `GET /api/v1/clips/{n}/thumbnail` liefert das Vorschaubild eines Clips, `POST /api/v1/clips/import` importiert Dateien.
- MCP hat das Werkzeug `import_files` für KI-Assistenten.
- Ein Ordner `web` im Datenordner mit einer `index.html` wird unter `/custom/` ausgeliefert, für deine eigene Steuerseite. Siehe [Eine eigene Webseite](#control/web-own).

## Grenzen {#show-tools-limits}

Nicht von den Entwicklern mit echter Hardware ausprobiert: NDI-Kameras mit Kamerasteuerung, ein zweiter LTC-Eingang, ein Lichtpult, das ArtPoll sendet, und die Lichter jedes MIDI-Controllers. Teste das vor dem Abend mit deinem eigenen Gerät.

<!-- part: Eigenes bauen {#create} -->

# Eigene Clips und 3D-Szenen {#own-content}

Dein Logo, dein Video, ein Text, ein Modell: Hier kommt alles davon ins Raster, und du liest, worauf du achten musst, damit es flüssig läuft. Dazu passen: [Video- und Bild-Clips](#video), [Der Clip Creator](#creator), [Text, Partikel und Effektketten](#generators).

## Welcher Weg wofür {#own-which}

| Du hast | Mach das |
| --- | --- |
| Ein Video oder ein Bild | Auf das Fenster ziehen, siehe unten |
| Einen Ordner mit Bildern | Mehrere Dateien auf einmal, dann Als Diashow |
| Einen Namen oder Titel | Creator, Text und Partikel... |
| Ein Modell als .glb oder .gltf | Auf das Fenster ziehen, es wird ein Clip |
| Eine Idee in 3D | [Der Clip Creator](#creator) |
| Einen Shader aus dem Netz | [Deine eigenen Shader](#shaders) |

## Videos und Bilder holen {#own-video}

**Vorher.** Videos brauchen einmal die FFmpeg-Bibliotheken, siehe [FFmpeg für Video einrichten](#install/install-ffmpeg).

1. Zieh die Dateien aus dem Dateimanager auf das NyrexVJ-Fenster. Eine Meldung nennt jede Datei, die dazugekommen ist.
2. Klick mit `Strg` auf eine leere Zelle, dann ist sie gewählt und nichts startet.
3. Öffne die Bibliothek, drück den Filter Medien und klick auf deinen Clip.
4. Stell im Clip-Fenster unter Wiedergabe den Schleifenmodus ein, und Anfang und Ende, wenn du nur einen Teil brauchst.
5. Füllt das Bild die Ausgabe nicht, stell unter Clip-Transformation Anpassung auf Füllen.

**Damit Videos flüssig laufen**

- 1920 x 1080 reicht für die meisten Bildschirme. 4K macht viermal so viel Arbeit.
- H.264 läuft fast überall. Für viele Videos gleichzeitig oder zum Rückwärtsspielen ist HAP besser. Der [Stapelkonverter](#video/batch-converter) macht aus einem ganzen Ordner HAP-Dateien.
- Ein Loop ist sauber, wenn sein letztes Bild zum ersten passt. Wenn nicht, nimm im Clip-Fenster die Loop-Überblendung.

## Ein Logo mit durchsichtigem Hintergrund {#own-logo}

1. Speicher das Logo als PNG mit Transparenz, ungefähr 1000 Pixel breit. Weiß oder hell funktioniert auf bewegten Bildern am besten.
2. Zieh es auf das Fenster und leg es auf die oberste Ebene.
3. Lass den Mischmodus auf Normal. Addieren lässt es leuchten, schwarze Teile verschwinden dabei.
4. Mach es unter Clip-Transformation mit Skalierung kleiner und schieb es mit Position X und Y an seinen Platz.
5. Lass es ein bisschen leben: Wähl im Fenster Ebene unter Audio-Reaktivität Kick und Skalierung mit einer Stärke von 0,1.

## Ein Text {#own-text}

1. Öffne Creator, Text und Partikel....
2. Tipp den Text ein, wähl Schrift und Größe und, wenn du willst, eine Animation.
3. Werte in geschweiften Klammern füllt das Programm live, zum Beispiel `{time}` für die Uhrzeit oder `{countdown 22:00}`, siehe [Text-Clips](#generators/text-clips).
4. Tipp unter Speichern einen Namen ein und drück Als Clip speichern. Der Clip steht in der Bibliothek.

## Eine 3D-Szene {#own-scene}

1. Öffne Creator, Mit einer Vorlage starten und nimm eine Szene, die deiner Idee nahekommt.
2. Klick auf ein Objekt. Das Gizmo verschiebt, dreht oder skaliert es: `G`, `R` und `S` wechseln dazwischen.
3. Füg mit `Umschalt+A` Objekte hinzu. Deine eigenen .glb-Modelle stehen auch in der Liste.
4. Gib dem Objekt rechts ein Material, zum Beispiel Chrom oder Neon, und unter Audio eine Reaktion, zum Beispiel den Bass auf die Größe.
5. Sollen dahinter andere Ebenen zu sehen sein, schalt in den Szenen-Einstellungen den durchsichtigen Hintergrund ein.
6. Speicher mit `Strg+S` unter einem Namen. Die Szene steht in der Bibliothek unter dem Filter Szenen und passt in jede Zelle.

> Tipp: Bleib bei Modellen unter etwa 200.000 Dreiecken und bei Texturen auf 2048 Pixeln. Das Clip-Fenster zeigt beides in den Angaben zum Modell.

## Wenn es nicht klappt {#own-trouble}

| Was du siehst | Was du tust |
| --- | --- |
| Laden fehlgeschlagen bei einem Video | FFmpeg fehlt, oder die Datei ist kaputt. Teste sie in einem Player |
| Eine Datei wird beim Ziehen übersprungen | Sie ist größer als 256 MiB. Leg sie von Hand in den Medien-Ordner oder nimm ihren Ordner in der Medienverwaltung dazu |
| Das Logo hat einen schwarzen Kasten | Die Datei hat keine Transparenz. Speicher sie neu als PNG mit Alpha |
| Das Modell ist schwarz | Es hat kein Licht. Öffne die Szene im Clip Creator und füg eins hinzu |
| Mit deinem Video ruckelt es | Wandle es in HAP um oder mach es kleiner, siehe [Wenn es ruckelt](#stutter) |

# Der Clip Creator {#creator}

Mit dem Clip Creator baust du eigene 3D-Szenen aus Formen, Modellen und Lichtern. Alles in einer Szene kann sich zur Musik bewegen, und am Ende hast du eine `.nyxclip`-Datei, die du wie jeden Clip spielst und weitergeben kannst. Kennst du Blender, kommen dir die Werkzeuge und viele Tasten bekannt vor.

Dazu passen: [3D-Modelle](#models), [Eigene Clips und 3D-Szenen](#own-content), [Die 3D-Kamera im Clip-Fenster](#clip-window/clip-scene), [Deine eigenen Shader](#shaders)

## Was er ist {#creator-what}

![Der Clip Creator mit einer Kugel, der Objektliste und den Material-Einstellungen](creator.webp)

### Deine erste Szene {#creator-first}

1. Wähl Creator, Neue 3D-Szene. Eine Kugel mit einem Licht ist schon da.
2. Drück `Umschalt+A` und wähl Netz, Ring (Torus). Der neue Ring ist ausgewählt.
3. Zieh an einem seiner Pfeile, um ihn zu bewegen. `R` gibt dir Ringe zum Drehen, `S` Griffe zum Skalieren.
4. Such rechts unter Material ein Preset aus, zum Beispiel Chrom oder Neon.
5. Setz unter Animation das Häkchen in der ersten Zeile. Der Ring dreht sich.
6. Stell unter Audio eine Zeile auf Kick und Größe. Mit Audio simulieren springt der Ring jetzt zu einem Demo-Beat.
7. Setz unter Szene, Kamera und Himmel das Häkchen Transparenter Hintergrund, wenn die Ebenen darunter durchscheinen sollen.
8. Wähl Datei, Speichern und dann Datei, Als Clip nutzen. Die Szene landet in der gewählten Zelle im Raster.

Creator, Mit einer Vorlage starten öffnet stattdessen eine der eingebauten Szenen. So kommst du am schnellsten zu etwas, das gut aussieht.

## Menüs, Arbeitsbereiche und Flächen {#creator-layout}

| Teil | Was dort ist |
| --- | --- |
| Datei | Neu, Öffnen mit den Vorlagen und deinen Szenen, Speichern, Kopie speichern, Als Clip nutzen |
| Bearbeiten | Rückgängig, Wiederherstellen, Duplizieren, Löschen, Mit allem darin löschen |
| Hinzufügen | Netz mit 14 Formen, Geometrie-Graph, Modell aus der Bibliothek, Glasprisma-Modell, Licht. `Umschalt+A` öffnet dasselbe Menü an der Maus |
| Auswählen | Alle, Keine, Invertieren, Untergeordnete, Eltern |
| Objekt | Auswahl in das aktive Objekt legen und Aus dem Übergeordneten herausnehmen, Ausgewählte verbergen, Position zurücksetzen, Drehung zurücksetzen und Skalierung zurücksetzen, Auf den Boden stellen, In die Mitte schieben, Gespiegelte Kopie auf X, Reihe von Kopien..., Nur die Auswahl zeigen |
| Ansicht | Raster, Einrasten, Drahtgitter, Einraststufen, die festen Ansichten, Abspielen, Audio simulieren, Freie Kamera, Diese Ansicht als Clip-Kamera nehmen |

Neben den Menüs liegen zwei Arbeitsbereiche:

- **Anordnung** zeigt links die Liste der Objekte, in der Mitte die Vorschau und rechts die Werte des gewählten Objekts.
- **Shading** zeigt oben die Vorschau, darunter fertige Material-Presets und alle Materialwerte und rechts unter Welt die Szene, die Kameras und den Himmel.

Zieh die Linien zwischen den Flächen, um ihre Größe zu ändern. Die Vorschau behält immer ihr 16:9-Bild.

Unter der Vorschau liegen die Knöpfe zum Abspielen, die Zeit, die Eckpunkte, Dreiecke und der Grafikspeicher der Szene und Warnungen. Mit Freie Kamera schaust du dich frei um. Ohne sie spielt die Vorschau mit der Kamera der Szene, so wie dein Publikum sie sieht. Ist Audio simulieren aus, nimmt die Vorschau den Ton des Programms.

## Bewegen, Drehen und Skalieren in der Vorschau {#creator-gizmos}

Die vier Knöpfe oben links in der Vorschau wählen das Werkzeug. Sie wirken, solange Freie Kamera an ist.

| Werkzeug | Taste | So benutzt du es |
| --- | --- | --- |
| Auswählen | `Q` | Klick ein Objekt oder ein Licht an. Ziehen auf einer leeren Stelle dreht die Kamera um die Szene |
| Bewegen | `G` | Zieh am roten (X), grünen (Y) oder blauen (Z) Pfeil. Auch ein Punktlicht lässt sich so verschieben |
| Drehen | `R` | Zieh entlang des roten, grünen oder blauen Rings |
| Skalieren | `S` | Zieh an einem Griff für eine Achse oder am weißen Kästchen in der Mitte für alle |

- Pfeile und Ringe folgen den Achsen der Szene, nicht denen des Objekts.
- Mit Einrasten geht es in Schritten. Mit `Strg` beim Ziehen bekommst du für dieses eine Mal das Gegenteil. Ansicht, Einraststufen legt die Größe fest: 0,05 bis 1 zum Verschieben und Skalieren, 5 bis 90 Grad zum Drehen.
- Einmal Ziehen ist ein Schritt für Rückgängig.
- Das Mausrad zoomt. Mit der mittleren oder rechten Maustaste drehst du die Kamera jederzeit um die Szene, auch über einem Objekt.
- Klick auf eine Achse des kleinen Kreuzes oben rechts, um entlang dieser Achse zu schauen. `Pos1` setzt die Ansicht zurück.

In der Liste links versteckt oder zeigt das Auge ein Objekt. Mit den Knöpfen darüber fügst du etwas hinzu, duplizierst, löschst oder schiebst nach oben und unten.

## Objekte, Materialien und Animation {#creator-objects}

### Material {#creator-material}

| Wert | Was er macht |
| --- | --- |
| Materialart | Standard-PBR, Glas-Brechung oder Eigenes GLSL, siehe [Glas und eigene Materialien](#creator/creator-glass) |
| Preset | Fertige Looks wie Matt, Kunststoff, Gummi, Metall, Chrom, Gold, Glas und Neon |
| Farbe, Metallisch, Rauheit | Der Grundlook. Wenig Rauheit glänzt |
| Leuchtfarbe, Leuchtstärke | Lässt die Oberfläche von selbst leuchten |
| Textur, Normalenkarte, Leuchtkarte | Bilder auf der Oberfläche |
| Deckkraft | Unter 1 wird das Objekt durchscheinend |
| Doppelseitig | Zeichnet auch die Innenseite der Form |
| Farben der Ebene übernehmen | Das Objekt nimmt die Farben der Ebene, auf der es spielt. So färbst du eine Szene mit einem Klick um |

Ein Modell behält die Materialien seiner Datei, bis du eine andere Art wählst.

### Bewegung {#creator-movement}

Unter Animation hat jedes Objekt zwei Zeilen. Jede hat ein Häkchen und eine Art:

| Art | Was sie macht |
| --- | --- |
| Rotation | Dreht um X, Y oder Z |
| Wippen | Geht auf und ab |
| Kreisen | Fliegt im Kreis |
| Pulsieren | Wird größer und kleiner |
| Schwanken | Pendelt hin und her |

Das Tempo geht von -8 bis 8 Umdrehungen pro Sekunde.

### Kopien {#creator-copies}

- **Wiederholen** unter Transformation macht 2 bis 64 Kopien eines Objekts. Im Ring stellst du den Ring-Radius ein, in einer Linie den Abstand. Die Kopien gehören zum Objekt und haben dieselben Werte. Mit Versatz pro Kopie bewegen sie sich nacheinander.
- **Reihe von Kopien...** im Menü Objekt macht bis zu 32 einzelne Objekte. Stell Kopien und den Schritt von einer zur nächsten ein und drück Kopien erstellen.

Nimm bei einem großen Boden oder Hintergrund das Häkchen bei Zählt für den Kamera-Ausschnitt weg, dann rahmt die Kamera nur die Objekte ein, auf die es ankommt.

### Reaktionen auf die Musik {#creator-music}

Unter Audio hat jedes Objekt vier Zeilen mit einer Quelle, einem Ziel und einer Stärke.

- **Quellen:** Bass, Mitten, Höhen, Pegel, Kick, Beat oder eines von acht Bändern von tief bis hoch. Beat folgt der Beat-Clock und läuft deshalb auch mit Tap-Tempo und ohne Ton.
- **Ziele, die die Form bewegen:** Größe, Verdrehung, Anheben, Aufblasen und Wellen.
- **Ziele, die den Look ändern:** Glühen, Farbverschiebung (0,33 macht aus Rot Grün), Rauheit, Textur-Versatz X und Y und die Glas-Werte.
- Mehrere Zeilen mit demselben Ziel addieren sich.
- Ein Licht hat Zeilen für seine Stärke, und auch die Kamera hat welche, siehe [Kameras und Himmel](#creator/creator-cameras).

Einstellungen, Leistung, Musik bewegt 3D-Materialien schaltet die Material-Ziele ab, wenn eine Szene zu schwer wird.

### Objekte in Objekten {#creator-parents}

Zieh ein Objekt in der Liste auf ein anderes oder such es unter Eltern aus. Das Kind bewegt, dreht und skaliert sich dann mit seinem Elternobjekt und reagiert mit ihm auf die Musik. Bis zu 8 Stufen gehen ineinander. Löschen schiebt die Kinder eine Stufe nach oben, Mit allem darin löschen nimmt sie mit.

### Lichter {#creator-lights}

Eine Szene hat bis zu vier Lichter. Hinzufügen, Licht bietet zwei Arten an, und die Liste Typ macht später aus der einen die andere:

| Art | Wofür sie gut ist |
| --- | --- |
| Gerichtetes Licht | Beleuchtet alles von einer Seite, wie die Sonne. Richtung (zum Licht hin) sagt, woher es kommt |
| Punktlicht | Eine Lampe an einer Stelle. Beweg sie mit Position oder mit einem Pfeil des Werkzeugs Bewegen |

Farbe und Intensität legen fest, wie es aussieht. Unter Audio bekommt ein Licht bis zu vier Reaktionen auf die Musik, es kann also mit der Kick aufblitzen. Der Himmel gibt weiches Licht von allen Seiten dazu, siehe [Himmel, Hintergrund und Transparenz](#creator/creator-background).

## Werkzeuge und Tasten für Objekte {#creator-tools}

Die Tasten wirken, solange der Clip Creator den Fokus hat und du nichts eintippst. Du kannst sie unter Einstellungen, Tastenkürzel in der Gruppe Clip Creator ändern.

| Taste | Was passiert |
| --- | --- |
| `Q`, `G`, `R`, `S` | Auswählen, Bewegen, Drehen, Skalieren |
| `Umschalt+A` | Menü Hinzufügen an der Maus |
| `Umschalt+Alt+1`, `Umschalt+Alt+2`, `Umschalt+Alt+L` | Würfel, Kugel, Licht hinzufügen |
| Strg oder Umschalt und Klick | Mehrere Objekte auswählen |
| `A`, `Alt+A` | Alles auswählen, nichts auswählen |
| `Strg+C`, `Strg+V` | Kopieren, einfügen |
| `Umschalt+D` oder `Strg+D` | Duplizieren |
| `Strg+R` | Umbenennen |
| `X` | Löschen |
| `H`, `Alt+H` | Auswahl verbergen, alles zeigen |
| `Schrägstrich` | Nur die Auswahl zeigen, noch einmal zeigt wieder alles |
| `Strg+P`, `Alt+P` | In das aktive Objekt legen, wieder herausnehmen |
| `Umschalt+F`, `Umschalt+C` | Auf den Boden stellen, in die Mitte schieben |
| `Strg+M`, `Alt+D` | Gespiegelte Kopie auf X, Reihe von Kopien |
| `Punkt`, `Pos1` | Auswahl einpassen, Ansicht zurücksetzen |
| `Alt+1`, `Alt+3`, `Alt+7`, `Alt+0` | Vorne, Seite, Oben, Durch die Szenenkamera |
| `Umschalt+Z`, `Umschalt+G`, `Strg+Umschalt+S` | Drahtgitter, Raster, Einrasten |
| `Strg+Z`, `Strg+Y`, `Strg+S` | Rückgängig, Wiederherstellen, Speichern |

## Glas und eigene Materialien {#creator-glass}

3D-Objekte können aus Glas sein, das das Bild der Ebenen darunter krümmt und in Farben zerlegt, und sie können einen Material-Shader nutzen, den du selbst schreibst.

### Glas über einem Video {#glass-over-video}

1. Leg einen Videoclip auf Ebene 1.
2. Leg die 3D-Szene Glass Prism Mesh aus der Bibliothek auf Ebene 2 und lass ihren Mischmodus auf Normal.
3. Spiel beide ab. Prisma und Kugel zeigen das Video gekrümmt und in Farben aufgeteilt, drumherum bleibt das Video, wie es ist.
4. Öffne das Clip-Fenster der Szene. Unter Glas lassen Glas-Brechung und Glas-Streuung jedes Glas der Szene stärker oder schwächer krümmen und aufteilen (0 bis 2, 1 lässt das Glas, wie es gebaut wurde). MIDI, OSC, DMX und die Zeitleiste können beide bewegen.
5. Für dein eigenes Glas öffnest du die Szene im Clip Creator, wählst ein Objekt, stellst Materialart auf Glas-Brechung und nimmst ein Glas-Preset: Klares Glas, Kristallprisma, Regenbogen-Streuung oder Milchglas.
6. Schalt Hintergrund durchsichtig machen ein, wenn der Clip Creator es anbietet. Mit farbigem Hintergrund zeigt das Glas nur seine eigene Szene.

> Tipp: Im Clip Creator liegt nichts unter der Szene, deshalb zeigt das Glas dort ein Testmuster. Das Video erscheint hinter dem Glas, sobald die Szene auf einer Ebene darüber läuft.

### Die Glas-Werte {#glass-values}

| Wert | Was er macht |
| --- | --- |
| Brechungsindex | Wie stark das Glas das Bild krümmt: 1,0 ist Luft, 1,5 Fensterglas, 2,4 Diamant. |
| Brechungsstärke | Wie weit sich das Bild dahinter verschiebt. 0 zeigt es gerade hindurch. |
| Streuung | Teilt Rot, Grün und Blau wie ein Prisma. |
| Kantenspiegelung | Wie viel vom Himmel das Glas spiegelt, wo man flach daraufschaut. |
| Tönung und Durchlässigkeit | Die Farbe des Glases und wie viel Licht durchkommt. |
| Frost | Macht das Bild dahinter unscharf wie Milchglas. |

Unter Audio hat ein Objekt die Ziele Glas-Brechung, Glas-Streuung, Kantenspiegelung und Tönungsstärke, so kann der Bass die Farben aufteilen oder der Beat die Brechung anschieben.

### Dein eigener Material-Shader {#glass-shader}

- Stell Materialart auf Eigenes GLSL und wähl eine Shader-Datei. Material-Shader sind .glsl-Dateien im Shader-Ordner, deren erste Zeile // nyrexvj-material 1 ist.
- Neuer Shader aus dem Glas kopiert das eingebaute Glas in eine neue Datei und öffnet sie im Shader-Editor. Der Shader-Editor hat auch die Vorlagen 3D-Material: Glas und 3D-Material: Leuchtrand.
- Die Regler und Farben des Shaders erscheinen unter dem Material. Shader-Wert A und B unter Audio bewegen die ersten beiden davon.
- Hat ein Shader einen Fehler, zeigt der Clip Creator Zeile und Meldung, und das Objekt behält die letzte Version, die funktioniert hat, oder das Standardmaterial. Die Show bleibt nicht stehen. Neu laden liest die Datei noch einmal.
- Wie man einen schreibt, steht in SHADERS.md auf GitHub unter 3D material shaders.

### Modelle, Presets und Musik {#glass-more}

- Ein 3D-Modell behält seine eigenen Materialien (Originales glTF-Material), bis du eine andere Art wählst. Material-Slot legt das neue Material auf alle Slots oder nur auf einen, und nur auf diese Kopie des Modells.
- Hinzufügen, Glasprisma-Modell (Beispiel-.glb) schreibt ein kleines Glasprisma in den Modell-Ordner und fügt es der Szene hinzu.
- Als Preset speichern merkt sich Materialart, Glas-Werte und Shader mit seinen Werten unter einem Namen. Gespeicherte Presets legt eines auf das gewählte Objekt.
- Dieselben Presets stehen auch im Browser unter Presets, 3D-Material-Presets, neben den vier Glas-Presets. Ein Klick legt eines auf die im offenen Clip Creator gewählten Objekte, Rückgängig nimmt es zurück.

### Was das Glas nicht kann {#glass-limits}

- Das Glas krümmt ein Bild des Bildschirms, nicht die 3D-Welt. Es sieht die Ebenen unter seiner Ebene, in einer Gruppe oder auf einem Bus nur die Ebenen dort.
- Objekte anderer Ebenen in derselben geteilten 3D-Welt, andere Glasobjekte und durchsichtige Objekte hinter dem Glas sind durch das Glas nicht zu sehen.
- Auf einer verschobenen, skalierten oder beschnittenen Ebene sitzt das Bild dahinter etwas daneben, und andere Mischmodi als Normal mischen das Video doppelt hinein.
- Licht, das aus dem Bildschirm hinausgekrümmt wird, nimmt die Farbe am Rand, und die Rückseite des Glases wird nicht verfolgt.
- Das Glas wurde nur auf einem Rechner ohne Grafikkarte ausprobiert, nicht unter Windows, macOS oder auf einer echten Grafikkarte.

## Kameras und Himmel {#creator-cameras}

Klick in der Liste auf Szene, Kamera und Himmel, um diese Werte zu sehen. Eine Szene hat bis zu acht Kameras. Ein Klick auf einen Namen spielt diese Kamera.

### Zwischen Kameras schneiden {#creator-cuts}

1. Drück unter Kameras Neu oder Duplizieren und stell jede Kamera mit Abstand, Höhenwinkel, Startwinkel, Sichtfeld und Kreisgeschwindigkeit auf. Diese Ansicht als Clip-Kamera nehmen übernimmt, was du gerade in der Vorschau siehst.
2. Stell Schnitt (Beats) ein, zum Beispiel 8. Der Clip schneidet jetzt alle 8 Beats zur nächsten Kamera. Bei 0 bleibt er bei der, die du gewählt hast.
3. Einstellungslänge (Beats) gibt einer einzelnen Kamera ihre eigene Länge. 0 nimmt Schnitt (Beats).
4. Steht Zur nächsten Kamera gleiten über 0, fährt die Kamera, statt zu springen. 1,00 nutzt die ganze Einstellung dafür. Die Kurve ist Weich oder Linear.

Jede Kamera hat außerdem Höhen-Schwanken, das sie langsam auf und ab bewegt, Rollen, das sie kippt, und Verschieben X, Y und Z. Kamera zurücksetzen im Menü Ansicht stellt die freie Kamera der Vorschau zurück.

Schnitte und Fahrten folgen der Beat-Clock und laufen deshalb auch mit Tap-Tempo und MIDI-Clock.

### Musik auf der Kamera {#creator-camera-music}

Auch eine Kamera hat Audio-Zeilen. Ein Wert von 1,00 bedeutet:

| Ziel | Bewegung |
| --- | --- |
| Zoom | Näher an die Szene |
| Kreisen | 90 Grad um die Szene |
| Neigung, Rollen | 45 Grad |
| Sichtfeld | 30 Grad weiter |
| Verschieben X, Y, Z | Ein halber Szenenradius |

### Kameras aus einem Modell {#creator-model-cameras}

Hat ein Modell in der Szene Kameras, stehen sie unter Kameras in den Modellen. Der Knopf Kamera verwenden mit dem Namen übernimmt eine davon samt Sichtfeld. Sie behält den Platz, den sie in Ruhe hat: Eine Animation dieser Kamera wird nicht abgespielt, und sie folgt dem Modell nicht.

### Himmel, Hintergrund und Transparenz {#creator-background}

Himmel und Belichtung legt die Farben von Himmel, Horizont und Boden und die Himmelshelligkeit fest. Der Himmel beleuchtet die Szene und spiegelt sich in glänzenden Objekten. Als Hintergrund wird er nicht gezeichnet. Belichtung macht die ganze Szene heller oder dunkler.

| Einstellung | Was sie macht |
| --- | --- |
| Transparenter Hintergrund | Lässt den Hintergrund weg, die Ebenen darunter scheinen durch |
| Hintergrundfarbe | Füllt den Hintergrund, wenn er nicht transparent ist |
| Deckkraft der Szene | Blendet die ganze Szene aus und wird im Clip gespeichert |
| Durchscheinende Objekte | Wie durchsichtige Objekte übereinander gezeichnet werden. Am Anfang steht Pro Objekt sortiert. Flackern Objekte, wenn sich die Kamera dreht, nimm Pro Objekt sortiert, stabile Reihenfolge. Gewichtet gemischt, ohne Sortierung passt für viele Objekte, die sich kreuzen, das Bild ist dann eine Näherung |

Ausgabefenster, Spout, NDI und Live-Aufnahmen kennen keine Transparenz: Dort siehst du eine transparente Szene über Schwarz. Nur ein Offline-Render behält sie, siehe [Transparenz im Render](#recording/offline-alpha).

### An der Ebene {#creator-camera-layer}

Im Clip-Fenster hat ein Szenen-Clip Kamera kreisen, Kamera neigen und Kamera-Sichtfeld. Sie kommen zur Kamera der Szene dazu und lassen sich per MIDI, OSC, Webseite und mit Spuren der Zeitleiste bewegen.

Einstellungen, Leistung, Kamerabewegung in 3D-Szenen schaltet Fahrten, Rollen, Einstellungslängen und diese Regler ab. Schnitte und Zoom laufen weiter.

## Gemeinsame 3D-Welten {#shared-worlds}

Normalerweise zeichnet jede 3D-Ebene ihre eigene Szene, und die obere Ebene deckt die untere zu. In einer gemeinsamen Welt stehen die Ebenen in einem Raum. Ihre Objekte verdecken sich also dort, wo sie sich überlappen, egal welche Ebene oben liegt. Jede Ebene behält ihre Animation, ihre Effekte, ihren Mischmodus und ihre Deckkraft.

1. Leg Szenen-Clips auf zwei oder mehr Ebenen und spiel sie ab.
2. Öffne das Clip-Fenster jedes Clips und stell unter Gemeinsame 3D-Welt überall dieselbe Welt ein, 1 bis 4.
3. Die unterste sichtbare Ebene ist der Besitzer der Welt: Ihre Kamera, ihre Lichter und ihr Himmel gelten für alle.
4. Stell die anderen Ebenen mit Weltposition X, Y und Z, Weltdrehung und Weltgröße auf. Größe 1 passt eine Ebene an die Größe des Besitzers an.

Position und Drehung lassen sich per MIDI, OSC, Webseite, Makros und Zeitleiste bewegen.

Gut zu wissen:

- Eine durchscheinende Fläche mischt sich nur mit Objekten ihrer eigenen Ebene.
- Eine versteckte Ebene, eine Szene, die noch lädt, und eine Ebene mit anderer Auflösung als der Besitzer zeichnen für sich allein.
- Nur der Besitzer nutzt seine Kamera und seinen Zoom.
- Die älteren eingebauten Szenen behalten ihre eigenen Lichter.
- Einstellungen, Leistung, Gemeinsame 3D-Welten schaltet das alles ab.

Ein Beispiel mit einem Preset liegt in `docs/examples/shared-3d-world` des Projekts.

## Geometrie-Graphen {#geometry-graphs}

Ein Geometrie-Graph baut eine Form in kleinen Schritten: mit einer Form anfangen, sie aufrauen, verdrehen, im Kreis wiederholen und von der Musik aufblähen lassen. Er ist ein eigener Graph und nicht der Knoten-Editor für Effekte.

### Einen bauen {#geometry-first}

1. Wähl Hinzufügen, Geometrie-Graph und drück Neuer Graph.
2. Die Liste darunter zeigt die Knoten. Knoten hinzufügen hängt eine Zeile an, Knoten entfernen nimmt eine weg.
3. Jeder Knoten nennt als Eingang den Knoten davor. Bring sie in diese Reihenfolge: Grundform, Unterteilen, Rauschen, Instanz, Ausgabe.
4. Wähl in der Grundform eine Form, in Unterteilen 2 Stufen, in Rauschen eine Stärke und in Instanz einen Ring.
5. Schau auf die Zeile unter der Liste. Sie zeigt Eckpunkte, Dreiecke und Kopien.

Zeichenfläche öffnen zeigt dieselben Knoten mit Verbindungen, Kommentaren, Suche, Kopieren und Einfügen. Graph duplizieren macht eine Kopie zum Ausprobieren, Graph löschen entfernt den Graphen.

### Die Knoten {#geometry-nodes}

| Knoten | Was er macht |
| --- | --- |
| Grundform | Der Anfang, eine der eingebauten Formen |
| Unterteilen | Teilt jedes Dreieck, 1 bis 4 Stufen. Jede Stufe macht etwa viermal so viele |
| Transformation | Verschiebt, dreht und skaliert. Eine negative Skalierung spiegelt |
| Rauschen | Drückt die Oberfläche hinein und heraus: Stärke, Frequenz, Oktaven (1 bis 4), Startwert. Wirkt am besten nach Unterteilen |
| Verdrehung | Dreht die Form um die senkrechte Achse, je höher, desto mehr |
| Zusammenführen | Fügt zwei Formen zusammen |
| Instanz | Wiederholt die Form als Ring, Reihe, Raster oder Streuung, bis zu 1.024-mal. Zusammenführen muss davor stehen, und eine Instanz lässt sich nicht noch einmal wiederholen. Größen-Abweichung macht die Kopien verschieden groß, Startwert gibt eine andere Verteilung |
| Material | Farbe, Metallisch, Rauheit und Glühen für das Ergebnis |
| Audio | Eine Reaktion auf die Musik, bis zu vier pro Graph |
| Ausgabe | Das Ende. Es muss genau eine geben |

Die Form wird einmal berechnet, wenn die Szene lädt. Die Musik baut sie nicht neu. Deshalb kann die Musik nur bewegen, was der Shader kann, etwa Größe, Glühen, Verdrehung, Anheben, Aufblasen und Wellen.

### Grenzen eines Graphen {#geometry-limits}

Ein Graph hat bis zu 48 Knoten, 200.000 Eckpunkte und 1.024 Kopien und zeichnet höchstens 4.000.000 Dreiecke pro Bild. Jede Kopie wird einzeln gezeichnet, nimm für viele Kopien also eine einfache Form. Überschreitet ein Graph eine Grenze, läuft er im Kreis oder fehlt die Ausgabe, wird das Objekt weggelassen, eine Meldung nennt den Knoten, und der Rest der Szene läuft weiter.

Einstellungen, Leistung, Geometrie-Graphen schaltet sie für alle Szenen ab, die danach laden. Ein Beispiel liegt in `docs/examples/geometry-graph` des Projekts.

## Vorlagen, Speichern und Benutzen {#creator-save}

| Befehl | Was er macht |
| --- | --- |
| Speichern (`Strg+S`) | Schreibt eine `.nyxclip`-Datei in den Ordner clips. Die Szene steht dann in der Bibliothek unter Szenen als Scene: Name |
| Kopie speichern | Speichert sie unter einem neuen Namen |
| Als Clip nutzen | Legt sie außerdem in die gewählte Zelle |
| Öffnen | Deine Szenen und die Vorlagen |

In einer `.nyxclip`-Datei steckt alles: die Szene, ihre `.glb`-Modelle und ihre PNG- oder JPEG-Texturen, bis zu 200 MiB. Du kannst sie so weitergeben, wie sie ist. Ein `.gltf`-Modell, das getrennte Dateien braucht, lässt sich nicht speichern, wandle es vorher in `.glb` um.

Ein Stern im Titel heißt, dass es ungespeicherte Änderungen gibt. Neu und Öffnen fragen nach, bevor sie verloren gehen. Eine ungespeicherte Szene liegt außerdem im Ordner recovery, falls das Programm unerwartet schließt.

## Grenzen {#creator-limits}

| Was | Grenze |
| --- | --- |
| Objekte in einer Szene | 256 |
| Lichter | 4 |
| Kameras | 8 |
| Geometrie-Graphen | 8 |
| Audio-Zeilen pro Objekt oder Licht | 4 |
| Animationszeilen pro Objekt | 2 |
| Kopien eines Wiederholens | 2 bis 64 |
| Objekte in Objekten | 8 Stufen |
| Rückgängig-Schritte | 64 |
| Modelle und Texturen in einer `.nyxclip` | 200 MiB zusammen |

Die Grenzen für Modelle stehen in [Grenzen, die die Show schützen](#models/model-limits).

> Hinweis: Die automatischen Tests laufen auf einem Rechner ohne Grafikkarte. Sieht eine Szene bei dir anders aus oder läuft sie langsam, melde es bitte mit dem Fehlerbericht in den Einstellungen.

# 3D-Modelle {#models}

NyrexVJ spielt 3D als ganz normale Clips: eingebaute Szenen, deine eigenen glTF-Modelle und Szenen aus dem Clip Creator. In diesem Kapitel geht es um Modelldateien: welche funktionieren, wie du sie hineinbekommst, wo die Grenzen liegen und wie sich Transparenz verhält.

Dazu passen: [Der Clip Creator](#creator), [Eigene Clips und 3D-Szenen](#own-content), [Wenn es ruckelt](#stutter)

## Eingebaute 3D-Clips {#builtin-3d}

In der Bibliothek liegen fertige 3D-Clips: Torus Knot Mesh, Crystal Cluster Mesh, Orbit Rings Mesh, Chrome Orbs Mesh, Neon Cubes Mesh, Gold Knot Mesh, Pulse Columns Mesh und Glass Prism Mesh. Du benutzt sie wie jeden anderen Clip.

- Sie nehmen die Farben der Ebene an und pulsieren mit Bass und Kick.
- Die Kamera kreist von selbst um die Szene. Die Skalierung der Ebene zoomt, das Tempo treibt Kamera und Animation an.
- Jeder Effekt funktioniert mit ihnen.

## Deine eigenen Modelle {#own-models}

1. Zieh eine `.glb`- oder `.gltf`-Datei auf das NyrexVJ-Fenster. Oder kopier sie in den Ordner models und drück in der Bibliothek Neu einlesen.
2. Das Modell steht in der Bibliothek als Model: Dateiname.
3. Zieh es in eine Zelle. Es lädt im Hintergrund, während die Show weiterläuft, so lange ist die Ebene leer.
4. Schau dir im Clip-Fenster die [Modell-Informationen](#models/model-info) an.

> Tipp: Nimm `.glb`. Darin stecken Bilder und Form in einer Datei. Eine `.gltf` braucht ihre `.bin`-Datei und ihre Bilder daneben, in denselben Ordnern wie vorher.

Eine Animation in der Datei läuft von selbst, und das Tempo der Ebene treibt sie an. Ebenen und Decks mit demselben Modell teilen es sich im Speicher. Modelle in Unterordnern des Ordners models werden nicht aufgelistet.

### Woher Modelle kommen {#model-export}

Andere Formate müssen erst zu `.glb` werden. Das kostenlose Programm Blender öffnet FBX, OBJ, STL und vieles mehr. Wähl dort File, Export, glTF 2.0, stell das Format auf glTF Binary (.glb) und hak die Animation an, wenn es eine gibt.

Prüf die Lizenz eines Modells aus dem Internet, bevor du es öffentlich zeigst.

### Was funktioniert {#model-support}

| Bereich | Was funktioniert | Was noch nicht geht |
| --- | --- | --- |
| Dateien | `.glb` und `.gltf` (glTF 2.x) | Eine verlangte Erweiterung, die NyrexVJ nicht kennt. Die Meldung nennt sie |
| Formen | Dreiecke, Normalen, Vertex-Farben, Skelette, Morph-Ziele, der erste Satz Texturkoordinaten | Punkte und Linien, ein zweiter Satz Texturkoordinaten |
| Materialien | Farbe, Metall, Rauheit, Normalenkarte, Leuchtkarte, Transparenz, doppelseitig, Bilder in PNG und JPEG | Occlusion Maps und verschobene oder skalierte Texturkoordinaten |
| Bewegung | Animierte Teile, Figuren mit Skelett, Blend Shapes | Kurven-Animation (Cubic Spline) läuft als gerade Linien |

### Wenn ein Modell nicht lädt {#model-trouble}

| Was du siehst | Was du tun kannst |
| --- | --- |
| Laden fehlgeschlagen mit einem Grund | Lies den Grund im Clip-Fenster. Er ist auf Englisch und steht auch im Protokoll. Erneut versuchen lädt die Datei noch einmal |
| `vertex limit exceeded` | Verringere die Dreiecke, in Blender mit dem Modifier Decimate |
| `the file needs KHR_draco_mesh_compression` | Exportier es noch einmal ohne Draco-Kompression |
| Das Modell ist da, aber schwarz | Es hat in der Szene kein Licht. Füg im Clip Creator eines hinzu |
| Die Bilder fehlen | Sie sind kein PNG oder JPEG oder liegen nicht neben der `.gltf`. Exportier als `.glb` |
| Die Figur steht still | In der Datei ist keine Animation, oder sie wurde nicht mit exportiert |

## Komprimierte Modelle: Meshopt und Draco {#model-compression}

| Kompression | Im Programm |
| --- | --- |
| Meshopt, zum Beispiel von `gltfpack` | Funktioniert |
| Draco | Nicht im normalen Download. Wer NyrexVJ selbst baut, kann es mit `-DNYREXVJ_DRACO=ON` einschalten |

Für komprimierte Dateien gelten dieselben Grenzen wie für andere.

## Licht und Materialien {#lighting}

Modelle werden mit physikalisch basiertem Licht gezeichnet, Metall sieht also nach Metall aus. Lichter in der Datei werden nicht benutzt: Die Szene behält ihre eigenen Lichter, ihren Himmel und ihre Kamera. Eine Kamera aus der Datei kannst du im Clip Creator übernehmen, siehe [Kameras und Himmel](#creator/creator-cameras).

Soll ein Modell ein anderes Material bekommen, öffne den Clip Creator, füg es mit Hinzufügen, Modell aus der Bibliothek ein und wähl eine Materialart.

## Grenzen, die die Show schützen {#model-limits}

Eine Datei aus dem Internet darf deine Show nicht anhalten. NyrexVJ prüft jedes Modell, bevor etwas die Grafikkarte erreicht, und lehnt ab, was zu weit geht.

| Was | Grenze | Was passiert |
| --- | --- | --- |
| Dateien in der Liste | 64 Modelle und 128 Szenen (`.nyxclip`) | Der Rest steht nicht in der Liste, das Protokoll sagt es |
| Größe | 256 MiB für eine gezogene Datei, 192 MiB für die Formdaten | Die Datei wird abgelehnt |
| Eckpunkte und Indizes | 2.000.000 und 6.000.000 | Die Datei wird abgelehnt |
| Knoten, Meshes, Animations-Keys | 10.000, 4.096 und 200.000 | Die Datei wird abgelehnt |
| Bilder | Je 4096 x 4096 Pixel, zusammen 192 MiB | Das Bild fehlt, das Modell lädt ohne es |
| Skelette | 64 mit je bis zu 128 Gelenken | Die Datei wird abgelehnt |
| Animierte Figuren | 1024 Gelenke pro Bild zusammen | Figuren, die nicht passen, werden nicht gezeichnet, das Protokoll zählt sie |
| Morph-Ziele | 32 pro Mesh, die acht stärksten zählen | Ein Gesicht mit mehr sieht fast richtig aus |
| Grafikspeicher | 640 MiB pro Szene | Die Datei wird abgelehnt |
| Ladezeit | 60 Sekunden | Das Laden hört auf. Laden abbrechen beendet es früher |
| Kopien in einer Szene | 8.192 | Mehr werden nicht gezeichnet |

Die Grenzen einer Szene aus dem Clip Creator stehen unter [Grenzen](#creator/creator-limits).

> Tipp: Diese Grenzen schützen den Speicher, nicht das Tempo. Für eine flüssige Show bleib unter etwa 200.000 Dreiecken pro Modell mit Texturen von 2048 Pixeln, und nimm weniger, wenn mehrere Ebenen 3D zeigen.

## Die Modell-Informationen {#model-info}

Wähl einen Modell-Clip und schau ins Clip-Fenster. Dort stehen der Ladezustand, Eckpunkte und Dreiecke, Skelette und Gelenke, Morph-Ziele, durchscheinende Materialien, Lichter und Kameras in der Datei, der Grafikspeicher und die Ladezeit.

Ein Modell kostet auf jeder Ebene, die es zeigt, Grafikzeit. Wie viel, siehst du unter Einstellungen, Leistung.

## Musik, Kameras, Welten und Graphen {#scene-features}

Szenen aus dem Clip Creator können mehr als ein einfaches Modell. Vier Schalter unter Einstellungen, Leistung, Speicher schalten das ab, wenn ein Rechner zu langsam ist. Am Anfang sind alle an.

| Schalter | Was er steuert | Bereiche |
| --- | --- | --- |
| Musik bewegt 3D-Materialien | [Reaktionen auf die Musik](#creator/creator-music), die das Material ändern | Farbverschiebung bis 8 Umdrehungen, Rauheit, Aufblasen und Wellen bis 1, Textur-Versatz bis 8 |
| Kamerabewegung in 3D-Szenen | [Rollen, Fahrten und Einstellungslängen](#creator/creator-cameras) | Rollen 180 Grad in jede Richtung, Verschieben bis 4 Szenenradien, Einstellungslänge bis 32 Beats |
| Gemeinsame 3D-Welten | [Mehrere Ebenen in einem Raum](#creator/shared-worlds) | Position bis 4 Größen des Besitzers, Drehung 180 Grad in jede Richtung, Größe 0,1 bis 4 |
| Geometrie-Graphen | [Formen aus Knoten](#creator/geometry-graphs) | Siehe [Grenzen eines Graphen](#creator/geometry-limits) |

## Transparenter Hintergrund und Deckkraft der Szene {#scene-transparency}

Eine Szene aus dem Clip Creator kann vor einem Video stehen. Setz im Kasten Hintergrund der Szene das Häkchen Transparenter Hintergrund, siehe [Himmel, Hintergrund und Transparenz](#creator/creator-background).

- Manche Effekte füllen den leeren Bereich mit Farbe. Welche das sind, steht unter [Transparente Bereiche](#effects/effect-alpha).
- Glow und Light Rays setzen mit Absicht Licht um das Objekt herum.
- Schweife und Bewegungsunschärfe füllen ein wenig vom leeren Bereich.
- Ein Objekt mit Deckkraft unter 1 leuchtet auch schwächer.
- Vorschaubilder in der Bibliothek sind immer deckend gezeichnet.

## Durchscheinende Objekte {#translucent-objects}

Ein Objekt ist durchscheinend, wenn seine Deckkraft unter 1 liegt oder wenn das Material in der Datei gemischt wird. Solche Objekte werden nach den festen gezeichnet. Wie sie übereinander liegen, bestimmt Durchscheinende Objekte im Kasten Hintergrund der Szene:

| Auswahl | Wie sie zeichnet | Was dabei falsch sein kann |
| --- | --- | --- |
| Pro Objekt sortiert (am Anfang eingestellt) | Von hinten nach vorn nach der Mitte jedes Objekts | Zwei Objekte, die sich durchdringen, liegen in einem Teil der Überlappung falsch herum. Dreht sich die Kamera, kann die Reihenfolge wechseln |
| Pro Objekt sortiert, stabile Reihenfolge | Dasselbe, aber die Reihenfolge wechselt nie nur wegen einer Drehung der Kamera | Objekte, die sich durchdringen, wie oben |
| Gewichtet gemischt, ohne Sortierung | Alle in einem Durchgang, nahe Objekte zählen mehr | Die Farbe ist eine Näherung. Kostet bei 1920 x 1080 etwa 20 MiB mehr Grafikspeicher |

Schau dir deine Szene mit allen drei an, während sich die Kamera bewegt, und nimm, was am besten aussieht. Kann eine Grafikkarte Gewichtet gemischt nicht, gilt die stabile Reihenfolge, und das Protokoll sagt es.

## Die Alpha-Regel und die Ausgaben {#scene-alpha}

| Wo | Was du bekommst |
| --- | --- |
| Ebenen, Effekte und die Mischung der Ebenen | Transparenz funktioniert, weiche Ränder haben keinen dunklen oder hellen Saum |
| Ausgabefenster, Spout, NDI, Live-Aufnahme | Keine Transparenz. Leere Bereiche sind schwarz |
| Offline-Render mit Transparenter Hintergrund | Transparenz, in ProRes 4444, HAP Alpha, FFV1 oder VP9 |

Für ein Video mit Transparenz mach einen [Offline-Render](#recording/record-offline). Für Entwickler: Bilder im Programm sind vormultipliziert (premultiplied).

# Text, Partikel und Effektketten {#generators}

Drei Werkzeuge für eigene Inhalte, ohne Videoprogramm und ohne Shader: Text-Clips für Namen und Botschaften, Partikel-Clips für Funken, Schnee und Konfetti und Effektketten, die einen Satz Effekte für später merken. Text und Partikel sind ganz normale Clips. Du legst sie in eine Zelle, mischst sie über andere Ebenen und gibst ihnen Effekte.

Dazu passen: [Eigene Clips und 3D-Szenen](#own-content), [Effekte](#effects), [Deine eigenen Shader](#shaders), [Der Clip Creator](#creator)

## Das Fenster {#generators-window}

Creator, Text und Partikel... öffnet ein Fenster mit den Reitern Text und Partikel. Creator, Effektketten... öffnet das Fenster für Ketten. Es geht auch mit dem Knopf Effektketten... unter den Effekten einer Ebene oder des Masters auf.

![Der Reiter Text im Fenster Text und Partikel mit einer Vorschau](generators.webp)

### Den Namen eines DJs auf die Leinwand bringen {#text-first}

1. Wähl Creator, Text und Partikel... und dort den Reiter Text.
2. Tipp den Namen ein. Such eine Schrift aus und stell die Größe ein.
3. Wähl eine Animation, zum Beispiel Schreibmaschine oder Neon. Die Vorschau bewegt sich zur laufenden Musik.
4. Gib unter Speichern einen Namen ein und drück Als Clip speichern.
5. Der Clip steht in der Bibliothek unter dem Filter Generatoren. Zieh ihn auf die oberste Ebene und spiel ihn ab.
6. Pass ihn mit Deckkraft und Mischmodus dieser Ebene ins Bild ein.

Ändern kannst du ihn später mit Bearbeiten... im Clip-Fenster. Speicherst du, ändert sich der Clip sofort, auch während er läuft.

## Text-Clips {#text-clips}

Der Hintergrund eines Textes ist durchsichtig, die Ebene darunter bleibt um die Buchstaben herum sichtbar.

| Einstellung | Was sie macht |
| --- | --- |
| Das Textfeld | Bis zu 1000 Zeichen und 40 Zeilen. Zeilenumbrüche bleiben, wo du sie setzt |
| Schrift | Die Schriften deines Systems und deine eigenen, siehe [Schriften und Zeichen](#generators/text-fonts) |
| Größe | Höhe des Textes als Anteil am Bild (0,02 bis 0,9) |
| Zeilenabstand, Buchstabenabstand, Paarweises Kerning | Der Abstand zwischen Zeilen, zwischen Buchstaben und das feine Einpassen von Buchstabenpaaren |
| Umbruchbreite | Bei dieser Breite brechen Zeilen um. Bei 0 wird nicht umbrochen |
| Position X, Position Y, Drehung | Wo der Text sitzt und wie weit er gedreht ist |
| Waagerechte und senkrechte Ausrichtung | Links, Mitte, Rechts und Oben, Mitte, Unten |
| Schatten | Wie stark der Schatten ist |
| Farbe | Ebenenfarbe, Weiß oder Regenbogen |

### Animationen {#text-animations}

| Einstellung | Was sie macht |
| --- | --- |
| Animation | Schreibmaschine, Einblenden, Nach oben gleiten, Welle, Pulsieren, Dem Audiopegel folgen, Hüpfen, Hereindrehen, Hineinzoomen, Hereinfallen, Ticker, Neon oder Fly through |
| Animationstempo, Animationsstärke | Wie schnell und wie stark |
| Animieren | Die Bewegung läuft pro Zeichen, pro Wort, pro Zeile oder für den ganzen Text |
| Reihenfolge | Vom Anfang, vom Ende, aus der Mitte oder zufällig |
| Pause zwischen den Teilen | Zeit zwischen zwei Teilen. 0 nimmt das Timing der Animation |

Die Animationen laufen nach der Uhr von NyrexVJ und bleiben im Takt.

### Live-Werte im Text {#text-live}

Schreib eines davon in den Text, und es wird beim Spielen ausgefüllt:

| Du tippst | Das steht im Bild |
| --- | --- |
| `{time}`, `{seconds}`, `{date}` | Die Uhrzeit, die Sekunden, das Datum |
| `{countdown 22:00}` | Die Zeit, die bis 22:00 Uhr bleibt |
| `{bpm}`, `{beat}`, `{bar}` | Das Tempo und die Stelle in der Musik |
| `{timecode}` | Der laufende Timecode |
| `{subtitle name.srt}` | Die Zeile einer Untertiteldatei aus dem Ordner `subtitles` im Datenordner, zur Clipzeit oder zum Timecode |
| `{web URL}` | Der Text einer Webadresse, alle 30 Sekunden neu gelesen |
| `{web URL schlüssel}` | Ein Wert aus der JSON-Antwort dieser Adresse |

> Tipp: Ein Countdown bis zum Anfang der Show ist ein einziger Text-Clip mit `{countdown 22:00}` in großer Schrift. Leg ihn in die erste Spalte.

## Schriften und Zeichen {#text-fonts}

Schriften-Ordner öffnen zeigt den Ordner für deine eigenen `.ttf`-, `.otf`- und `.ttc`-Dateien. Umlaute, Akzente, Griechisch, Kyrillisch, Japanisch und Chinesisch gehen, solange die Schrift die Zeichen hat.

Fehlt der Schrift ein Zeichen, steht dort ein Fragezeichen, und das Fenster sagt es. Arabische und indische Schriften, Text von rechts nach links, Ligaturen und farbige Emojis gehen nicht.

> Warnung: Nimm nur Schriften aus Quellen, denen du vertraust. Eine Schrift ist eine Datei, die ein Programm lesen muss, und eine manipulierte kann Schaden anrichten.

## Partikel-Clips {#particle-clips}

Ein Partikel-Clip zeigt viele kleine Punkte, die an einem Ort entstehen, sich bewegen und verblassen. Sparks, Snow, Embers, Fountain, Confetti und Bubbles sind schon dabei.

1. Öffne den Reiter Partikel und wähl oben einen davon aus.
2. Dreh an den Werten, bis es passt. Die Vorschau zeigt es sofort.
3. Gib einen Namen ein und drück Als Clip speichern.

| Gruppe | Einstellungen |
| --- | --- |
| Ausstoß | Partikel pro Sekunde (0 bis 2000), Stoß bei jedem Beat (0 bis 500), Lebensdauer (0,2 bis 10 Sekunden) |
| Bewegung | Geschwindigkeit, Richtung, Streuung, Schwerkraft, Luftwiderstand, Turbulenz, Wirbel |
| Look | Größe, Größe am Ende, Einblenden, Weichheit, Farbe, Licht addieren (Leuchten) |
| Quelle | Form (Punkt, Reihe, Ring, Rechteck), Ursprung X und Y, Ausdehnung, Zufallswert |
| Musik | Pegel fügt Partikel hinzu, Pegel vergrößert Partikel, Pegel beschleunigt Partikel |

Mehrere Werte haben dazu eine Abweichung, damit nicht jedes Partikel gleich aussieht. Soll Konfetti nur auf den Beat kommen, stell Partikel pro Sekunde auf 0 und nimm Stoß bei jedem Beat. Mit demselben Zufallswert bekommst du jedes Mal dieselbe Bewegung.

## GPU-Partikel {#gpu-particles}

Die Grafikkarte kann die Partikel selbst bewegen. Dann passen bis zu 1.048.576 hinein statt 16.384. Die drei eingebauten Clips GPU Nebula, GPU Beat Burst und GPU Rain nutzen das.

Das ist experimentell und am Anfang aus. Schalt es unter Einstellungen, Leistung, Text und Partikel mit Experimentelle GPU-Partikel ein, und teste es vor einer Show auf deinem Rechner.

| Einstellung | Was sie macht |
| --- | --- |
| Auf der Grafikkarte laufen lassen | Im Reiter Partikel unter Grafikkarte. Die Datei merkt es sich |
| Partikel-Vorrat | Wie viele Partikel die Karte vorhält, 1.024 bis 1.048.576. Ist er voll, werden die ältesten wieder benutzt |
| Partikel pro Sekunde, Stoß bei jedem Beat | Bis zu 200.000 pro Sekunde und 100.000 bei jedem Beat |
| Grafikspeicher für GPU-Partikel | Unter Einstellungen, Leistung: 8 bis 512 MB für alle GPU-Clips zusammen, am Anfang 64 MB. Das reicht für etwa eine Million Partikel |

![Der Reiter Partikel mit dem Clip GPU Nebula, der auf der Grafikkarte läuft](gpu-particles.webp)

Ist die Einstellung aus oder kann die Grafikkarte es nicht, läuft der Clip mit weniger Partikeln auf dem Prozessor, und das Fenster sagt, warum.

## Grenzen, die die Show schützen {#generator-limits}

| Was | Grenze |
| --- | --- |
| Lebende Partikel pro Ebene | Am Anfang 2048. Einstellungen, Leistung, Text und Partikel, Partikel-Obergrenze pro Ebene: 64 bis 16.384 |
| Mehr Partikel als das | Neuere fallen weg, und das Fenster zählt sie |
| Ein Text | 1000 Zeichen, 40 Zeilen |
| Dateien | Je 32 KiB, 64 von jeder Art |

Ein Clip, der auf keiner Ebene liegt, kostet nichts. Ist eine Textdatei, eine Partikeldatei oder eine Schrift kaputt, bleibt nur dieser Clip leer und sagt, warum.

## Effektketten {#effect-chains}

Eine Kette merkt sich alle Effekte einer Ebene oder des Masters mit ihren Einstellungen und ihrer Reaktion auf die Musik. Nimm sie für deine Lieblingslooks, und gib sie als Datei weiter.

### Eine Kette speichern und benutzen {#chain-steps}

1. Stell die Effekte einer Ebene ein und drück darunter Effektketten....
2. Gib unter Aktuelle Effekte als Kette speichern einen Namen ein, wenn du willst auch eine Kurzbeschreibung, und drück Kette speichern.
3. Später wählst du unter Gilt für eine Ebene oder den Master und dann die Kette.
4. Mit Vorschau zeigen siehst du sie auf einem Testbild.
5. Drück Anwenden, um die Effekte dieser Ebene zu ersetzen, oder Als Rack hinzufügen, um die Kette hinter die vorhandenen Effekte zu hängen, mit eigener Deckkraft und eigenem Bypass.

`Strg+Z` nimmt es zurück. Die Suche findet Ketten nach Name, Beschreibung oder Effekt.

![Das Fenster Effektketten mit der Liste, der Suche und der Vorschau](effect-chains.webp)

### Eine Kette weitergeben {#chain-share}

Exportieren schreibt die Kette in einen Ordner oder eine Datei mit der Endung `.nyxchain`. Kettendatei importieren liest eine ein. Benutzt eine Kette einen Effekt, den dein Rechner nicht hat, zum Beispiel einen Knoten-Effekt von jemand anderem, nennt das Fenster ihn und lässt den Platz leer. In einer Kettendatei stehen nur Werte, nichts darin wird je ausgeführt.

## Dateien und Weitergeben {#generator-files}

| Datei | Ordner im Datenordner | Was darin ist |
| --- | --- | --- |
| `.nyxtext` | `texts` | Ein Text-Clip |
| `.nyxpart` | `particles` | Ein Partikel-Clip |
| `.nyxchain` | `chains` | Eine Effektkette |
| `.ttf`, `.otf`, `.ttc` | `fonts` | Deine eigenen Schriften |

> Hinweis: Ein Show-Paket enthält diese Dateien nicht. Kopier sie von Hand auf den anderen Rechner, siehe [Show auf einen anderen PC bringen](#move-show).

# Deine eigenen Shader {#shaders}

Ein Shader ist ein kleines Programm, das die Grafikkarte für jeden Pixel des Bildes ausführt. In NyrexVJ kann eine Shader-Datei ein Clip, ein Effekt, ein Deck-Übergang oder ein Material für 3D-Objekte werden. Du kannst Dateien von Shadertoy und ISF laden oder im Editor des Programms eigene schreiben.

Dazu passen: [Eigene Übergänge](#decks/custom-transitions), [Der Knoten-Effekt-Editor](#nodes), [Glas und eigene Materialien](#creator/creator-glass), [Eigene Clips und 3D-Szenen](#own-content)

## Einen Shader-Clip machen {#shader-clip}

1. Zieh eine `.glsl`-, `.frag`- oder `.fs`-Datei auf das Fenster oder leg sie in den Shader-Ordner.
2. Sie steht in der Bibliothek als Shader: Dateiname unter dem Filter Shader.
3. Leg sie in eine Zelle und spiel sie ab.

Keine Datei zur Hand? Bibliothek, Beispiel-Shader erstellen schreibt eine kleine, und Creator, Shader-Editor hat fertige Vorlagen.

Du kannst die Datei auch in jedem Texteditor bearbeiten. NyrexVJ schaut einmal pro Sekunde in den Ordner und lädt eine gespeicherte Änderung, während der Clip läuft. Lässt sich der Shader nicht kompilieren, bleibt der Clip dunkel, und das Clip-Fenster zeigt die Meldung in Rot mit der Zeilennummer.

## Einen Shader Schritt für Schritt schreiben {#shader-writing}

Dieser Abschnitt führt dich durch einen ersten eigenen Shader. Du brauchst keine Programmiererfahrung, nur etwas Geduld mit Klammern und Semikolons.

1. Öffne Creator, Shader-Editor und drück Neu. Wähl die Vorlage Starter mit Steuerungen. Jeder neue Shader beginnt mit einem Kopf wie diesem:

   ```glsl
   #pragma nyrexvj name "Mein erster Shader"
   #pragma nyrexvj author "NyrexFur"
   #pragma nyrexvj info "Ringe, die mit dem Beat pulsieren"
   #pragma nyrexvj category "Abstrakt"
   ```

   Autor und Info stehen im Clip-Fenster des Clips, und der Shader-Editor zeigt alle vier über dem Text. Alle vier Zeilen sind freiwillig. Info-Kopfzeile hinzufügen im Editor setzt sie über eine ältere Datei.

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

4. Gib ihm Farbe. `pal(t)` gibt eine Farbe aus der Palette der Ebene, der Clip folgt also Farbe A, Farbe B und Regenbogen der Ebene:

   ```glsl
       fragColor = vec4(pal(length(p) + uTime * 0.1) * ring, 1.0);
   ```

5. Füg Regler hinzu. Eine Zeile `#pragma nyrexvj param width float "Width" 0.005 0.1 0.02` macht einen Schieber namens Width von 0.005 bis 0.1, der bei 0.02 beginnt; im Code schreibst du einfach `width`. Die Regler stehen im Clip-Fenster. Siehe [Regler für deinen Shader](#shaders/shader-controls).

6. Speicher. Die Datei kommt in den Shader-Ordner, und der Clip erscheint unter seinem Namen in der Bibliothek. Zieh ihn auf eine Zelle und spiel ihn ab.

Der Editor markiert jeden Fehler in seiner Zeile. Die häufigsten sind ein fehlendes Semikolon am Zeilenende, `1`, wo eine Kommazahl gebraucht wird (schreib `1.0`), und ein `vec2`, das mit einem `vec3` gemischt wird. Das Menü Referenz listet jeden Namen, den du benutzen kannst, mit einer kurzen Erklärung, und ein Klick setzt den Namen in deinen Code.

Die Vorlagen sind ein guter zweiter Schritt: Neon-Tunnel (3D) und Raymarching-Formen (3D) zeigen 3D mit Ray Marching, Transparenter Hintergrund zeigt, wie man Alpha schreibt, Zwei Durchgänge mit Puffer zeigt einen Puffer, der das letzte Bild behält, und Shadertoy-Stil zeigt, wie man einen Shader von Shadertoy einfügt.

## Der Shader-Ordner {#shader-folder}

Bibliothek, Shader-Ordner öffnen zeigt ihn. Es ist der Ordner `shaders` im [Datenordner](#files/data-where).

| Regel | Einzelheiten |
| --- | --- |
| Dateien | `.glsl`, `.frag` und `.fs`, bis zu 128 Dateien mit je bis zu 256 KiB |
| Name | Presets und Sessions merken sich einen Shader-Clip über seinen Dateinamen. Benenn eine Datei nicht um, die eine Show benutzt |
| Gelöschte Dateien | Der Clip bleibt in der Liste, mit dem Hinweis, dass die Datei fehlt |
| Zeilen mit `#version` | Werden entfernt, eine Datei darf also ihre eigene behalten |
| Umlaute in Kommentaren | Sind in Ordnung, sie werden vor dem Kompilieren durch Leerzeichen ersetzt |

Eine Datei ohne `void main()` und ohne `mainImage` steht mit einer Meldung in der Liste, die das sagt.

## Zwei Stile {#shader-styles}

NyrexVJ erkennt selbst, welchen Stil eine Datei hat.

| Stil | Daran erkennst du ihn |
| --- | --- |
| NyrexVJ-Stil | Er hat `void main()` und setzt `fragColor` |
| Shadertoy-Stil | Er hat eine Funktion `mainImage` und kein `void main()` |

### Namen im NyrexVJ-Stil {#shader-names}

Diese Namen sind sofort nutzbar, du musst nichts deklarieren:

| Name | Was es ist |
| --- | --- |
| `vUv` | Die Position im Bild, von 0 bis 1 |
| `uRes` | Die Größe des Bildes in Pixeln |
| `centered()` | Die Position von etwa -1 bis 1 mit dem richtigen Seitenverhältnis. Sie folgt dem Regler Skalierung |
| `uTime` | Die Zeit in Sekunden. Sie folgt Geschwindigkeit und Pause der Ebene |
| `uBeat`, `uBpm` | Der Beat-Zähler und das Tempo |
| `uColorA`, `uColorB`, `uRainbow` | Die Farben der Ebene. `duo(t)` mischt die beiden Farben, `pal(t)` liefert die Palette (den Regenbogen, wenn er an ist) und `rainbow(t)` den Regenbogen |
| `uAudio`, `uKick` | Ein `vec4` mit Bass, Mitten, Höhen und Pegel, je von 0 bis 1, und der Kick |
| `spec(x)`, `wave(x)` | Das Spektrum bei x von 0 bis 1 und die Wellenform von -1 bis 1 |
| `PI`, `hash21`, `h22`, `vnoise`, `fbm`, `ss`, `rot`, `sdBox` | Helfer. `ss` ist ein Smoothstep, der bei gleichen Kanten sicher ist |

Gib deiner eigenen Funktion oder Variablen keinen dieser Namen, der Compiler meldet sonst eine Neudefinition.

### Shader von Shadertoy {#shader-shadertoy}

1. Kopier den Code eines Shaders, der nur einen Reiter Image hat.
2. Drück im Shader-Editor Neu, Shadertoy-Stil und ersetz das Beispiel damit.
3. Speicher ihn unter einem Namen.

| Name | Was es in NyrexVJ ist |
| --- | --- |
| `iResolution`, `iTime`, `iFrame`, `iTimeDelta`, `iSampleRate` | Wie bei Shadertoy |
| `iChannel0` | Der Ton: `vec2(x, 0.25)` ist das Spektrum und `vec2(x, 0.75)` die Wellenform |
| `iMouse` | Immer null |
| `iDate` | Ein fester Wert |
| `uBeat`, `uBpm`, `uColorA`, `uColorB`, `uAudio`, `uKick` | Funktionieren auch, die Hilfsfunktionen nicht |

Ohne eine Zeile mit `#pragma nyrexvj` ist das Bild deckend, und das Alpha, das du schreibst, wird ignoriert. Ein Shader mit Puffern braucht die Zeilen aus dem nächsten Abschnitt. Prüf die Lizenz eines Shaders, bevor du ihn öffentlich benutzt.

Die vollständige Liste der Namen, Helfer und Grenzen steht in docs/SHADERS.md des Projekts.

## Transparenz und mehrere Durchgänge {#shader-passes}

Zeilen, die mit `#pragma nyrexvj` beginnen, sagen dem Programm, was eine Datei kann. Eine falsch geschriebene Zeile ist ein Fehler mit ihrer Zeilennummer, ein Tippfehler schaltet also nicht stillschweigend eine Funktion ab.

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

### Was ein Kanal lesen kann {#shader-channels}

| Quelle | Was es ist |
| --- | --- |
| `audio` | Spektrum und Wellenform. Der Standard für Kanal 0 |
| `buffer a` bis `buffer d` | Das Bild eines Puffers |
| `media "Image: name"`, `media "Video: name"` | Ein Bild oder Video der Bibliothek, über seinen Clip-Namen oder seinen Dateinamen |
| `picture` | Das Bild der Ebene, nur in einem Filter |
| `none` | Transparentes Schwarz |

Nach der Quelle kannst du `nearest` oder `linear` (Standard) und `clamp` (Standard) oder `repeat` anfügen.

### Wie die Durchgänge laufen {#shader-order}

Die Durchgänge laufen einmal pro Bild in der Reihenfolge Buffer A, B, C, D und dann Image, wie bei Shadertoy. Ein Durchgang, der einen Puffer liest, der in diesem Bild schon gezeichnet wurde, sieht das neue Bild. Ein Durchgang, der sich selbst oder einen späteren Puffer liest, sieht das Bild des vorigen Frames. Puffer halten Farbe als 16-Bit-Fließkommazahl, Werte über 1 und unter 0 bleiben also von Bild zu Bild erhalten.

- `iResolution` ist die Größe des Durchgangs, in dem du bist, `iChannelResolution[N]` die Größe dessen, was Kanal N liest, und `iChannelTime[N]` die Shader-Zeit. Im NyrexVJ-Stil heißen dieselben Namen `uChannel0` bis `uChannel3`, `uChannelRes[4]`, `uChannelTime[4]`, `uFrame` und `uDelta`.
- `iFrame` zählt die Bilder, die dieser Shader seit dem Start gezeichnet hat, und `iTimeDelta` ist der Schritt der Shader-Zeit (er folgt der Geschwindigkeit und ist bei Pause null). Ein Trigger, ein Deck-Wechsel und eine Ebene, die kurz versteckt war, starten die Puffer und `iFrame` neu. Die Puffer sind danach transparentes Schwarz.
- Skalierung zoomt nur den Bild-Durchgang, die Puffer behalten ihren eigenen Bildschirmraum.
- Ein Video, das als Kanal benutzt wird, wird mit der Shader-Zeit gezeichnet. Spiel dasselbe Video nicht gleichzeitig in einer Ebene, denn beide würden das Video an verschiedene Positionen ziehen.

### Grenzen mehrerer Durchgänge {#shader-pass-limits}

- Eine Datei kann bis zu 4 Puffer, 4 Kanäle pro Durchgang und 4 verschiedene Bilder oder Videos haben.
- Puffer brauchen Grafikspeicher. Jeder Puffer besteht aus zwei Bildern (dem aktuellen und dem vorigen) mit 8 Byte pro Pixel, 4 Puffer bei 1920 x 1080 brauchen also etwa 133 MB für jede Ebene, die so einen Shader zeigt. Alle Shader-Puffer zusammen bleiben innerhalb eines Budgets von 512 MiB. Passt ein neuer Puffer nicht hinein, läuft er kleiner, bis zu einem Viertel der Größe, und das Clip-Fenster sagt es. Passt auch das nicht, bleibt die Ebene transparent, das Clip-Fenster zeigt den Grund und die anderen Ebenen laufen weiter.
- Puffer werden freigegeben, wenn der Shader 240 Bilder lang nicht gezeichnet wurde (etwa vier Sekunden bei 60 Bildern pro Sekunde), bei einem Neuladen und wenn sich die Bildgröße ändert. Einstellungen, Leistung zeigt den Speicher, den sie belegen, in der Zeile Shader-Puffer.
- Ein Fehler in einem Durchgang wird mit dem Namen des Durchgangs (`Buffer B:`) und der Zeilennummer deiner Datei gemeldet.

Nicht unterstützt: Maus- und Tastatureingabe, Webcam, Cubemaps und 3D-Texturen, Mipmap-Abtastung, Sound-Shader und Live-Eingänge (NDI, Kamera, Spout) als Kanal.

## ISF-Dateien {#isf}

ISF-Dateien, das Format von VDMX und anderen mit einem Kopf zwischen `/*{` und `}*/`, werden aus demselben Ordner gelesen. Eine Datei mit einem Eingang `inputImage` wird zu einem Effekt namens ISF: Dateiname. Jede andere ISF-Datei wird zu einem Clip. Die Eingänge der Datei erscheinen als Regler im Clip-Fenster oder als die Regler des Effekts. Eine ISF-Datei mit den Eingängen `startImage` und `endImage` ist ein Deck-Übergang und erscheint in der Übergangsliste (siehe [Eigene Übergänge](#decks/custom-transitions)). Was eine ISF-Datei nicht kann, wie Vertex-Shader und Audio-Eingänge, steht im Clip-Fenster.

### Was gelesen wird {#isf-read}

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
| `IMPORTED` | Ein Bild aus der Bibliothek, gefunden über den Dateinamen ohne Endung (als `Image: name`). Kopier das Bild unter diesem Namen in den Medien-Ordner. |
| `PASSES` mit `TARGET` | Die Ziele werden in der Reihenfolge der Datei zu den Puffern A bis D. Puffer bleiben immer zwischen den Bildern erhalten und sind immer 16-Bit-Fließkomma, `PERSISTENT` und `FLOAT` brauchen also keine Einstellung. Der letzte Durchgang hat kein `TARGET` und ist das Bild, das gezeigt wird. |
| `WIDTH`, `HEIGHT` eines Durchgangs | Berechnet aus `$WIDTH`, `$HEIGHT` und den Namen von Float-Eingängen mit `+ - * /`, Klammern, `floor`, `ceil`, `round`, `abs`, `min` und `max`. Ein fester Anteil des Bildes (zum Beispiel `$WIDTH/2`) wird zur Skalierung des Puffers, von einem Viertel bis zur vollen Größe. |
| `PASSINDEX`, `TIME`, `TIMEDELTA`, `FRAMEINDEX`, `RENDERSIZE`, `isf_FragNormCoord`, `IMG_PIXEL`, `IMG_NORM_PIXEL`, `IMG_THIS_PIXEL`, `IMG_THIS_NORM_PIXEL`, `IMG_SIZE`, `texture2D`, `gl_FragColor` | Unterstützt. `TIME` ist die Shader-Zeit, die Geschwindigkeit und Pause folgt. Das Alpha von `gl_FragColor` wird als gerades Alpha benutzt. |

### Was nicht geht {#isf-missing}

- **Vertex-Shader und altes OpenGL.** Nur der Fragment-Teil wird gelesen, und NyrexVJ benutzt OpenGL 3.3. Eine Datei, die `varying`, `attribute`, `isf_vertShaderInit`, `gl_TexCoord`, `gl_Vertex`, die alten Matrizen, `ftransform`, `sampler2DRect` oder `texture2DRect` benutzt, wird mit dem Namen des ersten gefundenen abgelehnt. `.vs`-Dateien werden nicht gelesen.
- **Audio-Eingänge, Cubemaps und andere Bild-Eingänge.** Die Eingänge `audio` und `audioFFT`, Cubemap-Importe und andere Bild-Eingänge als `inputImage` lesen transparentes Schwarz. Der Shader läuft trotzdem, und das Clip-Fenster listet jeden einzelnen auf.
- **Das Datum.** `DATE` hat einen festen Wert (Jahr 2026, Monat 1, Tag 1, 0 Sekunden).
- **Zu viele Regler.** Mehr als 8 Regler oder 16 Zahlen: Der Rest behält die Standardwerte, und die Datei funktioniert weiter.
- **Puffergrößen.** Eine Größe, die kein fester Anteil des Bildes ist (eine feste Pixelgröße, verschiedene Faktoren für Breite und Höhe, ein Ausdruck, der nicht verstanden wird), benutzt die volle Bildgröße, und das Clip-Fenster sagt es.
- **Zu viele Puffer oder Bilder, und reservierte Namen.** Mehr als 4 Puffer oder mehr als 4 verschiedene Bilder (Puffer, importierte Bilder und das Filterbild zusammen) in einer Datei werden abgelehnt. Ebenso ein Eingangsname, den GLSL 3.30 reserviert (`filter`, `input`, `long`, `common`, `smooth` und so weiter), oder ein Name von NyrexVJ oder von ISF, mit dem Namen in der Meldung.

### Grenzen und Fehler {#isf-limits}

Der Kopf darf bis zu 64 KiB groß sein, mit höchstens 64 Eingängen, 16 Durchgängen, 8 importierten Bildern und 8 Kategorien. Ein Fehler im Kopf wird mit der Zeilennummer im Kopf gemeldet, ein Fehler im Shader mit der Zeilennummer der Datei. Eine Datei, die scheitert, bleibt mit ihrer Meldung in der Liste, und alle anderen Ebenen und Effekte laufen weiter.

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
- In einem Bildfilter sind es die Regler des Effekts, sie können der Musik, LFOs und Makros folgen, siehe [Bildfilter](#shaders/shader-filters). Die Regler eines Clips stellst du von Hand ein: Audio, LFOs, MIDI und OSC können sie nicht bewegen.

> Hinweis: Shader-Dateien sind Programme für deine Grafikkarte. Ein Shader kann nur zeichnen: Er kann keine Dateien lesen und das Netzwerk nicht benutzen. Aber ein kaputter oder sehr schwerer Shader kann das Bild ausbremsen, einfrieren oder den Grafiktreiber zurücksetzen, und unter Windows kann ein Zurücksetzen auch NyrexVJ schließen. NyrexVJ kann eine Zeichnung nicht anhalten, die die Grafikkarte schon begonnen hat.

## Bildfilter {#shader-filters}

Eine Datei mit der Zeile `#pragma nyrexvj filter` ist ein Effekt und kein Clip. Sie erscheint in der Effektliste als ISF: Dateiname (jede Filter-Datei bekommt diesen Namen, egal in welchem Stil) und nicht in der Bibliothek. Das Bild der Ebene, alles vor diesem Effekt im Rack, ist der Eingang: `#pragma nyrexvj channel 0 picture` liest es als `iChannel0`, im NyrexVJ-Stil als `uChannel0`.

- Das Ergebnis wird mit der Stärke des Effekts mit dem Eingang gemischt, ein Filter blendet also wie jeder andere Effekt ein und aus, und das Gate der Musikreaktion benutzt diese Stärke. Deckkraft und Mischen des Slots werden nach deinem Filter angewendet, im selben Durchgang.
- Die Regler der Arten float, int, bool und list werden zu den Reglern des Effekts, mit dem Label und dem Standard aus der Datei. Sie werden mit Presets gespeichert und können wie jeder Effekt-Regler Audio, LFOs und Makros folgen. Punkte und Farben behalten den Wert aus der Datei.
- Ein Filter kann wie ein Clip Puffer und mehrere Durchgänge haben. Seine Puffer werden je Effekt-Slot gehalten, nach vier Sekunden ohne Gebrauch freigegeben und zählen im Budget von 512 MiB mit.
- Ein Fehler bleibt beim Effekt: Das Bild läuft unverändert durch, das Effektfeld zeigt die Meldung in Rot mit der Zeilennummer der Datei, und die anderen Effekte und Ebenen laufen weiter.
- Eine Filter-Datei, die gar nicht gelesen werden kann (ein Fehler im ISF-Kopf, eine nicht unterstützte Funktion), lässt sich nicht von einem Clip unterscheiden.

## Übergänge als Shader-Dateien {#shader-transitions}

Eine Datei mit der Zeile `#pragma nyrexvj transition` ist ein Deck-Übergang. Sie erscheint in den Übergangslisten unter Deine Übergänge und nicht in der Bibliothek oder in der Effektliste. Bis zu 32 Übergangs-Dateien stehen neben den eingebauten in der Liste. Wie du einen wählst, steht in [Eigene Übergänge](#decks/custom-transitions). Das ist ein vollständiges Beispiel:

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
| `colFrom(uv)` | Das fertige Bild des ausgehenden Decks: alle Ebenen, Effekte, Farbe und der Look des Decks. |
| `colTo(uv)` | Dasselbe für das eingehende Deck. |
| `uFrom`, `uTo` | Die beiden Sampler dahinter (`uChannel0` und `uChannel1`). |

Die Namen `uProgress`, `uFrom`, `uTo`, `colFrom` und `colTo` können nicht für eigene Regler benutzt werden.

- Die Datei hat genau einen Bild-Durchgang. Puffer, `picture`, Medien-Kanäle, `alpha` und `filter` werden mit einer Meldung abgelehnt. Die Zeilen `channel 0 from` und `channel 1 to` hat eine Übergangs-Datei von selbst, sie werden nicht geschrieben.
- Das Ergebnis ist immer deckend. Welches Alpha die Datei auch schreibt, das Bild geht mit Alpha 1 hinaus, weil das Bild eines Decks deckend ist, bevor es den Übergang erreicht.
- Regler mit `param` funktionieren wie in einem Clip. Ihre Werte werden mit den Deck-Einstellungen gespeichert und erscheinen im Trigger-Fenster unter Shader-Regler.
- Eine ISF-Datei mit den Eingängen `startImage` und `endImage` und einem Float-Eingang `progress` wird ebenfalls als Übergang gelesen, und `progress` wird zu `uProgress`. Sie darf nicht zusätzlich ein `inputImage` haben, Bilder importieren oder Durchgänge mit einem `TARGET` benutzen.
- Eine Datei mit einem Fehler bleibt in der Liste, mit `(!)` markiert, und zeigt ihre Meldung in Rot.
- Ist die Datei weg, in etwas verändert, das kein Übergang ist, oder lässt sie sich nicht kompilieren, benutzt der Deck-Wechsel den eingebauten Übergang, der daneben gewählt ist, die Meldung bleibt sichtbar und sonst ändert sich nichts.

Ein neuer Deck-Wechsel, während ein Übergang läuft, friert das Bild ein, das du siehst, und blendet von dort aus über, egal welche Art lief und welche Art beginnt. Ein Übergang lässt sich auch aus Knoten bauen, siehe [Übergänge aus Knoten](#nodes/nodes-transitions). Der Ordner `docs/shaders/` hat zwei Beispiele: `transition_iris.glsl` (ein sich öffnender Kreis mit weichem Rand und einer Mitte, die du verschieben kannst) und `isf_transition_slide.fs` (ein ISF-Übergang, der das neue Bild von einer von vier Seiten hereinschiebt).

## Der Shader-Editor {#shader-editor}

Creator, Shader-Editor öffnet ein Fenster mit dem Text links, einer Live-Vorschau rechts und der Liste der Probleme unter dem Text. Für die Datei eines Clips drückst du im Clip-Fenster Im Shader-Editor bearbeiten.

| Knopf oder Menü | Was er macht |
| --- | --- |
| Neu | Beginnt mit einer Vorlage: Starter mit Steuerungen, NyrexVJ-Stil, Neon-Tunnel (3D), Shadertoy-Stil, Raymarching-Formen (3D), Transparenter Hintergrund, Zwei Durchgänge mit Puffer, 3D-Material: Glas oder 3D-Material: Leuchtrand |
| Öffnen | Eine Datei aus dem Shader-Ordner |
| Speichern, Speichern unter | Schreibt in den Shader-Ordner. Ein Clip, der die Datei nutzt, lädt von selbst neu |
| Von Festplatte neu laden | Verwirft deine Änderungen und liest die Datei neu |
| Jetzt kompilieren (`F5`) | Kompiliert sofort |
| Live-Vorschau | Schaltet die Vorschau und das Kompilieren ab |
| Einfügen, Referenz | Fertige Funktionen und jeder Name, den ein Shader benutzen kann |
| Info-Kopfzeile hinzufügen | Setzt die vier Zeilen mit Name, Autor, Info und Kategorie nach oben |

### Während du tippst {#shader-typing}

Etwa eine halbe Sekunde nach dem letzten Tastendruck wird der Shader kompiliert. Ein Fehler ist in seiner Zeile rot markiert und steht unter dem Text in der Liste. Ein Klick darauf springt zur Zeile. Das letzte funktionierende Bild bleibt stehen, bis der Text wieder kompiliert, und laufende Clips ändern sich nie, bevor du speicherst.

Ein sehr langsamer Shader wird in der Vorschau nur alle paar Bilder gezeichnet, und einer, der mehr als 120 ms pro Bild braucht, wird angehalten, bis du Fortsetzen drückst. Bildfilter und Material-Shader zeigt die Vorschau nicht, und Kanäle mit Bildern oder Videos sind dort leer.

### Speichern {#shader-saving}

Ein Name darf Buchstaben, Ziffern, Leerzeichen und `- _ . ( )` enthalten, bis zu 64 Zeichen, und muss auf `.glsl`, `.frag` oder `.fs` enden. Hat ein anderes Programm die Datei inzwischen geändert, fragt der Editor, ob du deine Version behalten, die von der Festplatte laden oder eine Kopie speichern willst. Für ungespeicherten Text gibt es keine Sicherung, speicher also oft.

> Warnung: Ein Shader, der nie endet, kann den Grafiktreiber einfrieren, in der Vorschau wie in einem Clip, weil sich eine begonnene Zeichnung nicht abbrechen lässt. Bearbeite während einer Show keine Shader auf dem Show-PC.

## Suchen, Ersetzen, Zeilen und Bausteine {#shader-editor-tools}

| Taste | Was sie macht |
| --- | --- |
| `Strg+S`, `F5` oder `Strg+Enter` | Speichern, jetzt kompilieren |
| `Strg+Z`, `Strg+Y` | Rückgängig, Wiederherstellen |
| `Strg+F`, `Strg+H` | Suchen, suchen und ersetzen. `Enter` geht zum nächsten Treffer, `Umschalt+Enter` zum vorigen. Groß/klein beachten und Ganzes Wort grenzen die Suche ein |
| `Strg+G` | Zu einer Zeile gehen |
| `Strg+D` | Die Zeile oder die gewählten Zeilen verdoppeln |
| `Alt+Hoch`, `Alt+Runter` | Die Zeilen nach oben oder unten schieben |
| `Tab`, `Umschalt+Tab` | Einrücken, ausrücken |
| `Strg+/` | Eine Zeile zum Kommentar machen und zurück |
| `Strg` und Mausrad | Größerer oder kleinerer Text, 60 bis 250 Prozent |

Die Tasten zum Speichern und Kompilieren lassen sich unter Einstellungen, Tastenkürzel ändern. Die anderen gehören zum Text. Neben einer Klammer markiert der Editor ihr Gegenstück.

### Fertige Funktionen {#shader-snippets}

Im Menü Einfügen stehen 17 GLSL-Funktionen in fünf Gruppen. Ein Klick setzt die Funktion über die Hauptfunktion. Den Aufruf schreibst du selbst. Im Menü stehen die Namen in der Sprache der Oberfläche, hier in der Tabelle auf Englisch.

| Gruppe | Bausteine |
| --- | --- |
| Color | HSV to RGB, Cosine palette, Brightness of a color |
| Noise | Hash (random number), Value noise, Fractal noise (fbm) |
| Shapes | Circle distance, Box distance, Line segment distance, Soft edge from a distance, Smooth union |
| Space | Rotate 2D, Mirror into segments (kaleidoscope), Polar coordinates, Repeat space |
| Motion | Ease in and out, Pulse on the beat |

## Plugin-Effektformate {#shader-plugins}

Es gibt mehrere Wege, einen eigenen oder fremden Effekt in die Effektliste zu bekommen:

| Weg | Läuft auf | Name in der Effektliste |
| --- | --- | --- |
| Eine Shader-Datei mit `#pragma nyrexvj filter` oder ein ISF-Filter | Der Grafikkarte | ISF: Dateiname |
| Ein Knoten-Effekt, siehe [Der Knoten-Effekt-Editor](#nodes) | Der Grafikkarte | Node: Name |
| Ein FFGL-2-Effekt, siehe unten | Der Grafikkarte, innerhalb von NyrexVJ | FFGL: Name |
| Ein Video-Effekt-Plugin, siehe [Video-Effekte](#plugins/plugin-effects) | Dem Prozessor, ein bis drei Bilder zu spät | Der Name des Plugins |

Nimm zuerst einen Shader oder einen Knoten-Effekt. Die haben keine Verzögerung und reißen das Programm nicht so leicht mit wie ein Plugin. CLAP- und VST3-Plugins sind für Ton und stecken im [Clip-Ton](#video/clip-sound).

## FFGL-Plugins {#ffgl-plugins}

FFGL ist das Plugin-Format für Videoeffekte, das Resolume und andere VJ-Programme nutzen. NyrexVJ lädt Effekte der Version 2 (FFGL 2), die ein Bild nehmen. Quellen, Mischer und FFGL-1-Plugins werden mit dem Grund aufgelistet und nicht geladen.

1. Öffne Einstellungen, Plugins, FFGL-Plugins (experimentell) und hak FFGL-Plugins laden an.
2. Drück FFGL-Ordner öffnen und leg die Plugin-Dateien hinein. Unter Windows sind das 64-Bit-`.dll`-Dateien; unter Linux und macOS müssen sie für dieses System gebaut sein.
3. Drück Neu einlesen. Jede Datei erscheint mit ihrem Namen und wie viele ihrer Regler NyrexVJ nutzen kann, oder mit dem Grund, warum sie nicht geladen wurde.
4. Der Effekt steht jetzt in der Effektliste als FFGL: Name und funktioniert wie jeder andere Effekt, mit Deckkraft, Mischmodus, Bypass, Musik-Reaktion, Animation und Automation.

- Die ersten 16 Regler der Arten Zahl, ganze Zahl, Liste oder Schalter sind die Regler des Slots. Das eigene Fenster eines Plugins öffnet NyrexVJ nicht, die übrigen Regler behalten also ihren Standardwert.
- NyrexVJ gibt dem Plugin die Zeit, das Tempo und die Stelle im Takt, ein Effekt, der dem Beat folgt, kann also dem von NyrexVJ folgen.
- Die Einstellung wird im Effekt mit dem Namen des Plugins gespeichert. Auf einem Computer ohne das Plugin, oder mit ausgeschalteten FFGL-Plugins, zeigt der Slot Dieses FFGL-Plugin ist nicht geladen und lässt das Bild durch. Bis zu 64 Plugin-Dateien werden geladen.

> Warnung: Ein FFGL-Plugin zeichnet auf der Grafikkarte innerhalb von NyrexVJ. Ein fehlerhaftes kann das Programm einfrieren oder abstürzen lassen, und NyrexVJ kann es nicht aufhalten. Noch kein echtes FFGL-Plugin wurde ausprobiert, weder unter Windows noch auf einer Grafikkarte. Probier jedes Plugin vor einer Show aus.

## Was schiefgehen kann {#shader-trouble}

Die meisten Probleme zeigen sich als rote Meldung im Clip-Fenster oder im Effektfeld. Diese Tabelle listet, was du sehen kannst.

| Was du siehst | Was es bedeutet | Was du tun kannst |
| --- | --- | --- |
| Der Clip bleibt dunkel, und das Clip-Fenster zeigt eine Meldung in Rot mit einer Zeilennummer | Der Shader lässt sich nicht kompilieren. Die Nummer zählt ab der ersten Zeile deiner Datei. | Beheb diese Zeile und speicher die Datei. Ein Shader, der auf einem Computer funktioniert, kann auf einem anderen eine kleine Korrektur brauchen, weil Treiber nicht gleich streng sind, zum Beispiel bei `int` und `float`. |
| Der Compiler meldet eine Neudefinition | Deine Datei benutzt einen Namen, den NyrexVJ schon deklariert, etwa `PI`, `rot` oder `ss`. | Benenne deine Funktion oder Variable um. Für Code mit eigenen Helfern füg die Zeile `#pragma nyrexvj plain` hinzu. |
| "Die Datei hat Abschnitte, aber keinen Bild-Abschnitt (#pragma nyrexvj image)" | Die Datei hat Abschnitte `buffer` oder `common`, aber keiner sagt, welches Bild gezeigt wird. | Füg die Abschnittszeile `#pragma nyrexvj image` hinzu. |
| Eine Multipass-Ebene bleibt transparent, und das Clip-Fenster nennt das Videospeicher-Budget | Das Budget von 512 MiB für die Shader-Puffer ist aufgebraucht. | Benutz weniger Ebenen mit Puffern, gib den Puffern eine kleinere `scale` oder senk die Auflösung der Ebene. |
| Eine ISF-Datei bleibt mit einer Meldung in der Bibliothek oder in der Effektliste | Die Datei benutzt etwas, das nicht unterstützt wird, zum Beispiel einen Vertex-Shader. | Lies die Meldung. Die Tabelle unter ISF-Dateien sagt, was gelesen wird und was nicht. |
| Eine gespeicherte Änderung zeigt sich nicht | Die Datei liegt nicht im Ordner shaders, hat eine andere Endung als `.glsl`, `.frag` oder `.fs` oder gehört zu mehr als 128 Dateien. | Prüf den Ordner und den Namen. Der Ordner wird einmal pro Sekunde angesehen. |
| Das Bild friert ein, oder der Grafiktreiber setzt sich zurück | Eine Endlosschleife oder ein sehr schwerer Shader. | Starte NyrexVJ neu und probier Schleifen zuerst mit kleinen Zählern aus. Unter Windows kann ein Zurücksetzen das Programm schließen. |
| Ein eigener Übergang wird nicht benutzt | Die Datei ist weg, lässt sich nicht kompilieren oder ist kein Übergang mehr. Das Deck benutzt den eingebauten Übergang daneben. | Öffne das Trigger-Fenster. Eine Datei mit einem Fehler ist mit `(!)` markiert und zeigt ihre Meldung in Rot. |

## Getestet und nicht ausprobiert {#shader-tested}

Die Shader-Funktionen werden automatisch auf einem Rechner ohne Grafikkarte getestet. Treiber sind verschieden: Ein Shader, der auf einer Karte läuft, braucht auf einer anderen manchmal eine kleine Korrektur, und wie schnell er läuft, zeigt dir nur dein eigener Rechner. Spiel vor dem Abend jeden Shader einmal auf dem Show-PC ab, in der Bildgröße der Show.

# Der Knoten-Effekt-Editor {#nodes}

Mit dem Knoten-Editor baust du ohne Code einen eigenen Effekt, einen Deck-Übergang, eine Quelle oder einen Mischmodus. Du setzt Knoten, verbindest sie mit Linien, und NyrexVJ macht aus dem Graphen einen Shader für die Grafikkarte. Der erste Effekt dauert ein paar Minuten.

Dazu passen: [Effekte](#effects), [Deine eigenen Shader](#shaders), [Eigene Übergänge](#decks/custom-transitions), [Eigene Clips und 3D-Szenen](#own-content)

## Was er macht {#nodes-what}

| Neu macht | Was es ist | Wo du es findest |
| --- | --- | --- |
| Neuer Effekt | Ein normaler Effekt für Ebenen, Clips, Gruppen und den Master | In der Effektliste als Node: Name |
| Neuer Übergang | Ein Weg von einem Bild zum nächsten | In der Übergangsliste unter Deine Übergänge |
| Neue Quelle | Ein Clip, der sein eigenes Bild zeichnet | In der Bibliothek als Shader: Name |
| Neuer Mixer | Ein Mischmodus | In der Mischliste jeder Ebene unter Deine Mixer |

Ein Graph kann das Bild, die Musik, den Beat, LFOs, die Makros, Mathematik, Farben, Formen und Rauschen benutzen. Der ganze Graph wird ein Shader mit einem Zeichenvorgang, ein Knoten-Effekt kostet also etwa so viel wie ein von Hand geschriebener.

## Schnellstart {#nodes-quick}

Ein Kaleidoskop, das sich mit dem Beat dreht:

1. Öffne Creator, Knoten-Effekt-Editor.
2. Drück Neu und wähl Neuer Effekt.
3. Klick mit rechts auf eine leere Stelle, öffne Distort und klick Kaleidoscope an. Mach dasselbe mit Distort, Sample Picture und mit Input, Beat.
4. Zieh vom Ausgang UV an Kaleidoscope zum Eingang UV an Sample Picture und von Sample Picture zum Output.
5. Zieh von Beat zum Eingang Rotation an Kaleidoscope.
6. Klick in das Namensfeld und gib dem Effekt einen Namen. Er speichert sich kurz nach jeder Änderung von selbst.
7. Drück Zu Ebene hinzufügen. Der Effekt liegt jetzt im ersten freien Slot der gewählten Ebene.

![Der Knoten-Effekt-Editor mit einem Graphen aus verbundenen Knoten](node-editor.webp)

Das Bild dreht sich mit dem Beat. Passiert nichts, lies die Zeile unter dem Graphen: Sie ist rot und nennt den Knoten, wenn etwas nicht stimmt.

> Tipp: Beispiele erstellen legt fertige Effekte in deinen Knoten-Ordner. Öffne einen mit Effekt öffnen... und änder einen Wert, dann siehst du, was er macht.

Einen Effekt, der auf einer Ebene liegt, bearbeitest du mit Knoten bearbeiten unter dem Effekt im Rack.

## Das Fenster {#nodes-window}

| Bedienelement | Was es macht |
| --- | --- |
| Neu | Neuer Effekt, Neuer Übergang, Neue Quelle, Neuer Mixer |
| Effekt öffnen... | Die Dateien im Ordner nodes |
| Namensfeld | Der Name des Effekts in der Bibliothek |
| Löschen | Entfernt die Datei, nach einer Rückfrage |
| Anordnen | Setzt die Knoten in Spalten von den Eingängen zum Ausgang |
| Gruppe | Macht aus den gewählten Knoten eine Gruppe |
| Einrasten | Knoten rasten an einem Raster ein. Mit Alt bewegst du sie frei |
| Übersicht | Eine kleine Karte des Graphen. Klicken oder Ziehen darin verschiebt die Ansicht |
| Fluss | Punkte, die über die Linien wandern und zeigen, wohin das Bild fließt |
| Suchen, Kosten, Unbenutzte auswählen | Findet einen Knoten über seinen Namen, listet, was jeder Knoten kostet, markiert alles, was den Ausgang nicht erreicht |
| Zu Ebene hinzufügen | Legt den Effekt in den ersten freien Slot der gewählten Ebene |
| Beispiele erstellen | Schreibt Beispiel-Effekte in den Ordner nodes |
| Exportieren, Importieren | Kopiert den Effekt an einen Pfad oder liest einen von dort. Du kannst auch eine `.nyxfx`-Datei auf das Fenster ziehen |

Im Feld an der Seite findest du:

- **Effekt-Regler:** die Regler des Effekts, bis zu 16. Jeder hat eine Beschriftung und einen Standardwert.
- **Gewählter Knoten:** Hilfe, Kosten und ein eigener Name für den gewählten Knoten.
- **Monitor:** das Bild an einem Knoten. Rechtsklick auf einen Knoten, Im Monitor anzeigen.
- **Über diesen Effekt:** Autor, Credits und Lizenz. Andere bitten, vor dem Ändern nachzufragen setzt oben eine Notiz mit deinem Namen für alle, die die Datei öffnen. Es hindert niemanden daran.

So funktionieren Knoten öffnet eine kurze Hilfe im Fenster, mit einem ersten Effekt in einer Minute.

Die Zeile unter dem Graphen ist grün, wenn der Effekt kompiliert. Stimmt etwas nicht, ist sie rot und nennt den Knoten und das Problem. Die letzte Zeile sagt Gespeichert oder Speichere....

## Im Graphen arbeiten {#nodes-graph}

### Maus {#nodes-mouse}

| Aktion | So geht es |
| --- | --- |
| Einen Knoten hinzufügen | Rechtsklick auf eine leere Stelle oder `Umschalt+A`, dann einen Teil des Namens tippen |
| Verbinden | Von einem Ausgang (rechts) zu einem Eingang (links) ziehen |
| Einen Knoten in eine Linie setzen | Doppelklick auf die Linie, oder einen Knoten darauf fallen lassen |
| Eine Linie entfernen | Den verbundenen Eingang wegziehen |
| Einen Wert ändern | Am Wertefeld ziehen, oder doppelklicken und eine Zahl eintippen |
| Einen Eingang zum Regler machen | Rechtsklick auf den Knoten, Einen Eingang zum Regler machen |
| Einen Knoten kopieren | Mit Alt ziehen |
| Mehrere wählen | Strg+Klick auf Knoten, oder Umschalt+Ziehen auf einer leeren Stelle für einen Rahmen |
| Die Ansicht verschieben | Mittlere Maustaste, oder an einer leeren Stelle ziehen |
| Zoomen | Strg und Mausrad |

### Tasten {#nodes-keys}

| Taste | Was sie macht |
| --- | --- |
| `Strg+Z`, `Strg+Y` | Rückgängig, Wiederherstellen |
| `Strg+C`, `Strg+X`, `Strg+V`, `Strg+D` | Kopieren, ausschneiden, einfügen, duplizieren |
| `Strg+A`, `Entf` | Alles wählen, löschen |
| `Strg+F` | Einen Knoten suchen |
| `Strg+G` | Auswahl gruppieren |
| `Strg+M` | Kommentar um die Auswahl |
| `Strg+L` | Gewählte Knoten anordnen |
| `Strg+K` | Verbindungen der Auswahl entfernen |
| `Strg+P` | Zwei Zahlen zu einem Vektor oder drei zu einer Farbe packen |
| `Strg+Umschalt+A` | Knoten wählen, die den Ausgang nicht erreichen |
| `I` | Einen Knoten in die Linie unter der Maus setzen |
| `Alt+B` | Überbrücken: Der erste Eingang geht direkt durch |
| `Alt+R` | Knoten umbenennen |
| `F` | Auswahl oder alles zeigen |
| `=`, `-`, `0` | Hineinzoomen, herauszoomen, 100 Prozent |

Du kannst sie unter Einstellungen, Tastenkürzel ändern.

### Das Menü eines Knotens {#nodes-menu}

| Eintrag | Was er tut |
| --- | --- |
| Gruppe öffnen | Geht in eine Gruppe, wie ein Doppelklick |
| Kopieren, Duplizieren, Löschen, Auswahl gruppieren | Wie mit den Tasten oben |
| Umbenennen... | Ein eigener Name. Den normalen Namen verwenden nimmt ihn zurück |
| Bypass | Gibt den ersten Eingang direkt weiter, so vergleichst du mit und ohne den Knoten |
| Kommentar um die Auswahl legen, Farbe | Hält einen großen Graphen übersichtlich |
| Zu Vektor oder Farbe packen | Verbindet zwei Zahlen zu einem Vektor oder drei zu einer Farbe |
| Auswahl ordnen, Links ausrichten, Oben ausrichten, Von links nach rechts verteilen, Von oben nach unten verteilen | Räumt die gewählten Knoten auf |
| In eine Sammlung verwandeln, Zurück in eine Gruppe verwandeln | Siehe [Quellen, Mixer, Passes und Sammlungen](#nodes/nodes-sources) |
| Im Monitor anzeigen | Zeigt das Bild an diesem Knoten. Lösen im Monitor lässt ihn wieder der Auswahl folgen |
| Einen Eingang zum Regler machen | Der Eingang bekommt einen Regler im Effekt-Slot |
| Alle Verbindungen der Auswahl entfernen, Eingänge trennen, Ausgänge trennen | Nehmen die Leitungen weg |

Ein Rechtsklick auf eine Leitung, einen Kommentar oder eine leere Stelle hat sein eigenes Menü, zum Beispiel mit Kommentar hinzufügen und Text bearbeiten.

### Werte {#nodes-values}

Es gibt vier Arten von Werten. Eine Linie verbindet auch verschiedene Arten, wenn sie sich umwandeln lassen:

| Art | Was es ist | Passt in |
| --- | --- | --- |
| Number | Ein Wert | Alles, er wird in jeden Teil kopiert |
| Vector 2 | Eine Position mit X und Y | Vector 2 |
| Colour | Rot, Grün, Blau | Auch in Colour with alpha |
| Colour with alpha | Eine Farbe mit Transparenz | Colour, das Alpha fällt weg |

Ein Eingang mit einer Linie zeigt kein Wertefeld, die Linie gewinnt. Eine neue Linie in einen Eingang ersetzt die alte. Eine Verbindung, die eine Schleife ergäbe, wird abgelehnt.

Der Punkt im Titel eines Knotens zeigt seine Kosten: tief, mittel oder hoch.

## Gruppen, Kommentare, Kopieren und Einfügen {#nodes-groups}

Eine Gruppe macht aus mehreren Knoten einen. So bleibt ein großer Graph übersichtlich, und du kannst die Gruppe beliebig oft benutzen.

1. Wähl die Knoten und drück `Strg+G`. Gib einen Namen ein.
2. Doppelklick auf die Gruppe, um darin zu arbeiten. Zurück verlässt sie.
3. Darin sind Group-Input-Knoten die Eingänge der Gruppe und Group-Output-Knoten ihre Ausgänge. Der Standardwert eines Zahlen-Eingangs ist der Wert, den du an der Gruppe siehst.
4. Mit Deine Gruppen im Hinzufügen-Menü setzt du sie noch einmal ein. Änderst du eine Gruppe, ändert sich jede Kopie davon in diesem Effekt.

- Gruppen können Gruppen enthalten, bis zu 4 Stufen.
- In einer Gruppe wird kein Shader gebaut. Der Effekt wird geprüft, wenn du zurückgehst.
- Rückgängig beginnt neu, wenn du eine Gruppe öffnest oder verlässt.
- Der Output-Knoten kann nicht in einer Gruppe liegen.

Ein Kommentar ist ein farbiger Kasten mit Text. `Strg+M` legt einen um die Auswahl, ein Rechtsklick auf eine leere Stelle fügt einen freien hinzu, und ein Doppelklick ändert den Text.

Kopieren und Einfügen geht auch zwischen zwei Effekten und zwischen zwei NyrexVJ-Fenstern. Gruppen kommen mit. Was nicht passt, bleibt weg, und eine Meldung sagt es.

## Zeichenfläche für Ereignis- und Geometrie-Graph {#nodes-canvas}

Dieselbe Zeichenfläche gibt es für die Regeln der [Ereignis-Automatik](#timeline/timeline-events) und für die [Geometrie-Graphen](#creator/geometry-graphs) des Clip Creators. Maus und Tasten sind dort gleich. Fehler sind am Knoten rot, Warnungen gelb, die Meldung steht im Tooltip. Gruppen gibt es nur im Knoten-Effekt-Editor.

## Übergänge aus Knoten {#nodes-transitions}

1. Drück Neu, Neuer Übergang. Der Graph beginnt mit From Picture, To Picture, Progress und Output und mischt die beiden.
2. Progress läuft von 0 bis 1, solange der Übergang läuft. Treib damit eine Form, eine Bewegung oder eine Mischung an.
3. Beide Bilder müssen beim Output ankommen, sonst wird der Graph abgelehnt.
4. Wähl den Übergang für ein Deck unter Deine Übergänge, siehe [Eigene Übergänge](#decks/custom-transitions).

Der Übergang liegt als `.nyxtr`-Datei im Ordner nodes, dazu eine Shader-Datei mit demselben Namen im Shader-Ordner. Eine Shader-Datei, die du selbst geschrieben hast, wird nie ersetzt. Knoten für Makros, Audio, das vorige Bild oder eine Person gibt es nur in Effekten.

## Quellen, Mixer, Passes und Sammlungen {#nodes-sources}

Das hier ist für den Moment, in dem ein einfacher Effekt nicht reicht.

- **Eine Quelle** zeichnet ein Bild ohne Eingang. Sie wird ein Clip in der Bibliothek.
- **Ein Mixer** bekommt Layer Picture, Picture Below und Layer Opacity und gibt die Mischung zurück. Die Deckkraft der Ebene wird danach angewendet.
- **Passes:** Pass zeichnet, was ankommt, in einen Puffer (A bis D), Read Pass liest ihn an jeder Stelle. Liest du den Pass, in dem du gerade bist, bekommst du das letzte Bild und kannst so Rückkopplung bauen. Delay Value gibt einen Wert von vor ein paar Bildern.
- **Sammlungen:** Rechtsklick auf eine Gruppe, In eine Sammlung verwandeln. Die Gruppe läuft dann bis zu 64-mal. Copy Number sagt jeder Kopie, welche sie ist, und Combine addiert die Kopien, behält die hellste, legt sie übereinander oder mittelt sie.
- **Eigener Code:** Doppelklick auf einen Knoten Shader Code. Ein ISF-Kopf mit `INPUTS` oben macht aus bis zu vier Eingängen der Art float oder bool Value 1 bis 4 des Knotens.

> Hinweis: Mixer gehen nicht in linearem Licht. Quellen und Effekte mit Passes können Previous Picture, Macro, Person, Depth, Image File, LUT, NDI, Spout und Spectral Flux nicht benutzen. Für Rückkopplung nimm dort Read Pass.

## Alle Knoten {#nodes-catalogue}

Es gibt 159 Knoten. Ihre Namen, Pins und Optionen sind in jeder Sprache englisch. Die Tabellen nennen die Eingänge, die Optionen (Werte am Knoten selbst) und die Ausgänge. Fang mit diesen an: Sample Picture liest das Bild an einer veränderten Position, Mix mischt zwei Dinge, und Beat, LFO oder Audio bringt etwas in Bewegung.

### Input {#nodes-cat-input}

| Knoten | Was er macht | Eingänge | Optionen | Ausgänge |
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
| Control | Der Wert des Effekt-Reglers 1 bis 16, also der Regler des Effekts. | - | Control (1 bis 16, ganze Zahlen) | Value |
| Macro | Der Wert des Reglers 1 bis 64 im Dashboard. Die ersten acht sind die Makros. | - | Macro (1 bis 64, ganze Zahlen) | Value |
| LFO | Ein niederfrequenter Oszillator auf der Beat-Clock: Ein Zyklus dauert die gewählte Zahl von Beats. | - | Shape (Sine, Triangle, Saw, Square); Beats per cycle (0,25 bis 64) | Value |
| Number | Eine feste Zahl. | - | Value (-16 bis 16) | Value |
| Colour | Eine feste Farbe. | - | Red (0 bis 1); Green (0 bis 1); Blue (0 bis 1) | Colour |
| Vector 2 | Ein festes Zahlenpaar. | - | X (-2 bis 2); Y (-2 bis 2) | Vector |

### Maths {#nodes-cat-maths}

| Knoten | Was er macht | Eingänge | Optionen | Ausgänge |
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

| Knoten | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Make Vector 2 | Baut aus X und Y ein Zahlenpaar. | X, Y | - | Vector |
| Make Colour | Baut aus Rot, Grün und Blau eine Farbe. | Red, Green, Blue | - | Colour |
| Add Alpha | Fügt einer Farbe einen Alpha-Wert hinzu. | Colour, Alpha | - | Colour |
| Split Colour | Teilt eine Farbe in Rot, Grün, Blau und Alpha. | Colour | - | Red, Green, Blue, Alpha |
| Split Vector 2 | Teilt ein Zahlenpaar in X und Y. | Vector | - | X, Y |

### Colour {#nodes-cat-colour}

| Knoten | Was er macht | Eingänge | Optionen | Ausgänge |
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

| Knoten | Was er macht | Eingänge | Optionen | Ausgänge |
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
| Displace | Schiebt die Position um einen Wert in eine Richtung, zum Beispiel aus einem Noise-Knoten. | UV, Value, Direction, Amount | - | UV |
| Scroll | Bewegt das Bild endlos mit einem Tempo in X und Y, an den Rändern wiederholt es sich. | UV, Speed X, Speed Y | - | UV |
| Flip | Spiegelt das ganze Bild von links nach rechts, oben nach unten oder beides. | UV | Flip left to right, Flip top to bottom | UV |

### Noise {#nodes-cat-noise}

| Knoten | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Noise | Weiches Value-Rauschen, das sich über die Zeit bewegt. | UV, Scale, Speed | - | Value |
| Fractal Noise | Fraktales Rauschen aus 1 bis 5 Lagen. | UV, Scale, Speed | Octaves (1 bis 5, ganze Zahlen) | Value |
| Cells | Der Abstand zum nächsten Punkt eines bewegten Zellenmusters. | UV, Scale, Speed | - | Distance |
| Static | Feines Rauschen wie bei einem alten Fernseher, in jedem Bild neu. | UV, Speed | - | Value |
| Ridged Noise | Fraktales Rauschen, zu scharfen Graten gefaltet. | UV, Scale, Speed | Octaves (1 bis 5) | Value |

### Shape {#nodes-cat-shape}

| Knoten | Was er macht | Eingänge | Optionen | Ausgänge |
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

| Knoten | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Blur | Eine Unschärfe des eingehenden Bildes mit 2 bis 16 Messpunkten auf einer Scheibe. | UV, Radius | Samples (2 bis 16, ganze Zahlen) | Colour |
| Edges | Ein Kantenfinder auf der Helligkeit des eingehenden Bildes. Er liest das Bild 4 Mal. | UV, Strength | - | Value |
| Sharpen | Macht Kanten schärfer. | UV, Amount | - | Colour |
| Colour Split | Schiebt Rot und Blau in eine Richtung auseinander, wie eine schlechte Linse. | UV, Amount, Angle | - | Colour |
| Glow | Lässt helle Stellen über ihre Umgebung strahlen. | UV, Radius, Strength, Threshold | - | Colour |

### Transition (nur in Übergangs-Graphen) {#nodes-cat-transition}

| Knoten | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| From Picture | Die Farbe des Bildes, das der Übergang verlässt, an einer Position. | Vector 2 (die Position, standardmäßig die Bildposition) | - | Colour with alpha |
| To Picture | Die Farbe des Bildes, zu dem der Übergang geht, an einer Position. | Vector 2 (die Position, standardmäßig die Bildposition) | - | Colour with alpha |
| Progress | Wie weit der Übergang ist, von 0 am Anfang bis 1 am Ende. | - | - | Number |

### Group (nur in einer Gruppe) {#nodes-cat-group}

| Knoten | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Group Input (Number, Vector 2, Colour, Colour with alpha) | Ein Eingang des Gruppen-Knotens. | - | Default (nur bei Number) | Der Typ des Knotens |
| Group Output (Number, Vector 2, Colour, Colour with alpha) | Ein Ausgang des Gruppen-Knotens. | Der Typ des Knotens | - | - |

### Output {#nodes-cat-output}

| Knoten | Was er macht | Eingänge | Optionen | Ausgänge |
| --- | --- | --- | --- | --- |
| Output | Das Ergebnis des Effekts. Es muss genau einen geben, und seine Farbe ist das, was der Effekt zurückgibt. | Colour | - | - |

### Weitere Knoten {#nodes-cat-more}

Der Hilfetext jedes Knotens im Editor nennt seine Eingänge und Optionen.

| Gruppe | Knoten | Was er macht |
| --- | --- | --- |
| Logik | Gate | Lässt den Wert durch, solange Open an ist, sonst 0. |
| Logik | Beat Trigger | Gibt am Anfang jedes Beats oder alle paar Beats kurz 1. |
| Logik | Beat Counter | Zählt die Beats von 0 an und fängt wieder an, dazu der Anteil von 0 bis 1. |
| Logik | Beat Toggle | Wechselt alle paar Beats zwischen 0 und 1. |
| Logik | And, Or, Not | Verknüpfen Schalter: beide an, einer an, umgedreht. |
| Bilder und Geräte | Image File | Eine Bilddatei, gewählt im Feld des Knotens, oder ein Schnappschuss der Ausgabe. |
| Bilder und Geräte | Video Clip | Ein Video aus der Bibliothek, das in einer Schleife läuft. |
| Bilder und Geräte | Text | Eine Textzeile als Bild mit durchsichtigem Hintergrund. |
| Bilder und Geräte | Camera Picture, NDI Picture, Spout Picture | Das Bild von Eingang 1 bis 4 dieser Art. |
| Bilder und Geräte | LUT | Färbt mit einer LUT-Datei aus dem LUT-Ordner. |
| Bilder und Geräte | Person | Die Personenmaske, 1 wo eine Person ist. Braucht die Personenerkennung. |
| Bilder und Geräte | Depth | Die Tiefe des Bildes, 0 fern und 1 nah. Braucht Tiefe für Effekte. |
| Bilder und Geräte | MIDI Controller | Der letzte Wert eines MIDI-Reglers, CC 0 bis 127, von 0 bis 1. |
| Bilder und Geräte | OSC Value | Eine Zahl, die an `/nyrex/node/1` bis `/nyrex/node/16` geschickt wird. |
| Spektrum | Spectrum Range | Der mittlere und der höchste Pegel zwischen zwei Stellen des Spektrums. |
| Spektrum | Read Spectrum Bin | Der Pegel eines von 64 Bändern, 1 ist das tiefste. |
| Spektrum | Spectral Centroid | Wo das Gewicht des Klangs liegt, 0 dunkel, 1 hell. |
| Spektrum | Spectral Flatness | Nahe 1 bei Rauschen und Claps, nahe 0 bei klaren Tönen. |
| Spektrum | Spectral Flux | Wie schnell sich das Spektrum ändert, springt bei Schlägen hoch. |
| Formen, Vektoren und Mathematik | Heart, Moon, Parallelogram, Vesica | Vier weitere Formen. |
| Formen, Vektoren und Mathematik | Path | Eine Linie durch bis zu sechs Punkte, offen oder geschlossen. Gibt den Abstand, innen oder außen und die Stelle auf der Linie. |
| Formen, Vektoren und Mathematik | Stroke | Zeichnet aus einem Abstand eine Linie, zum Beispiel aus Path. |
| Formen, Vektoren und Mathematik | Distance, Normalize, Dot Product | Wie weit zwei Punkte auseinander liegen, die Richtung eines Vektors und wie sehr zwei Richtungen übereinstimmen. |
| Formen, Vektoren und Mathematik | Quantize | Rundet einen Wert auf eine Zahl von Stufen, für ruckweise Bewegung. |
| Formen, Vektoren und Mathematik | Factorial, Replace Broken Values | Das Produkt aller ganzen Zahlen bis zum Wert und ein Ersatz für ungültige Zahlen. |
| Formen, Vektoren und Mathematik | Colour Harmony | Die Gegenfarbe und zwei Nachbarn auf dem Farbkreis. |
| Passes, Sammlungen, Mixer und Gruppen | Pass, Read Pass | Zeichnen, was ankommt, in einen Puffer, und lesen ihn an anderer Stelle. |
| Passes, Sammlungen, Mixer und Gruppen | Delay Value | Der Wert von vor ein paar Bildern. |
| Passes, Sammlungen, Mixer und Gruppen | Collection, Copy Number | Lassen eine Gruppe viele Male laufen und sagen jeder Kopie, welche sie ist. |
| Passes, Sammlungen, Mixer und Gruppen | Layer Picture, Picture Below, Layer Opacity | Die drei Eingänge eines Mixers. |
| Passes, Sammlungen, Mixer und Gruppen | Group Input, Group Output | Die Anschlüsse einer Gruppe nach außen, für Zahlen, Vektoren und Farben. |
| Passes, Sammlungen, Mixer und Gruppen | Shader Code | Dein eigener GLSL-Code. Doppelklick auf den Knoten bearbeitet ihn. |

## Regler, Dateien und Weitergeben {#nodes-share}

### Regler für deinen Effekt {#nodes-controls}

1. Drück unter Effekt-Regler auf + Steuerung und tipp eine Beschriftung ein.
2. Stell den Standardwert ein.
3. Unter Aussehen und Bereich wählst du, was es ist: ein Regler, ein Schalter oder ein Auslöseknopf. Eine Einheit (Prozent, Pixel, Grad, Sekunden), ein Bereich und eine Gruppe sind freiwillig.
4. Lies den Regler im Graphen mit einem Knoten Control. Oder klick mit rechts auf einen Knoten und wähl Einen Eingang zum Regler machen, das macht alles auf einmal.

Ein Regler ohne Beschriftung erscheint nicht am Effekt. Die Regler können der Musik, MIDI und OSC folgen wie bei jedem anderen Effekt.

### Einen Effekt weitergeben {#nodes-files}

Ein Effekt ist eine `.nyxfx`-Datei im Ordner `nodes` des [Datenordners](#files/data-where), ein Übergang eine `.nyxtr`-Datei. Es sind kleine Textdateien.

- **Verschicken:** Nimm Exportieren oder verschick die Datei selbst. Der andere zieht sie auf das NyrexVJ-Fenster. Ein Name, den es schon gibt, bekommt eine Nummer.
- **Bilder und LUTs:** Über diesen Effekt listet die Dateien, die der Effekt braucht. Die Dateien neben den Effekt kopieren legt sie in einen Ordner daneben.
- **Dein Name:** Über diesen Effekt hat Felder für Autor, Credits und eine Lizenz und eine Option, die andere bittet, dich vor einer Änderung zu fragen.
- **Presets** merken sich einen Knoten-Effekt über seinen Namen. Fehlt die Datei auf einem anderen Rechner, bleibt der Slot leer, und eine Warnung nennt den Effekt. Schick die `.nyxfx`-Datei also mit dem Preset mit.

## Grenzen und was passiert, wenn ein Graph falsch ist {#nodes-limits}

Macht eine Änderung den Graphen ungültig, läuft die letzte gute Version des Effekts weiter. Die Meldung steht am Knoten, und der Effekt hat eine rote Markierung in der Effektliste und im Rack. Ein Effekt, der noch nie funktioniert hat, lässt das Bild unverändert durch. Ein halbfertiger Graph kann die Show also nicht kaputt machen, trotzdem baust du neue Effekte besser vor dem Abend.

| Grenze | Wert |
| --- | --- |
| Knoten und Verbindungen in einem Graphen | 96 und 256 |
| Knoten und Verbindungen nach dem Einsetzen der Gruppen | 384 und 1.024 |
| Regler eines Effekts | 16, mit Beschriftungen bis 24 Zeichen |
| Zugriffe auf das Bild pro Pixel | 64 (Blur zählt seine Messpunkte, Edges zählt 4) |
| Gruppen in einer Datei | 16, bis zu 4 Stufen tief, je 8 Eingänge und 8 Ausgänge |
| Kommentare in einem Graphen | 32, je 200 Byte |
| Knoten-Effekte in der Bibliothek | 64 |
| Größe einer Datei | 256 KiB |
| Bilder von außen in einem Effekt | Eine Bilddatei, eine LUT und ein Live-Bild |

Previous Picture braucht einen zweiten Bildpuffer und kostet Grafikspeicher. Die Statuszeile sagt, wann es benutzt wird. Knoten, die MIDI oder OSC senden, gibt es nicht.

# Plugins {#plugins}

Ein Plugin gibt NyrexVJ etwas dazu, was das Programm selbst nicht hat: einen neuen Effekt, eine Quelle für die Modulation, ein Bild oder eine Verbindung zu einem anderen Programm. Für eine Show brauchst du keine Plugins. Willst du welche, fang mit den offiziellen an, die installierst du mit einem Klick.

Dazu passen: [Effekte](#effects), [FFGL-Plugins](#shaders/ffgl-plugins), [CLAP und VST3 für den Clip-Ton](#video/clip-sound), [Makros, LFOs und das Beat-Raster](#modulation)

## Offizielle Plugins {#official-plugins}

Diese Plugins macht das NyrexVJ-Projekt selbst. Sie kosten nichts, auch nicht für bezahlte Shows, und es gibt sie für Windows und Linux (64 Bit).

| Plugin | Art | Was es macht |
| --- | --- | --- |
| Heat Map | Video-Effekt | Färbt das Bild wie eine Wärmebildkamera |
| Light Leaks | Video-Effekt | Weiches Licht zieht wie bei einer alten Filmkamera vom Rand ins Bild und kann auf jedem Beat aufleuchten |
| Light Sweep | Video-Effekt | Ein Lichtband zieht im Takt über das Bild |
| VHS | Video-Effekt | Verlaufende Farben, Tracking-Fehler und Zeilen wie bei einem alten Videoband |
| Bar Counter | Bildquelle | Takt, Beat, Phrase und Tempo in großen Ziffern |
| Countdown | Bildquelle | Zählt bis zu einer Uhrzeit herunter, läuft als Timer oder zeigt die Uhr |
| Beat Patterns | Modulation | Fünf Quellen, die dem Beat folgen, vom Puls bis zum Aufbau über viele Takte |
| Euclid Rhythms | Modulation | Rhythmen jenseits von Four to the Floor: Euclid-Muster, Zufalls-Gates und Wirbel |

### Eines installieren {#plugin-first}

1. Öffne Einstellungen, Plugins, Offizielle Plugins und drück Offizielle Plugins anzeigen. Vorher wird nichts aus dem Internet geladen.
2. Drück neben dem Plugin auf Installieren. NyrexVJ lädt die Datei für dein System und vergleicht sie mit ihrer Prüfsumme.
3. Ein neues Plugin ist ausgeschaltet. Hak es unter Installierte Plugins mit Aktivieren an.
4. Benutz es: Ein Video-Effekt steht in der Effektliste, Bildquellen und Modulationsquellen bekommen einen Slot, siehe [Ein Plugin benutzen](#plugins/plugin-enable).

Gibt es eine neuere Version, heißt der Knopf Aktualisieren auf und die Version. Schalt das Plugin zuerst aus, dann aktualisier es.

Benutzen darfst du diese Plugins kostenlos. Willst du sie ändern oder weitergeben, brauchst du die schriftliche Erlaubnis von MarlonXDev, verlinke stattdessen [NyrexVJ-Plugins auf GitHub](https://github.com/MarlonXDev/NyrexVJ-Plugins). NyrexVJ selbst steht unter der MIT-Lizenz.

## Was ein Plugin ist {#plugin-what}

| Art | Was sie bringt | Wo du sie findest |
| --- | --- | --- |
| Modulationsquelle | Eine Zahl, die sich bewegt, etwa 60-mal pro Sekunde | Als Plugin 1 bis Plugin 8 neben den Audio-Bändern |
| Bildquelle | Ein Bild mit 1280 x 720, etwa 30-mal pro Sekunde | Als Clips Plugin Source 1 bis Plugin Source 4 |
| Video-Effekt | Verändert das Bild eines Effektplatzes | In der Effektliste |
| Sync-Quelle | Tempo und Beat eines anderen Programms oder Geräts | Unter Einstellungen, Sync, Plugin-Sync |

> Warnung: Ein Plugin ist ein Programm mit denselben Rechten wie NyrexVJ. Es gibt keine Sandbox. Aktivier nur Plugins aus Quellen, denen du vertraust, und probier jedes vor der Show aus.

## Ein Plugin benutzen {#plugin-enable}

Plugins sind aus, bis du unter Einstellungen, Plugins Aktivieren anhakst. Wie es weitergeht, hängt von der Art ab:

- **Modulationsquelle:** Such sie unter Modulationsquellen für Plugin 1 bis 8 aus. Danach wählst du diesen Namen als Quelle einer Modulation, so wie Bass oder Kick.
- **Bildquelle:** Such sie unter Bildquellen für einen der vier Slots aus. Danach legst du den Clip Plugin Source 1 bis 4 in eine Zelle.
- **Video-Effekt:** Drück Zur gewählten Ebene hinzufügen oder Zum Master hinzufügen, oder nimm ihn aus der Effektliste.
- **Sync-Quelle:** Wähl sie unter Einstellungen, Sync, Plugin-Sync.

Mit `--no-plugins` startet NyrexVJ einmal ganz ohne Plugins. Das hilft, wenn ein Plugin Ärger macht.

## Installieren und entfernen {#plugin-install}

Ein Plugin aus einer anderen Quelle ist ein Ordner mit einer `plugin.json` und einer Bibliotheksdatei.

1. Öffne Einstellungen, Plugins und drück Plugin-Ordner öffnen.
2. Leg den Ordner des Plugins hinein, sodass du `plugins/<Ordner>/plugin.json` mit der Bibliothek daneben hast (`.dll` unter Windows, `.so` unter Linux).
3. Drück Neu einlesen. Das Plugin steht in der Liste.
4. Hak Aktivieren an. Erst jetzt öffnet NyrexVJ die Bibliothek.

**Entfernen:** Nimm das Häkchen bei Aktivieren weg, schließ NyrexVJ und lösch den Ordner. Ein Plugin aus einem [Community-Paket](#presets/community-packages) wird mit dem Paket entfernt. Fehlt einer Show ein Plugin, lässt sein Effekt das Bild durch, und die Effektliste sagt, warum.

Höchstens 16 Plugin-Ordner werden gelesen.

## Die Plugin-Seite {#plugin-manager}

Unter Installierte Plugins zeigt jedes Plugin seinen Namen, seine Version, seine Kategorie, was es braucht und seinen Zustand:

| Zustand | Bedeutung |
| --- | --- |
| Nicht aktiviert | Ausgeschaltet. Kein Code von ihm ist gelaufen |
| Wird geladen, Geladen | Die Bibliothek wird gerade geöffnet, oder ihre Quellen sind nutzbar |
| Fehlgeschlagen | Das Plugin hat eine Regel gebrochen. Es bleibt aus, bis du NyrexVJ neu startest. Der Grund steht dabei |
| Nicht kompatibel | Es wurde für eine andere Version oder ein anderes System gemacht |
| Sicherer Modus | Es lief, als NyrexVJ abgestürzt ist. Drück Wieder aktivieren, wenn du die Ursache gefunden hast |

Neben einem Slot siehst du, wie die Quelle läuft: Inaktiv, der langsamste Aufruf in Millisekunden, Gebremst oder Fehlgeschlagen mit dem Grund. Eine Quelle läuft nur, solange sie jemand benutzt.

Auf derselben Seite nennt Weitere Plugin-Ordner zusätzliche Ordner, in denen nach FFGL-, CLAP- und VST3-Plugins gesucht wird.

## Parameter {#plugin-parameters}

Die Bedienelemente einer Quelle stehen auf der Plugin-Seite: Regler, ganze Zahlen, Schalter, Listen und Text. Auf Standard zurücksetzen stellt sie zurück. Die Werte werden gespeichert und sind nach einem Neustart wieder da.

Bei einem Video-Effekt sind die ersten vier Zahlen und Schalter auch die Regler des Effektplatzes. Nur diese können der Musik, MIDI oder einer Animation folgen.

## Video-Effekte {#plugin-effects}

Ein Video-Effekt aus einem Plugin funktioniert wie jeder andere Effekt, mit Deckkraft, Mischmodus, Bypass und Automation. Er kann auf zwei Arten laufen:

| Art | Was das heißt |
| --- | --- |
| Auf dem Prozessor | Das Bild kommt ein bis drei Bilder zu spät. Die Seite zeigt das als Verzögerung im Bild |
| Auf der Grafikkarte | Keine Verzögerung. Das Plugin gibt Shader-Durchgänge ab, und NyrexVJ zeichnet sie. Die Seite sagt Läuft auf der Grafikkarte |

- Ein langsamer Effekt wiederholt sein letztes Bild, statt die Show anzuhalten.
- Auf dem Prozessor werden Bilder bis 1920 x 1080 bearbeitet, größere gehen unverändert durch.
- Ein Effekt wechselt zurück auf den Prozessor, wenn seine Durchgänge drei Bilder lang mehr als 6 ms brauchen.
- Ein Offline-Render lässt Plugin-Effekte weg.

> Tipp: Muss das Timing genau stimmen, nimm einen eingebauten Effekt, einen [ISF](#shaders/isf)-Filter oder einen Knoten-Effekt.

## Sync-Quellen {#plugin-sync}

Eine Sync-Quelle meldet Tempo und Beat von etwas, das eine eigene Uhr hat. NyrexVJ behält die Uhr und glättet sie wie bei jeder anderen Quelle, siehe [Show-Sync und Timecode](#sync).

- Steht die Quelle auf Automatisch, kommt ein Plugin nach Timecode und vor Ableton Link.
- Es treibt die Uhr nur, solange noch jemand mitmacht und es ein Tempo meldet. Ohne neue Daten zeigt es nach einer Sekunde Keine Antwort, und NyrexVJ nimmt die nächste Quelle.
- Fällt es aus oder schaltest du es ab, behält die Uhr ihr letztes Tempo. Nichts springt.
- Mein Tempo an das Plugin senden und Play und Pause teilen sind am Anfang aus.

Für ein eigenes Link-Brückenprogramm gibt es einen Adapter, siehe [Die Link-Brücke](#sync/link-bridge). Benutz ihn nicht zusammen mit dem eingebauten Ableton Link.

## Sicherheit {#plugin-safety}

Ein Plugin darf deine Show nicht anhalten. NyrexVJ überwacht jeden Aufruf:

| Aufruf | Erlaubte Zeit |
| --- | --- |
| Ein Modulationswert, ein Sync-Update, ein Parameter | 20 ms |
| Ein Bild einer Bildquelle oder eines Effekts | 100 ms |
| Eine Instanz erzeugen und zerstören | 500 ms |
| Die Bibliothek laden | 1 s |

Ein Plugin, das zu langsam ist, hängt oder Unsinn liefert, wird für die Sitzung abgeschaltet, das Bild läuft weiter, und die Liste zeigt den Grund. Nach einem Absturz bleibt das Plugin, das gerade lief, beim nächsten Start aus (Sicherer Modus). So stürzt das Programm nicht immer wieder ab.

Was NyrexVJ nicht kann: ein Plugin aufhalten, das mit Absicht Schaden anrichtet oder in fremden Speicher schreibt.

### Gründe, die du lesen kannst {#plugin-reasons}

| Grund | Bedeutung |
| --- | --- |
| Ladefehler | Die Bibliothek ließ sich nicht öffnen oder ist falsch gebaut |
| Aufruf fehlgeschlagen, Ausnahme | Ein Fehler im Plugin |
| Zeitbudget überschritten | Ein Aufruf hat zu lange gedauert oder kam nie zurück |
| Ungültiges Ergebnis | Ein Bild mit falscher Beschreibung |
| Speicherschutz | Das Plugin hat hinter sein Bild geschrieben. Es wird sofort abgeschaltet |
| Grenze erreicht | Zu viele Instanzen oder Quellen |
| Prozess beendet | Sein eigener Prozess ist immer wieder ausgegangen |

## Ein Plugin in einem eigenen Prozess ausführen {#plugin-process}

Mit dem Häkchen In eigenem Prozess ausführen läuft das Plugin in einem zweiten NyrexVJ-Prozess. Stürzt es ab, hängt es oder will es zu viel Speicher, endet nur dieser Prozess, und deine Show läuft weiter. Das ist der sicherere Weg für ein Plugin, das du nicht gut kennst. Am Anfang ist es aus.

- Der Prozess wird innerhalb einer Minute bis zu 3-mal neu gestartet. Danach ist das Plugin mit dem Grund Prozess beendet aus.
- Er hat eine Speichergrenze von 2 GiB.
- Du siehst ihn als zweites NyrexVJ in der Prozessliste. Er endet zusammen mit dem Programm.
- Jeder Aufruf dauert etwas länger, ein Bild etwa 1 ms.
- Effekte laufen dort immer auf dem Prozessor.

Eine Sandbox ist das trotzdem nicht. Das Plugin kann Dateien lesen, das Netzwerk nutzen und Programme starten.

## Grenzen {#plugin-limits}

| Grenze | Wert |
| --- | --- |
| Plugin-Ordner | 16 |
| Quellen pro Plugin | 32 (8 bei Plugins älter als API 1.2) |
| Parameter pro Quelle | 16 (4 bei Plugins älter als API 1.2) |
| Instanzen | 12 pro Plugin, 24 insgesamt |
| Anteil an einem Thread | 80 Prozent, danach wartet die Quelle, und die Seite sagt Gebremst |
| Protokollzeilen | 20 pro Sekunde und Plugin |
| Aufrufe, die nie zurückkamen | 16 in einer Sitzung, danach wird bis zum Neustart kein Plugin mehr geladen |

## API-Versionen und Kategorien {#plugin-versions}

Dieser Teil ist für alle, die Plugins schreiben. Die Schnittstelle ist ein C-Header mit der Version 1.4. Ein Plugin für eine ältere 1.x-Version läuft weiter. Eines, das eine neuere braucht, steht als Nicht kompatibel in der Liste.

| Version | Was sie brachte |
| --- | --- |
| 1.0 | Modulationsquellen und Bildquellen |
| 1.1 | Fähigkeiten (`requires` und `has_capability`), `get_limits`, `set_error` |
| 1.2 | Sync-Quellen, Kategorien, typisierte Parameter, mehr Quellen und Parameter |
| 1.3 | Video-Effekte |
| 1.4 | Shader-Durchgänge für Video-Effekte, die NyrexVJ auf der Grafikkarte zeichnet |

| Kategorie in `plugin.json` | Art |
| --- | --- |
| `control.input` | Modulationsquelle |
| `source.video` | Bildquelle |
| `sync.provider` | Sync-Quelle |
| `effect.video` | Video-Effekt, braucht API 1.3 |

Die Namen `source.audio`, `control.output`, `effect.audio` und `service.background` sind für später reserviert. Ein Plugin, das einen davon benutzt, ist Nicht kompatibel.

## Ein Plugin schreiben {#plugin-write}

Ein Plugin ist eine Bibliothek mit einer exportierten Funktion, `nyrexvj_plugin_entry`. Der Header ist plugins/include/nyrexvj_plugin.h, die vollständige Referenz steht in docs/PLUGINS.md des Projekts.

1. Schreib `plugin.json`: das Format `nyrexvj-plugin`, eine eindeutige ID, einen Namen, eine Version, die API-Version und die Bibliotheksdatei für jedes System (`linux-x64`, `windows-x64`).
2. Schreib die Einstiegsfunktion. Sie füllt eine Tabelle mit den Quellen, ihrer Art und ihren Parametern aus.
3. Schreib die Funktion jeder Art. Eine Modulationsquelle schreibt eine Zahl von 0 bis 1, eine Bildquelle ein Bild mit 1280 x 720 als RGBA mit geradem Alpha, eine Sync-Quelle das Tempo und ihren Status, ein Video-Effekt ein Ausgangsbild.
4. Bau eine Bibliothek. Einfaches C99 reicht.
5. Kopier den Ordner in den Plugin-Ordner und prüf ihn mit `--plugin-selftest ORDNER`, einmal mit und einmal ohne `--plugin-isolated`.

Aufrufe laufen in eigenen Threads. Ein Plugin darf nicht ewig warten, keine Threads starten, die länger leben als `destroy`, und braucht eine Sperre um globalen Zustand.

## Beispiel-Plugins {#plugin-examples}

| Ordner im Projekt | Was er zeigt |
| --- | --- |
| plugins/example/ | Eine Modulationsquelle (Pulse) und eine Bildquelle (Plasma) |
| plugins/example-sync/ | Eine simulierte Sync-Sitzung mit typisierten Parametern |
| plugins/example-effect/ | Ein Video-Effekt auf dem Prozessor (Tone) |
| plugins/example-gpu-effect/ | Ein Video-Effekt mit Shader-Durchgängen (Colour Split) |
| plugins/link-bridge-adapter/ | Der Adapter für die Link-Brücke |

```
cmake -S . -B build
cmake --build build --target nyrexvj_example_plugin
```

Das Ergebnis ist der Ordner `build/plugins/nyrexvj-example`. Kopier ihn in den Plugin-Ordner.

## Dateien und Startoptionen {#plugin-files}

| Datei oder Option | Was sie enthält oder macht |
| --- | --- |
| `plugins/<Ordner>/plugin.json` | Die Beschreibung eines Plugins |
| `plugins/config.json` | Welche Plugins an sind, ihre Slots und Werte |
| `plugins/disabled.json` | Die Plugins im Sicheren Modus |
| `--no-plugins` | Startet einmal ohne Plugins |
| `--plugin-selftest ORDNER` | Lädt ein Plugin, prüft es und endet bei einem Fehler mit 1 |

## Was nicht geprüft und nicht ausprobiert ist {#plugin-tried}

Die Regeln oben prüfen automatische Tests unter Windows und Linux, mit Test-Plugins, die jede Regel absichtlich brechen. Nicht von den Entwicklern ausprobiert: Plugins von anderen Autoren, Sync-Plugins mit einem echten Partner wie Ableton Live und die Kosten von Video-Effekten auf vielen verschiedenen Grafikkarten. Schau auf Verzögerung im Bild und auf die Bildrate, bevor du eines in einer Show benutzt.

# Show aus Resolume übernehmen {#resolume-import}

ResoPort liest eine Komposition, die du in Resolume gespeichert hast, und baut daraus eine NyrexVJ-Show. Clips, Namen, Decks und Mischmodi kommen mit, Effekte nicht. Hier stehen der Weg und die Arbeit, die übrig bleibt. Was genau gelesen wird, steht unter [Import aus Resolume (ResoPort)](#presets/resoport). Dazu passen: [Das Fenster im Überblick](#tour), [Presets und Sitzungen](#presets).

## Was mitkommt {#reso-what}

| Kommt mit | Kommt nicht mit |
| --- | --- |
| Video- und Bild-Clips an derselben Stelle im Raster | Effekte und ihre Werte. Sie stehen im Bericht |
| Namen von Clips, Decks und Komposition | Generatoren von Resolume, außer Text, wenn du es anhakst |
| Deckkraft und Mischmodus der Ebenen | Clip-Einstellungen wie Loop, Tempo, Anfang und Ende |
| Bis zu 16 Ebenen, 32 Spalten und 16 Decks | Advanced Output: Slices, Masken, Screens |
| Textblöcke, nur die Wörter, wenn du es anhakst | Zuordnungen für MIDI, OSC und DMX, das Dashboard |

## Das brauchst du {#reso-need}

- Die Komposition als `.avc`-Datei. Nimm in Resolume Composition, Save As.
- Die Mediendateien, am besten im selben Ordner wie die `.avc`-Datei.
- FFmpeg für die Videos. DXV-Dateien werden dabei in HAP umgewandelt, das braucht Zeit und Platz auf der Platte.

## Schritt für Schritt {#reso-steps}

1. Speicher deine offene NyrexVJ-Show als Preset.
2. Öffne Datei, Resolume-Komposition importieren (ResoPort)..., oder zieh die `.avc`-Datei auf das Fenster.
3. Liegen die Medien woanders, tipp diesen Ordner in das zweite Feld.
4. Drück Datei prüfen und lies den Bericht. Er nennt die Clips, die kommen, die Dateien, die fehlen, und was weggelassen wird.
5. Nimm den Haken bei Decks weg, die du nicht brauchst.
6. Wähl den Modus. Als neues Preset speichern, offene Komposition behalten ist der sichere.
7. Drück Importieren und warte, bis die Medien kopiert sind.
8. Spiel jede Spalte einmal ab. Clips, die noch umgewandelt werden, kommen nach einer Weile.

## Die Arbeit danach {#reso-after}

1. Drück Bericht speichern, bevor du weitermachst. Er nennt jeden Effekt mit seinen Werten, Ebene für Ebene.
2. Leg ähnliche Effekte an ihren Platz. Die meisten haben in der Bibliothek ein Gegenstück mit gleichem oder ähnlichem Namen.
3. Stell Schleifenmodus und Tempo bei den Clips ein, die es brauchen. Mehrere Zellen auf einmal gehen mit [Gemeinsame Einstellungen](#clip-grid/cell-selection).
4. Bau die Ausgaben neu, siehe [Projektor oder LED-Wand](#projector-led) oder [Mehrere Welt-Bildschirme in einem Bild](#world-screens).
5. Richte den Controller neu ein, siehe [MIDI-Controller einrichten](#midi-controller).

## Wenn es nicht klappt {#reso-trouble}

| Was du siehst | Was du tust |
| --- | --- |
| Die Datei endet auf .pack oder .avc2 | Öffne sie in Resolume und speicher sie als `.avc` |
| Viele Medien nicht gefunden | Kopier die Medien neben die `.avc`-Datei, oder tipp ihren Ordner ein und drück noch einmal Datei prüfen |
| Das Video ist da, bleibt aber schwarz | Es wird noch umgewandelt, oder es ist DXV und FFmpeg fehlt. Siehe [DXV-Videos](#video/dxv) |
| Das Ergebnis gefällt dir nicht | Komposition von vor dem Import wiederherstellen, oder Bearbeiten, Rückgängig |

> Hinweis: ResoPort ist mit wenigen echten Resolume-Dateien entstanden. Prüf deine Show von der ersten bis zur letzten Spalte, bevor du sie spielst.

# Show auf einen anderen PC bringen {#move-show}

Du hast die Show zu Hause gebaut und spielst sie auf einem anderen Rechner. Ein Show-Paket trägt die Show mit allen Dateien in einer einzigen Datei. Hier steht, wie du es packst, öffnest und prüfst. Alle Einzelheiten zum Paket stehen unter [Show-Pakete](#presets/show-packages). Dazu passen: [Ein Reserve-PC für den Abend](#backup-pc), [Dateien und der Datenordner](#files).

## Was mitkommt und was nicht {#move-what}

| Kommt im Paket mit | Bleibt zurück |
| --- | --- |
| Decks, Clips, Effekte, Farben, Makros | Plugins. Der andere PC braucht sie installiert |
| Deine Bilder, Videos, Shader, Modelle, Texte | Die Wahl von Audiogerät, Kamera, NDI-Sender |
| Presets und Venue-Setups, die du anhakst | OBS mit seinen Szenen und dem Stream-Schlüssel |
| Cue-Liste und Zeitleiste, wenn du sie anhakst | Grafiktreiber und FFmpeg |
| MIDI-, OSC- und DMX-Zuordnungen und Tastenkürzel, mit Meine Steuerung einpacken | Die Schalter für Spout und NDI |

## Packen {#move-pack}

1. Öffne Datei, Show-Paket exportieren....
2. Tipp einen Namen ein und drück Ort vorschlagen, oder tipp einen Pfad auf deinem USB-Stick ein.
3. Klapp Presets, die mitgepackt werden und Venue-Setups, die mitgepackt werden auf und hak an, was du brauchst.
4. Hak Cue-Liste mitpacken, Zeitleiste mitpacken und Meine Steuerung einpacken an, wenn du sie benutzt.
5. Drück Prüfen, was hineinkommt. Lies die Liste: Fehlende Dateien stehen hier.
6. Drück Paket erstellen. Am Ende sagt eine Zeile Show-Paket gespeichert und den Pfad.

## Auf dem anderen PC öffnen {#move-open}

1. Installier NyrexVJ, am besten dieselbe Version, und richte FFmpeg ein, siehe [FFmpeg für Video einrichten](#install/install-ffmpeg).
2. Kopier das Paket vom Stick auf die Platte des PCs.
3. Zieh die Datei auf das NyrexVJ-Fenster oder öffne Datei, Show-Paket importieren.... Drück Paket prüfen.
4. Gibt es dort schon Dateien mit demselben Namen, wähl Meine behalten, Beide behalten oder Meine ersetzen, vorher sichern.
5. Drück Importieren, dann Show öffnen.

## Dort prüfen {#move-check}

- Öffne Zeitleiste, Check vor der Show....
- Wähl das Audiogerät und spiel Musik.
- Wähl die Anzeige jeder Ausgabe, oder lad das Venue-Setup und schau in die Liste der Anzeigen. Die Nummer einer Anzeige ist auf jedem PC anders.
- Lad das Controller-Profil und beweg jeden Fader einmal.
- Spiel jede Spalte einmal und schau auf die Bildrate. Eine schwächere Karte braucht vielleicht Ebenen-Auflösung auf Ausgewogen.
- Schalt Spout oder NDI wieder ein und schau in OBS nach.

## Wenn es nicht klappt {#move-trouble}

| Was du siehst | Was du tust |
| --- | --- |
| Einige Zellen sind leer oder sagen Datei fehlt | Drück Fehlende Dateien suchen und zeig auf die Platte mit den Originalen |
| Das Paket wird abgelehnt | Es kommt von einem neueren NyrexVJ. Aktualisier diesen PC |
| Videos laufen nicht | Auf diesem PC fehlt FFmpeg |
| Ein Effekt fehlt | Er gehört zu einem Plugin. Installier es unter Einstellungen, Plugins |
| Die Farben der Ausgabe sind anders | Die Einstellungen der Anzeige gehören zum Venue-Setup und zum Bildschirm, siehe [Die Anzeige einer Ausgabe](#color/color-display) |

<!-- part: Einstellungen und Hilfe {#help} -->

# Fehlersuche und häufige Fragen {#troubleshooting}

Fang mit dem an, was du siehst. Der erste Teil dieses Kapitels geht nach Symptomen und nennt zuerst die schnellen Prüfungen. Der zweite Teil geht nach Bereichen und zitiert Meldungen so, wie das Programm sie zeigt. Mitten in der Show geh zu [Während des Events](#event-checklists/during-event), das ist kürzer. Dazu passen: [Wenn es ruckelt](#stutter), [Checklisten: vor und während des Events](#event-checklists), [Leistung](#performance).

## Was siehst du? {#symptoms}

| Symptom | Geh zu |
| --- | --- |
| Gar kein Bild | [Das Bild ist schwarz](#troubleshooting/black-picture) |
| Die Vorschau stimmt, die Ausgabe ist schwarz oder steht | [Schwarze Ausgabe](#troubleshooting/black-output) |
| Die Audio-Anzeigen bewegen sich nicht | [Es kommt kein Ton an](#troubleshooting/no-sound) |
| Die Anzeigen bewegen sich, das Bild reagiert nicht | [Die Visuals reagieren nicht auf die Musik](#troubleshooting/no-reaction) |
| Das Bild läuft neben dem Beat | [Der Beat stimmt nicht](#troubleshooting/no-beat) |
| OBS zeigt nichts | [OBS zeigt nichts](#troubleshooting/obs-nothing) |
| Die Welt zeigt nichts | [Der Stream erscheint nicht in VRChat](#troubleshooting/no-vrchat-stream) |
| Lampen sind falsch, tot oder hängen | [Das Licht stimmt nicht](#troubleshooting/light-wrong) |
| Der Controller tut nichts | [Der Controller tut nichts](#troubleshooting/controller-dead) |
| Es ruckelt | [Wenn es ruckelt](#stutter) |
| Ein Video läuft nicht | [Ein Video spielt nicht ab](#troubleshooting/video-no-play) |
| Das Programm hat sich geschlossen oder startet nicht | [Das Programm ist abgestürzt](#troubleshooting/crash), [Start](#troubleshooting/trouble-start) |

## Das Bild ist schwarz {#black-picture}

Geh die Liste von oben nach unten durch. Das Fenster Ausgabe zeigt dir, ob das Bild schon in NyrexVJ selbst schwarz ist.

| Prüf das | So geht es |
| --- | --- |
| Ist Blackout an? | Drück einmal `B`. Der Knopf Blackout im Fenster Status leuchtet, solange er an ist |
| Steht der Master-Pegel auf null? | Der Fader V im Block Komp oder Pegel im Fenster Master |
| Läuft überhaupt ein Clip? | Eine laufende Zelle hat einen Rahmen in der Akzentfarbe. Drück `1` |
| Ist die Ebene zu sehen? | Fader V und M der Ebene hoch, B aus, und keine andere Ebene auf S (Solo) |
| Steht der Crossfader auf der leeren Seite? | Schieb ihn in die Mitte oder stell die Ebenen auf Neutral |
| Ist es ein Effekt? | Schalt die Master-Effekte mit B einen nach dem anderen aus |
| Ist der Clip selbst schwarz? | Probier Plasma. Geht das, schau ins Clip-Fenster des anderen Clips, dort steht der Fehler |
| Ist dieser PC ein Standby oder Follower? | Ein Standby hält seine Ausgaben mit Absicht schwarz, siehe [Hot-Standby](#sync/sync-failover) |

Steht AUSGABE SCHWARZ in der Menüleiste, hat die Bildüberwachung das schwarze Bild gefunden, siehe [Ausgabe- und Speicherüberwachung](#performance/perf-watch).

## Schwarze Ausgabe {#black-output}

Das Fenster Ausgabe in NyrexVJ zeigt ein Bild, aber der Projektor, der zweite Bildschirm oder OBS nicht, oder das Bild dort steht.

| Was du siehst | Wahrscheinliche Ursache | Was du tust |
| --- | --- | --- |
| Das Ausgabefenster ist schwarz | Eine Slice versteckt alles: Diese Slice anzeigen ist aus, oder ein Maskenbild fehlt | Einstellungen, Ausgabe: Schau dir die Slices an. Alles für diesen Ausgang zurücksetzen hilft, wenn du kein Mapping zu verlieren hast |
| Das Ausgabefenster zeigt ein Gitter | Testbild ist an | Haken wegnehmen |
| Das Ausgabefenster steht | Einfrieren ist für diese Ausgabe an | Haken wegnehmen |
| Es gibt kein Ausgabefenster | Es wurde geschlossen, zum Beispiel mit `F8` oder `Strg+Umschalt+D` | `F8` öffnet es wieder |
| Bildschirm fehlt | Die Anzeige ist aus oder nicht angeschlossen | Schalt sie ein. Das Fenster geht von allein dorthin zurück |
| AUSGABE EINGEFROREN in der Menüleiste | Das Bild hat sich fünf Sekunden lang nicht geändert | Starte einen anderen Clip. Läuft eine Kamera oder ein Stream, ist deren Signal weg |
| Alles steht, auch die Uhr | Der Grafiktreiber hat neu gestartet, oder das Programm hängt | Warte zehn Sekunden, starte NyrexVJ dann neu und hol die letzte Sicherung zurück |

## Es kommt kein Ton an {#no-sound}

1. Öffne den Reiter Audio. Bewegt sich eine Anzeige, ist der Ton da, lies im nächsten Abschnitt weiter.
2. Öffne den Reiter Status, Audio-Eingang. Lies die Zeile unter der Liste. Auf diesem Gerät kommt kein Ton an heißt, dass das Gerät da ist, aber schweigt.
3. Spiel Musik und probier die anderen Einträge unter Systemaudio. Windows hat oft mehrere Geräte mit fast demselben Namen. Richtig ist das, auf dem du die Musik hörst.
4. Drück Geräte aktualisieren, wenn dein Gerät fehlt. Ein Headset, das du später eingeschaltet hast, erscheint erst dann.
5. Wähl Demo-Signal. Bewegen sich die Anzeigen jetzt, ist NyrexVJ in Ordnung, und es liegt am Gerät oder an seinem Pegel.
6. Bei einem Eingang prüf in Windows unter Einstellungen, Datenschutz, Mikrofon, ob Desktop-Programme ihn benutzen dürfen.

Mehr Fälle stehen unter [Wenn etwas nicht klappt](#audio/audio-problems), und wie du nur ein Programm hörst, unter [Nur den Ton eines Programms](#one-program-sound).

## Die Visuals reagieren nicht auf die Musik {#no-reaction}

Die Anzeigen bewegen sich, aber das Bild nicht.

1. Öffne das Fenster Ebene, Audio-Reaktivität. In einer Zeile darf die erste Liste nicht auf Aus stehen, und der Regler muss über null sein.
2. Gib dem Wert Platz. Steht Deckkraft schon auf 1, kann ein Slot sie nicht höher schieben. Stell sie auf 0,6.
3. Schau nach, ob du die Ebene geändert hast, die du auch siehst. Ihr Kürzel in der Ebenenleiste leuchtet, wenn sie gewählt ist.
4. Bei einem Effekt wähl in der Zeile unter seinen Reglern ein Band, einen Modus und ein Ziel, siehe [Auf die Musik reagieren](#effects/effect-react).
5. Kleben Bass und Pegel ständig oben, senk Verstärkung unter Einstellungen, Audio.

Ohne Audioquelle folgen die Clips dem BPM-Takt. Sie bewegen sich also trotzdem, nur nicht mit der Musik.

## Der Beat stimmt nicht {#no-beat}

| Was du siehst | Was du tust |
| --- | --- |
| Es wird kein Tempo gefunden | Die Musik hat keine klare Kick. Tipp mindestens achtmal `Leertaste`. Oder wähl unter Beat-Verfolgung Verbessert |
| Das Tempo ist halb oder doppelt so groß | Drück /2 oder x2 neben dem BPM-Feld |
| Das Tempo stimmt, die Schläge kommen zu früh oder zu spät | Mit Verbessert beweg Audio-Latenz. Für jede andere Quelle nimm Latenz unter Einstellungen, Sync |
| Wechsel kommen auf dem falschen Schlag des Takts | Drück im Fenster Trigger genau auf der Eins Takt beginnt hier |
| Das Tempo springt herum | Schalt BPM mit Audio synchronisieren aus und tipp. Oder senk die Beat-Schwelle |
| Ein Clip startet zu spät | Die Quantisierung wartet auf den Beat. Stell sie im Fenster Trigger auf Aus |
| Tippen ändert nichts | Eine andere Quelle führt die Clock. Einstellungen, Sync, Clock-Quelle auf Manuell |
| Es bewegt sich gar nichts | Die Transportleiste steht auf Pause. Drück unter dem Raster Abspielen |

## OBS zeigt nichts {#obs-nothing}

1. Ist im Menü Ausgabe Per Spout an OBS senden angehakt? In der Statusleiste muss Spout stehen. Spout gibt es nur unter Windows.
2. Ist das obs-spout2-plugin installiert, und wurde OBS danach neu gestartet?
3. Ist die Quelle von der Art Spout2 Capture, und ist darin der Sender NyrexVJ gewählt?
4. Ist die Quelle sichtbar (das Auge) und nicht von einer anderen verdeckt?
5. Auf einem Laptop mit zwei Grafikkarten müssen beide Programme auf derselben Karte laufen. Stell beide in den Windows-Grafikeinstellungen auf Höchstleistung.
6. Hast du unter Ausgabe, Video-Routing... für Spout eine andere Ebene gewählt? Stell es zurück auf Master.

Hilft nichts davon, öffne mit Ausgabe, Ausgabefenster öffnen das Fenster und nimm es in OBS als Fensteraufnahme, oder nimm NDI. Der ganze Weg steht unter [In eine VRChat-Welt streamen](#stream-to-vrchat).

## Der Stream erscheint nicht in VRChat {#no-vrchat-stream}

Such die Stelle, an der das Bild verloren geht, von deinem PC bis in die Welt.

| Schritt | Prüf das | Wenn es nicht stimmt |
| --- | --- | --- |
| 1. NyrexVJ | Das Bild ist im Fenster Ausgabe | [Das Bild ist schwarz](#troubleshooting/black-picture) |
| 2. OBS | Bild und Tonpegel bewegen sich, OBS sagt, dass es live ist | [OBS zeigt nichts](#troubleshooting/obs-nothing) |
| 3. Server | Der Link für Zuschauer läuft auf einem anderen PC in VLC | Schlüssel falsch, Bitrate über der Grenze, falscher Server. Schau auf die Seite des Dienstes |
| 4. Welt, Player | Der Player steht auf AVPro oder Stream, nicht auf YouTube oder Unity | Stell die Art um und gib den Link neu ein |
| 5. Welt, Link | Es ist der Link für Zuschauer, `rtspt://` oder `https://` mit `.m3u8` | Die Adresse zum Senden läuft nie |
| 6. VRChat | In den Einstellungen von VRChat ist Allow Untrusted URLs an | Das braucht jeder Gast bei Servern, die nicht auf der Liste von VRChat stehen |
| 7. Welt, andere | Ein anderer Gast sieht es | Dann hat nur dein VRChat das Problem: Drück am Player den Knopf zum Neuladen |

- **Nur manche Gäste sehen es.** Manche haben Untrusted URLs aus, manche eine schwache Leitung. Die Welt kann einen zweiten Player mit kleinerer Qualität haben.
- **Es bricht nach einer Weile ab.** Der Upload oder der Server ist am Limit. Senk die Bitrate um ein Drittel.
- **Bild ohne Ton.** Schau auf die Pegel in OBS. Dann auf die Lautstärke des Players und der Welt in VRChat.
- **Die Verzögerung ist lang.** Ein Link auf `.m3u8` ist zehn Sekunden und mehr hinterher. Frag deinen Dienst nach einem Link mit `rtspt://`.

## Das Licht stimmt nicht {#light-wrong}

| Was du siehst | Wahrscheinliche Ursache | Was du tust |
| --- | --- | --- |
| Keine Lampe tut etwas | Der Streifen ist aus, am falschen Rand oder in OBS abgeschnitten | Einstellungen, Bühne: Streifen ins Video zeichnen, Position. Schau dir das Bild in OBS an |
| Alle Lampen bleiben an oder blinken der Reihe nach | Ein Testmuster läuft noch | Stell Testmuster auf Aus |
| Die falschen Lampen reagieren | Universum oder Kanal stimmt nicht, oder die Kanalanordnung | Stell 40 Spalten pro Universum (520 Zellen) ein und vergleich den Patch |
| Das Licht flackert oder zittert | Zu wenig Bitrate, oder der Streifen wurde skaliert | Überall 1920 x 1080, mehr Bitrate |
| Die Lampen kommen zu spät | Das ist die Verzögerung des Streams | Nichts zu tun. Bild und Licht haben dieselbe Verzögerung und passen zusammen |
| Art-Net kommt nicht an | Adresse, Port oder Firewall | Einstellungen, Bühne: die grüne Zeile Sendet an mit dem Paketzähler. Dann die Firewall des anderen PCs |
| Lampen bleiben nach dem Ende stehen | Der letzte Wert bleibt | Zieh die Werte auf 0, bevor du ausschaltest |

Der Weg von Anfang an steht unter [VRSL-Licht durch das Bild](#vrsl-light) und [Licht mit HNode](#hnode).

## Der Controller tut nichts {#controller-dead}

1. Einstellungen, Steuerung, Abschnitt MIDI: Ist der Controller unter Gerät gewählt, und ist die Zeile darunter grün?
2. Beweg einen Fader. Ändert sich Letzte Nachricht, steht die Verbindung, und es fehlt nur die Zuordnung, oder sie liegt auf einer anderen Seite.
3. Kommt nichts an, hält ein anderes Programm den Controller fest. Schließ es. DJ-Programme und die Software des Herstellers machen das oft.
4. War das Kabel kurz ab? Drück Geräte aktualisieren und wähl den Controller neu.
5. Kein Gerät in der Liste: anderes Kabel, anderer USB-Anschluss, kein Hub, der Treiber des Herstellers.
6. Hat jemand ein anderes Profil geladen? Lad deins unter Controller-Profile.

Die Tasten gehen auf jeden Fall weiter: `1` bis `8` für Spalten, `B` für Blackout. Weitere Meldungen stehen unter [MIDI oder OSC tut nichts](#troubleshooting/control-nothing).

## Das Programm ist abgestürzt {#crash}

Starte NyrexVJ neu. Das Fenster Arbeit wiederherstellen geht auf.

1. Wähl die erste Zeile unter Automatische Sicherungen. Sie ist als neueste markiert und höchstens 30 Sekunden alt, wenn du etwas geändert hattest.
2. Drück Auswahl wiederherstellen. Alle Decks und Clips sind wieder da.
3. Starte eine Spalte, falls nichts läuft. Prüf dann Ausgabe, Spout und Audiogerät.

Die Netzwerk-Ausgabe startet nie von allein wieder. Spout und der NDI-Sender des Hauptbilds starten wieder, wenn sie beim normalen Schließen an waren.

Stürzt es sofort wieder ab:

| Probier | So geht es |
| --- | --- |
| Ohne Plugins | Mit `--no-plugins` starten |
| Ohne die Sitzung | Im Fenster Neu beginnen drücken oder mit `--fresh` starten |
| Mit der Standardanordnung | Mit `--reset-interface` starten |
| Eine ältere Version | Einstellungen, Updates, Versionen, siehe [Updates](#install/updates-intro) |

Für einen langen Abend schalt in den Einstellungen Nach einem Absturz von selbst neu starten ein, siehe [Nach einem Absturz: Arbeit wiederherstellen](#interface/crash-recovery). Schick danach bitte einen Bericht, siehe [Einen Bericht sammeln](#troubleshooting/trouble-report).

## Start {#trouble-start}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Das Fenster öffnet sich nicht und das Programm endet sofort | Der Grafiktreiber hat keinen OpenGL-3.3-Kontext geliefert. Das Protokoll sagt Could not create a window with an OpenGL 3.3 core context | Aktualisier den Grafiktreiber. Ein Software-OpenGL-Treiber geht auch, aber langsam. NyrexVJ zeigt kein Meldungsfenster, lies also das Protokoll. |
| Das Fenster liegt außerhalb des Bildschirms oder die Panels sind durcheinander | Eine gespeicherte Position oder Anordnung passt nicht mehr zum Bildschirm | Siehe [Wenn Anordnung oder eine Einstellungsdatei beschädigt ist](#interface/interface-recovery) und die Reset-Optionen unter [Startoptionen](#cli/cli-common). |

## Bild, Ausgaben und Projektoren {#trouble-picture}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Das Ausgabefenster konnte nicht geöffnet werden | Das System hat das Fenster verweigert. Das Protokoll sagt Could not create the output window | Lies das Protokoll und öffne die Ausgabe noch einmal. |
| Ausgabe-Bildschirm fehlt in der Statusleiste, Bildschirm fehlt auf der Ausgabeseite | Der Bildschirm oder Projektor einer Ausgabe ist nicht angeschlossen oder liegt an einer anderen Stelle | Schließ ihn wieder an. Die Ausgabe wartet in einem Fenster und geht wieder in den Vollbildmodus, wenn der Bildschirm zurück ist. Bei zwei gleichen Bildschirmen und nur einem angeschlossenen wartet eine Ausgabe, und Zwei Ausgaben liegen auf derselben Anzeige kann erscheinen. Einen echten Bildschirm oder Projektor abzuziehen wurde nie probiert. |
| Tearing oder wiederholte Bilder auf manchen Ausgaben | Die Ausgaben liegen auf Bildschirmen mit unterschiedlicher Bildwiederholrate, und der Software-Frame-Lock kann sie nicht im Takt halten. NyrexVJ steuert kein Genlock | Nimm Bildschirme mit gleicher Bildwiederholrate für Ausgaben, die zusammen laufen müssen. |
| Flächen eines 3D-Mappings verdecken sich in falscher Reihenfolge | Das Ausgabefenster hat vom Treiber keinen Tiefenpuffer bekommen und zeichnet die Flächen in Listenreihenfolge. Der Block 3D-Mapping zeigt eine orange Zeile, und das Protokoll sagt es | Bring die Flächen von hinten nach vorn in Reihenfolge. Es wurde kein Treiber gesehen, der einem Fenster keinen Tiefenpuffer gibt. |
| Das Bild bleibt schwarz oder steht, nachdem der Grafiktreiber neu gestartet ist | Ein Treiber-Reset, zum Beispiel eine Zeitüberschreitung des Treibers unter Windows | Starte NyrexVJ neu und mach mit dem Autosave weiter. Beim nächsten Mal können Grafiktreiber-Resets erkennen und Ausgabebild überwachen es neu starten oder melden, siehe [Bildrate und Budget](#performance/perf-frame). Ein Reset auf einer echten Grafikkarte wurde nie ausgelöst. |

## Netzwerk-Streams, NDI und Kameras {#trouble-streams}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| NDI-Runtime nicht gefunden. Siehe Einstellungen, Ausgabe. | Die NDI-Runtime ist nicht installiert oder nicht zu finden | Installier die NDI-Runtime mit NDI Tools herunterladen. NDI wurde nie mit der echten Runtime ausgeführt. |
| Netzwerk-Streams sind nicht verfügbar | Die FFmpeg-Bibliotheken fehlen | Richte FFmpeg ein, siehe [FFmpeg](#video/ffmpeg). |
| Die vier Stream-Clips bleiben leer | Netzwerk-Stream-Eingänge erlauben ist aus, wie am Anfang | Hak es nur an, wenn du RTSP-, SRT- oder UDP-Video empfangen willst. |
| Eine Lausch-Adresse wird abgelehnt | Eine udp://- oder srt://-Lausch-Adresse ohne Host würde auf jeder Netzwerkkarte einen Port öffnen | Nimm eine Adresse wie 127.0.0.1, oder hak Auf allen Netzwerkadressen lauschen an. |
| Die Netzwerk-Ausgabe konnte nicht gestartet werden, oder Verbindung fehlgeschlagen, neuer Versuch in 5 s | FFmpeg fehlt (FFmpeg wird für die Netzwerk-Ausgabe gebraucht und wurde nicht gefunden.) oder der Empfänger ist nicht erreichbar | Richte FFmpeg ein, prüf Adresse, Port und Firewall des Empfängers. NyrexVJ versucht es von selbst noch einmal. |

Probier den ganzen Weg vom Sender zum Empfänger vor dem Event zu Hause aus. Siehe [Live-Quellen: Spout, NDI und Kameras](#live-sources).

## Ein Video spielt nicht {#video-no-play}

Video braucht die FFmpeg-Bibliotheken. Schau ins Clip-Fenster. Sagt es, dass FFmpeg fehlt, nutz FFmpeg einrichten. Spielt das Video ruckelig, schau dir den Video-Monitor unter Einstellungen, Leistung an und probier eine HAP-Version der Datei.

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| FFmpeg fehlt oder ist unvollständig. | Die FFmpeg-Bibliotheken werden nicht gefunden | Nutz FFmpeg einrichten, siehe [FFmpeg](#video/ffmpeg). |
| Die Datei dieses Clips fehlt. Der Clip bleibt im Projekt und spielt wieder, sobald die Datei zurück ist. | Die Datei wurde verschoben oder umbenannt, oder ihr Laufwerk ist nicht angeschlossen | Leg die Datei zurück oder verknüpf sie neu mit der [Medienverwaltung](#video/media-manager). Sie findet fehlende und doppelte Medien und löscht oder verschiebt nie etwas. |
| Ein Video endet zu früh | Die Datei ist abgeschnitten | Abgeschnittene Testdateien geben eine Meldung. Beschädigte Dateien aus echten Quellen wurden nicht probiert, kopier oder konvertier die Datei also neu. |
| Eine Dolby-Vision- oder HDR10+-Datei sieht falsch aus | Der Video-Monitor erkennt und nennt sie nur. Die Basisschicht spielt, die Zusatzdaten werden ignoriert | Wandle die Datei vor der Show in HDR10 (PQ, BT.2020) oder SDR um. |

## Ein Video sieht flau und grau aus {#hdr-flat}

Die Datei ist wahrscheinlich ein HDR-Video. Der Video-Monitor unter Einstellungen, Leistung sagt es dir.

1. Öffne Einstellungen, Leistung, Farbe.
2. Setz das Häkchen bei HDR-Videos auf SDR abbilden (Tone Mapping). In einer Einstellungsdatei aus einer alten Version ist es aus.
3. Lass Videofarben auf der Grafikkarte umrechnen an, sonst bewirkt die erste Option nichts.
4. Immer noch falsch? Ändere Referenzweiß und Spitzenhelligkeit des Videos.

HAP-Videos und Videos, die der Prozessor umrechnet, bleiben flau. Wandle so eine Datei vor der Show in SDR um.

## Ein Shader lässt sich nicht kompilieren {#shader-error}

Das Clip-Fenster zeigt die Meldung mit der Zeilennummer deiner Datei. Korrigier die Datei und speicher sie, NyrexVJ lädt sie neu. Bis dahin läuft die letzte funktionierende Version weiter.

## MIDI oder OSC tut nichts {#control-nothing}

Die Einstellungsseite zeigt die letzte Nachricht, die angekommen ist. Ändert sie sich, steht die Verbindung, und es fehlt nur die Zuordnung. Ändert sie sich nicht:

| Signal | Prüf das |
| --- | --- |
| MIDI | Der richtige Eintrag unter Gerät. Kein anderes Programm hält den Controller fest. Unter Linux steht er in `aconnect -l` |
| OSC | OSC-Nachrichten empfangen ist angehakt, der Port ist 9010, und die Firewall lässt den anderen Rechner durch |
| DMX | DMX über Art-Net empfangen ist angehakt, der Port stimmt, und das Pult sendet an diesen Rechner. Das Fenster zählt die Pakete |

Ausgabe, MIDI-, OSC- und DMX-Monitor... zeigt alles, was ankommt.

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| NyrexVJ konnte diesen MIDI-Port nicht öffnen | Der Port ist weg, oder ein anderes Programm hat ihn | Steck den Controller neu an, schließ das andere Programm oder wähl einen anderen Port |
| Die Webseite lädt nicht | Die Web-Oberfläche ist aus, bis du sie einschaltest, und jede Anfrage braucht das Token | Setz das Häkchen bei Web-Oberfläche einschalten und nimm das Token, das dort steht |
| Ein Gast zeigt konnte sich nicht anmelden, ist für eine Minute gesperrt oder nutzt eine Version, die nicht passt | Die Einladung passt nicht, zu viele falsche Versuche, oder eine andere Version | Schick eine neue Einladung. Beide Rechner brauchen dieselbe Version. Siehe [Zusammenarbeit](#control/control-collab) |

## Aufnahme {#trouble-recording}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Für die Aufnahme wird FFmpeg gebraucht, es wurde aber nicht gefunden. | Kein FFmpeg | Richte FFmpeg ein, siehe [FFmpeg](#video/ffmpeg). |
| Mit diesem FFmpeg funktioniert auf diesem Computer kein Videoformat. | Der FFmpeg-Build hat keinen Encoder, den NyrexVJ nutzen kann | Nimm einen anderen FFmpeg-Build, zum Beispiel den, den NyrexVJ einrichtet. |
| Dieses Format kann keinen Ton speichern. | Das gewählte Format hat keine Tonspur | Wähl ein anderes Format oder schalt den Ton aus. |
| Die Aufnahme konnte nicht gestartet werden, oder Aufnahme fehlgeschlagen | Die Seite und das Protokoll nennen den Grund: Die Protokollzeile beginnt mit Recording failed | Lies diese Zeile. Siehe [Aufnahme](#recording). |

## Updates {#trouble-updates}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Automatische Updates sind auf diesem System nicht verfügbar | Unter Linux braucht der Updater `libcurl.so.4` | Installier libcurl, oder nutz Download-Seite öffnen und installier von Hand. |
| Du willst die alte Version zurück | Eine neue Version hat ein Problem | Einstellungen, Updates, Versionen: Versionsliste laden, Version wählen, Zurück auf Version, Jetzt neu starten. Deine Einstellungen werden vorher kopiert. Dein Datenordner bleibt, wie er ist, aber eine ältere Version liest Dateien einer neueren nur so weit, wie sie sie kennt. |
| Die Versionsliste ist leer oder sagt, dass GitHub die Anfrage abgelehnt hat | Zu viele Anfragen in kurzer Zeit oder keine Verbindung | Versuch es später noch einmal. Ohne die Liste nutz Download-Seite öffnen und nimm das Release von Hand. |

Scheitert ein Update immer wieder, nimm die Datei von der Releases-Seite und ersetz die alte von Hand. Dein Datenordner bleibt unberührt. Siehe [Updates](#install/updates-intro).

## Plugins {#trouble-plugins}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Sicherer Modus: Das Plugin lief, als NyrexVJ abgestürzt ist. | Der Absturzbericht nannte das Plugin, und es steht in `plugins/disabled.json` | Kümmere dich um die Ursache und drück dann Wieder aktivieren. |
| Fehlgeschlagen, oder Ein fehlgeschlagenes Plugin bleibt ausgeschaltet, bis NyrexVJ neu gestartet wird. | Das Plugin war zu langsam, hing oder ist gescheitert und wurde für diese Sitzung ausgeschaltet | Aktualisier oder entferne das Plugin und starte NyrexVJ neu. Mit In eigenem Prozess ausführen wird nur dieser Prozess gestoppt. |
| Diese Show braucht das Plugin, das hier nicht verfügbar ist | Das Plugin ist auf diesem Computer nicht installiert | Installier es. Die Show öffnet sich, und der Clip bleibt leer. |

Plugin-Videoeffekte liefen nie auf einer Grafikkarte. Siehe [Plugins](#plugins).

## 3D-Modelle {#trouble-models}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Ein Modell lädt nicht | Die Datei ist beschädigt, zu groß oder nutzt eine nicht unterstützte Funktion | Der Tooltip des Clips und das Protokoll nennen den Grund. Siehe [Grenzen, die die Show schützen](#models/model-limits). |
| Das Video unter einer transparenten 3D-Ebene verschwindet, wenn du einen Effekt hinzufügst | Ein Licht-Effekt (Glow, Light Rays und andere) wirft Licht in die leere Fläche, oder ein Schmier- oder Echo-Effekt wiederholt das Objekt dort | Leg den Effekt auf eine Ebene darunter oder in die Master-Kette, oder nimm einen Effekt, der den transparenten Bereich behält. |

## Sync und Zeitleiste {#trouble-sync}

| Was du siehst | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Ein Follower kann die Show nicht ändern | Follower senden nur Begrüßungen, Zeit-Pings und Bitten um erneutes Senden. Der Master sendet Beat, Tempo, Timecode und den Show-Zustand | Ändere die Show auf dem Master. Mediendateien werden nie gesendet, jeder Computer braucht also seine eigene Kopie. |
| Die Zeitleiste oder die Cue-Liste fehlt, nachdem du zu einer älteren Version zurückgegangen bist | Eine Datei mit neuerem Format wird wie eine beschädigte abgelehnt und als `timeline.json.damaged` oder `cues.json.damaged` behalten | Schau im Datenordner nach, siehe [Kopien, die das Programm anlegt](#files/data-copies). |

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

## Einen Bericht sammeln {#trouble-report}

Das Fehlerbericht-Formular auf GitHub fragt nach der Version von NyrexVJ, was passiert ist, deinem System und deiner Grafikkarte und nach der Berichtsdatei oder dem Ende des Protokolls. Einstellungen, Fehlerbericht stellt das für dich zusammen.

- **Dieser Rechner** zeigt die Version, das System, den Prozessor, den Speicher, die Grafikkarte mit ihrer OpenGL-Version, ob FFmpeg geladen ist, die Audioquelle und den Datenordner.
- **Probleme** zählt die Fehler und Warnungen im Protokoll dieser Sitzung und zeigt die letzten davon in Rot und Gelb. Es sagt auch, wenn die letzte Sitzung mit einem Absturz endete. Logdatei öffnen zeigt das Protokoll im Dateimanager.
- **Bericht für GitHub** hat ein Feld für das, was passiert ist. Berichtsdatei erstellen schreibt eine Textdatei in den Ordner `reports` im Datenordner, mit allem oben, dem Absturzbericht der letzten Sitzung, dem Ende des vorigen Protokolls und dem Ende dieses Protokolls. Dein Benutzerordner wird zu `~`, dein Benutzername zu `[user]`, und Geheimnisse werden zu `[hidden]`. Datei zeigen zeigt sie, Text kopieren kopiert sie, und Auf GitHub melden öffnet einen neuen Fehlerbericht mit eingetragener Version und System und zeigt die Datei, damit du sie in das Issue ziehen kannst.

Lies die Datei, bevor du sie hochlädst. Namen deiner Dateien, Clips und Ordner außerhalb des Benutzerordners bleiben drin.

Ohne das Programm, oder wenn es nicht startet, sammelst du dasselbe von Hand:

1. Öffne den Datenordner mit Datei, Datenordner öffnen.
2. Nimm das Ende von `nyrexvj.log`. Nimm nach einem Absturz auch `nyrexvj.previous.log`, denn der nächste Start benennt das alte Protokoll dorthin um und ersetzt ein älteres.
3. Nach einem Absturz zeigt das Fenster Arbeit wiederherstellen den Absturzbericht und das Ende des vorigen Protokolls unter Details für Fehlerberichte. Details kopieren kopiert sie.
4. Drück bei einem Videoproblem Bericht über den Videoweg kopieren (Einstellungen, Leistung, Videos). Drück bei einem Mixxx-Problem Diagnose kopieren (Einstellungen, Sync, Mixxx).
5. Schau den Text durch, bevor du ihn postest. Geheimnisse werden durch `[hidden]` ersetzt, die Namen deiner Dateien und Ordner aber nicht, siehe [Protokoll, Absturzbericht und was du schickst](#files/data-logs).

NyrexVJ schickt von sich aus nichts. Poste den Text oder die Datei auf [GitHub](https://github.com/MarlonXDev/NyrexVJ/issues).

## Fragen, die oft kommen {#faq}

| Frage | Antwort |
| --- | --- |
| Ist es kostenlos? | Ja. NyrexVJ ist Open Source unter der MIT-Lizenz, auch für bezahlte Events |
| Braucht es das Internet? | Nur für Updates und für Downloads, die du selbst startest, zum Beispiel FFmpeg. Alles andere geht offline, und nichts von deinem Rechner wird gesendet |
| Kann ich es mit VRChat benutzen? | Ja, dafür ist es gemacht. Siehe [In eine VRChat-Welt streamen](#stream-to-vrchat) |
| Welchen Rechner brauche ich? | Zum Starten reicht eine Grafikkarte mit OpenGL 3.3. Laufen VRChat und die Show auf einem PC, nimm eine schnelle Karte und lies [Wenn es ruckelt](#stutter) |
| Läuft es auf einem Mac? | Ja, ab macOS 11, mit Apple Silicon und Intel. Auf einem echten Mac lief es noch nicht, siehe [macOS](#install/macos) |
| Läuft es unter Linux? | Ja, siehe [Linux](#install/linux). Spout fehlt dort |
| Kann ich meine Resolume-Show öffnen? | Einen großen Teil davon, mit ResoPort. Siehe [Show aus Resolume übernehmen](#resolume-import) |
| Laufen FFGL-Plugins? | Ja, siehe [FFGL-Plugins](#shaders/ffgl-plugins) |
| Wie viele Bildschirme gehen? | Bis zu vier Ausgaben, jede mit bis zu 16 Slices. Siehe [Ausgaben, Mapping und OBS](#outputs) |
| Sieht das Publikum meine Oberfläche? | Nein, nur das Ausgabefenster, Spout, NDI oder der Stream verlassen das Programm |
| Können zwei Leute an einer Show arbeiten? | Ja, siehe [Zusammenarbeit: gemeinsam an einem Projekt arbeiten](#sync/sync-collab) |
| Warum bleiben die Clip-Namen englisch? | So heißen sie auch in anderen VJ-Programmen, und du findest sie in Anleitungen wieder |
| Wo melde ich einen Fehler oder einen Wunsch? | Auf [GitHub](https://github.com/MarlonXDev/NyrexVJ/issues), siehe [Einen Bericht sammeln](#troubleshooting/trouble-report) |

# Wenn es ruckelt {#stutter}

Ein flüssiges Bild braucht jedes Einzelbild pünktlich: Bei 60 Bildern pro Sekunde sind das 16,7 Millisekunden für alles zusammen. Dauert etwas länger, siehst du es. Diese Seite hilft dir zuerst mitten in der Show, dann beim Suchen in Ruhe, und nennt Einstellungen für einen PC, auf dem auch VRChat läuft. Der Hintergrund steht unter [Leistung](#performance). Dazu passen: [In eine VRChat-Welt streamen](#stream-to-vrchat), [Fehlersuche und häufige Fragen](#troubleshooting).

## Jetzt sofort, während der Show {#stutter-now}

Mach das in dieser Reihenfolge und schau nach jedem Schritt auf die Bildrate in der Statusleiste.

1. Stopp die oberste Ebene mit X in der Ebenenleiste oder geh auf eine ruhige Spalte.
2. Nimm den Effekt, den du zuletzt dazugetan hast, wieder weg. Sein Knopf B reicht.
3. Öffne Einstellungen, Leistung und stell Ebenen-Auflösung auf Ausgewogen. Den Unterschied sieht kaum jemand, aber die Grafikkarte hat bei Clips und Effekten 44 Prozent weniger zu tun.
4. Immer noch zu langsam: Ebenen-Auflösung auf Leistung.
5. Schließ Fenster mit zusätzlichen Bildern: Multiview, Monitore, Scopes, den Bühnen-Simulator, den Clip Creator.
6. Beende die Aufnahme, falls eine läuft.
7. Schalt in VRChat Spiegel aus, blende Avatare aus und schau auf den Boden.

## Liegt es wirklich an NyrexVJ? {#stutter-where}

| Wo es ruckelt | Wer schuld ist |
| --- | --- |
| Im Fenster Ausgabe, und in der Statusleiste ist die Zahl orange | NyrexVJ oder die Grafikkarte, lies hier weiter |
| NyrexVJ zeigt grüne 60, OBS ruckelt | OBS. Öffne seine Statistik: Verlorene Bilder beim Rendern heißt Grafikkarte voll, beim Encodieren heißt Encoder, beim Netzwerk heißt Upload |
| Auch OBS läuft sauber, nur die Welt ruckelt | Der Server, die Leitung des Gastes oder VRChat selbst |
| Nur ein Bildschirm oder Projektor ruckelt | Seine Bildwiederholrate ist anders als die des Hauptbildschirms |
| Nur ein Clip ruckelt | Der Clip: ein großes Video, ein schwerer Shader oder eine 3D-Szene |

## Die Ursache finden {#stutter-find}

1. Öffne Einstellungen, Leistung und schau auf die Tabelle Gemessen. Ist die Zeile GPU hoch, ist die Grafikkarte die Grenze. Ist die Zeile CPU-Arbeit hoch, ist es der Prozessor.
2. Drück Messung neu starten, spiel den Moment, der ruckelt, und schau noch einmal hin.
3. Bei der Grafikkarte hak Jeden Render-Durchlauf messen an. Die Tabelle darunter nennt den Clip oder Effekt, der am meisten braucht. Nimm den Haken danach wieder weg.
4. Beim Prozessor schau dir die Videos an. Die Liste Videos auf derselben Seite zeigt Größe, Codec und wie jedes dekodiert wird.

**Die üblichen Ursachen, die häufigste zuerst**

| Ursache | Woran du sie erkennst | Was du tust |
| --- | --- | --- |
| VRChat nimmt sich die Grafikkarte | Es läuft sauber, sobald VRChat zu ist | Die Einstellungen im nächsten Abschnitt, weniger in VRChat |
| Ein schwerer Effekt | Star Burst, Image Terrain, Pixel Smear, Shatter, Light Rays oder Glow auf mehreren Ebenen | Nimm ihn einmal auf dem Master oder einen leichteren |
| Ein schwerer 3D-Clip | Clips mit 3D im Namen, dazu Mandelbox Fly oder Tesseract | Nur einen davon gleichzeitig, Ebenen-Auflösung auf Ausgewogen |
| Große Videos | 4K, oder viele Videos auf einmal | HAP und 1920 x 1080, siehe [Stapelkonverter](#video/batch-converter) |
| Der Grafikspeicher ist voll | Es wird mit der Zeit schlimmer, Clips kommen spät | Speicherbudget, siehe unten. Schließ den Browser |
| Aufnahme oder Stream | Es fing zusammen damit an | Den Encoder der Grafikkarte, 30 Bilder pro Sekunde |
| Programme im Hintergrund | Kurze Hänger alle paar Sekunden | Launcher, Updates, Cloud-Abgleich und Overlays schließen |
| Der Laptop läuft auf Akku | Alles ist langsam | Netzteil, beste Leistung |
| Experimentelle Schalter | Personenerkennung, Tiefe, optischer Fluss oder GPU-Partikel sind an | Schalt sie für die Show aus |

## Einstellungen für eine RTX-Karte neben VRChat {#stutter-vrchat}

Das sind gute Startwerte für eine Karte der Mittelklasse mit 8 GB, zum Beispiel eine RTX 5060 oder 4060, wenn NyrexVJ, OBS und VRChat auf einem PC laufen. Ändere immer nur eine Sache und beobachte die Bildrate ein paar Minuten.

| Wo | Einstellung | Wert |
| --- | --- | --- |
| Einstellungen, Ausgabe | Auflösung | 1920 x 1080 |
| Einstellungen, Ausgabe | Bildratenbegrenzung | 60, oder 30, wenn der Stream ohnehin 30 Bilder hat und VRChat die Karte braucht |
| Einstellungen, Leistung | Ziel-Bildrate | Dieselbe Zahl wie die Begrenzung |
| Einstellungen, Leistung | Ebenen-Auflösung | Automatisch, oder Ausgewogen, wenn sie ständig wechselt |
| Einstellungen, Leistung | Video-Decoder | Automatisch |
| Einstellungen, Leistung | Nächsten Clip jeder Ebene vorbereiten | An. Aus, wenn der Grafikspeicher knapp ist |
| Einstellungen, Leistung | Speicherbudget (0 = aus) | 2500 MB |
| Einstellungen, Leistung | Nicht benutzte Clips freigeben, wenn das Budget überschritten ist | An |
| Einstellungen, Leistung | Rückkopplungs-Budget (0 = aus) | 256 MB |
| Einstellungen, Leistung | Partikel-Obergrenze pro Ebene | 2048, GPU-Partikel aus |
| Einstellungen, Leistung | Optischer Fluss, Personenerkennung, Tiefe | Aus |
| OBS | Encoder | NVENC, 30 Bilder pro Sekunde, Vorschau während der Show aus |
| OBS | Start | Als Administrator. Windows gibt ihm dann seinen Anteil an der Grafikkarte |
| VRChat | Grafik | Niedrig oder mittel, Spiegel aus, weniger angezeigte Avatare |
| VRChat | Bildrate auf dem Desktop | Auf 60 oder weniger begrenzt |
| Windows | Grafikeinstellungen | NyrexVJ, OBS und VRChat alle auf Höchstleistung |

> Hinweis: Diese Werte sind ein Vorschlag und keine Messung auf deiner Karte. Eine halbe Stunde Probe mit Stream, Licht und VRChat sagt mehr als jede Tabelle.

> Tipp: Wenn du die Wahl hast, lass VRChat auf einem zweiten PC laufen. Das hilft mehr als alle Einstellungen zusammen.

## Was auf Dauer hilft {#stutter-later}

- Wandle Videos, die du oft benutzt, in HAP um.
- Bau Looks aus drei oder vier Ebenen. Die siebte sieht kein Gast.
- Teste bei der Probe jede Spalte mit allem, was am Abend auch läuft.
- Schalt unter Einstellungen, Leistung Bei knappem Speicher warnen und Ausgabebild überwachen ein.

# Leistung {#performance}

Eine Live-Show braucht eine gleichmäßige Bildrate. Dieses Kapitel erklärt die Seite Einstellungen, Leistung: wie du siehst, was die Zeit kostet, welche Einstellungen wirklich etwas bringen und wie du dir den Rechner mit VRChat oder OBS teilst. Ruckelt dein Bild gerade jetzt, geh zuerst zu [Wenn es ruckelt](#stutter), diese Seite ist für genau den Moment gemacht.

Dazu passen: [Wenn es ruckelt](#stutter), [Video- und Bild-Clips](#video), [Checklisten: vor und während des Events](#event-checklists), [Fehlersuche und häufige Fragen](#troubleshooting)

## Warum sie wichtig ist {#perf-why}

Bei 60 Bildern pro Sekunde darf ein Bild 16,7 Millisekunden dauern. Jede Ebene, jeder Effekt und jedes große Video nimmt sich einen Teil davon. Dauert ein Bild länger, ruckelt es.

| Das hilft am meisten | Wo |
| --- | --- |
| Große Videos in HAP umwandeln | [Video- und Bild-Clips](#video) |
| Die Ebenen kleiner zeichnen | Einstellungen, Leistung, Renderqualität, Ebenen-Auflösung: Ausgewogen |
| Den teuersten Effekt ausschalten | [Finden, was die Zeit kostet](#performance/perf-read) |
| Platz für VRChat lassen | Einstellungen, Leistung, Bildrate, Bildratenbegrenzung: 60 oder 30 |
| Ebenen ausblenden, die du nicht brauchst | Eine Ebene mit Deckkraft 0 wird nicht gezeichnet und kostet fast nichts |

![Die Seite Leistung in den Einstellungen](settings-performance.webp)

## Die Leistungsseite lesen {#perf-read}

### Die Statusleiste {#perf-status}

Die Bildrate unten im Fenster ist grün, solange sie mindestens 92 Prozent deines Ziels erreicht. Zeiten in der Statusleiste zeigen ergänzt die Prozessorzeit und die Grafikzeit eines Bildes. CPU und Speicher in der Statusleiste zeigen ergänzt, wie viel NyrexVJ vom Rechner braucht. Eine farbige Zahl daneben zählt Warnungen.

### Gemessen {#perf-measured}

| Zeile | Was es ist | Wenn sie zu hoch ist |
| --- | --- | --- |
| Bildabstand | Zeit von einem Bild zum nächsten | Du siehst Ruckler |
| CPU-Arbeit | Zeit, die der Prozessor pro Bild braucht | Große Videos, viel vorzubereiten |
| GPU | Zeit, die die Grafikkarte pro Bild braucht | Schwere Clips, Effekte oder ein großes Bild |

Die Spalten sind das Mittel, die langsamsten 5 Prozent, das langsamste 1 Prozent und das schlechteste Bild. Schau auf das langsamste 1 Prozent: Das ist, was das Publikum merkt. Messung neu starten beginnt von vorn, nutz das nach jeder Änderung.

### Finden, was die Zeit kostet {#perf-find}

1. Spiel den Moment ab, der langsam ist.
2. Hak unter Wohin die GPU-Zeit geht Jeden Render-Durchlauf messen an.
3. Schau oben auf die Liste. Ein Durchlauf, der ein Viertel oder mehr braucht, ist markiert.
4. Schalt diesen Clip oder Effekt aus oder nimm einen anderen.
5. Nimm das Häkchen wieder weg. Das Messen kostet selbst etwas Zeit und ist bei jedem Start aus.

## Bildrate und Budget {#perf-frame}

| Einstellung | Was sie macht |
| --- | --- |
| Bildratenbegrenzung | 30, 60, 90, 120, 144 oder Unbegrenzt. Eine Grenze lässt Zeit für andere Programme |
| Mit Bildschirmfrequenz synchronisieren (VSync) | Wartet auf den Bildschirm, damit das Bild nicht zerreißt. Am Anfang an |
| Ziel-Bildrate | Daran misst NyrexVJ. Stell sie auf denselben Wert wie deine Begrenzung |
| Starke Grafikkarte auf Laptops nutzen | Windows-Laptops haben oft zwei Grafikkarten. Damit fordert NyrexVJ nach dem nächsten Start die starke an |
| Grafiktreiber-Resets erkennen | Nach einem Reset des Treibers speichert NyrexVJ die Show und startet sich neu. Gilt ab dem nächsten Start, siehe [Wenn sich der Grafiktreiber zurücksetzt](#outputs/driver-reset) |

> Tipp: Teste den Treiber-Reset zu Hause und nicht beim Event: Drück mit eingeschalteter Option `Win+Strg+Umschalt+B`.

## Bildtakt {#perf-pacing}

Mit einer Begrenzung schläft NyrexVJ für den Rest jedes Bildes, der Prozessor kann also ausruhen. Ist das Hauptfenster minimiert, läuft die Show weiter, nur die Oberfläche wird nicht gezeichnet.

Zwei Effekte hängen von der Bildrate ab: Die Spuren von Trails und Hue Feedback sind bei 144 Bildern kürzer als bei 60. Trails und Hue Feedback verblassen nach Zeit im Bereich Rückkopplung beseitigt diesen Unterschied. Am Anfang ist es aus, damit ältere Shows gleich aussehen. Schalt es für eine neue Show ein, oder wenn du auf Rechnern mit verschiedener Bildrate spielst.

## Renderqualität {#perf-quality}

Die Ebenen-Auflösung zeichnet die Ebenen und ihre Effekte kleiner und skaliert sie beim Mischen hoch. Master-Effekte und Ausgaben behalten die volle Größe.

| Auswahl | Größe | Gut für |
| --- | --- | --- |
| Volle Qualität | 100 Prozent | Eine starke Grafikkarte |
| Ausgewogen | 75 Prozent, etwa 44 Prozent weniger Pixel | Der beste Kompromiss für die meisten Shows |
| Leistung | 50 Prozent, 75 Prozent weniger Pixel | Ein älterer Rechner, oder VRChat auf derselben Karte |
| Automatisch | 100 bis 50 Prozent, je nach Bedarf | Eine Show mit wechselnder Last |

Scharfe Kanten werden etwas weicher. Effekte, die mit Pixeln arbeiten, etwa Pixelate, Halftone, Scanlines oder Film Grain, werden gröber. Spuren fangen einmal neu an, wenn sich die Größe ändert.

Automatisch geht einen Schritt herunter, wenn die Grafikzeit 20 Bilder lang über 92 Prozent des Budgets liegt, und wieder hinauf, wenn sie 180 Bilder lang unter 60 Prozent liegt.

## Grafikspeicher und Warnungen {#perf-memory}

Ist der Grafikspeicher voll, schiebt der Treiber Bilder in den langsamen Speicher des Rechners, und alles ruckelt. Auch VRChat braucht viel davon.

Die Seite zeigt zwei Zahlen: was der Treiber für die ganze Karte meldet, wenn er etwas meldet, und was NyrexVJ selbst belegt, als Schätzung.

| Einstellung | Was sie macht |
| --- | --- |
| Speicherbudget (0 = aus) | So viel soll NyrexVJ höchstens belegen. Liegt es darüber, werden Clips entladen, die nicht laufen: zuerst vorbereitete Videos, dann Bilder, dann 3D-Szenen. Ein laufender Clip wird nie entladen |
| Zusätzlich die Ebenenauflösung senken | Reicht das nicht, werden die Ebenen mit 75 und dann 50 Prozent gezeichnet |
| Warngrenzen | Ab wann die Warnungen kommen |

Warnungen stehen als farbige Zahl in der Statusleiste: langsame Bilder, ausgefallene Bilder, Speicher nahe am Budget, wenig freier Speicher auf der Karte und ein sehr hoher Upload.

> Warnung: NyrexVJ kann nicht sehen, wie viel VRChat braucht. Laufen beide auf einer Karte, stell ein Budget ein, das VRChat mehrere GB lässt, und probier es mit einer vollen Welt aus.

## Videospeicher {#perf-vram}

| Was | Speicher bei 1920 x 1080 |
| --- | --- |
| Die Bilder, die NyrexVJ immer braucht | Etwa 40 MiB, in 4K viermal so viel |
| Ein Deck-Übergang | Etwa 16 MiB, fünf Sekunden danach wieder frei |
| Ein vorbereiteter Video-Clip | Etwa 15 MB pro Ebene |
| Ein Video, das rückwärts läuft | Bis zu 96 MiB |
| Ein Rückkopplungs-Effekt | 8,3 MB, in 4K 33,2 MB |
| Ein Shader-Puffer | Etwa 33 MB |

Mit Nächsten Clip jeder Ebene vorbereiten starten Clips ohne Wartezeit. Schalt es nur aus, wenn der Speicher knapp ist.

## Rückkopplungsspeicher {#perf-feedback}

Effekte wie Trails, Time Echo und Accumulate merken sich das letzte Bild. Das Rückkopplungs-Budget (0 = aus) begrenzt ihren Speicher, am Anfang auf 256 MB. Ist es voll, werden neue Puffer kleiner angelegt, und die Spuren sehen weicher aus. Die Seite sagt, wie viele kleiner laufen.

Rückkopplung einfrieren hält die Spuren an, Rückkopplung zurücksetzen löscht sie. Beides kannst du auf eine MIDI-Taste legen. Siehe [Rückkopplungs-Effekte](#effects/feedback-effects).

## Text und Partikel {#perf-generators}

| Einstellung | Was sie macht |
| --- | --- |
| Partikel-Obergrenze pro Ebene | 64 bis 16.384, am Anfang 2048. Mehr Partikel fallen weg |
| Experimentelle GPU-Partikel | Lässt Clips, die es verlangen, auf der Grafikkarte laufen |
| Grafikspeicher für GPU-Partikel | 8 bis 512 MB für alle zusammen |
| Text- und Partikel-Clips in der Bibliothek zeigen | Blendet sie aus, wenn es aus ist |

Siehe [Text, Partikel und Effektketten](#generators).

## Durchläufe, die nur kopieren {#perf-graph}

Einstellungen, Leistung, Render-Graph, Durchläufe überspringen, die nur kopieren lässt Schritte weg, die am Bild nichts ändern würden. Es ist am Anfang an, und das Bild bleibt genau gleich. Schalt es nur aus, wenn du dort einen Fehler vermutest.

## Überwachung von Ausgabe und Speicher {#perf-watch}

Zwei Wächter sagen dir, wenn etwas nicht stimmt. An der Show ändern sie nie etwas. Am Anfang sind beide aus. Schalt sie für ein Event ein.

| Meldung in der Menüleiste | Bedeutung | Was du tust |
| --- | --- | --- |
| AUSGABE SCHWARZ | Das Bild ist seit drei Sekunden schwarz, und weder Blackout, der Master-Fader noch ein leeres Deck erklären das | Starte einen anderen Clip oder eine andere Spalte |
| AUSGABE EINGEFROREN | Das Bild hat sich seit fünf Sekunden nicht geändert, obwohl ein bewegter Clip läuft | Starte einen anderen Clip, dann schau nach der Quelle |
| SPEICHER KNAPP | Weniger als fünf Prozent des Arbeitsspeichers sind frei | Schließ andere Programme |

Du findest sie unter Ausgabe- und Speicherwächter: Ausgabebild überwachen und Bei knappem Speicher warnen. Auch ein schwarzes Video oder ein Shader, der stillsteht, kann den Alarm auslösen.

## Was Zeit kostet {#perf-cost}

| Was | Wie teuer |
| --- | --- |
| Eine versteckte Ebene | Fast nichts. Nur eine Ebene mit Rückkopplungs-Effekt wird weiter gezeichnet |
| Ein normaler Effekt | Ein Durchgang mehr über das Bild |
| Star Burst, Image Terrain, Light Rays, Glow, Shatter, Pixel Smear | Hoch, sie lesen das Bild viele Male |
| Mandelbox Fly, Tesseract, Cube Field 3D und andere Clips mit Raymarching | Hoch |
| Ein 4K-Video in H.264 | Hoch für den Prozessor. Als HAP kostet es dort fast nichts |
| 3D-Modelle | Nach der Zahl der Dreiecke, auf jeder Ebene, die sie zeigt |
| Live-Quellen | Schließen drei Sekunden nach der letzten Nutzung |

Mehrere einfache Effekte hintereinander lassen sich als ein [Der Knoten-Effekt-Editor](#nodes) bauen, das ist ein einziger Durchgang.

## Gemessene Zahlen {#perf-numbers}

Diese Zahlen stammen von einem Rechner ohne Grafikkarte, die Millisekunden sind dort viel höher als bei dir. Übertragbar ist, wie viel Arbeit eine Einstellung spart.

| Einstellung | Ergebnis |
| --- | --- |
| Drei von vier Ebenen versteckt | 68 Prozent weniger Zeit pro Bild |
| Ausgewogen | 38 bis 40 Prozent weniger |
| Leistung | 66 bis 67 Prozent weniger |
| Durchläufe überspringen, die nur kopieren, eine Ebene | 37,5 Prozent weniger |
| Durchläufe überspringen, die nur kopieren, vier Ebenen | 12 Prozent weniger |

Deinen eigenen Rechner misst du mit dem Shader-Benchmark unter [Benchmarks](#cli/cli-bench). Alle Messungen stehen in docs/PERFORMANCE.md des Projekts.

## Tipps nach Symptom {#perf-symptoms}

| Symptom | Wahrscheinliche Ursache | Was du tun kannst |
| --- | --- | --- |
| Niedrige Bildrate, GPU hoch | Ein schwerer Clip oder Effekt | [Finde ihn](#performance/perf-find), dann senk die Ebenen-Auflösung |
| Niedrige Bildrate, CPU-Arbeit hoch | Große Videos | Wandle sie in HAP um oder mach sie kleiner |
| 60 Bilder auf einem schnelleren Bildschirm | Die Begrenzung steht auf 60 | Stell Bildratenbegrenzung und Ziel-Bildrate auf die Frequenz des Bildschirms |
| Es ruckelt, wenn ein Clip startet | Der Clip muss erst laden | Hak Nächsten Clip jeder Ebene vorbereiten an, erhöh das Speicherbudget |
| Es wird im Lauf des Abends schlimmer | Der Speicher geht aus | Schau auf die Speicherzahlen, schließ andere Programme, schalt den Speicherwächter ein |
| Nur VRChat ruckelt | Beide Programme wollen die ganze Karte | Begrenz NyrexVJ auf 60 oder 30 Bilder, nimm Ausgewogen, stell ein Speicherbudget ein |
| Videospeicher voll | Große Videos und Bilder, viele Spuren | Senk die Ebenen-Auflösung und das Rückkopplungs-Budget, schließ andere Programme |

# Einstellungen im Überblick {#settings}

## Einstellungen öffnen {#settings-open}

Dieses Kapitel ist zum Nachschlagen: jede Seite der Einstellungen mit dem Namen jeder Option, was sie macht, ihrem Startwert und ihrem Bereich. Du musst es nicht von vorn bis hinten lesen. Schlag die Option nach, die du auf dem Bildschirm siehst.

Öffne die Einstellungen über das Menü Einstellungen oder mit `Strg+,`. Links steht die Liste der Seiten. `Esc` schließt das Fenster.

Einen Knopf zum Übernehmen oder Speichern gibt es nicht. Eine Änderung wirkt sofort und ist gleich gespeichert. Bei den wenigen Optionen, die auf den nächsten Start warten, steht es in den Tabellen.

Dazu passen: [Oberfläche, Arbeitsbereiche und Barrierefreiheit](#interface), [Leistung](#performance), [Dateien und der Datenordner](#files)

| Seite | Was du dort findest |
| --- | --- |
| Allgemein | Sprache, letzte Sitzung wiederherstellen, Ausgabefenster beim Start öffnen, Standardwerte für neue Clips und Ebenen |
| Aussehen | Farbthema, Oberflächengröße, Kontrast, Tastaturbedienung, Statusleiste, Arbeitsbereiche |
| Audio | Audioquelle, Verstärkung, Beat-Erkennung, weitere Eingänge |
| Ausgabe | Auflösung, Spout, NDI, Ausgabefenster mit Slices und Mapping, Netzwerk-Ausgabe |
| Aufnahme | Format, Größe, Ton, Ordner und die Knöpfe zum Aufnehmen |
| Steuerung | MIDI, OSC, die Web-Oberfläche, Tasten auf Reglern, DMX-Eingang |
| Bühne | Art-Net, der DMX-Streifen, VRChat-Parameter, Kanäle und Testmuster |
| Sync | Woher der Beat kommt, Timecode, DJ-Player, die Cue-Liste |
| Updates | Update-Kanal, automatische Prüfung, ältere Versionen |
| Tastenkürzel | Alle Tasten: ändern, leeren oder zurücksetzen |
| Leistung | Bildrate, Video, FFmpeg, Farbe, Personenerkennung, Speicher |
| Plugins | Offizielle Plugins, installierte Plugins, FFGL, CLAP und VST3 |
| Fehlerbericht | Systemangaben, Fehler aus dem Protokoll, eine Berichtsdatei |
| Info | Version, Links, der Datenordner |

![Die Seite Allgemein in den Einstellungen](settings-general.webp)

## Allgemein {#settings-general}

Sprache, Startverhalten und Decks.

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| Sprache | Die Sprache der Oberfläche und jede Datei im Sprachordner, siehe [Sprachen](#languages) | Englisch. Wirkt sofort |
| Sprachordner öffnen | Öffnet den Ordner für deine eigenen `.json`-Sprachdateien | Schaltfläche |
| Übersetzungsvorlage exportieren | Schreibt `template.json` in den Sprachordner, zum Kopieren, mit einem Code und einem Namen versehen und übersetzen | Schaltfläche |
| Sprachen neu laden | Liest die Sprachdateien neu ein, nachdem du eine hinzugefügt oder geändert hast | Schaltfläche |
| Letzte Sitzung beim Start wiederherstellen | Öffnet die Decks und Ebenen genau so, wie du sie verlassen hast | An |
| Ausgabefenster beim Start öffnen | Öffnet das Ausgabefenster, wenn NyrexVJ startet. Es gilt nicht, wenn du mit `--no-update-check` oder `--frames` startest | Aus |

Der Abschnitt Standardwerte auf derselben Seite steht unter [Standardwerte und kleine Helfer](#show-tools/defaults).

## Aussehen {#settings-appearance}

Wie die Oberfläche aussieht. Arbeitsbereiche und Barrierefreiheit stehen unter [Oberfläche, Arbeitsbereiche und Barrierefreiheit](#interface).

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| Farbthema | Die Akzentfarbe der Oberfläche: Arena, Studio, Orange, Blau, Rot, Grün, Lila, Pink, Cyan, Gold oder Mono | Arena |
| Oberflächengröße | Macht Texte und Bedienelemente größer oder kleiner, siehe [Oberflächengröße und Bildschirmskalierung](#interface/interface-size) | So groß, wie die Bildschirmskalierung verlangt |
| Fensterposition merken | Öffnet das Hauptfenster dort, wo du es verlassen hast | Aus |
| Hoher Kontrast | Helle Umrandungen und stärkere Farben für bessere Lesbarkeit | Standard |
| Tastaturbedienung | Mit der Tastatur durch die Oberfläche gehen, siehe [Tastaturbedienung](#interface/keyboard-nav) | Aus |
| Statusleiste anzeigen | Zeigt die Leiste unten oder blendet sie aus | An |
| Fensteranordnung zurücksetzen | Setzt alle Panels wieder an ihre Standardplätze | Schaltfläche |
| Arbeitsbereiche | Die Anordnung unter einem Namen speichern, laden, als `.nyxlayout`-Datei exportieren, eine über ihren Pfad importieren, eine löschen (es fragt Wirklich löschen?) und den Exportordner öffnen | |

## Audio {#settings-audio}

Audioquelle, Pegel und Beat-Erkennung. Dieselben Regler sind im Audio-Fenster, und [Audio und Musik](#audio) erklärt, was sie tun. Die Seite beginnt mit der Quelle und ihrer Pegelanzeige.

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| Audioquelle | Woher der Ton kommt: Aus, Demo-Signal, Systemaudio (was dein PC abspielt) oder ein Eingang wie ein Mikrofon oder ein Line-In. Geräte aktualisieren sucht erneut nach Geräten | Wähl eine |
| Verstärkung | Hebt oder senkt den Pegel, den die Analyse sieht | 1,0. 0,1 bis 8,0 |
| Glättung | Macht die Bänder ruhiger | 0,5. 0 bis 1 |
| Beat-Schwelle | Bestimmt, wie leicht ein Beat gefunden wird | 0,5. 0 bis 1 |
| BPM mit Audio synchronisieren | Setzt die BPM der Show auf das erkannte Tempo | Aus |
| Beat-Verfolgung | Klassisch oder Verbessert | Klassisch |
| Audio-Latenz | Verschiebt den Beat gegen den Ton. Nur mit Verbessert | 0 ms. -250 bis 250 ms |
| Kanal | Mischung, Links oder Rechts analysieren | Mischung |
| Trennung Bass und Mitten | Die Frequenz, an der Bass endet und Mid beginnt | 150 Hz. 60 bis 400 Hz |
| Trennung Mitten und Höhen | Die Frequenz, an der Mid endet und High beginnt | 2000 Hz. 800 bis 6000 Hz |
| Weitere Eingänge und Mix | Bis zu acht Eingänge und ein Mix aus allen. Jeder weitere Eingang hat eine Verstärkung (0,1 bis 8), Im Mix und Steuert die Show. Quelle der Aufnahme wählt den Eingang, der in Aufnahmen geht, und ist gesperrt, solange eine Aufnahme läuft | |
| Verlorene Geräte wieder verbinden | Verbindet einen Eingang wieder, wenn er zurückkommt | An |

## Ausgabe {#settings-output}

Ausgabefenster, Auflösung und Spout. Der erste Teil ist die Ausgabesteuerung, die auch im Ausgabe-Panel sitzt. Sie ist unter [Ausgaben, Mapping und OBS](#outputs) erklärt. Der zweite Teil ist die Bildqualität und die Wege, das Bild an andere Programme zu schicken.

| Option | Was sie tut | Standard und Bereich |
| --- | --- | --- |
| Ausgabefenster | Alle öffnen und Alle schließen, Vollbild oder Fenster. In einem Ausgabefenster schaltet `F11` den Vollbildmodus auf dem Bildschirm um, auf dem das Fenster liegt, und `Esc` verlässt ihn | |
| Ein Reiter pro Ausgabe | Bis zu vier Ausgaben. Jede hat Diesen Ausgang verwenden, Öffnen oder Schließen, Testbild, den Bildschirm, auf dem er sich öffnet, Verzögerung in Bildern, einen NDI-Namen und die Slices, das Mapping und die Überblendung der Ausgabe | |
| Frame-Lock | Auf allen Ausgängen dasselbe Bild zeigen, Sync-Balken, um die Tausch-Zeiten zu filmen, und eine Genlock-Zeile. Die Genlock-Zeile sagt immer Nicht aktiv und warum, weil NyrexVJ kein Genlock hat | An |
| Mehrere Projektoren | Spalten, Zeilen und Überlappung (0 bis 40 Prozent), und Ausgänge anordnen legt die Ausgaben in ein Raster | |
| Venues | Das ganze Ausgabe-Setup unter einem Namen speichern und laden | |
| Auflösung | Die Bildgröße der Show: 960 x 540, 1280 x 720, 1920 x 1080, 2560 x 1440 oder 3840 x 2160. Sie wird mit der Show gespeichert, ein Preset kann sie also setzen | 1920 x 1080 |
| Mit Bildschirmfrequenz synchronisieren (VSync) | Wartet auf den Bildschirm. Schalt es aus, um so schnell wie möglich zu rendern | An |
| Bildratenbegrenzung | 30, 60, 90, 120, 144 oder Unbegrenzt | 60 |
| Spout (OBS) | Nur Windows. Per Spout an OBS senden, Sendername und die Schaltfläche OBS-Spout-Plugin | Aus, Name NyrexVJ |
| NDI | Über NDI senden, NDI-Name. Fehlt die NDI-Laufzeit, sagt die Seite das und bietet NDI Tools herunterladen und Erneut suchen an | Aus, Name NyrexVJ |
| Netzwerk-Ausgabe (SRT, RTSP) | Adresse, Profil (Niedrige Latenz, Ausgewogen oder Weich), Codec (h264, h264-gpu oder hevc-gpu, soweit dein Computer sie hat), Größe (640 x 360, 854 x 480, 1280 x 720 oder 1920 x 1080), Bildrate (24, 25, 30, 50 oder 60), Qualität (0 bis 100) und Netzwerk-Ausgabe starten und Netzwerk-Ausgabe beenden | Ausgewogen, h264, 1280 x 720, 30, Qualität 60 |
| Video-Verbindungen | Je eine Zeile für Netzwerk, NDI und SDI (Blackmagic DeckLink) mit ihrem Zustand; mit einem FFmpeg mit DeckLink-Unterstützung das SDI-Gerät, der Modus, Start und die Zähler | |

Die Netzwerk-Ausgabe sendet nur das Bild, ohne Ton. NyrexVJ betreibt keinen eigenen RTSP-Server, die Adresse ist also eine, die ein Empfänger anbietet, und die Seite warnt, wenn deine Wahl auf diesem Computer einen Port öffnet. Siehe [Netzwerk-Ausgabe: SRT und RTSP](#live-sources/network-output), [Ausgaben, Mapping und OBS](#outputs) und docs/KNOWN_ISSUES.md für das, was offen ist.

## Aufnahme {#settings-recording}

Das fertige Bild in eine Videodatei aufnehmen. [Aufnahme](#recording) hat die Einzelheiten.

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

NyrexVJ mit OSC und MIDI spielen und für andere Geräte öffnen. Der Kopf der Seite, Netzwerkzugriff, listet jeden Teil auf, der Verbindungen von anderen Computern annimmt. Außer der Zusammenarbeit ist keine dieser Verbindungen verschlüsselt, nutz sie also in einem Netzwerk, dem du vertraust, siehe [Steuerung: MIDI, OSC und die Webseite](#control).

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
| MIDI | Gerät und Geräte aktualisieren. Rückmeldung an den Controller senden und das Rückmelde-Gerät lassen Tasten am Controller leuchten. Die Rückmeldung funktioniert unter Windows und macOS | Rückmeldung aus |
| Controller-Profile | Einen Satz Zuordnungen als Profil speichern und laden | |
| Zuordnungen | Die Liste der MIDI- und OSC-Zuordnungen mit Lernen, Invertieren und Entfernen, und Zuordnung hinzufügen | |
| DMX-Eingang | DMX über Art-Net empfangen, Port, Pakete von anderen Computern annehmen, DMX-Zuordnung hinzufügen, Per Nummer hinzufügen und 16 Bit. Bis zu 16 Universen lassen sich lernen, mit Nummern von 0 bis 32767 | Aus, Port 6454 |

## Bühne {#settings-stage}

DMX für Bühnenlicht, der VRSL-Streifen und VRChat. [Bühne: DMX, VRSL und VRChat](#stage) erklärt, wie du es nutzt. Solange die Schalter aus sind, wird nichts gesendet.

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

Beat-Clock, Timecode, DJ-Player und Cues. [Show-Sync und Timecode](#sync) erklärt jede Quelle.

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

Tastenkürzel für den Live-Einsatz. Die Seite listet jede Aktion nach Bereich. Klick auf ein Feld, drück die neue Taste, und `Esc` bricht ab. Leeren entfernt eine Taste, Standard stellt eine wieder her, Alle Tastenkürzel zurücksetzen stellt alle wieder her, und Presets wechselt zwischen Sätzen von Tastenkürzeln. Eine Liste Feste Tastenkürzel zeigt die Tasten, die sich nicht ändern lassen. Alle Tasten stehen unter [Tastenkürzel und Maus](#shortcuts), und wie du sie änderst, steht unter [Eigene Tastenkürzel](#interface/own-shortcuts).

## Leistung {#settings-performance}

Bildzeit, Budget und Speicher. Diese Seite ist lang, und [Leistung](#performance) erklärt jede Gruppe und was sie kostet. Die Gruppen in der Reihenfolge der Seite:

| Gruppe | Was sie enthält | Standard und Bereich |
| --- | --- | --- |
| Bildrate | Bildratenbegrenzung und VSync, wie auf der Seite Ausgabe | 60, VSync an |
| Videowiedergabe | Video-Decoder (Automatisch, Hardware bevorzugen oder Software erzwingen), Grafikkarte für die Decodierung, Videofarben auf der Grafikkarte umrechnen, Nächsten Clip jeder Ebene vorbereiten, HAP-Videos komprimiert hochladen, Hardware-Decodierung testen und der Videos-Monitor | Automatisch, die anderen vier an |
| Farbe | Farbstufe mit LUT (experimentell), LUT-Stärke, HDR-Videos auf SDR abbilden (Tone Mapping), Referenzweiß (80 bis 400 Nits), Spitzenhelligkeit des Videos (400 bis 4000 Nits), Spitzenhelligkeit und Primärfarben aus der Videodatei übernehmen, Tone Mapping (Weiche Schulter oder Filmic), Komposition in linearem Licht (experimentell), Werte über Weiß (Clip, Weiche Schulter oder Filmic) und Weißpunkt (1,5 bis 16 mal Weiß) | LUT aus, HDR-Tone-Mapping aus bei einer alten Einstellungsdatei und an bei einer neuen Installation, 203 Nits, 1000 Nits, lineares Licht aus, Clip, 4,0 |
| Optischer Fluss | Aus, Bilder dazwischenrechnen, Bewegungsunschärfe oder Bewegungsvektoren anzeigen, Qualität (Schnell, Ausgewogen oder Fein), Grafikspeicher-Grenze (32 bis 2048 MB), Verschluss (0 bis 100 Prozent) und die Regel für Szenenschnitte | Aus, 256 MB, 50 |
| Personenerkennung | Aus, Hintergrund-Differenz (ohne Modell) oder KI-Modell, mit einem einmaligen Download, der deine Zustimmung braucht, und Bildquelle, Qualität, Analyse-Rate (pro Sekunde), Empfindlichkeit, Weichheit und Stabilität (0 bis 100) | Aus, je 50 |
| Tiefe für Effekte | Aus oder an, mit einem einmaligen Download des Tiefenmodells, der deine Zustimmung braucht, und Tiefenbilder pro Sekunde (1 bis 30), siehe [Tiefen-Effekte](#effects/depth-effects) | Aus, 5 |
| DXV-Videos in HAP umwandeln | Importmodus (Aus, Nachfragen oder Automatisch), HAP-Format, Größenlimit des Zwischenspeichers (256 bis 51200 MB), Zwischenspeicher-Ordner öffnen, Zwischenspeicher leeren und Bibliothek jetzt umwandeln | Nachfragen, 4096 MB |
| FFmpeg | Status, FFmpeg herunterladen und einrichten, Von Hand einrichten, FFmpeg-Ordner öffnen und Erneut prüfen | |
| Grafiktreiber | Grafiktreiber-Resets erkennen. Es gilt beim nächsten Start von NyrexVJ | Aus |
| Ausgabe- und Speicherwächter | Ausgabebild überwachen und Bei knappem Speicher warnen | Beide aus |
| Bildzeit-Budget | Ziel-Bildrate (30, 45, 60, 90, 120 oder 144) und Zeiten in der Statusleiste zeigen | 60, an |
| Renderqualität | Ebenen-Auflösung: Volle Qualität, Ausgewogen (75 %), Leistung (50 %) oder Automatisch | Volle Qualität |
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

Die Systemangaben, die Fehler und Warnungen aus dem Protokoll, ein Absturz der letzten Sitzung, und Berichtsdatei erstellen, Datei zeigen, Text kopieren und Auf GitHub melden. [Einen Bericht sammeln](#troubleshooting/trouble-report) erklärt sie.

# Oberfläche, Arbeitsbereiche und Barrierefreiheit {#interface}

In diesem Kapitel geht es um das Programm rund um deine Clips: Fenster verschieben, eine Anordnung speichern, Größe und Aussehen der Oberfläche, eigene Tasten und was du tust, wenn das Programm unerwartet zu war. Sieht auf dem Bildschirm etwas falsch aus, stellt Ansicht, Fensteranordnung zurücksetzen alles wieder hin.

Dazu passen: [Das Fenster im Überblick](#tour), [Einstellungen im Überblick](#settings), [Tastenkürzel und Maus](#shortcuts), [Dateien und der Datenordner](#files)

## Werkzeugfenster {#tool-windows}

Fenster für eine einzelne Aufgabe, etwa die Einstellungen, das Handbuch, der Clip Creator oder die Zeitleiste, haben rechts in der Titelleiste ein X. Auch `Esc` schließt sie, solange du nicht in ein Feld tippst.

In einem Pfadfeld öffnet der Knopf ... das Dateifenster des Systems. Das Bild läuft weiter, solange es offen ist.

## Das Menü Ansicht {#view-menu}

| Eintrag | Was er macht |
| --- | --- |
| Arbeitsbereiche | Speichert die Anordnung der Fenster und holt gespeicherte zurück |
| Fenster | Schaltet jedes Hauptfenster, die Monitore und Animationen ein oder aus. Alle Fenster einblenden holt alles zurück |
| Fensteranordnung zurücksetzen | Stellt alle Fenster an ihren ersten Platz |
| Größere Oberfläche, Kleinere Oberfläche, Normale Oberflächengröße | `Strg+=`, `Strg+-`, `Strg+0` |
| Hoher Kontrast | Schwarzer Hintergrund, weißer Text, kräftige Ränder |
| Tastaturbedienung | Mit der Tastatur zwischen den Bedienelementen wechseln |
| Statusleiste anzeigen | Die Leiste ganz unten |

## Die Fenster und wo sie sitzen {#default-layout}

NyrexVJ hat zehn Hauptfenster: Deck, Ausgabe, Vorschau, Master, Ebene, Clip, Trigger, Browser, Audio und Status. [Jedes Fenster und wo es startet](#tour/all-windows) zeigt sie alle.

- **Verschieben:** Zieh ein Fenster an seinem Titel. Am Rand eines anderen Fensters losgelassen, sitzt es daneben, in der Mitte wird es ein Reiter, und sonst schwebt es.
- **Ausblenden:** Nimm unter Ansicht, Fenster das Häkchen weg. Die Hauptfenster haben kein X, damit keines mitten in der Show aus Versehen zugeht. Das Programm läuft unverändert weiter.
- **Zurückholen:** Ansicht, Fenster, Alle Fenster einblenden. Ist alles durcheinander, Ansicht, Fensteranordnung zurücksetzen.

Die Anordnung wird von selbst gespeichert. Ist das Hauptfenster schmal, werden die Deck-Reiter zu einem Knopf, und einige Bedienelemente der Transportleiste fallen weg.

## Die Zeitleiste platzieren {#timeline-dock}

Zeitleiste, Zeitleiste platzieren bietet Unten andocken, Rechts andocken und Als frei schwebendes Fenster. Du kannst sie auch an ihrem Titel in jeden Block ziehen. Verlässt sie ihren Block, bekommen die anderen Fenster ihre alte Größe zurück.

## Arbeitsbereiche {#workspaces}

Ein Arbeitsbereich merkt sich, wo jedes Fenster sitzt und wie groß es ist. Nimm einen zum Bauen, einen für die Show und einen für den zweiten Monitor. Clips und Einstellungen stecken nicht darin.

1. Ordne die Fenster so an, wie du sie haben willst.
2. Wähl Ansicht, Arbeitsbereiche, Aktuelle Anordnung speichern unter..., tipp einen Namen und drück Enter.
3. Zurückholen kannst du ihn im selben Menü über seinen Namen.

Speicherst du unter demselben Namen, wird er ersetzt. Unter Einstellungen, Aussehen, Arbeitsbereiche lädst, exportierst und löschst du sie. Bis zu 32 gehen. Nach einem Update mit einer neuen Anordnung liegt deine alte als Before the update bereit.

Lädst du einen Arbeitsbereich auf einem Bildschirm mit anderer Größe, behalten angedockte Fenster ihre Proportionen.

### Einen Arbeitsbereich einem Freund geben {#workspaces-share}

Exportieren unter Einstellungen, Aussehen, Arbeitsbereiche schreibt eine `.nyxlayout`-Datei und öffnet ihren Ordner. Dein Freund zieht die Datei auf das NyrexVJ-Fenster und lädt sie dann aus der Liste. Ein importiertes Layout ersetzt nie eines, das schon da ist, und auf dem Bildschirm ändert sich nichts, bevor er es lädt.

## Oberflächengröße und Bildschirmskalierung {#interface-size}

Beides findest du unter Einstellungen, Aussehen.

| Einstellung | Was sie macht |
| --- | --- |
| Oberflächengröße | 70 bis 250 Prozent für Text, Bedienelemente und Fenster. Zurücksetzen nimmt die empfohlene Größe für deinen Bildschirm |
| Bildschirmskalierung übernehmen | Folgt zusätzlich der Skalierung deines Systems, auch wenn du das Fenster auf einen anderen Bildschirm ziehst. Am Anfang an |

Am schnellsten geht es mit `Strg+=` und `Strg+-`. Im dunklen Club trifft man etwas größere Knöpfe leichter.

## Fenstergröße und Fensterposition {#window-size}

NyrexVJ öffnet in der Größe, in der du es geschlossen hast. Mit dem Häkchen Fensterposition merken unter Einstellungen, Aussehen öffnet es auch am selben Platz. Ist dieser Bildschirm nicht mehr angeschlossen, kommt das Fenster auf einen, der da ist.

## Aussehen und Farbe {#look-themes}

Einstellungen, Aussehen, Farbthema hat elf Akzentfarben. Ein Klick ändert die Farbe sofort. Der Akzent färbt Regler, Häkchen und die gewählte Spalte, Ebene und das gewählte Deck. Alle Grautöne und Formen bleiben gleich.

Ein paar Dinge, die man über die Bedienelemente wissen sollte:

- Graue Bänder mit einem Dreieck sind Abschnitte. Ein Klick klappt sie zu und auf.
- Ein Regler hat zwei kleine Zellen, - und +, für feine Schritte.
- Doppelklick auf einen Regler, um einen Wert einzutippen, siehe [Zahlen und Formeln eintippen](#interface/slider-formulas).
- Klick mit rechts auf ein Bedienelement, um zu sehen, was es noch kann. Viele haben dort ein Menü.

## Hoher Kontrast {#high-contrast}

Ansicht, Hoher Kontrast wechselt zu schwarzem Hintergrund mit weißem Text, kräftigeren Rändern und einem gelben Ring um das Bedienelement, das du gerade benutzt. Deine Themenfarbe bleibt als Akzent, etwas heller. Normaler Text hat einen Kontrast von mindestens 7 zu 1, das ist die strengere Stufe der WCAG.

## Tastaturbedienung {#keyboard-nav}

Ansicht, Tastaturbedienung schaltet sie ein. Am Anfang ist sie aus.

| Taste | Was sie macht |
| --- | --- |
| `Tab`, `Umschalt+Tab` | Nächstes und voriges Bedienelement |
| Pfeiltasten | Zwischen Nachbarn wechseln |
| `Enter`, `Leertaste` | Einen Knopf drücken, ein Kästchen umschalten |
| `Esc` | Das Bedienelement verlassen |
| `Bild auf`, `Bild ab`, `Pos1`, `Ende` | Im Fenster blättern |

Das Bedienelement, das du gerade benutzt, hat einen farbigen Ring. Solange du den Ring siehst, tippt die `Leertaste` kein Tempo und `Bild ab` wechselt kein Deck. Ein Mausklick oder `Esc` gibt diese Tasten an die Show zurück.

## Eigene Tastenkürzel {#own-shortcuts}

Einstellungen, Tastenkürzel listet jede Aktion in Gruppen: zuerst das Hauptfenster, dann jeden Editor.

1. Such die Aktion und klick auf ihre Taste.
2. Drück die neue Kombination. Sie ist sofort gespeichert. `Esc` bricht ab.
3. Benutzt sie schon eine andere Aktion, nennt die Meldung diese Aktion, und nichts ändert sich.

Leeren nimmt eine Taste weg, Standard holt die ursprüngliche zurück, und Alle Tastenkürzel zurücksetzen stellt alles wieder her. Alle Tasten des Programms stehen unter [Tastenkürzel und Maus](#shortcuts).

- Die Ziffern `1` bis `8` mit und ohne `Strg`, `Strg+Umschalt+Z` und `Alt+F4` sind fest.
- Die Tasten eines Editors gelten, solange er vorn liegt. Zwei Editoren dürfen dieselbe Taste benutzen.
- Im Shader-Editor braucht eine Taste `Strg` oder eine Funktionstaste, weil die anderen Text schreiben.
- `Strg`, `Umschalt` und `Alt` müssen genau passen: `B` tut nichts, solange du `Strg` hältst.
- Ein Kürzel tut nichts, solange du in ein Feld tippst.

### Sätze von Tastenkürzeln {#shortcut-presets}

Unter der Tabelle stehen bei Presets ganze Sätze. Standard ist der normale. Linke Hand legt die wichtigen Tasten auf die linke Seite der Tastatur, die rechte Hand bleibt an der Maus oder am Controller. Aktuelle Tastenkürzel als Preset speichern merkt sich deinen eigenen Satz. Preset anwenden tauscht alle Tasten auf einmal aus.

Willst du eine Taste auf einen Regler oder Schalter legen, nimm [Tasten auf Reglern](#show-tools/keys).

## Das Tastaturbild {#keyboard-picture}

Oben unter Einstellungen, Tastenkürzel zeigt das Bild einer Tastatur, welche Tasten belegt sind: hell, wenn die Taste allein etwas tut, dunkler, wenn sie `Strg`, `Umschalt` oder `Alt` braucht, grau, wenn sie frei ist.

- Bleib mit der Maus auf einer Taste, um ihre Aktionen zu sehen.
- Klick auf eine farbige Taste, um ihr Kürzel zu ändern.
- Mit den beiden Listen darüber wählst du den Bereich und die Kombination. So siehst du zum Beispiel, welche `Strg`-Tasten noch frei sind.

NyrexVJ erkennt dein Tastaturlayout und zeichnet die Buchstaben dort, wo sie auf deiner Tastatur sind, zum Beispiel QWERTZ oder AZERTY.

## Die Knoten-Fläche zoomen {#canvas-zoom}

Im Knoten-Effekt-Editor zoomen `Strg` und Mausrad zur Maus hin. `=` und `-` zoomen in Schritten, `0` geht zurück auf 100 Prozent, `F` zeigt alles. Siehe [Im Graphen arbeiten](#nodes/nodes-graph).

## Das Dashboard-Fenster {#dashboard-window}

Zeitleiste, Dashboard... öffnet deine Regler in einem eigenen Fenster. Lass es schweben oder zieh es in einen Block. Wie die Regler funktionieren, steht unter [Dashboard: Regler mit Kurven](#modulation/dashboard).

## Zahlen und Formeln eintippen {#slider-formulas}

Doppelklick auf einen Regler, oder ein Klick mit gehaltener `Strg`-Taste, und du kannst einen Wert eintippen. Das Feld rechnet auch:

| Du tippst | Du bekommst |
| --- | --- |
| `1920/4` | 480 |
| `0.5 + 0.25` | 0,75 |
| `2^3` | 8 |
| `10 % 3` | 1 (der Rest einer Division) |
| `sin(pi/4)` | 0,7071 |
| `max(2, 3)` | 3 |

Du kannst `sin`, `cos`, `tan`, `abs`, `sqrt`, `pow`, `min`, `max`, `floor`, `ceil`, `round` und `clamp` benutzen und die Namen `pi`, `tau` und `e`. Schreib den Punkt statt des Kommas. Winkel sind im Bogenmaß. Eine Formel mit einem Fehler lässt den alten Wert stehen.

## Tooltips {#tooltips}

Bleib mit der Maus einen Moment auf einem Bedienelement, dann erklärt es ein kleines Feld. Hilfe, Hilfe unter der Maus öffnet ein Fenster, das diesen Text sofort zeigt, für alles, was unter der Maus liegt. So lernst du das Programm gut kennen. Stören dich die kleinen Felder, hak Während dieses Fenster offen ist, keine Pop-up-Hilfe an.

## Nach einem Absturz: Arbeit wiederherstellen {#crash-recovery}

Wurde NyrexVJ nicht richtig geschlossen, öffnet sich beim nächsten Start das Fenster **Arbeit wiederherstellen**. Das passiert nach einem Absturz, einem Stromausfall oder wenn das Programm von außen beendet wurde.

1. Schau auf die Liste der automatischen Sicherungen. Die erste Zeile, markiert mit neueste, ist höchstens etwa 30 Sekunden älter als das Ende.
2. Doppelklick darauf, oder wähl eine Zeile und drück Auswahl wiederherstellen.
3. Hast du im Clip Creator gearbeitet, holt Ungespeicherte Creator-Szene öffnen auch diese Szene zurück.

Neu beginnen lässt, was auf dem Bildschirm ist. Gelöscht wird nichts, die neueste Sicherung bleibt als Kopie mit Datum liegen. Details für Fehlerberichte zeigt den Absturzbericht, und Details kopieren kopiert ihn. Passwörter und Tokens sind darin versteckt, Namen von Dateien und Ordnern nicht.

NyrexVJ speichert die Sitzung alle 30 Sekunden, wenn sich etwas geändert hat, und etwa alle zwei Minuten eine Kopie mit Datum. Die neuesten zehn bleiben, siehe [Autosave und Wiederherstellung](#files/data-autosave).

> Tipp: Hak für ein Event unter Einstellungen, Allgemein Nach einem Absturz von selbst neu starten an. NyrexVJ startet dann nach der Wartezeit von allein und lädt die letzte Sicherung. Nach 5 Abstürzen hintereinander hört es auf.

## Wenn Anordnung oder eine Einstellungsdatei beschädigt ist {#interface-recovery}

Ein Stromausfall kann eine Datei unlesbar machen. NyrexVJ startet trotzdem und legt diese Datei beiseite:

| Datei | Was passiert |
| --- | --- |
| `layout_v9.ini` | Die normale Anordnung wird aufgebaut. Die alte Datei bleibt mit der Endung `.bad` |
| `settings.json` | Die Startwerte gelten. Die alte Datei bleibt mit der Endung `.bad` |
| `shortcuts.json` | Die normalen Tasten gelten. Die alte Datei bleibt mit der Endung `.bad` |

Eine Meldung sagt es dir. Hat eine neuere Version von NyrexVJ die Einstellungen geschrieben, bleibt eine Kopie als `settings.json.from-<Version>`.

Kannst du das Fenster gar nicht mehr bedienen, starte NyrexVJ aus einer Eingabeaufforderung mit einer dieser Optionen:

- `NyrexVJ --reset-layout` baut die normale Anordnung. Tasten und Einstellungen bleiben.
- `NyrexVJ --reset-interface` setzt außerdem die Tasten, die Oberflächengröße, den Kontrast und die Fensterposition zurück. Das Thema und alle anderen Einstellungen bleiben.
- `NyrexVJ --fresh` startet ohne die letzte Sitzung.

## Was davon nicht abgedeckt ist {#accessibility-limits}

- **Screenreader funktionieren mit NyrexVJ nicht.** Die Oberfläche liefert nicht die Informationen, die ein Screenreader braucht. Die Web-Oberfläche benutzt gewöhnliche Seitenelemente, aber niemand hat sie mit einem Screenreader geprüft.
- Die Dicke des Rings bei der Tastaturbedienung lässt sich nicht ändern.
- Ein paar Fenster und Knöpfe wachsen nicht mit der Oberflächengröße.
- Touch-Bedienung wurde nicht angesehen.

# Sprachen {#languages}

NyrexVJ spricht 45 Sprachen. Dieses Kapitel zeigt, wie du wechselst, welche Sprachen es gibt, was englisch bleibt und wie du eine eigene Sprache hinzufügst. Das Handbuch selbst gibt es auf Deutsch und Englisch.

Dazu passen: [Oberfläche, Arbeitsbereiche und Barrierefreiheit](#interface), [Einstellungen im Überblick](#settings)

## Die Sprache wählen {#lang-choose}

Die Änderung gilt sofort und ist gespeichert. Die Liste findest du an drei Stellen:

1. Einstellungen, Allgemein, das Feld unter Sprache.
2. Hilfe, Sprache.
3. Das Feld oben rechts im Willkommensfenster.

Jede Liste hat ein Suchfeld. Tipp einen Teil des Namens in seinen eigenen Buchstaben, den englischen Namen oder den Code ein, zum Beispiel `German`, `Suomi` oder `ja`. `Enter` nimmt den ersten Treffer.

`--lang de` startet NyrexVJ für einen Lauf auf Deutsch, siehe [Startoptionen](#cli/cli-common). Die Web-Oberfläche richtet sich nach der Sprache deines Browsers. Bei deutscher Oberfläche ist das Handbuch deutsch, bei jeder anderen Sprache englisch.

## Eingebaute Sprachen {#lang-built-in}

Um Englisch und Deutsch kümmert sich das Projekt selbst. Alle anderen Sprachen wurden mit maschineller Hilfe übersetzt und nicht von Muttersprachlern geprüft. Klingt ein Text in deiner Sprache falsch, sag es uns bitte auf [NyrexVJ auf GitHub](https://github.com/MarlonXDev/NyrexVJ) und schick die bessere Formulierung mit.

| Code | Sprache | Schrift |
| --- | --- | --- |
| `en`, `de` | English, Deutsch | Eingebaut |
| `es`, `fr`, `it`, `pt`, `nl` | Español, Français, Italiano, Português, Nederlands | Eingebaut |
| `sv`, `da` | Svenska, Dansk | Eingebaut |
| `pl`, `cs`, `tr` | Polski, Czech, Türkçe | Braucht eine Schrift deines Systems mit den Buchstaben |
| `ru` | Russian | Braucht eine Schrift deines Systems mit Kyrillisch |
| `ja`, `ko`, `zh` | Japanese, Korean, Chinese (simplified) | Braucht eine Schrift deines Systems für die Sprache |

## Weitere Sprachen {#lang-more}

| Code | Sprache | Schrift |
| --- | --- | --- |
| `fi`, `nb`, `is`, `ca`, `af`, `sq` | Suomi, Norsk bokmål, Íslenska, Català, Afrikaans, Shqip | Eingebaut |
| `id`, `ms`, `fil`, `sw` | Bahasa Indonesia, Bahasa Melayu, Filipino, Kiswahili | Eingebaut |
| `hu`, `ro`, `sk`, `sl`, `hr` | Magyar, Română, Slovenčina, Slovenščina, Hrvatski | Braucht eine Schrift deines Systems mit den Buchstaben |
| `lt`, `lv`, `et`, `vi`, `az` | Lietuvių, Latviešu, Eesti, Tiếng Việt, Azərbaycan | Braucht eine Schrift deines Systems mit den Buchstaben |
| `uk`, `bg`, `sr`, `be`, `kk` | Українська, Български, Српски, Беларуская, Қазақ | Braucht eine Schrift deines Systems mit Kyrillisch |
| `el`, `hy`, `ka` | Ελληνικά, Հայերեն, ქართული | Braucht eine Schrift deines Systems mit diesen Buchstaben |
| `zh-tw` | 繁體中文 (Chinesisch, traditionell) | Braucht eine Schrift deines Systems für die Sprache |

Arabisch, Hebräisch, Persisch, Hindi und Thai gibt es nicht. Die Oberfläche kann Text weder von rechts nach links zeichnen noch Buchstaben verbinden, und eine halb funktionierende Übersetzung wäre schwer zu lesen.

## Was immer englisch bleibt {#lang-english}

- Namen von Clips und Effekten, damit sie zu anderen VJ-Programmen passen
- Namen von Audiogeräten, MIDI-Ports und Kameras, sie kommen von deinem System
- Die Protokolldatei
- OSC-Adressen und Regler-Namen wie `layer/1/opacity`
- Die Liste der Änderungen, außer auf Deutsch

## Japanisch, Koreanisch, Chinesisch und die zusätzlichen Buchstaben {#japanese}

Windows, macOS und die meisten Linux-Systeme haben schon eine Schrift für diese Sprachen. NyrexVJ findet sie selbst und lädt nichts herunter. Fehlen Buchstaben, steht das unter Einstellungen, Allgemein. Installier dann eine dieser Schriften für alle Benutzer und starte NyrexVJ neu:

| Sprache | Windows | macOS | Linux |
| --- | --- | --- | --- |
| Japanisch | Yu Gothic, Meiryo, MS Gothic | Hiragino | Noto Sans CJK, IPAGothic, Takao Gothic |
| Koreanisch | Malgun Gothic, Gulim, Batang | Apple SD Gothic Neo | Noto Sans CJK, NanumGothic, UnDotum |
| Chinesisch | Microsoft YaHei, SimSun, SimHei, DengXian | PingFang, Heiti | Noto Sans CJK, WenQuanYi |
| Andere | Segoe UI, Tahoma, Arial | Arial, Helvetica | DejaVu Sans, Liberation Sans, Noto Sans |

Wechselst du zwischen Japanisch, Koreanisch und Chinesisch, starte NyrexVJ einmal neu. Manche Zeichen sehen in jeder Sprache anders aus und behalten bis dahin die Form der ersten.

## Deine eigene Sprache {#own-language}

Eine Sprache ist eine einzige `.json`-Datei. Du kannst klein anfangen: Ein Text, den du auslässt, bleibt englisch.

1. Drück unter Einstellungen, Allgemein auf Übersetzungsvorlage exportieren. Sprachordner öffnen zeigt die Datei `template.json`.
2. Kopier sie unter einem neuen Namen, zum Beispiel `meinesprache.json`. Änder oben den Code und den Namen.
3. Übersetz die Texte rechts. Die Texte links müssen genau so bleiben.
4. Drück Sprachen neu laden. Es sagt dir, wie viele Sprachen es gefunden hat und welches das erste Problem ist.
5. Wähl die Sprache in der Liste.

```json
{
  "code": "xx",
  "name": "My language",
  "translations": {
    "Save": "...",
    "Layer ": "... ",
    "Update available: ": "... "
  }
}
```

- Behalt Platzhalter wie `%d` und `%.2f`.
- Endet ein Text links mit einem Leerzeichen, geht er mit einem Namen oder einer Zahl weiter. Lass deinen auch so enden.
- Buchstaben außerhalb des lateinischen Alphabets Westeuropas werden in eigenen Dateien übersprungen.
- Eine Datei darf 4 MiB und 16000 Texte haben, und es ist Platz für 16 Dateien. Das reicht für alle Texte des Programms. Übersetz zuerst die, die du am häufigsten siehst.

Wie eine Sprache fest in NyrexVJ aufgenommen wird, steht in docs/LANGUAGES.md des Projekts.

<!-- part: Nachschlagen {#reference} -->

# Tastenkürzel und Maus {#shortcuts}

Das ist die vollständige Liste der Tasten und Mausaktionen, nach Fenstern sortiert. Für die Show brauchst du nur wenige: Sie stehen auf dem [Spickzettel](#cheat-sheet). Die meisten Tasten kannst du unter Einstellungen, Tastenkürzel ändern, siehe [Eigene Tastenkürzel](#interface/own-shortcuts).

Dazu passen: [Spickzettel](#cheat-sheet), [Tasten auf Reglern](#show-tools/keys), [Oberfläche, Arbeitsbereiche und Barrierefreiheit](#interface)

## Tastatur {#keys}

Diese Tasten gelten im ganzen Programm, außer solange du in ein Textfeld tippst.

### Spielen {#keys-play}

| Taste | Aktion |
| --- | --- |
| `1` bis `8` | Spalte 1 bis 8 starten |
| `Strg+Pfeil rechts`, `Strg+Pfeil links` | Die nächste oder vorige Spalte starten |
| `Leertaste` | Tap-Tempo |
| `Strg+B` | Den Beat neu ausrichten, siehe [Tap, Neu sync und die Tempo-Grenzen](#modulation/tempo-details) |
| `B` | Blackout |
| `Strg+Entf` | Den Clip der ausgewählten Ebene stoppen |
| `Strg+Umschalt+Entf` | Die Clips aller Ebenen stoppen |
| `Strg+Umschalt+M` | Den Clip-Ton stumm schalten oder wieder an |
| `Strg+Umschalt+Pfeil links`, `Strg+Umschalt+Pfeil runter`, `Strg+Umschalt+Pfeil rechts` | Crossfader zu A, in die Mitte, zu B |

### Decks {#keys-decks}

| Taste | Aktion |
| --- | --- |
| `Bild ab`, `Bild auf` | Nächstes und voriges Deck |
| `Strg+1` bis `Strg+8` | Deck 1 bis 8 |
| `Strg+Umschalt+1` bis `Strg+Umschalt+8` | Deck 9 bis 16 |

### Ausgaben und Aufnahme {#keys-output}

| Taste | Aktion |
| --- | --- |
| `F8` | Die Ausgabefenster öffnen oder schließen |
| `F11` | Vollbild für die Ausgabefenster |
| `Strg+Umschalt+D` | Alle Ausgabefenster schließen |
| `Strg+Umschalt+I` | Die Nummer jeder Ausgabe zeigen |
| `Strg+Umschalt+R` | Aufnahme starten oder beenden |

### Fenster {#keys-windows}

| Taste | Aktion |
| --- | --- |
| `F1` | Dieses Handbuch |
| `F2` | Clip Creator |
| `F3` | Shader-Editor |
| `F4` | Zeitleiste |
| `F6` | Medienverwaltung |
| `F7` | Knoten-Effekt-Editor |
| `F9` | Multiview |
| `Strg+,` | Einstellungen |
| `Strg+Umschalt+P` | Aktion finden |
| `Esc` | Das Werkzeugfenster schließen, das vorn liegt |
| `Strg+=`, `Strg+-`, `Strg+0` | Größere, kleinere und normale Oberfläche |

### Bearbeiten {#keys-edit}

| Taste | Aktion |
| --- | --- |
| `Strg+Z` | Rückgängig |
| `Strg+Y` oder `Strg+Umschalt+Z` | Wiederherstellen |
| `Strg+C`, `Strg+V` | Eine Zelle, eine Ebene oder einen Effekt kopieren und einfügen |

## Weitere Tasten {#keys-other}

- **In einem Ausgabefenster:** `F11` schaltet dieses Fenster ins Vollbild und zurück. `Esc` verlässt das Vollbild und schließt das Fenster, wenn es nicht im Vollbild ist.
- **In diesem Handbuch:** `Strg+F` springt ins Suchfeld.
- **In einem Editor:** Die Zeitleiste, der Knoten-Editor und der Clip Creator haben ihr eigenes Rückgängig, Wiederherstellen, Kopieren und Einfügen. In der Zeitleiste spielt die `Leertaste` ab und pausiert.
- **Mit der Tastaturbedienung:** Solange du den Ring um ein Bedienelement siehst, gehören `Leertaste`, `Enter`, `Tab`, die Pfeiltasten und `Bild ab` der Bedienung, siehe [Tastaturbedienung](#interface/keyboard-nav).

## Tasten in den Editoren {#keys-editors}

| Editor | Wo die Tasten stehen |
| --- | --- |
| Zeitleiste | [Maus und Tasten](#timeline/timeline-keys) |
| Knoten-Effekt-Editor | [Tasten](#nodes/nodes-keys) |
| Clip Creator | [Werkzeuge und Tasten für Objekte](#creator/creator-tools) |
| Shader-Editor | [Suchen, Ersetzen, Zeilen und Bausteine](#shaders/shader-editor-tools) |

| Ereignis- und Geometrie-Graph | Aktion |
| --- | --- |
| `Strg+Z`, `Strg+Y` | Rückgängig, Wiederherstellen |
| `Strg+C`, `Strg+X`, `Strg+V`, `Strg+D` | Kopieren, ausschneiden, einfügen, duplizieren |
| `Strg+A`, `Entf` oder `Rücktaste` | Alles wählen, löschen |
| `=`, `-`, `0`, `F` | Hineinzoomen, herauszoomen, 100 Prozent, einpassen |

| Pixel-Mapping | Aktion |
| --- | --- |
| Pfeiltasten | Die gewählten Punkte verschieben |
| `Entf` | Sie entfernen |
| `Strg+A` | Alle Punkte wählen |

## Tasten ändern {#keys-change}

Einstellungen, Tastenkürzel: Klick auf die Taste einer Aktion, drück die neue, fertig. Die Ziffern, `Strg+Umschalt+Z` und `Alt+F4` sind fest. Einzelheiten und ganze Sätze von Tasten stehen unter [Eigene Tastenkürzel](#interface/own-shortcuts). Jeden Regler und Schalter ohne eigene Aktion erreichst du mit [Tasten auf Reglern](#show-tools/keys).

## Maus {#mouse}

### Clip-Raster {#mouse-grid}

| Aktion | Ergebnis |
| --- | --- |
| Klick auf eine Zelle | Spielt diesen Clip auf seiner Ebene |
| Strg+Klick auf eine Zelle | Zeigt sie in der Vorschau, ohne sie zu spielen |
| Umschalt+Klick auf eine Zelle | Wählt einen Bereich von Zellen |
| Strg+Umschalt+Klick auf eine Zelle | Nimmt eine Zelle zur Auswahl dazu |
| Eine Zelle auf eine andere ziehen | Kopiert den Clip |
| Umschalt und eine Zelle auf eine andere ziehen | Verschiebt die Zelle mit ihren Einstellungen |
| Rechtsklick auf eine Zelle | Alles andere rund um die Zelle |
| Klick auf einen Spaltenkopf | Startet die ganze Spalte |
| Einen Clip auf einen Spaltenkopf ziehen | Legt ihn in die gewählte Ebene dieser Spalte |

### Ebenen, Effekte und Decks {#mouse-layers}

| Aktion | Ergebnis |
| --- | --- |
| X, B und S an einer Ebene | Stopp, Bypass und Solo |
| Doppelklick auf einen Fader der Ebenenleiste | Setzt ihn zurück |
| Rechtsklick auf einen Fader der Ebenenleiste | Wert eingeben..., Zurücksetzen und MIDI lernen |
| Rechtsklick auf den Namen einer Ebene | Kopieren, einfügen und mehr |
| Rechtsklick auf einen Effekt | Kopieren, einfügen, verschieben oder entfernen |
| Das Häkchen eines Effekts auf einen anderen ziehen | Ändert die Reihenfolge |
| Rechtsklick auf einen Deck-Reiter | Das Deck umbenennen, kopieren, füllen, leeren oder entfernen |
| Im Bild der Transformationsregler ziehen | Verschieben, skalieren oder drehen. Umschalt rastet die Drehung ein, ein Doppelklick setzt zurück |

### Bibliothek {#mouse-library}

| Aktion | Ergebnis |
| --- | --- |
| Klick auf einen Clip | Legt ihn in die gewählte Zelle und spielt ihn |
| Einen Clip auf eine Zelle ziehen | Legt ihn dort hinein |
| Strg+Klick oder Umschalt+Klick | Wählt mehrere Clips |
| Rechtsklick auf einen Clip | Legt ihn in die nächste freie Zelle einer Ebene, und mehr |
| Klick auf einen Effekt, oder ihn ziehen | Fügt ihn der gewählten Ebene hinzu |

### Regler {#mouse-sliders}

| Aktion | Ergebnis |
| --- | --- |
| Ziehen | Ändert den Wert |
| Doppelklick, oder Klick mit gehaltener Strg-Taste | Einen Wert oder eine [Formel](#interface/slider-formulas) eintippen |
| Rechtsklick | Zurücksetzen, bei vielen Reglern auch mehr |

## Die Zeitleiste {#mouse-timeline}

Alle Mausaktionen der Zeitleiste stehen unter [Maus und Tasten](#timeline/timeline-keys).

## Der Knoten-Editor {#mouse-nodes}

Alle Mausaktionen des Knoten-Editors stehen unter [Im Graphen arbeiten](#nodes/nodes-graph). Im Ereignis- und im Geometrie-Graphen sind sie gleich.

# Dateien und der Datenordner {#files}

NyrexVJ speichert alles in einem einzigen Ordner, dem Datenordner. Dieses Kapitel brauchst du, wenn du eine Sicherung machen, auf einen anderen Rechner umziehen, eine Datei finden oder ganz sauber neu anfangen willst.

Dazu passen: [Eine Show auf einen anderen PC bringen](#move-show), [Show-Pakete](#presets/show-packages), [Nach einem Absturz](#interface/crash-recovery), [Fehlersuche und häufige Fragen](#troubleshooting)

## Wo er liegt {#data-where}

Am schnellsten geht es mit Datei, Datenordner öffnen.

| System | Ordner |
| --- | --- |
| Windows | `%APPDATA%\NyrexVJ` |
| macOS | `~/Library/Application Support/NyrexVJ` |
| Linux | `~/.config/NyrexVJ` oder `$XDG_CONFIG_HOME/NyrexVJ` |

Mit der Umgebungsvariablen `NYREXVJ_DATA_DIR` nimmt NyrexVJ einen anderen Ordner. Mit einem leeren Ordner kannst du etwas ausprobieren, ohne deine eigenen Einstellungen anzufassen.

## Sichern und umziehen {#data-backup}

1. Schließ NyrexVJ. Erst dann ist jede Datei vollständig.
2. Kopier den ganzen Datenordner an einen sicheren Ort, zum Beispiel auf einen USB-Stick.
3. Auf einem anderen Rechner kopierst du ihn an dieselbe Stelle, bevor du NyrexVJ startest.

Willst du nur eine Show mitnehmen, ist ein [Show-Paket](#presets/show-packages) einfacher. Ist der Ordner zu groß, lass das weg: `cache`, `ffmpeg`, `recovery`, die Protokolle und `Recordings`. Die Schlüssel `netsync_key`, `api_token` und `collab_users.json` gehören zu einem Rechner, erzeug auf dem anderen neue.

> Warnung: Lass Dateinamen, wie sie sind. Presets und Sitzungen merken sich Clips über ihren Namen. Benenn also keine Shader, Modelle und Medien um, die eine Show benutzt.

## Was darin liegt {#data-contents}

### Deine Inhalte {#data-content}

| Ordner | Was darin ist |
| --- | --- |
| `presets` | Deine Presets |
| `media` | Bilder, Videos und Ton |
| `clips` | Szenen aus dem Clip Creator |
| `models`, `textures` | 3D-Modelle und ihre Bilder |
| `shaders`, `nodes` | Shader-Dateien und Knoten-Effekte |
| `texts`, `particles`, `chains`, `fonts` | Text-Clips, Partikel-Clips, Effektketten und Schriften, siehe [Text, Partikel und Effektketten](#generators) |
| `animation_presets` | Gespeicherte Animationen von Effektwerten |
| `luts`, `masks` | Farbtabellen und Bilder, die als Masken dienen |
| `subtitles` | Untertiteldateien für Text-Clips |
| `venues` | Ausgabe-Setups für einen Ort |
| `Recordings`, `offline` | Deine Aufnahmen und Offline-Renderings |
| `shows`, `packages_out`, `exports` | Show-Pakete, Community-Pakete und Showübersichten, die du exportiert hast |

### Einstellungen {#data-settings}

| Datei oder Ordner | Was darin ist |
| --- | --- |
| `settings.json` | Alle Einstellungen des Programms |
| `controls.json`, `midi_profiles` | MIDI-Zuordnungen und Controller-Profile |
| `shortcuts.json`, `shortcut-presets` | Deine Tasten |
| `cues.json`, `timeline.json`, `events.json`, `djshow.json` | Cue-Liste, Zeitleiste, Ereignisregeln und DJ-Show |
| `dmxinput.json`, `pixelmap.json`, `fixtures.json` | DMX-Eingang, LED-Pixel-Mapping und Gerätetypen |
| `stagesim.json`, `stageprofiles.json` | Bühnen-Simulator und VRChat-Bühnenwerkzeug |
| `slicelayouts.json` | Gespeicherte Slice-Layouts |
| `library_meta.json` | Tags und Bewertungen der Bibliothek |
| `layout_v9.ini`, `workspaces` | Die Anordnung der Fenster |
| `languages`, `plugins`, `ffgl`, `clap`, `vst3` | Deine Sprachdateien und Plugins |

### Geheimnisse {#data-secrets}

Schick diese Dateien nie jemandem. Sie stecken in keinem Paket.

| Datei | Was darin ist |
| --- | --- |
| `stream_secrets.json` | Passwörter und Stream-Schlüssel |
| `api_token` | Das Token der Web-Oberfläche |
| `netsync_key` | Der Schlüssel des Netzwerk-Syncs |
| `collab_users.json` | Einladungen der Zusammenarbeit |

### Vom Programm angelegt {#data-made}

| Datei oder Ordner | Was darin ist |
| --- | --- |
| `autosave.json`, `recovery` | Die letzte Sitzung, Kopien mit Datum und der Absturzbericht |
| `nyrexvj.log`, `nyrexvj.previous.log` | Das Protokoll dieses Laufs und des Laufs davor |
| `ffmpeg` | FFmpeg, wenn NyrexVJ es eingerichtet hat |
| `cache` | HAP-Kopien umgewandelter Videos. Lassen sich neu erzeugen |
| `models/person`, `models/depth` | Die KI-Modelle, nur wenn du sie geladen hast |
| `offline_queue.json` | Die Warteschlange der Render-Aufträge |
| `show_backups`, `package_backups` | Deine Dateien, die ein Import ersetzt hat |
| `packages` | Ein Eintrag für jedes installierte Community-Paket |

## Autosave und Wiederherstellung {#data-autosave}

NyrexVJ sichert die Sitzung alle 30 Sekunden in `autosave.json`, wenn sich etwas geändert hat, und etwa alle 2 Minuten eine Kopie mit Datum in `recovery`. Die letzten zehn bleiben. Mit Letzte Sitzung beim Start wiederherstellen (Einstellungen, Allgemein) öffnet der nächste Start die Sitzung wieder.

Wurde das Programm nicht richtig geschlossen, lädt es die Sitzung nicht von selbst, weil ein fehlerhafter Clip es noch einmal zum Absturz bringen könnte. Du entscheidest im Fenster Arbeit wiederherstellen, siehe [Nach einem Absturz](#interface/crash-recovery).

## Protokoll, Absturzbericht und was du schickst {#data-logs}

Im Protokoll steht, was geladen wurde, welche Geräte gefunden wurden und was nicht geklappt hat. Es beginnt mit jedem Start neu. Nach einem Absturz brauchst du deshalb `nyrexvj.previous.log`.

Am einfachsten schickst du alles mit Einstellungen, Fehlerbericht, siehe [Einen Bericht sammeln](#troubleshooting/trouble-report). Von sich aus schickt NyrexVJ nichts.

Passwörter, Tokens und Schlüssel sind im Protokoll und im Absturzbericht durch `[hidden]` ersetzt. Namen von Dateien und Ordnern nicht, schau den Text also durch, bevor du ihn postest.

## Von einem sauberen Stand beginnen {#data-reset}

Schließ zuerst NyrexVJ. Benenn um, statt zu löschen, dann kannst du zurück. Fang oben an und hör auf, sobald das Problem weg ist:

| Was | Wie |
| --- | --- |
| Fenster sind durcheinander | Ansicht, Fensteranordnung zurücksetzen, oder mit `--reset-layout` starten |
| Die letzte Sitzung macht Ärger | Einmal mit `--fresh` starten |
| Tasten | `shortcuts.json` umbenennen |
| MIDI- und OSC-Zuordnungen | `controls.json` umbenennen |
| Alle Einstellungen | `settings.json` umbenennen. Presets, Medien und Shader bleiben |
| Alles | Den ganzen Datenordner umbenennen. NyrexVJ legt einen neuen an |

Um Platz zu schaffen, kannst du `cache`, `ffmpeg` und `models/person` löschen. NyrexVJ erzeugt oder lädt sie neu.

## Was du von Hand bearbeiten kannst {#data-edit}

Die meisten Dateien sind einfacher Text (JSON). Schließ NyrexVJ und behalt eine Kopie, bevor du eine änderst, denn das Programm schreibt seine Dateien neu.

| Dateien | Von Hand |
| --- | --- |
| `shaders`, `languages` | Dafür gemacht. Shader-Dateien werden neu geladen, während NyrexVJ läuft |
| `settings.json`, `controls.json`, `cues.json`, `timeline.json`, `events.json`, `shortcuts.json`, Presets, Venues | Möglich. Ein falscher Wert wird durch den Startwert ersetzt |
| `workspaces`, `layout_v9.ini` | Besser im Programm |
| `recovery`, `packages`, `plugins/config.json`, `cache` | Nein |
| Die Dateien mit Geheimnissen | Nein. Die Einstellungen haben Knöpfe für neue |

## Kopien, die das Programm anlegt {#data-copies}

NyrexVJ schreibt eine neue Datei erst vollständig und ersetzt dann die alte. Bleibt der Rechner mittendrin stehen, ist die alte Datei noch heil. Eine Datei, die sich nicht lesen lässt, wird nie gelöscht, sie bekommt eine neue Endung:

| Endung | Bedeutung |
| --- | --- |
| `.bad`, `.damaged`, `.broken.json` | Ließ sich nicht lesen und wurde beiseitegelegt. Du kannst sie reparieren und zurückbenennen |
| `.newer`, `settings.json.from-<Version>` | Von einer neueren Version von NyrexVJ geschrieben und aufgehoben |
| `settings.json.bak`, `.old` | Der Stand davor |
| `.tmp`, `.part`, `.nyxshow-part` | Wird gerade geschrieben oder geladen. Bleibt eine nach einem Absturz liegen, kannst du sie löschen |

Bei einem Update siehst du neben dem Programm selbst vielleicht auch `<Programm>.new` und `<Programm>.old`, siehe [Updates](#install/updates-intro).

# Die Befehlszeile {#cli}

Du kannst NyrexVJ mit Optionen starten, aus einem Terminal oder aus einer Verknüpfung. Die meisten brauchen das nie. Nützlich ist es, wenn eine Verknüpfung auf dem Desktop deine Show in einem festen Zustand öffnen soll oder wenn NyrexVJ nicht richtig startet. Die zweite Hälfte des Kapitels ist für alle, die NyrexVJ testen und weiterentwickeln.

Dazu passen: [Dateien und der Datenordner](#files), [Fehlersuche und häufige Fragen](#troubleshooting), [Checklisten: vor und während des Events](#event-checklists)

## Nützlich im Alltag {#cli-daily}

| Du willst | Optionen |
| --- | --- |
| Mit offenem Ausgabefenster und geladenem Venue starten | `--output --venue "Club"` |
| Mit einem Preset starten | `--preset "Starfield"` |
| Ohne die letzte Sitzung starten, weil sie Ärger macht | `--fresh` |
| Die Fenster wieder in Ordnung bringen | `--reset-layout` |
| Ohne Plugins starten, weil eines Ärger macht | `--no-plugins` |
| Beim Event nicht nach Updates suchen | `--no-update-check` |

Unter Windows machst du dir eine Verknüpfung: Rechtsklick auf `NyrexVJ.exe`, Weitere Optionen anzeigen, Verknüpfung erstellen. Dann Rechtsklick auf die Verknüpfung, Eigenschaften, und im Feld Ziel schreibst du die Optionen hinter den Namen:

```
"C:\NyrexVJ\NyrexVJ.exe" --output --venue "Club" --no-update-check
```

## So funktionieren Optionen {#cli-how}

Schreib die Optionen hinter den Programmnamen, durch Leerzeichen getrennt. Eine Option mit Wert nimmt das nächste Wort, setz also einen Namen mit Leerzeichen in Anführungszeichen. Ein paar Optionen haben einen optionalen Wert, zum Beispiel `--manual` oder `--creator`. Sie nehmen das nächste Wort nur, wenn es nicht mit einem Minuszeichen beginnt.

Eine Option, die das Programm nicht kennt, wird ignoriert, ebenso eine Option, die einen Wert braucht, aber als Letztes in der Zeile steht. Die einzige Ausnahme ist `--library-kind`: Ein falscher Wert bricht den Start mit einer Zeile im Protokoll und dem Exit-Code 2 ab. Ein Dateiname ohne Option wird als ResoPort-Archiv geöffnet, siehe [ResoPort](#presets/resoport).

Manche Optionen nutzen Umgebungsvariablen. Du setzt sie, bevor das Programm startet, und gibst sie nicht als Option an:

| Variable | Wirkung |
| --- | --- |
| `NYREXVJ_DATA_DIR` | Diesen Ordner als Datenordner nutzen, siehe [Wo er liegt](#files/data-where). Nutz sie für jeden Testlauf, damit deine eigenen Einstellungen unberührt bleiben |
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
| `--preset NAME` | Beim Start ein Werks- oder eigenes Preset laden. Ein Name, der nicht gefunden wird, kommt ins Protokoll |
| `--fresh` | Die gespeicherte Sitzung ignorieren und mit der Standard-Show starten |
| `--decks A,B,C` | Deck 1, 2, 3 und so weiter (bis zu 16) mit diesen Werks-Looks füllen. Der erste füllt auch die Ebenen und den Master. Ein Name, der nicht gefunden wird, wird übersprungen und kommt ins Protokoll |
| `--clip NAME` | Mit einem leeren Deck starten, das nur diesen Clip spielt |
| `--effect NAME` | Diesen Effekt in den ersten Master-Effektplatz legen |
| `--column N` | Nach dem Start Spalte N (1 bis 32) auslösen |
| `--transition NAME` | Übergangsart für Deckwechsel. Eine eigene Übergangsdatei gibst du als `Transition: <Dateiname ohne Endung>` an |
| `--transition-seconds S` | Länge dieses Übergangs in Sekunden |
| `--resolution IDX` | Bildauflösung nach ihrem Platz in der Liste unter Einstellungen, Ausgabe, Qualität: 0 ist 960 x 540, 1 ist 1280 x 720, 2 ist 1920 x 1080, 3 ist 2560 x 1440, 4 ist 3840 x 2160 |
| `--quality 0\|1\|2\|3` | Ebenen-Auflösung für diesen Lauf: 0 Volle Qualität, 1 Ausgewogen, 2 Leistung, 3 Automatisch |
| `--lang CODE` | In dieser Sprache starten, zum Beispiel `de`. Die Codes stehen unter [Sprachen](#languages) |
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
| `--output-pattern` | Auf allen Ausgaben das Testbild zeigen |
| `--select-output N` | In den Ausgabe-Einstellungen den Reiter von Ausgabe N (1 bis 4) zeigen |
| `--settings IDX` | Die Einstellungen auf Seite IDX öffnen, ab 0 gezählt in der Reihenfolge der Seitenliste: 0 Allgemein, 1 Aussehen, 2 Audio, 3 Ausgabe, 4 Aufnahme, 5 Steuerung, 6 Bühne, 7 Sync, 8 Updates, 9 Tastenkürzel, 10 Leistung, 11 Plugins, 12 Info, 13 Fehlerbericht |
| `--tab IDX` | Einen Reiter oder ein Fenster nach vorn holen: 0 Presets, 1 Bibliothek, 2 das Audio-Fenster, 3 das Master-Fenster, 4 das Status-Fenster |
| `--trigger-tab` | Das Trigger-Fenster nach vorn holen |
| `--select-layer N` | Ebene N (1 bis 16) auswählen |
| `--library-mode N` | Die Bibliothek auf Seite N starten: 0 Clips, 1 Effekte, 2 Dateien |
| `--library-kind N` | Die Clip-Liste der Bibliothek auf Art N starten, von 0 (Alle) bis 11 (Routing). Ein anderer Wert, ein Text oder keine Zahl wird mit einer Zeile im Protokoll und Exit-Code 2 abgelehnt, und es öffnet sich kein Fenster |
| `--manual [ID]` | Dieses Handbuch beim Start öffnen, bei dem Kapitel ID oder bei `ID/Abschnitts-ID`, wenn du es angibst, zum Beispiel `--manual outputs` |
| `--timeline` | Das Fenster der Show-Zeitleiste beim Start öffnen |
| `--show-packages [0\|1]` | Das Fenster Show-Paket beim Start öffnen, im Reiter Exportieren (0, der Standard) oder im Reiter Importieren (1) |
| `--community-packages [0\|1\|2]` | Das Fenster Community-Pakete beim Start öffnen, im Reiter Installiert (0, der Standard), im Reiter Installieren (1) oder im Reiter Erstellen (2) |
| `--generators [0\|1]` | Das Fenster Text und Partikel beim Start öffnen, im Reiter Text (0, der Standard) oder im Reiter Partikel (1) |
| `--generator-select NAME` | Mit `--generators` diesen eingebauten Partikel-Clip oder diese gespeicherte Datei öffnen |
| `--chains [0..4]` | Das Fenster Effektketten beim Start für Ebene 1 bis 4 (0 bis 3) oder den Master (4) öffnen. `--chain-select NAME` wählt darin eine Kette aus |
| `--creator [NAME]` | Den Clip Creator beim Start öffnen, mit der eingebauten Szene dieses Namens, wenn du einen angibst |
| `--node-editor [NAME]` | Den Knoten-Effekt-Editor beim Start öffnen, mit dem Effekt NAME, wenn du ihn angibst |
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
| `--pack-file DATEI` | Das Fenster Community-Pakete im Reiter Installieren mit dieser Datei öffnen |
| `--resoport-inspect DATEI` | Die Einträge eines ResoPort-Archivs auflisten, ohne etwas zu importieren, und beenden. Exit-Code 0: aufgelistet, 1: die Datei lässt sich nicht lesen, 2: gelesen, aber nicht aufgelistet |
| `--resoport-check DATEI` | Eine ResoPort-Datei lesen, dieselbe Vorschau wie das Importfenster aufbauen, den Bericht als JSON und Text in den Ordner `resoport-reports` des Datenordners schreiben und beenden. Es importiert nichts. Exit-Code 0: Bericht geschrieben, 1: Datei oder Bericht gescheitert |
| `--resoport-media ORDNER` | Mit `--resoport-check`: ein weiterer Ordner, in dem nach den Medien gesucht wird. Du kannst ihn mehrmals angeben |
| `--resoport-out ORDNER` | Mit `--resoport-check`: den Bericht stattdessen in diesen Ordner schreiben |

## Selbsttests {#cli-selftests}

Ab hier geht es ums Testen. Keine dieser Optionen gehört in eine Show.

Ein Selbsttest lässt einen Teil des Programms in der echten Engine laufen, schreibt ins Protokoll, was er gefunden hat, und beendet sich mit Code 0, wenn alles gut ging, und mit Code 1, wenn etwas scheiterte. Die meisten nehmen `--bench-out DATEI.json` für ein geschriebenes Ergebnis. Etliche brauchen ein Fenstersystem, nutze also auf einem Rechner ohne Bildschirm eine virtuelle Anzeige. Tests, die Dateien schreiben, nutzen einen temporären Datenordner oder bitten dich, `NYREXVJ_DATA_DIR` zu setzen. Sie liefen auf Software-OpenGL. Sie belegen die Logik des Programms, nicht die Geschwindigkeit oder die Treiber einer echten Grafikkarte.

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
| `--mix-selftest [BILDER]` | Den Mixer prüfen: Bus A und B, Fader-Kurven, halbtransparente Ebenen, Addieren und Subtrahieren und die Ebenen-Übergänge |
| `--transform-selftest [BILDER]` | Clip- und Ebenen-Transformationen (Position, Skalierung, Drehung, Ankerpunkt) mit Pixelprüfungen prüfen |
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
| `--interface-uitest` | Die Oberfläche mit echten Tasten- und Mausereignissen bedienen (Arbeitsbereiche, Kürzel, Größen, hoher Kontrast, Tastaturbedienung, Fenstergrößen bis 3440x1440) und mit Code 0 oder 1 beenden. Nutz `NYREXVJ_DATA_DIR`. Er scheitert, wenn zwei Elemente eines Fensters dieselbe ID teilen |
| `--id-audit` | Zählt Oberflächenelemente, deren ID im selben Fenster und Frame zweimal vorkommt, schreibt das Ergebnis beim Beenden ins Protokoll und beendet mit Code 1, wenn es eines gibt. Braucht einen Build mit den Hooks der Oberflächenbibliothek, was der Standard ist |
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
| `--frame-report SEKUNDEN` | Nach SEKUNDEN die Bildzeit-Statistik des Bildraten-Begrenzers ins Protokoll schreiben (Bilder, Durchschnitt, Median, 95. und 99. Perzentil, längstes Bild, Leerlaufzeit des Begrenzers) und beenden |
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
| `--bench-scene LAYER:BILDER[:CLIP]` | Bildzeiten und Speicher messen, mit LAYER (1 bis 4) Ebenen, die CLIP spielen |
| `--bench-comp BILDER` | Die geladene Show (Prozessorzeit fürs Absetzen, Grafikzeit und gesamte Bildzeit) über BILDER Bilder messen |
| `--bench-budget MS` | Mit `--bench-comp` mit Code 2 beenden, wenn die durchschnittliche Bildzeit über MS liegt |
| `--bench-all` | Mit `--bench-comp` jeden Werks-Look nacheinander messen |
| `--profile` | Mit `--bench-comp` jeden Render-Durchgang einzeln messen und die Tabelle zum JSON-Ergebnis hinzufügen |
| `--bench-shaders BILDER` | Die Grafikzeit jedes Clips allein und jedes Effekts allein über BILDER Bilder messen und die teuersten ausgeben |
| `--bench-nodes BILDER` | Vier Knoten-Graphen mit von Hand geschriebenen Effekten vergleichen (Kompilierzeit, Effektzeit, Pixel, Makroprüfung) über BILDER Bilder. Bei einem Fehler endet er mit Code 1 |
| `--bench-memory` | Die Größe der Render-Ziele im Leerlauf, während und nach einem Deckübergang und für jede Render-Qualität melden |
| `--bench-video SEKUNDEN:CLIP1,CLIP2` | Prozessorzeit, Decodierzeit, Upload-Zeit und Videospeicher der aufgelisteten Video-Clips messen, die SEKUNDEN lang spielen |
| `--bench-switch SEKUNDEN:CLIP1,CLIP2,...` | Zwischen den aufgelisteten Video-Clips (mindestens zwei) in Ebene 1 wechseln und leere Bilder und die Zeit bis zum ersten Bild zählen |
| `--bench-live SEKUNDEN:camera:QUELLE` | Eine Kamera messen (ein Gerät wie `/dev/video0` oder `lavfi:testsrc2=size=1280x720:rate=30` für eine Testquelle): Quellrate, Upload-Zeit, Latenz, Prozessorzeit und Videospeicher. `SEKUNDEN:ndi:NAME` misst eine NDI-Quelle, `SEKUNDEN:stream:[PROFIL@]ADRESSE` einen Netzwerk-Stream (`rtsp://`, `srt://` oder `udp://`; PROFIL ist `low`, `balanced` oder `smooth`) |
| `--bench-convert DURCHLÄUFE:DATEI1,DATEI2` | Die aufgelisteten DXV-Videos DURCHLÄUFE-mal ohne Fenster in HAP umwandeln und Zeit, Decodier- und Encodierzeit, Bilder pro Sekunde und Größe ausgeben. `--convert-format auto\|hap\|hap_alpha\|hap_q` wählt das Format, `--convert-keep ORDNER` behält die letzte Kopie |
| `--bench-record [LISTE[:BILDER]]` | Die Ausgabe in jedem Format aus LISTE (`all` oder Namen wie `h264,prores,hap`) über BILDER Bilder aufnehmen und die Aufnahmezeit auf dem Render-Thread, die Encoderzeit, verworfene Bilder und die Bitrate ausgeben |
| `--bench-api [BILDER]` | Die Bildzeit mit ausgeschalteter und ruhender Web-Oberfläche, mit abfragenden Clients und unter einer Flut von Anfragen messen. 240 Bilder, wenn du keine angibst |

Die Video-Benchmarks und `--video-selftest` lesen vier weitere Optionen für den Lauf: `--video-mode auto\|hardware\|software` wählt den Video-Decoder, `--no-hap-direct` schaltet den komprimierten HAP-Upload aus, `--no-gpu-convert` schaltet die Farbumwandlung auf der Grafikkarte aus und `--no-prewarm` hört auf, den nächsten Clip jeder Ebene vorzubereiten. Es sind dieselben Schalter wie auf der Seite Leistung, und sie gelten nur für den Lauf.

## Lange Läufe {#cli-soak}

Ein Soak-Lauf spielt das Programm wie eine Show für eine vorgegebene Zeit und misst, was dabei geschieht. Er ist dafür gemacht, langsame Speicherlecks, eine schleichend steigende Bildzeit und ein Bild zu finden, das schwarz wird oder einfriert, und er ist für einen Rechner zum Testen gedacht, nie für eine Show.

| Option | Wirkung |
| --- | --- |
| `--soak SEKUNDEN[,FPS[,SZENARIO[,GRÖSSE]]]` | In Echtzeit 5 bis 86.400 Sekunden mit FPS Bildern pro Sekunde laufen lassen (30, 60, 90, 120 oder 144, 60 ohne Angabe). Er wechselt alle 20 Sekunden den Look, alle 7 Sekunden zwischen zwei Decks und alle 11 Sekunden die Render-Qualität. Er misst Bildzeit, Prozessorlast, Speicher, die Grafikschätzung, Threads und Handles und meldet ein Wachstum, wenn der Lauf mindestens 60 Sekunden dauert |
| `--soak-media ORDNER` | Mit `--soak`: statt Looks zu wechseln die Bilder, Videos und 3D-Modelle aus ORDNER in den Datenordner kopieren, sie nach einem Zeitplan starten und leeren und zählen, wenn ein Clip scheitert, der spielen sollte. Er läuft nur, wenn `NYREXVJ_DATA_DIR` auf einen Probeordner zeigt |
| `--soak-watch off\|strict\|SCHLÜSSEL=WERT,...` | Mit `--soak`: Die Bildüberwachung ist standardmäßig an. `off` schaltet sie aus, `strict` beendet den Lauf bei einem Alarm mit Code 2, und eine Liste von Schlüsseln setzt die Schwellen: `black-luma`, `black-peak`, `black-seconds`, `freeze-diff`, `freeze-seconds`, `freeze-clock`, `stall-seconds`, `grace-seconds` und `interval` |
| `--soak-fault ART@START[:SEKUNDEN],...` | Mit `--soak`: einen Fehler einspielen, um die Bildüberwachung zu testen. Arten: `stall` (die Render-Schleife schläft), `black` (die Ausgabetextur wird gelöscht), `freeze` (das Bild wird nicht mehr gezeichnet), `blackout`, `fade` (Master-Pegel runter und rauf) und `still` (die Engine ist angehalten). Die letzten drei sind keine Fehler und dürfen keinen Alarm auslösen |

Mit einem SZENARIO misst der Soak vier Ebenen, statt Looks zu wechseln. Die Szenarien sind `baseline` (vier Ebenen, kein Effekt), `layer-transition` (alle vier Ebenen wechseln alle 2 Sekunden den Clip mit einer Überblendung von 1 Sekunde), `effects`, `effect-blend`, `feedback` und `feedback-time`. Die GRÖSSE ist `540`, `720`, `1080`, `1440`, `2160` oder `4k` oder eine Breite und Höhe. Der Bericht nennt dann die Arbeitszeit und die Grafikzeit eines Bildes als P50, P95 und P99.

Das Ergebnis geht an `--bench-out`. Der Soak selbst scheitert nicht, weil Bilder langsam waren, denn das hängt vom Rechner ab. Ob ein Lauf besteht, beurteilt scripts/release_gate.py. Die Bildüberwachung und ihre Zahlen sind unter [Überwachung von Ausgabe und Speicher](#performance/perf-watch) und in docs/LIVE_RELIABILITY.md erklärt.

> Warnung: `--soak-fault` und `--crash-test` machen absichtlich etwas kaputt. Nutz sie nur auf einem Rechner, auf dem keine Show läuft.

# Was mit welcher Version kam {#versions}

Was die letzten Versionen gebracht haben, jeweils mit der Seite, die es erklärt. Schau hier nach, wenn du nach einer Weile zurückkommst oder wissen willst, ob deine Version etwas schon kann. Jede einzelne Änderung steht im Programm unter Hilfe, Was ist neu. Dazu passen: [Updates](#install/updates-intro), [Zurück auf eine ältere Version](#install/updates-versions).

## 0.133 bis 0.136 {#versions-133}

| Version | Neu | Wo es erklärt ist |
| --- | --- | --- |
| 0.136 | 3D-Material-Presets im Reiter Presets des Browsers | [Glas und eigene Materialien](#creator/creator-glass) |
| 0.135 | Glas, das das Video darunter krümmt, eigene Material-Shader | [Glas und eigene Materialien](#creator/creator-glass) |
| 0.134 | Halbes und doppeltes Tempo für Ableton Link und Sync-Plugins, die Link-Brücke für macOS | [Ableton Link](#sync/ableton-link), [Die Link-Brücke](#sync/link-bridge) |
| 0.133 | Zeitleiste mit Bibliothek, Tonspuren und Inspector | [Spuren und Blöcke](#timeline/timeline-tracks) |
| 0.133 | Mehr Knoten und Werkzeuge im Knoten-Effekt-Editor | [Im Graphen arbeiten](#nodes/nodes-graph) |
| 0.133 | Mehr Formen, Ansichten und Tasten im Clip Creator | [Werkzeuge und Tasten für Objekte](#creator/creator-tools) |
| 0.133 | Fünf weitere offizielle Plugins, Presets für den Stapelkonverter | [Offizielle Plugins](#plugins/official-plugins), [Stapelkonverter](#video/batch-converter) |

## 0.130 bis 0.132 {#versions-130}

| Version | Neu | Wo es erklärt ist |
| --- | --- | --- |
| 0.132 | Laser-Ausgabe für Ether Dream und Helios | [Laser-Ausgabe](#stage/laser) |
| 0.132 | OMT, Stream Deck ohne die Elgato-Software, weitere Tonausgänge | [OMT](#outputs/omt), [Stream Deck](#control/stream-deck), [Weitere Tonausgänge](#video/sound-outputs) |
| 0.131 | 45 Effekte und 24 Clips, Effekt-Racks, Clip-Listen | [Effekt-Racks](#effects/effect-racks), [Clip-Listen](#library/clip-lists) |
| 0.131 | Showplan, Multiview, Check vor der Show, Aktion finden, Sperre, Zeichnen auf der Ausgabe | [Fenster für die Show](#show-tools/show-windows), [Showplan](#show-tools/show-schedule) |
| 0.131 | Gesperrte Zellen, Notizen, gespeicherte Zellen und Spalten, jede Farbe | [Was die Menüs können](#clip-grid/grid-menus) |
| 0.131 | MIDI-Seiten, Gamepads, Twitch-Chat, OSCQuery | [Seiten, Kurven und Gamepads](#control/midi-pages), [Twitch-Chat](#control/twitch-chat) |
| 0.131 | Einfrieren und Helligkeitsgrenze für Ausgaben, Slice-Gruppen, Kuppel | [Weitere Werkzeuge im Ausgabe-Editor](#outputs/output-editor), [Kuppel](#outputs/dome) |
| 0.131 | Neustart nach einem Absturz, Proxy-Kopien, acht Audio-Eingänge | [Nach einem Absturz](#interface/crash-recovery), [Proxy-Kopien](#video/proxy-copies), [Mehr Eingänge und ein Mix](#audio/multi-input) |
| 0.130 | macOS-App, Fehlerbericht | [macOS](#install/macos), [Einen Bericht sammeln](#troubleshooting/trouble-report) |

## 0.126 bis 0.129 {#versions-126}

| Version | Neu | Wo es erklärt ist |
| --- | --- | --- |
| 0.129 | 31 Effekte, 6 Clips, Quellen und Mixer aus Knoten | [Quellen, Mixer, Passes und Sammlungen](#nodes/nodes-sources) |
| 0.129 | Virtuelle Bildschirme, Polygon-Slices, Vorschau-Monitore | [Polygon-Slices und virtuelle Bildschirme](#outputs/polygon-slices), [Monitore](#show-tools/monitors) |
| 0.129 | Aufnahme einer Ausgabe oder einer Seite des Crossfaders, Cue-Ausgang für den Clip-Ton | [Was aufgenommen wird](#recording/record-what), [Weitere Tonausgänge](#video/sound-outputs) |
| 0.128 | 73 Clips, die meisten in 3D, 35 Effekte und zehn Looks | [Die weiteren Effekte](#effects/effects-more), [Werks-Looks](#presets/factory-looks) |
| 0.127 | Shows mit bis zu 16 Ebenen, 32 Spalten und 8 Gruppen | [Größere Raster](#clip-grid/grid-size) |
| 0.127 | Effekte für einzelne Clips, bis zu 32 Effekte in einer Kette, 64 Regler | [Effekte eines einzelnen Clips](#clip-window/clip-effects), [Dashboard](#modulation/dashboard) |
| 0.127 | Rückgängig, Hilfsbild, mehr Masken und Slice-Werkzeuge im Ausgabe-Editor | [Weitere Werkzeuge im Ausgabe-Editor](#outputs/output-editor) |
| 0.126 | Spuren auf der Zeitleiste, Cue-Punkte, Spalten-Autopilot, Animationen auf jedem Regler | [Mehr Kontrolle für große Shows](#show-tools) |

> Tipp: Deine Version steht ganz rechts in der Statusleiste.

# Glossar {#glossary}

Wörter, die VJs, DJs und Lichtleute benutzen, als wüsste sie jeder, jedes in ein oder zwei Sätzen. Ein Klick auf ein Wort öffnet den Abschnitt, der es erklärt.

## Begriffe {#terms}

| Begriff | Bedeutung |
| --- | --- |
| [Ableton Link](#sync/ableton-link) | Hält Tempo und Beat zwischen Programmen in einem Netzwerk im Gleichtakt. Der normale Download nutzt dafür die Link-Brücke. |
| [Alpha](#effects/effect-alpha) | Die Transparenz eines Bildes. Wo sie 0 ist, scheint die Ebene darunter durch. |
| [Art-Net](#stage/artnet) | Schickt DMX-Kanäle über das Netzwerk an eine Lampe, einen Lichtknoten oder ein Pult. |
| [Auto-Wechsel](#decks/auto-cycle) | Geht von selbst durch die benutzten Decks. |
| [Autopilot](#clip-window/clip-autopilot) | Eine Ebene, eine Gruppe oder alle Spalten spielen ohne dich einen Clip nach dem anderen. |
| [Band](#audio/how-it-hears) | Einer der Audiowerte von 0 bis 1, denen Effekte folgen können: Bass, Mitten, Höhen, Pegel oder Kick. |
| [Beat-Clock](#sync/sync-clock) | Die eine Uhr, nach der alles auf dem Beat läuft. Einstellungen, Sync legt fest, woher sie ihr Tempo bekommt. |
| [Bildrate](#performance/perf-why) | Wie viele Bilder pro Sekunde gezeichnet werden. 60 wirkt flüssig. |
| [Bitrate](#stream-to-vrchat) | Wie viele Daten ein Stream pro Sekunde schickt. Zu viel, und er ruckelt, zu wenig, und er wird klötzchenweise. |
| [Blackout](#master/level-blackout) | Macht das fertige Bild sofort schwarz und wieder zurück, auch mit der Taste B. |
| [Bus](#layers/crossfader-mixer) | Bus A oder Bus B, die zwei Seiten, die der Crossfader mischt. |
| [Bypass](#layers/bypass-solo) | Überspringt eine Ebene oder einen Effekt, als wäre er nicht da. Es geht nichts verloren. |
| [Chroma Key](#effects/chroma-key-edge-mask) | Macht eine Farbe durchsichtig, zum Beispiel eine grüne Wand hinter einer Tänzerin. |
| [Clip](#library/library-modes) | Alles, was ein Bild zeichnet und in einer Zelle liegt: ein Video, ein Bild, ein Modell, ein Shader, ein Text, Partikel oder eine Live-Quelle. |
| [Codec](#video/formats) | Die Art, wie ein Video gepackt ist, zum Beispiel H.264 oder HAP. Davon hängt ab, wie viel dein Rechner arbeiten muss. |
| [Community-Paket](#presets/community-packages) | Eine .nyxpack-Datei mit Looks, Shadern, Effekten oder einem Plugin von jemand anderem. |
| [Crossfader](#layers/crossfader-mixer) | Der Fader im Master-Fenster, der Bus A und Bus B mischt. |
| [Cue](#sync/cues) | Eine Aktion, die zu einer festen Zeit auslöst. |
| [Dashboard](#modulation/dashboard) | Ein Fenster mit deinen eigenen Reglern. Ein Regler bewegt bis zu 16 Steuerungen. |
| [Datenordner](#files/data-where) | Der eine Ordner, in dem NyrexVJ alles speichert. |
| [Deck](#decks/sixteen) | Ein vollständiges Raster aus Ebenen und Spalten. Es gibt 16, zum Beispiel eines für jeden DJ. |
| [DMX](#stage/stage-what) | Das Signal, das Bühnenlicht steuert: Kanäle mit Werten von 0 bis 255. |
| [DMX-Streifen](#stage/strip) | Graue Blöcke am Rand des Bildes. Jeder Block trägt einen DMX-Kanal in eine VRChat-Welt. |
| [Drop](#hnode) | Der Moment in einem Track, in dem der Beat mit voller Kraft zurückkommt. |
| [Durchscheinendes Objekt](#models/translucent-objects) | Ein 3D-Objekt, durch das man teilweise hindurchsieht. |
| [DXV](#video/dxv) | Ein Videoformat von Resolume. NyrexVJ macht davon HAP-Kopien, weil es schwer abzuspielen ist. |
| [Ebene](#layers/stack) | Eine Lage des Bildes. Ebene 1 liegt ganz unten, höhere werden darüber gezeichnet. Ein Deck hat bis zu 16. |
| [Effekt](#effects/slots) | Eine Veränderung am Bild eines Clips, einer Ebene, einer Gruppe oder des Masters. |
| [Effektkette](#generators/effect-chains) | Alle Effekte einer Ebene, unter einem Namen gespeichert. |
| [FFGL](#shaders/ffgl-plugins) | Das Format für Effekt-Plugins, das Resolume und andere VJ-Programme benutzen. |
| [FFmpeg](#video/ffmpeg) | Die freien Bibliotheken, die Videodateien abspielen und aufnehmen. |
| [Frame-Lock](#outputs/frame-lock) | Zeigt auf allen Ausgabefenstern fast im selben Moment dasselbe Bild. Das ist Software, kein Genlock. |
| [Gate](#effects/effect-react) | Der Effekt ist nur zu sehen, solange das gewählte Band laut ist. |
| [Genlock](#sync/genlock) | Hardware, die mehrere Bildschirme genau im Gleichschritt hält. NyrexVJ hat das nicht. |
| [Gruppe](#clip-grid/groups-four) | Ebenen, die wie eine wirken, mit eigener Deckkraft, eigenem Mischmodus und eigenen Effekten. |
| [HAP](#video/formats) | Ein Videoformat, das den Prozessor fast nichts kostet. Die sicherste Wahl für eine Show. |
| [HDR und Tone Mapping](#color/color-hdr) | HDR-Videos wirken auf einem normalen Bildschirm flach. Tone Mapping macht daraus ein normales Bild. |
| [HNode](#hnode) | Ein Programm, das Licht in einer VRChat-Welt spielt. NyrexVJ kann ihm schicken, was es braucht. |
| [Hot-Standby](#sync/sync-failover) | Ein zweiter PC, der die Show im Dunkeln mitspielt und übernehmen kann, wenn der erste ausfällt. |
| [ISF](#shaders/isf) | Interactive Shader Format, ein verbreitetes Dateiformat für Shader und Effekte. |
| [Kantenüberblendung](#outputs/blending) | Ein weicher Verlauf, wo sich zwei Projektoren überlappen, damit man keinen hellen Streifen sieht. |
| [Keyframe (Stream)](#stream-to-vrchat) | Ein vollständiges Bild in einem Stream. Ein neuer Zuschauer sieht vorher nichts, schick deshalb alle zwei Sekunden eines. |
| [Keyframe (Zeitleiste)](#timeline/timeline-lanes) | Ein Punkt auf einer Regler-Spur mit einer Zeit und einem Wert. |
| [Kick](#audio/how-it-hears) | Ein kurzer Puls, der auf 1 springt, wenn die Bassdrum schlägt. |
| [Knoten (Node)](#nodes/nodes-what) | Ein Baustein des Knoten-Editors. Verbundene Knoten werden zu einem Effekt. |
| [Komposition](#presets/own-presets) | Alle Decks mit ihren Ebenen, Clips, Effekten und Farben. Ein Preset speichert sie. |
| [LFO](#modulation/lfos) | Eine Bewegung, die sich im Takt wiederholt, zum Beispiel eine langsame Welle. |
| [Lineares Licht](#color/color-linear) | Mischt die Ebenen so, wie sich echtes Licht addiert. Experimentell, am Anfang aus. |
| [LTC](#sync/timecode) | Timecode, der als Ton über einen Audio-Eingang ankommt. |
| [LUT](#color/color-lut) | Eine Tabelle, die jede Farbe in eine andere umrechnet, also ein fertiger Farblook. |
| [Makro](#modulation/macros) | Ein Regler, der viele Werte auf einmal bewegt. |
| [Maske](#outputs/warp-masks) | Eine Form, die einen Teil der Ausgabe verdeckt, zum Beispiel neben einer runden Leinwand. |
| [MIDI-Clock](#sync/midi-clock) | Ein Tempo-Signal über MIDI, zum Beispiel von einem Mischpult oder einer DAW. |
| [Mischmodus](#layers/opacity-blend) | Wie sich eine Ebene mit dem mischt, was darunter liegt, zum Beispiel Addieren oder Aufhellen. |
| [Mixxx](#sync/mixxx) | Ein freies DJ-Programm. Ein kleines Skript darin schickt Tempo und Beat an NyrexVJ. |
| [NDI](#live-sources/ndi-input) | Schickt ein Bild über das Netzwerk von einem Programm oder Rechner zum anderen. |
| [Netzwerk-Sync](#sync/sync-network) | Mehrere PCs folgen einem: Beat, Tempo, Clips und Timecode. |
| [Offline-Render](#recording/record-offline) | Ein Video der Show, das Bild für Bild entsteht, ohne ausgelassene Bilder. |
| [OMT](#outputs/omt) | Ein freier Weg, Video über das Netzwerk zu schicken, als Alternative zu NDI. |
| [Optischer Fluss](#video/video-flow) | Berechnet Bilder zwischen zwei Bildern eines Videos, für flüssige Zeitlupe. |
| [OSC](#control/osc) | Ein Nachrichtenformat zur Fernsteuerung über das Netzwerk. VRChat und viele Tablets sprechen es. |
| [Patch](#vrsl-light) | Die Liste, welche Lampe auf welche DMX-Kanäle hört. |
| [Piano](#clip-window/clip-transport) | Ein Clip spielt nur, solange du die Taste oder die Maus hältst. |
| [Plugin](#plugins/plugin-what) | Eine Erweiterung von dir oder anderen: ein Effekt, eine Quelle oder eine Verbindung zu einem anderen Programm. |
| [Preset](#presets/own-presets) | Ein gespeicherter Look. Ein eigenes Preset enthält alle 16 Decks. |
| [Pro DJ Link](#sync/prodjlink) | Das Netzwerksignal der Player von Pioneer und AlphaTheta. NyrexVJ hört auf Beat und Tempo. |
| [Proxy](#video) | Eine kleinere Kopie eines großen Videos, zum Bauen auf einem schwachen Rechner. |
| [Quantisierung](#clip-grid/quantize) | Hält einen Start bis zum nächsten Beat oder Takt zurück, damit er immer sitzt. |
| [ResoPort](#presets/resoport) | Liest eine Komposition von Resolume (.avc) und baut daraus eine von NyrexVJ. |
| [Route](#outputs/video-routing) | Eine Stelle im Bildweg, die du noch einmal benutzen kannst, zum Beispiel eine Ebene als Clip auf einer anderen. |
| [RTMP](#stream-to-vrchat) | Der Weg, auf dem die meisten Streaming-Dienste dein Video annehmen. Er braucht eine Server-Adresse und einen Stream-Schlüssel. |
| [Rückkopplung (Feedback)](#effects/feedback-effects) | Das letzte Bild wird ins nächste gemischt. So entstehen Spuren, Echos und Tunnel. |
| [sACN](#stage/sacn) | DMX über das Netzwerk wie Art-Net, üblich bei größeren Lichtpulten. |
| [Shader](#shaders) | Ein kleines Programm auf der Grafikkarte, das ein Bild zeichnet oder verändert. |
| [Show-Paket](#presets/show-packages) | Eine .nyxshow-Datei mit deiner Show und jeder Datei, die sie benutzt. |
| [Slice](#outputs/slices) | Ein Teil einer Ausgabe, der einen Teil des Bildes zeigt, zum Beispiel eine von drei LED-Wänden. |
| [Solo](#layers/bypass-solo) | Zeigt nur diese Ebene. |
| [Spalte](#clip-grid/cells) | Eine Zelle pro Ebene, alle untereinander. Ein Klick auf den Kopf oder die Taste 1 bis 8 spielt alle auf einmal. |
| [Spout](#live-sources/spout-input) | Reicht ein Bild auf demselben Windows-Rechner ohne Verzögerung von einem Programm zum anderen. OBS kann das. |
| [SRT und RTSP](#live-sources/network-streams) | Zwei Wege, einen Video-Stream über das Netzwerk zu schicken, SRT auch über eine schlechte Leitung. |
| [StageLinq](#sync/stagelinq) | Das Netzwerksignal von Denon-DJ-Geräten. NyrexVJ listet die Geräte, die es hört. |
| [Steuerziel](#modulation/control-targets) | Etwas, das sich von außen bewegen lässt, etwa `master/level`. MIDI, OSC, Webseite und Zeitleiste benutzen dieselben Namen. |
| [Stream-Schlüssel](#stream-to-vrchat) | Das Geheimnis, mit dem du auf deinen Kanal streamst. Wer es hat, kann als du streamen. |
| [Tap-Tempo](#modulation/tempo-details) | Du tippst die Leertaste im Takt, und NyrexVJ übernimmt das Tempo. |
| [Timecode](#sync/timecode) | Ein Signal, das auf das Bild genau sagt, wo in der Show du bist. Es kommt als LTC oder MTC. |
| [Token](#control/web) | Der Schlüssel zur Web-Oberfläche. Er steht in den Einstellungen. |
| [Übergang](#decks/transitions) | Der Wechsel von einem Deck zum nächsten, zum Beispiel eine Blende oder ein Wischen. |
| [Universum](#stage/channels) | Ein Block aus 512 DMX-Kanälen. |
| [UV-Layout](#world-screens) | Der Plan, welcher Teil des Videos auf welchem Bildschirm einer Welt erscheint. |
| [Venue-Setup](#outputs/venues) | Die gespeicherten Einstellungen aller Ausgaben eines Raums. |
| [VRSL](#vrsl-light) | VR Stage Lighting, Bühnenlicht in VRChat-Welten. Es liest DMX aus einem Teil des Videos. |
| [VSync](#performance/perf-frame) | Wartet auf den Bildschirm, bevor ein neues Bild gezeigt wird, damit das Bild nicht zerreißt. |
| [Warp (Verzerrung)](#outputs/warp-masks) | Verbiegt das Bild, damit es auf eine Wand passt, die nicht gerade ist. |
| [Web-Oberfläche](#control/web) | Eine Steuerseite für dein Handy oder Tablet, im Browser. |
| [Zelle](#clip-grid/cells) | Ein Platz im Raster, auf einer Ebene und in einer Spalte. Darin liegt ein Clip. |
| [Zusammenarbeit](#sync/sync-collab) | Mehrere Leute bearbeiten ein Projekt von ihren eigenen Rechnern aus. |
