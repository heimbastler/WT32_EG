# WT32_EG - Smart Home Controller

## 📋 Beschreibung
**WT32-ETH01 (ESP32)** zur Steuerung im EG. Das System steuert Lampen über I²C-Relaismodule.

## ⚙️ Hardware

### 🖥️ Hauptcontroller: WT32-ETH01 (ESP32) – Version 1.4
<img src="pictures/WT32-ETH01_pinout_LL.png" alt="WT32-ETH01 Pinout" width="100%">

<img src="pictures/WT32-Board.jpg" alt="WT32-ETH01 Pinout" width="100%">

**Features:**
- Ethernet-Verbindung über LAN8720 PHY
- I²C Kommunikation (GPIO32/SCL, GPIO33/SDA)

**PINMAP WT32-ETH01**

```
                              ┌──────────────────────────┐
                              │      ╔═══════════╗       │
                              │      ║   ESP32   ║       │
                              │      ║   WROOM   ║       │
                              │      ║     S1    ║       │
                              │      ╚═══════════╝       │
                              ├──────────────────────────┤
                              │                          │
          EN (Programming)  1 │●                        ●│ 24  TXD (GPIO1)   - I/O, Prog & Debug
          GND (Masse)       2 │●                        ●│ 23  RXD (GPIO3)   - I/O, Prog & Debug  
          3V3 (+3.3V)       3 │●                        ●│ 22  IO0 (GPIO0)   - LAN REFCLK0
          EN (Programming)  4 │●                        ●│ 21  GND (Masse)
    SCL - CFG (GPIO32)      5 │●                        ●│ 20  IO39 (GPIO39) - 
    SDA - 485_EN (GPIO33)   6 │●                        ●│ 19  IO36 (GPIO36) - 
          ---               7 │●                        ●│ 18  IO14 (GPIO14) - RX2 (zur Komunikation mit DY-HV8F Soundmodul)
          TXD (GPIO17)      8 │●                        ●│ 17  IO15 (GPIO15) - TX2 (zur Komunikation mit DY-HV8F Soundmodul)
          RXD (GPIO05)      9 │●                        ●│ 16  IO04 (GPIO04) - 
          3V3 (+3.3V)      10 │●                        ●│ 15  IO35 (GPIO35) - Reserve (Input-only)
          GND (Masse)      11 │●                        ●│ 14  IO12 (GPIO12) - ⚠️ BOOT fail wenn HIGH!
          5V (+5V In)      12 │●                        ●│ 13  IO2  (GPIO2)  - 
                              │                          │
                              ├───┐                  ┌───┤
                              │   │   ╔══════════╗   │   │
                              │   │   ║   RJ45   ║   │   │
                              │   │   ║ Ethernet ║   │   │
                              │   │   ╚══════════╝   │   │
                              └───┘                  └───┘
```

> **⚠️ HINWEIS:** Laut Diagramm sind **IO5 und IO35** im offiziellen Schaltplan **vertauscht**!  
> Die korrekte Zuordnung ist in der GPIO-Übersichtstabelle unten aufgeführt.

### 🔌 Relais Boards: XL9535-K1V5
8 Kanal Erweiterungsrelais Modul 5V Netzteil I²C Kommunikation Optokoppler Isolation Board

<img src="pictures/Board XL9535-K8V5.png" alt="Relais Board XL9535-K8V5" width="60%">

**I²C-Adressen:**
- Board C: `0x24` (A2 gelötet, A0+A1 offen)

> **GPIO-Zuordnung:** Siehe [GPIO-Haupttabelle](#-gpio-pinbelegung-übersicht-wt32-eth01) → GPIO2 (PWM Out) ⚠️ Boot-kritisch!


---

### 🔒 LAN8720 PHY Ethernet GPIO Konfiguration

```
╔══════════════════════════════════════════════════════════════════════════════════════════════════════════════════════════════════╗
║                     🔒 LAN8720 PHY ETHERNET - RESERVIERTE GPIO PINS (GEPRÜFT & FUNKTIONIEREND)                                  ║
║                                      ⚠️  DIESE KONFIGURATION NIEMALS ÄNDERN! ⚠️                                                  ║
╠══════════════════════════════════════════════════════════════════════════════════════════════════════════════════════════════════╣
║                                                                                                                                  ║
║  ✅ Konfiguration: ETH.begin()  (ohne Parameter - verwendet WT32-ETH01 Board-Defaults)                                          ║
║                                                                                                                                  ║
║  Hardware-reservierte GPIOs vom LAN8720 PHY:                                                                                     ║
║  ┌──────────────────────────────────────────────────────────────────────────────────────┐                                      ║
║  │  GPIO0:  ETH_REFCLK0  (50MHz Clock Input)    │  GPIO19: ETH_TXD0      (TX Data 0)    │                                      ║
║  │  GPIO18: ETH_MDIO     (Management Data I/O)  │  GPIO21: ETH_CLK_OUT   (Clock Out)    │                                      ║
║  │  GPIO22: ETH_RXD0     (RX Data 0)            │  GPIO23: ETH_MDC       (Management)   │                                      ║
║  │  GPIO25: ETH_TX_EN    (TX Enable)            │  GPIO26: ETH_RX_ER     (RX Error)     │                                      ║
║  │  GPIO27: ETH_CRS_DV   (Carrier Sense)        │                                       │                                      ║
║  └──────────────────────────────────────────────────────────────────────────────────────┘                                      ║
║                                                                                                                                  ║
║  🔴 KRITISCH: Diese Pins sind Hardware-gebunden und dürfen NICHT für User-Code verwendet werden!                                ║
║  🔴 NIEMALS ETH.begin() mit manuellen GPIO-Parametern aufrufen - Board-Defaults verwenden!                                      ║
║  🔴 Status: Getestet am 30.03.2026 - Web-UI funktioniert - KEINE ÄNDERUNGEN MEHR!                                               ║
║                                                                                                                                  ║
╚══════════════════════════════════════════════════════════════════════════════════════════════════════════════════════════════════╝
```

**I²C-Adressbelegung:**
```
┌─────────────┬─────────┬──────────────────────────────────────┐
│   Adresse   │  Typ    │              Beschreibung            │
├─────────────┼─────────┼──────────────────────────────────────┤
│    0x24     │ PCA9535 │ Relais Board C (R16-R23)             │
└─────────────┴─────────┴──────────────────────────────────────┘
```

---

## 🌐 Netzwerk-Architektur

### 📡 Dual-Netzwerk-Konfiguration

Das System nutzt **zwei getrennte Netzwerk-Interfaces** parallel:

```
╔═════════════════════════════════════════════════════════════════╗
║                    NETZWERK-ARCHITEKTUR                         ║
╠═════════════════════════════════════════════════════════════════╣
║                                                                 ║
║  ┌─────────────────────────────────────────────────────────┐    ║
║  │  ETHERNET (LAN8720 PHY)                                 │    ║
║  │  ───────────────────────────────────────────────────    │    ║
║  │  ✅ Primäres Netzwerk-Interface                         │    ║
║  │  ✅ Statische IP: 192.168.178.195                       │    ║
║  │  ✅ OTA Updates (Port 3232)                             │    ║
║  │  ✅ Webserver (Port 80)                                 │    ║
║  │  ✅ mDNS: wt32-kg.local                                 │    ║
║  │                                                         │    ║
║  │  Zweck: Internet, Home Assistant, Browser-Zugriff       │    ║
║  └─────────────────────────────────────────────────────────┘    ║
║                                                                 ║
║  ┌─────────────────────────────────────────────────────────┐   ║
║  │  📶 WiFi (ESP32 Radio)                                  │   ║
║  │  ────────────────────────────────────────────────       │   ║
║  │  ✅ NUR für ESP-NOW Peer-to-Peer                        │   ║
║  │  ✅ WIFI_STA Mode mit disconnect()                      │   ║
║  │  ❌ KEIN Access Point Mode                              │   ║
║  │  ❌ KEINE Internet-Verbindung über WiFi                 │   ║
║  │  ❌ KEIN OTA über WiFi                                  │   ║
║  │                                                          │   ║
║  │  📋 Zweck: ESP-NOW Gateway für Sensoren/Aktoren        │   ║
║  └─────────────────────────────────────────────────────────┘   ║
║                                                                 ║
╚═════════════════════════════════════════════════════════════════╝
```

**⚠️ WICHTIG:**
- **Ethernet** ist das **einzige** Interface für OTA-Updates und Webserver
- **WiFi** dient **ausschließlich** ESP-NOW (kein IP-Stack)
- Beide Interfaces können **gleichzeitig** genutzt werden ohne Konflikte
- Initialisierungsreihenfolge im Code:
  1. `initNetworking()` → Ethernet, statische IP
  2. `ArduinoOTA.begin()` → Bindet an Ethernet-Interface
  3. `initESPNowGateway()` → WiFi.mode(WIFI_STA) für ESP-NOW

---

### 📌 Komplette GPIO-Übersicht WT32-ETH01

**Alle GPIO-Zuordnungen (jede GPIO nur 1x aufgeführt - keine Redundanzen!):**

```
╔══════════════════════════════════════════════════════════════════════════════════════════════════════════════════════════════════╗
║                            ✅ AKTIVE GPIO-ZUORDNUNGEN (GEPRÜFT & FUNKTIONIEREND - 30.03.2026)                                    ║
╠═══════════╦══════════════╦════════════════════════════════════════════════════════════════════════════════════════════════════════╣
║   GPIO    ║   Funktion   ║                              Beschreibung & Status                                                    ║
╠═══════════╬══════════════╬════════════════════════════════════════════════════════════════════════════════════════════════════════╣
║           ║              ║                        🟢 USER-GPIO (verfügbar/verwendet)                                             ║
╠═══════════╬══════════════╬════════════════════════════════════════════════════════════════════════════════════════════════════════╣
║  GPIO01   ║ TX0/UART     ║ Serial TX (Programming & Debug) - zu PC/USB Adapter                                                ║
║  GPIO03   ║ RX0/UART     ║ Serial RX (Programming & Debug) - von PC/USB Adapter                                               ║
║  GPIO02   ║              ║                       ║
║  GPIO04   ║              ║                                                                                                       ║
║  GPIO14   ║ RX2          ║ RX2 (zur Komunikation mit DY-HV8F Soundmodul)                                                         ║
║  GPIO15   ║ TX2          ║ TX2 (zur Komunikation mit DY-HV8F Soundmodul)                                                         ║
║  GPIO17   ║ Status LED   ║ OnBoard LED (aktiv HIGH) - System-Status Anzeige                                                    ║
║  GPIO32   ║ I²C SCL      ║ I²C Clock für alle Devices (PCA9535) KEIN Pull-up                            ║
║  GPIO33   ║ I²C SDA      ║ I²C Data für alle Devices (PCA9535) KEIN Pull-up                             ║
║  GPIO35   ║   ║                                               ║
║  GPIO36   ║              ║                 ║
║  GPIO39   ║              ║                        ║
╠═══════════╬══════════════╬════════════════════════════════════════════════════════════════════════════════════════════════════════╣
║           ║              ║                      🔴 ETHERNET-GPIO (Hardware-reserviert - NICHT ändern!)                           ║
╠═══════════╬══════════════╬════════════════════════════════════════════════════════════════════════════════════════════════════════╣
║  GPIO00   ║ ETH_REFCLK0  ║ 🔒 LAN8720 PHY - 50MHz Clock Input (Boot Mode beim Flash: LOW!)                                       ║
║  GPIO18   ║ ETH_MDIO     ║ 🔒 LAN8720 PHY - Management Data I/O                                                                   ║
║  GPIO19   ║ ETH_TXD0     ║ 🔒 LAN8720 PHY - TX Data 0                                                                             ║
║  GPIO21   ║ ETH_CLK_OUT  ║ 🔒 LAN8720 PHY - Clock Output                                                                          ║
║  GPIO22   ║ ETH_RXD0     ║ 🔒 LAN8720 PHY - RX Data 0                                                                             ║
║  GPIO23   ║ ETH_MDC      ║ 🔒 LAN8720 PHY - Management Clock                                                                      ║
║  GPIO25   ║ ETH_TX_EN    ║ 🔒 LAN8720 PHY - TX Enable                                                                             ║
║  GPIO26   ║ ETH_RX_ER    ║ 🔒 LAN8720 PHY - RX Error                                                                              ║
║  GPIO27   ║ ETH_CRS_DV   ║ 🔒 LAN8720 PHY - Carrier Sense                                                                         ║
╠═══════════╬══════════════╬════════════════════════════════════════════════════════════════════════════════════════════════════════╣
║           ║              ║                      ⚠️  BOOT-KRITISCHE GPIO (Vorsicht bei Verwendung!)                               ║
╠═══════════╬═══════════════════════════════════════════╣
║  GPIO02   ║ Boot Mode    ║ ⚠️  Darf keinen externen Pull-up beim Programmieren haben - RESERVE                                   ║
║  GPIO12   ║ Boot Fail    ║ ⚠️  KRITISCH! Boot fail wenn HIGH beim Start - NIEMALS Pull-up verwenden! - RESERVE                   ║
║  GPIO14   ║ MTDO/PWM     ║ ⚠️  LED Dimmer HW-517 (GPIO14 = MTDO, kann beim Boot Debug-Output ausgeben)                         ║
╚═══════════╩══════════════╩════════════════════════════════════════════════════════════════════════════════════════════════════════╝
```

**Legende:**
- 🔒 = Hardware-reserviert (LAN8720 PHY) - NIEMALS für User-Code verwenden!
- ⚠️ = Boot-kritisch - nur mit Vorsicht verwenden



**Wichtige Verbindungshinweise:**
- **Separate 5V Versorgung** für PCA9535 Relais Board (je ~100mA)

**UART Adapter Verbindung (zum Debuggen/Flashen):**
- **TX (GPIO01)** → CP2102/TTL Adapter **RXD** Pin
- **RX (GPIO03)** → CP2102/TTL Adapter **TXD** Pin
- **GND** → CP2102/TTL Adapter **GND** Pin
- **3.3V** → CP2102/TTL Adapter **3.3V** Pin (optional)
- ⚠️ GPIO01/GPIO03 sind Boot-Strapping-Pins - Vorsicht beim Anschluss während Boot!


## 🌐 Webserver-Bedienung
Das System bietet eine intuitive Web-Oberfläche zur Steuerung aller angeschlossenen Geräte:

**Zugriff:** `http://[IP-Adresse-des-WT32]/`

**Funktionen:**
- **[Einzelsteuerung](src/main.cpp#L241)** aller 8 Relais
- **[Live-Status-Anzeige](src/main.cpp#L224)** (EIN/AUS)
- **[Toggle-Funktion](src/main.cpp#L241)** per Klick

### 📋 Relais-Zuordnung
- **[Relaisnamen Array](src/main.cpp#L70)** - Übersicht aller 8 Relais mit Beschreibung

---

**Referenz WebGUI Design:**  
https://werner.rothschopf.net/microcontroller/202401_esp32_wt32_eth01_en.htm




## 🔧 Flashen

Manuelles Flashen
🔌 **Verkabelung**

| WT32-ETH01 | CP2102 | Beschreibung |
|------------|--------|--------------|
| 3V3        | 3.3V   | Stromversorgung |
| GND        | GND    | Masse |
| TX0        | RXD    | Daten zum PC |
| RX0        | TXD    | Daten vom PC |
| EN         | RTS    | als Reset genutzt (muss man an der Seite anlöten / siehe Bild) |
| IO0        | CTS    | DTR oder DTS |



<img src="pictures/WT32_UART.jpg" alt="WT32 Flash Setup" width="60%">
