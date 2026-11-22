# TODO – WT32_EG Firmware Optimization & Restructuring

Ziel dieses Refactoring-Passes ist es, die Firmware in Bezug auf **Stabilität, Ausfallsicherheit und Wartbarkeit** auf Tasmota-Niveau zu heben.

Der bisherige Funktionsumfang – Relaissteuerung, DY-HV8F-Sounds, NTP, MQTT, OTA, HTTP-Trigger und das bestehende Web-Interface – ist vollständig zu erhalten.

---

## 📋 Übernahme von WT32_KG

- [ ] **A1 Web-UI modernisieren**
  - [ ] Gemeinsames Dark-Mode-Layout mit Navigation, Statuskarten, Buttons und Infoboxen übernehmen.
  - [ ] Aktive Reiter und eigene Seiten für Home, MQTT, Info und Edit bereitstellen.
  - [ ] Bestehende EG-Funktionen in die Home-Seite integrieren: 8 Relais, HTTP-Trigger, Sound-Auswahl und Systemstatus.
  - [ ] HTTP-Ausgabe speicherschonend als Chunked Transfer aus Flash streamen; große `String`-Verkettungen vermeiden.
  - [ ] Bestehende Funktionen und Routen dürfen durch die Umstellung nicht entfernt oder umbenannt werden.

- [ ] **A2 Live-Status & gezielte Updates**
  - [ ] Gebündelte Statusroute `/home_state` mit Relais-, System- und optionalem Eingangs-/Temperaturstatus ergänzen.
  - [ ] Polling nur ausführen, solange die Home-Seite sichtbar ist.
  - [ ] Single-Flight-Polling mit 1-s-Pause, 5-s-Timeout und Fehler-Backoff implementieren.
  - [ ] Nur tatsächlich geänderte DOM-Elemente aktualisieren.
  - [ ] Bestehende Statusanzeigen erhalten und mit der neuen Route kompatibel halten.

- [ ] **A3 Persistente Konfiguration absichern**
  - [ ] Relaisnamen, MQTT-Einstellungen und HTTP/Sound-Trigger in `Preferences` speichern.
  - [ ] Unveränderte Werte nicht erneut in NVS schreiben.
  - [ ] Namen serverseitig begrenzen und Sonderzeichen korrekt HTML-/JSON-escapen.
  - [ ] Gespeicherte Werte beim Neustart unverändert laden.
  - [ ] `Preferences::end()` nach Lese- und Schreibzugriffen schließen.

- [ ] **A4 Eingabeprüfung & sichere APIs**
  - [ ] Strikte Ganzzahl- und Indexprüfung für alle HTTP-Routen ergänzen.
  - [ ] MQTT-Port auf gültigen Bereich 1–65535 begrenzen.
  - [ ] HTTP-Trigger-Indizes, Relaisindizes und Soundnummern prüfen.
  - [ ] Fehlerhafte Parameter mit HTTP-Fehler und verständlicher Antwort behandeln.
  - [ ] Bestehende Legacy-Routen weiterhin als Rückwärtskompatibilität bereitstellen.

- [ ] **A5 ESP-NOW prüfen**
  - [ ] Erforderlichkeit für WT32_EG klären; keine Hardware- oder API-Annahme ohne Prüfpunkt übernehmen.
  - [ ] Falls aktiviert: Nachrichtentypen, Nutzdatenlänge und bekannte Client-Typen validieren.
  - [ ] Namen sicher terminieren und unbekannte Typen kontrolliert behandeln.
  - [ ] ESP-NOW-Pairing und Client-Status in einer eigenen Seite anzeigen.

- [ ] **A6 Optionale KG-Funktionen nach Hardwareprüfung**
  - [ ] MCP23017-Eingänge nur nach Klärung von Verkabelung und Adresse integrieren.
  - [ ] MPR121-Touchboards nur mit Level-Shifter, 5-V/3,3-V-Pegelanpassung und IRQ-Prüfung aktivieren.
  - [ ] DS18B20 nur nach definierter GPIO-, Pull-up- und Sensorprüfung ergänzen.
  - [ ] LED-/AC-Dimmer nur bei tatsächlich angeschlossener Hardware integrieren.
  - [ ] Cover/Rollladensteuerung nur mit Relaispaaren und realen Fahrzeiten übernehmen.

- [ ] **A7 Fehlerdiagnose & Validierung**
  - [ ] Host-Regressionstests für Handler-Ausgabe, HTTP-Framing und Eingabegrenzen ergänzen.
  - [ ] Polling-, Dimmer- und Speichertests hinzufügen, sofern die jeweiligen Features übernommen werden.
  - [ ] Tatsächliche Response-Größen, Ladezeiten und ESP32-Heap messen.
  - [ ] Nach jedem Upload Browser-, Hardware-, MQTT- und OTA-Prüfung durchführen.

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
  - `src/config.h`
  - `src/hardware/`
  - `src/network/`
  - `src/storage/`

- [ ] **2.2 Hardware-Module auslagern**
  - [ ] `relays.h / .cpp`: PCA9535-Ansteuerung und Relais-Zustände kapseln (`Relays::init()`, `Relays::set()`).
  - [ ] `sound.h / .cpp`: UART Sound-Modul-Ansteuerung kapseln.

- [ ] **2.3 Netzwerk- & Server-Module auslagern**
  - [ ] `eth_manager.h / .cpp`: Ethernet-Verbindung, Events (`ARDUINO_EVENT_ETH_GOT_IP`) und Reconnects verwalten.
  - [ ] `web_server.h / .cpp`: Alle HTTP-Routen (`handleRoot`, `handleSave`, API) auslagern.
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
  - [ ] Blockierende Wartezeiten bei der Kommunikation mit dem Sound-Modul durch non-blocking `millis()`-Timeouts ersetzen.

---

## ⏱️ Phase 4: Timer- & Logik-Optimierung

- [ ] **4.1 Sonnen- / Astro-Timer überarbeiten**
  - [ ] Abgleich von Festzeit-Fenstern (`±5 Sekunden`) auf Zustandssystem umstellen (Vergleich mit POSIX `time_t` / `struct tm`).
  - [ ] Sicherstellen, dass keine Schaltvorgänge durch NTP-Zeitsprünge ausgelassen werden.

---

## ⚙️ Phase 5: Hardware & Boot-Pins Review

- [ ] **5.1 Strapping-Pin Prüfung**
  - [ ] Hardware/Schaltung von `GPIO15` (`SOUND_TX`), `GPIO12`, `GPIO0`, `GPIO2`, `GPIO4` und `GPIO5` prüfen.
  - [ ] Sicherstellen, dass Peripheriegeräte beim Booten kein unzulässiges Potential anlegen (Bootloader-Trap vermeiden).

---

## ✅ Abschlussbedingungen

- [ ] Bestehende Relais-, Sound-, Trigger-, MQTT-, OTA-, NTP- und Web-UI-Funktionen bleiben funktionsfähig.
- [ ] Neue WT32_KG-Features wurden nur übernommen, wenn Hardware und Konfiguration dies zulassen.
- [ ] Firmware baut für alle vorgesehenen PlatformIO-Umgebungen.
- [ ] Hosttests und reale Hardwaretests sind erfolgreich dokumentiert.
