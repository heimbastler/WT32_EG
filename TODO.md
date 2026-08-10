# TODO – WT32_EG Firmware Optimization & Restructuring

Ziel dieses Refactoring-Passes ist es, die Firmware in Bezug auf **Stabilität, Ausfallsicherheit und Wartbarkeit** auf Tasmota-Niveau zu heben.

---

## 🏗️ Phase 1: Kritische Stabilität & Systemschutz (Höchste Priorität)

- [ ] **1.1 Task Watchdog Timer (TWDT) implementieren**
  - [ ] Hardware-Watchdog via `esp_task_wdt_init()` im `setup()` aktivieren (z. B. 10s Timeout).
  - [ ] `esp_task_wdt_reset()` in der `loop()` einbauen, um Aufhängungen / Deadlocks abzufangen.

- [ ] **1.2 Heap-Speicher & WebServer-Crashes verhindern**
  - [ ] Große String-Verkettungen im Webserver refactorn (`html += "..."` verursacht Heap-Fragmentierung).
  - [ ] `html.reserve(4096)` vor dem Zusammenbauen nutzen oder auf `server.sendContent()` (Chunked Transfer) umstellen.
  - [ ] Unvollständige Routen in `handleSaveHTTP()` reparieren und mit sauberen Fehlermeldungen/Timeouts absichern.

- [ ] **1.3 I²C-Bus Recovery (PCA9535)**
  - [ ] Routine zur Bus-Recovery (Clock-Toggling) vor `Wire.begin()` einfügen, falls der Bus blockiert ist (SDA/SCL stuck LOW).
  - [ ] Fehlertoleranz bei I²C-Schreibvorgängen einbauen (Return-Codes von `Wire.endTransmission()` prüfen).

- [ ] **1.4 Flash-Schutz (NVS / Preferences)**
  - [ ] Nur in den Flash schreiben, wenn sich Werte tatsächlich geändert haben.
  - [ ] `preferences.end()` nach jedem Lese-/Schreibvorgang aufrufen, um Corruptions bei Stromausfall zu vermeiden.

---

## 🗂️ Phase 2: Architektur-Refactoring (Modul-Auslagerung)

- [ ] **2.1 Projektstruktur anlegen**
  - Ordnerstruktur im Projekt erstellen:
    - `src/config.h`
    - `src/hardware/`
    - `src/network/`
    - `src/storage/`

- [ ] **2.2 Hardware-Module auslagern**
  - [ ] `relays.h / .cpp`: PCA9535-Ansteuerung und Relais-Zustände kapseln (`Relays::init()`, `Relays::set()`).
  - [ ] `sound.h / .cpp`: UART Sound-Modul-Ansteuerung kapseln.

- [ ] **2.3 Netzwerk- & Server-Module auslagern**
  - [ ] `eth_manager.h / .cpp`: Ethernet-Verbindung, Events (`ARDUINO_EVENT_ETH_GOT_IP`) und Reconnects verwalten.
  - [ ] `web_server.h / .cpp`: Alle HTTP-Routen (`handleRoot`, `handleSave`, API) auslageren.
  - [ ] `ntp_timer.h / .cpp`: NTP-Abgleich und Astro-/Sonnen-Timer auslagern.

- [ ] **2.4 Speicher-Management auslagern**
  - [ ] `config_store.h / .cpp`: Laden und Speichern von NVS-Einstellungen isolieren.

- [ ] **2.5 `main.cpp` aufräumen**
  - [ ] `setup()` auf rein modulare Aufrufe reduzieren (`Relays::init()`, `ETHManager::init()`, etc.).
  - [ ] `loop()` schlank halten (nur Ausführung der Modul-`loop()`s und WDT-Reset).

---

## 🌐 Phase 3: Netzwerksicherheit & Event-Resilienz

- [ ] **3.1 Ethernet-Events verwalten**
  - [ ] Event-Listener für `ARDUINO_EVENT_ETH_DISCONNECTED` und `ARDUINO_EVENT_ETH_GOT_IP` registrieren.
  - [ ] Automatische Re-Initialisierung von mDNS, Webserver und Timer nach Verbindungsverlust sicherstellen.

- [ ] **3.2 Timeouts für UART & I/O**
  - [ ] Blockierende Wartereichen bei der Kommunikation mit dem Sound-Modul durch non-blocking `millis()`-Timeouts ersetzen.

---

## ⏱️ Phase 4: Timer- & Logik-Optimierung

- [ ] **4.1 Sonnen- / Astro-Timer überarbeiten**
  - [ ] Abgleich von Festzeit-Fenstern (`±5 Sekunden`) auf Zustandssystem umstellen (Vergleich mit POSIX `time_t` / `struct tm`).
  - [ ] Sicherstellen, dass keine Schaltvorgänge durch NTP-Zeitsprünge ausgelassen werden.

---

## ⚙️ Phase 5: Hardware & Boot-Pins Review

- [ ] **5.1 Strapping-Pin Prüfung**
  - [ ] Hardware/Schaltung von `GPIO15` (`SOUND_TX`), `GPIO12`, `GPIO0`, `GPIO2`, `GPIO4` und `GPIO5` prüfen.
  - [ ] Sicherstellen, dass Peripheriegeräte (Sound-Modul etc.) beim Booten kein unzulässiges Potential anlegen (Bootloader-Trap vermeiden).
