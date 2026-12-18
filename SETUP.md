# WT32_EG Setup Anleitung

## 🚀 Erste Schritte

### 1. Projekt vorbereiten

```bash
# Repository klonen (falls noch nicht geschehen)
git clone https://github.com/heimbastler/WT32_EG.git
cd WT32_EG

# Konfiguration erstellen
cp config.h.example src/config.h
```

### 2. Konfiguration anpassen

Öffne `src/config.h` und passe folgende Einstellungen an:

#### OTA-Zugangsdaten

Setze `OTA_HOST` auf die aktuelle IP des WT32-ETH01 und ersetze `OTA_PASSWORD`
durch ein eigenes, starkes Passwort. Beide Werte werden beim OTA-Build aus
`src/config.h` gelesen; sie gehören nicht in `platformio.ini`.

#### Hostname
```cpp
#define HOSTNAME "wt32-eg"  // Ändere nach Bedarf
```

#### Ethernet IP (Option 1: DHCP - empfohlen)
```cpp
// ETH_USE_STATIC_IP auskommentiert lassen
// IP wird automatisch vom Router vergeben
```

#### Ethernet IP (Option 2: Statische IP)
```cpp
#define ETH_USE_STATIC_IP
#define ETH_STATIC_IP IPAddress(192, 168, 178, 196)
#define ETH_GATEWAY   IPAddress(192, 168, 178, 1)
#define ETH_SUBNET    IPAddress(255, 255, 255, 0)
```

#### MQTT (optional - für Home Assistant)
```cpp
#define MQTT_ENABLED
#define MQTT_SERVER "192.168.178.50"     // IP von Home Assistant
#define MQTT_PORT 1883
#define MQTT_USER "mqtt_user"             // Optional
#define MQTT_PASSWORD "mqtt_password"     // Optional
```

### 3. Hardware anschließen

#### WT32-ETH01 mit USB-Adapter verbinden

```
USB-Adapter    →    WT32-ETH01
─────────────────────────────────
GND            →    GND (Pin 2)
3V3            →    3V3 (Pin 3)
TX             →    RXD (Pin 23)
RX             →    TXD (Pin 24)
```

**Wichtig:** Beim Flashen GPIO0 (Pin 22) auf GND ziehen!

#### PCA9535 Relais Board anschließen

```
WT32-ETH01    →    PCA9535 Board
───────────────────────────────
5V (Pin 12)   →    VCC
GND (Pin 11)  →    GND
GPIO33 (Pin 6)→    SDA
GPIO32 (Pin 5)→    SCL
```

**Wichtig:** 4.7kΩ Pull-up Widerstände auf SDA und SCL!

#### Ethernet-Kabel anschließen

RJ45-Buchse am WT32-ETH01 mit Router/Switch verbinden.

### 4. Projekt flashen

#### Erstes Flashen via USB

```bash
# Upload-Port in platformio.ini anpassen (falls nötig)
# Dann flashen:
pio run -e wt32-eth01 --target upload

# Serial Monitor öffnen
pio device monitor -e wt32-eth01
```

**Beim Flashen:**
1. GPIO0 auf GND ziehen
2. Reset drücken
3. Flash-Vorgang startet
4. GPIO0 lösen nach Upload

#### Nachfolgende Updates via OTA

Der OTA-Build enthält MQTT; die Verbindung wird separat auf der MQTT-Webseite aktiviert.

```bash
# IP-Adresse in platformio.ini anpassen
# Dann:
pio run -e wt32-eth01-ota --target upload
```

### 5. Web-Interface öffnen

Nach erfolgreichem Flash:

1. Serial Monitor öffnen und IP-Adresse notieren
2. Browser öffnen:
   - `http://192.168.178.XXX` (DHCP IP)
   - oder `http://wt32-eg.local` (mDNS)

### 6. Home Assistant Integration (optional)

Falls MQTT aktiviert:

1. In Home Assistant → Einstellungen → Geräte & Dienste
2. Neues Gerät "WT32 EG Controller" sollte erscheinen
3. 8 Switch-Entities sind verfügbar: `switch.relay_16` bis `switch.relay_23`

---

## 🔧 Troubleshooting

### Serial Monitor zeigt nichts

- Baudrate auf 115200 einstellen
- TX/RX Leitungen prüfen (evtl. vertauscht)
- USB-Adapter auf 3.3V prüfen (nicht 5V!)

### "PCA9535 @ 0x24 nicht gefunden"

- I²C Verkabelung prüfen (SDA/SCL vertauscht?)
- Pull-up Widerstände vorhanden? (4.7kΩ)
- Board mit 5V versorgt?
- Adresse 0x24 korrekt: A2 gelötet, A0+A1 offen

### "Kein Ethernet Kabel erkannt"

- Kabel eingesteckt?
- Router/Switch eingeschaltet?
- Kabel funktionsfähig? (mit anderem Gerät testen)

### OTA Upload schlägt fehl

- IP-Adresse in `platformio.ini` korrekt?
- OTA-Passwort stimmt überein?
- WT32 im Netzwerk erreichbar? (`ping 192.168.178.XXX`)
- Firewall blockiert Port 3232?

### Web-Interface nicht erreichbar

- Serial Monitor: Welche IP wurde vergeben?
- Ping funktioniert? (`ping 192.168.178.XXX`)
- Im gleichen Netzwerk/VLAN?
- mDNS probieren: `http://wt32-eg.local`

---

## 📋 Checkliste Hardware-Setup

- [ ] WT32-ETH01 Board vorhanden
- [ ] USB-Serial Adapter (3.3V!) vorhanden
- [ ] PCA9535 Relais Board vorhanden
- [ ] I²C Pull-up Widerstände (2x 4.7kΩ) vorhanden
- [ ] Ethernet-Kabel vorhanden
- [ ] 5V Netzteil für Relais Board vorhanden

## 📋 Checkliste Software-Setup

- [ ] PlatformIO installiert
- [ ] Repository geklont
- [ ] `config.h` erstellt und angepasst
- [ ] Upload-Port in `platformio.ini` korrekt
- [ ] Projekt erfolgreich kompiliert
- [ ] Erstes Flashen via USB erfolgreich
- [ ] IP-Adresse notiert
- [ ] Web-Interface erreichbar

## 📋 Checkliste MQTT/Home Assistant

- [ ] MQTT Broker läuft (z.B. in Home Assistant)
- [ ] MQTT in `config.h` aktiviert
- [ ] MQTT Server-IP korrekt
- [ ] MQTT Zugangsdaten korrekt (falls Auth aktiviert)
- [ ] Home Assistant zeigt neues Gerät an
- [ ] 8 Switch-Entities verfügbar

---

## 🎯 Nächste Schritte

1. **Relais benennen:** Im Web-Interface unter "Home" → Relais-Namen anpassen
2. **MQTT testen:** Relais über Home Assistant schalten
3. **Automatisierungen:** In Home Assistant Automationen mit den Relais erstellen
4. **OTA testen:** Nächstes Update via OTA flashen
5. **Backup:** `config.h` sichern (nicht in Git committen!)

---

## 📚 Weitere Dokumentation

- [README.md](README.md) - Vollständige Projekt-Dokumentation
- [WT32_KG](https://github.com/heimbastler/WT32_KG) - Erweiterte Version als Referenz
- [PlatformIO Docs](https://docs.platformio.org/) - PlatformIO Dokumentation
- [Adafruit PCA9535](https://github.com/adafruit/Adafruit_PCA9535) - Library Dokumentation
