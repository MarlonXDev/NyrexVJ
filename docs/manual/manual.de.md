<!-- NyrexVJ-Handbuch, Deutsch. Quelle für das Handbuch-Fenster im Programm und für die Webseite. Regeln: docs/MANUAL.md -->

# Willkommen bei NyrexVJ {#welcome}

## Was NyrexVJ ist {#what-is}

NyrexVJ ist ein Programm für Live-Visuals. Du spielst generative Clips, 3D-Modelle, Videos und eigene Shader auf Layern ab, legst Effekte darüber, lässt alles auf deine Musik reagieren und schickst das fertige Bild an OBS, einen Projektor oder einen Bildschirm. Es ist für VRChat-Events und Partys gemacht und so klein, dass es in einer Sekunde startet: eine Datei, kein Installer, keine Game-Engine.

Wenn du Resolume Arena oder ähnliche Programme kennst, kommt dir die Aufteilung bekannt vor: oben quer das Clip-Raster mit den Deck-Knöpfen und der Transportleiste direkt darunter und darunter eine Reihe mit Ausgabe über Vorschau links, dann den Bereichen Master und Layer, dann Clip und Trigger und rechts dem Browser, in dessen Reiterleiste auch das Audio-Fenster, der Master-Pegel, der Audio-Eingang und die Verbindungen liegen.

## Was du damit machen kannst {#what-you-can-do}

- Clips aus einem Raster mit 8 Spalten und 4 Layern abspielen, dazu 16 Decks mit weichen Übergängen zwischen den Decks.
- Layer, Master und jeden Effektwert auf Bass, Mitten, Höhen, Pegel oder Kick deiner Musik reagieren lassen, oder auf Makros, LFOs und den Beat.
- Mehr als 50 eingebaute Clips und mehr als 70 Effekte nutzen, dazu eigene Shader, Bilder, Videos, glTF-Modelle und 3D-Szenen, die du selbst baust.
- Eigene Effekte aus Nodes bauen, ohne Code zu schreiben.
- Das Bild per Spout an OBS schicken, per NDI an andere Computer, an bis zu vier Ausgabefenster mit Mapping und Kantenüberblendung und in eine Videodatei.
- Die Show mit einem MIDI-Controller, OSC, einer Webseite auf dem Handy oder einem Skript steuern und mit einer Zeitleiste und Timecode automatisieren.
- Bühnenlicht per DMX über Art-Net steuern, dazu ein VRSL-Streifen im Video und VRChat-Avatar-Parameter.

## So benutzt du dieses Handbuch {#how-to-use}

Du liest gerade das Handbuch-Fenster des Programms. Öffne es jederzeit mit `F1` oder über das Menü Hilfe, Handbuch. Links steht die Kapitelliste, rechts der Text. Klick auf ein blau unterstrichenes Wort, um zu einem anderen Kapitel oder Abschnitt zu springen, und geh mit Zurück über dem Text wieder zurück. Das Suchfeld oben in der Liste findet Kapitel, in denen alle eingegebenen Wörter vorkommen, und `Strg+F` setzt den Cursor dorthin.

Derselbe Text steht mit Bildern auf der Webseite. Das Handbuch gibt es auf Deutsch und auf Englisch. Das Programm zeigt die deutsche Fassung, wenn die Sprache Deutsch ist, und für alle anderen Sprachen die englische.

> Tipp: Lies zuerst [Deine erste Show in fünf Minuten](#first-show). Alles danach ist Nachschlagewerk, das du in beliebiger Reihenfolge lesen kannst.

![Das Handbuch-Fenster mit dem Inhalt links und einem Kapitel rechts](manual-window.webp)

## Schreibweisen in diesem Handbuch {#conventions}

Menüpfade stehen als Menü, Eintrag, zum Beispiel heißt Einstellungen, Audio die Seite Audio im Einstellungsfenster. Schaltflächen, Regler und Tabs stehen so, wie sie auf dem Bildschirm erscheinen. Tasten stehen in Code-Schrift, zum Beispiel `Strg+Umschalt+R`. Ein Wert in Code-Schrift ist etwas, das du eintippst, oder ein Dateiname.

Die Hinweise in diesem Handbuch gibt es in drei Arten. Ein Tipp erleichtert die Arbeit, ein Hinweis ergänzt ein Detail, und eine Warnung sagt dir, was dich eine Show kosten kann.

# Installation und erster Start {#install}

## Windows {#windows}

Lade `NyrexVJ.exe` von der Releases-Seite des Projekts auf GitHub herunter. Es ist eine einzelne Datei und braucht keinen Installer: Leg sie in einen beliebigen Ordner und starte sie. Windows SmartScreen warnt eventuell, weil das Programm nicht signiert ist. Wähle Weitere Informationen und dann Trotzdem ausführen.

Das Release enthält außerdem `NyrexVJ-windows-x64.zip` mit dem Programm, den Changelogs und den Readmes sowie `SHA256SUMS.txt`. Vergleiche die Prüfsumme deines Downloads mit der Zeile in dieser Datei, wenn du sicher sein willst, dass die Datei vollständig und unverändert ist.

## Linux {#linux}

Lade `NyrexVJ-linux-x64` herunter und mach die Datei mit `chmod +x NyrexVJ-linux-x64` ausführbar, oder nimm `NyrexVJ-linux-x64.tar.gz`, das das Programm mit den Lizenzen, den Changelogs und einer Liste seiner Bibliotheken enthält. Du brauchst glibc 2.35 oder neuer (Ubuntu 22.04 oder neuer, Debian 12 oder neuer, Fedora oder Arch), eine X11- oder XWayland-Sitzung und einen Grafiktreiber mit OpenGL 3.3.

Audioaufnahme läuft über PulseAudio oder PipeWire, MIDI über ALSA, und Videoclips brauchen die FFmpeg-Bibliotheken. Zum Starten des Programms selbst muss nichts installiert werden.

> Hinweis: Spout, der Weg, das Bild ohne Fensteraufnahme an OBS zu schicken, gibt es nur unter Windows. Nutze unter Linux das Ausgabefenster oder NDI.

## Der erste Start {#first-start}

Beim ersten Start zeigt NyrexVJ das Willkommensfenster mit einem kurzen Schnellstart und der Liste dessen, was neu ist. Dort kannst du die Sprache ändern. Nach jedem Update erscheint das Willkommensfenster wieder mit den Änderungen der neuen Version. Später öffnest du es über Hilfe, Was ist neu. Jede Zeile der Liste beginnt mit ihrer Art in Farbe: **Neu** in Grün, **Änderung** in Gelb, **Entfernt** in Hellrot, **Fix** in Blau und **Hinweis** in Grau; eine Legende über der Liste sagt, was jede bedeutet. Die Update-Hinweise einer neuen Version nutzen dieselben Farben.

NyrexVJ legt beim ersten Start seinen Datenordner an. Darin liegen deine Einstellungen, Presets, deine eigenen Shader und Modelle, Aufnahmen und das Log. [Dateien und der Datenordner](#files) listet alles auf.

Wurde das Programm nicht sauber beendet, lädt der nächste Start die alte Sitzung nicht von selbst. Er fragt, von welchem Autosave du weitermachen willst, bietet eine ungespeicherte Creator-Szene an und zeigt einen Absturzbericht mit dem Ende des Logs, den du einem Fehlerbericht anhängen kannst.

## Updates {#updates-intro}

NyrexVJ prüft beim Start GitHub. Gibt es eine neuere Version, wird sie im Hintergrund geladen und vorbereitet, und oben rechts erscheint eine Karte mit Jetzt neu starten und Später. Später verkleinert die Karte zu einem kleinen Abzeichen, das bis zum Neustart bleibt. Der Download wird nur installiert, wenn seine SHA-256-Summe zu der veröffentlichten passt.

Unter Einstellungen, Updates wählst du den Kanal. Neuester Build folgt jedem Commit auf dem Hauptzweig und Stabile Releases folgt den veröffentlichten Releases. Du kannst auch den automatischen Download abschalten, dann bietet die Karte eine Schaltfläche zum Installieren an. Nach Updates suchen im Hilfe-Menü startet sofort eine Prüfung.

> Warnung: Starte für ein Update nicht mitten in einer Show neu. Die Karte wartet auf dich, und Später gibt es nicht ohne Grund.

# Das Fenster im Überblick {#tour}

## Die Menüleiste {#menu-bar}

Dieses Kapitel benennt jeden Teil des Hauptfensters, damit sich der Rest des Handbuchs darauf beziehen kann. Die Menüleiste oben hat diese Menüs:

| Menü | Was drin ist |
| --- | --- |
| Datei | Neue leere Komposition, Als Preset speichern, Resolume-Komposition importieren (ResoPort)..., Datenordner öffnen, Beenden |
| Bearbeiten | Rückgängig und Wiederherstellen |
| Ansicht | Arbeitsbereiche, Fensteranordnung zurücksetzen, Oberflächengröße, Hoher Kontrast, Tastaturbedienung, Statusleiste zeigen |
| Ausgabe | Ausgabefenster öffnen oder schließen, Vollbild, Ausgänge und Mapping, Aufnahme starten oder beenden, Aufnahme-Einstellungen, Offline-Render ..., Zusammenarbeit ..., Per Spout an OBS senden, Über NDI senden, Video-Routing, Pixel-Mapping..., Bühnen-Simulator..., VRChat-Bühnenwerkzeug... |
| Audio | Audioquelle wählen: Aus, Demo-Signal, Systemaudio, Eingang, und Geräte aktualisieren |
| Zeitleiste | Zeitleiste ausführen, Fenster der Show-Zeitleiste anzeigen, Zeitleiste platzieren (unten andocken, rechts andocken, als frei schwebendes Fenster), Dashboard..., Clip-Ton..., Medienverwaltung..., Ereignis-Automatik..., DJ-Show-Automation..., Abspielen, Pause, Stopp, Handeingriffe freigeben |
| Einstellungen | Öffnet das Einstellungsfenster |
| Creator | Clip Creator öffnen, Neue 3D-Szene, Vorlagen, der Node-Effekt-Editor, Text und Partikel, Effektketten, Shader-Editor |
| Hilfe | Handbuch, Was ist neu, Links, Sprache, Nach Updates suchen |

![Das Hauptfenster von NyrexVJ mit dem Clip-Raster, den Deck-Knöpfen und der Transportleiste oben und Ausgabe, Vorschau, Master und Layer, Clip und Trigger und dem Browser darunter](main-window.webp)

## Die Transportleiste {#transport-bar}

Die zwei Zeilen direkt unter dem Clip-Raster enthalten, was du in jedem Moment brauchst. Die erste Zeile hat die Decks als Reiter mit ihren Namen, das gewählte Deck in der hellen Tönung des Themas, einen Plus-Knopf, der das nächste freie Deck anlegt, und Zurück und Weiter. Ein leeres Deck hat keinen Reiter. Die zweite Zeile hat das BPM-Feld mit Minus, Plus, /2 und x2, Tap und Neu sync, dann Abspielen, Pause und Stopp und die Beat-Anzeige. Abspielen lässt die Tempo-Clock und alle Clip-Bewegung laufen, Pause friert sie ein, und Stopp hält an und beginnt die Beat-Zählung wieder bei 1. Die Beat-Anzeige zeigt den Beat im Takt, einen Strich für jeden Beat des Takts und die Position innerhalb des Beats als Phase. Eine dünne Linie am unteren Rand des Deck-Fensters zeigt, wie weit ein Deck-Übergang ist. Passen die Reiter nicht in die Breite des Fensters, werden sie zu einem Knopf, der das aktive Deck zeigt und die Liste aller 16 Decks öffnet, und in einem sehr schmalen Fenster machen die Knöpfe /2 und x2, Neu sync und die Beat-Anzeige Platz für Abspielen, Pause und Stopp.

![Die Transportleiste mit den Deck-Knöpfen, den Tempo-Reglern, Abspielen, Pause und Stopp und der Beat-Anzeige](transport-bar.webp)

## Das Deck-Fenster {#deck-window}

Das große Fenster oben quer ist das Deck-Fenster. Es enthält das Clip-Raster mit 8 Spalten und 4 Layern und direkt unter dem Raster die Deck-Knöpfe und die Transportleiste. Vor jeder Layer-Zeile steht die Layer-Leiste: ein schmaler Block mit dem Layer-Kürzel (es wird mintgrün, wenn der Layer gewählt ist), dem Mischmodus, den Knöpfen X (stoppt den Clip), B (Bypass) und S (Solo), dem Crossfader-Bus, den Knöpfen für den vorherigen und den nächsten Clip und drei senkrechten Fadern M, A und V. Über den vier Layer-Blöcken sitzt der Composition-Block mit den globalen Fadern. Die Leiste zeigt kein Bild des Layers, so behält das Raster den Platz. Siehe [Die Layer-Leiste neben dem Raster](#clip-grid/layer-row). Die grauen Bänder in den Fenstern (Audio-Reaktivität, Effekte, Grade und die anderen) klappen mit einem Klick zu und auf, und die Reiter jedes Fensters sind mindestens 72 Punkte breit, der Name steht in der Mitte. Alles, was du live spielst, beginnt hier. Siehe [Das Clip-Raster](#clip-grid) und [Decks und Übergänge](#decks).

## Vorschau und Ausgabe {#preview-output}

In der Reihe unter dem Raster findest du links zwei Fenster mit einem Bild, Ausgabe oben und Vorschau unten. Das Fenster Ausgabe zeigt das fertige Bild genau so, wie es NyrexVJ verlässt, mit Größe, Bildrate und Tempo. Das Fenster Vorschau zeigt eine Zelle, die du dir nur angesehen hast: Strg+Klick auf eine Zelle zeigt sie dort, ohne sie abzuspielen, und Jetzt abspielen spielt sie ab. So bereitest du den nächsten Clip vor, während das Publikum etwas anderes sieht.

## Layer, Clip und Master {#layer-clip-master}

Neben den beiden Bildern liegen die Bereiche, die zusammengehören. Master und Layer teilen sich eine Tab-Leiste, Clip und Trigger die nächste. Das Layer-Fenster (in der Oberfläche heißt es Ebene) enthält Deckkraft, Mischmodus, die Audio-Reaktionen und die vier Effekt-Slots des gewählten Layers. Das Clip-Fenster zeigt den Clip der gewählten Zelle und seine Regler. Das Master-Fenster wirkt auf das fertige Bild: Pegel, Blackout, Auflösung, Farbkorrektur, Makros, LFOs und vier Master-Effekte. Sie sind in [Layer und Mischmodi](#layers), [Das Clip-Fenster](#clip-window) und [Das Master-Fenster](#master) beschrieben.

## Das Trigger-Fenster {#trigger-window}

Das Trigger-Fenster ist der zweite Reiter neben Clip. Unter Clip-Start steht die Quantisierung, die bestimmt, wann ein Start passiert. Unter Übergang stehen Typ, Beat-Sync, Länge und Auto-Wechsel. Unter Beat-Raster stehen Schläge pro Takt, Verschieben, Auf Schlag einrasten und Takt beginnt hier. Läuft eine Audioquelle, steht dort unter Tempo auch BPM mit Audio synchronisieren. Siehe [Auf dem Beat starten](#clip-grid/quantize), [Übergänge](#decks/transitions) und [Das Beat-Raster](#modulation/beat-grid).

## Das Audio-Fenster {#audio-window}

Das Audio-Fenster ist ein Reiter in der Reiterleiste des Browsers. Es zeigt das Live-Spektrum, die Anzeigen für Bass, Mitten, Höhen und Pegel, die Beat-Erkennung und die Analyse-Einstellungen. Siehe [Audio und Musik](#audio).

## Der Browser {#browser-window}

Der Browser unten rechts hat zwei eigene Tabs. Presets enthält die Werks-Looks und deine eigenen Looks, und Bibliothek enthält alle Clips, Effekte und Dateien, die du nutzen kannst. Siehe [Presets und Sitzungen](#presets) und [Die Bibliothek](#library).

## Die Reiter neben dem Browser {#bottom-strip}

Die Reiterleiste der rechten Spalte enthält außer dem Browser und dem Audio-Fenster fünf kleine Fenster, die den Zustand auf einen Blick zeigen. Master-Pegel hat den Pegel-Regler, den Pegel in dB und Blackout. Audio-Eingang hat die Quelle, Geräte aktualisieren und eine Pegelanzeige. Netzwerk hat die Schalter für NDI und Spout und den Zustand des Netzwerk-Syncs, mit einem Knopf zu dessen Einstellungen; MIDI zeigt das Gerät, seinen Zustand und die letzte Nachricht; OSC hat den Schalter zum Empfangen und zeigt seinen Zustand und die letzte Nachricht. Es sind Fenster wie alle anderen, du kannst also einen Reiter herausziehen und hinlegen, wohin du willst, zum Beispiel unter die Bilder. Alle Optionen stehen weiterhin unter Einstellungen.

![Die Reiterleiste neben dem Browser mit den Reitern Audio, Browser, Master-Pegel und Audio-Eingang](bottom-strip.webp)

## Die Statusleiste {#status-bar}

Die Leiste unten zeigt die Bildrate, die Prozessor- und Grafikzeit, die Ausgabegröße, das Tempo, das aktuelle Deck und den Zustand des Audios. Während einer Aufnahme zeigt sie außerdem REC mit der Zeit und den verworfenen Bildern. Du kannst sie unter Einstellungen, Aussehen ausblenden.

## Fenster verschieben {#layout}

Alle Fenster lassen sich am Titel ziehen, nebeneinander andocken, als Tabs stapeln oder frei schwebend herausziehen. NyrexVJ merkt sich die Anordnung. Benannte Anordnungen kannst du als Arbeitsbereiche behalten und im Menü Ansicht wechseln. Wenn du ein Fenster verlierst oder die Anordnung durcheinander ist, nutze Ansicht, Fensteranordnung zurücksetzen. Die Zeitleiste öffnest du über Zeitleiste, Fenster der Show-Zeitleiste anzeigen, zuerst als Fenster, das über den anderen schwebt. Zeitleiste, Zeitleiste platzieren dockt sie unten oder rechts am Hauptfenster an oder lässt sie wieder frei schweben. Du kannst sie auch wie jedes andere Fenster am Titel in ein beliebiges Dock ziehen. Die Größe der ganzen Oberfläche, ihr Kontrast und ihre Farben stehen unter Einstellungen, Aussehen; alles ist erklärt unter [Oberfläche, Arbeitsbereiche und Barrierefreiheit](#interface).

# Deine erste Show in fünf Minuten {#first-show}

## Schritt für Schritt {#first-steps}

Diese neun Schritte führen dich vom ersten Start zu einem Bild, das auf deine Musik reagiert und an OBS oder in ein Vollbildfenster geht. Die späteren Kapitel erklären jeden Schritt genauer.

1. Starte NyrexVJ. Ein Look namens Neon Club ist geladen, du siehst also sofort ein Bild.
2. Klick auf eine Zelle im Clip-Raster. Der Clip läuft auf seinem Layer. Mit den Tasten `1` bis `8` startest du ganze Spalten.
3. Öffne unten das Fenster Audio-Eingang. Wähle Systemaudio und such den Ausgang, auf dem deine Musik läuft. Starte dein DJ-Programm oder einen Player und sieh zu, wie sich die Anzeigen für Bass, Mitten, Höhen und Pegel bewegen. Keine Musik zur Hand? Wähle Demo-Signal.
4. Öffne den Tab Bibliothek, wechsel zu Effekte und klick auf einen Effekt. Er wird zum gewählten Layer hinzugefügt. Beweg seine Regler und sieh zu, wie sich das Bild verändert.
5. Öffne das Layer-Fenster. Wähle im Bereich Audio-Reaktivität Bass als Quelle für Skalierung oder Helligkeit und erhöhe die Stärke. Das Bild atmet jetzt mit deiner Kick.
6. Drück ein paar Mal `Leertaste` im Takt deiner Musik. Das ist das Tap-Tempo. Die Clips, die dem Beat folgen, folgen jetzt deinem.
7. Öffne den Tab Presets und klick auf einen anderen Werks-Look. Er wird ins aktuelle Deck geladen. Klick auf einen der Deck-Knöpfe über dem Raster, um in ein anderes Deck zu gleiten.
8. Schick das Bild raus: Unter Windows hakst du im Menü Ausgabe Per Spout an OBS senden an, sonst drückst du `F11` für ein Ausgabefenster im Vollbild.
9. Drück im Tab Presets mit einem Namen auf Speichern, um zu behalten, was du gebaut hast.

## Wie es weitergeht {#first-next}

Wenn du wegen der Musikreaktion gekommen bist, lies [Audio und Musik](#audio) und [Makros, LFOs und das Beat-Raster](#modulation). Für eigene Bilder und Videos lies [Video- und Bild-Clips](#video). Um das Bild auf einen Projektor zu bekommen, lies [Ausgänge, Mapping und OBS](#outputs). Eine Liste aller Tasten steht in [Tastenkürzel und Maus](#shortcuts).

> Tipp: Alles, was du änderst, wird mit der Sitzung gespeichert. Der nächste Start macht dort weiter, wo du aufgehört hast, außer du schaltest das unter Einstellungen, Allgemein ab.

# Das Clip-Raster {#clip-grid}

## Zellen, Zeilen und Spalten {#cells}

Jedes Deck hat ein Raster aus 4 Layern mal 8 Spalten. Eine Zelle enthält einen Clip. Ein Klick auf eine Zelle spielt ihren Clip auf ihrem Layer ab, und der Layer spielt ihn weiter, bis du eine andere Zelle desselben Layers abspielst oder den Layer stoppst. Layer 1 ist der unterste Layer und Layer 4 der oberste, höhere Layer werden also über niedrigere gezeichnet.

Eine Spalte ist ein Satz Zellen, eine pro Layer. Ein Klick auf den Spaltenkopf oder die Taste `1` bis `8` spielt alle Zellen dieser Spalte auf einmal ab. So wechselst du einen ganzen Look mit einer Taste: Bau Looks als Spalten.

![Das Clip-Raster mit vier Layern und acht Spalten](clip-grid.webp)

## Das Raster füllen {#filling}

- Zieh einen Clip aus der Bibliothek auf eine Zelle, oder auf einen Spaltenkopf, um ihn in den gewählten Layer dieser Spalte zu legen.
- Wähl eine Zelle und klick einen Clip in der Bibliothek an. Der Clip kommt in die gewählte Zelle und spielt.
- Klick mit rechts auf eine Zelle und wähle Clip zuweisen, um einen Clip aus einer Liste zu holen.
- Zieh eine Zelle auf eine andere Zelle, um sie zu kopieren.
- Klick mit rechts auf eine Zelle und wähle Zelle leeren, um sie zu leeren.

Eine leere Zelle zeigt einen Hinweis. Zellen zeigen ein kleines Bild ihres Clips. Eine Zelle, die gerade spielt, ist hervorgehoben.

## Abspielen und Vorschau {#playing}

Ein normaler Klick spielt die Zelle ab. Strg+Klick zeigt sie nur im Fenster Vorschau, und Nur Vorschau, nicht abspielen im Zellmenü macht dasselbe. Damit siehst du dir den nächsten Clip an, bevor das Publikum ihn sieht, und drückst dann Jetzt abspielen.

## Viele Zellen auswählen und ändern {#cell-selection}

Umschalt+Klick auf eine Zelle wählt das Rechteck von der zuletzt angeklickten Zelle bis zu dieser aus. Strg+Umschalt+Klick fügt eine einzelne Zelle hinzu oder nimmt sie wieder heraus. Ein normaler Klick oder Strg+Klick geht zurück auf eine Zelle. Gewählte Zellen haben einen blauen Rahmen, und eine Leiste unter dem Raster zeigt, was du mit ihnen tun kannst.

**Verschieben oder kopieren.** Wähle Layer und Spalte für die Zelle oben links der Auswahl und drücke Verschieben oder Kopieren. Die Clips nehmen ihre Schleifen-, Tempo- und Transport-Einstellungen und ihre Clip-Transformation mit. Passen die Zellen nicht ins Raster, ändert sich nichts und die Leiste sagt, warum. Sie sagt auch, wie viele Clips in den Zielzellen ersetzt werden und ob ein laufender Clip stoppt. Das ganze Verschieben ist ein Rückgängig-Schritt.

**Einstellungen für alle gewählten Clips.** Hak eine Einstellung an (Schleifenmodus, Clip-Tempo, Clip-Länge in Beats, Auslösemodus, Startverhalten, Quantisierung, Spalten-Trigger ignorieren), stell den Wert ein und drücke Anwenden. Nur die angehakten Einstellungen ändern sich, leere Zellen werden übersprungen. Haben die Zellen verschiedene Werte, steht in der Leiste Verschiedene Werte. Ein Rückgängig-Schritt nimmt die Änderung zurück.

Folgeaktionen speichern eine Spalte ihres Layers. Ein Verschieben ändert diese Zahlen nicht, prüf sie also nach dem Verschieben von Zellen mit Folgeaktion.

## Die Layer-Leiste neben dem Raster {#layer-row}

Links neben dem Clip-Raster sitzt eine schmale Leiste mit den Reglern jedes Layers, anfangs etwa 144 Pixel breit. Jeder Layer hat einen Block in derselben Zeile wie der Layer im Raster. Ein Bild des Layers gibt es darin nicht, denn das Raster zeigt schon, was läuft.

Ein Block hat von oben nach unten:

- Das Kürzel **L1** bis **L4**. Ein Klick wählt den Layer, das Layer-Fenster arbeitet dann an ihm, und das Kürzel wird mintgrün. Daneben der Mischmodus des Layers.
- Die Knöpfe **X** (stoppt den Clip des Layers), **B** (Bypass, blendet den Layer aus und behält seinen Clip) und **S** (Solo, zeigt nur die Layer mit Solo).
- Den Knopf **A/B** für den Crossfader-Bus: ein Klick geht durch Neutral, A und B. Ein neutraler Layer ignoriert den Crossfader. Dann **<** und **>**, der vorherige und der nächste Clip des Layers in seiner Zeile des Rasters. Spielt auf dem Layer kein Clip, startet **>** den ersten und **<** den letzten Clip. Leere Zellen werden übersprungen, und am Ende der Zeile springt der Schritt ans andere Ende. Die beiden Knöpfe leuchten, solange der Auto Pilot des Layers rückwärts oder vorwärts läuft.
- Drei senkrechte Fader. **M** bewegt Ton und Bild zusammen: er multipliziert die Deckkraft des Layers und die Lautstärke seines Tons, 1,0 ändert nichts. **A** ist die Lautstärke des Tons des Layers, von stumm bis +12 dB, derselbe Fader wie im Audio-Fenster. **V** ist die Deckkraft des Layers. Doppelklick auf einen Fader setzt ihn zurück.

Ein dünner farbiger Rand links am Block zeigt den Zustand: der Layer spielt, er ist im Bypass oder er hat Solo. Fahre über das Kürzel, um Mischmodus, Bus, Auto Pilot und Übergang zu sehen. **Rechtsklick** auf den Block, das Kürzel, einen Knopf oder einen Fader öffnet das Menü des Layers:

- **Clip stoppen**, **Vorheriger Clip** und **Nächster Clip**.
- **Crossfader-Bus** (Neutral, A, B).
- **Auto Pilot** (Aus, Nächster, Vorheriger, Zufall). Es ist der Layer-Autopilot des Clip-Fensters, siehe [Follow-Aktionen und Transport](#clip-window/clip-transport).
- **Übergang**: Aus oder einer der Übergangstypen (dieselbe Liste wie bei den Deck-Übergängen) und ein Regler für die Dauer von 0 bis 10 Sekunden. Wählst du einen Typ bei Dauer 0, wird 1 Sekunde gesetzt. Bei 0 wechselt der Clip sofort, wie bisher. Bei einer Dauer über 0 blendet das alte Bild des Layers mit dem gewählten Typ ins neue. Während der Überblendung hält der Layer zwei zusätzliche Bilder und gibt sie nach 300 Bildern Ruhe wieder frei. Ein Deck-Wechsel behält seinen eigenen Übergang, siehe [Decks und Übergänge](#decks).
- **MIDI lernen** für die drei Fader, Stopp, Bypass, Solo, vorherigen und nächsten Clip, die beiden Busse, die drei Auto-Pilot-Arten und die Übergangsdauer. Der nächste Regler oder die nächste Taste, die du bewegst, wird zugewiesen.
- **Fader und Übergang zurücksetzen** setzt M, A und V und den Übergang zurück.
- Darunter das gewohnte Layer-Menü des Rasters.

### Der Composition-Block {#composition-strip}

Der Block über den Layern trägt das Kürzel **Komp** und enthält die Regler der ganzen Komposition: einen Regler für den **Crossfader** zwischen Bus A und Bus B und darunter die Knöpfe A, - (Mitte) und B, den Knopf **X** (stoppt alle Clips), den Knopf **B** (alles umgehen: schwärzt den Ausgang und lässt jeden Clip weiterlaufen), den Knopf **T** (die Übergangseinstellungen zwischen Decks: Typ, Beat-Sync, Schläge oder Sekunden) und die Fader **M**, **A** und **V**. M skaliert die Deckkraft jedes Layers und die Lautstärke des ganzen Tons, A ist der Master-Pegel des Tons und V der Master-Pegel des Bilds. Rechtsklick auf das Kürzel oder einen Knopf öffnet ein Menü mit Alle Clips stoppen, Alles umgehen, Crossfader, Übergang, MIDI lernen und Fader zurücksetzen.

### Größe, Breite und Speichern {#layer-strip-settings}

Der Kopf der Leiste zeigt den Namen des Arbeits-Decks, einen kleinen Knopf, der die Leiste schmal macht (es bleiben nur das Kürzel, X, B, S und ein dünner Deckkraft-Balken, 58 Pixel), und einen Knopf mit drei Punkten. Sein Menü hat Schmale Leiste, Kompositionszeile zeigen, die Breite (100 bis 240 Pixel), die Größe (80 bis 125 Prozent) und Ebenenleiste zurücksetzen. Die Einstellungen der Leiste gehören zum Arbeitsbereich: sie werden mit dem Layout gespeichert und kommen mit ihm zurück, und ein Arbeitsbereich aus der Zeit vor der Leiste lädt mit der Standardleiste. Die Fader, der Bus, der Auto Pilot und der Übergang gehören zur Komposition: sie stehen in Presets, Decks und Shows, und eine ältere Datei lädt mit M auf 1,0 und ohne Layer-Übergang.

Jeder Regler hat eine ID, so erreichen ihn MIDI, OSC, die Weboberfläche, die REST-API, die Timeline und der Ereignisgraph: `layer/N/mix`, `layer/N/opacity`, `sound/layer/N/level`, `layer/N/bus-a`, `layer/N/bus-b`, `layer/N/previous`, `layer/N/next`, `layer/N/autopilot-next`, `layer/N/autopilot-previous`, `layer/N/autopilot-random`, `layer/N/transition-time`, `master/mix`, `master/level`, `sound/master/level`, `master/stop` und die Crossfader-Ziele aus [Busse, Gruppen und der Crossfader](#layers/crossfader-mixer).

> Tipp: Mit Rechtsklick auf einen Regler setzt du ihn auf seinen Standardwert zurück. Das geht bei den meisten Reglern im Programm. Die Felder Minus und Plus links vom Balken ändern den Wert um ein Prozent des Bereichs (ganze Zahlen um eins) und wiederholen sich, solange du sie hältst; `Strg` und Klick auf den Balken tippt einen Wert ein.

## Auf den Takt starten {#quantize}

Das Menü Quantisierung im Trigger-Fenster bestimmt, wann ein Start passiert. Aus startet alles sofort, wie bisher. Beat, Takt, 2 Takte und 4 Takte halten einen Start bis zum nächsten Beat, Takt, zweiten oder vierten Takt der Beat-Uhr zurück, sodass ein Clip oder eine ganze Spalte genau auf dem Raster einsetzt, auch wenn du ein bisschen zu früh oder zu spät drückst.

Es gilt für jeden Weg, etwas zu starten: Klick auf eine Zelle oder einen Spaltenkopf, die Tasten `1` bis `8`, einen Deck-Knopf, MIDI, OSC, die Weboberfläche, Cues und die Zeitleiste. Jetzt abspielen im Vorschaufenster, einen Clip aus der Bibliothek in eine Zelle legen und der Start von der Befehlszeile bleiben sofort, weil du dort den Clip ausdrücklich jetzt wolltest. Ein kleiner Zähler neben dem Menü zeigt, wie viele Starts warten. Startest du denselben Layer oder dieselbe Spalte vor dem Beat zweimal, zählt nur der letzte.

Geht die Beat-Uhr verloren oder ist die Show pausiert, wartet nichts auf einen Beat, der nicht kommt: Starts passieren sofort, und die Uhr rastet von selbst wieder ein, wenn der Beat zurückkehrt. Höchstens 32 Starts können warten, der 33. startet sofort. Die Einstellung wird mit deinen anderen Einstellungen gespeichert.

> Tipp: Nimm Takt, solange du mit einem Controller spielst, und Aus beim Proben. Du kannst sie jederzeit mit der Maus umschalten, ein Neustart ist nicht nötig.

# Decks und Übergänge {#decks}

## Sechzehn Decks {#sixteen}

Die Reihe mit 16 Knöpfen über dem Clip-Raster wechselt die Decks. Jedes Deck ist ein vollständiger Satz: vier Layer, acht Spalten, Effekte, Farben. Das Deck, auf dem du bist, ist orange, leere Decks sind abgedunkelt und starten leer, wenn du sie anklickst. Ein neues Deck übernimmt mit einem Übergang statt mit einem harten Schnitt.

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

Wähl den Übergang und seine Länge im Trigger-Fenster. Stell die Länge in Sekunden ein, oder hak Beat-Sync an, um in Beats zu zählen, damit der Wechsel dem Tempo folgt. Wenn du mitten in einem Übergang noch einmal wechselst, friert NyrexVJ das Bild ein, das du gerade siehst, und blendet von dort aus über, es gibt also nie einen Sprung.

## Eigene Übergänge {#custom-transitions}

Eine Shader-Datei mit der Zeile `#pragma nyrexvj transition` ist ein eigener Übergang, ebenso eine ISF-Datei mit den Eingängen `startImage` und `endImage`. Leg sie in den Shader-Ordner (siehe [Eigene Shader](#shaders)), dann erscheint sie in der Übergangsliste, in der Transportleiste und im Trigger-Fenster, unter Deine Übergänge. Wähl sie wie einen eingebauten. Die 15 eingebauten Übergänge bleiben genau, wie sie waren.

Ein Übergang lässt sich auch ohne Code aus Nodes bauen, siehe [Übergänge aus Nodes](#nodes/nodes-transitions).

In der Datei ist `colFrom(vUv)` das Bild des ausgehenden Decks, `colTo(vUv)` das Bild des eingehenden Decks und `uProgress` läuft von 0 bis 1, solange der Übergang geht. Die `param`-Zeilen der Datei werden zu Reglern unter Shader-Regler im Trigger-Fenster, ihre Werte werden mit den Deck-Einstellungen gespeichert. Das Trigger-Fenster zeigt die Regler und die Vorschau.

![Das Trigger-Fenster mit einem eigenen Übergang, seinen Reglern und der Vorschau](trigger-window.webp)

Unter den Reglern stehen eine Vorschau mit einem Fortschritts-Regler (sie zeigt zwei Beispielbilder, nicht deine Show), der Knopf Beispiel-Übergang erstellen, der eine kleine funktionierende Datei in den Shader-Ordner schreibt, und Im Shader-Editor bearbeiten.

Ist die Datei gelöscht, hat einen Fehler oder lässt sich nicht kompilieren, benutzt der Deck-Wechsel den eingebauten Übergang, der daneben gewählt ist, das Trigger-Fenster sagt in Rot, warum, und die Show läuft weiter. Du reparierst die Datei, und der nächste Wechsel benutzt sie. Was die Datei benutzen kann und was nicht, steht im Dokument docs/SHADERS.md des Projekts, im Abschnitt Your own transitions.

## Auto-Wechsel {#auto-cycle}

Hak Auto-Wechsel an und wähl eine Anzahl Beats von 4 bis 128. NyrexVJ geht dann von selbst durch die benutzten Decks und wechselt in diesem Abstand. Das ist gut für die ruhige Stunde einer Party, wenn du die Regler jemand anderem überlassen willst.

## Mit Decks arbeiten {#deck-menu}

Klick mit rechts auf einen Deck-Knopf. Du kannst das Deck umbenennen, das aktuelle Deck hineinkopieren, es mit einem Werks-Look füllen, leeren oder entfernen. Im Tab Presets lädt ein Klick auf einen Werks-Look ihn ins aktuelle Deck, und die Schaltfläche Decks mit Werks-Looks füllen legt 16 Looks auf einen Schlag in die 16 Decks. Bild auf und Bild ab springen zum vorherigen und nächsten benutzten Deck, und `Strg+1` bis `Strg+8` sowie `Strg+Umschalt+1` bis `Strg+Umschalt+8` springen zu den Decks 1 bis 16.

Decks werden mit einem Preset und mit der Sitzung gespeichert. [Presets und Sitzungen](#presets) erklärt, was genau abgelegt wird.

# Layer und Mischmodi {#layers}

## Der Layer-Stapel {#stack}

Ein Deck hat vier Layer. NyrexVJ zeichnet Layer 1 zuerst und jeden höheren Layer darüber. Jeder Layer hat seinen eigenen Clip, Deckkraft, Mischmodus, Geschwindigkeit, Skalierung, Farben, Farbkorrektur, Audio-Reaktionen und vier Effekt-Slots. Die Effekte eines Layers verändern nur diesen Layer, die Master-Effekte verändern alles.

Klick auf den Layer-Namen im Raster oder auf eine der Zahlen oben im Layer-Fenster, um einen Layer zu wählen. Die Fenster Layer, Clip und Master zeigen dann seine Einstellungen.

## Deckkraft und Mischmodus {#opacity-blend}

Deckkraft blendet den Layer von unsichtbar bis voll sichtbar ein. Ein Layer mit Deckkraft null wird gar nicht gezeichnet, ein verborgener Layer kostet also nichts. Der Mischmodus bestimmt, wie sich der Layer mit dem Bild darunter mischt. Das sind die 14 Modi:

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

> Tipp: Schwarz zählt bei Add und Screen als nichts. Ein heller Clip auf schwarzem Hintergrund zeigt mit Add nur seine hellen Teile, und genau das willst du bei den meisten Neon-Looks.

## Bypass, Solo und Stopp {#bypass-solo}

Bypass überspringt einen Layer, als wäre er nicht da, samt allen Effekten. Solo zeigt nur den Layer mit Solo. Stopp nimmt den laufenden Clip vom Layer. Alle drei findest du in der Zeile des Rasters und im Layer-Fenster, und auch per OSC und MIDI.

## Busse, Gruppen und der Crossfader {#crossfader-mixer}

Normalerweise liegen alle Ebenen in einem Stapel und du siehst alle. Wenn du zwei Seiten gegeneinander spielen willst, legst du Ebenen auf einen Bus. Wenn du mehrere Ebenen wie eine behandeln willst, legst du sie in eine Gruppe. Solange du das nicht benutzt, ändert sich nichts.

- **Bus.** Im Ebenen-Fenster legt Bus die gewählte Ebene auf Neutral (Voreinstellung), Bus A oder Bus B. Der Crossfader im Master-Fenster, Abschnitt Mixer, mischt A und B. Ganz links ist nur A zu sehen, ganz rechts nur B. Ebenen auf Neutral bleiben vom Crossfader unberührt und liegen über der Mischung, zum Beispiel ein Logo. Mit Neutrale Ebenen unter A und B liegen sie stattdessen darunter.
- **Verlauf.** Linear hält die Summe gleich. Konstante Leistung vermeidet den Einbruch in der Mitte, wenn A und B verschiedene Bilder sind. Beide in der Mitte zeigt beide Seiten voll, wenn der Fader in der Mitte steht. Harter Schnitt springt in der Mitte von A auf B.
- **Gruppe.** Im Ebenen-Fenster legt Gruppe die Ebene in Gruppe 1 oder Gruppe 2. Im Master-Fenster, Abschnitt Gruppen, hat jede Gruppe einen Bus, eine Deckkraft, einen Mischmodus, einen Bypass-Schalter und vier eigene Effekt-Plätze. Die Effekte wirken auf die Ebenen der Gruppe zusammen, nicht auf die Ebenen außerhalb. Eine Ebene in einer Gruppe nimmt den Bus der Gruppe. Eine Gruppe wird dort gezeichnet, wo ihre erste Ebene liegt.
- **Monitor.** Im Abschnitt Mixer zeigt der Haken Monitor kleine Bilder von A, B und der Mischung. Sie werden nur gezeichnet, solange der Haken gesetzt ist und die Mischung in Benutzung ist.
- **MIDI und OSC.** Die Ziele Crossfader, Crossfader auf A und Crossfader auf B stehen wie alle anderen Ziele in der Liste unter Einstellungen, Steuerung.

Ein Mischmodus wirkt innerhalb des Busses oder der Gruppe der Ebene. Lege eine Ebene mit Multiplizieren in denselben Bus wie die Ebenen, auf die sie wirken soll. Der Crossfader ändert den Deck-Übergang nicht: Ein Deck blendet weiter wie bisher in das nächste über, und während das läuft, gelten die Busse und Gruppen beider Decks. Position und Verlauf sind in jedem Deck gleich, die Gruppen gehören zum Deck.

## Bilder verschieben, skalieren und drehen {#transform}

Jeder Clip, jede Ebene, jede Gruppe und der Master lassen sich verschieben, skalieren und drehen. Solange du das nicht benutzt, ändert sich nichts.

- **Wo.** Im Clip-Fenster verschiebt Clip-Transformation den Clip der gewählten Zelle. Im Ebenen-Fenster verschiebt Transformation die ganze Ebene nach ihrem Clip, und im Master-Fenster tun Transformation und der Abschnitt Transformation jeder Gruppe dasselbe für den Master und für eine Gruppe. Die Werte sind Position X und Y (ein Anteil des Bildes, positives Y bewegt nach oben), Skalierung, Drehung und der Anker, der Punkt, um den sich das Bild dreht und skaliert. Ein Rechtsklick auf einen Regler setzt ihn zurück.
- **Reihenfolge.** Zuerst kommt die Clip-Transformation, dann die Ebenen-Transformation, dann die Effekte der Ebene. Eine Gruppe und der Master machen es genauso vor ihren eigenen Effekten.
- **Transformation als Effekt.** Wähle Transform in einem beliebigen Effekt-Platz, um das Bild an dieser Stelle der Kette zu bewegen, zum Beispiel vor einem Feedback-Effekt oder nach einem Farb-Effekt.
- **Anpassung.** In der Clip-Transformation bestimmt Anpassung, wie ein Bild, ein Video oder ein Eingang in den Ausgang passt: Einpassen zeigt das ganze Bild, Füllen deckt alles ab und schneidet zu, Strecken ignoriert die Proportionen und Originalgröße zeigt die Pixel eins zu eins. Ein Shader-Clip wird in der Größe des Ausgangs gezeichnet, deshalb sehen die vier Modi bei ihm gleich aus.
- **Gizmo.** Im Vorschau-Fenster schaltet das Feld neben der Beschriftung ein Gizmo für den Clip oder die Ebene ein. Ziehe im Rahmen zum Verschieben, an einer Ecke zum Skalieren, am runden Griff zum Drehen (Umschalt rastet auf 15 Grad ein), am grünen Kreis zum Verschieben des Ankers, und ein Doppelklick setzt zurück.
- **Slice Transform.** Wähle Slice Transform in einem Effekt-Platz und such eine Slice eines Ausgangs aus. Das Bild an dieser Stelle der Kette wird mit der Anpassung des Effekts in die Slice gesetzt und von der Maske der Slice zugeschnitten. Der Effekt findet die Slice über eine Nummer, die sich nie ändert, er funktioniert also weiter, wenn du Slices verschiebst, umbenennst oder umsortierst, und das Bild folgt, wenn du die Slice verschiebst. Wird die Slice gelöscht, zeigt der Effekt eine Warnung und das Bild läuft unverändert durch.
- **Smooth Transform.** Wähle Smooth Transform in einem Effekt-Platz, um das Bild wie mit Transform zu verschieben, zu skalieren und zu drehen, aber mit Verzögerung: das Bild gleitet zu neuen Werten, statt zu springen. Gleiten ist die Zeit, die das Bild für den halben Weg zu den Werten darunter braucht (0 folgt sofort, 1 sind vier Sekunden; der Regler ist eine Kurve, kurze Zeiten lassen sich also leicht einstellen). Es zählt echte Sekunden, ein Gleiten sieht also bei 30, 60 oder 144 Bildern pro Sekunde gleich aus, es bleibt stehen, solange die Show pausiert, und es springt sofort auf die Werte, wenn der Effekt wieder eingeschaltet wird, nach Rückkopplung zurücksetzen oder wenn der Platz einige Bilder nicht benutzt wurde. Position und Drehung bewegen sich geradlinig, die Skalierung wächst oder schrumpft in gleichen Verhältnissen. Anker und Anpassung werden nicht geglättet. Die Werte selbst stellst du weiterhin von Hand ein: es gibt dafür keine MIDI- oder OSC-Ziele.

Jede Transformation, die nicht neutral ist, kostet einen weiteren Bilddurchlauf, etwa so viel wie ein einfacher Effekt. Starke Verkleinerungen können rau aussehen, weil keine kleineren Kopien des Bildes erzeugt werden. Für diese Werte gibt es keine MIDI- oder OSC-Ziele und keine Reaktion auf Ton.

## Auf Musik reagieren {#layer-mods}

Das Layer-Fenster hat unter Audio-Reaktivität zwei Modulations-Slots. Ein Slot nimmt eine Quelle (ein Frequenzband der Musik, ein Makro, einen LFO, den Beat), ein Ziel (Deckkraft, Skalierung, Geschwindigkeit, Farbton, Helligkeit oder Sättigung) und eine Stärke. [Audio und Musik](#audio) und [Makros, LFOs und das Beat-Raster](#modulation) erklären die Quellen.

# Das Clip-Fenster {#clip-window}

## Der gewählte Clip {#selected-clip}

Das Clip-Fenster zeigt den Clip der gewählten Zelle. Ist die Zelle leer, aber der Layer spielt etwas, zeigt es, was der Layer spielt. Oben siehst du ein Bild des Clips, seinen Namen und seine Art: Video, Bild, Shader-Datei, 3D-Modell, 3D-Szene, Spout-Eingang, NDI-Eingang, Kamera oder Plugin-Quelle. Ist kein Clip gewählt, bittet dich das Fenster, einen im Deck zu wählen oder einen Clip in der Bibliothek anzuklicken.

![Das Clip-Fenster mit Geschwindigkeit, Skalierung, Farben und Farbkorrektur](clip-window.webp)

## Folgeaktionen und Transport {#clip-transport}

Unter Transport legt das Clip-Fenster fest, wie der gewählte Clip gestartet wird und was danach passiert.

- **Auslösemodus.** Normal startet den Clip bei jedem Klick. Umschalter stoppt ihn mit dem nächsten Klick auf denselben Clip. Piano spielt ihn nur, solange du das Pad, die Taste oder die Maustaste hältst; ein MIDI Note Off oder ein OSC-Wert unter 0,5 zählt als Loslassen. Die Weboberfläche und Cues starten einen Clip nur.
- **Startverhalten.** Neustart spielt den Clip bei jedem Trigger ab dem In-Punkt. Fortsetzen lässt einen Clip in Ruhe, der schon auf dem Layer läuft.
- **Quantisierung.** Wie im Deck nimmt das Raster aus der Werkzeugleiste. Wähle ein anderes Raster, dann wartet nur dieser Clip darauf, oder Aus, damit er sofort startet, auch wenn das Deck auf den Takt wartet.
- **Spalten-Trigger ignorieren.** Der Clip bleibt bei einem Spalten-Trigger draußen. Ein Klick auf den Clip selbst startet ihn trotzdem.

Unter Folgeaktion legst du fest, was der Layer als Nächstes spielt und wann. Danach spielen bietet Wie die Ebene, Nichts tun, Nächster Clip, Vorheriger Clip, Zufälliger Clip, Erster Clip, Letzter Clip und Clip-Nummer. Nach legt die Zeit fest: das Ende des Clips, eine Anzahl Beats oder eine Anzahl Clip-Frames, und Wiederholungen wiederholt sie bis zu 64 Mal. Leere Zellen werden übersprungen. Ein Ende gibt es nur bei Videoclips, weil andere Clips nie fertig werden.

Der Ebenen-Autopilot bietet dieselbe Liste mit Aus statt Wie die Ebene und Nichts tun und gilt für jeden Clip des Layers, dessen Folgeaktion auf Wie die Ebene steht. Ein Start von Hand, das Leeren des Layers oder der Wechsel des Decks starten die Zeit neu. Der Zufallswert wird im Preset gespeichert, derselbe Wert ergibt also nach demselben Start dieselbe Reihenfolge. Transport zurücksetzen setzt den Clip auf die Standardwerte zurück.

## Look und Farbe {#look}

Der Bereich Look hat Geschwindigkeit und Skalierung. Geschwindigkeit reicht vom 0,1- bis zum 4-Fachen und ändert, wie schnell sich der Clip bewegt, Skalierung zoomt den Clip vom 0,25- bis zum 4-Fachen. Beide gehören zum Layer, sie bleiben also erhalten, wenn du den Clip auf diesem Layer wechselst.

Der Bereich Farbe hat zwei Farben, A und B, eine Schaltfläche Tauschen, einen Schalter Regenbogen und eine Palette-Liste. Generative Clips nutzen diese beiden Farben, ein Klick auf eine Palette färbt also einen ganzen Look um. Unter Farbkorrektur findest du Farbton, Sättigung, Helligkeit und Kontrast für den Layer, daneben Farbkorrektur zurücksetzen.

## Regler besonderer Clips {#special-controls}

Manche Clips bringen eigene Regler ins Clip-Fenster mit.

- Videoclips zeigen die Wiedergabe-Regler aus [Video- und Bild-Clips](#video).
- Shader-Dateien zeigen ihre Fehlermeldungen und ihre eigenen Regler, siehe [Deine eigenen Shader](#shaders).
- 3D-Modelle und -Szenen zeigen ihren Ladezustand und Angaben zum Modell, siehe [3D-Modelle](#models).
- Spout-, NDI- und Kamera-Clips zeigen die Quellenwahl und den Verbindungszustand, siehe [Live-Quellen: Spout, NDI und Kameras](#live-sources).
- Plugin-Quellen zeigen die Parameter des Plugins, siehe [Plugins](#plugins).

# Effekte {#effects}

## Effekt-Slots {#slots}

Jeder Layer hat vier Effekt-Slots, und der Master auch. Die Effekte laufen von Slot 1 bis Slot 4, die Reihenfolge ist also wichtig: Ein Blur vor einer Farbänderung sieht anders aus als eine Farbänderung vor einem Blur. Die Effekte eines Layers verändern nur diesen Layer, die Effekte des Masters verändern das fertige Bild.

Jeder Slot ist wie bei Resolume ein farbiges Band mit einem kleinen Dreieck, der Liste zur Wahl des Effekts (tipp in die Liste, um zu suchen), dem Knopf B und dem Knopf X. Das Dreieck klappt den Slot zu und auf, B überbrückt den Effekt (der Knopf leuchtet und die Regler werden grau) und X leert den Slot. Unter dem Band stehen bis zu vier Regler und eine Zeile für die Musikreaktion. Bei eingeschaltetem hohen Kontrast tritt das alte Häkchen an die Stelle von B und X. Ein Regler, den du bewegt hast, geht mit Rechtsklick auf seinen Standardwert zurück. Effekte, die dreidimensional zeichnen, tragen in der Liste die Markierung [3D].

Unter den Reglern eines Effekts stehen **Deckkraft** und **Mischen**. Deckkraft sagt, wie viel vom Effekt über dem Bild davor zu sehen ist: bei 0 ändert der Effekt nichts, bei 1 ist er voll zu sehen. Mischen sagt, wie der Effekt über dieses Bild gelegt wird, bevor die Deckkraft wirkt. Normal zeigt nur den Effekt, Add hellt das Bild damit auf, Multiply dunkelt ab, Difference zeigt, wo die beiden sich unterscheiden, und so weiter: es ist dieselbe Liste mit 14 Modi wie beim Mischmodus eines Layers. Ein Rechtsklick auf Deckkraft setzt sie auf 1 zurück. Die Deckkraft lässt sich wie ein Regler über MIDI, OSC und die API als `fx/N/opacity` spielen, N ist der Slot. Die drei Transform-Effekte haben keins von beiden, und ein Effekt im Gate-Modus zeigt so viel, wie Musik und Deckkraft zusammen erlauben. Alte Projekte öffnen sich wie bisher, denn jeder Effekt beginnt mit Deckkraft 1 und Normal.

## Effekte hinzufügen {#adding-effects}

- Öffne die Bibliothek, wechsel zu Effekte und klick einen Effekt an: Er kommt in den ersten freien Slot des gewählten Layers. Sind alle vier Slots belegt, sagt dir NyrexVJ das.
- Zieh einen Effekt aus der Bibliothek auf einen Slot, um ihn genau dort abzulegen.
- Klick mit rechts auf einen Effekt in der Bibliothek, um ihn zu einem gewählten Layer oder zum Master hinzuzufügen.
- Wähl einen Effekt aus der Liste im Slot selbst.

![Der Tab Bibliothek in der Ansicht Effekte](effects-library.webp)

## Auf die Musik reagieren {#effect-react}

Unter den Reglern eines Slots findest du eine Band-Liste, einen Modus und ein Ziel. Wähl Bass, Mitten, Höhen, Pegel oder Kick (oder ein Makro, einen LFO, Beat oder Bar) als Band. Dann bestimmst du, wie es wirkt:

- **Parameter** bewegt einen Wert des Effekts, den du als Ziel wählst, um die eingestellte Stärke.
- **Gate** zeigt den Effekt nur, solange das Band laut ist, und blendet ihn in der Stille aus. Der eingestellte Wert bestimmt, wie empfindlich das Gate ist.

Mit Gate baust du schnell ein Stroboskop oder einen Glitch, der nur auf den Beat trifft.

> Tipp: Leg einen langsamen LFO auf einen Parameter und Kick auf einen zweiten Effekt. Das Bild hat dann eine ruhige Bewegung und einen Puls zugleich.

## Glas-Effekte {#glass-effects}

Zwei Effekte lassen das Bild aussehen, als sähe man es durch Glas. **Prism Glass** bricht das Bild in Prismenfacetten: Facetten bestimmt, wie viele es sind, Brechung, wie weit jede Facette das Bild ablenkt, Streuung, wie stark sich die Farben an der Kante trennen, und Glanz, wie hell die Kanten sind und wie stark sie im Beat aufblitzen. **Frosted Glass** verwischt das Bild wie Milchglas: Frost bestimmt die Unschärfe, Körnung fügt feine Körnung hinzu, Milchigkeit hellt das Bild auf und verschleiert es, und Beat-Puls lässt die Unschärfe mit jedem Beat anschwellen. Beide haben vier Regler von 0 bis 1 und stehen in der Bibliothek unter Effekte.

## Rückkopplungs-Effekte {#feedback-effects}

Ein Rückkopplungs-Effekt merkt sich das Bild, das er einen Moment vorher gemacht hat, und mischt es in das nächste. So entstehen Schweife, Echos und Tunnel. **Trails** und **Hue Feedback** arbeiten schon immer so. Vier weitere Effekte sind neu, alle in der Bibliothek unter Effekte, alle mit vier Reglern von 0 bis 1:

- **Time Echo** lässt von allem, was sich bewegt hat, eine verblassende Kopie zurück. Halbwertszeit ist die Zeit, in der die Kopie auf die Hälfte verblasst (von 0,04 bis 3 Sekunden), Abstand und Winkel schieben die Kopie von ihrem Platz weg, und Weichheit verwischt sie ein wenig.
- **Motion Smear** mischt das Bild langsam zum neuen hin, sodass schnelle Bewegung verschmiert. Verschmieren ist die Halbwertszeit (0,01 bis 1,2 Sekunden), Schieben und Winkel bewegen das alte Bild zur Seite, und Detail lässt mehr vom scharfen Bild durch.
- **Feedback Transform** macht einen Tunnel. Halbwertszeit geht von 0,05 bis 4 Sekunden, Zoom lässt die Schweife über der Mitte wachsen und darunter schrumpfen, Drehen dreht sie, und Drift schiebt sie in eine Richtung, die sich langsam dreht. Ein Kick gibt einen kleinen Zoom dazu.
- **Accumulate** sammelt Licht über die Zeit. Belichtung ist das Zeitfenster (0,1 bis 10 Sekunden), Modus wählt die Art (das untere Drittel mittelt, das mittlere hält das Hellste, das obere belichtet: es baut sich wie eine lange Belichtung auf und kann Weiß erreichen), Verstärkung macht das Bild heller, bevor es gesammelt wird, und Kick-Leeren lässt einen Kick das Gesammelte wegwischen.

Die Halbwertszeiten sind echte Sekunden. Sie werden aus der Zeit zwischen zwei Bildern gerechnet, ein Schweif hält also bei 30, 60 oder 144 Bildern pro Sekunde gleich lang und bleibt stehen, solange die Show pausiert. Die alten Effekte Trails und Hue Feedback sind nicht verändert, solange unter Einstellungen, Leistung, Rückkopplung nicht **Trails und Hue Feedback verblassen nach Zeit** eingeschaltet ist (standardmäßig aus); dann verblassen auch sie nach echten Sekunden. Weil die Rückkopplungsbilder 8 Bit Farbe halten, kann ein langsames Trails ein paar Stufen über Schwarz stehen bleiben und ein schwaches Grau hinterlassen; die neuen Effekte runden zufällig, damit sie ganz bis Schwarz verblassen.

Zwei Grenzen des Verblassens nach Zeit sollte man kennen. Ein Bild, das länger als 0,1 Sekunden dauert, zählt in diesen Effekten als 0,1 Sekunden, nach einem Ruckler von einer Viertel oder halben Sekunde bleibt ein Schweif also heller, als die Uhr sagt (ein gemessenes Beispiel: eine Sekunde nach dem Schnitt auf Schwarz steht ein Schweif, der bei 102 von 255 sein sollte, nach einem Bild von einer halben Sekunde bei 135). Und bei 60 Bildern pro Sekunde und darunter bleiben Trails und Hue Feedback mit dem Verblassen nach Zeit bei einem schwachen Grau stehen, weil das 8-Bit-Bild keinen Schritt kleiner als eine halbe Stufe halten kann. **Genaue Abnahme nach Zeit** an derselben Stelle (standardmäßig aus, ausgegraut, solange das Verblassen nach Zeit aus ist) nimmt beides für Trails und Hue Feedback weg: Ein Bild zählt bis 0,5 Sekunden voll, und das Runden geschieht bei jeder Bildrate zufällig. Das Bild unterscheidet sich dann etwas von dem ohne, auch bei 60 Bildern pro Sekunde, deshalb ist der Schalter aus. Die anderen vier Rückkopplungs-Effekte haben keinen solchen Schalter. All das wurde mit einem Software-Renderer gemessen und nicht auf einer Grafikkarte.

**Einfrieren und Zurücksetzen.** Hat eine Ebene oder der Master einen Rückkopplungs-Effekt, zeigt das Effektfeld **Rückkopplung einfrieren** und **Rückkopplung zurücksetzen**. Einfrieren hält jedes Rückkopplungsbild, wo es ist, während das Live-Bild weiter darübergezeichnet wird. Zurücksetzen löscht sie sofort. Einfrieren wird nicht mit der Show gespeichert und ist nach einem Neustart aus. Beides lässt sich auf MIDI und OSC legen (die Steuerungen Rückkopplung einfrieren und Rückkopplung zurücksetzen unter Master, IDs `master/feedback-freeze` und `master/feedback-reset`) und erscheint in der Weboberfläche. Einfrieren hält die Puffer von Shader-Clips und Shader-Filtern nicht fest; Zurücksetzen löscht auch diese.

**Speicher.** Jeder Rückkopplungs-Effekt hält ein Bild in der Größe seiner Ebene. Unter Einstellungen, Leistung, Rückkopplung siehst du, wie viele Puffer in Benutzung sind und wie viel Speicher sie brauchen. Das **Rückkopplungs-Budget** (zu Beginn 256 MB, 0 schaltet es ab, mindestens 64 MB) ist das Meiste, das sie zusammen verbrauchen dürfen. Ist es aufgebraucht, wird ein neuer Puffer kleiner angelegt (drei Viertel, die Hälfte, bis zu einem Viertel des Bildes) und der Effekt funktioniert weiter; passt selbst das nicht, zeigt der Effekt das Live-Bild ohne Schweife, bis wieder Speicher frei ist, und die Seite sagt, wie viele Puffer abgelehnt wurden. Eine Änderung des Budgets löscht die Rückkopplungsbilder einmal. **Rückkopplungs-Puffer wiederverwenden** hält einen freigegebenen Puffer ein paar Sekunden vor, damit das Aus- und Einschalten eines Effekts nicht jedes Mal neuen Speicher bei der Grafikkarte anfordert.

> Warnung: Mit dem Standardbudget können bei einer Show mit vier Ebenen und 4K-Ausgabe Rückkopplungspuffer kleiner als das Bild laufen. Die Schweife wirken dann etwas weicher. Erhöhe das Budget, wenn du den Speicher hast, oder senke die Ebenenauflösung.

## Vibrance, Channel Mask und Slit Scan {#vibrance-mask-slit}

Drei weitere Effekte stehen in der Bibliothek unter Effekte.

- **Vibrance** (Regler Dynamik) fügt Farbe hinzu, wo wenig ist, und lässt Farben in Ruhe, die schon kräftig sind, das Bild wird also lebendiger, ohne grell zu werden. Dynamik 0,5 ändert nichts, höher fügt Farbe hinzu und niedriger nimmt sie weg (zuerst von den kräftigen Farben). Hauttöne schützen hält Hauttöne aus der Änderung heraus: 0 behandelt sie wie jede andere Farbe, 1 lässt sie, wie sie sind. Mischung mischt das Ergebnis mit dem Bild davor. Die Sättigung des Masters ändert alle Farben um denselben Betrag, Vibrance nicht.
- **Channel Mask** schneidet das Bild nach seinen eigenen Werten zu. Kanal wählt den Wert: der Regler ist in fünf gleiche Teile geteilt, Helligkeit, Rot, Grün, Blau und Alpha. Schwellwert sagt, wo der Schnitt liegt, Weichheit macht die Kante weich, und Invertieren tauscht den behaltenen und den abgeschnittenen Teil. Was abgeschnitten ist, wird transparent: die Ebenen darunter scheinen durch, und auf der untersten Ebene oder in der Master-Kette erscheint es schwarz. Der Effekt schneidet mit dem Bild, auf dem er sitzt. Er lädt kein zweites Bild und kein Standbild, ist also nicht der Mask-Effekt von Resolume.
- **Slit Scan** liest eine Spalte des Bildes und schiebt sie über den Bildschirm, sodass Bewegung als Streifen gezeichnet wird. Schlitz sagt, wo die Spalte gelesen wird (oder die Zeile bei oben und unten), Geschwindigkeit geht von 0,02 bis 2 Bildbreiten pro Sekunde, und Richtung ist in vier gleiche Teile geteilt: links, rechts, oben und unten. Der Lauf bewegt ganze Pixel, das Bild bleibt also scharf, und die Strecke nach einer Sekunde ist bei 30, 60 oder 144 Bildern pro Sekunde gleich. Er bleibt stehen, solange die Show pausiert. Er beginnt schwarz und füllt sich mit den ersten Sekunden der Show. Wie die Rückkopplungs-Effekte hält er ein Bild pro Platz, folgt dem Rückkopplungs-Budget, hält mit Rückkopplung einfrieren an und beginnt mit Rückkopplung zurücksetzen von vorn. Hat das Budget keinen Platz für das Bild, zeigt der Effekt stattdessen das Live-Bild. Macht das Budget das Bild kleiner, ist der Lauf nicht mehr genau und die Streifen verwischen schnell: erhöhe das Budget oder senke die Ebenenauflösung. Beim Start-Budget von 256 MB hat das Bild bei 1080p und bei 4K die volle Größe (bei 4K braucht ein Bild 31,6 MiB, es passen also etwa acht Rückkopplungsbilder); der Test, der das prüfte, lief auf einem Software-Renderer, nicht auf einer Grafikkarte.

## Chroma Key und Edge Mask {#chroma-key-edge-mask}

Zwei weitere Effekte stehen am Ende der Effektliste in der Bibliothek. Beide schneiden das Bild zu, auf dem sie sitzen, und machen das Abgeschnittene transparent: die Ebenen darunter scheinen durch, und auf der untersten Ebene oder in der Master-Kette erscheint es schwarz. Keiner lädt ein zweites Bild, eine Datei oder ein Modell.

- **Chroma Key** schneidet eine Farbe aus. Farbton wählt die Farbe (der Regler läuft einmal um den Farbkreis; 0,33 ist Grün, 0,66 Blau und 0 Rot), Toleranz sagt, wie weit das Bild von dieser Farbe entfernt sein darf, bevor es stehen bleibt, Weichheit macht den Übergang zwischen Abgeschnittenem und Behaltenem weich, und Invertieren behält nur diese Farbe und schneidet den Rest ab. Die Farbe wird ohne ihre Helligkeit beurteilt, ein dunkles und ein helles Grün werden also gleich geschnitten. Ein halbtransparentes Bild wird nach seiner Farbe beurteilt und behält seine Transparenz. Es gibt keine Spill-Entfernung und keine Kantenbereinigung: eine Person vor einem Greenscreen kann einen grünen Saum behalten. Ob die Optionen mit dem Chroma Key von Resolume übereinstimmen, wurde nicht verglichen.
- **Edge Mask** behält das Bild nur dort, wo es Kanten hat. Schwellwert sagt, wie stark eine Kante sein muss, Weichheit macht die Grenze weich, Breite legt fest, wie weit die verglichenen Punkte auseinanderliegen (die Breite sieht bei 540p, 1080p und 4K gleich aus), und Invertieren behält alles außer den Kanten. Flache Flächen werden abgeschnitten.

Beide arbeiten wie jeder Effekt mit Deckkraft und Mischen des Effekts und sehen bei jeder Bildrate gleich aus. Sie wurden auf einem Software-Renderer mit einer Rechnung derselben Formeln verglichen (höchstens 1 Stufe von 255 Unterschied) und nicht auf einer Grafikkarte.

## Eigene Effekte {#own-effects}

Neben den eingebauten Effekten gibt es Effekte, die du selbst baust oder installierst: Node-Effekte aus dem Node-Editor (angezeigt als Node: Name) und ISF-Filter aus deinem Shader-Ordner (angezeigt als ISF: Name). Sie funktionieren in den Slots wie jeder andere Effekt. Siehe [Der Node-Effekt-Editor](#nodes) und [Deine eigenen Shader](#shaders). Um vier Effekte zusammenzuhalten, speichere sie als Kette, siehe [Effektketten](#generators/effect-chains).

# Die Bibliothek {#library}

## Clips, Effekte und Dateien {#library-modes}

Der Tab Bibliothek im Browser hat drei Ansichten. Clips listet alles auf, was du in eine Zelle legen kannst, Effekte listet alles auf, was du in einen Effekt-Slot legen kannst, und Dateien zeigt die Dateien, die deine eigenen Szenen nutzen können. Das Suchfeld oben findet Einträge über ihren Namen.

![Der Tab Bibliothek in der Ansicht Clips](library.webp)

## Clips filtern {#filters}

In der Ansicht Clips grenzt eine Reihe von Filtern die Liste ein: Alle, 2D, 3D, Modelle, Szenen, Spout, Medien, Shader, Generatoren und Live. Clips, die in der aktuellen Version neu dazugekommen sind, tragen eine kleine Markierung, die mit der nächsten Nebenversion verschwindet.

| Filter | Was er zeigt |
| --- | --- |
| 2D | Jeden Clip, der kein 3D-Clip ist, also generative Clips, Bilder, Videos und Shader |
| 3D | Clips mit echtem 3D-Inhalt, etwa die eingebauten Meshes, Modelle und Szenen |
| Modelle | Deine eigenen .glb- und .gltf-Dateien |
| Szenen | Szenen, die du mit dem Clip Creator gemacht hast |
| Spout | Die vier Spout-Eingangs-Clips |
| Medien | Deine Bilder und Videos |
| Shader | Deine eigenen Shader-Dateien und ISF-Generatoren |
| Generatoren | Text-Clips und Partikel-Clips, auch die eingebauten Partikel-Clips |
| Live | NDI-Eingangs- und Kamera-Clips |
| Favoriten | Die Clips, die du mit einem Stern markiert hast, aus allen oben genannten |

## Einen Clip benutzen {#using-clips}

Ein Klick auf einen Clip legt ihn in die gewählte Zelle und spielt ihn ab. Du kannst ihn auch auf eine beliebige Zelle ziehen oder auf einen Spaltenkopf, um ihn in den gewählten Layer dieser Spalte zu legen. Ein Rechtsklick bietet In die gewählte Zelle legen, In die nächste freie Zelle eines Layers legen und bei Szenen Im Clip Creator bearbeiten.

## Favoriten und Tags {#favorites-tags}

Klick mit rechts auf einen Clip und wähl Zu Favoriten hinzufügen. Favoriten zeigen eine kleine Raute in der Liste und stehen alle im Filter Favoriten. Tags bearbeiten öffnet ein kleines Fenster, in dem du ein Wort tippst und mit Enter als Tag hinzufügst, zum Beispiel `intro` oder `rot`. Ein Clip kann 8 Tags mit bis zu 24 Zeichen haben, und das Fenster listet die Tags auf, die deine Bibliothek schon benutzt, damit du einen anklicken kannst, statt ihn noch einmal zu tippen.

Das Suchfeld versteht Tags: Ein Wort findet Clips nach Name und nach Tag, `tag:rot` findet nur Clips mit diesem Tag, und `is:fav` findet nur Favoriten. Du kannst sie verbinden, zum Beispiel `is:fav tag:intro`.

Favoriten und Tags stehen in `library_meta.json` im Datenordner, neben deinen eigenen Dateien, und nicht in Presets. Sie gehören zum Namen des Clips. Benennst du eine Datei um, beginnt der neue Name ohne Stern und ohne Tags. Eine Datei, die sich nicht lesen lässt, bleibt als `library_meta.json.damaged` erhalten, und du beginnst mit einer leeren Liste.

## Mehrere Clips auswählen {#library-select}

Strg+Klick fügt in der Bibliothek einen Clip hinzu oder nimmt ihn heraus, Umschalt+Klick wählt den Bereich ab dem letzten Clip. Eine Leiste unter der Liste bietet Als Favorit markieren, Favorit entfernen und Tag allen hinzufügen. Ein normaler Klick hebt die Auswahl auf und legt den Clip wie bisher in die gewählte Zelle. Ein Clip, den das Projekt nennt, der aber keine Datei hat, steht hier nicht, du findest ihn in der [Medienverwaltung](#video/media-manager).

## Einen Clip überall ersetzen {#replace-clip}

Tauschst du ein Video gegen eine bessere Fassung, musst du nicht jede Zelle anfassen. Klick mit rechts auf den Clip in der Bibliothek, wähl Diesen Clip überall ersetzen und such den neuen Clip aus. Jede Zelle in jedem Deck, die den alten Clip spielt, spielt dann den neuen. Layer-, Effekt- und Mischeinstellungen bleiben.

Hak Wiedergabe-Einstellungen der Zellen behalten an, wenn Tempo, Schleife und Start jeder Zelle so bleiben sollen, wie sie sind. Die Meldung danach sagt, wie viele Zellen geändert wurden. Rückgängig (`Strg+Z`) nimmt den ganzen Austausch in einem Schritt zurück.

## Dateien und Ordner {#library-files}

Unten in der Bibliothek steht, wohin deine eigenen Dateien gehören, mit einer Schaltfläche für jeden Ordner: Modelle, Medien und Shader. Leg die Dateien dort ab und drück Neu einlesen, oder zieh sie einfach auf das NyrexVJ-Fenster. Beispiel-Shader erstellen schreibt einen kleinen Shader, den du in jedem Texteditor öffnen kannst. Die Ansicht Dateien listet die Modelle und Texturen auf, die deine Szenen nutzen können, und die Szenen, die du gespeichert hast. [Dateien und der Datenordner](#files) zeigt, wo diese Ordner auf deinem Computer liegen.

# Presets und Sitzungen {#presets}

## Werks-Looks {#factory-looks}

Der Tab Presets beginnt mit den Werks-Looks. Ein Klick lädt den Look ins aktuelle Deck, mit Rechtsklick lädst du ihn in ein anderes Deck. Es gibt 18: Neon Club, Milky Red, Crystal Cavern, Crystal Lines, Acid Rainbow, Deep Space, Synthwave Night, Laser Show, Minimal Mono, 3D Showcase, Warp Tunnel, Audio Reactor, Fractal Dream, Cyber Rain, Inferno, 3D Worlds, Crystal Cube und Pop Art.

Die Schaltfläche Decks mit Werks-Looks füllen legt 16 Looks in die 16 Decks, ein schneller Weg, für jede Stimmung etwas bereit zu haben.

![Der Tab Presets mit den Werks-Looks](presets.webp)

## Eigene Presets {#own-presets}

Gib unter Aktuellen Look speichern einen Namen ein und drück Speichern. Ein gespeichertes Preset enthält alle 16 Decks mit ihren Layern, Clips, Effekten, Farben, den Master, Makros und LFOs und die Tempo-Einstellungen. Die Liste Meine Presets zeigt, was du gespeichert hast. Ein Klick lädt ein Preset, und ein Rechtsklick bietet Mit aktuellem Look überschreiben und Löschen.

Datei, Als Preset speichern macht dasselbe aus dem Menü. Presets sind kleine Dateien im Ordner presets, du kannst sie also auf einen anderen Computer kopieren.

## Die Sitzung {#session}

Neben Presets führt NyrexVJ eine Sitzung: den Zustand des Programms, wie du ihn verlassen hast. Beim nächsten Start öffnet es sich genau so, außer du schaltest Letzte Sitzung beim Start wiederherstellen unter Einstellungen, Allgemein aus. Die Sitzung wird alle 30 Sekunden gespeichert, wenn sich etwas geändert hat, und eine rotierende Reihe der letzten zehn Autosaves liegt im Ordner recovery.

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

**Ein Paket öffnen.** Nimm Datei, Show-Paket importieren oder zieh eine `.nyxshow`-Datei auf das NyrexVJ-Fenster. Das Fenster öffnet sich im Tab Importieren und prüft das Paket. Es sagt dir Datei für Datei, was passieren würde: wird hinzugefügt, schon da und gleich, du hast eine andere Datei, nicht im Paket oder der Name kann nicht verwendet werden. Geändert wird nichts, bevor du auf Importieren drückst.

Wenn auf deinem Computer schon eine Datei mit gleichem Namen liegt, wählst du, was passiert:

- Meine behalten lässt deine Datei in Ruhe. Das ist die Voreinstellung.
- Beide behalten kopiert die neue Datei unter einem Namen wie `loop (2).mp4` und stellt die Show auf diese Datei um.
- Meine ersetzen, vorher sichern kopiert deine Datei in den Ordner `show_backups` und ersetzt sie dann.

Zwei weitere Haken, Auch meine Cue-Liste ersetzen und Auch meine Zeitleiste ersetzen, sind standardmäßig aus. Eine ersetzte Cue-Liste oder Zeitleiste gilt nach dem nächsten Start von NyrexVJ.

Ist der Import fertig, siehst du, wie viele Dateien hinzugefügt, umbenannt, ersetzt und behalten wurden. Show öffnen macht sie zur aktuellen Show, und Ordner mit den gesicherten Dateien öffnen zeigt deine alten Dateien, falls du Ersetzen gewählt hast. Geht unterwegs etwas schief, wird alles wieder so hergestellt, wie es war, und das Fenster sagt es dir.

**Fehlende Clips.** Fehlt ein Clip oder Effekt der Show im Paket und auf deinem Computer, bleibt seine Zelle leer und das Fenster listet ihn auf. NyrexVJ setzt nie einen anderen Clip an seine Stelle. Liegen die Dateien auf einem Laufwerk, das du hast, nimm Fehlende Dateien suchen: Gib einen Ordner an, zum Beispiel das ursprüngliche Medienlaufwerk, und NyrexVJ durchsucht ihn. Nur Dateien, die genau denen entsprechen, die das Paket kannte, sind angehakt. Eine Datei, die nur den gleichen Namen hat, wird angezeigt, aber nicht angehakt und mit dem Hinweis versehen, dass ihr Inhalt nicht geprüft werden kann, du entscheidest also selbst. Mit Markierte Dateien kopieren holst du sie herein.

**Sicherheit.** Ein Paket besteht nur aus Daten. Jede Datei darin hat eine Prüfsumme, die geprüft wird, bevor etwas an seinen Platz kommt. Dateinamen müssen einfache Namen ohne Ordner sein, und den Ordner bestimmt die Art der Datei, ein Paket kann also nicht außerhalb des Datenordners schreiben. Nur die üblichen Endungen jeder Art werden angenommen, jede Art hat ein Größenlimit, und die Dateien liegen ohne Kompression im Paket, ein kleines Paket kann sich also nicht zu etwas Riesigem entpacken. Ein Paket aus einer neueren NyrexVJ-Version, ein abgeschnittenes oder beschädigtes Paket und ein Paket mit irgendetwas, das nicht zusammenpasst, wird abgelehnt, und auf deinem Computer ändert sich nichts.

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

**Was eine Installation stoppen kann.** Ein Paket, das für andere NyrexVJ-Versionen gemacht wurde, ein Paket, das ein anderes Paket braucht, das du nicht installiert hast, ein Paket, das eine neuere Version eines anderen Pakets braucht, als du hast, ein Paket, das ein schon installiertes Paket kaputt machen würde, eine Datei, die einem anderen Paket gehört, und ein Ordner, der dort liegt, wo eine Datei hin soll. Jedes davon wird im Fenster in einfachen Worten erklärt, und installiert wird erst, wenn es gelöst ist.

**Dateien, die sich unterscheiden.** Hast du schon eine Datei mit demselben Namen, aber anderem Inhalt, geht die Installation nicht weiter, bis du dich entscheidest. Meine Dateien behalten, den Rest installieren lässt deine in Ruhe und installiert die Kopie aus dem Paket nicht. Meine Dateien ersetzen, meine werden vorher gesichert verschiebt deine in den Ordner `package_backups` und legt dann die neue an ihren Platz. Eine Datei, die genau gleich ist, bleibt unberührt.

**Ältere Versionen und Updates.** Ist schon eine neuere Version des Pakets installiert, sagt das Fenster es und bittet dich, Die ältere Version trotzdem installieren anzuhaken. Installierst du eine neuere Version, ist das ein Update: Die alten Dateien des Pakets, die die neue Version nicht mehr hat, wandern in die Sicherung, und Dateien, die du selbst geändert hast, bleiben, wo sie sind. Geht mittendrin etwas schief, wird alles so zurückgelegt, wie es war, und das Fenster sagt es.

**Shader.** Ein Shader ist ein kleines Programm, das auf deiner Grafikkarte läuft. Ein fehlerhafter kann das Bild ruckeln oder einfrieren lassen. Das Fenster sagt dir, wie viele Shader-Dateien ein Paket hat. Installiere Shader nur von Autoren, denen du vertraust.

**Plugins.** Ein Paket kann ein Plugin enthalten. Ein Plugin ist ein Programm, das innerhalb von NyrexVJ mit denselben Rechten wie NyrexVJ läuft, deshalb bittet dich das Fenster, Ich vertraue dem Autor und will dieses Plugin installieren anzuhaken, und geht ohne das nicht weiter. Selbst dann wird das Plugin nur kopiert. Es bleibt ausgeschaltet, bis du es selbst in Einstellungen, Plugins einschaltest, wo die üblichen Schutzregeln gelten: das Zeitbudget, die Absturzmarkierung und der abgesicherte Modus. Ein Paket kann ein Plugin nie einschalten, und ein Plugin, das wegen eines Absturzes gestoppt wurde, bleibt gestoppt. Ein Plugin muss ausgeschaltet sein, bevor du es aktualisierst oder entfernst. `--no-plugins` schaltet für einen Start weiterhin alle Plugins aus.

**Sehen und entfernen, was installiert ist.** Der Tab Installiert listet die Pakete mit Version, Autor und Lizenz und den Dateien, die zu jedem gehören. Entfernen... verschiebt die Dateien eines Pakets in den Ordner `package_backups`, statt sie zu löschen. Eine Datei, die du nach der Installation geändert hast, bleibt. Ein Paket, das ein anderes Paket braucht, lässt sich nicht entfernen. Sicherungsordner öffnen zeigt, was verschoben wurde.

**Ein Paket erstellen.** Der Tab Erstellen packt einen Ordner. Der Ordner braucht eine `pack.json` mit Kennung, Name, Version und Lizenz und kann die Ordner `presets`, `shaders`, `nodes`, `masks`, `venues` und `plugin`, eine `preview.png` und eine `LICENSE.txt` haben. Die Kennung besteht aus Kleinbuchstaben, Ziffern und `-`, `_` oder `.`, die Version hat bis zu vier Zahlen wie `1.2`. Bei den Abhängigkeiten stehen die Kennungen und die älteste Version anderer Pakete, die das Paket braucht. Trag den Ordner ein und wohin das Paket gespeichert werden soll, hak Datei ersetzen, falls sie existiert an, wenn schon ein Paket mit diesem Namen da ist, und drück Paket erstellen. Probleme im Ordner werden aufgelistet, und geschrieben wird erst, wenn sie behoben sind. Videos, Modelle und Szenenpakete kommen nicht in ein Community-Paket, nimm dafür ein Show-Paket.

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

ResoPort liest eine Komposition, die Resolume gespeichert hat (eine Datei mit der Endung `.avc`), und baut daraus eine NyrexVJ-Komposition. Öffne es mit Datei, Resolume-Komposition importieren (ResoPort)... oder zieh eine `.avc`-Datei auf das NyrexVJ-Fenster.

1. Tippe oder füge den Pfad der `.avc`-Datei ein. Liegen die Medien der Komposition woanders, gib diesen Ordner im zweiten Feld an. Drücke **Datei prüfen**.
2. Lies den Bericht. Er sagt, mit welcher Resolume-Version die Datei gemacht wurde, wie viele Clips importiert werden und was nicht: Medien, die nicht gefunden wurden (die ersten Namen stehen dabei), Dateien, die NyrexVJ nicht abspielen kann, Generator-Clips und Clips aus anderen Quellen, Effekte, Ebenen nach der vierten, Decks nach dem sechzehnten, Clips außerhalb der vier Ebenen und acht Spalten, Blendmodi, die NyrexVJ nicht kennt, und eine Bildgröße, die NyrexVJ nicht hat. Es hat sich noch nichts geändert. Unter **Alles in der Datei, was nicht importiert wird** siehst du jeden Effekt mit seinen Werten und jede Art von Element, die ResoPort nicht gelesen hat, und zwar alle (die Liste ist bis zu 4.096 Arten vollständig). Der Abschnitt **Automation, Generatoren und Einstellungen in der Datei** listet die Parameter-Hüllkurven mit ihren Punkten, die Wire- und FFGL-Generatoren und die Einstellungen der Komposition auf, die gelesen und nicht übernommen werden, und sagt, welche von zehn Bereichen (Ausgänge, Streifen, Mapping, Masken, Warping, Dashboard, MIDI, OSC, DMX, Show-Zeitleiste) gesucht und nicht gefunden wurden. **Bericht speichern** schreibt alles davon, mit einer Zeile für jede Zelle, in eine Datei, ohne zu importieren. Der Block **Konflikte, nicht gesetzte Zellen und Werte, die nur über den Namen übernommen werden** listet vor dem Import jede Ebene und jede Ebenen-Gruppe auf, deren Blendmodus nur über seinen Namen übernommen wird oder keine Entsprechung hat, die Zellen, die nicht gesetzt werden können (bis zu 64 Zeilen, der Rest wird gezählt), ein Tempo außerhalb von 40 bis 240 BPM und Deck-Namen, die auf 40 Byte gekürzt werden, damit nichts ohne eine Zeile angenähert wird. Beim Ersetzen nennt er auch die offene Komposition, die ersetzt wird.
3. Drücke **Importieren**. Die gefundenen Medien werden in die Bibliothek kopiert. Ist **Die offene Komposition als Preset sichern** angehakt (standardmäßig ja), wird die offene Komposition, so wie sie beim Drücken von Importieren war, danach als Preset `ResoPort backup <Datum Zeit>` gesichert; schlägt das fehl, wird das Kopieren rückgängig gemacht und nichts verändert. Dann wird die Komposition gebaut. Nach jedem Import wird ein Bericht gespeichert. Position X und Skalierung der Resolume-Transformationen werden nur aufgelistet, außer du hakst **Auch Positions- und Skalierungswerte übernehmen, die nur angenähert sind** an; das ist standardmäßig aus und wirkt nur dort, wo dieselbe Transformation keine Position Y, Drehung oder keinen Anker setzt, weil nichts in den Dateien zeigt, was diese bedeuten.

**Übernommen wird:** Medien-Clips (Videos und Bilder) an derselben Ebene und Spalte, Deckkraft und Blendmodus jeder Ebene, die Ebenen-Gruppen, zu denen die ersten vier Ebenen gehören (bis zu zwei, mit Blendmodus und Deckkraft), die Namen der Decks, der Name der Komposition, das Tempo (wenn die Datei eins zwischen 40 und 240 BPM hat; die gelesenen Resolume-Dateien speichern keins, dann bleibt das Tempo der offenen Komposition) und die Bildgröße (wenn NyrexVJ dieselbe Größe hat). **Nicht übernommen wird:** Effekte (auch die auf einer Ebenen-Gruppe), Generatoren, Clips aus anderen Quellen, Gruppen ab der dritten und jede andere Resolume-Einstellung; sie werden im Bericht gezählt, damit du weißt, was fehlt. Die Transformation (Position Y, Drehung, Anker) und der Clip-Transport (Typ, Start und Stopp, Tempo-Sync) werden gelesen und mit ihren Werten aufgelistet, aber nicht übernommen; Position X und Skalierung werden nur mit der Option oben als Näherung übernommen. Loop, Geschwindigkeit, Rückwärts, Quantisierung, Trigger, Einpassen sowie Deckkraft und Blendmodus eines Clips stehen in den gelesenen Dateien nicht, und der Bericht nennt sie als nicht gelesen. Ein Blendmodus, dessen Namen NyrexVJ nicht kennt, wird zu Normal und im Bericht genannt. Von den Blendmodi kommen nur Alpha und Add in den gelesenen Resolume-Dateien vor und gelten als exakt; die anderen vierzehn Namen, die NyrexVJ kennt (Normal, Over, Screen, Multiply, Subtract, Difference, Exclusion, Overlay, Soft Light, Hard Light, Lighten, Darken, Color Dodge und Linear Burn), werden wie bisher über ihren Namen übernommen, im Bericht als angenähert gekennzeichnet und bei den Konflikten aufgelistet, weil keine Datei zeigt, wie Resolume sie schreibt oder wie sie aussehen.

ResoPort sucht jedes Medium neben der `.avc`-Datei, am Pfad, den Resolume aufgezeichnet hat, und im zusätzlichen Ordner. Ein Medium, das nicht gefunden wird, lässt seine Zelle leer; leg die Medien neben die Datei und prüfe noch einmal. Ein Link (symbolischer Link) mit dem Namen einer Mediendatei wird nicht benutzt; der Bericht zählt solche Links, also kopiere die Datei selbst an einen normalen Ort. Dateien mit gleicher Größe und gleichem Inhalt werden nur einmal kopiert, und jede Zelle, die eine davon nutzte, nutzt diese Datei. DXV-Filme werden wie jede andere Datei kopiert und dann von der Einstellung DXV-Videos in HAP umwandeln behandelt, die im Kapitel über Video-Clips steht.

> **Der Import ersetzt die offene Komposition**, wie das Laden eines Presets. Ein Rückgängig bringt Clips, Ebenen, Gruppen und Deck-Namen zurück, und beim Ersetzen auch Name, Tempo und Bildgröße der Komposition. Nach dem Import bietet das Fenster **Komposition von vor dem Import wiederherstellen** an; das ist ein Schritt, den Rückgängig zurücknimmt, und er bleibt nur bis zum nächsten Import im Speicher. Das Preset `ResoPort backup ...` ist die Kopie auf der Platte; ein geladenes Preset bekommt den Namen des Presets. NyrexVJ behält die neuesten fünf dieser Presets.

Die Berichte sind Dateien namens `<Datum Zeit> <Name>.json` und `.txt` im Ordner `resoport-reports` des Datenordners (Datei, Datenordner öffnen); die neuesten 20 bleiben erhalten. Sie nennen die Version der Resolume-Datei, wie jede Art von Objekt behandelt wurde (exakt, angenähert oder nicht unterstützt, mit Grund), das Ergebnis für jede Zelle, die Effekte mit ihren Werten und die Arten von Elementen, die nicht gelesen wurden. Nichts darin wird ausgeführt. Was aus einer Resolume-Datei wird, steht in `docs/RESOPORT.md`.

**Eine Datei auf der Kommandozeile prüfen.** `NyrexVJ --resoport-check "show.avc"` liest die Datei, sucht ihre Medien daneben (gib mit `--resoport-media "Ordner"` jeden weiteren Ordner an), schreibt dieselben zwei Berichtsdateien wie ein Import (nach `--resoport-out "Ordner"`, wenn du einen angibst) und gibt die Zählungen und die Liste der Konflikte aus. Es importiert nichts und ändert kein Preset, keine Datei der Bibliothek und keine offene Komposition. Der Exitcode 0 heißt, dass der Bericht geschrieben wurde, 1, dass die Datei nicht gelesen werden konnte. Der Befehl wurde unter Linux ausgeführt; das Windows-Programm ist ein GUI-Programm und gibt in einer Eingabeaufforderung womöglich nichts aus, die Berichtsdateien werden aber in jedem Fall geschrieben. `docs/RESOPORT_MEASUREMENT.md` hat die Schritte und einen Berichtsbogen, um die eigene Show hindurchzuschicken.

**Pack-Dateien, avc2-Dateien und Archive.** ResoPort liest nur `.avc`-Dateien. Eine Datei mit der Endung `.pack` oder `.avc2` wird nicht unterstützt, weil das Format dieser Dateien nicht dokumentiert ist und niemand es an einer echten Datei geprüft hat; NyrexVJ rät deshalb nicht, was darin steht. Gibst du den Pfad einer solchen Datei ein, ziehst sie auf das Fenster oder nennst ihren Namen auf der Kommandozeile, sagt das ResoPort-Fenster es dir: Es zeigt den Dateinamen, welche Art Behälter die ersten Bytes der Datei zeigen (zip, tar, xz und einige andere, oder "nicht erkannt"), warum nichts importiert wird und was du tun kannst. Es wird nichts importiert oder geändert. Dieselbe Meldung erscheint bei einem Archiv mit der Endung `.zip`, `.tar`, `.tar.xz` oder `.txz` und bei einer Datei namens `.avc`, die in Wahrheit ein Archiv ist. Um den Inhalt jetzt zu nutzen, öffne die Komposition in Resolume und speichere sie als `.avc`-Datei, oder entpacke das Archiv mit einem anderen Programm und importiere die `.avc`-Datei darin. **Inhalt auflisten (es wird nichts importiert)** in der Meldung oder `NyrexVJ --resoport-inspect DATEI` auf der Kommandozeile gibt den Behälter, die Dateien darin mit ihren Größen und die `.avc`-Dateien aus, mit denselben Sicherheitsregeln und Grenzen wie bei jedem Archiv: Ein Archiv mit einem Pfad, der seinen Ordner verlässt, einem Namen, den Windows nicht halten kann, einem Link oder einer unglaubwürdigen Größe wird als Ganzes abgelehnt. Die Liste enthält nur Namen und Größen; lies sie, bevor du sie weitergibst, denn Ordnernamen können einen Kunden oder einen Veranstaltungsort verraten. Wenn du Unterstützung für `.pack` willst, schick den Maintainern diese Liste und, wenn du darfst, eine kleine Datei.

> Hinweis: ResoPort wurde nach zwei echten Resolume-Dateien (Arena 7.22.4 und eine von einem Skript erzeugte Datei, die 7.29.0 nennt), einigen Beispieldateien von Arena 7.22 und nach Testdateien geschrieben. Es wurde an keiner großen Show-Komposition und an keiner anderen Resolume-Version ausprobiert. Prüfe das Ergebnis, bevor du dich darauf verlässt, und sag den Maintainern, was es falsch gemacht hat.

## Rückgängig und Wiederherstellen {#undo}

Bearbeiten, Rückgängig und Wiederherstellen, oder `Strg+Z` und `Strg+Y` (auch `Strg+Umschalt+Z` stellt wieder her), gehen durch deine Änderungen an Reglern, Clips, Effekten, Gruppen, LFOs, Deck-Einstellungen und Decks. In der Zeitleiste und im Node-Editor wirken dieselben Tasten auf ihren eigenen Verlauf, solange diese Fenster den Fokus haben.

- **Was ein Schritt enthält.** Ein Schritt sind die Änderungen zwischen zwei Pausen von 0,35 Sekunden, oder eine Aktion, die viele Dinge auf einmal ändert: Verschieben oder Kopieren markierter Zellen, Einstellungen für alle markierten Clips, Den markierten Clip überall verwenden, Einen Clip überall ersetzen, Anwenden einer Effektkette, ein Einfügen und eine neue Reihenfolge der Effekte. Ein Strg+Z nimmt so eine Aktion als Ganzes zurück.
- **Nur, was du geändert hast.** Rückgängig stellt die Teile wieder her, die der Schritt geändert hat (eine Ebene, eine Gruppe, den Master, einen LFO, die Deck-Einstellungen, einen Deck-Namen), und zwar nur dort, wo der Teil noch den Wert hat, den der Schritt hinterlassen hat. Ein Teil, der später noch einmal geändert wurde, von dir in einem späteren Schritt oder von jemand anderem in einer gemeinsamen Sitzung, bleibt, wie er ist, und die Meldung nennt, wie viele Teile erhalten blieben. Lässt sich in einem Schritt nichts zurücksetzen, wird der Schritt verworfen, und das nächste Strg+Z geht einen Schritt weiter.
- **Nicht Teil von Rückgängig.** Einen Clip abspielen, eine Spalte starten, eine Ebene leeren, der Crossfader, die Makro-Regler, der Sound-Mixer und das Tempo sind Performance-Aktionen. Rückgängig und Wiederherstellen starten oder stoppen nie einen Clip und nehmen nie den Clip zurück, der gerade läuft: Die laufende Spalte jeder Ebene bleibt, wie sie ist.
- **Dateien bleiben unberührt.** Ein Schritt verschiebt nur Verweise im Projekt. Rückgängig löscht, verschiebt oder benennt keine Mediendatei um und fügt keinen Eintrag der Bibliothek hinzu oder entfernt ihn. Würde ein Schritt einen Clip zurückbringen, der nicht mehr in der Bibliothek steht, bleibt diese Zelle leer.
- **Wie weit zurück.** Bis zu 64 Schritte und etwa 16 MB Speicher. Der Verlauf wird nicht gespeichert: Beim Schließen des Programms oder des Projekts ist er weg, und ein gespeichertes Projekt ändert sich dadurch nicht. Ein Preset oder ein Projekt zu laden ist ein Schritt, den du zurücknehmen kannst.
- **Nur im Hauptfenster.** Rückgängig, Wiederherstellen, Kopieren und Einfügen wirken, solange die Fenster Deck, Layer, Master und Bibliothek den Fokus haben. Sie sind aus, solange ein Textfeld aktiv ist, solange der Clip Creator, der Node-Editor oder die Zeitleiste den Fokus hat und solange das Programm auf ein neues Tastenkürzel wartet. MIDI, OSC, DMX und die Steuer-Schnittstelle haben kein Ziel für Rückgängig, Wiederherstellen, Kopieren oder Einfügen, deshalb kann ein Controller deine Arbeit nie aus Versehen zurücknehmen.

## Kopieren, einfügen und die Reihenfolge ändern {#clipboard}

- **Zelle.** Rechtsklick auf eine Zelle, Zelle kopieren, oder die Zelle wählen und `Strg+C` drücken. Die Zelle kommt mit Clip, Loop, Tempo, Trigger-Einstellungen und Clip-Transformation in die Zwischenablage. Rechtsklick auf eine andere Zelle, Zelle einfügen, oder die Zelle wählen und `Strg+V` drücken.
- **Ebene.** Rechtsklick auf den Namen einer Ebene im Deck, Ebene kopieren oder Ebene einfügen. Die ganze Ebene wird mit Clips, Einstellungen und Effekten kopiert, und ein Einfügen ersetzt die gewählte Ebene. Die laufende Spalte der Ziel-Ebene bleibt, wenn dort noch ein Clip liegt, und stoppt sonst.
- **Effekt.** Rechtsklick auf die Effektliste eines Slots, Effekt kopieren oder Effekt einfügen. Effekt einfügen ersetzt diesen Slot. `Strg+V` legt einen kopierten Effekt in den ersten leeren Slot der gewählten Ebene und sagt es, wenn alle vier Slots belegt sind.
- **Reihenfolge der Effekte.** Ziehe das Häkchen eines Slots (im flachen Look den kleinen Pfeil links) auf einen anderen Slot, oder nimm Nach oben und Nach unten im Rechtsklick-Menü. Die Effekte davor und danach rücken mit, und Strg+Z stellt sie zurück.
- **Eine Zelle verschieben.** Eine Zelle auf eine andere ziehen kopiert wie bisher nur den Clip. Mit gehaltener `Umschalt`-Taste beim Loslassen wird die Zelle mit ihren Einstellungen verschoben; was in der Zielzelle war, wird ersetzt. Eine Zelle, die gerade läuft, stoppt beim Verschieben.
- **Was in der Zwischenablage liegt.** Reiner Text, der mit `nyrexvj-clipboard` beginnt, du kannst ihn also auch in einen Texteditor einfügen, um ihn anzusehen oder aufzuheben. Er enthält Clip-Namen, keine Dateien. Ein Einfügen in ein anderes Projekt lässt eine Zelle leer, wenn ihr Clip nicht in dieser Bibliothek ist, und sagt, wie viele; eine einzelne Zelle, deren Clip nicht in der Bibliothek ist, wird abgelehnt. Das Einfügen legt nie einen Clip in der Bibliothek an, kopiert nie eine Datei und prüft jeden Wert gegen seinen Bereich. Text, der nicht von NyrexVJ stammt, aus einer neueren Version kommt oder größer als 1 MiB ist, wird mit einer Meldung abgelehnt und ändert nichts.

# Das Master-Fenster {#master}

## Pegel und Blackout {#level-blackout}

Pegel oben ist die Helligkeit des fertigen Bildes von 0 bis 1, ein Master-Fader. Blackout macht das ganze Bild auf einen Schlag schwarz und wieder zurück, auch mit der Taste `B`. Er ist die Notbremse deiner Show und auch per MIDI und OSC erreichbar.

![Das Master-Fenster mit Pegel, Blackout, Auflösung und der Farbkorrektur](master-window.webp)

## Auflösung {#resolution}

Die Liste Auflösung legt die Größe des fertigen Bildes fest: 960 x 540, 1280 x 720, 1920 x 1080 (der Standard), 2560 x 1440 oder 3840 x 2160. Eine kleinere Größe schont die Grafikkarte; 3840 x 2160 hat viermal so viele Pixel wie 1920 x 1080 und braucht etwa viermal so viel Grafikspeicher und Füllrate, probiere es also vor einer Show auf deiner Grafikkarte aus. Ein Projekt, das mit 3840 x 2160 gespeichert wurde, öffnet sich in einer älteren Version als 1920 x 1080. Die Ausgabefenster skalieren das Bild auf ihre eigene Größe, die Auflösung hier ist also die Qualität dessen, was gerendert wird.

## Farbkorrektur, Reaktionen und Effekte {#master-sections}

Der Bereich Farbkorrektur hat Farbton, Sättigung, Helligkeit und Kontrast für das ganze Bild und Farbkorrektur zurücksetzen. Audio-Reaktivität funktioniert wie die Slots eines Layers. Der Bereich Makros und LFOs enthält die acht Makro-Regler und vier LFOs, siehe [Makros, LFOs und das Beat-Raster](#modulation). Effekte sind die vier Master-Effekt-Slots, siehe [Effekte](#effects).

> Tipp: Nutze die Master-Effekte für Dinge, die immer an sein sollen, wie einen leichten Bloom oder eine Vignette, und die Layer-Effekte für die Looks, die du während der Show wechselst.

# Audio und Musik {#audio}

## Eine Quelle wählen {#sources}

Wähle die Quelle im Fenster Audio-Eingang unten, oder unter Einstellungen, Audio, oder im Menü Audio.

| Quelle | Worauf sie hört |
| --- | --- |
| Systemaudio | Alles, was dein Computer abspielt, zum Beispiel Rekordbox, Serato, Spotify oder ein Browser. Unter Linux ist das Systemaudio (Standardausgabe) und jede Monitor-Quelle von PulseAudio oder PipeWire |
| Eingang | Ein Mikrofon oder ein Line-In. Unter Linux der Standardeingang und jede andere PulseAudio- oder PipeWire-Quelle |
| Demo-Signal | Ein eingebauter Beat, damit du Looks ohne Musik bauen kannst |
| Aus | Nichts. Clips und Effekte folgen stattdessen dem BPM-Takt |

Das Audio-Fenster ist ein Reiter in der Reiterleiste des Browsers. Es zeigt das Live-Spektrum, die Anzeigen für Bass, Mitten, Höhen und Pegel, die Beat-Erkennung und ein erkanntes Tempo. Liefert das gewählte Gerät einige Sekunden lang keinen Ton, sagen das das Fenster Audio-Eingang und die Statusleiste und schlagen vor, etwas abzuspielen oder eine andere Quelle zu wählen.

![Das Audio-Fenster mit Spektrum und den Anzeigen für Bass, Mitten, Höhen und Pegel](audio-tab.webp)

## Analyse-Einstellungen {#analysis}

Verstärkung hebt oder senkt den Pegel, den die Analyse sieht, Glättung macht die Bänder ruhiger, und Beat-Schwelle bestimmt, wie leicht ein Beat gefunden wird. Du findest sie im Audio-Fenster und unter Einstellungen, Audio. Wenn die Anzeigen dauernd oben anschlagen, senk die Verstärkung, und wenn in jedem Geräusch ein Beat gefunden wird, senk die Empfindlichkeit.

Erkanntes Tempo zeigt die Schätzung, und Verwenden übernimmt sie als Tempo. BPM mit Audio synchronisieren hält das Tempo dauerhaft am erkannten Beat. Das klappt am besten mit Musik mit klarer Kick. Für eine gleichmäßige Show mit einem DJ ist es oft besser, das Tempo selbst zu tappen oder einer Clock zu folgen, siehe [Show-Sync und Timecode](#sync).

Auf derselben Seite gibt es einen Abschnitt **Beat-Verfolgung** mit drei weiteren Dingen. Das Feld **Beat-Verfolgung** wählt das Verfahren: **Klassisch** ist der Erkenner, der immer da war, **Verbessert** ergänzt einen Tracker, der das Tempo aus jedem Schlag der letzten zehn Sekunden findet, sodass eine fehlende Kick ihn nicht aus dem Takt bringt. Er zeigt, ob er eingerastet ist, die Tempo-Sicherheit und die Beat-Sicherheit, und solange er eingerastet ist, kommen die Beats auf einem gleichmäßigen Raster, das eine kurze Pause überbrückt und nach anderthalb Sekunden Stille anhält. Klassisch bleibt die Vorgabe, und damit ist nichts anders als in der Version davor.

Bei Verbessert verschiebt **Audio-Latenz** (-250 bis +250 ms) die Beats mit einem positiven Wert früher und mit einem negativen später. Nimm sie, wenn dein Audio-Interface oder ein Loopback hinterherhinkt, und schau auf Bild und Ton, bis beides zusammenpasst. **Trennung Bass und Mitten** und **Trennung Mitten und Höhen** verschieben die Grenzen der drei Bänder, am Anfang 150 Hz und 2000 Hz, für beide Verfahren. **Kanal** wählt Mischung, Links oder Rechts bei Geräten mit zwei Kanälen; das Feld ist beim Demo-Signal und bei Eingängen, die das nicht können, grau, und eine Änderung startet die Aufnahme des Geräts neu.

> Hinweis: Der Tracker wurde mit synthetischen Stücken getestet, noch nicht mit echten DJ-Mixen und nicht unter Windows. Ein Stück ohne gleichmäßigen Beat bekommt eine niedrige Sicherheit, und unter einem Viertel davon kommen die Beats wieder vom klassischen Erkenner.

![Die Seite Audio in den Einstellungen](settings-audio.webp)

## Mehrere Eingänge und ein Mix {#multi-input}

Bis zu vier Audio-Eingänge können gleichzeitig laufen, zum Beispiel das Mischpult des DJs, ein Mikrofon und das Systemaudio. Eingang 1 ist der, den du schon benutzt, und behält seine Einstellungen. Öffne **Weitere Eingänge und Mix** im Audio-Fenster oder unter Einstellungen, Audio, wähle ein Gerät für Eingang 2, 3 oder 4 und stell seine **Verstärkung** ein. Mit Aus schaltest du einen Eingang ab. Die Auswahl bleibt für den nächsten Start erhalten.

Zwei Felder sagen, was jeder Eingang tut:

- **Steuert die Show** ist der Eingang, oder der Mix aller Eingänge, dem die Zeilen Bass, Mitten, Höhen, Pegel und Kick folgen. Auch Tempo und Beats der Show kommen von ihm (Erkanntes Tempo und BPM mit Audio synchronisieren).
- **Quelle der Aufnahme** ist der Eingang, der in eine Aufnahme geht. Sie lässt sich nicht ändern, solange eine Aufnahme läuft.

Jeder Eingang hat außerdem fünf eigene Quellen, **Audio 1 Bass** bis **Audio 4 Kick** (Bass, Mitten, Höhen, Pegel und Kick für jeden der vier Eingänge). Sie stehen in jeder Quellenliste nach Personenanzahl und folgen immer ihrem eigenen Eingang, egal was bei Steuert die Show steht. So kann ein Mikrofon einen Effekt bewegen, während die Musik einen anderen bewegt. Ein Eingang, der aus oder verloren ist, liefert 0. Ein Offline-Render nutzt sie nie, weil er kein Live-Gerät abhört.

**Im Mix** bestimmt, ob ein Eingang in den Mix geht. Der Mix legt die Eingänge bei 48 kHz zusammen. Zwei Geräte laufen nie auf genau demselben Takt, deshalb beschleunigt oder verlangsamt das Programm eines davon um bis zu 2 Prozent, damit ein kleiner Puffer von etwa 60 Millisekunden gefüllt bleibt, und rechnet mit einem einfachen Verfahren um. Für die Analyse ist das gut. Für den besten Klang in einer Aufnahme wähle einen Eingang als Quelle der Aufnahme: Er wird mit der Abtastrate des Geräts geschrieben, während eine Aufnahme des Mixes mit 48 kHz geschrieben wird.

Ist **Verlorene Geräte wieder verbinden** an (Standard), sucht das Programm ein verlorenes oder nicht angeschlossenes Gerät, während die Show weiterläuft, und verbindet es, sobald es da ist, nach 1, 2, 4 und 8 Sekunden und danach alle 15 Sekunden. Das Bild wartet nie darauf. Eine halbe Sekunde nach dem Verlust eines Eingangs gehen seine Bänder auf 0, und war es der Eingang, der die Show steuert, folgt die Show dem BPM-Takt, bis das Gerät zurück ist. Ein Gerät, das du in der letzten Sitzung gewählt hast und das jetzt nicht angeschlossen ist, bleibt gewählt und verbindet sich, sobald es auftaucht.

> Hinweis: Mehrere Eingänge wurden mit simulierten Geräten und dem Demo-Signal getestet, noch nicht mit mehreren echten Geräten, einem echten USB-Interface, das abgezogen wird, oder unter Windows.

## Visuals reagieren lassen {#making-react}

Die Reaktivität stellst du an drei Stellen ein:

- Das Layer-Fenster hat zwei Slots, die Deckkraft, Skalierung, Geschwindigkeit, Farbton, Helligkeit oder Sättigung mit einem Band bewegen.
- Das Master-Fenster hat dieselben Slots für das fertige Bild.
- Jeder Effekt-Slot hat ein Band und einen Modus, siehe [Effekte](#effects/effect-react).

Bass, Mitten, Höhen und Pegel sind die Stärke dieser Teile des Spektrums von 0 bis 1, Kick ist ein kurzer Puls auf den Bass-Beats. Nimm Bass für langsames Atmen, Kick für Schläge, Höhen für Funkeln.

Manche Clips zeichnen den echten Ton: Bars, Equalizer, Spectrum Circle, Oscilloscope, Spectrum Warp und der Effekt Oscilloscope zeigen das echte Spektrum oder die echte Wellenform. Ohne Audioquelle laufen sie auf einem virtuellen Beat, der dem BPM folgt.

> Warnung: Die Aufnahme von Systemaudio hört alles, was dein Computer abspielt, auch Benachrichtigungen. Schließ Chat-Programme und schalte Systemklänge stumm, bevor eine Show beginnt.

# Makros, LFOs und das Beat-Raster {#modulation}

## Quellen außer der Musik {#more-sources}

Jede Stelle, die Bass, Mitten, Höhen, Pegel oder Kick folgen kann, also die zwei Slots eines Layers, der Master und jeder Effekt-Slot, kann drei weiteren Arten von Quellen folgen.

| Quelle | Wert |
| --- | --- |
| Makro 1 bis 8 | Die Stellung eines Reglers, den du von Hand drehst |
| LFO 1 bis 4 | Ein Oszillator, der am Tempo hängt |
| Beat | Eine Rampe von 0 bis 1 über einen Beat |
| Bar | Eine Rampe von 0 bis 1 über einen Takt |

## Makros {#macros}

Das Master-Fenster hat einen Bereich Makros und LFOs mit acht Makro-Reglern. Ein Makro kann viele Werte auf einmal steuern: Wähl Makro 1 an mehreren Stellen als Quelle, dann bewegt ein Regler sie alle. Jedes Makro lässt sich unter Einstellungen, Steuerung einem MIDI-Controller zuordnen oder per OSC unter `/nyrex/macro/1` bis `/nyrex/macro/8` setzen. Makros zurücksetzen stellt alle Regler zurück.

## Dashboard: Regler mit Kurven {#dashboard}

Das Dashboard macht aus den acht Makros benannte Regler. Ein Regler bewegt bis zu 16 Steuerungen auf einmal, jede mit eigenem Bereich, eigener Richtung und eigener Kurve. Öffne es mit Zeitleiste, Dashboard.... Die Regler sind dieselben acht Makros wie im Master-Fenster, also gehen Makro 1 bis 8 als Quelle und `/nyrex/macro/1` bis `/nyrex/macro/8` per OSC wie vorher.

**Ein Regler.** Jeder Regler hat einen Namen (bis zu 24 Zeichen), einen Wert-Schieber, einen Bereich, eine Quelle und die Steuerungen, die er bewegt. Der Wert des Reglers ist das Makro. MIDI, OSC, die Show-Zeitleiste und deine Hand bewegen ihn über die Steuerung `macro/1` bis `macro/8`.

**Quelle.** Hand, MIDI, OSC oder Zeitleiste heißt: Der Regler bleibt dort, wo du oder ein Controller ihn hinstellt. Du kannst auch ein Band der Musik oder einen LFO wählen, dann folgt der Regler diesem. Eingang von und Eingang bis legen den Teil des Reglers fest, der zählt: Unter dem ersten Wert bleiben die Steuerungen am Anfang, über dem zweiten am Ende. Die beiden Werte halten mindestens 0,01 Abstand.

**Bereich.** Projekt wirkt immer auf jede Steuerung. Deck wirkt auf jede Steuerung, aber nur solange dieses Deck gezeigt wird. Ebene bewegt nur die Steuerungen dieser Ebene und Master nur den Master und den Mixer. Eine Steuerung außerhalb des Bereichs wird abgelehnt und als Außerhalb des Bereichs angezeigt.

**Die Steuerungen eines Reglers.** Steuerung hinzufügen... öffnet eine Liste mit Suchfeld. Jede Steuerung hat Ausgang von und Ausgang bis (der Bereich, durch den sie bewegt wird), Umkehren und eine Kurve. Die Kurve beginnt als gerade Linie. Zieh einen Punkt, um sie zu biegen, klick doppelt, um einen Punkt hinzuzufügen, klick mit rechts auf einen Punkt, um ihn zu entfernen, und wähl, wie sie zum nächsten Punkt läuft (Halten, Linear oder Weich). Der erste und der letzte Punkt bleiben an den Enden, eine Kurve hat höchstens 8 Punkte, und ein Stern neben Kurve heißt: Sie ist keine gerade Linie. Das Ergebnis ist der Wert des Reglers, durch die Kurve geschickt, bei Umkehren umgedreht und in Ausgang von und Ausgang bis abgebildet. Schalter gehen über der Hälfte an.

**Wer gewinnt.** Was du von Hand bewegst, gewinnt vor allem. Eine Steuerung, die du von Hand bewegst, wird als Von Hand bewegt angezeigt und bleibt bei dir, bis du Zurückgeben (oder Alle zurückgeben) drückst. Danach kommt die Show-Zeitleiste, eine Steuerung, die eine Spur hält, wird als Die Zeitleiste bewegt sie angezeigt. Die Regler kommen zuletzt. Ein Wechsel des Decks oder eine Änderung am Regler gibt alle Steuerungen zurück.

**Was ein Regler ablehnt.** Ein Regler kann sich nicht selbst, kein anderes Makro und keinen Regler bewegen, der ihn zurückbewegt, denn das wäre eine Schleife (Würde eine Schleife bilden). Zwei Regler können nicht dieselbe Steuerung bewegen (Ein anderer Regler bewegt sie), dieselbe Steuerung lässt sich nicht zweimal hinzufügen, und Trigger und das Tempo kann ein Regler nicht bewegen. Eine Steuerung eines Decks, das nicht gezeigt wird, wartet (Wartet auf ihr Deck). Ein PC, der über den Netzwerk-Sync einem anderen PC folgt, bewegt keine Steuerungen mit Reglern.

**Speichern.** Die Regler werden zusammen mit den Makros in Presets und im Projekt gespeichert und gelten für alle Decks. Ein Preset aus einer früheren Version hat keine Regler und lädt wie vorher. Die Regler gehören nicht zum Rückgängig-Verlauf und werden in einer Zusammenarbeit nicht geteilt, nur die LFOs.

## LFOs {#lfos}

Ein LFO ist eine sich wiederholende Bewegung. NyrexVJ hat vier, mit den Formen Sine, Triangle, Saw, Square, Random und Smooth random. Der Zyklus reicht von einem Viertel Beat bis 32 Beats, und die Phase legt fest, wo im Zyklus der LFO startet. Weil ein LFO Beats zählt, bewegen Tap, Neu sync, Pause und das Tempo ihn mit, und ein Sweep läuft nie vom Beat weg.

## Tempo und Beat-Clock {#tempo}

In der Transportleiste findest du das BPM-Feld mit den Knöpfen Minus, Plus, /2 und x2, dann Tap und Neu sync, dann Abspielen, Pause und Stopp. Tap setzt das Tempo aus deinen Taps, auch mit der `Leertaste`. Neu sync startet die Beat-Zählung wieder bei 1, das hilft, wenn das Bild um einen Beat daneben liegt. Abspielen lässt die Clock wieder laufen, Pause friert die Tempo-Clock und alle Clip-Bewegung ein, und Stopp hält an und beginnt die Beat-Zählung wieder bei 1. Das Tempo kann auch vom Audio, von MIDI-Clock, von Timecode, von Pro DJ Link oder von Ableton Link kommen, siehe [Show-Sync und Timecode](#sync).

## Das Beat-Raster {#beat-grid}

Das Beat-Raster steht im Trigger-Fenster unter Beat-Raster.

- Schläge pro Takt, von 2 bis 8, legt fest, wie lang ein Takt ist.
- Verschieben mit den Knöpfen für früher und später bewegt das Raster um eine Sechzehntel-Note eines Beats. Nutze sie, wenn dein Beat leicht neben der Musik liegt.
- Auf Schlag einrasten richtet das Raster am nächsten Beat aus, ohne die Zählung zu ändern.
- Takt beginnt hier macht den nächsten Beat zum ersten Beat eines Takts.

> Tipp: Wenn die Visuals an der falschen Stelle des Takts treffen, drück Takt beginnt hier genau auf der Eins deiner Musik.

# Video- und Bild-Clips {#video}

## Dateien hinzufügen {#add-media}

Leg Bilder und Videos in den Ordner media oder zieh sie auf das NyrexVJ-Fenster. Gezogene Dateien werden im Hintergrund in den Ordner kopiert, bis zu 256 MiB je Datei, und erscheinen in der Bibliothek unter Medien. Bilder sind PNG, JPG, JPEG, BMP, TGA und GIF (erstes Bild). Videos sind MP4, MOV, M4V, MKV, AVI und WEBM. Es werden höchstens 128 Medien-Clips aufgelistet.

Bilder mit Transparenz behalten sie, ein Logo mit weichen Kanten liegt also ohne Rand über den Layern darunter. Das Bild wird mit seinen eigenen Proportionen in den Layer eingepasst, nichts wird gestreckt. Der Regler Skalierung zoomt es. Der Ton von Videos spielt nur, wenn du [Clip-Ton](#video/clip-sound) einschaltest.

## FFmpeg {#ffmpeg}

Videoclips brauchen die FFmpeg-Bibliotheken. Fehlen sie, zeigt das Clip-Fenster FFmpeg einrichten. Unter Einstellungen, Leistung lädt die Schaltfläche FFmpeg herunterladen und einrichten ein fertiges LGPL-Build in den NyrexVJ-Ordner, prüft Prüfsumme und Lizenz und fasst ein bereits installiertes FFmpeg nie an. Ohne Druck auf die Schaltfläche wird nichts heruntergeladen. Du kannst die Bibliotheksdateien auch von Hand in den Ordner kopieren. HAP, H.264, HEVC und andere Codecs laufen dann.

## Wiedergabe-Regler {#playback}

Jede Video-Zelle hat ihren eigenen Abspielkopf. Im Clip-Fenster findest du diese Regler:

| Regler | Was er macht |
| --- | --- |
| Abspielen und Pause | Startet und stoppt das Video |
| Ein Bild zurück und vor | Springt um ein Bild |
| Der Positionsregler | Springt an jede beliebige Stelle |
| Startpunkt und Endpunkt | Begrenzen den Teil des Videos, der spielt |
| Schleifenmodus | Schleife, Ping-Pong, Einmal mit letztem Bild halten oder Einmal und dann verschwinden |
| Clip-Tempo | Von minus 4 bis plus 4, negative Werte spielen rückwärts |
| Clip-Länge in Beats | Spielt den Bereich von Start bis Ende in genau dieser Zahl Beats ab und folgt dem Tempo |
| Wiedergabe zurücksetzen | Zurück zu den Standardwerten für diese Zelle |

Rückwärtswiedergabe dekodiert kurze Stücke im Voraus. Videos mit langen Keyframe-Abständen brauchen dafür mehr Prozessorzeit und Speicher. Ein Video, das in mehreren Layern läuft, teilt sich einen Decoder.

## Clip-Ton {#clip-sound}

Videoclips und Audiodateien können ihren Ton über NyrexVJ abspielen. Das ist standardmäßig aus und ändert weder das Bild noch die Analyse deiner Musik. Öffne es mit Zeitleiste, Clip-Ton....

**Einschalten.** Hake Ton von Clips abspielen an und wähle die Tonausgabe. Standardausgabe folgt der Wahl deines Systems. Ein Video spielt dann seinen Ton, sobald es auf einer Ebene läuft. Eine Audiodatei im Medienordner (WAV, MP3, FLAC, OGG, Opus, M4A oder AAC) erscheint in der Bibliothek als `Audio: Name`. Leg sie in eine Zelle wie jeden anderen Clip: Sie spielt ihren Ton und zeigt kein Bild. Ohne Soundkarte kannst du mit dem Eintrag Simulierte Ausgabe (kein Tongerät) alles ausprobieren.

**Der Ton folgt dem Clip.** Position, Tempo, Loop, In- und Out-Punkt und Pause des Clips bestimmen, wo der Ton ist. Nach einem Scrub, einem Loop oder einem Sprung beginnt der Ton wieder an der richtigen Stelle, und kleine Abweichungen holt er auf, indem er etwas schneller oder langsamer läuft, was man nicht hört. Ein Clip mit doppeltem Tempo klingt eine Oktave höher. Ein Clip, der rückwärts läuft, pausiert, zu Ende ist oder auf einer verdeckten Ebene liegt, ist stumm. Wenn du nur den Ton eines Clips willst, nimm einen Audioclip.

**Der Mixer.** Das Fenster hat einen Kanalzug für jede der vier Ebenen, für die zwei Gruppen und für den Master. Jeder Kanalzug hat Pegel (von stumm bis +12 dB), Mute, Solo (nicht beim Master), Tiefen, Mitten und Höhen (plus oder minus 12 dB) und einen Filter, entweder Tiefpass oder Hochpass mit einer Grenzfrequenz. Solo auf einer Ebene macht die anderen Ebenen stumm, Solo auf einer Gruppe die Ebenen außerhalb davon. Der Master hat einen Limiter, der die Summe unter seiner Obergrenze hält, damit ein lauter Mix nicht übersteuert. Die Anzeige neben jedem Kanalzug zeigt seinen Pegel. Unter Details siehst du für jede Ebene, wie weit der Ton vom Bild abweicht, wie oft er springen musste, wie viele Aussetzer es gab, die Last des Mixers und wie viele Samples der Limiter heruntergeregelt hat oder, bei ausgeschaltetem Limiter, abschneiden musste.

**Ausgangsverzögerung ausgleichen.** NyrexVJ schickt den Ton um die Verzögerung früher, die die Ausgabe meldet. Bei einer Verzögerung, die es nicht kennen kann, etwa bei Bluetooth-Lautsprechern, erhöhst du Ausgangsverzögerung ausgleichen, bis Ton und Bild zusammenpassen: Erhöhe den Wert, wenn der Ton zu spät kommt, und senke ihn, wenn er zu früh kommt.

**Effekte.** Gruppe 1, Gruppe 2 und der Master haben je einen Bereich Effekte mit Kompressor, Verzögerung und Hall, immer in dieser Reihenfolge. Jeder Effekt ist standardmäßig aus. Bypass schaltet die ganze Kette ohne Knacken auf den unveränderten Ton, und Dry/Wet eines Effekts auf 0 spielt den Ton, wie er ist. Die vier Ebenen haben keine eigenen Effekte, leg einen Ton also zuerst in eine Gruppe.

**Steuerungen.** Jeder Pegel, jedes Mute und jedes Solo hat eine Steuer-ID, `sound/layer/1/level` und so weiter, damit MIDI, OSC, die Show-Zeitleiste und das Dashboard sie bewegen können. Dasselbe gilt für jede Effekt-Einstellung: `sound/group/1/fx/delay/mix`, `sound/group/2/fx/reverb/size`, `sound/master/fx/compressor/threshold` und so weiter, 20 pro Kette. Mit einem Rechtsklick auf einen Regler oder Schalter im Bereich Effekte lernst du einen MIDI-Regler an und siehst die OSC-Adresse. Eine Änderung von Hand ist ein Schritt im Rückgängig-Verlauf, ein Wert, den die Show-Zeitleiste schreibt, nicht. Die Effekt-Einstellungen werden in einer Zusammenarbeit nicht geteilt. Ein Projekt, das du mit Effekten speicherst, bringst du nur mit einer Kopie in ein Programm vor 0.108: Das verwirft sie. Ein Projekt mit Effekten aus einem neueren Programm öffnet sich in diesem mit ausgeschalteten Effekten und einem Hinweis.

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

Der nächste Clip jedes Layers wird im Hintergrund vorbereitet, ein Clip-Wechsel zeigt also kein leeres Bild. Ein Video, das einige Sekunden auf keinem Layer liegt, wird freigegeben und bei Bedarf wieder geladen.

## DXV-Videos {#dxv}

DXV-Videos aus Resolume brauchen viel Prozessorzeit. NyrexVJ kann im Hintergrund HAP-Kopien davon erstellen und spielt die Kopie über den komprimierten HAP-Weg ab, der fast keine Prozessorzeit und nur einen Bruchteil des Videospeichers braucht. Unter Einstellungen, Leistung, DXV-Videos in HAP umwandeln findest du den Importmodus Aus, Nachfragen (der Standard) oder Automatisch, das HAP-Format und ein Größenlimit für den Zwischenspeicher. Die Originaldateien bleiben unberührt, und das Video läuft so weiter, wie es ist, bis die Kopie fertig ist. HAP Q mit Transparenz wird nicht unterstützt.

## Den Video-Decoder wählen {#decoder}

Unter Einstellungen, Leistung, Videowiedergabe wählst du den Decoder: Automatisch, Hardware bevorzugen oder Software erzwingen, und die Grafikkarte für die Decodierung: Automatisch (jede Karte wird probiert, die mit dem meisten Speicher zuerst) oder eine Karte deines Computers. Eine gewählte Karte ist die einzige, die benutzt wird, und der Prozessor übernimmt, wenn sie ein Video nicht decodieren kann. Das ändert nicht die Karte, die das Bild zeichnet. Eine Schaltfläche testet die Hardware-Dekodierung auf deinem Computer, einmal für jede Schnittstelle und Karte; der Test benutzt winzige eingebaute Videos, deshalb kann ein echtes Video scheitern, wo der Test Funktioniert zeigt. Wird ein Clip vom Prozessor decodiert, obwohl die Grafikkarte gewollt war, nennt das Clip-Panel das Videoformat und listet jede probierte Schnittstelle und Karte mit dem Grund, warum sie ausfiel. Der Video-Monitor listet jedes laufende Video mit Codec, Decode- und Upload-Zeiten, verworfenen und späten Bildern und seinem Speicher. Hältst du die Maus über den Namen eines Videos, siehst du, wie viele Bilder von der Grafikkarte in den Arbeitsspeicher kopiert wurden und wie lange eine Kopie dauert (nur mit einem Hardware-Decoder), wie viele Bilder der Prozessor umgewandelt hat und die Upload-Zeit beim 95. und 99. Perzentil. Sieht ein Video flau aus, weil es HDR ist, sagt der Monitor das: HDR wird ohne Tone Mapping gezeigt, solange du HDR-Videos auf SDR abbilden (Tone Mapping) nicht einschaltest, siehe das Kapitel zur Farbe.

## Flüssigere Bewegung mit optischem Fluss {#video-flow}

Ein Video mit 30 Bildern pro Sekunde zeigt auf einem 60-Hz-Ausgang jedes Bild zweimal, und Zeitlupe zeigt jedes Bild viele Frames lang. Der optische Fluss misst, wie sich das Bild zwischen zwei Videobildern bewegt, und kann damit die Bilder dazwischen zeichnen. Er ist experimentell und standardmäßig aus. Solange er aus ist, laufen die Videos genau wie vorher, und es wird nichts Zusätzliches angelegt.

Öffne Einstellungen, Leistung, Optischer Fluss (experimentell) und wähle einen Modus:

- Bilder dazwischenrechnen erzeugt ein neues Bild für die Zeit zwischen zwei echten Bildern. Ein Clip mit 30 Bildern pro Sekunde läuft dann auf einem 60-Hz-Ausgang flüssig, und ein Clip mit Tempo 0,5 zeigt neue Bilder, statt jedes zu wiederholen.
- Bewegungsunschärfe zieht das Bild entlang seiner Bewegung. Verschluss (%) sagt, wie lange der virtuelle Verschluss offen ist: 0 gibt keine Unschärfe, 100 verschmiert über die ganze Zeit zwischen zwei Bildern.
- Bewegungsvektoren anzeigen zeichnet die gemessene Bewegung als Farbe. Das ist nur zum Prüfen gedacht, was die Analyse sieht.

Qualität wählt Schnell, Ausgewogen oder Fein. Der Prozessor betrachtet in einem eigenen Thread eine kleine Kopie des Bildes, und feinere Stufen finden kleine und schnelle Bewegungen besser, brauchen aber mehr Zeit. Kommt die Analyse nicht hinterher, wechselt sie von selbst auf die nächstniedrigere Stufe und schaltet sich auf der niedrigsten für dieses Video ab. Grafikspeicher-Grenze (MB) ist, wie viel Grafikspeicher alle Videos zusammen dafür belegen dürfen; ein Video, das mehr bräuchte, wird ohne optischen Fluss gezeigt und nennt den Grund.

Die Liste unter den Einstellungen zeigt jedes laufende Video mit seinem Zustand, seiner Qualitätsstufe, der Analysezeit, den erzeugten und gehaltenen Bildern und seinem Speicher. Wird ein Video normal gezeigt, nennt die Zeile Grund den Grund, zum Beispiel dass es rückwärts läuft oder dass die Speichergrenze zu klein ist.

Was du erwarten kannst:

- Ein Bild, das genau auf einem echten Bild liegt, ist dieses Bild, unverändert. Nur die Bilder dazwischen sind neu.
- Ein harter Schnitt bleibt ein Schnitt: Das aktuelle Bild wird über ihn hinweg gehalten. Eine schnelle Abblende auf Schwarz kann als Schnitt gelesen werden und hält dann das Bild ebenfalls. Das Kästchen Schnelle Blenden und Belichtungswechsel nicht als Szenenschnitt werten (standardmäßig aus) lässt die Analyse ein zweites Mal mit angeglichener Helligkeit der beiden Bilder schauen, sodass eine Blende, ein Blitz oder ein Belichtungssprung die Bewegung behält; ein echter Schnitt auf ein anderes Bild bleibt ein Schnitt. Das wurde nur mit erzeugten Bildern ausprobiert.
- Wo sich die Bewegung nicht gut messen lässt, zum Beispiel am Rand eines bewegten Objekts vor anderem Hintergrund, fällt das Ergebnis auf das näherliegende echte Bild zurück, und ein weicher Hof kann zu sehen sein.
- Rückwärtswiedergabe, komprimierte Quellen wie direkt hochgeladene HAP-Videos und Lücken in den Bildzeiten eines Videos mit wechselnder Bildrate werden wie vorher gezeigt.
- Der optische Fluss wurde nur mit erzeugten Clips und Software-Rendering getestet. Probiere ihn mit deinen eigenen Clips und deiner eigenen Grafikkarte aus, bevor du dich in einer Show darauf verlässt, und behalte den Video-Monitor daneben im Auge.

# Deine eigenen Shader {#shaders}

## Einen Shader-Clip machen {#shader-clip}

Jeder Fragment-Shader kann ein Clip werden. Leg eine `.glsl`-, `.frag`- oder `.fs`-Datei in den Ordner shaders oder zieh die Datei auf das Fenster. Sie erscheint in der Bibliothek als Shader: Dateiname unter dem Filter Shader. Sie funktioniert wie jeder andere Clip: Geschwindigkeit, Skalierung, Farben, Effekte, Audio, LFOs und Makros wirken alle.

NyrexVJ sieht einmal pro Sekunde in den Ordner. Eine gespeicherte Änderung lädt den Shader neu, während er läuft, du kannst die Datei also in jedem Texteditor bearbeiten. Lässt sich der Shader nicht kompilieren, zeigt das Clip-Fenster die Meldung mit der Zeilennummer deiner Datei, und die letzte funktionierende Version läuft weiter. Bibliothek, Beispiel-Shader erstellen schreibt einen kleinen Shader als Ausgangspunkt.

## Zwei Stile {#shader-styles}

Eine Datei mit `void main()` ist ein Shader im NyrexVJ-Stil, eine Datei mit einer `mainImage`-Funktion und ohne `void main()` ist ein Shader im Shadertoy-Stil. NyrexVJ erkennt das selbst. Im NyrexVJ-Stil sind diese Namen sofort nutzbar: `vUv`, `uRes`, `uTime`, `uBeat`, `uBpm`, `uColorA`, `uColorB`, `uAudio` mit Bass, Mitten, Höhen und Pegel, `uKick` und die Helfer `spec(x)` und `wave(x)` für Spektrum und Wellenform. Im Shadertoy-Stil gibt es `iResolution`, `iTime` und `iChannel0` für das Audio.

Die vollständige Liste der Namen, Helfer und Grenzen steht im Dokument docs/SHADERS.md des Projekts.

## Transparenz und mehrere Durchgänge {#shader-passes}

Eine Zeile `#pragma nyrexvj alpha` macht den Clip transparent. Abschnitte namens `buffer a` bis `buffer d`, `image` und `channel` machen die Datei zu einem Multipass-Shader mit Feedback, wie bei Shadertoy. Bilder und Videos aus der Bibliothek lassen sich als Eingänge nutzen. Eine Datei ohne so eine Zeile verhält sich genau wie immer.

## ISF-Dateien {#isf}

ISF-Dateien, das Format von VDMX und anderen mit einem Kopf zwischen `/*{` und `}*/`, werden aus demselben Ordner gelesen. Eine Datei mit einem Eingang `inputImage` wird zu einem Effekt namens ISF: Dateiname. Jede andere ISF-Datei wird zu einem Clip. Die Eingänge der Datei erscheinen als Regler im Clip-Fenster oder als die vier Regler des Effekts. Eine ISF-Datei mit den Eingängen `startImage` und `endImage` ist ein Deck-Übergang und erscheint in der Übergangsliste (siehe [Eigene Übergänge](#decks/custom-transitions)). Was eine ISF-Datei nicht kann, wie Vertex-Shader und Audio-Eingänge, steht im Clip-Fenster.

## Regler für deinen Shader {#shader-controls}

Ein Shader kann mit `#pragma nyrexvj param` eigene Regler und Schalter anmelden. Sie erscheinen im Clip-Fenster unter Shader-Regler. Ein Rechtsklick setzt einen Regler auf den Standardwert der Datei zurück, und Regler zurücksetzen setzt alle zurück.

> Hinweis: Shader-Dateien sind Programme für deine Grafikkarte. Ein kaputter Shader kann das Bild ausbremsen. NyrexVJ begrenzt die Zeit, die ein Shader brauchen darf, und schaltet einen zu langsamen ab.

## Der Shader-Editor {#shader-editor}

Creator, Shader-Editor öffnet ein Fenster mit einem Texteditor links, einer Live-Vorschau rechts und einer Liste der Probleme unter dem Text. Im Clip-Fenster einer Shader-Datei öffnet Im Shader-Editor bearbeiten genau diese Datei. Neu beginnt mit einer von vier Vorlagen, Öffnen listet die Dateien des Ordners shaders, und die Schaltflächen Speichern, Speichern unter, Von Festplatte neu laden, Rückgängig, Wiederherstellen und Jetzt kompilieren tun, was draufsteht. Live-Vorschau schaltet die Vorschau und das Kompilieren aus.

- Der Text hat Zeilennummern und Farben für Schlüsselwörter, Typen, eingebaute Funktionen, die NyrexVJ-Namen, `#pragma nyrexvj`-Zeilen, Zahlen und Kommentare. Strg+Z und Strg+Y machen rückgängig und stellen wieder her, Tab und Umschalt+Tab rücken ein, Strg+/ kommentiert eine Zeile, Strg+S speichert und F5 kompiliert sofort.
- Ein Fehler wird in seiner Zeile rot markiert, die Meldung steht als Tooltip an der Markierung am Rand und in der Liste unter dem Text. Ein Klick auf einen Eintrag der Liste setzt den Cursor in diese Zeile.
- Der Shader wird einen Moment nach dem Tippen kompiliert, nie während du tippst. Die Vorschau ist von deinen Clips getrennt: Sie verändert nie einen Clip, der gerade läuft, und ein Shader, der sich nicht kompilieren lässt, lässt das letzte funktionierende Bild stehen und zeigt die Meldung daneben. Gezeigte Version sagt, von welchem Text das Bild stammt.
- Ein sehr langsamer Shader wird in der Vorschau nur jedes paar Bilder gezeichnet, und einer, der viel zu langsam ist, wird angehalten, bis du Fortsetzen drückst. Bildfilter werden in der Vorschau nicht gezeigt, und Bilder und Videos als Kanäle sind dort leer.
- Speichern schreibt die Datei in einem Schritt in den Ordner shaders, und ein Clip, der die Datei nutzt, lädt sich von selbst neu, wie oben beschrieben. Der Name darf Buchstaben, Ziffern, Leerzeichen und `- _ . ( )` enthalten, bis zu 64 Zeichen, und muss auf `.glsl`, `.frag` oder `.fs` enden. Eine vorhandene Datei wird nur ersetzt, wenn du zustimmst. Hat ein anderes Programm die Datei geändert oder gelöscht, während du bearbeitest, fragt der Editor, ob du deine Version behalten, die Version von der Festplatte laden oder eine Kopie speichern willst.

Der Editor hat keine Suche, keine mehreren offenen Dateien, keine Autovervollständigung und keinen Debugger. Text über 256 KiB wird abgelehnt.

> Warnung: Ein Shader, der nie endet, kann den Grafiktreiber einfrieren, in der Vorschau wie in einem Clip, weil sich eine begonnene Zeichnung nicht abbrechen lässt. Probiere Schleifen zuerst mit kleinen Zählern aus.

> Tipp: Lass den Editor neben dem Ausgabefenster offen, während du an einem Shader arbeitest. Beim Schließen wird alles freigegeben, was die Vorschau benutzt hat.

# 3D-Modelle {#models}

## Eingebaute 3D-Clips {#builtin-3d}

Neben den Shader-Clips gibt es Clips, die echte 3D-Meshes zeichnen: Torus Knot Mesh, Crystal Cluster Mesh, Orbit Rings Mesh, Chrome Orbs Mesh, Neon Cubes Mesh, Gold Knot Mesh und Pulse Columns Mesh. Sie stehen wie jeder andere Clip in der Bibliothek, folgen den Layer-Farben, der Geschwindigkeit und der Skalierung, pulsieren mit Bass und Kick und laufen durch dieselben Effekte.

## Deine eigenen Modelle {#own-models}

Leg eine `.glb`- oder `.gltf`-Datei in den Ordner models. Die Bibliothek zeigt den Pfad und hat eine Schaltfläche, die ihn öffnet. Drück in der Bibliothek Neu einlesen, ein Neustart ist nicht nötig. Das Modell erscheint als Model: Dateiname.

- Texturen in PNG und JPEG, Node-Animation, Charaktere mit Skelett-Animation, Morph Targets und mehrere Meshes werden unterstützt.
- Ein Modell lädt im Hintergrund, wenn ein Deck es zum ersten Mal enthält, das Bild bleibt also nie stehen. Es gibt ein Zeitlimit von 60 Sekunden und eine Schaltfläche Laden abbrechen.
- Eine Datei, die beschädigt oder zu groß ist oder etwas Nicht-Unterstütztes nutzt, wird abgelehnt. Der Grund steht im Log und im Tooltip des Clips.
- Layer, die dasselbe Modell spielen, teilen es sich im Speicher.

## Licht und Materialien {#lighting}

Modelle mit Metallic-Roughness-Materialien, Normal Maps, Emissive Maps und ausgestanzter Transparenz werden mit physikalisch basierter Beleuchtung gezeichnet. Gemischte Transparenz wird pro Mesh von hinten nach vorn sortiert. Mit Meshopt komprimierte Dateien werden standardmäßig gelesen. Draco-Dateien funktionieren nur in einem Build mit der Option `-DNYREXVJ_DRACO=ON`, sonst werden sie mit einer Meldung abgelehnt, die die Option nennt.

Lichter in einer Datei werden gezählt, aber nicht benutzt, Kameras nur, wenn du im Clip Creator eine auswählst (siehe Kameras und Himmel); die Szene behält ihre eigenen. Grenzen schützen den Videospeicher: 128 Joints pro Skin, 32 Morph Targets und 640 MiB pro Szene. Noch nicht unterstützt sind Tangenten und zweite UV-Sätze, Textur-Transformationen und Material-Erweiterungen über die Emissive-Stärke hinaus.

## Die Modell-Informationen {#model-info}

Wähl einen Modell-Clip und sieh ins Clip-Fenster. Es zeigt den Ladezustand, die Zahl der Vertices und Dreiecke, Skins, Joints, Morph Targets, gemischte Materialien, die Lichter in der Datei, die nicht benutzt werden, die Kameras in der Datei (im Clip Creator nutzbar), den GPU-Speicher und die Ladezeit. Schlägt das Laden fehl, lädt Erneut versuchen die Datei noch einmal. Eine Animation in der Datei läuft von selbst.

> Tipp: Modelle mit vielen Dreiecken kosten auf jedem Layer, der sie zeigt, Grafikzeit. Schau unter Einstellungen, Leistung nach, wenn ein Modell die Show ausbremst.

# Der Clip Creator {#creator}

## Was er ist {#creator-what}

Der Clip Creator baut deine eigenen 3D-Szenen aus Formen, Modellen und Lichtern. Du lässt alles zur Musik bewegen und speicherst das Ergebnis als portable `.nyxclip`-Datei. Die Szene spielt dann wie jeder andere Clip. Öffne ihn über das Menü Creator, Clip Creator öffnen.

## Die drei Spalten {#creator-layout}

- Die linke Spalte listet die Objekte, die Lichter und die Szenen-Einstellungen. Objekt hinzufügen bietet Kugel, Würfel, Zylinder, Kegel, Fläche, Ring (Torus), Torusknoten und Modell aus der Bibliothek. Licht hinzufügen gibt ein Gerichtetes Licht oder ein Punktlicht, bis zu vier.
- Die Mitte zeigt eine Live-Vorschau. Zieh, um zu orbiten, und nutze das Mausrad zum Zoomen. Freie Kamera, Audio simulieren und Kamera zurücksetzen helfen beim Umsehen, und Diese Ansicht als Clip-Kamera nehmen behält die gefundene Ansicht.
- Die rechte Spalte ist der Inspektor für das gewählte Objekt. Er hat Transformation (Position, Drehung, Skalierung), Wiederholen (ein Ring oder eine Reihe von Kopien), Material, Textur, Animation, Audio-Reaktionen und die Einstellungen für Kameras und Himmel.

![Der Clip Creator mit einer Kugel, der Objektliste und den Material-Einstellungen](creator.webp)

## Objekte, Materialien und Animation {#creator-objects}

Ein Material hat eine Farbe, Metallisch, Rauheit, eine Leuchtfarbe und -stärke und optional Textur, Normal Map und Glow Map. Eine Deckkraft unter 1 macht das Objekt durchscheinend: Es wird nach den festen Objekten gezeichnet und nach seiner Entfernung sortiert, sodass die Objekte dahinter durchscheinen. Doppelseitig zeichnet auch die Innenseite der Form. Hak Farben des Layers übernehmen an, damit das Objekt die Farben des Layers nimmt, auf dem es spielt, so lässt sich eine Szene mit einem Klick umfärben. Animation bietet Bewegungen wie Rotation, Wippen, Kreisen, Pulsieren und Schwanken, jede mit eigenen Einstellungen wie Tempo, Höhe oder Radius.

Unter Audio-Reaktionen hat jedes Objekt vier Zeilen. Eine Zeile hat ein Kästchen, eine Quelle und ein Ziel. Die Quelle ist Bass, Mitten, Höhen, Pegel, Kick, Beat (ein Puls, der der Beat-Uhr folgt und deshalb auch mit Tap-Tempo und ohne Ton läuft) oder eines von acht Bändern, die das Spektrum von tief bis hoch aufteilen. Das Ziel ist Größe, Glühen, Verdrehung oder Anheben, oder eines, das das Material ändert: Farbverschiebung dreht den Farbton (1,00 ist eine ganze Drehung, 0,33 macht aus Rot Grün), Rauheit macht die Oberfläche matter oder glänzender, Textur-Versatz X und Y schieben die Textur, Aufblasen drückt die Oberfläche entlang ihrer Normalen nach außen und Wellen schickt eine Welle darüber. Zeilen mit demselben Ziel addieren sich, und ein Kind-Objekt übernimmt, was sein Elternteil bekommen hat. Die Musik kann auch die Lichtstärke und die Kamera bewegen: Zoom, Kreisen, Neigung, Rollen, Sichtfeld und den Punkt, auf den sie schaut.

Farbverschiebung, Rauheit und Textur-Versatz ändern, was der Shader zeichnet; Aufblasen und Wellen bewegen die Punkte der Form und behalten die alten Normalen, deshalb wird eine tiefe Welle auf einer scharfen Form beleuchtet, als wäre sie flach. Eine Textur, die um eine ganze Zahl verschoben wird, landet wieder am Anfang. Ist Audio simulieren angehakt, spielt die Vorschau eine feste Schein-Musik, damit derselbe Moment immer dasselbe Bild gibt, und eine gespeicherte Szene behält ihre Zeilen. Eine Szene, die nur die alten Quellen, die alten Ziele und zwei Zeilen nutzt, wird wie bisher gespeichert und öffnet sich in älteren Programmen; eine, die mehr nutzt, braucht 0.68.0 oder neuer. Eine Zeile mit einer Quelle oder einem Ziel, das das Programm nicht kennt, wird weggelassen und in den Warnungen unter der Vorschau genannt. Der Schalter **Musik bewegt 3D-Materialien** unter Einstellungen, Leistung schaltet die sechs Material-Ziele ab; Größe, Glühen, Verdrehung, Anheben, Licht und Zoom folgen der Musik weiter.

**Eltern.** Jedes Objekt hat eine Auswahl Eltern, und die Liste zeigt Kinder eingerückt unter ihrem Elternobjekt. Ein Kind bewegt, dreht und skaliert sich mit seinem Elternobjekt und übernimmt zusätzlich dessen Musikreaktionen, ein kleines Objekt kann also auf einem großen mitfahren. Objekte lassen sich bis zu 8 Ebenen tief verschachteln, und die Auswahl bietet nur Objekte an, die keine Schleife ergeben. Beim Löschen eines Elternobjekts rücken seine Kinder eine Ebene nach oben; Duplizieren kopiert das Objekt ohne seine Kinder. Benutzen zwei Objekte dasselbe Modell, wird das Modell nur einmal gespeichert und hochgeladen. Eine Szene mit Elternobjekt wird als Version 4 gespeichert und braucht 0.70.0 oder neuer; eine ohne wird wie bisher gespeichert.

## Kameras und Himmel {#creator-cameras}

Eine Szene kann bis zu acht Kameras enthalten. Wähl die, die spielt, oder lass den Clip mit Schnitt (Beats) alle paar Beats zwischen allen schneiden. Eine Kamera hat einen Abstand, einen Höhenwinkel, einen Startwinkel, ein Sichtfeld, eine Kreisgeschwindigkeit und ein Höhen-Schwanken. Rollen dreht das Bild um die Blickachse. Verschieben X, Y und Z verschieben den Punkt, auf den die Kamera schaut, in Szenenradien, und die Kamera geht mit. Einstellungslänge (Beats) hält diese Kamera für ihre eigene Zahl von Beats; 0 nimmt Schnitt (Beats). Himmel und Belichtung legen die Farben von Himmel, Horizont und Boden, die Himmelshelligkeit und die Belichtung fest. Der Himmel beleuchtet die Szene und spiegelt sich in glänzenden Objekten; er wird nicht als Hintergrund gezeichnet.

**Hintergrund und Transparenz.** Im Kasten Hintergrund der Szene zeichnet Transparenter Hintergrund die Szene ohne Hintergrund, sodass die Ebenen darunter durchscheinen (die Vorschau zeigt dahinter ein Schachbrett). Ist er aus, füllt Hintergrundfarbe den Hintergrund, wie bisher schwarz. Deckkraft der Szene blendet die ganze Szene samt Hintergrund aus, wie die Deckkraft einer Ebene, wird aber im Clip gespeichert. Eine Szene aus einer älteren Version bleibt auf deckendem Schwarz und zeichnet dasselbe Bild. Liegt ein durchscheinendes Objekt vor einem anderen, richtet sich die Reihenfolge nach dem Mittelpunkt jedes Objekts; zwei durchscheinende Objekte, die sich durchdringen, können deshalb in einem Teil der Überlappung in der falschen Reihenfolge erscheinen. Die Live-Ausgaben (Ausgabefenster, Spout, NDI, eine Live-Aufnahme) bleiben deckend: Eine transparente Szene sieht man dort über Schwarz. Nur ein Offline-Render mit Transparenter Hintergrund behält die Transparenz, in einem Format, das sie kennt. Die meisten Ebeneneffekte wissen nichts von Transparenz; die Liste steht im Dokument docs/SCENE3D.md des Projekts.

**Durchscheinende Objekte.** Die Auswahl Durchscheinende Objekte im Kasten Hintergrund legt fest, wie durchscheinende Objekte übereinander gezeichnet werden. Pro Objekt sortiert ist die alte Art und der Standard: von hinten nach vorn nach dem Abstand des Mittelpunkts jedes Objekts, bei zwei gleich weit entfernten entscheidet die Reihenfolge der Objektliste. Pro Objekt sortiert, stabile Reihenfolge entscheidet einen solchen Gleichstand nach den Objekten selbst (Größe und Material) und nimmt den Abstand von der Kamera zum Mittelpunkt, sodass die Reihenfolge der Liste das Bild nie ändert und ein Drehen der Kamera auf der Stelle die Reihenfolge nie ändert. Gewichtet gemischt zeichnet alle durchscheinenden Objekte in einem Durchgang mit Gewichten nach der Tiefe, also wird nichts sortiert und die Liste spielt keine Rolle; das Bild ist eine Näherung der wahren Reihenfolge (ein nahes Objekt zählt mehr als ein fernes, und zwei sich kreuzende Objekte sehen in beiden Reihenfolgen gleich aus) und braucht Gleitkomma-Ziele auf der Grafikkarte, sonst gilt die stabile Reihenfolge. Eine Szene aus einer älteren Version nutzt Pro Objekt sortiert und zeichnet dasselbe Bild.

**Gleiten.** Steht Zur nächsten Kamera gleiten über 0, springt die Kamera beim Schnitt nicht. Über den letzten Teil jeder Einstellung, 1,00 ist die ganze Einstellung, fährt sie in die Lage der nächsten Kamera, mit der Gleitkurve Weich oder Linear (dieselben Kurven wie die Keys der Show-Timeline). 0 ist der alte harte Schnitt. Das Gleiten folgt der Beat-Uhr wie die Schnitte, es läuft also auch mit Tap-Tempo und MIDI-Clock.

**Musik auf der Kamera.** Die Zielliste einer Kamera-Zeile hat Zoom, Kreisen, Neigung, Rollen, Sichtfeld und Verschieben X, Y und Z. Ein Wert von 1,00 dreht die Kamera um 90 Grad um die Szene (Kreisen), neigt sie um 45 Grad (Neigung), rollt sie um 45 Grad (Rollen), weitet die Linse um 30 Grad (Sichtfeld) oder verschiebt den Blickpunkt um einen halben Szenenradius (Verschieben). Der Höhenwinkel bleibt zwischen plus und minus 85 Grad und das Sichtfeld zwischen 15 und 110.

**Kameras aus einem Modell.** Hat ein Modell der Szene Kameras, stehen sie unter Kameras in den Modellen. Kamera … verwenden fügt eine als Kamera der Szene ein, mit dem Sichtfeld aus der Datei. Es ist die Lage, die die Kamera der Datei in Ruhe hat, relativ zur Mitte und Größe der ganzen Szene; eine Animation der Kamera wird nicht abgespielt, sie folgt dem Modell nicht, wenn du es später verschiebst, und eine Kamera, die keine perspektivische ist, lässt sich nicht benutzen.

**Am Layer.** Für einen Szenen-Clip hat das Clip-Fenster einen Abschnitt Kamera mit Kamera kreisen (plus und minus 180 Grad), Kamera neigen (plus und minus 60) und Kamera-Sichtfeld (plus und minus 30). Sie kommen zur Kamera der Szene dazu und sind Steuerziele (`layer/N/camera-orbit`, `camera-tilt`, `camera-fov`), MIDI, OSC, die Weboberfläche und die Spuren der Show-Timeline können sie also steuern; eine Kamerabewegung über die Zeit ist eine Spur mit Keys. 0 lässt die Kamera in Ruhe.

Der Schalter **Kamerabewegung in 3D-Szenen** unter Einstellungen, Leistung schaltet das alles ab: kein Gleiten, Rollen, Verschieben des Blickpunkts und keine Einstellungslänge, und die Kamera-Ziele und die drei Layer-Regler werden ignoriert. Schnitte und Zoom laufen weiter. Eine Szene, die nichts davon nutzt, wird wie bisher gespeichert und öffnet sich in älteren Programmen; eine, die es nutzt, braucht 0.69.0 oder neuer. Das ist eine virtuelle Kamera, die sich in der Szene bewegt; NyrexVJ folgt keiner echten, physischen Kamera.

## Gemeinsame 3D-Welten {#shared-worlds}

Normalerweise zeichnet jeder 3D-Layer seine eigene Szene, und der obere Layer deckt den unteren zu. In einer gemeinsamen Welt werden die Layer in einen Raum mit einem Tiefenpuffer gezeichnet, ihre Objekte verdecken sich also dort, wo sie sich überlappen, und das richtige liegt vorn, egal welcher Layer oben ist. Jeder Layer behält seine eigene Szene, seine eigene Animation und seine eigenen Musikreaktionen und behält Effekte, Mischmodus und Deckkraft, weil er weiter in ein eigenes Bild gezeichnet wird.

Im Clip-Fenster eines Szenen-Clips hat der Abschnitt Gemeinsame 3D-Welt die Auswahl 3D-Welt: Eigene Szene (der alte Weg) oder Welt 1 bis 4. Stell die Layer, die sich treffen sollen, auf dieselbe Welt. Der unterste sichtbare Layer der Welt ist der Besitzer: Seine Kamera, seine Lichter und sein Himmel gelten für alle. Die anderen Layer werden relativ zu ihm platziert, mit Weltposition X, Y und Z (in Größen des Besitzers, minus 4 bis 4), Weltdrehung (minus 180 bis 180 Grad) und Weltgröße (0,1 bis 4; 1 passt den Layer an die Größe des Besitzers an). Der Besitzer lässt sich genauso relativ zur Kamera verschieben. Die vier Regler für Position und Drehung sind Steuerziele (`layer/N/world-x`, `world-y`, `world-z`, `world-yaw`), MIDI, OSC, die Weboberfläche, Makros und die Show-Timeline können einen Layer also durch die Welt bewegen.

Was man wissen sollte: Eine durchscheinende Fläche mischt sich nur innerhalb ihres eigenen Layers mit dem, was dahinter liegt, nicht mit den Objekten eines anderen Layers. Ein Layer, der versteckt oder umgangen ist, eine Szene, die noch lädt, und ein Layer mit anderer Auflösung als der Besitzer zeichnen für sich allein. Ein Layer, der nicht der Besitzer ist, ignoriert seine eigene Kamera und seinen Zoom, weil eine Welt nur eine Ansicht hat. Szenen aus dem Clip Creator und glTF-Modelle benutzen die Lichter des Besitzers; die klassisch aussehenden eingebauten Szenen behalten ihre eigenen Lichter.

Der Schalter **Gemeinsame 3D-Welten** unter Einstellungen, Leistung schaltet das ab: Jeder Layer zeichnet wieder seine eigene Szene, egal auf welche Welt er gestellt ist. Ein Preset speichert die Weltwerte eines Layers nur, wenn sie nicht dem Standard entsprechen. Ein Beispiel liegt in `docs/examples/shared-3d-world`: ein Arm und ein Würfel, zwei Clips, die sich im Raum überlappen, und ein Preset, das sie in Welt 1 stellt.

## Geometrie-Graphen {#geometry-graphs}

Ein Geometrie-Graph baut eine 3D-Form in ein paar Schritten, statt eine der eingebauten Formen zu nehmen: Man startet mit einer Form, macht sie rau, verdreht sie, wiederholt sie im Kreis und lässt die Musik sie aufblähen. Er steckt im Clip Creator und ist ein eigener Graph, nicht der Node-Editor für Effekte.

Objekt hinzufügen, Geometrie-Graph fügt ein Objekt hinzu, das einen Graphen zeigt. Wähle im Ausklapp-Menü Graph einen aus oder drücke Neuer Graph; Graph duplizieren und Graph löschen tun, was sie sagen, und der Graph-Name lässt sich ändern. Darunter ist der Graph eine Liste von Nodes. Jede Zeile hat eine Art, einen oder zwei Eingänge (die Nodes davor) und ihre Werte; Node hinzufügen fügt eine Zeile an, Node entfernen nimmt eine weg. Das Eingangs-Menü bietet nur Nodes an, die keine Schleife ergeben. Eine Zeile unter der Liste zeigt Eckpunkte, Dreiecke und Instanzen des Ergebnisses und die Zeit, die es gedauert hat. Objekte, die denselben Graphen benutzen und darin einen Material-Node haben, teilen sich ein Mesh.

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

Der Graph wird einmal berechnet, wenn die Szene lädt, und das Ergebnis wird behalten, die Musik baut ihn also nie neu. Deshalb sind die Musik-Reaktionen auf das beschränkt, was der Shader kann. Wenn man im Editor einen Wert ändert, wird der Graph neu berechnet.

Ein Graph hat Grenzen: 48 Nodes, 200.000 Eckpunkte, 1.000.000 Indizes, 1.024 Instanzen und 4.000.000 gezeichnete Dreiecke pro Bild (die Dreiecke der Form mal die Instanzen). Jede Instanz ist ein eigener Zeichenaufruf, tausend Instanzen einer detailreichen Form sind also schwer; nimm für die Form, die du wiederholst, wenige Dreiecke. Wenn ein Graph eine Grenze überschreitet, in sich selbst zurückläuft, keine Ausgabe oder einen fehlenden Eingang hat, wird das Objekt weggelassen, die Meldung unter der Vorschau nennt den Node, und der Rest der Szene läuft weiter.

Der Schalter **Geometrie-Graphen** unter Einstellungen, Leistung schaltet das Ganze für Szenen aus, die ab dann geladen werden: Objekte mit einem Graphen werden weggelassen, und die Warnungen sagen es. Eine Szene mit einem Graphen wird als Version 5 gespeichert und braucht 0.71.0 oder neuer; eine ohne wird wie bisher gespeichert. Ein Beispiel liegt in `docs/examples/geometry-graph`: ein Ring aus 14 Steinen, der mit dem Kick wächst, und ein verdrehter Knoten, der mit dem Bass aufquillt.

Der Graph-Editor hat die Schaltfläche Zeichenfläche öffnen, die dieselben Nodes auf einer Fläche mit Verbindungen, Kommentaren, Suche sowie Kopieren und Einfügen zeigt. Das Verschieben der Nodes auf der Fläche baut das Mesh nicht neu.

## Vorlagen, Speichern und Benutzen {#creator-save}

Starte mit einer Vorlage (Menü Creator, Mit einer Vorlage starten, oder Öffnen im Fenster) oder mit einer leeren Szene über Neu. Speichern schreibt eine `.nyxclip`-Datei in den Ordner clips. Sie enthält die Szenenbeschreibung und als Kopien die .glb-Modelle und die PNG- oder JPEG-Texturen, die die Szene nutzt, bis zu 200 MiB, eine Datei reicht also, um eine Szene weiterzugeben. Sie erscheint dann in der Bibliothek unter Szenen als Scene: Name. Als Clip nutzen legt sie außerdem in die gewählte Zelle des Decks. Kopie speichern speichert die Szene unter einem neuen Namen.

In einer Szene lassen sich nur .glb-Modelle speichern. Eine .gltf-Datei, die getrennte Dateien braucht, steht in der Ansicht Dateien, lässt sich aber nicht nutzen. Rückgängig und Wiederherstellen funktionieren im Creator, solange er den Fokus hat. Eine ungespeicherte Szene liegt im Ordner recovery, falls das Programm unerwartet schließt.

# Text, Partikel und Effektketten {#generators}

Drei Werkzeuge, mit denen du eigene Inhalte ohne Shader machst: Text-Clips für Namen und Botschaften, Partikel-Clips für Funkeln, Schnee und Konfetti und Effektketten, die die Effekte einer Ebene speichern, damit du sie wieder verwenden kannst. Text und Partikel sind ganz normale Clips. Du legst sie in eine Zelle, spielst sie auf jeder Ebene, fügst Effekte hinzu, mischst sie über andere Ebenen und schickst sie wie jeden anderen Clip an alle Ausgänge.

## Das Fenster {#generators-window}

Creator, Text und Partikel... öffnet ein Fenster mit zwei Tabs, Text und Partikel. Creator, Effektketten... öffnet das Fenster für Ketten, und dasselbe Fenster öffnet sich über die Schaltfläche Effektketten... unter den Effekt-Slots einer Ebene oder des Masters.

- Oben im Tab Text öffnest du einen gespeicherten Text oder beginnst einen neuen, und oben im Tab Partikel beginnst du mit einem der eingebauten Clips oder einer Datei, die du gespeichert hast. Darunter sind die Einstellungen, daneben eine Live-Vorschau, die auf die laufende Musik reagiert.
- Als Clip speichern schreibt die Datei und legt den Clip kurz darauf in der Bibliothek unter dem Filter Generatoren ab. Läuft der Clip schon auf einer Ebene, wechselt er beim Spielen zur gespeicherten Fassung.
- Löschen entfernt eine Datei nach einer Rückfrage, und Ordner öffnen zeigt den Ordner mit deinen Dateien.

![Der Tab Text im Fenster Text und Partikel mit einer Vorschau](generators.webp)

## Text-Clips {#text-clips}

Ein Text-Clip zeigt einen Text mit durchsichtigem Hintergrund, die Ebene darunter bleibt also um die Buchstaben herum sichtbar. Er wird als kleine Datei im Ordner `texts` gespeichert und erscheint in der Bibliothek als Text: Name.

| Einstellung | Was sie tut |
| --- | --- |
| Das Textfeld | Bis zu 1000 Zeichen und 40 Zeilen. Zeilenumbrüche bleiben, wo du sie setzt |
| Schrift | Die Schriften, die NyrexVJ gefunden hat, und deine eigenen Schriften aus dem Schriften-Ordner |
| Größe | Wie hoch der Text ist, als Anteil der Bildhöhe |
| Waagerechte und senkrechte Ausrichtung | Links, Mitte, Rechts und Oben, Mitte, Unten |
| Zeilenabstand, Buchstabenabstand, Paarweises Kerning | Abstand zwischen Zeilen, zwischen Buchstaben und das feine Einpassen von Buchstabenpaaren |
| Umbruchbreite | Zeilen brechen bei dieser Breite um. Bei 0 wird der Text nicht umbrochen |
| Position X und Y, Schatten | Wo der Text sitzt und wie stark der Schatten ist |
| Farbe | Die Farben der Ebene, Weiß oder Regenbogen |
| Animation, Animationstempo, Animationsstärke | Keine Animation, Schreibmaschine, Einblenden, Nach oben gleiten, Welle, Pulsieren, Dem Audiopegel folgen oder Hüpfen, und wie schnell und wie stark |

Die Animationen laufen nach der Uhr von NyrexVJ, bleiben also im Takt des Beats. Dem Audiopegel folgen lässt den Text mit der Musik wachsen.

> Tip: Mach einen Text nur mit einem Namen, leg ihn auf die oberste Ebene und passe ihn mit der Deckkraft und dem Mischmodus dieser Ebene ins Bild ein. Alles, was die Ebene bietet, geht auch für Text.

## Schriften und Zeichen {#text-fonts}

Leg deine eigenen `.ttf`-, `.otf`- oder `.ttc`-Dateien in den Ordner `fonts` (die Schaltfläche Schriften-Ordner öffnen zeigt ihn). NyrexVJ nutzt außerdem die Schriften deines Systems. Text wird als Unicode gelesen, Umlaute, Akzente, Symbole wie eine Musiknote, Griechisch, Kyrillisch und japanische oder chinesische Zeichen sind also möglich, solange die gewählte Schrift sie enthält.

> Note: Ein Zeichen, das die Schrift nicht hat, erscheint als Fragezeichen, und das Fenster sagt es dir. Wechsle zu einer anderen Schrift oder füge eine hinzu, die das Zeichen hat. NyrexVJ macht keinen Textsatz: Ligaturen, arabische und indische Schriften, Schrift von rechts nach links und farbige Emojis werden nicht unterstützt. Schriften liest eine kleine Bibliothek, die nicht für feindliche Dateien geschrieben ist, also nimm nur Schriften, denen du vertraust.

## Partikel-Clips {#particle-clips}

Ein Partikel-Clip zeigt viele kleine weiche Punkte, die an einem Ort entstehen, sich bewegen und verblassen. Sechs Clips kommen mit dem Programm (Sparks, Snow, Embers, Fountain, Confetti und Bubbles). Deine eigenen werden im Ordner `particles` gespeichert und erscheinen in der Bibliothek als Particles: Name.

| Gruppe | Einstellungen |
| --- | --- |
| Ausstoß | Partikel pro Sekunde, Stoß bei jedem Beat, Lebensdauer und ihre Abweichung |
| Bewegung | Geschwindigkeit und ihre Abweichung, Richtung, Streuung, Schwerkraft, Luftwiderstand, Turbulenz, Wirbel |
| Look | Größe, Größe am Ende, Größen-Abweichung, Einblenden, Weichheit, Farbe, Licht addieren (Leuchten) |
| Quelle | Form (Punkt, Reihe, Ring, Rechteck), Ursprung X und Y, Ausdehnung |
| Musik | Pegel fügt Partikel hinzu, Pegel vergrößert Partikel, Pegel beschleunigt Partikel |
| Weiteres | Zufallswert, Neustart, Abspielen |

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

> Hinweis: Ist die Einstellung aus, kann der Grafiktreiber es nicht, lassen sich die Shader nicht übersetzen oder meldet der Treiber einen Fehler, läuft der Clip mit weniger Partikeln auf dem Prozessor, und das Fenster sagt warum. Die Show hält nie an. Auf dem Prozessor sieht ein GPU-Clip dünner aus, weil viel weniger Partikel hineinpassen. Dieselbe Datei und derselbe Zufallswert ergeben auf demselben Rechner dasselbe Bild. Eine andere Grafikkarte kann sich in den letzten Stellen unterscheiden.

## Grenzen, die die Show schützen {#generator-limits}

Text und Partikel können den Rechner nie übernehmen. Eine Datei kann keine dieser Grenzen anheben, und ein Clip, der auf keiner Ebene liegt, kostet nichts.

| Was | Grenze |
| --- | --- |
| Gleichzeitig lebende Partikel | Einstellungen, Leistung, Text und Partikel, Partikel-Obergrenze pro Ebene: 64 bis 16.384, Voreinstellung 2048. Bei je 24 Byte sind 16.384 Partikel 384 KiB Grafikspeicher |
| Neuere Partikel, wenn die Grenze erreicht ist | Werden verworfen, und das Fenster zeigt, wie viele, damit das Bild flüssig bleibt |
| Ein Text | Bis zu 1000 Zeichen, 40 Zeilen und ein Bild der Buchstaben von höchstens 4 MiB, im Hintergrund gemacht, damit ein langer Text die Show nie anhält |
| GPU-Partikel | Einstellungen, Leistung, Text und Partikel, Grafikspeicher für GPU-Partikel: 8 bis 512 MB, 64 Byte je Partikel, bis zu 1.048.576 je Clip und 200.000 neue Partikel pro Sekunde |
| Dateien | je 32 KiB, 64 je Art, Namen bis 64 Byte |

> Warning: Ist eine Text- oder Partikeldatei beschädigt oder lässt sich die Schrift nicht lesen, bleibt nur dieser Clip leer und sagt warum. Die Ebenen darunter spielen weiter. Einstellungen, Leistung, Text und Partikel können alle diese Clips aus der Bibliothek ausblenden.

## Effektketten {#effect-chains}

Eine Kette sind die vier Effekte einer Ebene oder des Masters, gespeichert mit ihren Einstellungen und ihrer Reaktion auf die Musik. Sie ist ein Rezept für die vier Effekt-Slots, die es schon gibt, keine neue Art von Effekt.

1. Stell die Effekte einer Ebene ein und drück dann Effektketten... unter den Effekt-Slots.
2. Gib unter Aktuelle Effekte als Kette speichern einen Namen und eine Kurzbeschreibung ein und drück Kette speichern.
3. Um eine Kette später zu nutzen, wähl unter Gilt für die Ebene oder den Master, wähl die Kette aus und drück Anwenden. Sie ersetzt die vier Slots dieser Ebene, und Strg+Z macht es rückgängig.
4. Nach Name, Beschreibung oder Effekt suchen findet Ketten, und die Vorschau zeigt die gewählte Kette auf einem Testbild, bevor du sie anwendest. Löschen fragt vorher nach.

Exportieren kopiert eine Kette an einen Pfad, den du eintippst, und Importieren liest eine `.nyxchain`-Datei von einem Pfad. Benutzt eine Kette einen Effekt, den es auf deinem Rechner nicht gibt, zum Beispiel einen Node-Effekt von jemand anderem, nennt das Fenster ihn, behält die anderen Effekte und lässt den Slot leer. Eine Kettendatei sind Daten: Sie wird beim Lesen geprüft, und nichts darin wird je ausgeführt.

![Das Fenster Effektketten mit der Liste, der Suche und der Vorschau](effect-chains.webp)

## Dateien und Weitergeben {#generator-files}

Alles in diesem Kapitel ist eine kleine Textdatei im Datenordner. Du kannst sie auf einen anderen Rechner kopieren oder einem Freund schicken.

| Datei | Ordner | Was sie enthält |
| --- | --- | --- |
| `.nyxtext` | `texts` | Einen Text-Clip |
| `.nyxpart` | `particles` | Einen Partikel-Clip |
| `.nyxchain` | `chains` | Eine Kette aus vier Effekten |
| `.ttf`, `.otf`, `.ttc` | `fonts` | Deine eigenen Schriften |

Show-Pakete packen diese Dateien noch nicht ein. Der Plan eines Exports nennt Text- und Partikel-Clips als Clips, die der andere Rechner haben muss, kopiere die Dateien also von Hand.

# Der Node-Effekt-Editor {#nodes}

## Was er macht {#nodes-what}

Der Node-Editor baut deine eigenen Effekte ohne Code. Du verbindest Nodes für Bilder, Audio, Beats, LFOs, Mathe, Farbe, Verzerrung, Rauschen und Formen, und NyrexVJ macht aus dem Graphen einen einzigen Shader. Das Ergebnis ist ein normaler Effekt: Er steht in der Bibliothek als Node: Name, passt in jeden Slot eines Layers oder des Masters, hat bis zu vier Regler und kann die Makros, das Audio und den Beat lesen. Ein Node-Effekt kostet so viel wie derselbe Effekt von Hand geschrieben.

## Schnellstart {#nodes-quick}

1. Öffne den Editor über Creator, Node-Effekt-Editor, oder über Nodes bearbeiten unter einem Node-Effekt im Effekt-Rack.
2. Drück Neu, oder Beispiele erstellen für vier fertige Effekte: Wavy Rainbow, Mirror Swirl, Kick Pulse und Trails.
3. Klick mit rechts in den Graphen und such einen Node. Zieh von einem Ausgangs-Pin rechts an einem Node zu einem Eingangs-Pin links an einem anderen, um sie zu verbinden. Der Output-Node ist das Ende jedes Effekts.
4. Der Effekt wird nach jeder Änderung einen Moment später gespeichert und neu gebaut. Die Statuszeile zeigt, ob er kompiliert, wie oft er das Bild liest und die Meldung auf dem Node, der falsch ist. Eine ungültige Änderung lässt den letzten guten Shader weiterlaufen.
5. Drück Zu Layer hinzufügen, um den Effekt auf dem gewählten Layer zu nutzen.

![Der Node-Effekt-Editor mit einem Graphen aus verbundenen Nodes](node-editor.webp)

## Im Graphen arbeiten {#nodes-graph}

| Aktion | So geht es |
| --- | --- |
| Node hinzufügen | Rechtsklick auf leere Fläche, zum Suchen tippen, Node anklicken |
| Verbinden | Von einem Ausgangs-Pin auf einen Eingangs-Pin ziehen |
| Verbindung entfernen | Einen verbundenen Eingang wegziehen, oder rechts auf den Node klicken und Eingänge trennen wählen |
| Wert ändern | Das Wertefeld ziehen, oder doppelklicken und eine Zahl tippen |
| Node löschen | Wählen und Entf oder Rücktaste drücken |
| Duplizieren | Strg+D oder Rechtsklick, Duplizieren |
| Ansicht verschieben | Mittlere Maustaste, oder auf leerer Fläche ziehen |
| Ansicht zoomen | Strg und das Mausrad zoomt zur Maus hin; `=` und `-` zoomen hinein und heraus, `0` geht zurück auf 100 Prozent |
| Rückgängig und Wiederherstellen | Strg+Z und Strg+Y |
| Aufräumen | Die Schaltfläche Anordnen setzt die Nodes in Spalten von den Eingängen zum Ausgang |
| Mehrere wählen | Strg+Klick auf Nodes, oder Strg+Klick oder Umschalt+Ziehen auf leerer Fläche für einen Rahmen |
| Kopieren, Ausschneiden, Einfügen | Strg+C, Strg+X, Strg+V |
| Gruppieren | Auswahl gruppieren oder Strg+G; Doppelklick auf einen Gruppen-Node öffnet ihn, Zurück verlässt ihn |
| Kommentar | Rechtsklick auf leere Fläche, Kommentar hinzufügen |

Eine Zahl kann einen Vektor oder eine Farbe speisen, und eine Farbe kann eine Farbe mit Alpha speisen. Eine Verbindung, die eine Schleife ergäbe oder sich nicht umwandeln lässt, wird beim Loslassen abgelehnt.

## Gruppen, Kommentare, Kopieren und Einfügen {#nodes-groups}

Eine Gruppe macht aus ein paar Nodes einen einzigen Node. Wähle die Nodes, drück Auswahl gruppieren (Strg+G) und gib der Gruppe einen Namen. Der Gruppen-Node hat die Ein- und Ausgänge, die die gewählten Nodes zum Rest des Graphen hatten. Doppelklick auf einen Gruppen-Node öffnet ihn zum Arbeiten, mit Zurück verlässt du die Gruppe wieder. In einer Gruppe sind Group-Input-Nodes die Eingänge des Gruppen-Nodes und Group-Output-Nodes seine Ausgänge; der Standardwert eines Zahlen-Eingangs ist der Wert, der am Gruppen-Node steht. Deine Gruppen listet die Gruppen des Effekts, und du kannst eine beliebig oft einsetzen. Eine Gruppe wird in der Datei des Effekts gespeichert, also nimmt das Kopieren der Datei die Gruppen mit. Ein Effekt mit Gruppen ist weiterhin ein einziger Shader.

Ein Kommentar ist ein farbiger Kasten mit kurzem Text, der sagt, was ein paar Nodes tun. Rechtsklick auf leere Fläche und Kommentar hinzufügen wählen, doppelklicken ändert den Text, an der Ecke ziehen macht ihn größer. Der Ereignis-Graph und der Geometrie-Graph haben dieselben Kommentare.

Strg+C, Strg+X und Strg+V kopieren, schneiden und fügen die gewählten Nodes über die Zwischenablage des Systems ein, auch in einen anderen Effekt oder ein anderes NyrexVJ. Die Suche im Hinzufügen-Menü findet einen Node anhand von Teilen seines Namens.

## Übergänge aus Nodes {#nodes-transitions}

Neu, Neuer Übergang macht einen Graphen mit den Nodes From Picture, To Picture und Progress. From Picture und To Picture sind die Bilder, die der Übergang verlässt und zu dem er geht, und Progress läuft von 0 bis 1, solange der Übergang läuft. Ein neuer Graph mischt beide nach dem Fortschritt. Der Übergang wird als `.nyxtr`-Datei gespeichert, und eine Shader-Datei mit demselben Namen landet im Shader-Ordner. So steht er in der Übergangsliste unter Eigene Übergänge und wird gezeichnet wie ein selbst geschriebener, auch mit dem Ausweichen auf eine einfache Überblendung, wenn der Shader ausfällt. Die Statuszeile sagt Der Übergang lässt sich kompilieren, wenn der Graph vollständig ist.

## Die 68 Nodes {#nodes-catalogue}

Die Nodes sind in Gruppen geordnet: Input (Bild, vorheriges Bild für Feedback, Position, Zeit, Beat, Audio, Spektrum, Wellenform, Regler, Makros, LFO und Konstanten), Maths, Vector, Colour, Distort, Noise, Shape, Filter und Output. Nodes lesen das Bild, die Audio-Analyse, den Beat, die acht Makros und vier Regler. Ein LFO-Node läuft im Shader auf der Beat-Clock und folgt der Sync-Quelle ganz ohne Prozessorarbeit. Der vollständige Katalog mit jedem Eingang und jeder Option steht in docs/NODES.md des Projekts. Drei weitere Nodes (From Picture, To Picture, Progress) gibt es nur in Übergangs-Graphen, und acht Group-Input- und Group-Output-Nodes nur innerhalb einer Gruppe.

## Regler, Weitergeben und Grenzen {#nodes-share}

Jeder Effekt hat vier Regler. Unter Effekt-Regler gibst du jedem eine Beschriftung und einen Standardwert, und ein Regler ohne Beschriftung wird nicht angezeigt. Effekte werden als `.nyxfx`-Dateien im Ordner `nodes` des Datenordners gespeichert. Schick die Datei an einen Freund, oder zieh eine Datei auf das NyrexVJ-Fenster, um sie zu importieren.

Ein Graph darf das Bild höchstens 64 Mal lesen. Eine Datei kann 16 Gruppen enthalten, bis zu 4 Ebenen tief ineinander, dazu 32 Kommentare, und nach dem Einsetzen der Gruppen höchstens 384 Nodes. Werte, die du in einen Eingang ohne Verbindung tippst, werden fest in den Shader eingebaut.

> Hinweis: Der Node-Editor wurde mit Skripten und auf einem Software-Renderer getestet. Wenn auf deiner Grafikkarte etwas falsch aussieht, melde es bitte auf GitHub.

# Live-Quellen: Spout, NDI und Kameras {#live-sources}

## Spout-Eingang {#spout-input}

Vier Clips, Spout Input 1 bis 4, zeigen das Bild, das ein anderes Programm über Spout sendet, zum Beispiel Unreal Engine, TouchDesigner oder ein Spiel. Leg einen in eine Zelle, wähl ihn und such den Sender im Clip-Fenster aus. Automatisch nimmt den ersten Sender, der nicht die Ausgabe von NyrexVJ selbst ist.

Das Bild wird ohne Strecken in den Layer eingepasst und läuft wie jeder Clip durch die Layer-Effekte. Es verbindet sich neu, wenn der Sender zurückkommt, und zeigt einen Platzhalter, solange keiner da ist. Kommt das Bild auf dem Kopf an, hak Bild vertikal spiegeln an. Spout funktioniert nur unter Windows.

## NDI-Eingang {#ndi-input}

Vier Clips, NDI Input 1 bis 4, zeigen das Bild eines anderen Programms oder Computers im Netzwerk. NDI-Sender werden automatisch aufgelistet. Automatisch nimmt den ersten Sender, der nicht die Ausgabe von NyrexVJ ist. NDI braucht die NDI-Runtime, die NyrexVJ nicht mitliefert. Installiere die kostenlosen NDI Tools von ndi.video. Das Clip-Fenster hat eine Schaltfläche zur Download-Seite.

## Kameras und Capture-Karten {#cameras}

Vier Clips, Camera 1 bis 4, zeigen eine Webcam oder eine Capture-Karte. Das Clip-Fenster listet die Kameras mit einer Schaltfläche Aktualisieren. Auflösung und Bildrate sind Anfragen an das Gerät, und Kameras antworten mit ihrem nächstliegenden Modus. Kameras brauchen die FFmpeg-Bibliotheken samt der Geräte-Bibliothek.

## Netzwerk-Streams: RTSP, SRT und UDP {#network-streams}

Vier Clips, Stream Input 1 bis 4, zeigen einen Video-Stream aus dem Netzwerk, zum Beispiel von einer IP-Kamera (RTSP), einem Encoder oder einem anderen Computer (SRT) oder von einem Programm, das MPEG-TS-Pakete schickt (UDP). Sie sind standardmäßig aus. Wähle einen Stream-Input-Clip und setze im Clip-Fenster den Haken bei Netzwerk-Stream-Eingänge erlauben. Solange der Haken fehlt, wird keine Verbindung aufgebaut und kein Port geöffnet.

Gib die Adresse im Feld Adresse ein und drücke Enter. NyrexVJ nimmt nur drei Arten von Adressen an: rtsp:// (wird über TCP gelesen, mit Benutzername und Passwort in der Adresse, falls die Kamera sie braucht), srt:// und udp://. Beispiele: rtsp://192.168.1.20:8554/live, srt://host:9000, srt://192.168.1.5:9000?mode=listener und udp://@192.168.1.5:5000. Alles andere, etwa eine Datei, eine Webseite oder ein Befehl, wird mit einer Meldung abgelehnt. Ein Passwort in der Adresse wird im Fenster und im Log versteckt. Das Passwort und eine SRT-Passphrase werden in der separaten Datei stream_secrets.json im Datenordner gespeichert und nicht in settings.json. Gib diese Datei nicht weiter.

Eine UDP-Adresse und eine SRT-Adresse mit mode=listener öffnen einen Port an diesem Computer und warten auf einen Sender. Nenne in der Adresse die Adresse einer einzelnen Netzwerkkarte (udp://@192.168.1.5:5000) oder nimm 127.0.0.1, wenn der Sender auf diesem Computer läuft. Eine Adresse ohne Host, etwa udp://@:5000, würde auf jeder Netzwerkkarte lauschen. Sie wird mit einer Meldung und einer Schaltfläche, Nur dieser Computer, abgelehnt, die sie auf 127.0.0.1 ändert; das Kontrollkästchen Auf allen Netzwerkadressen lauschen neben der Adresse erlaubt sie. Eine Einstellungsdatei, die so eine Adresse schon enthält, läuft unverändert weiter. Das Clip-Fenster zeigt den Port in Orange. Jeder, der den Computer über diesen Port erreicht, kann ein Bild schicken. Nutze das nur in einem Netzwerk, dem du vertraust, und gib den Port in der Firewall bewusst frei. Wenn es geht, lass NyrexVJ lieber selbst eine Verbindung zum Sender aufbauen.

Das Profil bestimmt, wie viel Verzögerung du in Kauf nimmst. Niedrige Latenz hält fast keinen Puffer und kann in einem schlechten Netz ruckeln. Ausgewogen ist der Standard. Weich puffert etwa eine Sekunde und fängt Schübe ab. Im Clip-Fenster stehen der Zustand, die Größe, der Codec, die Bildrate, die Verzögerung vom Dekodieren bis zum Upload, der Jitter und die Zahl der Aufholsprünge. Fällt der Stream zu weit zurück, springt NyrexVJ zum nächsten Keyframe und zählt einen Aufholsprung. Hört der Sender auf, bleibt das letzte Bild oder der Platzhalter stehen und der Eingang verbindet sich von selbst neu.

Ein Stream hat hier keinen Ton, nur das Bild. HDR- und 10-Bit-Streams werden ohne Tone Mapping als normales 8-Bit-Video gezeigt. Streams sind bewusst begrenzt: nur Video, die Codecs H.264, H.265, AV1, MJPEG, MPEG-2, VP8 und VP9 und höchstens 8192 Pixel pro Seite. Ein Stream außerhalb dieser Grenzen wird mit einer Meldung abgelehnt. Der Eingang braucht die FFmpeg-Bibliotheken, und der FFmpeg-Build muss das Protokoll enthalten, zum Beispiel SRT.

NyrexVJ wurde mit erzeugten Sendern (FFmpeg und ein kleiner Testserver) auf einem Computer getestet, nicht mit echten Kameras, einem echten Netzwerk, Windows oder neben VRChat. Teste deinen Stream vor der Show. Die NDI-Einstellungen zeigen jetzt, welche Version die NDI-Runtime meldet, oder dass sie keine meldet. Die Einzelheiten, die Zahlen und die Grenzen stehen in docs/STREAMS.md des Projekts.

## Netzwerk-Ausgabe: SRT und RTSP {#network-output}

Seit 0.93.0 kann NyrexVJ das Bild des Hauptausgangs als Video-Stream an einen anderen Computer oder an einen Streaming-Server schicken. Die Funktion ist standardmäßig aus und startet nie von selbst, auch nicht, wenn eine Adresse gespeichert ist: Du drückst Netzwerk-Ausgabe starten (Einstellungen, Ausgabe, Netzwerk-Ausgabe, oder im Menü Ausgabe). Solange sie aus ist, gibt es keinen Encoder, keinen Thread und keine Verbindung.

Gib die Adresse im Feld Adresse ein und drücke Enter. Es gibt drei Arten von Adressen:

- srt://empfaenger:9000. NyrexVJ verbindet sich mit einem Empfänger, der schon wartet (SRT-Caller).
- srt://:9000?mode=listener. NyrexVJ öffnet den Port und wartet, bis sich ein Empfänger verbindet (SRT-Listener). Das öffnet einen Port an diesem Computer. Nutze es nur in einem Netzwerk, dem du vertraust, und gib den Port in der Firewall bewusst frei. Das Fenster zeigt den Port in Orange.
- rtsp://server:8554/live. NyrexVJ sendet über TCP an einen RTSP-Server, der schon läuft, zum Beispiel MediaMTX. Die Adresse braucht einen Pfad und nimmt keine Optionen an.

NyrexVJ startet selbst keinen RTSP-Server. Man kann also nicht mit rtsp:// direkt von NyrexVJ abrufen. Wenn Zuschauer das Bild per RTSP abholen sollen, sende an einen Server und lass die Zuschauer den Server öffnen. udp:// und alle anderen Adressen werden mit einer Meldung abgelehnt. Ein Passwort in der Adresse wird im Fenster und im Log versteckt und in stream_secrets.json statt in settings.json gespeichert.

Das Profil bestimmt, wie viel Verzögerung du in Kauf nimmst. Niedrige Latenz nutzt eine SRT-Latenz von 120 ms, alle halbe Sekunde ein Keyframe und eine Warteschlange von 3 Bildern und lässt bei schwacher Verbindung früher Bilder weg. Ausgewogen nutzt 250 ms, eine Sekunde und 6 Bilder. Weich nutzt 800 ms, zwei Sekunden und 10 Bilder und verträgt mehr Verluste. Codec bietet H.264 an und, wenn Grafikkarte und FFmpeg-Build es können, H.264 und HEVC auf der Grafikkarte; was auf diesem Computer nicht funktioniert, steht nicht in der Liste. Größe, Bildrate und Qualität bestimmen den Stream. Die Seite zeigt die zu erwartende Bitrate.

Das Bild ist dasselbe wie bei der Aufnahme: das Hauptbild in der gewählten Größe, ohne Transparenz. Es gibt keinen Ton. Der Encoder ist der der Aufnahme, deshalb gilt alles, was die Aufnahme zu Formaten und zur Grafikkarte sagt, auch hier.

Bricht die Verbindung ab oder ist noch kein Empfänger da, läuft NyrexVJ weiter und versucht es von selbst neu, nach 0,5 s, 1 s, 2 s und so weiter bis höchstens alle 10 s. Ohne Verbindung werden gar keine Bilder aufgenommen, es staut sich nichts und die Show wird nicht langsamer. Ist die Verbindung wieder da, beginnt der Stream mit einem Keyframe, damit ein Empfänger sofort ein Bild zeigen kann. Ein Empfänger, der einige Sekunden keine Daten annimmt (je nach Profil 1,5, 3 oder 6 s), gilt als verloren. Die Seite zeigt den Zustand (Verbinde, Warte auf einen Empfänger, Sendet, neuer Versuch in), die Zahl der Neuverbindungen, wie viel gesendet wurde und wie viele Bilder nicht gesendet wurden. Bei SRT wird ein Empfänger, der verschwindet, ohne die Verbindung zu schließen, erst nach etwa 5 Sekunden bemerkt.

Video-Verbindungen, unter der Netzwerk-Ausgabe auf derselben Seite, zeigt drei Dinge getrennt: die Netzwerk-Ausgabe, NDI (die Version, die die NDI-Runtime meldet, und dass der NDI-Code nur mit einer Ersatz-Bibliothek geprüft wurde) und SDI. Es gibt in dieser Version keine SDI-Ausgabe. Sie braucht das Blackmagic-SDK, dessen Lizenz es NyrexVJ nicht erlaubt, es mitzuliefern, ein FFmpeg mit DeckLink-Unterstützung und eine DeckLink-Karte; NyrexVJ zeigt nur, ob das gefundene FFmpeg DeckLink-Unterstützung enthält.

NyrexVJ wurde mit FFmpeg als Empfänger und einem kleinen, für den Test geschriebenen RTSP-Server getestet, auf einem Computer mit Software-OpenGL, nicht mit einem echten Netzwerk, einem echten Streaming-Server wie MediaMTX, einer echten NDI-Runtime, einer SDI-Karte, Windows oder neben VRChat. Die Verzögerung zwischen einem Bild in NyrexVJ und demselben Bild beim Empfänger lag auf diesem Computer bei etwa 0,3 s (Niedrige Latenz), 0,45 s (Ausgewogen) und 1 s (Weich); auf einer echten Grafikkarte sind kürzere Zeiten zu erwarten. Teste deine Verbindung vor der Show. Die Einzelheiten, die Zahlen und die Grenzen stehen in docs/STREAM_OUTPUT.md des Projekts.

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

Eine Quelle wird geöffnet, wenn ein Layer ihren Clip zeigt, und drei Sekunden nach der letzten Nutzung geschlossen, sie kostet also nichts, solange sie nicht gebraucht wird. Die Einzelheiten und was noch nicht getestet wurde, etwa echte Capture-Karten, stehen in docs/LIVE.md des Projekts.

> Hinweis: Die ersten Live-Quellen von NyrexVJ wurden nur mit Testquellen und einem Software-Aufbau geprüft. Wenn du eine echte Capture-Karte oder ein großes NDI-Netzwerk nutzt, teste deinen Aufbau vor der Show.

# Ausgänge, Mapping und OBS {#outputs}

## Das Bild an OBS schicken {#obs}

Spout gibt das fertige Bild unter Windows ohne Bildschirmaufnahme an OBS weiter. Du richtest es einmal in diesen Schritten ein.

1. Hak in NyrexVJ im Menü Ausgabe oder unter Einstellungen, Ausgabe Per Spout an OBS senden an und wähl einen Sendernamen.
2. Installiere in OBS einmalig das obs-spout2-plugin.
3. Füge eine Quelle namens Spout2 Capture hinzu und wähl den Sender aus der Liste.

Spout funktioniert nur unter Windows. Das Ausgabefenster mit einer Fensteraufnahme in OBS bleibt eine Alternative, ebenso NDI. Über NDI senden im Menü Ausgabe schickt das Hauptbild über das Netzwerk an OBS mit NDI-Plugin, Resolume, vMix oder den NDI Studio Monitor.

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

Einstellungen, Ausgabe hat einen Tab für jeden von bis zu vier Ausgängen. Ausgang 1 ist immer in Benutzung, die Ausgänge 2 bis 4 schaltest du mit Diesen Ausgang verwenden ein. Jeder Ausgang hat sein eigenes Display, Öffnen und Schließen, Vollbild oder Fenster und ein Testbild. `F11` schaltet den Vollbildmodus für alle offenen Ausgänge um, und `Esc` verlässt ihn. Zwei Ausgänge auf demselben Display bekommen eine Warnung, weil sie übereinander lägen.

Ein Ausgang merkt sich sein Display nicht nur per Nummer, sondern auch per Name und Größe, und findet es deshalb wieder, wenn sich die Reihenfolge deiner Displays ändert. Verschwindet ein Display, während ein Ausgang darauf im Vollbild läuft (ein Beamer verliert den Strom, ein Kabel fällt heraus), verlässt das Ausgabefenster den Vollbildmodus und wartet in einem Fenster, die Statusleiste zeigt orange Ausgabe-Bildschirm fehlt und eine Meldung erscheint. NyrexVJ schiebt einen Vollbild-Ausgang nie von selbst auf ein anderes Display. Ist das Display wieder da, geht das Fenster dort erneut in den Vollbildmodus. Die Ausgabe-Seite zeigt unter der Display-Liste orange Bildschirm fehlt und behält die Einstellung, ein nur kurz ausgeschaltetes Display ist danach also noch gewählt. Ein Fenster, das nicht im Vollbild sein soll, bleibt unberührt. Zwei Displays mit genau demselben Namen lassen sich am Namen nicht unterscheiden; dann entscheiden Position und Größe, und bleibt nur eines von ihnen übrig, können Ausgänge, die auf einem der beiden lagen, darauf landen, was die Warnung Gleicher Bildschirm wie anzeigt. Venue-Setups tragen nur die Display-Nummer. Getestet wurde das, indem das einzige Display eines virtuellen X-Servers aus- und wieder eingeschaltet wurde, nicht durch das Abziehen eines echten Beamers.

![Die Seite Ausgabe in den Einstellungen](settings-output.webp)

## Wenn das Fenster minimiert oder bewegt wird {#minimized}

Das Bild bleibt nicht stehen, wenn du das Hauptfenster minimierst. Die Engine und jede Ausgabe (die Ausgabefenster, Spout, NDI, die Aufnahme, der Netzwerk-Sync, MIDI und OSC) laufen weiter; nur die Oberfläche wird nicht gezeichnet, das spart Arbeit. Unter Windows läuft außerdem eine eigene Schleife des Systems, solange du das Fenster ziehst, seine Größe änderst oder ein Menü offen hältst, und die Schleife des Programms steht in dieser Zeit still. Seit 0.78.1 hängt sich NyrexVJ über das Fenster selbst in diese Schleife (ein Zeitgeber des Fensters und die Nachrichten über seine Position) und hält die Engine am Laufen, die Ausgaben gefüttert und die Oberfläche gezeichnet, höchstens alle 4 Millisekunden. Nach jeder solchen Schleife steht im Protokoll (`nyrexvj.log`) eine Zeile wie `Window move or menu loop: 214 frames in 3.40 s, longest gap 31 ms`. Der Windows-Teil wurde von den Build-Servern übersetzt, aber noch nicht auf einem echten Windows-PC ausgeführt. Bleibt eine Ausgabe stehen, während du das Fenster bewegst, sag es den Maintainern und hänge diese Zeile an.

## Slices und Bildausschnitt {#slices}

Ein Ausgang enthält bis zu acht Slices. Ein Slice zeigt einen Teil des Bildes in einem Teil des Ausgangs. Slice hinzufügen, Duplizieren und Entfernen verwalten sie. Der Bildausschnitt legt fest, welchen Teil der Komposition ein Slice zeigt, als Links, Oben, Breite und Höhe in Prozent oder mit den Schaltflächen Ganzes Bild und den vier Hälften. So verteilst du ein Bild auf mehrere Projektoren. Ganzes Fenster füllen streckt es, Horizontal spiegeln und Vertikal spiegeln drehen es für Rückprojektion.

## Slice-Layouts {#slice-layouts}

Ein Slice-Layout ist ein gespeicherter Satz von Bildausschnitten, zum Beispiel links, Mitte und rechts, den du auf jedem Ausgang wieder verwenden kannst. Öffne Einstellungen, Ausgabe, Slice-Layouts. Sieben Layouts sind eingebaut: Ganzes Bild, Links und rechts, Oben und unten, Drei Spalten, Drei Zeilen, Vier Viertel und Mitte und zwei Seiten. Unter der Liste zeigt das Fenster, wie viel vom Bild das Layout abdeckt und wie viel doppelt abgedeckt ist.

Bildausschnitte verwenden setzt den Bildausschnitt, den Namen und die Sichtbarkeit der Slices des gewählten Ausgangs der Reihe nach und fügt Slices hinzu, wenn das Layout mehr braucht (bis zu acht). Slices nach dem letzten des Layouts bleiben, wie sie sind. Verwenden und andere Slices entfernen entfernt sie samt Verzerrung, Maske und Farbe. Die Ecken, die Verzerrung, die Masken, die Farbe und die Überblendung der Slices, die es schon gibt, werden nicht verändert, und ein Layout stellt keine Kantenüberblendung für sich überlappende Slices ein.

Slices als Layout speichern merkt sich die Namen und Bildausschnitte der Slices dieses Ausgangs unter einem Namen, den du tippst. Deine eigenen Layouts stehen in `slicelayouts.json` im Datenordner, sie gehören nicht zu einem Venue-Setup, und ein Venue-Setup speichert weiter die fertigen Slices. Ein Slice zeigt immer ein Rechteck des Bildes. Für eine andere Form nimm die Maske des Slices.

## Ecken, Verzerrung und Masken {#warp-masks}

Die Zeichenfläche zeigt den Ausgang so, wie ihn der Projektor zeichnet. Zieh an den orangen Quadraten, um die vier Ecken zu verschieben, damit ein Projektor, der schräg steht, auf eine Wand passt. Zieh an den runden Punkten, um das Bild zu biegen. Verzerrungspunkte stellt das Raster von 2 x 2 bis 17 x 17 ein. Ecken zurücksetzen und Verzerrung zurücksetzen gehen zurück zum einfachen Rechteck.

Eine Maske schneidet einen Slice auf eine Form zu, zum Beispiel um einen Pfeiler oder ein Bühnenbild. Sie ist ein Polygon mit 3 bis 32 Punkten, das gekrümmte Kanten haben kann, eine Form, die du frei mit der Maus zeichnest, oder ein Bild wie eine PNG-Datei. Weiche Kante verwischt den Rand, und Invertieren versteckt das Innere statt des Äußeren.

## Kantenüberblendung und Farbe {#blending}

Stell bei Projektoren, die sich überlappen, die Überblendbreite der gemeinsamen Kanten in Prozent des Ausgangs ein. Verlauf und Gamma formen die Blende, sodass die beiden Blenden in der Überlappung die ursprüngliche Helligkeit ergeben. Schwarzwert hebt das Schwarz des Bildes außerhalb der Überblendzonen an, denn zwei überlappende Projektoren addieren ihr Grau, die Überlappung sieht also heller aus als der Rest. Helligkeit dimmt einen Projektor, der heller ist als sein Nachbar.

Jeder Slice hat seine eigene Farbkorrektur, und das ganze Ausgangsbild auch: Verstärkung für Rot, Grün und Blau, Sättigung, Kontrast, Gamma und Schwarzanhebung. Damit gleichst du Projektoren unterschiedlichen Alters an.

## Mehrere Projektoren auf einmal {#arrange}

Ausgänge anordnen richtet ein Raster aus überlappenden Projektoren mit einem Klick ein. Gib die Zahl der Spalten und Zeilen und die Überlappung in Prozent des ganzen Bildes ein. NyrexVJ richtet dann die Bildausschnitte und die Kantenüberblendung für dieses Raster ein. Feinjustiere danach.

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

Die Flächen werden mit einem Tiefenpuffer gezeichnet, ein Pfeiler vor einer Wand verdeckt sie also. Hat ein Ausgabefenster keinen Tiefenpuffer, sagt der Block das und die Flächen werden in der Reihenfolge der Liste gezeichnet. Gib bei mehreren Projektoren jedem Ausgang seinen eigenen Projektor, kalibriere jeden einzeln und stell die Kantenüberblendung der Überlappung bei beiden wie gewohnt ein; die Überblendung weiß nicht, auf welche Fläche das Licht trifft. Die Markierungen werden auf das Ausgabefenster und in eine Aufnahme gezeichnet, nicht in NDI. Das Netz zählt im Speicherbudget der Ausgänge mit.

Nicht gebaut: Kalibrierung mit einer Kamera, Linsenverzerrung, Flächen, die keine ebenen Rechtecke sind, und ein Projektor, der sich während der Show bewegt.

> Warnung: 3D-Mapping wurde gegen ein Rechenmodell des Projektors und des Raums gebaut und getestet, mit einem Software-Renderer. Es wurde nicht mit einem echten Projektor, einem echten Raum oder zwei echten Projektoren ausprobiert. Kalibriere vor der Show mit echten Punkten und prüfe das Ergebnis mit einem Maßband.

## Venue-Setups {#venues}

Ein Venue-Setup speichert alle Ausgänge eines Raums als kleine Datei, mit den Displays, Slices, Verzerrung, Masken, Überblendung und Farbe. Speichern unter, Laden, Duplizieren, Exportieren und Importieren verwalten sie, und du kannst eine Setup-Datei auf das Fenster ziehen. `--venue NAME` lädt eins beim Start. So baust du das Mapping einmal in einem Club auf und lädst es beim nächsten Mal mit einem Klick.

## NDI pro Ausgang {#ndi-output}

Jeder Ausgang kann seine eigene NDI-Quelle senden, die den Ausgang genau so trägt, wie ihn das Fenster zeigt, mit Masken, Verzerrung und Farbe. Die NDI-Bibliothek wird nicht mit NyrexVJ geliefert, installiere die kostenlosen NDI Tools. Ein Speicherbudget von 384 MiB wird für Masken, Verzögerung und NDI-Auslesen mitgezählt, und die Einstellungen zeigen, wie viel das aktuelle Setup braucht.

## Frame-Lock und Verzögerung {#frame-lock}

Frame-Lock zeichnet zuerst alle Ausgabefenster und tauscht sie dann direkt nacheinander, damit mehrere Bildschirme dasselbe Bild zeigen. Jeder Ausgang lässt sich um 0 bis 8 Bilder verzögern, um Bildschirme mit unterschiedlicher Verarbeitungszeit auszurichten. Die Einstellungen zeigen die gemessene Tausch-Abweichung, und das Testbild Sync-Balken hilft dir, mehrere Bildschirme zum Vergleich zu filmen. Unter der Tausch-Abweichung listet die Tabelle **Bildwiederholrate und Tausch-Zeiten** jeden offenen Ausgang mit der Bildwiederholrate, die das System für seinen Bildschirm meldet, der gemessenen Tausch-Rate pro Sekunde sowie Drift, Phase und Ausreißern gegenüber dem ersten Ausgang; ein orangefarbener Hinweis erscheint, wenn die Bildschirme unterschiedliche Bildwiederholraten melden, weil der Software-Frame-Lock sie nicht im Takt halten kann. Die Zahlen sind die Zeiten, zu denen der Tausch-Aufruf von NyrexVJ zurückkehrte, nicht das, was die Bildschirme tun; eine Drift nahe null beweist also nicht, dass sie im Takt sind. Es ist kein Hardware-Genlock. Unter der Tausch-Abweichung steht in der Zeile **Genlock** immer „Nicht aktiv“, mit dem Grund: Der Treiber wurde nicht gefragt, es lässt sich hier nicht feststellen (Wayland und EGL listen die Erweiterungen nicht auf), das Lesen des Treibers ist fehlgeschlagen, dieser Computer zeichnet mit einem Software-Renderer, der Treiber listet keine Swap-Group- oder Genlock-Erweiterung auf (für die meisten Grafikkarten normal) oder der Treiber listet sie auf, aber NyrexVJ nutzt sie nicht. Die Zeile nennt außerdem die Namen der Erweiterungen, die der Treiber meldet, und sagt, ob der Software-Frame-Lock an ist. NyrexVJ kann weder eine Sync-Karte noch eine Sperre sehen, sagt nie, dass eine aktiv ist, und schaltet nichts davon ein; richte eine Sync-Karte im Treiber-Kontrollfeld ein und filme die Sync-Balken, um zu sehen, was du bekommst.

> Warnung: Die Mapping-Funktionen wurden mit Testbildern und einem Software-Renderer gebaut und getestet. Einen Test mit echtem Projektor oder mehreren Monitoren gab es noch nicht. Probiere deinen Aufbau im Veranstaltungsort aus, bevor die Show beginnt.

# Farbe: LUTs, HDR-Videos und die Anzeige {#color}

## Wie NyrexVJ mit Farbe umgeht {#color-model}

Ebenen, Mischung und das Hauptbild sind 8 Bit und haben den sRGB-Look: Jedes Bild liegt mit der sRGB-Kurve und den Rec.-709-Farben vor, und Ebenen werden in diesen Werten gemischt, wie es schon immer war. Nichts in diesem Kapitel ändert das, und nichts davon ist an, bevor du es einschaltest, eine fertige Show sieht also genauso aus wie vorher. Vier Werkzeuge sind optional: eine Farbstufe mit LUT, Tone Mapping für HDR-Videos, eine Anzeige-Einstellung für jeden Ausgang und eine Komposition der Ebenen in linearem Licht. Die Seite docs/COLOR.md im Projekt listet Weg für Weg auf, was welche Bittiefe behält und wie das gemessen wurde.

## Ein Look aus einer .cube-Datei {#color-lut}

Eine LUT ist eine Tabelle, die jede Farbe in eine andere umrechnet, und so geben Grading-Programme einen Look an andere Programme weiter. NyrexVJ liest 3D-Tabellen im `.cube`-Format, das DaVinci Resolve, Adobe-Programme und viele andere ausgeben.

1. Kopiere die `.cube`-Datei in den Ordner `luts` im Datenordner. Die Schaltfläche LUT-Ordner öffnen unter Einstellungen, Leistung, Farbe öffnet ihn für dich.
2. Hake Farbstufe mit LUT (experimentell) an. Wähle die Datei in der Liste, und drück Liste aktualisieren, falls sie noch nicht auftaucht.
3. Stell LUT-Stärke ein. 0 ist das Originalbild, 1 ist der volle Look, dazwischen wird gemischt.

Der Look wird einmal auf das fertige Hauptbild angewendet, nach dem Deck-Übergang und vor den Ausgängen, NDI, Spout und der Aufnahme, alles, was das Programm verlässt, hat ihn also. Die Transparenz des Bildes bleibt unberührt. Die Einstellungen zeigen die Größe der Tabelle und den zusätzlichen Grafikspeicher, ein Bild mehr plus die Tabelle. Schaltest du die Stufe aus, ist das Bild genau so, als wäre sie nie an gewesen.

Gelesen werden nur 3D-Tabellen mit 2 bis 65 Punkten pro Seite und bis zu 64 MB. Eine 1D-Tabelle, eine kaputte Datei oder eine Datei mit seltsamem Namen wird mit einer Meldung und möglichst der Zeilennummer abgelehnt; das Bild ändert sich nicht. Tabellen mit wenigen Punkten geben ein gröberes Ergebnis als Tabellen mit 33 Punkten.

LUT-Ausgabe mit Dithering fügt ein festes, feines Muster hinzu, wenn das Ergebnis auf 8 Bit reduziert wird, damit weiche Verläufe weniger Streifen zeigen. Ein Wert, der schon eine genaue 8-Bit-Stufe ist, bleibt unverändert, und die Option ist standardmäßig aus.

## HDR-Videos {#color-hdr}

Manche Videos sind für HDR-Bildschirme gemacht (die Übertragungskurven PQ und HLG). Auf einem normalen Bildschirm sehen sie flau und grau aus, und der Video-Monitor sagt, dass die Datei HDR ist. Schalte unter Einstellungen, Leistung, Farbe HDR-Videos auf SDR abbilden (Tone Mapping) ein, dann macht NyrexVJ daraus ein normales Bild, während die Grafikkarte die Farben des Videos umrechnet.

- Referenzweiß (Nits) sagt, wie hell normales Weiß im Video ist. 203 ist der übliche Wert; kleinere Werte machen das Bild heller.
- Spitzenhelligkeit des Videos (Nits) ist der hellste Wert, für den das Video gemastert wurde. Dort erreicht das Bild Weiß.
- Tone Mapping wählt Weiche Schulter, die normale Helligkeit in Ruhe lässt und nur die hellsten Teile abrundet, oder Filmic mit mehr Kontrast.

Farben, die ein normaler Bildschirm nicht zeigen kann, werden nach innen geschoben und nicht einfach abgeschnitten. Das Tone Mapping wirkt nur, solange Videofarben auf der Grafikkarte umrechnen an ist. Videos, die der Prozessor umrechnet, und HAP-Videos bleiben unverändert, und ein normales SDR-Video sieht mit der Option gleich aus. Es ist eine vernünftige Umrechnung, keine kalibrierte: Vergleiche eine Datei, die du kennst, mit einem Referenzplayer und stell die beiden Werte nach Augenmaß ein.

Der Video-Monitor und der Tooltip eines Clips sagen auch, was NyrexVJ mit den Farbangaben einer Datei macht. Ein SDR-Video mit der BT.2020-Kurve (Transfercode 14 oder 15) wird als SDR gezeigt, und ein SDR-Video mit Display-P3- oder Rec.-2020-Farben wird ohne Farbraumumrechnung gezeigt, seine Farben wirken deshalb weniger gesättigt. Eine Übertragungskurve, Farbprimärvalenzen oder Farbmatrix, die NyrexVJ nicht unterstützt, oder ein Code, den es nicht gibt, wird mit seiner Nummer genannt, und das Video wird als SDR gezeigt, statt zu raten. Trägt eine Datei Dolby-Vision-Daten oder dynamische HDR10+-Daten, sagt der Monitor das; beides wird nicht abgespielt, und das Video wird als sein HDR10- oder Basisbild gezeigt.

## Die Anzeige eines Ausgangs {#color-display}

Einstellungen, Ausgabe, Anzeige dieses Ausgangs sagt NyrexVJ, was der Bildschirm oder Projektor an diesem Ausgang erwartet. Farbraum kann Rec. 709 sein (der Standard, dasselbe wie sRGB), Display P3 oder Rec. 2020, und die Übertragungskurve sRGB (der Standard), Gamma 2.2, 2.4 oder 2.6. Mit den Standardwerten passiert gar nichts. Mit anderen Werten wird nur das Bild dieses Ausgangs umgerechnet, nach der Farbkorrektur von Slice und Ausgang und vor Kantenüberblendung, Helligkeit und Schwarzwert. Das Testbild und die Sync-Balken werden nicht umgerechnet. Die NDI-Quelle dieses Ausgangs zeigt das umgerechnete Bild, weil sie den Ausgang so überträgt, wie das Fenster ihn zeigt.

Wähle eine Einstellung nur, wenn Bildschirm oder Projektor wirklich so eingestellt ist, zum Beispiel ein Projektor im Display-P3-Modus. Eine falsche Einstellung macht Farben matt oder zu kräftig. Anzeige zurücksetzen bringt den Standard zurück. Die Einstellung steht im Venue-Setup und nur dann, wenn sie nicht der Standard ist.

## Ebenen in linearem Licht {#color-linear}

Normalerweise werden die Ebenen in den gespeicherten sRGB-Werten gemischt. So hat NyrexVJ schon immer ausgesehen, und deshalb wirkt eine Überblendung auf halbe Deckkraft dunkler als das halbe Licht und werden zwei helle Ebenen beim Addieren so schnell weiß. Die Komposition in linearem Licht (experimentell) mischt die Ebenen stattdessen so, wie sich Licht addiert. Du schaltest sie unter Einstellungen, Leistung, Farbe ein.

- Die Ebenen werden in lineares Licht umgerechnet, in zwei 16-Bit-Float-Bildern gemischt und im letzten Schritt wieder in das normale 8-Bit-Bild verwandelt. Normal, Add, Screen und Multiply und die Deckkraft jeder Ebene folgen dann dem echten Licht. Eine Überblendung sieht heller aus als vorher, ein Add wirkt weicher und behält Farben, die früher in Weiß gelaufen sind.
- Werte über Weiß bleiben bis zu diesem letzten Schritt erhalten. Werte über Weiß bestimmt, was dort mit ihnen passiert: Clip schneidet sie ab, wie es das normale Bild ohnehin tut, Weiche Schulter und Filmic holen sie in den Bereich zurück und behalten das Farbgleichgewicht. Weißpunkt legt fest, das Wievielfache von normalem Weiß das Tone Mapping auf Weiß herunterholt (4 ist der Startwert). Er wirkt nur mit Weicher Schulter und Filmic.
- Alles nach der Komposition ist wie vorher: die Master-Effekte, die Farbkorrektur, der Übergang, die Farbstufe, die Ausgänge, NDI, Spout und die Aufnahme. Das Bild, das NyrexVJ verlässt, ist weiterhin 8 Bit.
- Die Einstellungen zeigen, wie viele Bilder in linearem Licht und wie viele auf dem normalen Weg entstanden sind. NyrexVJ weicht auf den normalen Weg aus, solange der Crossfader, die Gruppen oder die Busse A und B mischen und solange eine Route ein Bild aus der Mitte des Ebenenstapels braucht; diese Fälle sehen also aus wie vorher. Die Effekte einer Ebene und die Modi ab Subtract rechnen weiterhin mit Werten zwischen 0 und 1.
- Sie braucht zwei Bilder mehr Grafikspeicher (31,6 MiB bei 1920x1080) und mehr Grafikzeit. Mit dem Software-Renderer der Tests brauchten vier Ebenen bei 1920x1080 132 ms statt 72 ms pro Bild; eine echte Grafikkarte dürfte deutlich besser sein, das wurde aber nicht gemessen. Schaltest du sie aus, wird nichts mehr gehalten, und das Bild ist genau so, als wäre sie nie an gewesen.

Eine Show, die mit der normalen Mischung gebaut wurde, ändert ihren Look, wenn du das einschaltest. Entscheide es also, bevor du einen Look baust, nicht während der Show.

Auf der Ausgabeseite zeigt jedes Ausgabefenster das Format, das die Grafikkarte beim Öffnen des Fensters gemeldet hat (zum Beispiel 8/8/8/8 Bit), und die Erweiterungen, die der Treiber für Pixelformate und Farbräume auflistet. Eine aufgelistete Erweiterung ist kein Beweis, dass ein 10-Bit- oder HDR-Bild den Bildschirm erreicht, und NyrexVJ verlangt keins.

## Was Farbmanagement nicht kann {#color-limits}

Das Bild, das NyrexVJ verlässt, bleibt auf jedem Weg 8 Bit und SDR, auch mit der Komposition in linearem Licht, die ihre Float-Bilder nur innerhalb der Komposition hält. Es gibt keine 10-Bit-Ausgabe, keine HDR-Ausgabe, keine HDR-Angaben für einen Bildschirm, einen NDI-Empfänger oder eine Capture-Karte und kein SDI. Ein 10-Bit-Video wird beim Zeigen auf 8 Bit reduziert, und eine Aufnahme in einem 10-Bit-Format wie ProRes enthält trotzdem ein 8-Bit-Bild. NyrexVJ liest kein Farbprofil eines Bildschirms. Einstellungen, Leistung, Farbe zeigt die Farbtiefe, die die Grafikkarte für das Hauptbild meldet.

> Warnung: Das Farbmanagement wurde gegen ein Rechenmodell der Farben gebaut und getestet, mit einem Software-Renderer und zwei kurzen HDR-Testclips. Mit einer echten HDR-Datei, einem Bildschirm oder Projektor mit großem Farbraum, einer Capture-Karte oder einer echten Grafikkarte wurde es nicht ausprobiert. Sieh dir das Bild vor der Show auf dem echten Bildschirm an.

# Aufnahme {#recording}

## Starten und beenden {#record-start}

NyrexVJ kann das fertige Bild der Show in eine Videodatei aufnehmen, während es läuft. Nutze das Menü Ausgabe, Aufnahme starten, oder `Strg+Umschalt+R`, und dieselben Tasten beenden sie wieder. Einstellungen, Aufnahme hat alle Optionen und Live-Zahlen. Die Statusleiste zeigt REC, die aufgenommene Zeit und in Orange die verworfenen Bilder.

Beenden speichert die Datei. Schließt du das Programm während der Aufnahme, speichert es die Datei zuerst. Abbrechen und löschen hält sofort an und löscht die Datei. Dateien tragen Datum und Uhrzeit des Starts im Namen und liegen im Ordner Recordings des Datenordners, außer du wählst einen anderen Ordner.

## Was aufgenommen wird {#record-what}

Das Bild, das die Engine für die Komposition rendert, dasselbe Bild, das an die Vorschau, an Spout und an NDI geht. Es hat die Auflösung der Komposition und wird auf die Größe skaliert, die du für die Datei wählst. Was ein einzelnes Ausgabefenster nach dem Mapping zeigt, wird nicht aufgenommen, nutze dafür NDI pro Ausgang oder eine Aufnahme des Fensters. Die Aufnahme hat keine Transparenz und keinen Ton aus Videos. Der Ton kommt aus der Audioquelle unter Einstellungen, Audio, wenn Ton aufnehmen angehakt ist.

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

## Größe, Bildrate und Qualität {#record-size}

Die Größe ist wie die Ausgabe, 1280 x 720, 1920 x 1080, 2560 x 1440, 3840 x 2160 oder eine benutzerdefinierte Größe, mit insgesamt bis zu 3840 x 2160 Pixeln. Die Bildrate ist 24, 25, 30, 48, 50, 60, 90 oder 120. Qualität legt die Bitrate von H.264, HEVC und VP9 fest und den Quantisierer von Motion JPEG, die anderen Formate haben eine feste Qualität. Einstellungen, Aufnahme zeigt den Speicher, den die Aufnahme braucht.

## Die Show geht vor {#record-safe}

Die Aufnahme lässt die Show nie warten. Im Render-Thread wird nur eine Kopie des Bildes gemacht, und alles Langsame läuft in einem anderen Thread. Ist der Encoder langsamer als die Show, werden Bilder verworfen und gezählt, statt das Bild anzuhalten. Die Datei hält Echtzeit, Video und Ton bleiben also im Takt, auch wenn die Show stockt. Mit der Option Datei nach einem Absturz lesbar halten übersteht die Datei einen Absturz, und eine volle Festplatte beendet die Aufnahme sauber.

> Tipp: Nimm eine lange Show mit H.264 oder einem Hardware-Format in mäßiger Qualität auf. ProRes und FFV1 füllen eine Platte schnell.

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

# Steuerung: MIDI, OSC und die Webseite {#control}

## Wo es liegt {#control-where}

Alles steht unter Einstellungen, Steuerung. Die Zuordnungen und Adressen beziehen sich auf das Arbeits-Deck, also das, das du im Clip-Raster siehst.

![Die Seite Steuerung in den Einstellungen](settings-control.webp)

## MIDI {#midi}

MIDI funktioniert unter Windows und unter Linux. Unter Linux muss der Controller als ALSA-Sequencer-Port auftauchen, `aconnect -l` listet sie auf. Wähl deinen Controller unter Gerät, drück Zuordnung hinzufügen, such aus, was er steuern soll, und dreh dann an einem Regler oder drück eine Taste am Controller. Die beiden sind ab diesem Moment verbunden.

Regler und Fader (CC) setzen Werte. Tasten (Noten) lösen Trigger aus oder schalten etwas ein, solange sie gehalten werden. Hak Invertieren an, um einen Fader umzudrehen, drück Lernen, um einer Zeile einen neuen Regler zu geben, und Entfernen, um sie zu löschen. Die Zuordnungen werden in `controls.json` im Datenordner gespeichert. Ein Controller, den ein anderes Programm exklusiv geöffnet hat, lässt sich nicht von zwei Programmen gleichzeitig nutzen.

> Tipp: Leg den Blackout-Schalter zuerst auf ein großes Pad. Er ist der Regler, den du am meisten willst, wenn etwas schiefgeht.

## Rückmeldung an den Controller {#midi-feedback}

Viele Controller haben leuchtende Pads oder Motor-Fader, die zeigen können, was NyrexVJ gerade tut. Hak unter dem MIDI-Gerät Rückmeldung an den Controller senden an und wähl das Rückmelde-Gerät, das oft denselben Namen wie der Eingang hat, aber für sich aufgelistet ist. Geräte aktualisieren sucht neu, nachdem du eins angesteckt hast.

NyrexVJ antwortet dann auf jede Zuordnung mit derselben Note oder demselben Control Change, auf die es hört. Ein Pad leuchtet (Wert 127), solange sein Clip auf seinem Layer spielt, solange seine Spalte einen spielenden Clip hat, solange sein Deck das Arbeits-Deck ist oder solange sein Schalter (Blackout, Bypass, Solo, Effekt an oder aus) eingeschaltet ist, und ist sonst dunkel (0). Ein Fader oder Regler, der auf einen Wert gelegt ist, folgt diesem Wert innerhalb seines unteren und oberen Bereichs. Es werden nur Änderungen gesendet, nie derselbe Wert zweimal, und höchstens 64 Nachrichten pro Bild.

Während du selbst an einem Regler drehst, sendet NyrexVJ keine Fader-Werte, bis eine Drittelsekunde nach der letzten Bewegung vergangen ist, damit der Controller nicht gegen deine Hand arbeitet. Pads werden nicht zurückgehalten. Antwortet das Gerät nicht mehr, zeigt die Seite die Meldung, die Rückmeldung hört auf und das Programm läuft weiter. Die Rückmeldung funktioniert unter Windows. Unter Linux gibt es das Rückmelde-Gerät in dieser Version noch nicht, und die Seite sagt das.

> Warnung: Nicht jeder Controller leuchtet gleich. Manche wollen für eine Farbe einen anderen Notenwert oder eine besondere Startnachricht. NyrexVJ sendet einfache Noten- und Control-Change-Nachrichten mit den Werten 0 und 127, und mit echten Pads wurde noch nichts probiert.

## Controller-Profile {#midi-profiles}

Ein Profil speichert alle deine Zuordnungen unter einem Namen. Tipp neben Profilname einen Namen und drück Profil speichern. Die Liste zeigt deine Profile, und Laden ersetzt die aktuellen Zuordnungen durch das gewählte Profil. Nimm ein Profil für jeden Controller oder jede Art von Show und wechsle, bevor du anfängst.

Profile sind einfache Dateien im Ordner `midi_profiles` im Datenordner, du kannst eins also auf einen anderen Computer kopieren oder einem Freund schicken. Eine Datei, die zu groß ist, beschädigt ist, kein Profil ist oder von einer neueren Version stammt, wird mit einer Meldung abgelehnt, und deine aktuellen Zuordnungen bleiben, wie sie waren. Namen dürfen Buchstaben, Zahlen, Leerzeichen, Punkte, Bindestriche und Unterstriche enthalten.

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

Layer gehen von 1 bis 4, Effekt-Slots von 1 bis 4 und Parameter von 1 bis 4. Der Master hat dieselben Effekt-Adressen unter `/nyrex/master/fx/S/`. Es gibt weitere Adressen für Farbe, Geschwindigkeit, Skalierung und Solo, die Einstellungsseite hat die vollständige Liste.

## OSC-Ausgang {#osc-out}

Hak unter OSC-Ausgang OSC-Daten senden an. NyrexVJ sendet dann an `127.0.0.1` auf Port 9011, 60 Mal pro Sekunde. Adresse, Port und Rate lassen sich ändern, nur IPv4-Adressen und `localhost` werden akzeptiert. Alle Nachrichten beginnen mit `/nyrex/out/`. Du bekommst die Audio-Pegel, das Spektrum in 32 Bändern, die Clock mit Tempo und Beat-Position, Beat- und Onset-Ereignisse und bis zu 16 eigene Werte, die jeweils einem Regler folgen, zum Beispiel der Deckkraft eines Layers. Programme wie Unreal Engine, TouchDesigner oder Max können damit auf die Show reagieren. Die vollständige Tabelle steht in docs/UNREAL.md des Projekts.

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

# Show-Sync und Timecode {#sync}

## Eine Beat-Clock {#sync-clock}

Eine Beat-Clock treibt alles an, was dem Beat folgt. Einstellungen, Sync wählt ihre Quelle. Automatisch nimmt die beste vorhandene Quelle in dieser Reihenfolge: Netzwerk, Pro DJ Link, Mixxx, Timecode, Ableton Link, MIDI-Clock, Audio, manuell. Oder du legst eine Quelle fest. Die Clock korrigiert einen Phasenfehler schrittweise, ein Bild auf dem Beat ruckelt also nicht.

Die Seite zeigt die aktive Quelle, einen Zustand (Freilaufend, Suche, Erfasse, Eingerastet oder Verloren), den Phasenfehler in Millisekunden und einen Latenz-Ausgleich von minus 500 bis plus 500 ms, den du setzen kannst, wenn das Bild gegen den Ton etwas zu früh oder zu spät ist.

![Die Seite Sync in den Einstellungen](settings-sync.webp)

## Timecode {#timecode}

Timecode kann als LTC von einem eigenen Audioeingang kommen, mit 24, 25, 29,97 Drop Frame oder 30 Bildern pro Sekunde, oder als MTC über MIDI. Nimm für LTC einen Line-Eingang, der nur das Timecode-Signal trägt. Laufen LTC und MTC beide, wird LTC benutzt. Timecode steuert die Clock-Position, zwei Modulationsquellen (Timecode-Sekunde und -Minute) und die Cue-Liste.

## MIDI-Clock {#midi-clock}

MIDI-Clock, Start, Stopp und Song-Position werden verfolgt. Das MIDI-Gerät wählst du auf der Seite Steuerung, und die Seite Sync zeigt, ob eine Clock ankommt, ob der Transport läuft und die Position.

## Pro DJ Link {#prodjlink}

Hak Auf Pro-DJ-Link-Beats hören an, um den Beat-Paketen von DJ-Playern zu folgen, die Pro DJ Link nutzen, in deinem lokalen Netzwerk. NyrexVJ öffnet dazu einen UDP-Listener auf Port 50001. Es meldet sich nie als Player an und sendet nichts, es gibt also keinen Wiedergabe-Zustand und kein Master-Flag, nur die Beats. Wähl, welchem Player gefolgt wird.

## StageLinq {#stagelinq}

Hak Auf StageLinq-Geräte hören an, um zu sehen, welche Denon-DJ-Geräte in deinem Netzwerk sind. NyrexVJ öffnet einen UDP-Listener auf Port 51337 und listet jedes Gerät, das sich meldet: Name, Software und Version, Adresse und Service-Port und wie lange es her ist, dass es zuletzt zu hören war. Ein Gerät verschwindet nach zehn Sekunden Stille aus der Liste oder wenn es meldet, dass es offline geht. Der Listener empfängt nur. Er meldet sich nie an, verbindet sich nie mit einem Gerät und sendet nichts, und er liest keine Beats. Er ist also **keine Sync-Quelle**: Die Beat-Clock nutzt ihn nicht. Nimm MIDI-Clock oder die Audio-Analyse für das Tempo von Denon-Geräten.

> Hinweis: Der Listener wurde nach einer öffentlichen Beschreibung der Meldung eines einzigen Geräts geschrieben und mit Frames getestet, die die Tests selbst gebaut haben. Mit einem echten Denon-Player oder -Mixer wurde er nicht ausprobiert. Erscheint dein Gerät nicht, zählt die Seite die Frames, die als fehlerhaft oder ignoriert abgewiesen wurden; ein Gerät in einem anderen Subnetz oder hinter einem Router wird nicht gehört.

## Ableton Link {#ableton-link}

Ableton Link hält Tempo und Beat zwischen Programmen im selben Netzwerk im Takt, zum Beispiel einem DJ-Programm oder einem Musikprogramm mit Link. Dafür braucht es einen NyrexVJ-Build, der das Link-SDK enthält. Die offiziellen Downloads enthalten es nicht, weil das SDK unter der GPL steht (siehe das Ende dieses Abschnitts). In einem Build ohne SDK ist das Kästchen ausgeschaltet, und die Seite sagt das.

Hak Ableton Link folgen an, um der Link-Sitzung deines Netzwerks beizutreten. NyrexVJ folgt dann dem Tempo und der Position im Takt, und jedes andere Link-Programm im Netzwerk kann diesen PC sehen. Link zählt nur als Quelle, solange mindestens ein anderes Programm verbunden ist, und die Seite zeigt Keine Teilnehmer, bis eines da ist. In Automatisch wird Link vor MIDI-Clock und Audio benutzt und nach Netzwerk, Pro DJ Link und Timecode. Schläge pro Takt ist die Länge des Takts in der Sitzung; stell dieselbe Zahl wie im anderen Programm ein (üblich ist 4), damit der Taktanfang passt.

NyrexVJ sendet nichts an die anderen Programme, solange du nicht eine von zwei Optionen einschaltest. **Mein Tempo an Link senden** teilt das Tempo der Beat-Uhr einmal und danach bei jeder Änderung erneut und verschiebt nie den Beat der anderen. Es tut nichts, solange Link die Quelle ist, der die Uhr folgt; ein PC, der das Tempo vorgeben soll, nimmt also eine feste Quelle (Manuell, MIDI-Clock, Audio oder Pro DJ Link) und nicht Automatisch, das Link folgt, sobald ein anderes Programm verbunden ist. **Play und Pause teilen** verbindet Play und Pause von NyrexVJ mit Start und Stopp der Sitzung, in beide Richtungen; nur Programme, bei denen Start/Stopp-Sync ebenfalls an ist, machen mit. Wenn zwei Sitzungen aufeinandertreffen, entscheidet Link, welches Tempo bleibt, dein Tempo kann also durch das der anderen Sitzung ersetzt werden.

Wenn ein anderes Programm nicht gefunden wird, prüfe, dass beide PCs im selben Netzwerk sind, dass die Firewall UDP-Multicast (Adresse 224.76.78.75, Port 20808) und UDP zwischen den PCs durchlässt und dass das WLAN Multicast nicht blockiert.

Um NyrexVJ mit Link zu bauen, klone das SDK selbst (`git clone --recurse-submodules https://github.com/Ableton/link`) und konfiguriere mit `-DNYREXVJ_ABLETON_LINK=ON -DNYREXVJ_ABLETON_LINK_DIR=<der Ordner>`. Das SDK steht unter der GPL Version 2 oder später, ein so gebautes Programm ist also GPL, und wer es weitergibt, muss diese Lizenz einhalten.

## Mixxx {#mixxx}

Mixxx ist ein freies DJ-Programm. NyrexVJ kann dem Tempo und dem Beat eines Mixxx-Decks, seinem Wiedergabestatus, seinem Cue und dem Crossfader folgen. Mixxx hat in den stabilen Versionen weder einen MIDI-Clock-Ausgang noch Ableton Link und gibt Skripten keinen Tracknamen, deshalb laufen die Daten über ein kleines Skript, das in Mixxx läuft (Mixxx 2.4 oder neuer) und sie über einen MIDI-Port schickt, den nur die beiden Programme benutzen. Die beiden Dateien des Skripts liegen im Ordner `integrations/mixxx` des Quellcodes und im Ordner Mixxx der Download-Pakete.

Zum Einrichten kopierst du `NyrexVJ-Bridge.midi.xml` und `NyrexVJ-Bridge-scripts.js` in den Ordner controllers des Mixxx-Einstellungsordners (Windows `%LOCALAPPDATA%\Mixxx\controllers`, Linux `~/.mixxx/controllers`, macOS `~/Library/Application Support/Mixxx/controllers`). Lege einen virtuellen MIDI-Port an: unter Windows einen Loopback-Port wie das freie loopMIDI, unter Linux `Midi Through` oder die virtuellen Ports von `snd-virmidi`. Nimm nicht den Port deines DJ-Controllers. Öffne in Mixxx Einstellungen, Controller, wähle den virtuellen Port und das Mapping NyrexVJ Bridge und hake Aktiviert an. Hak in NyrexVJ unter Einstellungen, Sync die Option Mixxx folgen an, wähle bei MIDI-Port denselben Port (Geräte aktualisieren erneuert die Liste) und wähle das Deck.

Automatisch folgt dem spielenden Deck, das am lautesten zu hören ist, gemessen an seinem Kanalfader und am Crossfader, und bleibt dabei, bis ein anderes Deck deutlich lauter ist. Deck 1 bis 4 folgt diesem Deck, egal ob es zu hören ist. Die Seite zeigt Warte auf Mixxx, bis der Herzschlag des Skripts ankommt (einmal pro Sekunde), Verbunden, kein Deck spielt und Folgt, solange das Deck spielt. Bleibt der Herzschlag 3 Sekunden aus, zeigt die Seite Verloren, neuer Versuch, Automatisch nimmt die nächste Quelle und der Port wird neu geöffnet. Mixxx hat keine Taktinformation, deshalb wird nur der Beat verfolgt und der Taktanfang bleibt, wo er ist; drücke Neu sync auf dem ersten Schlag eines Takts, um ihn zu setzen. Mixxx liefert außerdem keinen Tracknamen, keine MIDI-Clock und kein Link.

Drei Modulationsquellen, Mixxx-Crossfader, Mixxx spielt und Mixxx-Cue, stehen in der Liste, solange Mixxx folgen an ist. NyrexVJ sendet nichts an Mixxx. Der Ton verlässt Mixxx etwas nach der Position, die es meldet; stell unter Einstellungen, Sync den Latenzausgleich ein, bis das Bild auf dem Beat sitzt.

Das Skript und sein Mapping wurden gegen eine Simulation der Skript-Schnittstelle von Mixxx getestet und noch nicht mit einem echten Mixxx, und die Loopback-Ports wurden damit nicht ausprobiert. Prüfe, dass die Seite auf Verbunden geht, bevor du dich bei einer Show darauf verlässt.

## Netzwerk-Sync: mehrere PCs {#sync-network}

Zwei oder mehr PCs mit NyrexVJ können einem Master folgen: dem Beat, dem Tempo, Wiedergabe und Pause, dem Timecode, den Pegeln, Farben, Effekten, Makros und dem Blackout, dem Deck und dem Clip, der auf jeder Ebene läuft. Nutze es für einen zweiten Ausgang, für einen zweiten Rechner, der eine schwere Ebene trägt, oder für ein Backup, das warm bleiben soll. Es ist **standardmäßig aus**. Öffne Einstellungen, Sync und such den Block Netzwerk-Sync.

1. **Am Master-PC** wählst du die Rolle Master. Hak Andere PCs im Netzwerk zulassen an, wenn die Follower andere Rechner sind; für zwei Programme auf einem PC lässt du es aus. Drück Schlüssel kopieren.
2. **Auf jedem Follower-PC** wählst du die Rolle Follower, tippst die IPv4-Adresse des Masters ein (zum Beispiel `192.168.1.20`, oder `127.0.0.1` für zwei Programme auf einem PC) und denselben Port wie am Master (am Anfang 9030), fügst den Schlüssel ein und drückst Diesen Schlüssel benutzen.
3. **Vergleiche den Prüfcode des Schlüssels** auf beiden Seiten. Er ist ein kurzer Code aus dem Schlüssel, kann ohne Gefahr vorgelesen werden und muss auf jedem PC gleich sein.
4. **Erlaube den UDP-Port** in der Firewall des Master-PCs.

Der Status des Followers geht von Verbinde über Show-Zustand wird geholt zu Synchron. Die Seite zeigt Versatz, Hin und zurück und Jitter der Uhr, das Tempo und wie viele Regler, Clips und Deck-Wechsel angewendet wurden. Drei Haken bestimmen, was ein Follower übernimmt: Reglern folgen, Decks und Clips folgen und Takt, Tempo und Timecode folgen. Solange ein Follower den Reglern folgt, pausieren seine eigene Timeline und seine Cue-Liste, weil sie sonst gegen den Master arbeiten würden.

> Hinweis: Mediendateien werden nie gesendet. Jeder PC braucht seine eigene Kopie der Bilder, Videos, Modelle und Shader. Ein Show-Paket (Datei, Show-Paket exportieren) ist ein guter Weg, dieselben Dateien auf jeden PC zu bringen. Der Master sendet die Namen seiner Decks und Clips, und ein Follower listet auf, was hier anders ist: ein Clip, den nur der Master hat, eine Zelle mit einem anderen Clip, ein Deck, das nicht benutzt wird. Ein Clip, dessen Name abweicht, wird nicht gestartet, so läuft nie versehentlich ein falsches Bild.

Bricht die Verbindung ab, meldet der Follower Master verloren, letzter Zustand wird gehalten: Er behält die letzten Werte, das Tempo läuft mit dem letzten Wert weiter, seine Timeline und seine Cues bleiben pausiert, und er verbindet sich von selbst neu. Danach wird nur angewendet, was sich auf dem Master inzwischen geändert hat; was du am Follower geändert hast und was sich am Master nicht geändert hat, bleibt, wie du es gelassen hast. Sind die beiden Programme verschiedene Versionen und passen ihre Regler nicht zusammen, zeigt der Follower Nur Takt (andere Version) und folgt allein dem Beat.

> Warnung: Der Netzwerk-Sync ist signiert und nicht verschlüsselt. Nur ein PC mit dem Schlüssel kann beitreten oder senden, und ein Fremder kann die Show nicht ändern, aber jemand in deinem Netzwerk kann sie mitlesen. Nutze ihn in einem Netzwerk, dem du vertraust, halte den Schlüssel privat, zeige ihn nicht im Stream und drück Neuer Schlüssel, wenn er herausgekommen ist. Ein neuer Schlüssel trennt jeden Follower, bis er den neuen Schlüssel hat.

> Hinweis: Das folgt Takt, Tempo und Show-Zustand über das Netzwerk. Es ist keine Hardware-Bildsynchronisation: Jeder PC zeichnet in seiner eigenen Bildzeit, zwei Ausgaben können also um etwa ein Bild abweichen, und Grafikkarten, Displays und Projektoren bringen ihre eigene Verzögerung mit. Ein Master bedient bis zu 8 Follower. PCs automatisch zu finden, Verschlüsselung, IPv6 und eine gemeinsame Timeline sind nicht gebaut, und getestet wurde auf einem Rechner und mit simulierten Netzwerken, noch nicht in einem echten Netzwerk mit echten PCs.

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

## Die Cue-Liste {#cues}

Die Cue-Liste löst zu einer Zeit des Timecodes ein beliebiges Steuerziel aus: einen Clip, eine Spalte, ein Deck oder einen Wert. Cue hinzufügen legt einen Cue beim aktuellen Timecode an, oder hinter dem letzten, wenn es keinen Timecode gibt. Jeder Cue hat eine Zeit, eine Aktion und bei Werten einen Wert. Test löst ihn sofort aus. Cues ausführen schaltet die Liste ein, und jeder Cue löst einmal aus, wenn der Timecode seine Zeit passiert. Nach großen Sprüngen lösen Cues nicht aus, ein Springen durch den Timecode löst also nicht alles dazwischen aus.

> Hinweis: Pro DJ Link, LTC und MTC wurden mit erzeugten Signalen getestet und nicht mit echten Playern, Mischpulten oder Timecode-Generatoren. Ableton Link wurde gegen eine zweite Link-Instanz im Testprogramm getestet, nicht gegen andere Programme auf anderen Rechnern. Die Mixxx-Anbindung wurde gegen eine Simulation der Skript-Schnittstelle von Mixxx getestet, nicht gegen ein echtes Mixxx. Teste deine Kette am Veranstaltungsort.

# Die Show-Zeitleiste {#timeline}

## Wofür sie da ist {#timeline-what}

Die Show-Zeitleiste ist ein optionales Fenster, das Regler und Schalter entlang einer Zeitachse automatisiert. Du blendest einen Layer oder den Master-Pegel über einen Song aus, ohne einen Regler anzufassen, oder du fährst eine vorbereitete Show gegen einen Timecode. Sie zeigt die Cue-Liste aus Einstellungen, Sync auf demselben Lineal. Sie ist standardmäßig aus.

## Einschalten {#timeline-on}

Das Menü Zeitleiste hat Zeitleiste ausführen, was die Zeitleiste einschaltet, und Fenster der Show-Zeitleiste anzeigen, was sie öffnet. Solange sie nicht an ist, wird nichts geschrieben und die Zeitleiste löst keine Cues aus, du kannst aber das Fenster öffnen und Spuren vorbereiten. Das Menü hat außerdem Abspielen oder Pause, Stopp und Handeingriffe freigeben.

## Spuren und Keyframes {#timeline-lanes}

Füge mit Spur hinzufügen eine Spur für einen beliebigen Regler oder Schalter hinzu. Doppelklick auf eine Spur setzt einen Keyframe, zieh ihn, um ihn in Zeit und Wert zu verschieben, und klick mit rechts darauf, um Halten, Linear oder Weich zu wählen. Ein quadratischer Griff ist ein Halten, ein Kreis ist weich und eine Raute ist linear. Umschalt beim Ziehen behält den Wert, und Strg behält die Zeit. Das Häkchen an einer Spur schaltet sie stumm, und das X entfernt sie.

Clips, Spalten und Decks sind Trigger und gehören auf die Cue-Spur, nicht auf eine Spur mit Kurve. Die Regler von Shader-Clips lassen sich noch nicht automatisieren.

![Die Show-Zeitleiste mit drei Spuren, Keyframes und Cues](timeline.webp)

## Position, Schleife und Handeingriffe {#timeline-position}

Die Position folgt einem Timecode, wenn es einen gibt, und läuft sonst mit den Knöpfen Abspielen, Pause und Stopp des Fensters. Klick oder zieh auf dem Lineal, um den Abspielkopf zu bewegen, und Umschalt und Ziehen auf dem Lineal markiert eine Schleife. Bewegst du einen gesteuerten Regler von Hand, lässt die Zeitleiste ihn los, bis zum nächsten Keyframe-Abschnitt oder bis du ihn freigibst. Handeingriffe freigeben gibt alle Regler an die Zeitleiste zurück.

Strg und das Mausrad zoomen um den Mauszeiger, Umschalt und das Rad scrollen. Einpassen zoomt so, dass jeder Keyframe und jeder Cue sichtbar ist. Rückgängig und Wiederherstellen gelten für die Zeitleiste, solange sie den Fokus hat.

## Speichern {#timeline-save}

Spuren werden in `timeline.json` im Datenordner gespeichert, getrennt von Presets und von `cues.json`. Einstellungen des Fensters, etwa was passiert, wenn der Timecode verloren geht, liegen in seinem Einstellungen-Popup. Einzelheiten, Grenzen und was nicht getestet wurde stehen in docs/TIMELINE.md des Projekts.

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

# Bühne: DMX, VRSL und VRChat {#stage}

## Was sie macht {#stage-what}

Einstellungen, Bühne macht aus jedem Regler Licht-Daten. Drei Teile arbeiten unabhängig voneinander. Art-Net sendet DMX-Kanäle über das Netzwerk, zum Beispiel an HNode, QLC+ oder ein Lichtpult. Der DMX-Streifen zeichnet dieselben Kanäle als Reihe grauer Blöcke ins Ausgabevideo, so wie VRSL DMX in einem Videostream liest. Die VRChat-Parameter senden Werte über OSC an deinen Avatar.

![Die Seite Bühne in den Einstellungen](settings-stage.webp)

## Kanäle {#channels}

Jede Kanal-Zeile hat einen Namen, ein Universum von 1 bis 4, einen Kanal von 1 bis 512 und eine Quelle. Die Quelle ist Fest, mit einem Wert, den du einstellst, oder eine Modulationsquelle: Bass, Mitten, Höhen, Pegel, Kick, ein LFO, ein Makro, Beat oder Bar. Zwei Zahlen legen den Wert bei Quelle 0 und bei Quelle 1 fest, und Invertieren kehrt ihn um. 16 Bit nutzt den gewählten Kanal und den nächsten. Du kannst bis zu 128 Kanäle anlegen. Ein Makro bewegt ein Licht genau wie einen Effekt.

## Art-Net {#artnet}

Art-Net senden schaltet den Ausgang ein. Stell die Adresse des Knotens, den Port, das Net und das Erste Universum ein. Universum 1 von NyrexVJ wird als erstes Art-Net-Universum gesendet, die nächsten folgen. Pakete pro Sekunde legt die Rate fest. NyrexVJ sendet nur und antwortet nicht auf Abfragen anderer Geräte.

## Der Streifen im Video {#strip}

Streifen ins Video zeichnen legt einen Streifen aus 120 mal 13 Blöcken an den oberen oder unteren Rand des Ausgabebildes. Jeder Block zeigt einen Kanal als Grau, von Schwarz für 0 bis Weiß für 255. Mit Kanalanordnung wählst du, wie die Kanäle angeordnet werden. Bei 1920 x 1080 hat jeder Block genau 16 x 16 Pixel. Der Streifen überdeckt das Bild darunter, halte diesen Rand in deinen Visuals also frei.

## VRChat-Parameter {#vrchat}

An VRChat senden schickt Werte über OSC an VRChat. Füge einen Parameter hinzu, tipp seinen Namen so ein, wie er im Avatar heißt, und wähl die Quelle. Updates pro Sekunde legt die Rate fest.

## Testbilder {#stage-test}

Die Testmuster überschreiben die Kanäle mit einem Signal auf Art-Net und im Streifen, bis du Aus wählst. Nutze sie, um die Verkabelung und die Welt zu prüfen, bevor du eine Show baust.

> Warnung: Die Reihenfolge der Kanäle und Blöcke im Streifen folgt der öffentlichen VRSL-Beschreibung, wurde aber nicht an einer echten VRSL-Welt geprüft. Mit echten Art-Net-Knoten oder in VRChat wurde noch nichts ausprobiert. Teste alles vor einem Event.

## VRChat-Bühnenwerkzeug {#vrchat-toolkit}

Das Werkzeug ist ein Fenster mit fünf Reitern, das dir hilft, die Bühnen-Ausgabe von oben zu prüfen: was gerade gesendet wird, ob die Kanal-Zeilen Sinn ergeben, wo ein Kanal im Streifen landet, ob ein Knoten und VRChat antworten, und ein Ort, um deine Aufbauten als Profile aufzubewahren. Es fügt keine zweite Ausgabe hinzu: Art-Net, der Streifen und VRChat werden weiter von den Einstellungen auf dieser Seite gesendet, und das Werkzeug liest sie nur. Es ist beim Start geschlossen. Solange es geschlossen ist, öffnet es keine Netzwerkverbindung und tut nichts.

Öffne es mit Ausgabe, VRChat-Bühnenwerkzeug... oder mit dem Knopf auf dieser Seite.

**Übersicht.** Der Zustand von Art-Net, Streifen und VRChat mit Adresse, Paketen pro Sekunde und möglichen Fehlern, das Testmuster, falls eines läuft, eine Tabelle der vier Universen mit ihren Art-Net-Universumsnummern und eine Liste von Prüfungen. Die Prüfungen nennen zwei Zeilen, die denselben Kanal schreiben, eine 16-Bit-Zeile, die in eine andere Zeile hineinläuft, einen Kanal, der bei der gewählten Anordnung keinen Block im Streifen hat, eine Broadcast-Adresse, einen Port, der nicht der übliche ist, einen eingeschalteten Ausgang ohne etwas zu senden, einen Streifen, der nicht zur Breite der Ausgabe passt, ein Testmuster, das noch läuft, und ein Universum, das auch das LED-Pixel-Mapping schreibt. Die letzte Zeile ist immer der Hinweis, dass die Reihenfolge von Kanälen und Blöcken nicht an einer echten VRSL-Welt geprüft wurde. Unter VRChat-Parameter siehst du jeden Parameter mit dem Wert, den er jetzt senden würde, berechnet vom selben Code, der ihn sendet.

**Streifen.** Zeichnet den Streifen so, wie das Programm ihn aus deinen Kanal-Zeilen berechnet, einmal für Universen direkt hintereinander und einmal für 40 Spalten pro Universum, und markiert die Anordnung, die du benutzt. Blöcke mit Rand gehören zu einer Kanal-Zeile, eine blaue Linie zeigt, wo das nächste Universum beginnt, und wenn du mit der Maus über einen Block fährst, siehst du Spalte und Zeile, Universum und Kanal, den Wert und die Zeile. Die Tabelle unter den Bildern listet jede Zeile mit ihrem Block in beiden Anordnungen. Zeig auf eine Zeile, um sie hervorzuheben.

**Testmuster.** Die Muster aus Einstellungen, Bühne und drei weitere: Einzelkanal lässt einen Kanal eines Universums leuchten, Sektor die 13 Blöcke einer Spalte und Streifenecken die vier Eckblöcke. Für jede Einstellung zeigt der Reiter, welcher Block in beiden Anordnungen leuchten sollte. Zum Vergleich mit HNode wähle Einzelkanal, sende denselben Kanal aus HNode und sieh nach, welcher Block leuchtet. Weichen die Blöcke ab, probiere die andere Anordnung. Weichen beide ab, öffne ein Issue mit Bildern beider Streifen. Ein Muster wird nicht gespeichert und endet, wenn du Aus wählst. Solange eines läuft, werden alle vier Universen gesendet, wenn Art-Net an ist, und ein Muster, das du hier gestartet hast, endet, wenn du das Fenster schließt.

**Verbindung.** Alles hier läuft nur, wenn du seinen Knopf drückst, hört von selbst auf und sendet nichts anderes. Einen ArtPoll senden schickt ein einzelnes kleines Paket an die Adresse des Art-Net-Knotens, die du eingestellt hast (nie an eine Broadcast-Adresse, höchstens einmal alle zwei Sekunden), und wartet drei Sekunden auf Antworten. Ein Knoten, der antwortet, wird mit Namen, Adresse und den Art-Net-Universen gezeigt, die er ausgibt, und der Reiter sagt, welche deiner Universen er aufführt. Zuhören öffnet den Port, an den VRChat seine eigenen Werte schickt (am Anfang 9001), für 5 bis 60 Sekunden und zeigt den Avatar und die Parameter-Adressen, die es sieht; nur dieser Rechner wird angenommen, außer du setzt das Häkchen bei Auch von anderen Rechnern annehmen, und auf diesem Port kann nur ein Programm gleichzeitig zuhören. VRChat meldet nur Werte, die sich geändert haben, also wurde ein Name, den du nicht siehst, nicht unbedingt abgelehnt. Einmal senden schickt einen OSC-Wert an die VRChat-Adresse für den Parameternamen, den du tippst oder wählst; eine laufende VRChat-Ausgabe überschreibt ihn bei der nächsten Aktualisierung.

**Profile.** Ein Profil hält deine Kanal-Zeilen, die Streifenanordnung, das Art-Net-Net, das erste Universum und die Rate sowie die VRChat-Parameter und die Rate unter einem Namen fest, bis zu 32. Aktuelle Einstellungen als neues Profil speichern legt eines an, Mit aktuellen Einstellungen aktualisieren ersetzt das gewählte, Anwenden übernimmt es in die Einstellungen, und Umbenennen, Duplizieren und Löschen tun, was sie sagen (Löschen fragt vorher). Adressen und Ports im Profil behalten ist am Anfang aus: Dann lässt das Anwenden eines Profils deine Adressen in Ruhe. Das Anwenden schaltet Art-Net, den Streifen oder VRChat nie ein, und es schaltet Art-Net oder VRChat aus, wenn das Profil eine andere Adresse oder einen anderen Port mitbringt, damit nichts von selbst an einen neuen Ort zu senden beginnt. Auswahl exportieren schreibt ein Profil in eine Datei, und Importieren fügt eine Profildatei unter einem freien Namen zur Liste hinzu, ohne sie anzuwenden.

**Speichern.** Die Profile werden in `stageprofiles.json` im Datenordner gespeichert, wenn du sie änderst, und die Datei wird erst gelesen, wenn du das Fenster öffnest. Eine Datei, die nicht gelesen werden kann, bleibt als `stageprofiles.json.damaged` erhalten. Die Profile gehören nicht zu Presets oder Show-Paketen. Einzelheiten, die Grenzen, die Messungen und was nicht getestet wurde, stehen in docs/adr/0069 des Projekts.

> Warnung: Das Werkzeug wurde mit einem simulierten Art-Net-Knoten und einem simulierten VRChat auf demselben Rechner und mit Software-Grafik getestet. Es wurde nicht mit echtem VRChat, HNode, einer echten VRSL-Welt oder einem echten Art-Net-Knoten ausprobiert, und die Reihenfolge von Kanälen und Blöcken im Streifen ist weiterhin nicht an einer echten VRSL-Welt geprüft. Nimm nicht an, dass ein Aufbau in VRChat funktioniert, nur weil das Werkzeug kein Problem zeigt.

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

# Plugins {#plugins}

## Was ein Plugin ist {#plugin-what}

Ein Plugin ist eine Bibliothek mit einer kleinen C-Schnittstelle, die Modulationsquellen und Bildquellen aus deinem eigenen Code hinzufügt. Eine Modulationsquelle ist eine Zahl von 0 bis 1 etwa 60 Mal pro Sekunde. Sie erscheint als Plugin 1 bis Plugin 8 neben den Audio-Bändern, du kannst sie also überall nutzen, wo ein Band erlaubt ist. Eine Bildquelle liefert etwa 30 Mal pro Sekunde ein Bild mit 1280 x 720 und erscheint als die Clips Plugin Source 1 bis Plugin Source 4.

> Warnung: Ein Plugin ist nativer Code und läuft mit denselben Rechten wie NyrexVJ. Es gibt keine Sandbox. Aktiviere nur Plugins aus Quellen, denen du vertraust.

## Plugins aktivieren {#plugin-enable}

Plugins sind aus, bis du sie anhakst. Einstellungen, Plugins listet die Plugin-Ordner auf, die im Ordner plugins des Datenordners gefunden werden. Ein Ordner braucht eine Datei `plugin.json`. Hak Aktivieren für ein Plugin an und wähl dann seine Quelle für Plugin 1 bis Plugin 8 oder für einen der vier Bild-Slots. Jede Quelle hat bis zu vier Parameter. Die Startoption `--no-plugins` schaltet alle Plugins für einen Lauf ab. Ein Plugin kann auch in einem Community-Paket kommen, das es hierher kopiert und ausgeschaltet lässt, siehe [Community-Pakete](#presets/community-packages).

## Sicherheit {#plugin-safety}

Plugin-Code läuft nie im Render-Thread. Jeder Aufruf hat ein Zeitbudget. Ein Plugin, das zu langsam ist, hängt oder fehlschlägt, wird für die Sitzung abgeschaltet, ohne das Bild anzuhalten, und die Liste zeigt, warum. Ein Plugin, das lief, als das Programm abstürzte, kommt in den abgesicherten Modus und bleibt aus, bis du es wieder aktivierst. Plugin-Bänder sind im Bühnen-Ausgang nicht verfügbar.

## Ein Plugin in einem eigenen Prozess ausführen {#plugin-process}

Einstellungen, Plugins hat für jedes Plugin das Kästchen In eigenem Prozess ausführen. Es ist standardmäßig aus. Ist es an, läuft das Plugin in einem zweiten NyrexVJ-Prozess, der für das Plugin gestartet wird. Stürzt das Plugin ab, hängt es oder verlangt zu viel Speicher, wird nur dieser Prozess beendet und NyrexVJ läuft weiter. Ein Prozess, der von selbst endete, wird innerhalb einer Minute bis zu 3 Mal neu gestartet, danach wird das Plugin für die Sitzung mit dem Grund *Prozess beendet* ausgeschaltet. Ein Plugin in eigenem Prozess kommt nicht in den abgesicherten Modus, weil das Programm nicht abgestürzt ist.

Das schützt die Show vor den Fehlern eines Plugins. Es ist **keine Sandbox**: Das Plugin hat dieselben Rechte wie NyrexVJ und kann weiterhin Dateien lesen, das Netzwerk nutzen und Programme starten. Der eigene Prozess kostet bei jedem Aufruf etwas Zeit. Kann das System den Prozess nicht starten, wird das Plugin nicht geladen und die Liste sagt es.

## Ein Plugin schreiben {#plugin-write}

Der C-Header, ein Beispiel-Plugin und die vollständige Referenz stehen in docs/PLUGINS.md des Projekts. Die Schnittstelle bleibt für jede 1.x-Version stabil. Ein Plugin muss nicht geändert werden, um in einem eigenen Prozess zu laufen.

# Einstellungen im Überblick {#settings}

## Einstellungen öffnen {#settings-open}

Öffne die Einstellungen über das Menü Einstellungen oder mit `Strg+,`. Das Fenster hat links eine Liste von Seiten.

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

![Die Seite Allgemein in den Einstellungen](settings-general.webp)

## Aussehen {#settings-appearance}

Das Farbthema ändert den Akzent der ganzen Oberfläche und sonst nichts. Es gibt elf Themen: Arena (der Standard, ein dunkles Türkisgrün), Studio, Orange, Blau, Rot, Grün, Lila, Pink, Cyan, Gold und Mono. Jedes davon hat das Aussehen von Resolume Arena: neutrale Grautöne ohne Farbstich, flache Ecken, graue Reiterleisten mit dunklerem gewähltem Reiter, flache Balken als Regler mit dem Namen rechtsbündig, dem Wert, zwei kleinen Feldern für Minus und Plus und einer dünnen Marke im Akzent, dunkle Bänder mit einem kleinen Dreieck über jeder Gruppe von Reglern, eine helle Tönung der gewählten Farbe mit dunklem Text für den gewählten Layer, das gewählte Deck und die laufende Spalte und die Sans-Serif-Schrift des Systems statt der eingebauten Pixelschrift. Eine Einrichtung, die vor 0.60.0 Studio benutzt hat, wird einmal auf Arena umgestellt. Hoher Kontrast behält seine eigenen hellen Umrandungen. Die Oberflächengröße skaliert alle Fenster und Texte, und Zurücksetzen stellt sie wieder her. Dieselbe Seite hat die Bildschirmskalierung, den hohen Kontrast, die Tastaturbedienung, das Zurücksetzen der Fensteranordnung und die Arbeitsbereiche; siehe [Oberfläche, Arbeitsbereiche und Barrierefreiheit](#interface).

# Oberfläche, Arbeitsbereiche und Barrierefreiheit {#interface}

Fenster, die du für eine einzelne Aufgabe öffnest (Einstellungen, Creator, das Handbuch, der Shader-Editor, der Node-Editor, die Zeitleiste und ähnliche), haben rechts in der Titelleiste einen Schließen-Knopf, ein kleines X. Klick darauf oder drücke `Esc`, solange ein solches Fenster vorn liegt und kein Feld bearbeitet wird, dann schließt sich das Fenster. Die Fenster mit einem Menüeintrag mit Häkchen (Video-Routing, Hot-Standby, das Zeitleistenfenster und der Node-Effekt-Editor) schließen sich auch, wenn du diesen Eintrag noch einmal wählst; die anderen öffnest du wieder über das Menü, mit dem du sie geöffnet hast.

## Das Menü Ansicht {#view-menu}

Das Menü Ansicht steht zwischen Bearbeiten und Ausgabe. Es hat alles aus diesem Kapitel, das du in einer Sekunde erreichen willst:

| Eintrag | Was er tut |
| --- | --- |
| Arbeitsbereiche | Listet deine gespeicherten Arbeitsbereiche, speichert die aktuelle Anordnung unter einem Namen und öffnet den Ort, an dem du sie verwaltest |
| Fensteranordnung zurücksetzen | Stellt die sieben Hauptfenster wieder in der Standardanordnung auf |
| Größere Oberfläche, Kleinere Oberfläche, Normale Oberflächengröße | Ändern die Größe der ganzen Oberfläche in Schritten von zehn Prozentpunkten (`Strg+=`, `Strg+-`, `Strg+0`) |
| Hoher Kontrast | Schaltet den Look mit hohem Kontrast an oder aus |
| Tastaturbedienung | Lässt dich mit der Tastatur zwischen den Bedienelementen wechseln |
| Statusleiste zeigen | Zeigt oder versteckt die Leiste unten |

## Arbeitsbereiche {#workspaces}

Ein Arbeitsbereich merkt sich, wo jedes Fenster sitzt und wie groß es ist: welche Fenster nebeneinander angedockt oder als Tabs gestapelt sind und Position und Größe der schwebenden Fenster. Er enthält keine Clips, Decks, Presets oder Einstellungen. Das Laden eines Arbeitsbereichs ändert die Anordnung und sonst nichts.

Zum Speichern wählst du Ansicht, Arbeitsbereiche, Aktuelle Anordnung speichern unter..., tippst einen Namen und drückst Enter. Du kannst es auch unter Einstellungen, Aussehen im Block Arbeitsbereiche tun, der außerdem jeden Arbeitsbereich mit seiner Bildschirmgröße, einer Laden-Schaltfläche, einer Exportieren-Schaltfläche und einer Löschen-Schaltfläche zeigt. Löschen fragt noch einmal nach (Wirklich löschen?), bevor die Datei entfernt wird.

- Ein Name wird auf 40 Byte gekürzt. Zeichen, die ein Dateiname nicht haben kann (`/ \ : * ? " < > |`), werden zu Leerzeichen, und mehrere Leerzeichen werden eins. Ein Name, der danach leer ist oder den Windows reserviert (`CON`, `PRN`, `AUX`, `NUL`, `COM1` bis `COM9`, `LPT1` bis `LPT9`), wird mit einer Meldung abgelehnt. Du kannst bis zu 32 Arbeitsbereiche behalten.
- Speichern unter einem vorhandenen Namen ersetzt diesen Arbeitsbereich. Groß- und Kleinschreibung zählen als derselbe Name.
- Die Dateien sind einfacher Text, eine je Arbeitsbereich, im Ordner `workspaces` des Datenordners, zum Beispiel `workspaces/Projektor-Abend.ini`. Du kannst eine auf einen anderen PC kopieren. Die ersten Zeilen sagen, von welchem Programm und mit welcher Fenstergröße sie gespeichert wurde.
- Eine Datei, die beschädigt oder zu groß ist oder von einer neueren Version von NyrexVJ stammt, steht als Beschädigt mit dem Grund in der Liste und lässt sich nicht laden. Das Programm löscht oder ändert sie nie.
- Angedockte Fenster behalten ihre Proportionen, wenn du einen Arbeitsbereich in ein Fenster anderer Größe lädst. Schwebende Fenster behalten die Position, mit der sie gespeichert wurden. Liegt eines außer Reichweite, holt Fensteranordnung zurücksetzen die Hauptfenster zurück.

### Einen Arbeitsbereich einem Freund geben {#workspaces-share}

Exportieren macht aus einem gespeicherten Arbeitsbereich eine einzelne Datei, die auf `.nyxlayout` endet, zum Beispiel `Projektor-Abend.nyxlayout`. Sie wird in den Ordner `layouts_out` des Datenordners geschrieben, und der Ordner öffnet sich, damit du die Datei weiterschicken kannst. Gibst du vorher im Feld Exportordner (optional) einen anderen Ordner an, landet die Datei dort, und Exportordner öffnen öffnet diesen Ordner. Willst du die Anordnung teilen, die du gerade hast, speichere sie vorher als Arbeitsbereich.

Um eine erhaltene Datei zu benutzen, ziehst du sie auf das NyrexVJ-Fenster oder gibst ihren Pfad im Feld Pfad einer .nyxlayout-Datei unter Einstellungen, Aussehen, Arbeitsbereiche ein und drückst Layout importieren. Die Anordnung kommt in deine Liste; du lädst sie dort oder unter Ansicht, Arbeitsbereiche. Auf dem Bildschirm ändert sich erst etwas, wenn du sie lädst, deine eigene Anordnung bleibt also sicher.

- Ein importiertes Layout ersetzt nie eines von dir. Ist der Name vergeben, wird eine Zahl angehängt (`Projektor-Abend 2`). Ein leerer oder reservierter Dateiname wird zu `Imported layout`.
- Die Datei wird wie ein gespeicherter Arbeitsbereich geprüft, bevor sie hinzukommt. Eine Datei, die kein Layout ist, beschädigt ist, größer als 256 KB ist oder von einer neueren NyrexVJ-Version stammt, wird mit einer Meldung abgelehnt, und nichts wird hinzugefügt. Du kannst bis zu 32 Arbeitsbereiche behalten; an dieser Grenze bittet dich ein Import, zuerst einen zu löschen.
- Ein Layout enthält nur die Anordnung und die Fenstergröße, bei der es gespeichert wurde, keine Clips, keine Pfade und keine Einstellungen, daher kannst du es bedenkenlos schicken. Hat der Bildschirm deines Freundes eine andere Größe, behalten angedockte Fenster ihre Proportionen.

## Oberflächengröße und Bildschirmskalierung {#interface-size}

Einstellungen, Aussehen, Skalierung hat zwei Bedienelemente.

- **Oberflächengröße** ist ein Regler von 0,70 bis 2,50 (70 bis 250 Prozent). Er skaliert den Text, den Abstand darum, die abgerundeten Ecken, die Scrollbalken und die Fenster, die in fester Größe aufgehen. Ein Fenster geht nie größer auf als das Hauptfenster. Zurücksetzen stellt 1,00 wieder her. Das Menü Ansicht und `Strg+=`, `Strg+-` und `Strg+0` tun dasselbe in Schritten.
- **Bildschirmskalierung übernehmen** ist standardmäßig aus. Wenn es an ist, folgt NyrexVJ zusätzlich der Skalierung, die dein Betriebssystem für den Bildschirm des Fensters einstellt (125 Prozent sind 1,25), zusätzlich zum Regler. Die aktuelle Bildschirmskalierung steht neben dem Kästchen.

Beide Einstellungen werden gespeichert. Es ändert sich nichts, bevor du sie benutzt.

Die beiden Einstellungen wirken zusammen, und zusammen haben sie eine Grenze: Oberflächengröße mal Bildschirmskalierung kann nicht über 4,00 gehen. Stellst du den Regler auf 2,50 an einem Bildschirm mit 200 Prozent Skalierung, nimmt NyrexVJ in diesem Lauf 2,00 für den Regler, damit die Fenster benutzbar bleiben. Der Wert, den du am Regler gewählt hast, bleibt gespeichert und wird nicht verändert. Die Bildschirmskalierung selbst wird von 0,75 bis 4,00 übernommen.

## Fenstergröße und Fensterposition {#window-size}

NyrexVJ merkt sich die Größe seines Hauptfensters und ob es maximiert war, und öffnet beim nächsten Mal genauso. Standard sind 1600 mal 900 ohne Maximieren; solange das Fenster diese Größe hat, wird nichts gespeichert.

Einstellungen, Aussehen, Fenster hat eine Option, **Fensterposition merken**. Sie ist standardmäßig aus. Ist sie an, öffnet sich das Fenster auch dort, wo du es verlassen hast; ist sie aus, wählt das System den Platz und nur die Größe bleibt erhalten.

Was auch immer gespeichert wurde: Das Fenster wird immer auf einen angeschlossenen Bildschirm zurückgeholt. Ist es größer als der nutzbare Teil dieses Bildschirms (der Bildschirm ohne Taskleiste), wird es kleiner gemacht. Läge es teilweise oder ganz außerhalb, wird es nach innen verschoben. Eine Position auf einem Bildschirm, den du abgesteckt hast, wird verworfen, und das Fenster öffnet sich dort, wo das System es hinsetzt. Eine gespeicherte Größe, die Unsinn ist (unter 640 mal 360 oder viel zu groß), wird ignoriert. Ein Fenster, das minimiert ist, ändert nichts an dem, was gespeichert wird.

`NyrexVJ --reset-interface` vergisst auch die gespeicherte Größe, die Position und den Zustand maximiert.

## Hoher Kontrast {#high-contrast}

Hoher Kontrast ist standardmäßig aus. Einstellungen, Aussehen, Kontrast (oder Ansicht, Hoher Kontrast) schaltet auf einen schwarzen Hintergrund mit weißem Text, kräftigere Ränder und einen gelben Fokusring um. Deine Themenfarbe bleibt als Akzent erhalten, aufgehellt, damit sie lesbar bleibt.

Die Farben wurden mit der Kontrastformel der WCAG berechnet. Im Look mit hohem Kontrast ist der normale Text auf Fenstern, Feldern, Schaltflächen und Menüs mindestens 7 zu 1 gegen die Farbe dahinter (4,5 zu 1 bei überfahrenen und gedrückten Einträgen), und Ränder, Fokusring und Häkchen sind mindestens 3 zu 1. Im Standard-Look liegt der Text bei etwa 11,7 zu 1 und der blassere Text bei etwa 5,7 zu 1; der blasse Text ist etwas heller als in früheren Versionen, wo er bei etwa 4,4 zu 1 lag und damit unter den 4,5 der WCAG. Die Prüfung läuft für alle zehn Themen. Es ist eine Rechnung mit Farbwerten: Sie sagt nichts darüber, wie ein Bildschirm, ein Projektor oder ein Raum das Gesehene verändert, und nichts über Farbfehlsichtigkeit.

## Tastaturbedienung {#keyboard-nav}

Die Tastaturbedienung ist standardmäßig aus. Einstellungen, Aussehen, Tastatur (oder Ansicht, Tastaturbedienung) schaltet sie ein.

- `Tab` und `Umschalt+Tab` gehen zum nächsten und vorherigen Bedienelement, die Pfeiltasten wechseln zwischen Nachbarn.
- `Enter` oder `Leertaste` drückt eine Schaltfläche oder schaltet ein Kästchen um.
- Das Bedienelement mit dem Tastaturfokus bekommt einen sichtbaren Ring. Der Ring erscheint, wenn du die Tastatur benutzt, und verschwindet, wenn du mit der Maus klickst.
- `Esc` verlässt das Bedienelement.
- Solange ein Bedienelement den Fokus hat, drückt die `Leertaste` es. Ohne fokussiertes Bedienelement tippt die `Leertaste` wie bisher das Tempo.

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

- Eine Kombination, die schon eine andere Aktion benutzt, wird abgelehnt, und die Meldung nennt diese Aktion. Es wird nichts stillschweigend weggenommen.
- Nicht vergeben lassen sich die Zifferntasten `1` bis `8` (sie starten Spalten und wechseln mit `Strg` die Decks), `Strg+Umschalt+Z` (immer Wiederherstellen) und `Alt+F4`. Diese Tasten funktionieren weiter, wie unter [Tastenkürzel und Maus](#shortcuts) steht.

Die Tasten in den Editoren wirken, solange dieser Editor vorn liegt. Das sind ihre Standardtasten:

| Editor | Standardtasten |
| --- | --- |
| Zeitleiste | `Strg+Z`, `Strg+Y` rückgängig und wiederherstellen, `Leertaste` abspielen oder pausieren, `Pos1` anhalten und zum Anfang springen, `Entf` oder `Rücktaste` den gewählten Keyframe oder Cue löschen |
| Node-Effekt-Editor | `Strg+Z`, `Strg+Y`, `Strg+C`, `Strg+X`, `Strg+V`, `Strg+D` duplizieren, `Strg+G` gruppieren, `Strg+A` alles wählen, `Entf` oder `Rücktaste`, `=`, `-` und `0` für Vergrößern, Verkleinern und Zurücksetzen |
| Ereignis- und Geometrie-Graph | wie der Node-Effekt-Editor ohne Gruppieren, und `F` passt den Graphen in die Ansicht ein |
| Clip Creator | `Strg+Z`, `Strg+Y`, `Strg+S` |
| Shader-Editor | `Strg+S` speichern, `F5` oder `Strg+Eingabe` jetzt kompilieren |
| Pixel-Mapping | die Pfeiltasten verschieben die gewählten Punkte, `Entf` entfernt sie, `Strg+A` wählt alle |

- Zwei Editoren können dieselbe Taste benutzen. Innerhalb eines Editors gehört eine Taste zu einer Aktion. Eine Taste eines Editors darf nicht zugleich eine Taste des Hauptfensters sein, außer Rückgängig, Wiederherstellen, Kopieren und Einfügen, die im Node-Editor, in der Zeitleiste und im Clip Creator ausgeschaltet sind, solange dieser Editor vorn liegt, und Tap-Tempo in der Zeitleiste.
- `Entf` und `Rücktaste` sind zwei Aktionen (die zweite Taste jedes Paars), so kannst du eine verschieben und die andere behalten.
- Die Tasten eines Editors müssen die Zusatztasten genau treffen: Bei gehaltener `Strg`-Taste löscht `Entf` nicht.
- Im Shader-Editor braucht eine Taste `Strg` oder eine Funktionstaste, weil jede andere Taste Text schreibt. Die Tasten, die Text bearbeiten (`Strg+A`, `L`, `C`, `X`, `V`, `Z`, `Y`, `/`, die Pfeiltasten, `Pos1`, `Ende`, `Tab`), lassen sich nicht ändern.
- Wenn du die Tastaturbedienung eingeschaltet hast, geht eine einzelne `Leertaste`, `Eingabe`, `Tab` oder Pfeiltaste an die Bedienung, solange ihr Fokusring sichtbar ist, und löst kein Tastenkürzel aus.
- Eine Tastenkürzel-Datei aus einer älteren Version hat keine Editor-Tasten und nimmt die Standardtasten. Hat sie schon eine Taste des Hauptfensters vergeben, die Standard einer Editor-Aktion ist (zum Beispiel `F` für Vollbild, das `In die Ansicht einpassen` im Graphen benutzt), behält das Hauptfenster sie, und die Editor-Aktion hat keine Taste, bis du eine setzt.
- Die Hilfetexte des Node-Editors und des Pixel-Mappings nennen die Standardtasten und sagen es, wenn du eine geändert hast.
- Die Zusatztasten müssen genau passen. `B` löst nicht aus, solange `Strg` gehalten wird, und `Strg+K` löst nicht aus, wenn zusätzlich `Umschalt` gedrückt ist. Vor Version 0.51.0 lösten einige Tasten, zum Beispiel `B` und `Leertaste`, auch mit gehaltener `Strg`-Taste aus.
- Die Tastenkürzel stehen in `shortcuts.json` im Datenordner. Ein Kürzel tut nichts, solange du in ein Textfeld tippst oder das Programm auf eine neue Taste wartet.
- Die Editoren (Clip Creator, Node-Editor, Zeitleiste, Shader-Editor) behalten ihre eigenen Tasten, etwa `Strg+Z`, `Entf` und `Leertaste`. Sie gehören nicht zur Tabelle und lassen sich nicht ändern.
- Rückgängig, Wiederherstellen, Kopieren und Einfügen wirken nur, solange das Hauptfenster den Fokus hat, siehe Rückgängig und Wiederherstellen in [Presets und Sitzungen](#presets). Das Tap-Tempo tut nichts, solange die Zeitleiste den Fokus hat, in der die `Leertaste` abspielt und pausiert.
- Eine Tastenkürzel-Datei aus einer früheren Version kennt Kopieren und Einfügen nicht. Beide bekommen `Strg+C` und `Strg+V`, außer du hast eine dieser Tasten einer anderen Aktion gegeben. Dann bleibt Kopieren oder Einfügen ohne Taste, und du kannst eine vergeben.

**Presets.** Unter der Tabelle enthält Presets zwei fertige Sätze und deine eigenen. Standard ist der Satz dieser Seite. Linke Hand legt jede Aktion in Reichweite der linken Hand, während die rechte an Maus oder Controller bleibt: Wiederherstellen `Strg+R`, Einstellungen `Strg+E`, Vollbild `F`, Nächstes Deck `E`, Vorheriges Deck `Q`, größere, kleinere und normale Oberfläche `Strg+Umschalt+E`, `Strg+Umschalt+Q` und `Strg+Umschalt+W`. Wähle einen Satz und drücke Preset anwenden, um alle Tastenkürzel auf einmal zu ersetzen. Um einen eigenen Satz zu behalten, tippe einen Namen und drücke Aktuelle Tastenkürzel als Preset speichern. Jedes Preset ist eine Datei im Ordner `shortcut-presets` des Datenordners (bis zu 64, ein Name mit bis zu 40 Zeichen ohne `/ \ : * ? " < > |`, ohne Punkt oder Leerzeichen am Anfang oder Ende). Preset löschen entfernt nach einem zweiten Klick nur diese Datei und lässt die benutzten Tastenkürzel, wie sie sind. Ein Preset, das beschädigt ist oder aus einer neueren Version stammt, wird abgelehnt, und deine Tastenkürzel bleiben.

## Die Node-Fläche zoomen {#canvas-zoom}

Die Fläche des Node-Effekt-Editors lässt sich zoomen. Halte `Strg` und drehe das Mausrad: Die Ansicht zoomt zur Maus hin, die Stelle unter der Maus bleibt also, wo sie ist. Das Rad allein verschiebt die Ansicht weiter. Die Tasten `=` und `-` zoomen hinein und heraus, und `0` geht zurück auf 100 Prozent, solange die Fläche den Fokus hat. Das Seitenfeld hat einen Block Zoom mit denselben drei Schaltflächen und dem aktuellen Wert. Der Zoom geht von 40 bis 250 Prozent, wird nicht mit dem Effekt gespeichert und ist von der Oberflächengröße getrennt. Mit dem Zoom-Node hat er nichts zu tun; das ist ein Effekt, der das Bild zoomt.

## Wenn Anordnung oder eine Einstellungsdatei beschädigt ist {#interface-recovery}

Ein Stromausfall oder eine Änderung von Hand kann eine Datei unlesbar machen. Beim Start prüft NyrexVJ drei Dateien im Datenordner und lässt nie zu, dass eine davon den Start blockiert.

| Datei | Was bei einer Beschädigung geschieht |
| --- | --- |
| `layout_v8.ini` (die Fensteranordnung) | Sie wird in `layout_v8.ini.bad` umbenannt und die Standardanordnung wird aufgebaut. Eine Anordnung mit Fensterpositionen weit außerhalb jedes Bildschirms gilt als beschädigt. |
| `settings.json` | Sie wird in `settings.json.bad` umbenannt und die Standardwerte gelten. Ein einzelner falscher Wert, etwa eine Oberflächengröße von 99, macht die Datei nicht beschädigt; dieser Wert wird in seinen Bereich geholt. |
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
- Alle bisherigen Prüfungen liefen in einem Fenster auf einem virtuellen Bildschirm, darunter 2560x1080 und 3440x1440. Ein echtes Display mit 125, 150 oder 200 Prozent, ein 4K-Bildschirm, ein Ultrawide-Monitor, ein kleiner Laptop-Bildschirm, zwei Bildschirme mit unterschiedlicher Skalierung und das Arbeiten nur mit der Tastatur wurden auf echter Ausrüstung nicht ausprobiert. Der Testplan führt sie als manuelle Tests.

# Tastenkürzel und Maus {#shortcuts}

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
| `Esc` | Vollbild verlassen |

Die Tasten tun nichts, solange du in ein Textfeld tippst. Im Zeitleisten-Fenster spielt die `Leertaste` ab und pausiert, und `Pos1` springt zum Anfang.

Die Editoren haben eigene Tasten, zum Beispiel `Strg+Z` und `Entf` im Node-Editor, und auch sie lassen sich ändern. Sie stehen unter Einstellungen, Tastenkürzel, Eigene Tastenkürzel (siehe [Oberfläche, Arbeitsbereiche und Barrierefreiheit](#interface)).

## Maus {#mouse}

| Aktion | Ergebnis |
| --- | --- |
| Zelle anklicken | Diesen Clip auf seinem Layer abspielen |
| Strg+Klick auf eine Zelle | In der Vorschau zeigen, ohne abzuspielen |
| Spaltenkopf anklicken | Die ganze Spalte starten |
| Rechtsklick auf eine Zelle | Einen Clip zuweisen oder leeren, die Zelle kopieren oder einfügen, oder Vorschau |
| Umschalt und eine Zelle auf eine andere ziehen | Die Zelle mit ihren Einstellungen verschieben |
| Rechtsklick auf den Namen einer Ebene | Die Ebene kopieren oder einfügen |
| Rechtsklick auf einen Effekt-Slot | Den Effekt kopieren, einfügen, nach oben oder unten schieben oder entfernen |
| Das Häkchen eines Effekt-Slots auf einen anderen Slot ziehen | Die Reihenfolge der Effekte ändern |
| Rechtsklick auf einen Deck-Knopf | Das Deck umbenennen, kopieren, füllen, leeren oder entfernen |
| Rechtsklick auf einen Regler | Auf den Standardwert zurücksetzen |
| Clip in der Bibliothek anklicken | In die gewählte Zelle legen und abspielen |
| Aus der Bibliothek auf eine Zelle ziehen | Den Clip zuweisen |
| Effekt in der Bibliothek anklicken oder ziehen | Zum gewählten Layer hinzufügen |
| B, S und X an einem Layer | Bypass, Solo und Stopp des Layers |

# Leistung {#performance}

## Warum sie wichtig ist {#perf-why}

Eine Live-Show braucht eine gleichmäßige Bildrate. NyrexVJ ist leicht, aber viele Layer, schwere Effekte, große Videos und 3D-Modelle summieren sich. Einstellungen, Leistung zeigt, was die Zeit braucht, und die Statusleiste kann die Zeiten zeigen, wenn du Zeiten in der Statusleiste zeigen anhakst.

![Die Seite Leistung in den Einstellungen](settings-performance.webp)

## Bildrate und Budget {#perf-frame}

Die Bildratenbegrenzung begrenzt, wie oft das Programm ein Bild zeichnet, mit oder ohne VSync. Eine niedrigere Grenze lässt auf demselben Computer mehr Grafik- und Prozessorzeit für VRChat. Das Bildzeit-Budget ist die Zeit, die ein Bild brauchen darf, abgeleitet aus deiner Ziel-Bildrate. Bilder darüber zählen als zu langsam, und die Seite zeigt, wie viele Bilder im Budget blieben, den Durchschnitt, die langsamsten fünf Prozent, die langsamsten ein Prozent und das schlechteste Bild.

Grafiktreiber-Resets erkennen (standardmäßig aus) bittet den Grafiktreiber, einen Reset zu melden, zum Beispiel die Zeitüberschreitung des Treibers, nach der Windows den Grafiktreiber neu startet. Wird ein Reset gemeldet, speichert NyrexVJ die Show, schreibt einen Autosave und startet sich neu, und die Show kommt aus der gespeicherten Sitzung zurück; ohne die Option kann ein Reset das Programm ohne Meldung beenden. Die Option ändert, wie der Treiber seinen Kontext erzeugt, deshalb ist sie aus, bis du sie auf deinem Computer ausprobiert hast, und sie gilt beim nächsten Start von NyrexVJ; nimmt der Treiber sie nicht an, startet NyrexVJ ohne sie und schreibt eine Zeile ins Log. Die Seite zeigt, ob die Erkennung in diesem Lauf aktiv ist. Ein Reset auf einer echten Grafikkarte wurde beim Schreiben nie ausgelöst, führe also den Test mit Win+Strg+Umschalt+B aus der Release-Checkliste auf deinem Computer aus, bevor du dich darauf verlässt.

## Renderqualität {#perf-quality}

Die Layer-Auflösung zeichnet die Layer und ihre Effekte in kleinerer Größe und skaliert sie hoch, wenn sie gemischt werden. Volle Qualität ändert nichts, Ausgewogen zeichnet mit 75 Prozent, Leistung mit 50 Prozent. Automatisch senkt die Auflösung in kleinen Schritten nur, solange ein Bild länger als das Budget braucht, und hebt sie wieder an, wenn Platz ist. Master-Effekte und jeder Ausgang bleiben in voller Auflösung.

## Grafikspeicher und Warnungen {#perf-memory}

Unter Grafikspeicher und Datenverkehr zeigt die Leistungsseite zwei Arten von Zahlen und hält sie getrennt. Vom Grafiktreiber gemessen ist, was der Treiber über die ganze Karte sagt, für alle Programme zusammen: belegter Speicher, freier Speicher und wie oft der Treiber Videospeicher in den Systemspeicher verschieben musste. Das können nur Treiber mit der Erweiterung GL_NVX_gpu_memory_info oder GL_ATI_meminfo, und Software-Renderer liefern sinnlose Werte, deshalb sagt die Seite auf vielen Computern, dass nichts Brauchbares gemeldet wird. Von NyrexVJ geschätzt ist, was NyrexVJ selbst angelegt hat: Render-Ziele, Vorschaubilder, Bilder, Videos, 3D-Szenen, Effekt-Puffer, Text und Partikel. VRChat oder ein anderes Programm sieht es nicht.

Speicherbudget (0 = aus) ist der meiste Grafikspeicher, den NyrexVJ belegen soll. Am Anfang ist es aus, und solange es 0 ist, ändert sich nichts. Mit einem Budget werden Clips, die nicht laufen und fünf Sekunden nicht benutzt wurden, entladen, wenn die Schätzung darüber liegt: zuerst vorbereitete Videos, dann Bilder, dann 3D-Szenen. Ein Clip, der läuft, wird nie entladen, und ein Clip, den du startest, nachdem er entladen wurde, wird wieder geladen, das kann einen Moment dauern. Reicht das nicht, schaltet NyrexVJ hoch: zuerst hört es auf, die nächsten Clips vorzubereiten, dann entlädt es nach einer Sekunde, und mit angehaktem Zusätzlich die Ebenenauflösung senken zeichnet es die Ebenen mit 75 und dann 50 Prozent. Es geht zurück, wenn wieder Platz ist.

Die Seite zeigt außerdem:

- Upload von Video und Live-Quellen: die Bilddaten, die NyrexVJ an den Treiber übergibt, pro Sekunde, die höchste Sekunde der letzten zehn und die Summe. Bilder und Modelle werden einmal geladen und nicht mitgezählt.
- Die langsamsten ein Prozent und, aus einem 60-Sekunden-Fenster, P95 und P99, späte Bilder (mehr als das 1,5-Fache des Budgets) und ausgefallene Bilder, aus der Zeit zwischen den Bildern geschätzt.
- Warnungen bei langsamen Bildern, ausgefallenen Bildern, Speicher nahe am oder über dem Budget, wenig freiem Speicher auf der Karte, Verschiebungen durch den Treiber und sehr hohem Upload. Sie erscheinen nach zwei Sekunden, verschwinden nach sechs und zeigen sich als farbige Zahl in der Statusleiste. Warngrenzen ändert die drei, die von deiner Show abhängen.

> Warnung: Die Schätzung zählt, was NyrexVJ angelegt hat, nicht was die Karte noch frei hat, und ein Budget kann VRChat nicht sehen. Liegt das Budget unter dem, was die laufenden Clips brauchen, lässt sich nichts freigeben, und die Seite sagt es. Erhöhe das Budget oder senke die Ebenenauflösung.

## Text und Partikel {#perf-generators}

Partikel-Obergrenze pro Ebene ist die größte Zahl an Partikeln, die ein Partikel-Clip gleichzeitig am Leben haben darf, von 64 bis 16.384, am Anfang 2048. Ist die Grenze erreicht, werden neuere Partikel verworfen und das Bild bleibt flüssig. Jedes Partikel kostet 24 Byte Grafikspeicher. Text- und Partikel-Clips in der Bibliothek zeigen blendet sie alle aus der Bibliothek aus. Experimentelle GPU-Partikel lässt Clips, die es verlangen, auf der Grafikkarte laufen, und Grafikspeicher für GPU-Partikel ist das Budget für alle zusammen, 8 bis 512 MB. Siehe [Text, Partikel und Effektketten](#generators/gpu-particles).

## Durchläufe, die nur kopieren {#perf-graph}

NyrexVJ baut das Bild Layer für Layer auf und kopiert das Ergebnis dann in die Ausgabe. Hat das Master-Bild keinen Effekt, keine Farbänderung und den vollen Pegel, ist diese letzte Kopie ein ganzer zusätzlicher Durchlauf über das Bild, der nichts ändert; dann wird der letzte Layer gleich in die Ausgabe gezeichnet. Dasselbe gilt für jedes der zwei Decks, solange ein Übergang läuft. Mit einem Farblook (LUT) fallen außerdem das zusätzliche Bild, das er früher brauchte, und das Zurückkopieren weg, und der Grafikspeicher dafür wird frei. Das Ergebnis ist dasselbe Bild, Bit für Bit; die Tests vergleichen jedes Pixel mit dem Schalter an und aus.

Der Schalter heißt **Durchläufe überspringen, die nur kopieren** und steht unter Einstellungen, Leistung, Render-Graph. Zu Beginn ist er an. Die Zeile darunter zählt die übersprungenen Durchläufe und Kopien. Schalte ihn aus, wenn du je einen Unterschied vermutest; sonst ändert sich nichts.

Ein Master-Effekt, eine Farbänderung im Master, ein Pegel unter voll, Blackout und ein Standby, der seine Ausgänge schwarz hält, ändern das Bild wirklich, deshalb bleibt der Durchlauf bei ihnen. Rückkopplungs-Effekte behalten ihre Puffer und Kopien, wie unter [Rückkopplungs-Effekte](#effects/feedback-effects) beschrieben. Effekte werden nicht zu einem Shader zusammengefasst, weil es dann nicht mehr genau die Effekte wären, die du gewählt hast.

## Was Zeit kostet {#perf-cost}

- Ein Layer mit Deckkraft null wird nicht gezeichnet, verborgene Layer kosten also nichts.
- Jeder Effekt ist ein weiterer Durchgang über das Bild. Ersetze einen Stapel Effekte durch einen Node-Effekt, wenn es geht.
- Große Videos kosten Dekodierzeit. HAP-Videos kosten fast nichts am Prozessor, siehe [Video- und Bild-Clips](#video).
- Live-Quellen werden drei Sekunden nach der letzten Nutzung geschlossen.
- 3D-Modelle und -Szenen kosten Grafikzeit entsprechend ihrer Dreieckszahl.

Die Seite zeigt auch den Speicher: eine Schätzung des Grafikspeichers, den Videospeicher und den Programmspeicher, und welcher Clip oder Effekt die Zeit braucht. Was der Treiber misst, das Speicherbudget und die Warnungen stehen in [Grafikspeicher und Warnungen](#performance/perf-memory). Gemessene Zahlen und Grenzen stehen in docs/PERFORMANCE.md des Projekts.

> Tipp: Läuft eine Show auf demselben Computer wie VRChat, setz eine Bildratenbegrenzung und stell die Layer-Auflösung auf Ausgewogen oder Automatisch. Der Spielraum ist mehr wert als ein etwas schärferes Bild.

# Dateien und der Datenordner {#files}

## Wo er liegt {#data-where}

NyrexVJ legt alles in seinem Datenordner ab. Unter Windows ist das `%APPDATA%\NyrexVJ`, unter Linux `~/.config/NyrexVJ`, oder `$XDG_CONFIG_HOME/NyrexVJ`, falls das gesetzt ist. Setze die Umgebungsvariable `NYREXVJ_DATA_DIR`, um einen anderen Ordner zu nutzen. Datei, Datenordner öffnen und Einstellungen, Info öffnen ihn.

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
| `nyrexvj.log` | Das Log, nützlich für Fehlerberichte |

## Sichern und umziehen {#data-backup}

Kopiere den Datenordner an einen sicheren Ort, um alles zu sichern. Zum Umzug auf einen anderen Computer kopierst du ihn dort an dieselbe Stelle. Presets und Sitzungen merken sich Clips über ihren Namen, behalte also die Dateinamen deiner Shader, Modelle und Medien, wenn du sie verschiebst. Um eine Show samt allem, was sie nutzt, umzuziehen, ist ein Show-Paket einfacher als den Ordner zu kopieren, siehe [Show-Pakete](#presets/show-packages).

Das Token der Web-Oberfläche liegt in einer eigenen Datei im Ordner. Gib es nicht weiter.

# Fehlersuche und häufige Fragen {#troubleshooting}

## Das Bild ist schwarz {#black-picture}

Prüf zuerst die einfachen Dinge. Ist Blackout an, die Taste `B` schaltet ihn um? Steht der Master-Pegel auf null? Steht die Layer-Deckkraft auf null oder der Layer auf Bypass? Spielt die Zelle wirklich? Ist das Ausgabefenster schwarz, das Fenster Ausgabe aber nicht, prüf die Ausgabe-Einstellungen, das Testbild und das Display.

## Die Visuals reagieren nicht auf die Musik {#no-reaction}

Wähl im Fenster Audio-Eingang eine Audioquelle. Die Anzeigen müssen sich bewegen. Tun sie das nicht, sagt das Fenster, dass auf diesem Gerät kein Ton ankommt. Spiel etwas auf dem gewählten Ausgang ab oder wähl eine andere Quelle. Prüf dann, dass ein Layer, der Master oder ein Effekt ein Band mit einer Stärke über null hat. Ohne Quelle folgen die Clips dem BPM-Takt.

## OBS zeigt nichts {#obs-nothing}

Spout funktioniert nur unter Windows. Hak Per Spout an OBS senden an, installiere das obs-spout2-plugin, füge in OBS eine Quelle Spout2 Capture hinzu und wähl den Sender. Ist es schwarz, prüf den Sendernamen. Als Alternative öffnest du das Ausgabefenster und nimmst es auf, oder nutzt NDI.

## Ein Video spielt nicht {#video-no-play}

Video braucht die FFmpeg-Bibliotheken. Sieh ins Clip-Fenster. Sagt es, dass FFmpeg fehlt, nutz FFmpeg einrichten. Spielt das Video ruckelig, sieh dir den Video-Monitor unter Einstellungen, Leistung an und probier eine HAP-Version der Datei.

## Ein Video sieht flau und grau aus {#hdr-flat}

Die Datei ist wahrscheinlich HDR, und der Video-Monitor unter Einstellungen, Leistung sagt das. Schalte unter Einstellungen, Leistung, Farbe HDR-Videos auf SDR abbilden (Tone Mapping) ein und lass Videofarben auf der Grafikkarte umrechnen an. Sieht es dann immer noch falsch aus, ändere Referenzweiß und Spitzenhelligkeit des Videos, oder wandle die Datei vor der Show in SDR um.

## Ein Shader lässt sich nicht kompilieren {#shader-error}

Das Clip-Fenster zeigt die Meldung mit der Zeilennummer deiner Datei. Korrigiere die Datei und speichere sie, NyrexVJ lädt sie neu. Bis dahin läuft die letzte funktionierende Version weiter.

## MIDI oder OSC tut nichts {#control-nothing}

Wähl bei MIDI das Gerät unter Gerät und prüf, dass der Controller nicht von einem anderen Programm benutzt wird. Prüf unter Linux, dass er in `aconnect -l` auftaucht. Hak bei OSC OSC-Nachrichten empfangen an, nutz Port 9010 und erlaube das Programm in deiner Firewall, wenn der Sender ein anderer Computer ist. Die Einstellungsseite zeigt die letzte Nachricht, die angekommen ist. Prüf bei DMX, ob DMX über Art-Net empfangen angehakt ist, ob der Port stimmt und ob das Pult an diesen Computer sendet und nicht an einen anderen. Das Fenster zeigt, wie viele Pakete angekommen sind.

## Das Programm ist abgestürzt {#crash}

NyrexVJ speichert die Sitzung alle 30 Sekunden. Nach einem Absturz fragt der nächste Start, von welchem Autosave du weitermachen willst, und zeigt einen Absturzbericht. Häng diesen Bericht und das Ende von `nyrexvj.log` an einen Fehlerbericht auf GitHub.

## Fragen, die oft kommen {#faq}

Ist es kostenlos? Ja. NyrexVJ ist Open Source unter der MIT-Lizenz.

Braucht es das Internet? Nur um nach Updates zu suchen und, wenn du die Schaltfläche drückst, um FFmpeg herunterzuladen. Alles andere funktioniert offline.

Läuft es unter macOS? Nein. Es gibt Builds für Windows und Linux.

Kann ich es mit VRChat nutzen? Ja, schick das Bild an OBS oder nimm das Ausgabefenster auf, und nutze die VRChat-Parameter der Seite Bühne, wenn du magst. Spout gibt es nur unter Windows.

Warum bleiben die Clip-Namen englisch? Damit sie zu dem passen, wie andere VJ-Programme sie nennen.

# Die Befehlszeile {#cli}

## Häufige Optionen {#cli-common}

NyrexVJ lässt sich mit Optionen starten. Die meisten sind für Tests und Screenshots, ein paar sind im Alltag nützlich.

| Option | Wirkung |
| --- | --- |
| `--preset NAME` | Beim Start ein Werks- oder eigenes Preset laden |
| `--fresh` | Die gespeicherte Sitzung ignorieren |
| `--lang CODE` | In dieser Sprache starten: en, de, es, fr, it, pt, nl, ja oder der Code einer Sprachdatei |
| `--output` | Die Ausgabefenster beim Start öffnen |
| `--venue NAME` | Beim Start ein gespeichertes Venue-Setup laden |
| `--ndi NAME` | Den NDI-Sender mit diesem Namen starten |
| `--osc-port N` | Auf OSC an Port N hören, auch wenn es in den Einstellungen aus ist |
| `--audio-demo` | Das Demo-Audiosignal nutzen |
| `--no-update-check` | Die Update-Prüfung überspringen |
| `--no-plugins` | Plugins für diesen Lauf abschalten |
| `--welcome` und `--no-welcome` | Das Willkommensfenster erzwingen oder überspringen |
| `--manual` | Dieses Handbuch beim Start öffnen, auf Wunsch bei einem Kapitel, zum Beispiel `--manual outputs` |
| `--timeline` | Das Fenster der Show-Zeitleiste beim Start öffnen |
| `--show-packages` | Das Fenster Show-Paket beim Start öffnen, im Tab Exportieren, oder mit `--show-packages 1` im Tab Importieren |
| `--community-packages` | Das Fenster Community-Pakete beim Start öffnen, im Tab Installiert, mit `--community-packages 1` im Tab Installieren oder mit `2` im Tab Erstellen |
| `--pack-build ORDNER DATEI` | Ein Community-Paket aus einem Ordner bauen und beenden, mit `--pack-overwrite`, um eine vorhandene Datei zu ersetzen |
| `--pack-info DATEI` | Zeigen, was ein Community-Paket enthält und ob es sich installieren ließe, und beenden |
| `--pack-install DATEI` | Ein Community-Paket installieren und beenden, mit `--pack-accept-plugin`, `--pack-allow-downgrade`, `--pack-keep-mine` oder `--pack-replace`, wo sie nötig sind |
| `--pack-remove KENNUNG` | Ein installiertes Community-Paket entfernen und beenden |
| `--generators` | Das Fenster Text und Partikel beim Start öffnen, im Tab Text, oder mit `--generators 1` im Tab Partikel |
| `--chains` | Das Fenster Effektketten beim Start für Ebene 1 öffnen, für Ebene 2 bis 4 mit `--chains 1` bis `--chains 3` und für den Master mit `--chains 4`; `--chain-select NAME` wählt eine Kette aus |
| `--generator-selftest` | Text- und Partikel-Clips in der echten Engine prüfen und beenden, mit einer Bilderzahl dahinter für einen Benchmark und `--bench-out DATEI.json` für das Ergebnis |
| `--settings IDX` | Die Einstellungen auf Seite IDX öffnen, ab 0 gezählt in der Reihenfolge der Seitenliste |
| `--check-shaders` | Jeden Shader kompilieren und beenden |
| `--shader-editor [DATEI]` | Den Shader-Editor beim Start öffnen, mit einer Datei aus dem Ordner shaders, wenn du eine angibst, sonst mit einer Vorlage |
| `--shader-editor-selftest [BILDER]` | Den Shader-Editor in der echten Engine prüfen und beenden, mit einer Bilderzahl danach für einen Benchmark und `--bench-out DATEI.json` für das Ergebnis |
| `--shader-editor-uitest` | Den Shader-Editor mit echten Tasten- und Mausereignissen bedienen, prüfen, was er enthält, und mit Code 0 oder 1 beenden, mit `--bench-out DATEI.json` für das Ergebnis |
| `--reset-layout` | Die gespeicherte Fensteranordnung als `layout_v8.ini.bad` beiseitelegen und die Standardanordnung aufbauen, für ein Fenster, das sich nicht mehr bedienen lässt |
| `--reset-interface` | Wie `--reset-layout`, legt außerdem die Kürzeldatei beiseite und setzt Oberflächengröße, Bildschirmskalierung, Kontrast, Tastaturbedienung und die gemerkte Fenstergröße und -position zurück |
| `--interface-uitest` | Die Oberfläche mit echten Tasten- und Mausereignissen bedienen (Arbeitsbereiche, Kürzel, Größen, hoher Kontrast, Tastaturbedienung, Zoom der Node-Fläche, Fenstergrößen bis 3440x1440), das Ergebnis prüfen und mit Code 0 oder 1 beenden, mit `--bench-out DATEI.json` für das Ergebnis; mit `NYREXVJ_DATA_DIR` benutzen. Schlägt fehl, wenn zwei Elemente eines Fensters dieselbe ID haben |
| `--id-audit` | Zählt, während das Programm läuft, die Oberflächenelemente, deren ID im selben Fenster und Frame zweimal vorkommt, schreibt das Ergebnis beim Beenden ins Log und beendet mit Code 1, wenn es eines gibt. Aus, solange du es nicht angibst; braucht einen Build mit den Hooks der Oberflächenbibliothek, was der Standard ist |
| `--library-kind N` | Die Clip-Liste der Bibliothek auf Art N starten, von 0 (Alle) bis 11 (Routing). Ein anderer Wert, ein Text oder keine Zahl wird mit einer Zeile im Log und Exit-Code 2 abgelehnt, und es öffnet sich kein Fenster |
| `--routing-selftest [BILDER]` | Das Video-Routing in der echten Engine prüfen und beenden, mit einer Bildanzahl dahinter für einen Benchmark und `--bench-out DATEI.json` für das Ergebnis |
| `--routing-demo` | Ein kleines Beispiel mit Routing-Clips aufbauen und das Fenster Video-Routing öffnen, für Screenshots |
| `--netsync-selftest` | Den Netzwerk-Sync in der echten Engine in beiden Rollen mit einem verlustbehafteten Relais prüfen und mit Code 0 oder 1 beenden, mit `--bench-out DATEI.json` für das Ergebnis; er ersetzt die Schlüsseldatei für den Lauf und legt sie zurück, nutze also `NYREXVJ_DATA_DIR` |
| `--netsync-report DATEI` | Beim Beenden einen JSON-Bericht über den Netzwerk-Sync schreiben: Rolle, Zustand, Zähler, Uhr, jeder synchronisierte Regler und eine Beat-Probe pro Bild |
| `--run-seconds N` | Das Programm nach N Sekunden Echtzeit schließen, für Tests |
| `--failover-selftest` | Hot-Standby in der echten Engine mit einem simulierten Primär-PC prüfen (Bereitschaft, ein gehaltener schwarzer Ausgang, die automatische Übernahme, ein Zurücktreten, ein sauberes Schließen, eine Übernahme von Hand und ein Clip, der sich nicht decodieren lässt) und mit Code 0 oder 1 beenden, mit `--bench-out DATEI.json` für das Ergebnis; er benutzt einen temporären Datenordner |
| `--failover-report DATEI` | Etwa zweimal pro Sekunde und beim Beenden einen JSON-Bericht über Hot-Standby schreiben: Zustand, Bereitschaftsprüfungen, gemessene Zeiten und Ereignisse |
| `--failover-takeover-at N` | N Sekunden nach dem Start eine Übernahme von Hand anfordern und 0,7 Sekunden später bestätigen, für Tests |
| `--pixelmap-selftest` | Das Pixel-Mapping in der echten Engine prüfen (den Sampler und seine Größenänderung, das Zurücklesen der echten Ausgabe und einen Live-Lauf gegen einen UDP-Empfänger: Art-Net-Kopf, Universen, Farben in den Ecken einer Matrix, Farbreihenfolge, Schwarz beim Verlassen von Live, nichts gesendet bei Aus) und mit Code 0 oder 1 beenden, mit `--bench-out DATEI.json` für das Ergebnis und die Zeiten; es nutzt einen temporären Datenordner |
| `--stagesim-selftest` | Den Bühnen-Simulator in der echten Engine prüfen (Anlegen und Freigeben der Ansicht, die Testbilder auf einer Projektionsfläche, der Kegel und die Rückseite einer Fläche, zwei Projektoren, die sich addieren, und die Kantenüberblendung, das echte Ausgabebild durch einen Ausschnitt und eine Betrachterkamera, eine vom Pixel-Mapping gespeiste LED-Wand, der wiederhergestellte OpenGL-Zustand sowie Zeit und Videospeicher bei drei Größen) und mit Code 0 oder 1 beenden, mit `--bench-out DATEI.json` für das Ergebnis und die Zeiten; es nutzt einen temporären Datenordner |
| `--stagetool-selftest` | Das VRChat-Bühnenwerkzeug im echten Programm prüfen (der echte Sender liefert seine genutzten Universen an einen falschen Knoten über den Loopback mit gemessener Rundenzeit, ein ungenutztes Universum bleibt still, das Einzelkanal-Muster auf dem Draht, die OSC-Pakete des echten Senders, die Abfrage gegen einen simulierten Art-Net-Knoten und ein simuliertes VRChat, ein Testwert, ausgeschaltete Ausgänge senden nichts und öffnen keinen Socket, ein Profil mit anderer Adresse schaltet die Sender aus, und der Profilspeicher) und mit Code 0 oder 1 beenden, mit `--bench-out DATEI.json` für das Ergebnis und die Zeiten; es nutzt einen temporären Datenordner |
| `--djshow-selftest` | Die DJ-Show im echten Programm prüfen (die echte Engine, Steuerungsschicht und Beat-Clock, gespeist von einer simulierten MIDI-Clock: Aus tut nichts, ein Song, den eine MIDI-Note auf einem Taktstrich startet, ein Clip, der mit der Start-Quantisierung auf Takt auf seinem eigenen Beat startet und mit ausgeschaltetem genauen Start einen Takt später, kontinuierliche und Schalter-Cues, eine Handbewegung, die in Ruhe gelassen wird, die abgelehnte Tempo-Steuerung, ein Probelauf, der nichts bewegt, ein zweiter Song aus einer OSC-Nachricht und eine verlorene Beat-Quelle, die gehalten wird und ohne Stoß weitermacht) und mit Exit-Code 0 oder 1 beenden, mit `--bench-out DATEI.json` für das Ergebnis und die Zeiten; die Show-Datei liegt dabei in einem temporären Ordner und deine eigenen Sets bleiben unberührt |
| `--offline-selftest` | Den Offline-Render im echten Programm prüfen (dieselbe Show zweimal ergibt identische Bilder, ein langsamer Encoder und eine Pause ändern kein Bild, ein abgebrochener Job löscht seine Datei, ein Schreibfehler lässt einen Job scheitern und der nächste läuft, das Aufwärmen, ein Startversatz, die Timeline und eine Audiodatei, eine halbtransparente Ebene, ein fehlender Clip, übersprungene Live-Clips, 1080p und 4K, der Speicher über mehrere Jobs und ein Job, der am Speicherlimit stoppt) und mit Exit-Code 0 oder 1 beenden, mit `--bench-out DATEI.json` für das Ergebnis; die Dateien liegen in einem temporären Ordner und deine eigene Warteschlange bleibt unberührt |
| `--collab-selftest` | Die Live-Zusammenarbeit im echten Programm prüfen (die echte Engine und ein echter TCP-Port: standardmäßig aus und ruhig, ein Gastgeber mit Bearbeiter, Betrachter und einer falschen Einladung, Live-Änderungen, die warten, bis sie übernommen werden, gleichzeitige Änderungen an verschiedenen Werten und am selben, ein Netzausfall, ein Rückgängig, das den Gastgeber erreicht, zeitgemessene Hin- und Rückwege und eine Massenänderung in einer Show mit 16 Decks) und mit Exit-Code 0 oder 1 beenden, mit `--bench-out DATEI.json` für das Ergebnis und die Messwerte; sie nutzt eine temporäre Einladungsdatei und lässt deine eigenen Einstellungen und Einladungen unberührt |
| `--modal-selftest` | Prüfen, dass Engine und Oberfläche weiterlaufen, wenn das System dem Programm die Schleife wegnimmt, wie Windows es tut, solange du das Fenster ziehst oder ein Menü offen hältst: nach jedem normalen Bild läuft zusätzlich derselbe Bildschritt, den Windows dort aufruft; die Bilder müssen gezählt werden, die Showuhr darf der Echtzeit nicht vorauslaufen (keine Zeit doppelt gezählt) und OpenGL darf keinen Fehler melden; läuft sechs Sekunden, wenn `--run-seconds` nichts anderes sagt, und beendet mit Code 0 oder 1, mit `--bench-out DATEI.json` für die Zahlen |

## Tests und Messungen {#cli-tests}

Es gibt Optionen, die Selbsttests und Benchmarks ausführen und dann beenden, zum Beispiel für Shader, Ausgänge, Aufnahme, Live-Quellen, die Web-Oberfläche und den 3D-Player. Sie sind in der README und in docs/TESTING.md des Projekts beschrieben. Optionen, die einen Wert brauchen, nehmen ihn als nächstes Wort.

# Sprachen {#languages}

## Eingebaute Sprachen {#lang-built-in}

Englisch ist die Standardsprache. Deutsch, Spanisch, Französisch, Italienisch, Portugiesisch, Niederländisch und Japanisch sind eingebaut. Ändere die Sprache unter Einstellungen, Allgemein, unter Hilfe, Sprache oder im Willkommensfenster. Die Wahl wird gespeichert. Alles außer Deutsch wurde mit maschineller Hilfe übersetzt und ist noch nicht von Muttersprachlern geprüft. Korrekturen sind auf GitHub willkommen.

Dieses Handbuch gibt es auf Englisch und Deutsch. Bei jeder anderen Sprache als Deutsch zeigt das Programm das englische Handbuch.

## Japanisch {#japanese}

Japanisch braucht eine japanische Schrift auf dem Computer, Yu Gothic oder Meiryo unter Windows und Noto Sans CJK unter Linux. NyrexVJ fügt sie seiner eigenen Schrift nur für die fehlenden Zeichen hinzu. Es wird nichts mitgeliefert. Ohne so eine Schrift kann der japanische Text nicht angezeigt werden, und die Einstellungen sagen das.

## Deine eigene Sprache {#own-language}

Eine Sprache ist eine `.json`-Datei im Ordner languages. Einstellungen, Allgemein, Übersetzungsvorlage exportieren schreibt eine Datei mit jedem Text. Kopiere sie, setz einen Code und einen Namen und übersetze, was du willst. Texte, die du auslässt, bleiben englisch. Drück dann Sprachen neu laden. Die Schrift zeigt bei eigenen Sprachen nur lateinische Buchstaben. Alles ist in docs/LANGUAGES.md des Projekts erklärt.

# Glossar {#glossary}

## Begriffe {#terms}

Das sind die Wörter, die dieses Handbuch für Teile des Programms und für Show-Begriffe nutzt, in alphabetischer Reihenfolge.

| Begriff | Bedeutung |
| --- | --- |
| Blackout | Macht das fertige Bild auf einen Schlag schwarz, Taste B |
| Bypass | Überspringt einen Layer oder Effekt, als wäre er nicht da |
| Clip | Etwas, das ein Bild zeichnet: ein generativer Clip, ein Video, ein Bild, ein Modell, ein Shader oder eine Live-Quelle |
| Cue | Eine Aktion, die zu einer Zeit des Timecodes auslöst |
| Deck | Ein vollständiger Satz aus vier Layern und acht Spalten, es gibt 16 |
| Effekt | Eine Veränderung, die auf das Bild eines Layers oder des Masters angewendet wird |
| Gate | Ein Modus, in dem ein Effekt nur zu sehen ist, solange ein Band laut ist |
| ISF | Interactive Shader Format, ein Shader-Dateiformat mit Beschreibungskopf |
| Kick | Ein kurzer Puls, den die Analyse auf den Bass-Beats findet |
| Komposition | Alles an einer Show: Decks, Layer, Effekte, Farben und Einstellungen |
| Layer | Eine von vier Ebenen des Bildes, höhere Layer liegen über niedrigeren |
| LFO | Ein Niederfrequenz-Oszillator, eine Bewegung, die sich über eine Zahl Beats wiederholt |
| LTC | Linear Timecode, Timecode, der als Audiosignal kommt |
| Makro | Ein Regler, der viele Werte auf einmal steuern kann |
| Master | Das fertige Bild und die Regler, die auf alles davon wirken |
| Mischmodus | Wie sich ein Layer mit den Layern darunter mischt |
| MTC | MIDI-Timecode |
| NDI | Ein Weg, ein Bild über das Netzwerk zu senden |
| Preset | Ein gespeicherter Look mit allen 16 Decks |
| Sitzung | Der Zustand des Programms, wie du ihn verlassen hast, beim nächsten Start wiederhergestellt |
| Slice | Ein Teil eines Ausgangs mit eigenem Bildausschnitt, eigener Verzerrung, Maske und Farbe |
| Spalte | Die acht Zellen mit derselben Nummer über alle Layer, gemeinsam gestartet |
| Spout | Ein Weg, ein Bild zwischen Programmen unter Windows zu teilen |
| Tap-Tempo | Das Tempo einstellen, indem du im Takt der Musik auf eine Taste tippst |
| Venue-Setup | Die gespeicherten Ausgabe- und Mapping-Einstellungen eines Raums |
| VRSL | VR Stage Lighting, das DMX-Daten aus einem Streifen im Video liest |
| Zelle | Ein Platz im Clip-Raster, der einen Clip enthält |
