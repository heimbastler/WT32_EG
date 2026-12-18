# WT32_EG - offene Aufgaben

## Stand und Umfang

- P1-P3 sind umgesetzt; Hosttests und die Builds `wt32-eth01`, `wt32-eth01-mqtt` und `wt32-eth01-ota` liefen erfolgreich. Die Abnahme auf echter Hardware steht noch aus.
- EG-Funktionen und Identität erhalten: PCA9535 `0x24`, Relais R16-R23 (interne Indizes 0-7), AC-Dimmer, Sound, Trigger, Timer, Außenlampen-Automatik, NTP und MQTT.
- P4 ist ausgeschlossen: kein ESP-NOW, Cover, MCP23017, zusätzlicher LED-Dimmer, DS18B20 oder MPR121 im Rahmen dieser Übernahme.
- Die OTA-Umgebung baut mit `MQTT_ENABLED`; die MQTT-Verbindung bleibt separat konfigurierbar.

## Vor dem ersten Upload

- [ ] **P0.4 Sicherung und Identität:** Aktuelle Firmware und NVS-Konfiguration sichern; Rücksicherung vorbereiten. Namespace `WT32_EG`, bestehende Relais-, AC-/Außenlampen-, Standort-, Timer-, Trigger- und MQTT-Einstellungen sowie Hostname, IP, MQTT-Topics und HA-Unique-IDs erhalten.
- [ ] **P0.2 Relaiszuordnung prüfen und dokumentieren:** Interne Indizes 0-7, R16-R23 und Adresse `0x24` in Web-UI, HTTP-Triggern, Timern und MQTT konsistent halten.
- [ ] **P0.5 API-Kompatibilität klären:** Bestehende Aufrufer und Antwortformate prüfen, insbesondere `/toggle?relay=0..7` und den Wechsel von `/savename` von Text auf JSON; nötige Migration dokumentieren.

## Abnahme

- [ ] **P5.1 Tests ergänzen:** HTTP-Streaming/Framing, tatsächliche Handler und Save-Verträge, Escaping und API-Kompatibilität gezielt prüfen. Die vorhandenen Hosttests decken nur einen Teil ab.
- [ ] **P5.2 Build-Reproduzierbarkeit prüfen:** Alle drei Umgebungen und Hosttests erneut ausführen; Herkunft und Verfügbarkeit der verwendeten PCA9535-Bibliothek klären.
- [ ] **P5.3 Browser/API testen:** Desktop und Mobilgerät, alle EG-Reiter, zwei Browser, Tab-Wechsel, langsame/abgebrochene Requests und Fehlerantworten prüfen. Relaisstatus nach MQTT-, Timer- und HTTP-Aktionen sowie Dimmer-Endwerte verifizieren.
- [ ] **P0.3 / P5.4 EG-Hardware prüfen:** Zunächst ohne kritische Lasten R16-R23, AC-Dimmer, 28 Sounds, Relais-/Sound-Trigger mit Abschaltung, Solar-/Uhrzeit-Timer, Außenlampen-Automatik, Standort/NTP, Neustart und Webupdate/OTA testen. Einstellungen vor/nach Firmwarewechsel und Neustart vergleichen.
- [ ] **P5.4 MQTT/HA prüfen:** Brokerverbindung, Topics, retained Discovery und deren Löschung bei Typ-/Freigabewechsel, Reconnect und Publish-Fehler testen; KG und EG müssen in HA unterscheidbar bleiben. MQTT-Ausgaben erfolgen derzeit ohne gestaffelte Veröffentlichung.
- [ ] **P5.4 Ethernet prüfen:** Offline-Start, späteres Einstecken, Linkwechsel und DHCP auf dem Gerät testen.
- [ ] **P5.6 Performance messen:** Home/Edit-Antwortgröße und Ladezeit sowie freien/minimalen Heap und größten freien Block unter vergleichbaren Bedingungen messen; gleichzeitig MQTT, Timer und Bedienung betreiben.
- [ ] **P5.7 Dokumentation aktualisieren:** [README.md](README.md), [SETUP.md](SETUP.md) und [config.h.example](config.h.example) auf Hardware, Funktionen, APIs, Persistenz und Buildvarianten abgleichen.
