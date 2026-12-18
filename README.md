# WT32_EG - Smart Home Controller

## 📋 Beschreibung
**WT32-ETH01 (ESP32)** zur Steuerung im EG. Das System steuert Geräte über ein einzelnes I²C-Relaismodul mit 8 Relais.

**Vereinfachte Version basierend auf [WT32_KG](https://github.com/heimbastler/WT32_KG):**
- ✅ 1x PCA9535 Relais Board (8 Relais: R16-R23)
- ✅ Ethernet-Verbindung (LAN8720 PHY)
- ✅ Web-Interface zur Relais-Steuerung
- ✅ Home-Seite speicherschonend per HTTP-Chunk-Streaming
- ✅ Gemeinsames HTML-/JSON-Escaping für Namen und Konfigurationsfelder
- ✅ `/home_state` mit acht Relais und AC-Dimmerstatus
- ✅ Sichtbarkeitsgesteuerte Live-Aktualisierung der Home-Seite
- ✅ Relais-AJAX mit bestätigtem Serverstatus und Legacy-`/toggle`-Kompatibilität
- ✅ AC-Dimmer-Debounce mit bestätigtem AJAX-Status
- ✅ Edit-Reiter für R16-R23 und AC-Dimmer
- ✅ Aktualisierte Info/MQTT-Systemansicht
- ✅ P2-Validierung, HA-Relais-Typen und MQTT-On/Off-Buildoption
- ✅ P3-Ethernet-Offline-Start, regelmäßiger Loop und Boot-/Heap-Diagnose
- ✅ OTA Updates über Ethernet
- ✅ Optional: MQTT für Home Assistant Integration
- ❌ Keine Dimmer
- ❌ Kein ESP-NOW Gateway

### Web-UI-Übernahme aus WT32_KG

Das gemeinsame Dark-Mode-Layout verwendet Header-/Footer-Konstanten im Flash,
Statusfarben, Karten, blaue Infoboxen und auf schmalen Displays umbrechende
Navigation. Home, Info, Time, HTTP, Sound und Update bleiben unter ihren bisherigen
URLs erreichbar; MQTT erscheint weiterhin nur bei aktiviertem `MQTT_ENABLED`.
Der Edit-Reiter folgt separat mit P1.8. Nicht übernommene KG-Geräte erhalten keine
Bedienelemente. Die übrigen UI-/Backend-Schritte sind in [TODO.md](TODO.md) erfasst;
Home/Edit-Streaming ist noch nicht umgesetzt.

---

## 🚀 Schnellstart

### 1️⃣ Konfiguration erstellen

```bash
# Kopiere die Beispiel-Konfiguration
cp config.h.example src/config.h

# Bearbeite src/config.h und passe an:
# - HOSTNAME (Standard: "wt32-eg")
# - Ethernet IP (DHCP oder statisch)
# - OTA_HOST und ein eigenes OTA_PASSWORD
# - Optional: MQTT Einstellungen für Home Assistant
```

### 3️⃣ Web-Interface öffnen

Nach dem Flashen:
1. Serielle Konsole öffnen (115200 Baud)
2. IP-Adresse notieren (bei DHCP)
3. Browser öffnen: `http://192.168.178.XXX` oder `http://wt32-eg.local`

---

## ✨ Features

### 🌐 HTTP-Trigger
**Erstelle eigene Endpunkte um Relais oder Sounds per HTTP-Aufruf zu triggern:**

**Web-Interface:** `http://IP-ADRESSE/http`

#### 🔌 Relais-Trigger
- Endpoint-Name (z.B. `garage`)
- Relais-Nummer (R16-R23)
- Dauer in Millisekunden (z.B. `5000` = 5 Sekunden)
- **Aufruf:** `http://IP-ADRESSE/trigger/garage`

**Beispiele:**
```
/trigger/garage      → R19 für 15 Sekunden (Garagentor)
/trigger/licht       → R20 für 60 Sekunden (Beleuchtung)
```

#### 🔊 Sound-Trigger
- Endpoint-Name (z.B. `klingel`)
- Sound-Nummer (0001-0028)
- **Aufruf:** `http://IP-ADRESSE/triggersound/klingel`

**Beispiele:**
```
/triggersound/r2d2       → Spielt Sound 0001 (R2D2)
/triggersound/doorbell   → Spielt Sound 0020 (School Bell)
/triggersound/starwars   → Spielt Sound 0018 (Main Title)
```

**Features:**
- ✅ Je 5 Relais- und Sound-Trigger konfigurierbar
- ✅ Automatisches OFF nach Timer-Ablauf (Relais)
- ✅ Persistente Speicherung (überlebt Neustart)
- ✅ Lösch-Funktion im Web-Interface

### 🎵 DY-HV8F MP3-Player
- **GPIO14** (RX ← TX vom Modul), **GPIO15** (TX → RX vom Modul)
- **28 MP3-Tracks** über Web-Interface abspielbar
- **Tab Sound:** Direkte Wiedergabe aller Tracks
- **Tab HTTP:** Sound-Trigger per URL-Aufruf

### ⏰ NTP Zeitsynchronisation
- Berlin Zeitzone (GMT+1, DST+1)
- NTP Server: `pool.ntp.org`
- Timer für zeitgesteuerte Relais-Schaltung (in Entwicklung)

---

## ⚙️ Hardware

### 🖥️ Hauptcontroller: WT32-ETH01 (ESP32)

<img src="pictures/WT32-ETH01_pinout_LL.png" alt="WT32-ETH01 Pinout" width="100%">

**Features:**
- ESP32-WROOM-32 Mikrocontroller
- Ethernet-Verbindung über LAN8720 PHY
- I²C Kommunikation (GPIO32/SCL, GPIO33/SDA)

**PINMAP WT32-ETH01**

```
                              ┌──────────────────────────┐
                              │      ╔═══════════╗       │
                              │      ║   ESP32   ║       │
                              │      ║   WROOM   ║       │
                              │      ║    32     ║       │
                              │      ╚═══════════╝       │
                              ├──────────────────────────┤
                              │                          │
          EN (Programming)  1 │●                        ●│ 24  TXD (GPIO1)
          GND (Masse)       2 │●                        ●│ 23  RXD (GPIO3)
          3V3 (+3.3V)       3 │●                        ●│ 22  IO0 (GPIO0) - ETH_REFCLK0
          EN (Programming)  4 │●                        ●│ 21  GND (Masse)
    SCL - CFG (GPIO32)      5 │●                        ●│ 20  IO39 (GPIO39)
    SDA - 485_EN (GPIO33)   6 │●                        ●│ 19  IO36 (GPIO36)
          ---               7 │●                        ●│ 18  IO14 (GPIO14)
          TXD (GPIO17)      8 │●                        ●│ 17  IO15 (GPIO15)
          RXD (GPIO05)      9 │●                        ●│ 16  IO04 (GPIO04)
          3V3 (+3.3V)      10 │●                        ●│ 15  IO35 (GPIO35)
          GND (Masse)      11 │●                        ●│ 14  IO12 (GPIO12) - ⚠️ BOOT fail wenn HIGH!
          5V (+5V In)      12 │●                        ●│ 13  IO2  (GPIO2)
                              │                          │
                              ├───┐                  ┌───┤
                              │   │   ╔══════════╗   │   │
                              │   │   ║   RJ45   ║   │   │
                              │   │   ║ Ethernet ║   │   │
                              │   │   ╚══════════╝   │   │
                              └───┘                  └───┘
```

### 🔌 Relais Board: PCA9535 (XL9535-K8V5)
8 Kanal Erweiterungsrelais Modul 5V Netzteil I²C Kommunikation Optokoppler Isolation Board

<img src="pictures/Board XL9535-K8V5.jpg" alt="Relais Board XL9535-K8V5" width="60%">

**I²C-Adresse:**
- Board: `0x24` (A2 gelötet, A0+A1 offen)

**Dokumentation:**
- [GitHub: micropython-xl9535-kxv5-relay](https://github.com/mcauser/micropython-xl9535-kxv5-relay)

### 🌡️ AC Dimmer: YYAC-3S (1x 220V PWM AC-Dimmer)
PWM-Dimmer für 220V AC-Lasten (Kronleuchter, Halogen, LED-Trafos mit Phasenanschnitt)

<img src="pictures/AC Dimmer YYAC-3S.jpg" alt="YYAC-3S AC Dimmer Modul" width="30%">

> **GPIO-Zuordnung:** Siehe [GPIO-Haupttabelle](#-gpio-pinbelegung) → GPIO2 (PWM Out) ⚠️ Boot-kritisch!

**Betriebsarten:**
- **PWM-Steuerung**: `setACDimmerBrightness(0-255)` in [src/main.cpp](src/main.cpp#L2205)
- **Relative Änderung**: ±% Helligkeit über Web-Interface
- **Min/Max Grenzen**: Keine extremen PWM-Werte wenn Strom zurückgeregelt wird

---

## 🔌 GPIO Pinbelegung

**Verwendete GPIOs:**
```
╔═══════════╦══════════════╦════════════════════════════════════════╗
║   GPIO    ║   Funktion   ║           Beschreibung                 ║
╠═══════════╬══════════════╬════════════════════════════════════════╣
║  GPIO17   ║ Status LED   ║ OnBoard LED (aktiv HIGH)               ║
║  GPIO32   ║ I²C SCL      ║ Clock für PCA9535 + 4.7kΩ Pull-up     ║
║  GPIO33   ║ I²C SDA      ║ Daten für PCA9535 + 4.7kΩ Pull-up     ║
╠═══════════╬══════════════╬════════════════════════════════════════╣
║  GPIO02   ║ PWM Out      ║ ✅ AC Dimmer YYAC-3S (220V Kronleuchter) - 0-255 PWM Steuerung ⚠️ Boot-kritisch! ║
╠═══════════╬══════════════╬════════════════════════════════════════╣
║  GPIO0    ║ ETH_REFCLK0  ║ 🔒 LAN8720 PHY (reserviert)            ║
║  GPIO18   ║ ETH_MDIO     ║ 🔒 LAN8720 PHY (reserviert)            ║
║  GPIO19   ║ ETH_TXD0     ║ 🔒 LAN8720 PHY (reserviert)            ║
║  GPIO21   ║ ETH_CLK_OUT  ║ 🔒 LAN8720 PHY (reserviert)            ║
║  GPIO22   ║ ETH_RXD0     ║ 🔒 LAN8720 PHY (reserviert)            ║
║  GPIO23   ║ ETH_MDC      ║ 🔒 LAN8720 PHY (reserviert)            ║
║  GPIO25   ║ ETH_TX_EN    ║ 🔒 LAN8720 PHY (reserviert)            ║
║  GPIO26   ║ ETH_RX_ER    ║ 🔒 LAN8720 PHY (reserviert)            ║
║  GPIO27   ║ ETH_CRS_DV   ║ 🔒 LAN8720 PHY (reserviert)            ║
╚═══════════╩══════════════╩════════════════════════════════════════╝
```

**⚠️ WICHTIG:**
- GPIO 0, 18-27 sind für Ethernet LAN8720 PHY **Hardware-reserviert**
- GPIO 12: NIEMALS Pull-up! Boot fail wenn HIGH beim Start
- GPIO 2: AC Dimmer PWM - darf keinen Pull-up beim Programmieren/Booten haben! ⚠️ Boot-kritisch!

---

## 🔒 LAN8720 PHY Ethernet GPIO Konfiguration

```
╔══════════════════════════════════════════════════════════════════════════╗
║        🔒 LAN8720 PHY ETHERNET - RESERVIERTE GPIO PINS                   ║
║              ⚠️  DIESE KONFIGURATION NIEMALS ÄNDERN! ⚠️                  ║
╠══════════════════════════════════════════════════════════════════════════╣
║                                                                          ║
║  ✅ Konfiguration: ETH.begin() ohne Parameter                            ║
║     → verwendet WT32-ETH01 Board-Defaults                                ║
║                                                                          ║
║  Hardware-reservierte GPIOs vom LAN8720 PHY:                             ║
║  ┌──────────────────────────────────────────────────────┐               ║
║  │  GPIO0:  ETH_REFCLK0  (50MHz Clock Input)           │               ║
║  │  GPIO18: ETH_MDIO     (Management Data I/O)         │               ║
║  │  GPIO19: ETH_TXD0     (TX Data 0)                   │               ║
║  │  GPIO21: ETH_CLK_OUT  (Clock Out)                   │               ║
║  │  GPIO22: ETH_RXD0     (RX Data 0)                   │               ║
║  │  GPIO23: ETH_MDC      (Management Clock)            │               ║
║  │  GPIO25: ETH_TX_EN    (TX Enable)                   │               ║
║  │  GPIO26: ETH_RX_ER    (RX Error)                    │               ║
║  │  GPIO27: ETH_CRS_DV   (Carrier Sense)               │               ║
║  └──────────────────────────────────────────────────────┘               ║
║                                                                          ║
║  🔴 KRITISCH: Diese Pins sind Hardware-gebunden!                         ║
║  🔴 NIEMALS für User-Code verwenden!                                     ║
║                                                                          ║
╚══════════════════════════════════════════════════════════════════════════╝
```

pictures/WT32-Board.jpg

pictures/WT32-Board1.jpg

**I²C-Adressbelegung:**
```
┌─────────────┬─────────┬──────────────────────────────────────┐
│   Adresse   │  Typ    │              Beschreibung            │
├─────────────┼─────────┼──────────────────────────────────────┤
│    0x24     │ PCA9535 │ Relais Board (R16-R23)               │
└─────────────┴─────────┴──────────────────────────────────────┘
```

---

## 📡 Features

### Web-Interface
- 🔌 Relais-Steuerung (An/Aus) für alle 8 Relais
- ℹ️ System-Informationen (Free Heap, CPU, Flash)
- 🌐 Netzwerk-Status (IP, MAC, Link Speed)
- ✏️ Relais-Namen bearbeiten (werden persistent im NVS gespeichert)
- 📊 Übersichtliches Dashboard mit Karten-Layout

### OTA Updates
- 🔐 Sichere Updates über Ethernet
- 🔑 Passwort-geschützt (siehe `config.h`)
- 📡 Standard-Port: 3232
- ⚡ Schnelle Updates ohne USB-Kabel

### MQTT (optional)
- 🏠 Home Assistant Auto-Discovery
- 🔌 Alle 8 Relais als Switch-Entities
- ↔️ Bidirektionale Steuerung (Web ↔ MQTT)
- 💾 Retained Messages für Status-Persistenz

---

## 🏠 Home Assistant Integration

### MQTT Discovery aktivieren

1. Die Umgebung `wt32-eth01-mqtt` oder `wt32-eth01-ota` verwenden; beide kompilieren MQTT bereits ein. Brokerdaten in `src/config.h` konfigurieren:
```cpp
#define MQTT_SERVER "192.168.178.XXX"  // IP von Home Assistant
#define MQTT_PORT 1883
#define MQTT_USER "your_user"          // Optional
#define MQTT_PASSWORD "your_pass"      // Optional
```

2. Projekt neu kompilieren und flashen; MQTT auf der MQTT-Webseite aktivieren.

3. In Home Assistant erscheinen automatisch:
   - 8 Switch-Entities: `switch.relay_16` bis `switch.relay_23`
   - Mit den konfigurierten Namen aus dem Web-Interface
   - Gruppiert unter dem Device "WT32 EG Controller"

### MQTT Topics

**Status Topics (retained):**
```
wt32eg/relay/16/state
wt32eg/relay/17/state
...
wt32eg/relay/23/state
wt32eg/ac_dimmer/state              # ON oder OFF
wt32eg/ac_dimmer/brightness         # Helligkeit (0-100)
```

**Command Topics:**
```
wt32eg/relay/16/set
wt32eg/relay/17/set
...
wt32eg/relay/23/set
wt32eg/ac_dimmer/set                # ON oder OFF
wt32eg/ac_dimmer/brightness/set     # Helligkeit (0-100)
```

**Payload:** `ON`/`OFF` bzw. Prozentwert `0-100` (für Helligkeit)

---

## 🛠️ Entwicklung

### PlatformIO Umgebungen

- **`wt32-eth01`**: Standard-Upload via USB
  ```bash
  pio run -e wt32-eth01 --target upload
  ```

- **`wt32-eth01-mqtt`**: USB-Build mit `MQTT_ENABLED`

- **`wt32-eth01-ota`**: OTA-Upload über Ethernet mit `MQTT_ENABLED`. Die MQTT-Verbindung
  wird weiterhin separat über die MQTT-Webseite aktiviert. Ziel-IP und OTA-Passwort
  stammen aus der nicht versionierten `src/config.h`.
  ```bash
  # IP-Adresse in platformio.ini anpassen, dann:
  pio run -e wt32-eth01-ota --target upload
  ```

### Serial Monitor

```bash
pio device monitor -e wt32-eth01
```

Ausgabe beim Boot:
```
╔══════════════════════════════════════════════════════════╗
║       WT32_EG - Smart Home Controller (Ethernet)       ║
║                    Version 1.0                          ║
╚══════════════════════════════════════════════════════════╝

📡 I²C Bus initialisiert (SDA=GPIO33, SCL=GPIO32)
💾 Preferences geladen
🔌 Initialisiere PCA9535 Relais Board...
✅ PCA9535 @ 0x24 gefunden (8 Relais: R16-R23)
   Alle Relais initialisiert (AUS)

=== Network Setup (Ethernet Only) ===
✅ Ethernet Kabel erkannt
✅ DHCP IP-Adresse erhalten
   IP: 192.168.178.196
   MAC: XX:XX:XX:XX:XX:XX
   Hostname: wt32-eg

╔═══════════════════════════════════════╗
║  WEB-INTERFACE: http://192.168.178.196  ║
╚═══════════════════════════════════════╝

✅ mDNS gestartet: http://wt32-eg.local
✅ OTA Update aktiviert
✅ Webserver gestartet auf Port 80

╔══════════════════════════════════════════════════════════╗
║                  🚀 SYSTEM BEREIT! 🚀                    ║
╚══════════════════════════════════════════════════════════╝
```

### Bibliotheken

- **`Adafruit PCA9535`**: Relais Board Steuerung (I²C GPIO Expander)
- **`PubSubClient`**: MQTT Client (optional für Home Assistant)

### Projektstruktur

```
WT32_EG/
├── platformio.ini         # PlatformIO Konfiguration
├── config.h.example       # Konfigurations-Vorlage
├── src/
│   ├── main.cpp          # Hauptprogramm
│   ├── config.h          # Projekt-Konfiguration (nicht in Git)
│   └── network.cpp       # Ethernet Netzwerk-Setup
├── include/              # Header-Dateien
├── lib/                  # Projekt-spezifische Libraries
├── test/                 # Unit Tests
└── pictures/             # Hardware-Bilder für README
```

---

## 🔧 Troubleshooting

### PCA9535 nicht gefunden (0x24)

Prüfe:
- I²C-Verkabelung (SDA → GPIO33, SCL → GPIO32)
- 4.7kΩ Pull-up Widerstände auf SDA und SCL
- Adresse 0x24 korrekt konfiguriert (A2 gelötet, A0+A1 offen)
- 5V Spannungsversorgung am Relais Board

### Keine Ethernet-Verbindung

Prüfe:
- Ethernet-Kabel eingesteckt und funktionsfähig
- Router/Switch erreichbar
- DHCP aktiv oder statische IP korrekt konfiguriert
- GPIO 0, 18-27 nicht anderweitig verwendet

### OTA funktioniert nicht

Prüfe:
- IP-Adresse in `platformio.ini` korrekt
- OTA-Passwort in `src/config.h` stimmt überein
- Firewall erlaubt Port 3232
- WT32 ist über Ethernet erreichbar

### Web-Interface nicht erreichbar

Prüfe:
- Serielle Ausgabe für IP-Adresse
- mDNS funktioniert: `http://wt32-eg.local`
- Ping zum WT32: `ping 192.168.178.XXX`
- Im gleichen Netzwerk/VLAN

---

## 📝 Lizenz

Siehe [LICENSE](LICENSE)

---

## 🔗 Verwandte Projekte

- **[WT32_KG](https://github.com/heimbastler/WT32_KG)** - Komplexere Version mit:
  - 3x PCA9535 Relais Boards (24 Relais)
  - MPR121 Touch-Sensoren
  - MCP23017 Input-Expander
  - DS18B20 Temperatursensoren
  - LED & AC Dimmer
  - ESP-NOW Gateway
  - Cover/Rollo Steuerung

---

## 📸 Screenshots

### Web-Interface Dashboard
![Dashboard](pictures/web-interface-dashboard.png)

### System-Informationen
![Info](pictures/web-interface-info.png)

### Home Assistant Integration
![HA](pictures/home-assistant-integration.png)

---

## 🙏 Danksagung

- **Adafruit** für die PCA9535 Library
- **Nick O'Leary** für die PubSubClient MQTT Library
- Basierend auf dem [WT32_KG Projekt](https://github.com/heimbastler/WT32_KG)
