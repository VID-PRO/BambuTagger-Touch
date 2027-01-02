<p align="center">
  <img src="Logo/klein.png" alt="BambuTagger" width="220">
</p>

<h1 align="center">BambuTagger-TagBuddy</h1>

<p align="center">
  <strong>RFID-Tags von Bambu-Lab-Filamentspulen lesen, klonen und schreiben</strong><br>
  Guition JC8048W550 5″ 800×480 Touch-Oberfläche · RC522 RFID · eingebettete React/Vite-Weboberfläche
</p>

<p align="center">
  <a href="https://www.bambutagger.de"><img alt="BambuTagger" src="https://img.shields.io/badge/BambuTagger-Project-00C64D?style=flat-square"></a>
  <img alt="Platform" src="https://img.shields.io/badge/Platform-ESP32--S3-2D2D2D?style=flat-square">
  <img alt="Framework" src="https://img.shields.io/badge/Framework-Arduino-2D2D2D?style=flat-square">
  <img alt="Web UI" src="https://img.shields.io/badge/Web_UI-React_%2B_Vite-61DAFB?style=flat-square">
  <a href="LICENSE"><img alt="License" src="https://img.shields.io/badge/License-AGPL--3.0-blue?style=flat-square"></a>
  <a href="https://ko-fi.com/bambutagger"><img alt="Ko-fi" src="https://img.shields.io/badge/Ko--fi-Support-FF5E5B?style=flat-square&logo=ko-fi&logoColor=white"></a>
</p>

[English](README.md) | **Deutsch**

<p align="center">
  <a href="docs/screenshots/overview.png"><img src="docs/screenshots/overview.png" alt="BambuTagger-TagBuddy Weboberfläche – Übersicht mit Live-Statusleiste, Speicherkacheln, Details zum zuletzt gelesenen Tag und Schnelllinks" width="760"></a><br>
  <sub><b>Web-UI · Übersicht</b> — Live-Statusleiste, Speicherkacheln, Details zum zuletzt gelesenen Tag und Schnelllinks (Demo-Modus).</sub>
</p>

> [!NOTE]
> Unabhängiges Community-Projekt — nicht mit Bambu Lab verbunden und werden von Bambu Lab nicht unterstützt. Bambu-Lab-Marken und Spulen-Tag-Datenformate sind Eigentum ihrer jeweiligen Inhaber.

---

## Screenshots

<table>
  <tr>
    <td align="center" width="50%">
      <a href="docs/screenshots/local-library.png"><img src="docs/screenshots/local-library.png" alt="Lokale Bibliothek Web-UI mit Upload-Bereich, FAT-Ordnern und gespeicherten Tag-Dateien" width="380"></a><br>
      <sub><b>Lokale Bibliothek</b> — .bin-Dumps hochladen, im FAT-Speicher browsen und direkt auf Tags schreiben</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/screenshots/github-library.png"><img src="docs/screenshots/github-library.png" alt="GitHub-Bibliothek Web-UI beim Durchsuchen von Repository-Ordnern und Tag-Dateien mit Download-Schaltflächen" width="380"></a><br>
      <sub><b>GitHub-Bibliothek</b> — Bambu-Lab-RFID-Library durchsuchen und Dumps in den FAT-Speicher laden</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="docs/screenshots/bambuman-library.png"><img src="docs/screenshots/bambuman-library.png" alt="BambuMan Web-UI mit Katalogsuche, Filter und Formular zum Laden per UID" width="380"></a><br>
      <sub><b>BambuMan</b> — Community-Katalog synchronisieren, nach Material/Farbe suchen und Dumps per UID laden</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/screenshots/system.png"><img src="docs/screenshots/system.png" alt="Systemseite mit Geräteinfo, Speichernutzung, Verbindungszustand und Details zum zuletzt gelesenen Tag" width="380"></a><br>
      <sub><b>System &amp; letzter Tag</b> — Geräteinfo, Speicherbelegung, Zustand und zuletzt gelesener RFID-Tag</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="docs/screenshots/ota.png"><img src="docs/screenshots/ota.png" alt="Firmware-Seite mit Geräteinfo, GitHub-Release-Prüfung und Ein-Klick-OTA-Installation" width="380"></a><br>
      <sub><b>Firmware &amp; Update</b> — GitHub-Release prüfen und Firmware direkt auf dem TagBuddy installieren</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/screenshots/config.png"><img src="docs/screenshots/config.png" alt="Konfigurationsseite mit WLAN-Status, Netzwerkscan, GitHub-Token und Hotspot-Fallback" width="380"></a><br>
      <sub><b>Konfiguration</b> — WLAN scannen/verbinden, GitHub-Token und Hotspot-Fallback</sub>
    </td>
  </tr>
</table>

Die Screenshots stammen aus dem eingebauten Demo-Modus (`?demo=1`) der eingebetteten Web-Oberfläche.

---

## Funktionen

| Kategorie | Details |
| ---------- | --------- |
| **RFID** | Bambu-Lab-MIFARE-Classic-1K-Spulentags lesen, klonen und schreiben; TigerTag-, OpenSpool-, OpenTag3D- und SpoolEase-NTAG-Formate lesen; TigerTag- (inklusive **TigerTag+-Katalogsuche** getrennt nach Marke, Typ/Untertyp und Farbe), OpenSpool- und OpenTag3D-Tags mit interaktiver Material-/Farb-/Temperaturauswahl **erstellen**; **1 oder 2 Tags**-Abfrage bei jeder Schreiboption (TigerTag-Twin-Index/Anzahl `0x11`/`0x12`/`0x22`, identische doppelte Schreibvorgänge für OpenSpool/OpenTag3D/MIFARE-Dumps und Klone) |
| **Etikettendrucker** | Optionaler **Clabel CT221B** über Bluetooth LE (TSPL); nach jedem erfolgreichen Schreiben fragt der TagBuddy, ob ein 40×30-mm-Spulenetikett gedruckt werden soll. Das Etikett wird lokal gerendert (Marke, Material/Typ, Farbfeld + Hex, Temperatur, Gewicht, Durchmesser, Fußzeile) und mit 203 dpi gedruckt; der Drucker wird automatisch gefunden und seine BLE-Adresse im NVS gespeichert |
| **Magic-Card-Unterstützung** | Gen1A (0x40/0x43-Backdoor), Gen2 (CUID/FUID implizit), Gen3 (APDU), Gen4 (GTU/GDM-CF-Befehl) |
| **Schlüsselableitung** | HKDF-SHA256 mit Bambu-Lab-Salt — keine fest codierten Schlüssel |
| **Touch-Oberfläche** | Dunkle 800×480-Oberfläche im SpoolBuddy-Stil: 40-px-Kopfzeile mit Wortmarke, 28-px-Titelleiste, Live-Statusleiste, 48-px-Navigation unten (**Read / Clone / Write / Library / Tool / System**) mit **Read** als Startseite, **Library**-Auswahl für GitHub/BambuMan und **System** inklusive OTA-Update; dunkle Karten, grüne Akzente und FreeSans-Schriften |
| **Bildschirmschoner** | Inaktivitätsverhalten im SpoolBuddy-Stil: Die Hintergrundbeleuchtung dunkelt nach dem **Dim after**-Timeout auf 20 % ab und schaltet nach **Sleep after** vollständig ab (Standard 5/10 min; in der Web-Oberfläche konfigurierbar, `0` = Nie, im NVS gespeichert). Ein Tippen weckt den Bildschirm und wird für diesen Druck geschluckt, damit keine Schaltfläche darunter ausgelöst wird; Tag-Scans und aktive Fortschritts-Neuzeichnungen wecken bzw. halten ihn ebenfalls wach |
| **Web-Oberfläche** | Moderne deutsche React/Vite-Oberfläche (Übersicht, Lokale Bibliothek, GitHub-Bibliothek, BambuMan, System, Firmware, Konfiguration), eingebettet als gzip-Assets; Live-Statusleiste, Speicheraufschlüsselung mit Entfernung des Full Download, Demo-Modus (`?demo=1`), responsiv |
| **GitHub-Browser** | Dump-Dateien direkt auf dem Gerät per Fingertipp durchsuchen und herunterladen |
| **OTA-Updates** | Integriert unter **System** auf dem Display (plus Firmware-Seite in der Web-Oberfläche); prüft GitHub-Releases und flasht mit Live-Fortschrittsbalken |
| **BambuMan-Katalog** | Browser auf dem Gerät + Websuche; schnelle Katalogsynchronisierung speichert `/BM/catalog.json`, **Full Download** speichert alle ~11k Tags in einem kompakten komprimierten Paket (`/BM/pack.bin` + `/BM/pack.idx`, ~7,3 MB) und extrahiert Dumps bei Bedarf nach `/BM/cache` |
| **Dateiverwaltung** | `.bin`-Dumps hochladen, FAT-Verzeichnisbaum durchsuchen, Dateien oder alle Benutzer-Dumps auf einmal löschen; interne Ordner `/BM` und `/tigertag` sind ausgeblendet und geschützt; die Web-Oberfläche zeigt eine FAT-Speicheraufschlüsselung und kann das Full-Download-Paket separat entfernen |
| **WLAN** | Automatischer STA-Modus beim Start; AP-Fallback `BambuTagger-TagBuddy` / `987654321`; Signalstärke-Symbol in der Kopfzeile |
| **Serielles Debugging** | Zeitgestempelte Ausgabe; deaktivierbar mit `#define DEBUG_SERIAL 0` |

---

## Hardware

![BambuTagger-TagBuddy-Gerät mit 5-Zoll-Touchdisplay](docs/images/display/read.png)
*BambuTagger-TagBuddy auf dem Guition JC8048W550 (800×480-Touchdisplay + RC522-Leser)*

### Stückliste

| Komponente | Hinweise | Kauf |
| ----------- | ------- | ----- |
| **Guition JC8048W550** | ESP32-S3-N16R8, 5″ 800×480 ST7262 RGB + GT911-Touch | https://de.aliexpress.com/item/1005006715794302.html |
| **RC522** RFID-Modul | SPI-Schnittstelle | https://de.aliexpress.com/item/1005006907801802.html |
| 2x JST 1.25-4p Kabel | 4-polig, 20 cm | |

### Pinbelegung

#### Display (paralleles RGB565 über ST7262)

| Signal | GPIO | Signal | GPIO | Signal | GPIO | Signal | GPIO |
| -------- | ------ | -------- | ------ | -------- | ------ | -------- | ------ |
| R0 | 8 | G0 | 5 | B0 | 45 | HSYNC | 39 |
| R1 | 3 | G1 | 6 | B1 | 48 | VSYNC | 41 |
| R2 | 46 | G2 | 7 | B2 | 47 | DE | 40 |
| R3 | 9 | G3 | 15 | B3 | 21 | PCLK | 42 |
| R4 | 1 | G4 | 16 | B4 | 14 | Backlight | 2 |
| | | G5 | 4 | | | | |

#### Touch (GT911 über I2C)

| Signal | GPIO |
| -------- | ------ |
| SDA | 19 |
| SCL | 20 |
| RST | 38 |
| INT | 18 (im Code ungenutzt; mit RC522 CS geteilt) |

#### RC522 (SPI am HSPI-Bus)

| Signal | GPIO |
| -------- | ------ |
| CS / SDA | 18 |
| RST | 17 |
| SCK | 12 |
| MOSI | 11 |
| MISO | 13 |
| 3.3V | 3.3V |
| GND | GND |

---

## Software

### Erforderliche Bibliotheken (Arduino Library Manager)

| Bibliothek | Version |
| --------- | --------- |
| `LovyanGFX` | ≥ 1.x |
| `makerspaceleiden/rfid` (MFRC522) | neueste |
| `ArduinoJson` | ≥ 7.x |
| `NimBLE-Arduino` (h2zero) | 1.4.x (in `platformio.ini` `lib_deps`) — Bluetooth LE für den Clabel CT221B |
| `miniz` | Im ESP32-Arduino-Core enthalten |
| `mbedTLS` | Im ESP32-Arduino-Core enthalten |

### Board-Einstellungen

| Einstellung | Wert |
| --------- | ------- |
| Board | **ESP32S3 Dev Module** |
| Partition Scheme | **Custom** (`partitions.csv`) |
| Flash Size | **16 MB** (OPI) |
| PSRAM | **OPI PSRAM** |
| Upload Speed | 921600 |
| Monitor Speed | **115200** |

> [!NOTE]
> Der Sketch ruft `FFat.begin(true)` auf — formatiert die FAT-Partition beim ersten Start.

#### Benutzerdefinierte Partitionstabelle

| Partition | Offset | Größe | Hinweise |
| ----------- | -------- | ------ | ------- |
| nvs | `0x9000` | 20 KB | WLAN-Zugangsdaten, GitHub-Token |
| otadata | `0xE000` | 8 KB | OTA-Slot-Verwaltung |
| **app0** | `0x10000` | **2 MB** | OTA-Slot 0 (Firmware + eingebettete gzip-Weboberfläche) |
| **app1** | `0x210000` | **2 MB** | OTA-Slot 1 |
| **ffat** | `0x410000` | **~12 MB** (`0xBF0000`) | Speicherung der Dump-Dateien |

---

## Touch-Oberfläche

Der 800×480-Touchscreen verwendet dasselbe dunkle Layout im SpoolBuddy-Stil wie BambuTagger-Console: eine 40-px-Kopfzeile mit der BambuTagger-Wortmarke, zentriertem „BambuTagger TagBuddy“-Titel und WLAN-Statussymbol; eine 28-px-Titelleiste mit dem grünen Bildschirmtitel; eine Live-Statusleiste; und eine 48-px-Navigation unten für **Read**, **Clone**, **Write**, **Library**, **Tool** und **System**. **Read** ist die Startseite. Inhalte werden auf `#1A1A1A` mit `#2D2D2D`-Karten, `#3D3D3D`-Rändern, `#00C64D`-Akzenten und FreeSans-Schriften gezeichnet.

### Navigation

Die gesamte Interaktion erfolgt per Tippen:

- **Karte oder Schaltfläche antippen**, um eine Aktion auszuwählen
- **Listenzeile antippen** in einem beliebigen Browser (GitHub, BambuMan, FAT), um in einen Ordner zu navigieren oder eine Datei auszuwählen
- **Kopfzeile antippen** (obere 40 px) auf jedem Bildschirm, um sofort zur Read-Startseite zurückzukehren
- **Untere Navigation antippen**, um jederzeit direkt zwischen **Read** (Startseite), **Clone**, **Write** (Write-Tag-Menü), **Library** (GitHub oder BambuMan wählen), **Tool** (Tag-Tool) und **System** (OTA-Update und Speicherbereinigung) zu wechseln
- **`< BACK` antippen** in GitHub- oder FAT-Unterverzeichnissen, um eine Ebene nach oben zu gehen; auf der obersten Ebene führt `<< LIBRARY` zurück zur Library-Auswahl
- **Vertikal wischen** oder **Bildlaufleiste antippen** zum Scrollen von Listen; ober-/unterhalb des Daumens tippen zum Springen

### Library-Auswahl

Der Tab **Library** ersetzt den alten Hauptmenüeintrag und öffnet eine Auswahl mit zwei großen Karten: **GitHub Library** (Durchsuchen von `queengooborg/Bambu-Lab-RFID-Library`) und **BambuMan Library** (Community-Katalog bambuman.ee). Beide haben ihren eigenen Browser- und Download-Ablauf.

### Gemeinsame Bildschirme

- Tag-Details verwenden eine Infokarte (Typ, Untertyp, Variante/Marke, Material-ID, UID, Durchmesser, Gewicht, Länge, Düsen-/Bett-/Trocknungstemperaturen, Trocknungszeit) sowie eine Farbkarte mit Farbfeld und Hex-Code
- System zeigt separate Netzwerk- und Gerätekarten (WLAN-Status, SSID, IP, Modus, freier Heap, FAT-Nutzung, Anzahl der Benutzer-Tag-Dumps, Firmware-Version), eine **OTA Update**-Schaltfläche (prüft GitHub-Releases und flasht mit Fortschritt) und eine **Delete All Tags**-Schaltfläche mit Bestätigungsdialog; interne `/BM`- und `/tigertag`-Daten werden nie als Benutzer-Dumps gezählt oder gelöscht
- Die BambuMan Library zeigt auf der obersten Ebene zwei nebeneinanderliegende Schaltflächen: **Sync Catalog** (schnell, nur zentrales Verzeichnis) und **Full Download** (kompaktes komprimiertes Offline-Paket in `/BM/pack.bin` + `/BM/pack.idx`, bei Bedarf nach `/BM/cache` extrahiert)
- Lang laufende Vorgänge (OTA, Downloads, BambuMan-Sync, Schreibvorgänge, Löschvorgänge) verwenden kartenbasierte Fortschrittsbildschirme mit grünen Fortschrittsbalken
- Listen-Bildlaufleisten sind kompakte 10-px-Spuren mit grünen Daumen; wischen oder die Bildlaufleiste antippen, um lange Listen zu navigieren

### Display-Screenshots

<table>
  <tr>
    <td align="center" width="50%">
      <a href="docs/images/display/read.png"><img src="docs/images/display/read.png" alt="BambuTagger-TagBuddy Display – Read-Startseite mit Karte 'Place Tag on reader' und sechsteiliger Bottom-Navigation: Read, Clone, Write, Library, Tool, System" width="380"></a><br>
      <sub><b>Read (Start)</b> &ndash; Startseite wartet auf ein Tag mit sechsteiliger Bottom-Navigation</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/images/display/tag-info.png"><img src="docs/images/display/tag-info.png" alt="BambuTagger-TagBuddy Display – Tag-Info-Bildschirm mit Filamentinfokarte, Farbfeld und Hex-Code" width="380"></a><br>
      <sub><b>Tag Info</b> &ndash; Filamentdetails, Farbfeld, Hex-Code und Quelle für den zuletzt gelesenen Tag</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="docs/images/display/library.png"><img src="docs/images/display/library.png" alt="BambuTagger-TagBuddy Display – Library-Auswahl mit Karten für GitHub Library und BambuMan Library" width="380"></a><br>
      <sub><b>Library</b> &ndash; zwischen GitHub Library und BambuMan Library wählen</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/images/display/github-library.png"><img src="docs/images/display/github-library.png" alt="BambuTagger-TagBuddy Display – GitHub-Library-Browser mit Repository-Beschriftung, Listeneinträgen und grüner Bildlaufleiste" width="380"></a><br>
      <sub><b>GitHub Library</b> &ndash; GitHub-Repository-Browser auf dem Gerät mit Listeneinträgen und Bildlaufleiste</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="docs/images/display/bambuman-library.png"><img src="docs/images/display/bambuman-library.png" alt="BambuTagger-TagBuddy Display – BambuMan-Katalog mit Schaltflächen Sync Catalog und Full Download sowie Materialliste" width="380"></a><br>
      <sub><b>BambuMan Library</b> &ndash; Katalogsynchronisierungs-Schaltflächen und Hierarchie Material &rarr; Typ &rarr; Farbe &rarr; UID</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/images/display/write-menu.png"><img src="docs/images/display/write-menu.png" alt="BambuTagger-TagBuddy Display – Write-Tag-Menü mit Schaltflächen Write Bambu Tag, Create TigerTag, Create OpenSpool und Create OpenTag3D" width="380"></a><br>
      <sub><b>Write Tag</b> &ndash; Dump-Schreiber und NTAG-Tag-Ersteller (TigerTag, OpenSpool, OpenTag3D)</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="docs/images/display/color-picker.png"><img src="docs/images/display/color-picker.png" alt="BambuTagger-TagBuddy Display – Farbauswahl mit 12 voreingestellten Farbfeldern und grünem Auswahlring" width="380"></a><br>
      <sub><b>Select Color</b> &ndash; 12 voreingestellte Farbfelder für die NTAG-Tag-Erstellung</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/images/display/write-progress.png"><img src="docs/images/display/write-progress.png" alt="BambuTagger-TagBuddy Display – Schreibfortschrittskarte mit Sektorzähler, grünem Fortschrittsbalken und Prozentwert" width="380"></a><br>
      <sub><b>Write Progress</b> &ndash; Sektorzähler, grüner Fortschrittsbalken und Prozentwert beim Schreiben eines Tags</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="docs/images/display/system.png"><img src="docs/images/display/system.png" alt="BambuTagger-TagBuddy Display – Systembildschirm mit Netzwerk- und Gerätekarten, Schaltflächen OTA Update und Delete All Tags sowie System-Statusleiste" width="380"></a><br>
      <sub><b>System</b> &ndash; Netzwerk- und Gerätekarten, FAT-Nutzung, Tag-Dump-Anzahl, OTA Update und Delete All Tags</sub>
    </td>
    <td align="center" width="50%"></td>
  </tr>
</table>

Die Display-Screenshots zeigen das 800×480-Bildschirmlayout auf dem Gerät (Demodaten); die Firmware zeichnet die Live-Bildschirme mit FreeSans-Schriften auf dem Guition JC8048W550.

### Bildschirmabschnitte

#### Read Tag (Startseite)

Beliebigen Tag in die Nähe des RC522 halten. Der Sketch erkennt den Kartentyp automatisch: MIFARE Classic (Bambu Lab), MIFARE Ultralight (TigerTag / OpenSpool / OpenTag3D / SpoolEase). Bei Bambu-Tags leitet er die MIFARE-Schlüssel über HKDF-SHA256 ab und liest alle 16 Sektoren. Bei NTAG-Tags parst er NDEF-Datensätze und zeigt Filamenttyp, Farbe, Marke und Gewicht an.

#### Clone Tag

Liest den Quell-Tag (Bambu MIFARE Classic oder NTAG TigerTag/OpenSpool/OpenTag3D/SpoolEase/roher NTAG) und fragt dann nach **1 oder 2 Zielkarten**. Bei MIFARE Classic: jeder Block wird mit automatischer Magic-Card-Erkennung geschrieben (Gen1A → Gen4 → Gen3 → Gen2 → normale Authentifizierung). Bei NTAG: die Seiten werden direkt auf die Zielkarte kopiert. Bei zwei Zielen bittet der TagBuddy, Tag 1 zu entfernen und Tag 2 aufzulegen; TigerTag-Twin-Klone erhalten das Tag-Index/Anzahl-Nibble, andere NTAG-Payloads werden unverändert kopiert. Nach einem erfolgreichen Klon folgt die Etikettenabfrage.

#### Write Tag

Zeigt ein Auswahlmenü mit vier Optionen:

- **Write Bambu Tag** — im FAT-Dateibrowser browsen, einen `.bin`-Dump wählen, **1 Tag** oder **2 Tags** wählen und auf MIFARE-Classic-Karte(n) mit automatischer Magic-Card-Erkennung schreiben. Bei zwei Karten bittet der TagBuddy, Tag 1 zu entfernen, bevor Tag 2 aufgelegt wird; teilweise/fehlgeschlagene Schreibvorgänge melden, ob Tag 1 bereits geschrieben wurde. Über das Web ausgelöste Schreibvorgänge (`/api/writetag`) zeigen dieselbe Abfrage auf dem TagBuddy.
- **Create TigerTag** — **Catalog (TigerTag+)** wählen, um den offiziellen TigerTag+-Produktkatalog mit getrennten Filtern für **Brand**, **Type/Subtype** und **Color** zu durchsuchen (z. B. `Bambu Lab` / `PLA Basic` / `Red`); Markennamen werden in die Katalog-Marken-ID aufgelöst, Typ/Untertyp passt auf Material- und Aspektnamen (einschließlich gängiger Aliase wie `Carbon` → `CF`) und Farbe passt auf Farbnamen sowie die 12 Farbfamilien (schwarz, weiß, grau, rot, orange, gelb, grün, blau, lila, rosa, braun, multi). Das Auswählen eines Produkts schreibt dessen offizielle Produkt-ID und RFID-Daten. Oder **Custom (self select)** wählen: Material (117 unterstützt), Farbe (12 Voreinstellungen) und Düsentemperatur (8 Bereiche) auswählen; nach der Auswahl **1 Tag** oder **2 Tags (Twin)** wählen. Einzelne Tags erhalten Index/Anzahl `0x11`; Twin-Tags teilen sich dieselben Daten und werden mit `0x12` (Tag 1 von 2) und `0x22` (Tag 2 von 2) im Tag-Index/Anzahl-Nibble geschrieben.
- **Create OpenSpool** — derselbe interaktive Picker plus die **1 Tag / 2 Tags**-Abfrage; schreibt das OpenSpool-NDEF-JSON-Format auf ein oder zwei NTAG-Karten (die NDEF-Payload wird unverändert auf beide geschrieben).
- **Create OpenTag3D** — derselbe interaktive Picker plus die **1 Tag / 2 Tags**-Abfrage; schreibt das [OpenTag3D](https://opentag3d.info)-NDEF-Speicherlayout auf ein oder zwei NTAG-Karten.

Wenn zwei NTAG-Tags gewählt sind, schreibt der TagBuddy Tag 1, bittet dann, Tag 1 zu entfernen und Tag 2 aufzulegen, bevor der zweite Schreibvorgang abgeschlossen wird.

#### Etikettendrucker (Clabel CT221B)

Nach jedem erfolgreichen Schreibvorgang (TigerTag, OpenSpool, OpenTag3D, Write Bambu Tag oder Clone Tag) fragt der TagBuddy **„Print label on the Clabel printer?“** mit den Schaltflächen **Print Label** und **No**. Auf **Print Label** rendert er lokal ein 40×30-mm-Etikett (320×240 Punkte bei 203 dpi) und druckt es per TSPL über Bluetooth LE an einen Clabel CT221B:

- Marke, Material-/Produkttitel und Untertyp
- Farbfeld plus Hex-Wert
- Düsentemperaturbereich (oder `n/a`, wenn unbekannt), Gewicht und Durchmesser
- Fußzeile mit Quelle und Tag-UID (z. B. `TigerTag A1B2C3D4`)

Der erste Druck findet den Drucker über seinen BLE-Namen/Service (`CT221B`, `Clabel`, herstellerspezifischer Transparent-UART-Service) und merkt sich seine Adresse im NVS. Wird kein Drucker gefunden oder schlägt der Druck fehl, zeigt der TagBuddy den Grund an (`Printer not found`, `Send failed`, `No paper`, `Cover open`, `Printer error`) und kehrt zu Read zurück. Auf dem TagBuddy ist keine Druckerkonfiguration erforderlich.

#### Library

Der Tab **Library** öffnet eine Auswahl für die beiden Tag-Bibliotheken:

- **GitHub Library** – die [Bambu Lab RFID Library](https://github.com/queengooborg/Bambu-Lab-RFID-Library) direkt auf dem Gerät durchsuchen. Erfordert WLAN. Navigation mit `< BACK`; ein Breadcrumb-Pfad wird unter der Titelleiste angezeigt. Dateien werden im FAT gespeichert und spiegeln die Repository-Struktur wider.
- **BambuMan Library** – die Community-Tag-Datenbank [bambuman.ee](https://bambuman.ee/tags) in einer 4-stufigen Hierarchie durchsuchen (Material → Typ → Farbe → UID). Ein Breadcrumb (z. B. `PLA > PLA Basic > Black`) wird unter der Titelleiste angezeigt. Zwei Synchronisierungsoptionen: **Sync Catalog** (schnell, nur Katalog per Range-Request) oder **Full Download** (kompaktes komprimiertes Offline-Paket mit allen ~11k Tags, etwa 7,3 MB, bei Bedarf nach `/BM/cache` extrahiert).

#### Tag Tool

Verwaltet die Backdoors von Gen4- (GTU/GDM) und Gen2- (CUID/FUID) Magic-Karten – versiegeln, entsperren, reparieren oder Block 0 sperren. Zeigt unter der Titelleiste Details zum aktuellen Kartenmodus an.

#### System

Zeigt den Systemstatus: WLAN-Modus, SSID, IP, freier Heap, FAT-Nutzung und Anzahl der Benutzer-Tag-Dumps. Enthält eine **OTA Update**-Schaltfläche (prüft GitHub-Releases auf eine neuere Firmware-Version und flasht sie mit Fortschritt über das Netzwerk) und eine **Delete All Tags**-Schaltfläche zum Entfernen aller Benutzer-Dumps und leeren Verzeichnisse.

---

## Web-Oberfläche

`http://BambuTagger-TagBuddy.local` oder die auf dem Display angezeigte IP-Adresse öffnen. Die eingebettete Web-Oberfläche ist eine deutsche React/Vite-Single-Page-App, die als gzip-Assets aus dem Flash ausgeliefert wird, mit einer Live-Statusleiste rechts. Hängen Sie `?demo=1` an die URL an, um die Browser-Demo ohne Gerät zu öffnen; im Hotspot-Modus (AP-Fallback) ist die Oberfläche unter `http://192.168.4.1` erreichbar. Die Browser-Demo kann sich auch über **Gerät verbinden** mit einem echten TagBuddy im selben Netzwerk verbinden.

| Seite | Beschreibung |
| ------ | ------------- |
| **Übersicht** | Live-Statusleiste, Gerätestatus, Speicherkacheln, zuletzt gelesener RFID-Tag, Schnelllinks |
| **Lokale Bibliothek** | FAT-Verzeichnisbaum navigieren, `.bin`-Dateien hochladen/löschen, alle Benutzer-Dumps löschen, Tags schreiben, FAT-Speicheraufschlüsselung prüfen und das Full-Download-Paket entfernen |
| **GitHub-Bibliothek** | Bambu-Lab-RFID-Library durchsuchen, Dump-Dateien ins FAT herunterladen |
| **BambuMan** | bambuman.ee-Katalog synchronisieren, **Full Download** (kompaktes Offline-Paket) ausführen oder entfernen, nach Material/Typ/Farbe/UID suchen, Dumps per UID abrufen, heruntergeladene Dateien schreiben oder löschen |
| **System** | Geräteinfo, RAM-/PSRAM-/FAT-Nutzung inklusive Speicheraufschlüsselung, Verbindungszustand, Neustart, Details zum letzten Tag |
| **Firmware** | Neuestes GitHub-Release prüfen und Firmware über das Netzwerk installieren |
| **Konfiguration** | WLAN-Scan/Verbindung, GitHub-API-Token, Display-/Bildschirmschoner-Timeouts, Hotspot-Fallback-Infos |

Die alten Tabs **Local Library / GitHub Library / BambuMan Library / System / OTA Update / Config** wurden in der React/Vite-Oberfläche durch diese Seiten ersetzt; alte Lesezeichen wie `/config`, `/update` oder `/settings` leiten auf die neuen Routen um.

---

## REST-API

| Methode | Pfad | Beschreibung |
| -------- | ------ | ------------- |
| `GET` | `/api/meta` | Geräte-Metadaten (`name`, `version`, `build`, `chip`, `mac`, `uptimeSec`, Heap/PSRAM, Flash, `webBuild`) |
| `GET` | `/api/status` | Live-Status: `meta`, `network` (WLAN-Modus, SSID, IP, RSSI, Hostname, AP-Info), `storage` (FAT-Nutzung, Benutzer-`dumpCount`, `selectedDump`, `fullDownloadInstalled`, `fullDownloadTags`, `breakdown` für Full Download/Katalog/TigerTag/Dumps), `appState`, `lastTag`, `githubTokenSet`, `wifiPassSet` |
| `GET` | `/api/config` | Gespeicherte WLAN-Konfiguration (`ssid`, `passSet`, `hostname`, `apSsid`, `apIp`), `github.tokenSet` (gibt niemals Secrets zurück) und `display` (`dimTimeoutMin`, `sleepTimeoutMin`) |
| `POST` | `/api/wifi` | `{"ssid":"…","pass":"…"}` — speichern und neu verbinden; `pass` weglassen, um das gespeicherte Passwort für dieselbe SSID zu behalten |
| `POST` | `/api/display` | `{"dimTimeoutMin":5,"sleepTimeoutMin":10}` — Bildschirmschoner-Timeouts im NVS speichern (0–1440 Minuten, `0` = Nie) |
| `GET` | `/api/scan` | WLAN-Netzwerke in der Nähe (`ssid`, `rssi`, `auth`, `channel`) |
| `GET` | `/api/list?path=…` | GitHub-Verzeichnisauflistung |
| `POST` | `/api/download` | `{"path":"…","name":"…"}` — GitHub-Dump ins FAT herunterladen |
| `GET` | `/api/files?dir=<path>` | FAT-Verzeichnisauflistung (interne Ordner `/BM` und `/tigertag` sind ausgeblendet) |
| `POST` | `/api/delete` | `{"name":"…"}` — FAT-Datei oder leeres Verzeichnis löschen |
| `POST` | `/api/deleteall` | Alle Benutzer-Dump-Dateien und leeren Verzeichnisse löschen (interne `/BM`- und `/tigertag`-Daten bleiben erhalten) |
| `POST` | `/api/writetag` | `{"path":"…"}` — Dump laden und Tag-Schreibvorgang starten (der TagBuddy zeigt die 1/2-Tag-Abfrage, dann das Kartenschreiben und die Etikettenabfrage); `/api/status` `appState` abfragen, bis er `DUMP_WRITE` verlässt |
| `POST` | `/api/upload` | `multipart/form-data` (Feld `file`) — eine `.bin` hochladen |
| `GET` | `/api/token` | `{"tokenSet":true\|false}` — nur Token-Zustand (der Token wird niemals zurückgegeben) |
| `POST` | `/api/token` | `{"token":"…"}` — GitHub-API-Token im NVS speichern oder löschen |
| `GET` | `/api/bm/list` | Heruntergeladene BambuMan-Dumps auflisten |
| `POST` | `/api/bm/sync` | **Full Download**: bambuman.ee-ZIP herunterladen, alle Tags im kompakten Paket `/BM/pack.bin` + `/BM/pack.idx` (~7,3 MB) speichern, `/BM/catalog.json` erstellen |
| `POST` | `/api/bm/sync/quick` | Schnelle reine Katalogsynchronisierung über das ZIP-Zentralverzeichnis (`/BM/catalog.json`) |
| `POST` | `/api/bm/full/remove` | Full-Download-Paket, Index und `/BM/cache` entfernen; `/BM/catalog.json` bleibt erhalten |
| `GET` | `/api/bm/catalog` | `/BM/catalog.json` streamen (404 vor der ersten Synchronisierung) |
| `GET` | `/api/bm/fetch?uid=...` | `data.bin` zuerst aus dem Offline-Paket/Cache oder von bambuman.ee abrufen (optional `mat`, `type`, `color`) |
| `GET` | `/api/ota/check` | Laufende Firmware mit dem neuesten GitHub-Release vergleichen |
| `POST` | `/api/ota/update` | Neueste App-Binary herunterladen und flashen, dann neu starten |
| `POST` | `/api/ota/upload` | Lokaler Firmware-Upload (Multipart-Feld `firmware`) mit Fortschritt auf dem Bildschirm, dann neu starten |
| `POST` | `/api/system/reboot` | Gerät neu starten (blockiert, solange ein Tag-Schreibvorgang läuft) |

Alle `/api/*`-Antworten enthalten CORS-Header. Unbekannte `/api/*`-Pfade liefern ein JSON-404.

---

## FAT-Verzeichnisstruktur

```text
/
  BM/                        (hidden internal BambuMan library folder)
    catalog.json             - bambuman.ee catalog index
    pack.bin                 - compact compressed Full Download tag data (~7.3 MB)
    pack.idx                 - Full Download index (UID -> offset/size/method)
    cache/                   - extracted tags from the Full Download pack (on demand)
    index.txt                - downloaded BambuMan dump list
  tigertag/                  (hidden internal TigerTag cache folder)
    tables.bin               - runtime TigerTag table cache
  PLA/
    PLA Basic/
      Black/
        3AD82DAD.bin         - extracted dump
  PETG/
    PETG Basic/
      Black/
        A1B2C3D4.bin         - extracted dump
  ...
```

Die internen Ordner `/BM` und `/tigertag` sind in den Dateibrowsern auf dem Display und im Web ausgeblendet und werden beim Tag-Dump-Zähler sowie beim Löschen aller Tags nicht berücksichtigt. WLAN-Zugangsdaten und GitHub-API-Token werden im ESP32-NVS gespeichert (nicht im FAT).

---

## Bauen & Flashen

### Web-UI-Build

Die React/Vite-Weboberfläche liegt in `web/`. Ihr Produktions-Build wird gzip-komprimiert und von `scripts/embed_web.py` als `src/web_assets.cpp` / `src/web_assets.h` in die Firmware eingebettet:

```shell
cd web
npm ci
npm run build
cd ..
python scripts/embed_web.py
```

Die generierten Dateien `src/web_assets.*` werden mit eingecheckt, sodass ein Neuaufbau der Web-Oberfläche nur nötig ist, wenn etwas unter `web/` geändert wurde. Ohne `?demo=1` spricht die Oberfläche mit den `/api/*`-Endpunkten des Geräts; `?demo=1` startet eine vollständig simulierte Browser-Demo.

### PlatformIO (primär)

Erfordert PlatformIO (auf `espressif32@6.8.0` festgelegt, Arduino-Core 2.x), Node.js 20+ und Python 3.11+ für den Web-Build:

```shell
pio run -e JC8048W550
pio run -e JC8048W550 -t upload
pio run -e JC8048W550 -t monitor
```

### Arduino IDE

PlatformIO ist der unterstützte Build-Weg, weil die eingebettete Web-Oberfläche aus `src/web_assets.cpp` kompiliert wird. Für einen Arduino-IDE-Build das **ESP32-Board-Paket 2.0.x** verwenden (passend zu `espressif32@6.8.0`), `LovyanGFX`, `makerspaceleiden/rfid`, `ArduinoJson` 7.x und `NimBLE-Arduino` 1.4.x installieren, den Inhalt von `src/` in einen Sketch-Ordner namens `BambuTagger_TagBuddy` kopieren, `main.cpp` in `BambuTagger_TagBuddy.ino` umbenennen, **ESP32S3 Dev Module** mit 16 MB Flash (OPI) und OPI PSRAM auswählen und das Partitionsschema aus `partitions.csv` übernehmen.

### GitHub Actions

Einen `v*`-Tag pushen (oder **Build & Release** manuell im Actions-Tab starten), um den Workflow in `.github/workflows/release.yml` auszulösen. Er baut die React/Vite-Weboberfläche (`npm ci`, `npm run build`), bettet die gzip-Assets ein (`scripts/embed_web.py`), kompiliert die Firmware (`pio run -e JC8048W550`) und erstellt `firmware.bin`, `bootloader.bin`, `partitions.bin` sowie das zusammengeführte Factory-Image `BambuTagger-TagBuddy_merged.bin` (bei `0x0` flashen) als Workflow-Artefakte. Bei Versions-Tags werden dieselben Dateien an das GitHub-Release angehängt; `firmware.bin` ist das Asset, das der OTA-Updater auf dem Gerät verwendet.

---

## Danksagungen & Referenzen

- Dump-Dateien: [queengooborg/Bambu-Lab-RFID-Library](https://github.com/queengooborg/Bambu-Lab-RFID-Library)
- Community-Tag-Datenbank: [bambuman.ee](https://bambuman.ee/tags)
- [RFID-Tag-Guide](https://github.com/Bambu-Research-Group/RFID-Tag-Guide)
- Display-Bibliothek: [LovyanGFX](https://github.com/lovyan03/LovyanGFX)
- RFID-Bibliothek: [makerspaceleiden/rfid](https://github.com/makerspaceleiden/rfid)
- OpenTag3D-Spezifikation: [opentag3d.info](https://opentag3d.info)

---

## Projektstruktur

| Datei / Verzeichnis | Zweck |
| ------------------ | --------- |
| `platformio.ini` | PlatformIO-Build-Konfiguration (festgelegt auf `espressif32@6.8.0`, Board, Flash, PSRAM, Bibliotheken) |
| `src/main.cpp` | Haupt-Sketch — gemeinsame Infrastruktur, Webserver/API + `setup()` / `loop()` |
| `src/label_printer.cpp` / `.h` | Lokaler 40×30-mm-Etikettenrenderer + Clabel-CT221B-TSPL-über-BLE-Drucker |
| `src/config.h` | Vom Benutzer editierbare Compile-Zeit-Standardwerte (SSID, PINs, Farben, Version) |
| `src/ui/` | Implementierungen der Bildschirmfunktionen (`screen_readtag.h`, `screen_labelprint.h`, `screen_*.h`) |
| `src/web_assets.cpp` / `.h` | Eingebettete gzip-Web-UI-Assets + `WEB_BUILD_ID` (generiert von `scripts/embed_web.py`) |
| `web/` | React- + Vite- + TypeScript-Quellcode der Web-Oberfläche (deutsche UI, Demo-Modus, Live-Statusleiste) |
| `scripts/embed_web.py` | Baut `src/web_assets.*` aus `web/dist` |
| `partitions.csv` | Benutzerdefinierte 16-MB-Partitionstabelle (zwei 2-MB-OTA-Slots + ~12 MB FFAT) |
| `.github/workflows/release.yml` | CI: baut Web-Oberfläche + Firmware und veröffentlicht getaggte Releases |
| `.gitignore` | Ignoriert `.pio/`, `build/`, `web/node_modules/`, IDE-Dateien |

---

## Lizenz & Haftungsausschluss

Dieses Projekt steht unter der **GNU Affero General Public License v3.0 (AGPL-3.0)** — siehe [LICENSE](LICENSE).

Unabhängiges Community-Projekt — nicht mit Bambu Lab verbunden und werden von Bambu Lab nicht unterstützt. Bambu-Lab-Marken und Spulen-Tag-Datenformate sind Eigentum ihrer jeweiligen Inhaber. Nutzung auf eigenes Risiko; es wird keine Gewährleistung gegeben.

---

<p align="center">
  <sub>Mit ♥ für die 3D-Druck-Community gebaut · <a href="https://www.bambutagger.de">bambutagger.de</a> · <a href="https://ko-fi.com/bambutagger">Support on Ko-fi</a></sub>
</p>
