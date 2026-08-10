// ╔══════════════════════════════════════════════════════════════════════════════╗
// ║                    WT32-ETH01 (ESP32-WROOM-32) WT32_EG                       ║
// ║                              Version 1.0                                     ║
// ║                                                                              ║
// ║  Hardware: WT32-ETH01 + 1x PCA9535 Relais Board (0x24)                      ║
// ║  8 Relais: R16-R23                                                           ║
// ╚══════════════════════════════════════════════════════════════════════════════╝

// ┌────────────────────────────────────────────────────────────────────────────┐
// │                       AKTUELLE GPIO ZUORDNUNG                              │
// ├────────────┬───────────────┬───────────────────────────────────────────────┤
// │   GPIO     │   Funktion    │               Beschreibung                    │
// ├────────────┼───────────────┼───────────────────────────────────────────────┤
// │ GPIO17  💡 │ Status LED    │ OnBoard LED (aktiv HIGH)                      │
// │ GPIO32  📡 │ I²C SCL       │ Clock für PCA9535 + 4.7kΩ PU                 │
// │ GPIO33  📡 │ I²C SDA       │ Daten für PCA9535 + 4.7kΩ PU                 │
// ├────────────┼───────────────┼───────────────────────────────────────────────┤
// │ GPIO12  ⚠️ │ RESERVE       │ ⚠️ KEIN Pull-up! Boot fail wenn HIGH!        │
// ├────────────┼───────────────┼───────────────────────────────────────────────┤
// │ GPIO18-27  │ ETH LAN8720   │ LAN8720 PHY (reserviert - nicht frei!)       │
// └────────────┴───────────────┴───────────────────────────────────────────────┘

// ╔══════════════════════════════════════════════════════════════════════════════╗
// ║                              I²C GERÄTE                                      ║
// ╚══════════════════════════════════════════════════════════════════════════════╝
// PCA9535 Relay Board:  0x24    (8 Relais: R16-R23)
//   Board C (0x24): A2 gelötet, A0+A1 offen

#include <Update.h>
#include <Wire.h>
#include <WebServer.h>
#include <ETH.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Adafruit_PCA9535.h>
#include <time.h>
#include <SolarCalculator.h>

#ifdef MQTT_ENABLED
  #include <PubSubClient.h>
#endif

#include "config.h"

// --- Network Funktionsprototypen ---
void initNetworking();

// --- Web Handler Funktionsprototypen ---
void handleRoot();
void handleHome();
void handleToggle();
void handleInfo();
void handleTime();
void handleSaveTime();
void handleSaveLocation();
void handleDeleteTime();
void handleHTTP();
void handleSound();
void handlePlaySound();
void handleSaveName();
void handleSaveHTTP();
void handleSaveHTTPSound();
void handleDeleteHTTP();
void handleDeleteHTTPSound();
void handleTrigger();
void handleTriggerSound();
void handleRestart();
void handleUpdate();
void handleUpdateUpload();
String getHTMLHeader(String activeTab);
String getHTMLFooter();

// --- Relais Funktionen ---
void setRelay(int index, bool state);
void toggleRelay(int index);

// --- AC Dimmer Funktionsprototypen ---
void setACDimmerBrightness(uint8_t brightness);
void handleACDimmer();
void handleSaveSpecial();
void handleSaveAussen();
void publishACDimmerState();
// Prototypes for Aussenlampe dusk/dawn functions
int berechneHelligkeit(int aktuelleMinute, int sunriseMinute, int sunsetMinute);
void updateAussenlampe();

// ---------- I2C Setup ----------
#define SDA_PIN 33
#define SCL_PIN 32

// ---------- Status LED ----------
#define STATUS_LED_PIN 17

// ---------- DY-HV8F Sound Module (Direct UART) ----------
#define SOUND_RX 14  // ESP32 RX ← TX vom DY-HV8F
#define SOUND_TX 15  // ESP32 TX → RX vom DY-HV8F
HardwareSerial SoundSerial(2);

// ---------- PWM Setup für AC Dimmer ----------
#define AC_DIMMER_PIN 2          // GPIO2 für AC Dimmer YYAC-3S (220V) ⚠️ Boot-kritisch!
#define PWM_CHANNEL_AC 0         // LEDC Kanal 0 für AC Dimmer
#define PWM_FREQ 50              // 50 Hz entsprechend dem 50Hz Stromnetz!
#define PWM_RESOLUTION 8         // 8-bit Resolution (0-255)

// DY-HV8F Direkte UART-Befehle (basierend auf gemini2.py)
void sendDYCommand(uint8_t* cmd, size_t len);
void playTrackByIndex(uint16_t track);
void setPlayerVolume(uint8_t volume);
void pausePlayer();
void stopPlayer();
void nextTrack();
void previousTrack();

// ---------- NTP Configuration (Berlin) ----------
String ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 3600;      // GMT+1
const int daylightOffset_sec = 3600;  // +1h DST

// ---------- Standort (für Sonnenberechnung, konfigurierbar) ----------
double locationLatitude = 52.520008;   // Berlin
double locationLongitude = 13.404954;
const int UTC_OFFSET = 1;  // Berlin ist UTC+1 (Winter)

// ---------- Solar Timer Konfiguration ----------
struct SolarTimer {
  bool active;
  uint8_t eventType;  // 0=Sonnenaufgang, 1=Sonnenuntergang, 2=Absolute Zeit
  int32_t deltaSeconds;  // -10799 bis +10799 Sekunden (± 02:59:59) für Solar-Events
  uint8_t absoluteHour;   // 0-23 für absolute Zeit
  uint8_t absoluteMinute; // 0-59 für absolute Zeit
  uint8_t absoluteSecond; // 0-59 für absolute Zeit
  uint8_t relayNum;   // 16-23 für R16-R23
  bool action;        // true=ON, false=OFF
  bool triggered;     // Verhindert mehrfaches Auslösen
};

#define MAX_SOLAR_TIMERS 10
SolarTimer solarTimers[MAX_SOLAR_TIMERS];

// Aktuelle Sonnenzeiten (täglich neu berechnet)
struct SunTimes {
  int sunriseHour;
  int sunriseMinute;
  int sunsetHour;
  int sunsetMinute;
  bool valid;
};
SunTimes todaySunTimes = {0, 0, 0, 0, false};
int lastCalculatedDay = -1;

// ---------- PCA9535 Adresse für Relais ----------
Adafruit_PCA9535 pcaRel = Adafruit_PCA9535(); // RelaisBoard: 0x24

// ---------- Webserver ----------
WebServer server(80);

// ---------- Preferences (NVS Storage) ----------
Preferences preferences;

// ---------- Zustandsspeicher ----------
uint8_t relayState[8];   // 1 PCA9535 Expander mit 8 Ausgängen (R16-R23)

// ---------- Relaisnamen, Index entspricht R16...R23 ----------
// Namen sind editierbar über Web UI und werden in Preferences gespeichert
String relayNames[8] = {
  "Relais 16",  // R16, idx 0
  "Relais 17",  // R17, idx 1
  "Relais 18",  // R18, idx 2
  "Relais 19",  // R19, idx 3
  "Relais 20",  // R20, idx 4
  "Relais 21",  // R21, idx 5
  "Relais 22",  // R22, idx 6
  "Relais 23"   // R23, idx 7
};

// ---------- AC Dimmer Zustand & Config ----------
uint8_t acDimmerBrightness = 0;         // AC Dimmer Helligkeit (0-255)
String acDimmerName = "Aussenlampe Strasse";       // Name für Web UI / HA
bool acDimmerHAEnabled = true;           // In HA anzeigen
// Aussenlampe Auto (Dusk/Dawn) Einstellungen
bool aussenAutoEnabled = false;
int aussenMinPercent = 20;   // minimaler Helligkeits-Prozentwert
int aussenMaxPercent = 100;  // maximaler Helligkeits-Prozentwert
int aussenDaemmerungMinutes = 30; // Dämmerungs-Span (Minuten)

// ---------- HTTP Trigger Konfiguration ----------
struct HTTPTrigger {
  String endpoint;
  int relayNum;      // 16-23 für R16-R23
  unsigned long duration; // in Millisekunden
  bool active;
};

#define MAX_HTTP_TRIGGERS 5
HTTPTrigger httpTriggers[MAX_HTTP_TRIGGERS];

// ---------- HTTP Sound Trigger Konfiguration ----------
struct HTTPSoundTrigger {
  String endpoint;
  int soundNum;      // 1-28 für Sound 0001-0028
  bool active;
};

#define MAX_SOUND_TRIGGERS 5
HTTPSoundTrigger soundTriggers[MAX_SOUND_TRIGGERS];

// Timer für temporäres Relais-Schalten
struct RelayTimer {
  bool active;
  unsigned long startTime;
  unsigned long duration;
  int relayIdx;
};
RelayTimer activeTimer = {false, 0, 0, 0};

#ifdef MQTT_ENABLED
// ---------- MQTT Setup ----------
WiFiClient ethClient;
PubSubClient mqttClient(ethClient);

struct MQTTConfig {
  bool enabled;
  String server;
  int port;
  String user;
  String password;
} mqttConfig;

void mqttCallback(char* topic, byte* payload, unsigned int length);
void reconnectMQTT();
void publishRelayState(int relayIndex);
void publishAllStates();
void sendHomeAssistantDiscovery();
#endif

// ======================================================
// SETUP
// ======================================================
void setup() {
  Serial.begin(115200);
  delay(1000);
  
  Serial.println("\n\n╔══════════════════════════════════════════════════════════╗");
  Serial.println("║       WT32_EG - Smart Home Controller (Ethernet)       ║");
  Serial.println("║                    Version 1.0                          ║");
  Serial.println("╚══════════════════════════════════════════════════════════╝\n");
  
  // --- Status LED Init ---
  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(STATUS_LED_PIN, HIGH);  // LED an beim Bootvorgang
  
  // --- PWM für AC Dimmer konfigurieren ---
  ledcSetup(PWM_CHANNEL_AC, PWM_FREQ, PWM_RESOLUTION);
  ledcAttachPin(AC_DIMMER_PIN, PWM_CHANNEL_AC);
  setACDimmerBrightness(0); // Starten mit AC Dimmer aus
  Serial.println("✅ PWM für AC Dimmer auf GPIO2 initialisiert");
  
  // --- I2C Init ---
  Wire.begin(SDA_PIN, SCL_PIN);
  Serial.println("📡 I²C Bus initialisiert (SDA=GPIO33, SCL=GPIO32)");
  
  // --- Preferences laden ---
  preferences.begin("WT32_EG", false);
  Serial.println("💾 Preferences geladen");
  
  // Relais-Namen aus NVS laden
  for (int i = 0; i < 8; i++) {
    String key = "relay_" + String(i + 16);  // R16-R23
    String savedName = preferences.getString(key.c_str(), "");
    if (savedName.length() > 0) {
      relayNames[i] = savedName;
    }
  }

  // AC Dimmer Config aus NVS laden
  acDimmerName = preferences.getString("ac_name", "Aussenlampe Strasse");
  acDimmerHAEnabled = preferences.getBool("ac_en", true);
  aussenAutoEnabled = preferences.getBool("ac_auto", false);
  aussenMinPercent = preferences.getInt("ac_min", 20);
  aussenMaxPercent = preferences.getInt("ac_max", 100);
  aussenDaemmerungMinutes = preferences.getInt("ac_daem", 30);
  Serial.println("💾 AC Dimmer Config geladen: Name=" + acDimmerName + ", HA=" + String(acDimmerHAEnabled));
  
  // HTTP-Trigger aus NVS laden
  for (int i = 0; i < MAX_HTTP_TRIGGERS; i++) {
    String key = "http_" + String(i);
    String savedTrigger = preferences.getString(key.c_str(), "");
    if (savedTrigger.length() > 0) {
      // Format: endpoint,relayNum,duration
      int comma1 = savedTrigger.indexOf(',');
      int comma2 = savedTrigger.lastIndexOf(',');
      if (comma1 > 0 && comma2 > comma1) {
        httpTriggers[i].endpoint = savedTrigger.substring(0, comma1);
        httpTriggers[i].relayNum = savedTrigger.substring(comma1 + 1, comma2).toInt();
        httpTriggers[i].duration = savedTrigger.substring(comma2 + 1).toInt();
        httpTriggers[i].active = true;
        Serial.println("💾 HTTP-Trigger geladen: /trigger/" + httpTriggers[i].endpoint + " -> R" + String(httpTriggers[i].relayNum));
      }
    }
  }
  
  // HTTP Sound-Trigger aus NVS laden
  for (int i = 0; i < MAX_SOUND_TRIGGERS; i++) {
    String key = "sound_" + String(i);
    String savedTrigger = preferences.getString(key.c_str(), "");
    if (savedTrigger.length() > 0) {
      // Format: endpoint,soundNum
      int comma = savedTrigger.indexOf(',');
      if (comma > 0) {
        soundTriggers[i].endpoint = savedTrigger.substring(0, comma);
        soundTriggers[i].soundNum = savedTrigger.substring(comma + 1).toInt();
        soundTriggers[i].active = true;
        Serial.println("💾 Sound-Trigger geladen: /triggersound/" + soundTriggers[i].endpoint + " -> Sound " + String(soundTriggers[i].soundNum));
      }
    }
  }
  
  // Solar-Timer aus NVS laden
  for (int i = 0; i < MAX_SOLAR_TIMERS; i++) {
    String key = "solar_" + String(i);
    String savedTimer = preferences.getString(key.c_str(), "");
    if (savedTimer.length() > 0) {
      // Format: eventType,data,relayNum,action
      // data = deltaSeconds für Solar-Events oder HH:MM:SS für absolute Zeit
      int c1 = savedTimer.indexOf(',');
      int c2 = savedTimer.indexOf(',', c1 + 1);
      int c3 = savedTimer.indexOf(',', c2 + 1);
      if (c1 > 0 && c2 > c1 && c3 > c2) {
        solarTimers[i].eventType = savedTimer.substring(0, c1).toInt();
        String dataStr = savedTimer.substring(c1 + 1, c2);
        solarTimers[i].relayNum = savedTimer.substring(c2 + 1, c3).toInt();
        solarTimers[i].action = savedTimer.substring(c3 + 1).toInt() == 1;
        solarTimers[i].active = true;
        solarTimers[i].triggered = false;
        
        if (solarTimers[i].eventType == 2) {
          // Absolute Zeit: HH:MM:SS
          int colon1 = dataStr.indexOf(':');
          int colon2 = dataStr.indexOf(':', colon1 + 1);
          if (colon1 > 0 && colon2 > colon1) {
            solarTimers[i].absoluteHour = dataStr.substring(0, colon1).toInt();
            solarTimers[i].absoluteMinute = dataStr.substring(colon1 + 1, colon2).toInt();
            solarTimers[i].absoluteSecond = dataStr.substring(colon2 + 1).toInt();
            Serial.printf("💾 Zeit-Timer geladen: %02d:%02d:%02d -> R%d %s\n",
                          solarTimers[i].absoluteHour, solarTimers[i].absoluteMinute, solarTimers[i].absoluteSecond,
                          solarTimers[i].relayNum, solarTimers[i].action ? "ON" : "OFF");
          }
        } else {
          // Solar-Event mit deltaSeconds
          solarTimers[i].deltaSeconds = dataStr.toInt();
          String eventName = (solarTimers[i].eventType == 0) ? "Sonnenaufgang" : "Sonnenuntergang";
          int hours = abs(solarTimers[i].deltaSeconds) / 3600;
          int minutes = (abs(solarTimers[i].deltaSeconds) % 3600) / 60;
          int seconds = abs(solarTimers[i].deltaSeconds) % 60;
          Serial.printf("💾 Solar-Timer geladen: %s %c%02d:%02d:%02d -> R%d %s\n",
                        eventName.c_str(), solarTimers[i].deltaSeconds >= 0 ? '+' : '-',
                        hours, minutes, seconds, solarTimers[i].relayNum,
                        solarTimers[i].action ? "ON" : "OFF");
        }
      }
    }
  }
  
  // Standort und NTP aus Preferences laden
  locationLatitude = preferences.getDouble("location_lat", 52.520008);
  locationLongitude = preferences.getDouble("location_lon", 13.404954);
  ntpServer = preferences.getString("ntp_server", "pool.ntp.org");
  Serial.printf("💾 Standort geladen: %.6f°N, %.6f°E\n", locationLatitude, locationLongitude);
  Serial.println("💾 NTP-Server: " + ntpServer);
  
  // --- PCA9535 Relais Board Init ---
  Serial.println("🔌 Initialisiere PCA9535 Relais Board...");
  if (!pcaRel.begin(0x24)) {
    Serial.println("❌ FEHLER: PCA9535 @ 0x24 nicht gefunden!");
    Serial.println("   Bitte I²C-Verkabelung prüfen:");
    Serial.println("   - SDA → GPIO33");
    Serial.println("   - SCL → GPIO32");
    Serial.println("   - Adresse 0x24 (A2 gelötet, A0+A1 offen)");
  } else {
    Serial.println("✅ PCA9535 @ 0x24 gefunden (8 Relais: R16-R23)");
    
    // Alle Pins als Output konfigurieren und AUS schalten
    for (int i = 0; i < 8; i++) {
      pcaRel.pinMode(i, OUTPUT);
      pcaRel.digitalWrite(i, LOW);  // Relais AUS (invertierte Logik: LOW=AUS, HIGH=AN)
      relayState[i] = 0;
    }
    Serial.println("   Alle Relais initialisiert (AUS)");
  }
  
  // --- Networking Init ---
  initNetworking();
  
  // --- mDNS Init ---
  if (MDNS.begin(HOSTNAME)) {
    Serial.println("✅ mDNS gestartet: http://" + String(HOSTNAME) + ".local");
    MDNS.addService("http", "tcp", 80);
  }
  
  // --- OTA Init ---
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  
  ArduinoOTA.onStart([]() {
    String type = (ArduinoOTA.getCommand() == U_FLASH) ? "Sketch" : "Filesystem";
    Serial.println("🔄 OTA Update gestartet: " + type);
    digitalWrite(STATUS_LED_PIN, LOW);  // LED aus während OTA
  });
  
  ArduinoOTA.onEnd([]() {
    Serial.println("\n✅ OTA Update abgeschlossen");
  });
  
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
  });
  
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("❌ OTA Error[%u]: ", error);
    if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
    else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
    else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
    else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
    else if (error == OTA_END_ERROR) Serial.println("End Failed");
  });
  
  ArduinoOTA.begin();
  Serial.println("✅ OTA Update aktiviert");
  
  // --- NTP Init (Berlin) ---
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer.c_str());
  Serial.println("✅ NTP konfiguriert (" + ntpServer + ", GMT+1)");
  
  // --- Sound Player Init ---
  SoundSerial.begin(9600, SERIAL_8N1, SOUND_RX, SOUND_TX);
  delay(100);
  setPlayerVolume(15); // 0-30
  Serial.println("✅ DY-HV8F Sound Player initialisiert (GPIO14/15, 9600 Baud)");
  
#ifdef MQTT_ENABLED
  // --- MQTT Init ---
  mqttConfig.enabled = preferences.getBool("mqtt_enabled", false);
  mqttConfig.server = preferences.getString("mqtt_server", MQTT_SERVER);
  mqttConfig.port = preferences.getInt("mqtt_port", MQTT_PORT);
  mqttConfig.user = preferences.getString("mqtt_user", MQTT_USER);
  mqttConfig.password = preferences.getString("mqtt_pass", MQTT_PASSWORD);
  
  if (mqttConfig.enabled) {
    mqttClient.setServer(mqttConfig.server.c_str(), mqttConfig.port);
    mqttClient.setCallback(mqttCallback);
    Serial.println("✅ MQTT konfiguriert: " + mqttConfig.server + ":" + String(mqttConfig.port));
  }
#endif
  
  // --- Webserver Routen ---
  server.on("/", handleRoot);
  server.on("/home", handleHome);
  server.on("/toggle", handleToggle);
  server.on("/info", handleInfo);
  server.on("/time", handleTime);
  server.on("/savetime", handleSaveTime);
  server.on("/savelocation", handleSaveLocation);
  server.on("/deletetime", handleDeleteTime);
  server.on("/http", handleHTTP);
  server.on("/sound", handleSound);
  server.on("/playsound", handlePlaySound);
  server.on("/savename", handleSaveName);
  server.on("/savehttp", handleSaveHTTP);
  server.on("/savehttpsound", handleSaveHTTPSound);
  server.on("/deletehttp", handleDeleteHTTP);
  server.on("/deletehttpsound", handleDeleteHTTPSound);
  server.on("/restart", handleRestart);
  server.on("/update", HTTP_GET, handleUpdate);
  server.on("/update", HTTP_POST, [](){
      server.sendHeader("Connection", "close");
      if (Update.hasError()) server.send(500, "text/plain", "Update failed");
      else server.send(200, "text/plain", "Update successful; rebooting...");
      delay(100);
      if (!Update.hasError()) ESP.restart();
    },
    handleUpdateUpload
  );
  
  // AC Dimmer Routen
  server.on("/kronleuchter", handleACDimmer);
  server.on("/savespecial", handleSaveSpecial);
  server.on("/saveaussen", handleSaveAussen);
  
#ifdef MQTT_ENABLED
  server.on("/mqtt", handleMQTT);
  server.on("/savemqtt", handleSaveMQTT);
#endif

  // Dynamische HTTP-Trigger-Routen registrieren
  for (int i = 0; i < MAX_HTTP_TRIGGERS; i++) {
    if (httpTriggers[i].active) {
      String route = "/trigger/" + httpTriggers[i].endpoint;
      server.on(route, HTTP_GET, handleTrigger);
      Serial.println("🌐 Route registriert: " + route);
    }
  }
  
  // Dynamische Sound-Trigger-Routen registrieren
  for (int i = 0; i < MAX_SOUND_TRIGGERS; i++) {
    if (soundTriggers[i].active) {
      String route = "/triggersound/" + soundTriggers[i].endpoint;
      server.on(route, HTTP_GET, handleTriggerSound);
      Serial.println("🌐 Sound-Route registriert: " + route);
    }
  }
  
  server.begin();
  Serial.println("✅ Webserver gestartet auf Port 80");
  
  Serial.println("\n╔══════════════════════════════════════════════════════════╗");
  Serial.println("║                  🚀 SYSTEM BEREIT! 🚀                    ║");
  Serial.println("╚══════════════════════════════════════════════════════════╝\n");
  
  digitalWrite(STATUS_LED_PIN, LOW);  // LED aus nach erfolgreichem Boot
}

// ======================================================
// Update Web UI + Upload Handler
// ======================================================
void handleUpdate() {
  String html = getHTMLHeader("update");
  html += "<h3>Firmware Update</h3>";
  html += "<div class='card'>";
  html += "<p>Wähle eine .bin Datei (kompatibel mit diesem Board) und gib das OTA-Passwort ein.</p>";
  html += "<form method='POST' action='/update' enctype='multipart/form-data' id='upform'>";
  html += "<input type='file' name='update' accept='.bin'><br><br>";
  html += "<label>Password:</label><input type='password' name='password'><br><br>";
  html += "<button type='button' class='btn' onclick='uploadFirmware()'>Upload & Flash</button>";
  html += "</form>";
  html += "<div id='status'></div>";
  html += "<script>";
  html += "function uploadFirmware(){ var form = document.getElementById('upform'); var data = new FormData(form); var xhr = new XMLHttpRequest(); xhr.open('POST','/update',true); xhr.upload.onprogress = function(e){ if(e.lengthComputable){ document.getElementById('status').innerText = 'Upload: ' + Math.round((e.loaded/e.total)*100) + '%'; } }; xhr.onload = function(){ document.getElementById('status').innerText = 'Server: ' + xhr.responseText; }; xhr.send(data); }";
  html += "</script>";
  html += "</div>";
  html += getHTMLFooter();
  server.send(200, "text/html", html);
}

void handleUpdateUpload() {
  HTTPUpload& upload = server.upload();
  static bool authorized = false;
  if (upload.status == UPLOAD_FILE_START) {
    String filename = upload.filename;
    Serial.printf("Update: Start %s\n", filename.c_str());
    String pw = server.arg("password");
    if (pw != String(OTA_PASSWORD)) {
      Serial.println("❌ Update: Auth failed");
      authorized = false;
      return;
    }
    authorized = true;
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
      Update.printError(Serial);
    } else {
      Serial.println("⏳ Update: Begin");
    }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (!authorized) return;
    if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
      Update.printError(Serial);
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (!authorized) return;
    if (Update.end(true)) {
      Serial.printf("✅ Update: Erfolgreich (%u bytes)\n", upload.totalSize);
    } else {
      Update.printError(Serial);
    }
    authorized = false;
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    Serial.println("⚠️ Update: Aborted");
    Update.end();
    authorized = false;
  }
}

// ======================================================
// SOLAR TIMER FUNKTIONEN
// ======================================================
void calculateSunTimes() {
  time_t now;
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.println("⚠️ Konnte Zeit nicht abrufen für Sonnenberechnung");
    return;
  }
  
  int currentDay = timeinfo.tm_mday;
  
  // Nur einmal pro Tag berechnen
  if (currentDay == lastCalculatedDay && todaySunTimes.valid) {
    return;
  }
  
  int year = timeinfo.tm_year + 1900;
  int month = timeinfo.tm_mon + 1;
  int day = timeinfo.tm_mday;
  
  // Sonnenauf- und -untergang berechnen (mit konfigurierbarem Standort)
  double transit, sunrise, sunset;
  calcSunriseSunset(year, month, day, locationLatitude, locationLongitude, transit, sunrise, sunset);
  
  // In Stunden und Minuten umwandeln (Solar Calculator liefert Dezimalstunden UTC)
  double sunriseLocal = sunrise + UTC_OFFSET;
  double sunsetLocal = sunset + UTC_OFFSET;
  
  // Overflow-Korrektur
  if (sunriseLocal >= 24.0) sunriseLocal -= 24.0;
  if (sunriseLocal < 0.0) sunriseLocal += 24.0;
  if (sunsetLocal >= 24.0) sunsetLocal -= 24.0;
  if (sunsetLocal < 0.0) sunsetLocal += 24.0;
  
  todaySunTimes.sunriseHour = (int)sunriseLocal;
  todaySunTimes.sunriseMinute = (int)((sunriseLocal - todaySunTimes.sunriseHour) * 60);
  todaySunTimes.sunsetHour = (int)sunsetLocal;
  todaySunTimes.sunsetMinute = (int)((sunsetLocal - todaySunTimes.sunsetHour) * 60);
  todaySunTimes.valid = true;
  lastCalculatedDay = currentDay;
  
  Serial.printf("☀️ Sonnenzeiten heute: Aufgang %02d:%02d, Untergang %02d:%02d\n",
                todaySunTimes.sunriseHour, todaySunTimes.sunriseMinute,
                todaySunTimes.sunsetHour, todaySunTimes.sunsetMinute);
}

void checkSolarTimers() {
  time_t now;
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) return;
  
  int currentHour = timeinfo.tm_hour;
  int currentMinute = timeinfo.tm_min;
  int currentSecond = timeinfo.tm_sec;
  int currentTotalSeconds = currentHour * 3600 + currentMinute * 60 + currentSecond;
  int currentDay = timeinfo.tm_mday;
  
  // Reset triggered-Flags bei neuem Tag
  static int lastCheckedDay = -1;
  if (currentDay != lastCheckedDay) {
    for (int i = 0; i < MAX_SOLAR_TIMERS; i++) {
      solarTimers[i].triggered = false;
    }
    lastCheckedDay = currentDay;
    todaySunTimes.valid = false; // Neu berechnen
  }
  
  // Timer prüfen
  for (int i = 0; i < MAX_SOLAR_TIMERS; i++) {
    if (!solarTimers[i].active || solarTimers[i].triggered) continue;
    
    int targetTotalSeconds;
    
    if (solarTimers[i].eventType == 2) {
      // Absolute Zeit
      targetTotalSeconds = solarTimers[i].absoluteHour * 3600 + 
                          solarTimers[i].absoluteMinute * 60 + 
                          solarTimers[i].absoluteSecond;
    } else {
      // Solar-Event
      if (!todaySunTimes.valid) continue;
      
      // Basis-Zeit ermitteln
      int targetHour, targetMinute;
      if (solarTimers[i].eventType == 0) {
        // Sonnenaufgang
        targetHour = todaySunTimes.sunriseHour;
        targetMinute = todaySunTimes.sunriseMinute;
      } else {
        // Sonnenuntergang
        targetHour = todaySunTimes.sunsetHour;
        targetMinute = todaySunTimes.sunsetMinute;
      }
      
      // Basis in Sekunden + Delta
      targetTotalSeconds = targetHour * 3600 + targetMinute * 60 + solarTimers[i].deltaSeconds;
      
      // Overflow/Underflow behandeln
      if (targetTotalSeconds < 0) targetTotalSeconds += 86400;
      if (targetTotalSeconds >= 86400) targetTotalSeconds -= 86400;
    }
    
    // Prüfen ob es Zeit ist (±5 Sekunden Toleranz)
    if (abs(currentTotalSeconds - targetTotalSeconds) <= 5) {
      // Timer auslösen
      int relayIdx = solarTimers[i].relayNum - 16;
      if (relayIdx >= 0 && relayIdx < 8) {
        setRelay(relayIdx, solarTimers[i].action);
        solarTimers[i].triggered = true;
        
        if (solarTimers[i].eventType == 2) {
          Serial.printf("⏰ Zeit-Timer ausgelöst: %02d:%02d:%02d -> R%d %s\n",
                        solarTimers[i].absoluteHour, solarTimers[i].absoluteMinute, solarTimers[i].absoluteSecond,
                        solarTimers[i].relayNum, solarTimers[i].action ? "ON" : "OFF");
        } else {
          String eventName = (solarTimers[i].eventType == 0) ? "Sonnenaufgang" : "Sonnenuntergang";
          int hours = abs(solarTimers[i].deltaSeconds) / 3600;
          int minutes = (abs(solarTimers[i].deltaSeconds) % 3600) / 60;
          int seconds = abs(solarTimers[i].deltaSeconds) % 60;
          Serial.printf("🌅 Solar-Timer ausgelöst: %s %c%02d:%02d:%02d -> R%d %s\n",
                        eventName.c_str(), solarTimers[i].deltaSeconds >= 0 ? '+' : '-',
                        hours, minutes, seconds, solarTimers[i].relayNum,
                        solarTimers[i].action ? "ON" : "OFF");
        }
      }
    }
  }
}

// ======================================================
// LOOP
// ======================================================
void loop() {
  ArduinoOTA.handle();
  server.handleClient();
  
#ifdef MQTT_ENABLED
  if (mqttConfig.enabled) {
    if (!mqttClient.connected()) {
      reconnectMQTT();
    }
    mqttClient.loop();
  }
#endif

  // HTTP-Trigger Timer prüfen
  if (activeTimer.active) {
    if (millis() - activeTimer.startTime >= activeTimer.duration) {
      // Relais ausschalten
      setRelay(activeTimer.relayIdx, false);
      Serial.println("⏱️ Timer abgelaufen: R" + String(activeTimer.relayIdx + 16) + " ausgeschaltet");
      activeTimer.active = false;
    }
  }
  
  // Solar-Timer prüfen (alle 60 Sekunden)
  static unsigned long lastSolarCheck = 0;
  if (millis() - lastSolarCheck >= 60000) {
    calculateSunTimes();
    checkSolarTimers();
    // Aussenlampe Update ebenfalls einmal pro Minute
    updateAussenlampe();
    lastSolarCheck = millis();
  }
  
  delay(10);
}

// ======================================================
// DY-HV8F SOUND MODULE FUNKTIONEN (Direct UART)
// ======================================================
// Basierend auf gemini2.py - Funktionierende UART-Befehle

void sendDYCommand(uint8_t* cmd, size_t len) {
  if (!SoundSerial) return;
  SoundSerial.write(cmd, len);
  
  // Debug-Ausgabe
  Serial.print("🔊 DY-HV8F → ");
  for (size_t i = 0; i < len; i++) {
    Serial.printf("0x%02X ", cmd[i]);
  }
  Serial.println();
}

void playTrackByIndex(uint16_t track) {
  // Befehl 0x07: Play Track by Index
  // Format: 0xAA 0x07 0x02 [HIGH_BYTE] [LOW_BYTE] [CHECKSUM]
  uint8_t high_byte = (track >> 8) & 0xFF;
  uint8_t low_byte = track & 0xFF;
  uint8_t cmd[6] = {0xAA, 0x07, 0x02, high_byte, low_byte, 0x00};
  
  // Checksumme berechnen
  uint8_t checksum = 0;
  for (int i = 0; i < 5; i++) {
    checksum += cmd[i];
  }
  cmd[5] = checksum & 0xFF;
  
  sendDYCommand(cmd, 6);
}

void setPlayerVolume(uint8_t volume) {
  // Befehl 0x13: Set Volume (0-30)
  // Format: 0xAA 0x13 0x01 [VOLUME] [CHECKSUM]
  if (volume > 30) volume = 30;
  
  uint8_t cmd[5] = {0xAA, 0x13, 0x01, volume, 0x00};
  
  // Checksumme berechnen
  uint8_t checksum = 0xAA + 0x13 + 0x01 + volume;
  cmd[4] = checksum & 0xFF;
  
  sendDYCommand(cmd, 5);
}

void pausePlayer() {
  // Befehl 0x03: Pause
  // Format: 0xAA 0x03 0x00 0xAD
  uint8_t cmd[4] = {0xAA, 0x03, 0x00, 0xAD};
  sendDYCommand(cmd, 4);
}

void stopPlayer() {
  // Befehl 0x04: Stop
  // Format: 0xAA 0x04 0x00 0xAE
  uint8_t cmd[4] = {0xAA, 0x04, 0x00, 0xAE};
  sendDYCommand(cmd, 4);
}

void nextTrack() {
  // Befehl 0x06: Next Track
  // Format: 0xAA 0x06 0x00 0xB0
  uint8_t cmd[4] = {0xAA, 0x06, 0x00, 0xB0};
  sendDYCommand(cmd, 4);
}

void previousTrack() {
  // Befehl 0x05: Previous Track
  // Format: 0xAA 0x05 0x00 0xAF
  uint8_t cmd[4] = {0xAA, 0x05, 0x00, 0xAF};
  sendDYCommand(cmd, 4);
}

// ======================================================
// RELAIS FUNKTIONEN
// ======================================================
void setRelay(int index, bool state) {
  if (index < 0 || index >= 8) return;
  
  pcaRel.digitalWrite(index, state ? HIGH : LOW);
  relayState[index] = state ? 1 : 0;
  
  Serial.println((state ? "✅ AN  " : "❌ AUS ") + relayNames[index] + " (R" + String(index + 16) + ")");
  
#ifdef MQTT_ENABLED
  publishRelayState(index);
#endif
}

void toggleRelay(int index) {
  if (index < 0 || index >= 8) return;
  setRelay(index, !relayState[index]);
}

// ======================================================
// WEB HANDLER FUNKTIONEN
// ======================================================

// ===== Gemeinsame HTML-Header-Funktion (Tasmota Dark Style) =====
String getHTMLHeader(String activeTab) {
  String html = "<html><head>";
  html += "<meta charset='UTF-8'>";
  html += "<title>WT32_EG</title>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<style>";
  // Tasmota Dark Mode Style
  html += "body{font-family:Verdana,Arial,sans-serif;margin:0;padding:0;background:#1a1a1a;color:#eee;font-size:12px;}";
  html += ".container{max-width:600px;margin:0 auto;background:#252525;overflow:hidden;}";
  html += "h2{color:#eee;text-align:center;padding:12px 10px;font-size:16px;margin:0;background:#1fa3ec;font-weight:normal;}";
  html += "h3{color:#eee;margin:12px 8px 8px 8px;border-left:2px solid #1fa3ec;padding-left:8px;font-size:14px;font-weight:normal;}";
  
  // Tab-Navigation (Tasmota-Style)
  html += ".tabs{display:flex;background:#1a1a1a;margin:0;padding:0;list-style:none;border-bottom:1px solid #333;}";
  html += ".tab{flex:1;text-align:center;padding:10px 5px;cursor:pointer;background:#1a1a1a;border:none;font-size:12px;color:#aaa;text-decoration:none;display:block;transition:background 0.2s;}";
  html += ".tab:hover{background:#333;}";
  html += ".tab.active{background:#1fa3ec;color:#fff;}";
  
  // Content Area
  html += ".content{padding:8px;}";
  
  // Button Styles (Tasmota-ähnlich)
  html += ".btn{padding:6px 10px;margin:2px;border:1px solid #333;border-radius:3px;cursor:pointer;font-size:12px;transition:all 0.2s;min-width:200px;display:inline-block;text-align:center;text-decoration:none;background:#444;color:#eee;}";
  html += ".btn:hover{background:#555;}";
  html += ".btn:active{transform:scale(0.98);}";
  html += ".btn-on{background:#47c266;color:#fff;border-color:#47c266;}";
  html += ".btn-on:hover{background:#5cd67a;}";
  html += ".btn-off{background:#d43535;color:#fff;border-color:#d43535;}";
  html += ".btn-off:hover{background:#e84848;}";
  
  // Layout Styles
  html += ".grid{display:grid;grid-template-columns:1fr;gap:8px;margin:8px 0;}";
  html += ".btn-grid{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin:8px 0;}";
  html += ".card{background:#2a2a2a;padding:8px;border-radius:3px;border:1px solid #333;margin:8px 0;}";
  
  // Table Styles
  html += "table{border-collapse:collapse;width:100%;margin:8px 0;font-size:11px;}";
  html += "td,th{border:1px solid #333;padding:4px;text-align:left;}";
  html += "th{background:#1a1a1a;font-weight:bold;color:#999;}";
  html += "td{background:#2a2a2a;}";
  
  // Labels
  html += "label{color:#aaa;font-size:12px;}";
  html += "label b{color:#eee;}";
  html += "</style>";
  
  // JavaScript für AJAX-Requests ohne Seiten-Reload
  html += "<script>";
  html += "function toggleRelay(r,btnElement){";
  html += "console.log('Toggle relay '+r);";
  // OPTIMISTIC UI: Button sofort umschalten für schnelles Feedback
  html += "var btn=btnElement;";
  html += "var wasOn=btn.classList.contains('btn-on');";
  html += "btn.classList.remove('btn-on','btn-off');";
  html += "btn.classList.add(wasOn?'btn-off':'btn-on');";
  // Text aktualisieren
  html += "var parts=btn.innerHTML.split(':');";
  html += "if(parts.length>1){";
  html += "btn.innerHTML=parts[0]+': '+(wasOn?'AUS':'EIN');";
  html += "}";
  // Request zum Server
  html += "fetch('/toggle?relay='+r)";
  html += ".then(response=>response.text())";
  html += ".then(data=>console.log('Toggle OK'))";
  html += ".catch(err=>location.reload());";  // Bei Fehler Seite neu laden
  html += "}";
  html += "</script>";
  html += "</head><body>";
  
  // Container & Header
  html += "<div class='container'>";
  html += "<h2>🏠 WT32_EG</h2>";
  
  // Tab-Navigation
  html += "<div class='tabs'>";
  html += "<a href='/home' class='tab ";
  html += (activeTab == "home" ? "active" : "");
  html += "'>🏠 Home</a>";
  html += "<a href='/info' class='tab ";
  html += (activeTab == "info" ? "active" : "");
  html += "'>ℹ️ Info</a>";
  html += "<a href='/time' class='tab ";
  html += (activeTab == "time" ? "active" : "");
  html += "'>⏰ Time</a>";
  html += "<a href='/http' class='tab ";
  html += (activeTab == "http" ? "active" : "");
  html += "'>🌐 HTTP</a>";
  html += "<a href='/sound' class='tab ";
  html += (activeTab == "sound" ? "active" : "");
  html += "'>🔊 Sound</a>";
  html += "<a href='/update' class='tab ";
  html += (activeTab == "update" ? "active" : "");
  html += "'>🔁 Update</a>";
#ifdef MQTT_ENABLED
  html += "<a href='/mqtt' class='tab ";
  html += (activeTab == "mqtt" ? "active" : "");
  html += "'>📡 MQTT</a>";
#endif
  html += "</div>";
  
  html += "<div class='content'>";
  return html;
}

String getHTMLFooter() {
  String html = "</div>"; // content
  html += "</div>"; // container
  html += "</body></html>";
  return html;
}

void handleRoot() {
  // Standardmäßig zur Home-Seite weiterleiten
  server.sendHeader("Location", "/home");
  server.send(303);
}

void handleHome() {
  String html = getHTMLHeader("home");
  
  // System Info Card
  html += "<div class='card' style='background:#1a1a1a;border:1px solid #1fa3ec;margin-bottom:12px;'>";
  html += "<table style='margin:0;'>";
  html += "<tr><td><b>Device:</b></td><td>WT32_EG</td></tr>";
  html += "<tr><td><b>IP:</b></td><td>" + ETH.localIP().toString() + "</td></tr>";
  html += "<tr><td><b>MAC:</b></td><td>" + ETH.macAddress() + "</td></tr>";
  html += "</table>";
  html += "</div>";
  
  // Lampen & Relais - alle R16-R23 in 2-spaltigem Grid
  html += "<h3>💡 Relais Steuerung (R16-R23)</h3>";
  html += "<div class='card'>";
  html += "<div class='btn-grid'>";
  
  // R16-R23 alle in einer Schleife
  for (int i = 0; i < 8; i++) {
    int relayNum = i + 16;
    String relaisClass = relayState[i] ? "btn-on" : "btn-off";
    String relaisNumStr = "R" + String(relayNum);
    String icon = "🔌";
    String relaisStatus = relayState[i] ? ": EIN" : ": AUS";
    
    html += "<button id='relay-" + String(i) + "' onclick='toggleRelay(" + String(i) + ",this)' class='btn " + relaisClass + "'>";
    html += icon + " " + String(relayNames[i]) + " (" + relaisNumStr + ")" + relaisStatus;
    html += "</button>";
  }
  
  html += "</div>"; // btn-grid
  html += "</div>"; // card
  
  // AC Dimmer UI
  html += "<h3>💡 " + acDimmerName + " (GPIO2 - YYAC-3S)</h3>";
  html += "<div class='card'>";
  int acPercent = (acDimmerBrightness * 100) / 255;
  html += "<div style='margin:20px 0;'>";
  html += "<label for='acSlider'>Helligkeit: <b id='acBrightnessVal'>" + String(acPercent) + "%</b></label><br>";
  html += "<input type='range' id='acSlider' min='0' max='100' value='" + String(acPercent) + "' ";
  html += "style='width:100%; max-width:300px;' oninput='updateACDimmer(this.value)'><br>";
  html += "<span style='font-size:12px;'>0%</span>";
  html += "<span style='float:right;font-size:12px;'>100%</span>";
  html += "</div>";
  html += "</div>";
  
  html += "<script>";
  html += "function updateACDimmer(value) {";
  html += "  document.getElementById('acBrightnessVal').textContent = value + '%';";
  html += "  fetch('/kronleuchter?brightness=' + value);";
  html += "}";
  html += "</script>";
  
  html += getHTMLFooter();
  server.send(200, "text/html; charset=UTF-8", html);
}

void handleToggle() {
  if (server.hasArg("relay")) {
    int relayIdx = server.arg("relay").toInt();
    toggleRelay(relayIdx);
  }
  server.send(200, "text/plain", "OK");
}

void handleInfo() {
  String html = getHTMLHeader("info");
  
  // Netzwerk-Informationen
  html += "<h3>🌐 Netzwerk</h3>";
  html += "<div class='card'>";
  html += "<table>";
  html += "<tr><td><b>IP-Adresse:</b></td><td>" + ETH.localIP().toString() + "</td></tr>";
  html += "<tr><td><b>MAC-Adresse:</b></td><td>" + ETH.macAddress() + "</td></tr>";
  html += "<tr><td><b>Hostname:</b></td><td>" + String(HOSTNAME) + "</td></tr>";
  html += "<tr><td><b>Link Speed:</b></td><td>" + String(ETH.linkSpeed()) + " Mbps</td></tr>";
  html += "<tr><td><b>Full Duplex:</b></td><td>" + String(ETH.fullDuplex() ? "Ja" : "Nein") + "</td></tr>";
  html += "</table>";
  html += "</div>";
  
  // System-Informationen
  html += "<h3>💾 System</h3>";
  html += "<div class='card'>";
  html += "<table>";
  html += "<tr><td><b>Chip Model:</b></td><td>" + String(ESP.getChipModel()) + "</td></tr>";
  html += "<tr><td><b>CPU Frequenz:</b></td><td>" + String(ESP.getCpuFreqMHz()) + " MHz</td></tr>";
  html += "<tr><td><b>Free Heap:</b></td><td>" + String(ESP.getFreeHeap()) + " Bytes</td></tr>";
  html += "<tr><td><b>Flash Size:</b></td><td>" + String(ESP.getFlashChipSize() / 1024 / 1024) + " MB</td></tr>";
  html += "<tr><td><b>Sketch Size:</b></td><td>" + String(ESP.getSketchSize() / 1024) + " KB</td></tr>";
  html += "<tr><td><b>Free Sketch:</b></td><td>" + String(ESP.getFreeSketchSpace() / 1024) + " KB</td></tr>";
  html += "</table>";
  html += "</div>";
  
  // Repository Info
  html += "<h3>📦 Repository</h3>";
  html += "<div class='card'>";
  html += "<p><a href='https://github.com/heimbastler/WT32_EG.git' target='_blank' style='color:#1fa3ec;'>github.com/heimbastler/WT32_EG</a></p>";
  html += "</div>";
  
  // Neustart Button
  html += "<h3>🔄 System</h3>";
  html += "<div class='card' style='text-align:center;'>";
  html += "<button onclick='if(confirm(\"ESP32 wirklich neu starten?\")) location.href=\"/restart\"' class='btn btn-off' style='min-width:200px;padding:12px;'>ESP32 neu starten</button>";
  html += "</div>";
  
  // Relais Status
  html += "<h3>🔌 Relais Status</h3>";
  html += "<div class='card'>";
  html += "<table>";
  html += "<tr><th>Relais</th><th>Name</th><th>Status</th></tr>";
  for (int i = 0; i < 8; i++) {
    String status = relayState[i] ? "✅ AN" : "❌ AUS";
    String color = relayState[i] ? "#47c266" : "#d43535";
    html += "<tr>";
    html += "<td><b>R" + String(i + 16) + "</b></td>";
    html += "<td>" + relayNames[i] + "</td>";
    html += "<td style='color:" + color + ";font-weight:bold;'>" + status + "</td>";
    html += "</tr>";
  }
  html += "</table>";
  html += "</div>";
  
  // AC Dimmer Konfiguration
  html += "<h3>⚡ AC Dimmer Konfiguration</h3>";
  html += "<div class='card'>";
  html += "<div style='margin:10px 0;padding:5px;'>";
  html += "<div style='display:flex;align-items:center;gap:10px;margin-bottom:8px;'>";
  html += "<label style='min-width:120px;font-weight:bold;color:#4caf50;'>💡 AC Dimmer:</label>";
  html += "<input type='text' id='acDimmerNameInput' value='" + acDimmerName + "' ";
  html += "style='flex:1;padding:6px;background:#1a1a1a;border:1px solid #333;color:#eee;border-radius:3px;font-size:12px;' ";
  html += "maxlength='30'>";
  html += "</div>";
  html += "<div style='display:flex;align-items:center;gap:15px;margin-bottom:8px;'>";
  html += "<div style='display:flex;align-items:center;gap:5px;'>";
  String acChecked = acDimmerHAEnabled ? " checked" : "";
  html += "<input type='checkbox' id='acDimmerHAEnabledInput'" + acChecked + " ";
  html += "style='width:18px;height:18px;cursor:pointer;'>";
  html += "<label for='acDimmerHAEnabledInput' style='font-size:11px;color:#aaa;cursor:pointer;'>In Home Assistant anzeigen</label>";
  html += "</div>";
  html += "</div>";
  html += "<div style='text-align:right;'>";
  html += "<button onclick='saveACDimmerConfig()' class='btn btn-on' style='min-width:100px;font-size:12px;padding:6px 15px;'>💾 Speichern</button>";
  html += "</div>";
  html += "</div>";
  html += "</div>";
  
  html += "<script>";
  html += "function saveACDimmerConfig() {";
  html += "  var name = document.getElementById('acDimmerNameInput').value.trim();";
  html += "  var enabled = document.getElementById('acDimmerHAEnabledInput').checked ? '1' : '0';";
  html += "  if (name === '') {";
  html += "    alert('Name darf nicht leer sein!');";
  html += "    return;";
  html += "  }";
  html += "  fetch('/savespecial?device=2&name=' + encodeURIComponent(name) + '&enabled=' + enabled)";
  html += "  .then(response => response.json())";
  html += "  .then(data => {";
  html += "    if (data.success) {";
  html += "      alert('✅ Konfiguration gespeichert\\n\\nName: ' + name + '\\nHA: ' + (enabled === '1' ? 'Ja' : 'Nein'));";
  html += "      location.reload();";
  html += "    } else {";
  html += "      alert('❌ Fehler beim Speichern: ' + (data.error || 'unbekannt'));";
  html += "    }";
  html += "  })";
  html += "  .catch(error => alert('❌ Fehler: ' + error));";
  html += "}";
  html += "</script>";
  
  html += getHTMLFooter();
  server.send(200, "text/html; charset=UTF-8", html);
}

void handleSaveName() {
  if (server.hasArg("relay") && server.hasArg("name")) {
    int relayIdx = server.arg("relay").toInt();
    String newName = server.arg("name");
    
    if (relayIdx >= 0 && relayIdx < 8 && newName.length() > 0) {
      relayNames[relayIdx] = newName;
      String key = "relay_" + String(relayIdx + 16);
      preferences.putString(key.c_str(), newName);
      server.send(200, "text/plain", "Gespeichert");
      return;
    }
  }
  server.send(400, "text/plain", "Fehler");
}
void handleTime() {
  String html = getHTMLHeader("time");
  
  html += "<h3>⏰ Zeitsteuerung (Solar-Timer)</h3>";
  html += "<div class='card'>";
  html += "<p style='color:#1fa3ec;'><b>ℹ️ Info:</b> Steuere Relais basierend auf Sonnenauf-/untergang mit Zeitversatz.</p>";
  html += "<p style='font-size:0.9em;color:#aaa;'><b>Standort:</b> Berlin (52.52°N, 13.40°E) • <b>NTP:</b> " + String(ntpServer) + "</p>";
  
  // Aktuelle Zeit anzeigen
  time_t now;
  struct tm timeinfo;
  if (getLocalTime(&timeinfo)) {
    char timeStr[64];
    strftime(timeStr, sizeof(timeStr), "%d.%m.%Y %H:%M:%S", &timeinfo);
    html += "<p style='font-size:0.9em;'><b>Aktuelle Zeit:</b> " + String(timeStr) + "</p>";
  } else {
    html += "<p style='color:#d43535;'><b>⚠️ Zeit nicht synchronisiert!</b> Warte auf NTP...</p>";
  }
  
  // Sonnenzeiten anzeigen
  if (todaySunTimes.valid) {
    char sunStr[128];
    sprintf(sunStr, "<b>☀️ Heute:</b> Aufgang %02d:%02d Uhr, Untergang %02d:%02d Uhr",
            todaySunTimes.sunriseHour, todaySunTimes.sunriseMinute,
            todaySunTimes.sunsetHour, todaySunTimes.sunsetMinute);
    html += "<p style='font-size:0.9em;'>" + String(sunStr) + "</p>";
  }
  html += "</div>";
  
  // Formular zum Hinzufügen neuer Solar-Timer
  html += "<h4>➕ Neuen Solar-Timer erstellen</h4>";
  html += "<div class='card'>";
  html += "<form id='timeForm'>";
  html += "<table style='width:100%;'>";
  html += "<tr>";
  html += "<td style='width:30%;'><b>Event:</b></td>";
  html += "<td><select id='event' name='event' onchange='toggleTimeFields()' style='width:100%;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;'>";
  html += "<option value='0'>Sonnenaufgang</option>";
  html += "<option value='1'>Sonnenuntergang</option>";
  html += "<option value='2'>Zeit</option>";
  html += "</select></td>";
  html += "</tr>";
  
  // Zeitversatz für Solar-Events (HH:MM:SS)
  html += "<tr id='deltaRow'>";
  html += "<td><b>Zeitversatz:</b></td>";
  html += "<td>";
  html += "<select id='deltaSign' style='width:50px;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;'>";
  html += "<option value='+'>+</option>";
  html += "<option value='-'>-</option>";
  html += "</select> ";
  html += "<input type='number' id='deltaHH' min='0' max='2' value='0' style='width:50px;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;'>:";
  html += "<input type='number' id='deltaMM' min='0' max='59' value='0' style='width:50px;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;'>:";
  html += "<input type='number' id='deltaSS' min='0' max='59' value='0' style='width:50px;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;'>";
  html += "</td>";
  html += "</tr>";
  html += "<tr id='deltaInfo'><td colspan='2' style='padding:5px;font-size:0.85em;color:#888;'>Negativ = früher, Positiv = später (max. ±02:59:59)</td></tr>";
  
  // Absolute Zeit für Zeit-Event
  html += "<tr id='timeRow' style='display:none;'>";
  html += "<td><b>Uhrzeit:</b></td>";
  html += "<td>";
  html += "<input type='number' id='timeHH' min='0' max='23' value='12' style='width:50px;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;'>:";
  html += "<input type='number' id='timeMM' min='0' max='59' value='0' style='width:50px;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;'>:";
  html += "<input type='number' id='timeSS' min='0' max='59' value='0' style='width:50px;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;'>";
  html += "</td>";
  html += "</tr>";
  html += "<tr id='timeInfo' style='display:none;'><td colspan='2' style='padding:5px;font-size:0.85em;color:#888;'>Format: HH:MM:SS (00:00:00 - 23:59:59)</td></tr>";
  
  html += "<tr>";
  html += "<td><b>Relais:</b></td>";
  html += "<td><select id='relay' name='relay' style='width:100%;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;'>";
  for (int i = 0; i < 8; i++) {
    html += "<option value='" + String(i + 16) + "'>R" + String(i + 16) + " - " + relayNames[i] + "</option>";
  }
  html += "</select></td>";
  html += "</tr>";
  html += "<tr>";
  html += "<td><b>Aktion:</b></td>";
  html += "<td><select id='action' name='action' style='width:100%;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;'>";
  html += "<option value='1'>Einschalten (ON)</option>";
  html += "<option value='0'>Ausschalten (OFF)</option>";
  html += "</select></td>";
  html += "</tr>";
  html += "<tr>";
  html += "<td colspan='2' style='text-align:center;padding-top:15px;'>";
  html += "<button type='submit' class='btn btn-on' style='padding:10px 30px;'>Speichern</button>";
  html += "</td>";
  html += "</tr>";
  html += "</table>";
  html += "</form>";
  html += "</div>";
  
  // Standort-Konfiguration
  html += "<h4>📍 Standort & NTP</h4>";
  html += "<div class='card'>";
  html += "<form id='locationForm'>";
  html += "<table style='width:100%;'>";
  html += "<tr>";
  html += "<td style='width:30%;'><b>Breitengrad:</b></td>";
  String latStr = String(locationLatitude, 6);
  html += "<td><input type='number' id='lat' name='lat' step='0.000001' value='" + latStr + "' style='width:100%;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;'></td>";
  html += "</tr>";
  html += "<tr>";
  html += "<td><b>Längengrad:</b></td>";
  String lonStr = String(locationLongitude, 6);
  html += "<td><input type='number' id='lon' name='lon' step='0.000001' value='" + lonStr + "' style='width:100%;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;'></td>";
  html += "</tr>";
  html += "<tr>";
  html += "<td><b>NTP-Server:</b></td>";
  html += "<td><input type='text' id='ntp' name='ntp' value='" + ntpServer + "' style='width:100%;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;'></td>";
  html += "</tr>";
  html += "<tr><td colspan='2' style='padding:5px;font-size:0.85em;color:#888;'>z.B. pool.ntp.org, time.google.com, de.pool.ntp.org</td></tr>";
  html += "<tr>";
  html += "<td colspan='2' style='text-align:center;padding-top:10px;'>";
  html += "<button type='submit' class='btn btn-on' style='padding:8px 25px;'>Speichern</button>";
  html += "</td>";
  html += "</tr>";
  html += "</table>";
  html += "</form>";
  html += "</div>";
  
  // Aussenlampe (YYAC-3S) - Dusk/Dawn Abschnitt
  html += "<h4>### Aussenlampe Strasse (GPIO2 - YYAC-3S)</h4>";
  html += "<div class='card'>";
  html += "<form id='aussenForm'>";
  String aChecked = aussenAutoEnabled ? " checked" : "";
  html += "<div style='display:flex;gap:8px;align-items:center;margin-bottom:8px;'>";
  html += "<label style='min-width:120px;font-weight:bold;color:#4caf50;'>Auto aktiv:</label>";
  html += "<input type='checkbox' id='aussenEnabled'" + aChecked + ">";
  html += "</div>";
  html += "<div style='display:flex;gap:8px;align-items:center;margin-bottom:8px;'>";
  html += "<label style='min-width:120px;'>Min %:</label><input type='number' id='aussenMin' min='0' max='100' value='" + String(aussenMinPercent) + "' style='width:80px;'>";
  html += "<label style='min-width:80px;'>Max %:</label><input type='number' id='aussenMax' min='0' max='100' value='" + String(aussenMaxPercent) + "' style='width:80px;'>";
  html += "</div>";
  html += "<div style='display:flex;gap:8px;align-items:center;margin-bottom:8px;'>";
  html += "<label style='min-width:120px;'>Dämmerung (Min):</label><input type='number' id='aussenDaem' min='1' max='180' value='" + String(aussenDaemmerungMinutes) + "' style='width:80px;'>";
  html += "</div>";
  html += "<div style='text-align:right;'><button type='button' onclick='saveAussen()' class='btn btn-on'>💾 Speichern</button></div>";
  html += "</form>";
  html += "<script>";
  html += "function saveAussen(){ var enabled = document.getElementById('aussenEnabled').checked ? '1' : '0'; var min = document.getElementById('aussenMin').value; var max = document.getElementById('aussenMax').value; var daem = document.getElementById('aussenDaem').value; var xhr = new XMLHttpRequest(); xhr.open('POST','/saveaussen',true); xhr.setRequestHeader('Content-Type','application/x-www-form-urlencoded'); xhr.onload = function(){ if(xhr.status===200){ alert('✅ Aussenlampe gespeichert'); location.reload(); } else { alert('❌ Fehler: ' + xhr.responseText); } }; xhr.send('enabled=' + enabled + '&min=' + encodeURIComponent(min) + '&max=' + encodeURIComponent(max) + '&daem=' + encodeURIComponent(daem)); }";
  html += "</script>";
  html += "</div>";

  // Bestehende Timer anzeigen
  html += "<h4>📋 Konfigurierte Solar-Timer</h4>";
  html += "<div class='card'>";
  html += "<table style='width:100%;'>";
  html += "<tr style='border-bottom:2px solid #4e5361;'><th>Event</th><th>Zeit</th><th>Relais</th><th>Aktion</th><th>Löschen</th></tr>";
  
  bool hasTimer = false;
  for (int i = 0; i < MAX_SOLAR_TIMERS; i++) {
    if (solarTimers[i].active) {
      hasTimer = true;
      String eventName, timeStr;
      
      if (solarTimers[i].eventType == 2) {
        eventName = "⏰ Zeit";
        char timeBuffer[9];
        sprintf(timeBuffer, "%02d:%02d:%02d", solarTimers[i].absoluteHour, solarTimers[i].absoluteMinute, solarTimers[i].absoluteSecond);
        timeStr = String(timeBuffer);
      } else {
        eventName = (solarTimers[i].eventType == 0) ? "🌅 Aufgang" : "🌇 Untergang";
        int hours = abs(solarTimers[i].deltaSeconds) / 3600;
        int minutes = (abs(solarTimers[i].deltaSeconds) % 3600) / 60;
        int seconds = abs(solarTimers[i].deltaSeconds) % 60;
        char deltaBuffer[12];
        sprintf(deltaBuffer, "%c%02d:%02d:%02d", solarTimers[i].deltaSeconds >= 0 ? '+' : '-', hours, minutes, seconds);
        timeStr = String(deltaBuffer);
      }
      
      String actionStr = solarTimers[i].action ? "<span style='color:#47c266;'>ON</span>" : "<span style='color:#d43535;'>OFF</span>";
      
      html += "<tr>";
      html += "<td>" + eventName + "</td>";
      html += "<td>" + timeStr + "</td>";
      html += "<td><b>R" + String(solarTimers[i].relayNum) + "</b></td>";
      html += "<td>" + actionStr + "</td>";
      html += "<td><button onclick='deleteTimer(" + String(i) + ")' class='btn btn-off' style='padding:5px 15px;font-size:0.85em;'>🗑️</button></td>";
      html += "</tr>";
    }
  }
  
  if (!hasTimer) {
    html += "<tr><td colspan='5' style='text-align:center;color:#888;padding:20px;'>Keine Solar-Timer konfiguriert</td></tr>";
  }
  
  html += "</table>";
  html += "</div>";
  
  // JavaScript
  html += "<script>";
  
  // Funktion zum Umschalten der Eingabefelder
  html += "function toggleTimeFields() {";
  html += "  var eventType = document.getElementById('event').value;";
  html += "  var deltaRow = document.getElementById('deltaRow');";
  html += "  var deltaInfo = document.getElementById('deltaInfo');";
  html += "  var timeRow = document.getElementById('timeRow');";
  html += "  var timeInfo = document.getElementById('timeInfo');";
  html += "  if (eventType == '2') {";
  html += "    deltaRow.style.display = 'none';";
  html += "    deltaInfo.style.display = 'none';";
  html += "    timeRow.style.display = '';";
  html += "    timeInfo.style.display = '';";
  html += "  } else {";
  html += "    deltaRow.style.display = '';";
  html += "    deltaInfo.style.display = '';";
  html += "    timeRow.style.display = 'none';";
  html += "    timeInfo.style.display = 'none';";
  html += "  }";
  html += "}";
  
  // Timer-Formular Submit
  html += "document.getElementById('timeForm').addEventListener('submit', function(e) {";
  html += "  e.preventDefault();";
  html += "  var eventType = document.getElementById('event').value;";
  html += "  var relay = document.getElementById('relay').value;";
  html += "  var action = document.getElementById('action').value;";
  html += "  var params = 'event=' + eventType + '&relay=' + relay + '&action=' + action;";
  html += "  if (eventType == '2') {";
  html += "    var hh = document.getElementById('timeHH').value;";
  html += "    var mm = document.getElementById('timeMM').value;";
  html += "    var ss = document.getElementById('timeSS').value;";
  html += "    params += '&timeHH=' + hh + '&timeMM=' + mm + '&timeSS=' + ss;";
  html += "  } else {";
  html += "    var sign = document.getElementById('deltaSign').value;";
  html += "    var hh = document.getElementById('deltaHH').value;";
  html += "    var mm = document.getElementById('deltaMM').value;";
  html += "    var ss = document.getElementById('deltaSS').value;";
  html += "    params += '&deltaSign=' + sign + '&deltaHH=' + hh + '&deltaMM=' + mm + '&deltaSS=' + ss;";
  html += "  }";
  html += "  var xhr = new XMLHttpRequest();";
  html += "  xhr.open('POST', '/savetime', true);";
  html += "  xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');";
  html += "  xhr.onload = function() {";
  html += "    if (xhr.status === 200) {";
  html += "      alert('✅ Timer gespeichert!');";
  html += "      location.reload();";
  html += "    } else {";
  html += "      alert('❌ Fehler: ' + xhr.responseText);";
  html += "    }";
  html += "  };";
  html += "  xhr.send(params);";
  html += "});";
  
  // Standort-Formular Submit
  html += "document.getElementById('locationForm').addEventListener('submit', function(e) {";
  html += "  e.preventDefault();";
  html += "  var lat = document.getElementById('lat').value;";
  html += "  var lon = document.getElementById('lon').value;";
  html += "  var ntp = document.getElementById('ntp').value;";
  html += "  var xhr = new XMLHttpRequest();";
  html += "  xhr.open('POST', '/savelocation', true);";
  html += "  xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');";
  html += "  xhr.onload = function() {";
  html += "    if (xhr.status === 200) {";
  html += "      alert('✅ Standort gespeichert! Neuberechnung läuft...');";
  html += "      location.reload();";
  html += "    } else {";
  html += "      alert('❌ Fehler: ' + xhr.responseText);";
  html += "    }";
  html += "  };";
  html += "  xhr.send('lat=' + lat + '&lon=' + lon + '&ntp=' + encodeURIComponent(ntp));";
  html += "});";
  
  // Delete Timer
  html += "function deleteTimer(id) {";
  html += "  if (!confirm('Solar-Timer wirklich löschen?')) return;";
  html += "  var xhr = new XMLHttpRequest();";
  html += "  xhr.open('POST', '/deletetime', true);";
  html += "  xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');";
  html += "  xhr.onload = function() {";
  html += "    if (xhr.status === 200) {";
  html += "      alert('✅ Timer gelöscht!');";
  html += "      location.reload();";
  html += "    } else {";
  html += "      alert('❌ Fehler beim Löschen');";
  html += "    }";
  html += "  };";
  html += "  xhr.send('id=' + id);";
  html += "}";
  html += "</script>";
  
  html += getHTMLFooter();
  server.send(200, "text/html; charset=UTF-8", html);
}

void handleSaveTime() {
  if (server.hasArg("event") && server.hasArg("relay") && server.hasArg("action")) {
    uint8_t eventType = server.arg("event").toInt();
    uint8_t relayNum = server.arg("relay").toInt();
    bool action = server.arg("action").toInt() == 1;
    
    // Validierung Basis
    if (eventType > 2 || relayNum < 16 || relayNum > 23) {
      server.send(400, "text/plain", "Ungültige Parameter");
      return;
    }
    
    // Freien Slot finden
    int freeSlot = -1;
    for (int i = 0; i < MAX_SOLAR_TIMERS; i++) {
      if (!solarTimers[i].active) {
        freeSlot = i;
        break;
      }
    }
    
    if (freeSlot == -1) {
      server.send(400, "text/plain", "Maximale Anzahl Timer erreicht (10)");
      return;
    }
    
    // Timer-Daten verarbeiten
    solarTimers[freeSlot].eventType = eventType;
    solarTimers[freeSlot].relayNum = relayNum;
    solarTimers[freeSlot].action = action;
    solarTimers[freeSlot].active = true;
    solarTimers[freeSlot].triggered = false;
    
    String value;
    
    if (eventType == 2) {
      // Absolute Zeit
      if (!server.hasArg("timeHH") || !server.hasArg("timeMM") || !server.hasArg("timeSS")) {
        server.send(400, "text/plain", "Fehlende Zeit-Parameter");
        return;
      }
      
      uint8_t hh = server.arg("timeHH").toInt();
      uint8_t mm = server.arg("timeMM").toInt();
      uint8_t ss = server.arg("timeSS").toInt();
      
      if (hh > 23 || mm > 59 || ss > 59) {
        server.send(400, "text/plain", "Ungültige Uhrzeit");
        return;
      }
      
      solarTimers[freeSlot].absoluteHour = hh;
      solarTimers[freeSlot].absoluteMinute = mm;
      solarTimers[freeSlot].absoluteSecond = ss;
      
      char timeStr[9];
      sprintf(timeStr, "%02d:%02d:%02d", hh, mm, ss);
      value = String(eventType) + "," + String(timeStr) + "," + String(relayNum) + "," + String(action ? 1 : 0);
      
      Serial.printf("✅ Timer gespeichert: Zeit %02d:%02d:%02d -> R%d %s\n", hh, mm, ss, relayNum, action ? "ON" : "OFF");
      
    } else {
      // Solar-Event mit Delta
      if (!server.hasArg("deltaSign") || !server.hasArg("deltaHH") || !server.hasArg("deltaMM") || !server.hasArg("deltaSS")) {
        server.send(400, "text/plain", "Fehlende Delta-Parameter");
        return;
      }
      
      String sign = server.arg("deltaSign");
      uint8_t hh = server.arg("deltaHH").toInt();
      uint8_t mm = server.arg("deltaMM").toInt();
      uint8_t ss = server.arg("deltaSS").toInt();
      
      if (hh > 2 || mm > 59 || ss > 59 || (hh == 2 && (mm > 59 || ss > 59))) {
        server.send(400, "text/plain", "Ungültiger Zeitversatz (max ±02:59:59)");
        return;
      }
      
      int32_t deltaSeconds = (hh * 3600) + (mm * 60) + ss;
      if (sign == "-") {
        deltaSeconds = -deltaSeconds;
      }
      
      if (abs(deltaSeconds) > 10799) {
        server.send(400, "text/plain", "Zeitversatz zu groß");
        return;
      }
      
      solarTimers[freeSlot].deltaSeconds = deltaSeconds;
      
      value = String(eventType) + "," + String(deltaSeconds) + "," + String(relayNum) + "," + String(action ? 1 : 0);
      
      String eventName = (eventType == 0) ? "Sonnenaufgang" : "Sonnenuntergang";
      Serial.printf("✅ Timer gespeichert: %s %+d sec -> R%d %s\n", eventName.c_str(), deltaSeconds, relayNum, action ? "ON" : "OFF");
    }
    
    // In Preferences speichern
    String key = "solar_" + String(freeSlot);
    preferences.putString(key.c_str(), value);
    
    server.send(200, "text/plain", "Gespeichert");
  } else {
    server.send(400, "text/plain", "Fehlende Parameter");
  }
}

void handleSaveLocation() {
  if (server.hasArg("lat") && server.hasArg("lon") && server.hasArg("ntp")) {
    double lat = server.arg("lat").toDouble();
    double lon = server.arg("lon").toDouble();
    String ntp = server.arg("ntp");
    
    // Validierung
    if (lat < -90 || lat > 90 || lon < -180 || lon > 180 || ntp.length() == 0) {
      server.send(400, "text/plain", "Ungültige Parameter");
      return;
    }
    
    // Speichern
    locationLatitude = lat;
    locationLongitude = lon;
    ntpServer = ntp;
    
    preferences.putDouble("location_lat", lat);
    preferences.putDouble("location_lon", lon);
    preferences.putString("ntp_server", ntp.c_str());
    
    // Sonnenzeiten neu berechnen
    todaySunTimes.valid = false;
    lastCalculatedDay = -1;
    
    Serial.printf("✅ Standort gespeichert: %.6f°N, %.6f°E, NTP: %s\n", lat, lon, ntp.c_str());
    
    server.send(200, "text/plain", "Gespeichert");
  } else {
    server.send(400, "text/plain", "Fehlende Parameter");
  }
}

void handleDeleteTime() {
  if (server.hasArg("id")) {
    int id = server.arg("id").toInt();
    
    // Validierung
    if (id < 0 || id >= MAX_SOLAR_TIMERS || !solarTimers[id].active) {
      server.send(400, "text/plain", "Ungültige ID");
      return;
    }
    
    // Timer deaktivieren
    solarTimers[id].active = false;
    solarTimers[id].triggered = false;
    
    // Aus Preferences löschen
    String key = "solar_" + String(id);
    preferences.remove(key.c_str());
    
    Serial.println("🗑️ Solar-Timer gelöscht");
    
    server.send(200, "text/plain", "Gelöscht");
  } else {
    server.send(400, "text/plain", "Fehlende ID");
  }
}

void handleHTTP() {
  String html = getHTMLHeader("http");
  
  html += "<h3>🌐 HTTP Trigger</h3>";
  html += "<div class='card'>";
  html += "<p style='color:#1fa3ec;'><b>ℹ️ Info:</b> Erstelle Endpunkte um Relais oder Sounds per HTTP-Aufruf zu schalten.</p>";
  html += "</div>";
  
  // ==================== RELAIS TRIGGER ====================
  html += "<h3 style='margin-top:25px;'>🔌 Relais Trigger</h3>";
  
  // Formular zum Hinzufügen neuer Relais-Trigger
  html += "<h4>➕ Neuen Relais-Trigger erstellen</h4>";
  html += "<div class='card'>";
  html += "<form id='httpForm'>";
  html += "<table style='width:100%;'>";
  html += "<tr>";
  html += "<td style='width:30%;'><b>Endpoint-Name:</b></td>";
  html += "<td><input type='text' id='endpoint' name='endpoint' placeholder='z.B. garage' style='width:100%;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;' required></td>";
  html += "</tr>";
  html += "<tr><td colspan='2' style='padding:5px;font-size:0.85em;color:#888;'>Wird aufgerufen als: /trigger/<i>endpoint-name</i></td></tr>";
  html += "<tr>";
  html += "<td><b>Relais-Nummer:</b></td>";
  html += "<td><input type='text' id='relay' name='relay' placeholder='z.B. R19 oder r19' style='width:100%;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;text-transform:uppercase;' pattern='[rR]?(1[6-9]|2[0-3])' required></td>";
  html += "</tr>";
  html += "<tr><td colspan='2' style='padding:5px;font-size:0.85em;color:#888;'>Verfügbare Relais: R16 bis R23</td></tr>";
  html += "<tr>";
  html += "<td><b>Dauer (Millisekunden):</b></td>";
  html += "<td><input type='number' id='duration' name='duration' placeholder='z.B. 5000 = 5 Sekunden' min='100' max='600000' style='width:100%;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;' required></td>";
  html += "</tr>";
  html += "<tr><td colspan='2' style='padding:5px;font-size:0.85em;color:#888;'>Relais wird ON geschaltet, dann nach Ablauf wieder OFF</td></tr>";
  html += "<tr>";
  html += "<td colspan='2' style='text-align:center;padding-top:15px;'>";
  html += "<button type='submit' class='btn btn-on' style='padding:10px 30px;'>Speichern</button>";
  html += "</td>";
  html += "</tr>";
  html += "</table>";
  html += "</form>";
  html += "</div>";
  
  // Bestehende Relais-Trigger anzeigen
  html += "<h4>📋 Konfigurierte Relais-Trigger</h4>";
  html += "<div class='card'>";
  html += "<table style='width:100%;'>";
  html += "<tr style='border-bottom:2px solid #4e5361;'><th>Endpoint</th><th>Relais</th><th>Dauer (ms)</th><th>URL</th><th>Aktion</th></tr>";
  
  bool hasActive = false;
  for (int i = 0; i < MAX_HTTP_TRIGGERS; i++) {
    if (httpTriggers[i].active) {
      hasActive = true;
      html += "<tr>";
      html += "<td><code>/trigger/" + httpTriggers[i].endpoint + "</code></td>";
      html += "<td><b>R" + String(httpTriggers[i].relayNum) + "</b></td>";
      html += "<td>" + String(httpTriggers[i].duration) + " ms</td>";
      html += "<td><a href='/trigger/" + httpTriggers[i].endpoint + "' target='_blank' style='color:#1fa3ec;'>Testen</a></td>";
      html += "<td><button onclick='deleteTrigger(" + String(i) + ")' class='btn btn-off' style='padding:5px 15px;font-size:0.85em;'>🗑️ Löschen</button></td>";
      html += "</tr>";
    }
  }
  
  if (!hasActive) {
    html += "<tr><td colspan='5' style='text-align:center;color:#888;padding:20px;'>Keine Relais-Trigger konfiguriert</td></tr>";
  }
  
  html += "</table>";
  html += "</div>";
  
  // ==================== SOUND TRIGGER ====================
  html += "<h3 style='margin-top:35px;'>🔊 Sound Trigger</h3>";
  
  // Formular zum Hinzufügen neuer Sound-Trigger
  html += "<h4>➕ Neuen Sound-Trigger erstellen</h4>";
  html += "<div class='card'>";
  html += "<form id='soundForm'>";
  html += "<table style='width:100%;'>";
  html += "<tr>";
  html += "<td style='width:30%;'><b>Endpoint-Name:</b></td>";
  html += "<td><input type='text' id='sound_endpoint' name='sound_endpoint' placeholder='z.B. klingel' style='width:100%;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;' required></td>";
  html += "</tr>";
  html += "<tr><td colspan='2' style='padding:5px;font-size:0.85em;color:#888;'>Wird aufgerufen als: /triggersound/<i>endpoint-name</i></td></tr>";
  html += "<tr>";
  html += "<td><b>Sound-Nummer:</b></td>";
  html += "<td><input type='text' id='sound_num' name='sound_num' placeholder='z.B. 0001 oder 0022' style='width:100%;padding:8px;background:#1d1e26;border:1px solid #4e5361;color:#fff;' pattern='0{0,3}(0*[1-9]|[12][0-9]|28)' required></td>";
  html += "</tr>";
  html += "<tr><td colspan='2' style='padding:5px;font-size:0.85em;color:#888;'>Verfügbare Sounds: 0001 bis 0028 (Format: 0001, 1, 01, etc.)</td></tr>";
  html += "<tr>";
  html += "<td colspan='2' style='text-align:center;padding-top:15px;'>";
  html += "<button type='submit' class='btn btn-on' style='padding:10px 30px;'>Speichern</button>";
  html += "</td>";
  html += "</tr>";
  html += "</table>";
  html += "</form>";
  html += "</div>";
  
  // Bestehende Sound-Trigger anzeigen
  html += "<h4>📋 Konfigurierte Sound-Trigger</h4>";
  html += "<div class='card'>";
  html += "<table style='width:100%;'>";
  html += "<tr style='border-bottom:2px solid #4e5361;'><th>Endpoint</th><th>Sound</th><th>URL</th><th>Aktion</th></tr>";
  
  bool hasSoundActive = false;
  for (int i = 0; i < MAX_SOUND_TRIGGERS; i++) {
    if (soundTriggers[i].active) {
      hasSoundActive = true;
      char soundNum[5];
      sprintf(soundNum, "%04d", soundTriggers[i].soundNum);
      html += "<tr>";
      html += "<td><code>/triggersound/" + soundTriggers[i].endpoint + "</code></td>";
      html += "<td><b>" + String(soundNum) + "</b></td>";
      html += "<td><a href='/triggersound/" + soundTriggers[i].endpoint + "' target='_blank' style='color:#1fa3ec;'>Testen</a></td>";
      html += "<td><button onclick='deleteSoundTrigger(" + String(i) + ")' class='btn btn-off' style='padding:5px 15px;font-size:0.85em;'>🗑️ Löschen</button></td>";
      html += "</tr>";
    }
  }
  
  if (!hasSoundActive) {
    html += "<tr><td colspan='4' style='text-align:center;color:#888;padding:20px;'>Keine Sound-Trigger konfiguriert</td></tr>";
  }
  
  html += "</table>";
  html += "</div>";
  
  // JavaScript für AJAX Submit und Löschen
  html += "<script>";
  // Relais-Trigger Submit
  html += "document.getElementById('httpForm').addEventListener('submit', function(e) {";
  html += "  e.preventDefault();";
  html += "  var endpoint = document.getElementById('endpoint').value;";
  html += "  var relay = document.getElementById('relay').value.toUpperCase().replace('R','');";
  html += "  var duration = document.getElementById('duration').value;";
  html += "  var xhr = new XMLHttpRequest();";
  html += "  xhr.open('POST', '/savehttp', true);";
  html += "  xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');";
  html += "  xhr.onload = function() {";
  html += "    if (xhr.status === 200) {";
  html += "      alert('✅ Relais-Trigger gespeichert!');";
  html += "      location.reload();";
  html += "    } else {";
  html += "      alert('❌ Fehler beim Speichern: ' + xhr.responseText);";
  html += "    }";
  html += "  };";
  html += "  xhr.send('endpoint=' + encodeURIComponent(endpoint) + '&relay=' + relay + '&duration=' + duration);";
  html += "});";
  
  // Sound-Trigger Submit
  html += "document.getElementById('soundForm').addEventListener('submit', function(e) {";
  html += "  e.preventDefault();";
  html += "  var endpoint = document.getElementById('sound_endpoint').value;";
  html += "  var soundNum = parseInt(document.getElementById('sound_num').value);";
  html += "  var xhr = new XMLHttpRequest();";
  html += "  xhr.open('POST', '/savehttpsound', true);";
  html += "  xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');";
  html += "  xhr.onload = function() {";
  html += "    if (xhr.status === 200) {";
  html += "      alert('✅ Sound-Trigger gespeichert!');";
  html += "      location.reload();";
  html += "    } else {";
  html += "      alert('❌ Fehler beim Speichern: ' + xhr.responseText);";
  html += "    }";
  html += "  };";
  html += "  xhr.send('endpoint=' + encodeURIComponent(endpoint) + '&sound=' + soundNum);";
  html += "});";
  
  // Relais-Trigger löschen
  html += "function deleteTrigger(id) {";
  html += "  if (!confirm('Trigger wirklich löschen?')) return;";
  html += "  var xhr = new XMLHttpRequest();";
  html += "  xhr.open('POST', '/deletehttp', true);";
  html += "  xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');";
  html += "  xhr.onload = function() {";
  html += "    if (xhr.status === 200) {";
  html += "      alert('✅ Trigger gelöscht!');";
  html += "      location.reload();";
  html += "    } else {";
  html += "      alert('❌ Fehler beim Löschen');";
  html += "    }";
  html += "  };";
  html += "  xhr.send('id=' + id);";
  html += "}";
  
  // Sound-Trigger löschen
  html += "function deleteSoundTrigger(id) {";
  html += "  if (!confirm('Sound-Trigger wirklich löschen?')) return;";
  html += "  var xhr = new XMLHttpRequest();";
  html += "  xhr.open('POST', '/deletehttpsound', true);";
  html += "  xhr.setRequestHeader('Content-Type', 'application/x-www-form-urlencoded');";
  html += "  xhr.onload = function() {";
  html += "    if (xhr.status === 200) {";
  html += "      alert('✅ Sound-Trigger gelöscht!');";
  html += "      location.reload();";
  html += "    } else {";
  html += "      alert('❌ Fehler beim Löschen');";
  html += "    }";
  html += "  };";
  html += "  xhr.send('id=' + id);";
  html += "}";
  html += "</script>";
  
  html += getHTMLFooter();
  server.send(200, "text/html; charset=UTF-8", html);
}

void handleSound() {
  String html = getHTMLHeader("sound");
  
  html += "<h3>🔊 Sound Player (DY-HV8F)</h3>";
  html += "<div class='card'>";
  html += "<p style='color:#1fa3ec;'><b>ℹ️ Info:</b> DY-HV8F Modul an GPIO14 (RX) und GPIO15 (TX) angeschlossen.</p>";
  html += "<p style='font-size:0.9em;color:#aaa;'>28 Star Wars & Sound Effects Tracks verfügbar.</p>";
  html += "</div>";
  
  // Track-Liste
  html += "<h4>🎵 Track-Liste</h4>";
  html += "<div class='card'>";
  html += "<table style='width:100%;'>";
  html += "<tr style='border-bottom:2px solid #4e5361;'><th style='width:15%;'>ID</th><th style='width:60%;'>Dateiname</th><th style='width:25%;'>Aktion</th></tr>";
  
  // Track-Namen Array
  const char* trackNames[28] = {
    "0001_R2d2.mp3",
    "0002_R2d2.mp3",
    "0003_R2d2.mp3",
    "0004_R2d2.mp3",
    "0005_R2d2_Scream.mp3",
    "0006_R2d2_Scream2.mp3",
    "0007_R2d2.mp3",
    "0008_R2d2_56.mp3",
    "0009_R2d2_tztz.mp3",
    "0010_r2d2_squeaks2.mp3",
    "0011_r2d2_squeaks4.mp3",
    "0012_r2d2_squeaks5.mp3",
    "0013_r2d2_whistle2.mp3",
    "0014_saberoff.mp3",
    "0015_saberon.mp3",
    "0016_imperialmarch.mp3",
    "0017_StarWars_R2d2.mp3",
    "0018_starWars_mainTitle.mp3",
    "0019_cantina.mp3",
    "0020_school-bell-56309.mp3",
    "0021_airport-call-157168.mp3",
    "0022_bell1-103417.mp3",
    "0023_ding-dong-81717.mp3",
    "0024_doorbell-247139.mp3",
    "0025_electro-doorbell-262895.mp3",
    "0026_intro-sound-bell-269297.mp3",
    "0027_old-style-door-bell-101191.mp3",
    "0028_success_bell-6776.mp3"
  };
  
  for (int i = 0; i < 28; i++) {
    String rowColor = (i % 2 == 0) ? "" : "background:#1a1b22;";
    html += "<tr style='" + rowColor + "'>";
    html += "<td><b>" + String(i + 1, DEC) + "</b></td>";
    html += "<td><code style='font-size:0.85em;'>" + String(trackNames[i]) + "</code></td>";
    html += "<td><button onclick='playTrack(" + String(i + 1) + ")' class='btn btn-on' style='padding:6px 20px;font-size:0.85em;'>▶️ Abspielen</button></td>";
    html += "</tr>";
  }
  
  html += "</table>";
  html += "</div>";
  
  // Player-Steuerung
  html += "<h4>🎮 Player-Steuerung</h4>";
  html += "<div class='card' style='text-align:center;'>";
  html += "<button onclick='controlPlayer(\"stop\")' class='btn btn-off' style='padding:10px 25px;margin:5px;'>⏹️ Stop</button>";
  html += "<button onclick='controlPlayer(\"prev\")' class='btn btn-on' style='padding:10px 25px;margin:5px;'>⏪ Zurück</button>";
  html += "<button onclick='controlPlayer(\"next\")' class='btn btn-on' style='padding:10px 25px;margin:5px;'>⏩ Weiter</button>";
  html += "</div>";
  
  // JavaScript
  html += "<script>";
  html += "function playTrack(track) {";
  html += "  var xhr = new XMLHttpRequest();";
  html += "  xhr.open('GET', '/playsound?track=' + track, true);";
  html += "  xhr.onload = function() {";
  html += "    if (xhr.status === 200) {";
  html += "      console.log('Track ' + track + ' wird abgespielt');";
  html += "    }";
  html += "  };";
  html += "  xhr.send();";
  html += "}";
  html += "function controlPlayer(action) {";
  html += "  var xhr = new XMLHttpRequest();";
  html += "  xhr.open('GET', '/playsound?action=' + action, true);";
  html += "  xhr.send();";
  html += "}";
  html += "</script>";
  
  html += getHTMLFooter();
  server.send(200, "text/html; charset=UTF-8", html);
}

void handlePlaySound() {
  if (server.hasArg("track")) {
    int track = server.arg("track").toInt();
    if (track >= 1 && track <= 28) {
      playTrackByIndex(track);
      Serial.println("🎵 Spiele Track: " + String(track));
      server.send(200, "text/plain", "OK");
      return;
    }
  }
  
  if (server.hasArg("action")) {
    String action = server.arg("action");
    if (action == "stop") {
      stopPlayer();
      Serial.println("⏹️ Player gestoppt");
    } else if (action == "next") {
      nextTrack();
      Serial.println("⏩ Nächster Track");
    } else if (action == "prev") {
      previousTrack();
      Serial.println("⏪ Vorheriger Track");
    }
    server.send(200, "text/plain", "OK");
    return;
  }
  
  server.send(400, "text/plain", "Ungültige Parameter");
}
void handleRestart() {
  String html = getHTMLHeader("restart");
  
  html += "<h3>🔄 System Neustart</h3>";
  html += "<div class='card'>";
  html += "<p style='text-align:center;padding:20px;'>";
  html += "System wird neu gestartet...<br><br>";
  html += "Bitte warten Sie ca. 10 Sekunden.<br>";
  html += "Die Seite lädt automatisch neu.";
  html += "</p>";
  html += "</div>";
  
  html += "<script>";
  html += "setTimeout(function(){ window.location.href='/home'; }, 10000);";
  html += "</script>";
  
  html += getHTMLFooter();
  server.send(200, "text/html; charset=UTF-8", html);
  
  delay(1000);
  ESP.restart();
}

void handleSaveHTTP() {
  if (server.hasArg("endpoint") && server.hasArg("relay") && server.hasArg("duration")) {
    String endpoint = server.arg("endpoint");
    int relayNum = server.arg("relay").toInt();
    unsigned long duration = server.arg("duration").toInt();
    
    // Validierung
    if (endpoint.length() == 0 || relayNum < 16 || relayNum > 23 || duration < 100) {
      server.send(400, "text/plain", "Ungültige Parameter");
      return;
    }
    
    // Endpoint darf keine Sonderzeichen außer - und _ enthalten
    for (unsigned int i = 0; i < endpoint.length(); i++) {
      char c = endpoint.charAt(i);
      if (!isAlphaNumeric(c) && c != '-' && c != '_') {
        server.send(400, "text/plain", "Endpoint darf nur Buchstaben, Zahlen, - und _ enthalten");
        return;
      }
    }
    
    // Freien Slot finden
    int freeSlot = -1;
    for (int i = 0; i < MAX_HTTP_TRIGGERS; i++) {
      if (!httpTriggers[i].active) {
        freeSlot = i;
        break;
      }
    }
    
    if (freeSlot == -1) {
      server.send(400, "text/plain", "Maximale Anzahl Trigger erreicht (5)");
      return;
    }
    
    // Speichern
    httpTriggers[freeSlot].endpoint = endpoint;
    httpTriggers[freeSlot].relayNum = relayNum;
    httpTriggers[freeSlot].duration = duration;
    httpTriggers[freeSlot].active = true;
    
    // In Preferences speichern
    String key = "http_" + String(freeSlot);
    String value = endpoint + "," + String(relayNum) + "," + String(duration);
    preferences.putString(key.c_str(), value);
    
    // Route dynamisch registrieren
    String route = "/trigger/" + endpoint;
    server.on(route, HTTP_GET, handleTrigger);
    
    Serial.println("✅ HTTP-Trigger gespeichert: " + route + " -> R" + String(relayNum) + " für " + String(duration) + "ms");
    
    server.send(200, "text/plain", "Gespeichert");
  } else {
    server.send(400, "text/plain", "Fehlende Parameter");
  }
}

void handleDeleteHTTP() {
  if (server.hasArg("id")) {
    int id = server.arg("id").toInt();
    
    // Validierung
    if (id < 0 || id >= MAX_HTTP_TRIGGERS || !httpTriggers[id].active) {
      server.send(400, "text/plain", "Ungültige ID");
      return;
    }
    
    // Trigger deaktivieren
    String deletedEndpoint = httpTriggers[id].endpoint;
    httpTriggers[id].active = false;
    httpTriggers[id].endpoint = "";
    httpTriggers[id].relayNum = 0;
    httpTriggers[id].duration = 0;
    
    // Aus Preferences löschen
    String key = "http_" + String(id);
    preferences.remove(key.c_str());
    
    Serial.println("🗑️ HTTP-Trigger gelöscht: /trigger/" + deletedEndpoint);
    
    server.send(200, "text/plain", "Gelöscht");
  } else {
    server.send(400, "text/plain", "Fehlende ID");
  }
}

void handleSaveHTTPSound() {
  if (server.hasArg("endpoint") && server.hasArg("sound")) {
    String endpoint = server.arg("endpoint");
    int soundNum = server.arg("sound").toInt();
    
    // Validierung
    if (endpoint.length() == 0 || soundNum < 1 || soundNum > 28) {
      server.send(400, "text/plain", "Ungültige Parameter");
      return;
    }
    
    // Endpoint darf keine Sonderzeichen außer - und _ enthalten
    for (unsigned int i = 0; i < endpoint.length(); i++) {
      char c = endpoint.charAt(i);
      if (!isAlphaNumeric(c) && c != '-' && c != '_') {
        server.send(400, "text/plain", "Endpoint darf nur Buchstaben, Zahlen, - und _ enthalten");
        return;
      }
    }
    
    // Freien Slot finden
    int freeSlot = -1;
    for (int i = 0; i < MAX_SOUND_TRIGGERS; i++) {
      if (!soundTriggers[i].active) {
        freeSlot = i;
        break;
      }
    }
    
    if (freeSlot == -1) {
      server.send(400, "text/plain", "Maximale Anzahl Sound-Trigger erreicht (5)");
      return;
    }
    
    // Speichern
    soundTriggers[freeSlot].endpoint = endpoint;
    soundTriggers[freeSlot].soundNum = soundNum;
    soundTriggers[freeSlot].active = true;
    
    // In Preferences speichern
    String key = "sound_" + String(freeSlot);
    String value = endpoint + "," + String(soundNum);
    preferences.putString(key.c_str(), value);
    
    // Route dynamisch registrieren
    String route = "/triggersound/" + endpoint;
    server.on(route, HTTP_GET, handleTriggerSound);
    
    Serial.println("✅ Sound-Trigger gespeichert: " + route + " -> Sound " + String(soundNum));
    
    server.send(200, "text/plain", "Gespeichert");
  } else {
    server.send(400, "text/plain", "Fehlende Parameter");
  }
}

void handleDeleteHTTPSound() {
  if (server.hasArg("id")) {
    int id = server.arg("id").toInt();
    
    // Validierung
    if (id < 0 || id >= MAX_SOUND_TRIGGERS || !soundTriggers[id].active) {
      server.send(400, "text/plain", "Ungültige ID");
      return;
    }
    
    // Trigger deaktivieren
    String deletedEndpoint = soundTriggers[id].endpoint;
    soundTriggers[id].active = false;
    soundTriggers[id].endpoint = "";
    soundTriggers[id].soundNum = 0;
    
    // Aus Preferences löschen
    String key = "sound_" + String(id);
    preferences.remove(key.c_str());
    
    Serial.println("🗑️ Sound-Trigger gelöscht: /triggersound/" + deletedEndpoint);
    
    server.send(200, "text/plain", "Gelöscht");
  } else {
    server.send(400, "text/plain", "Fehlende ID");
  }
}

void handleTrigger() {
  String uri = server.uri();
  String endpoint = uri.substring(9); // "/trigger/" entfernen
  
  // Passenden Trigger finden
  for (int i = 0; i < MAX_HTTP_TRIGGERS; i++) {
    if (httpTriggers[i].active && httpTriggers[i].endpoint == endpoint) {
      int relayIdx = httpTriggers[i].relayNum - 16; // R16-R23 -> Index 0-7
      
      if (relayIdx < 0 || relayIdx >= 8) {
        server.send(400, "text/plain", "Ungültige Relais-Nummer");
        return;
      }
      
      // Relais einschalten
      setRelay(relayIdx, true);
      
      // Timer setzen für automatisches Ausschalten
      activeTimer.active = true;
      activeTimer.startTime = millis();
      activeTimer.duration = httpTriggers[i].duration;
      activeTimer.relayIdx = relayIdx;
      
      Serial.println("🎯 HTTP-Trigger ausgelöst: " + endpoint + " -> R" + String(httpTriggers[i].relayNum) + " für " + String(httpTriggers[i].duration) + "ms");
      
      server.send(200, "text/plain", "OK: R" + String(httpTriggers[i].relayNum) + " eingeschaltet für " + String(httpTriggers[i].duration) + "ms");
      return;
    }
  }
  
  server.send(404, "text/plain", "Trigger nicht gefunden");
}

void handleTriggerSound() {
  String uri = server.uri();
  String endpoint = uri.substring(14); // "/triggersound/" entfernen
  
  // Passenden Sound-Trigger finden
  for (int i = 0; i < MAX_SOUND_TRIGGERS; i++) {
    if (soundTriggers[i].active && soundTriggers[i].endpoint == endpoint) {
      int soundNum = soundTriggers[i].soundNum;
      
      if (soundNum < 1 || soundNum > 28) {
        server.send(400, "text/plain", "Ungültige Sound-Nummer");
        return;
      }
      
      // Sound abspielen
      playTrackByIndex(soundNum);
      
      char soundFormatted[5];
      sprintf(soundFormatted, "%04d", soundNum);
      Serial.println("🎯 Sound-Trigger ausgelöst: " + endpoint + " -> Sound " + String(soundFormatted));
      
      server.send(200, "text/plain", "OK: Sound " + String(soundFormatted) + " wird abgespielt");
      return;
    }
  }
  
  server.send(404, "text/plain", "Sound-Trigger nicht gefunden");
}

#ifdef MQTT_ENABLED
// ======================================================
// MQTT FUNKTIONEN
// ======================================================
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String topicStr = String(topic);
  String payloadStr = "";
  for (unsigned int i = 0; i < length; i++) {
    payloadStr += (char)payload[i];
  }
  
  Serial.println("📨 MQTT: " + topicStr + " = " + payloadStr);
  
  // Relais Commands: wt32eg/relay/X/set
  if (topicStr.startsWith(String(MQTT_BASE_TOPIC) + "/relay/") && topicStr.endsWith("/set")) {
    int relayIdx = topicStr.substring(String(MQTT_BASE_TOPIC).length() + 7, topicStr.indexOf("/set")).toInt();
    if (relayIdx >= 16 && relayIdx <= 23) {
      bool state = (payloadStr == "ON");
      setRelay(relayIdx - 16, state);  // R16-R23 → Index 0-7
    }
  }
  
  // AC Dimmer Commands: WT32_EG/ac_dimmer/set
  if (topicStr == String(MQTT_BASE_TOPIC) + "/ac_dimmer/set") {
    payloadStr.toUpperCase();
    if (payloadStr == "ON") {
      if (acDimmerBrightness == 0) acDimmerBrightness = 255;
      setACDimmerBrightness(acDimmerBrightness);
      publishACDimmerState();
    } else if (payloadStr == "OFF") {
      setACDimmerBrightness(0);
      publishACDimmerState();
    }
    return;
  }
  
  // AC Dimmer Brightness Commands: WT32_EG/ac_dimmer/brightness/set
  if (topicStr == String(MQTT_BASE_TOPIC) + "/ac_dimmer/brightness/set") {
    int brightnessPercent = payloadStr.toInt();
    brightnessPercent = constrain(brightnessPercent, 0, 100);
    acDimmerBrightness = map(brightnessPercent, 0, 100, 0, 255);
    setACDimmerBrightness(acDimmerBrightness);
    publishACDimmerState();
    return;
  }
}

void reconnectMQTT() {
  static unsigned long lastAttempt = 0;
  if (millis() - lastAttempt < 5000) return;  // Nur alle 5 Sekunden versuchen
  
  lastAttempt = millis();
  
  Serial.print("📡 Verbinde mit MQTT Broker...");
  String clientId = "WT32_EG_" + String(ESP.getEfuseMac(), HEX);
  
  bool connected = false;
  if (mqttConfig.user.length() > 0) {
    connected = mqttClient.connect(clientId.c_str(), mqttConfig.user.c_str(), mqttConfig.password.c_str());
  } else {
    connected = mqttClient.connect(clientId.c_str());
  }
  
  if (connected) {
    Serial.println(" ✅ Verbunden!");
    
    // Subscribe zu Command Topics
    for (int i = 16; i <= 23; i++) {
      String cmdTopic = String(MQTT_BASE_TOPIC) + "/relay/" + String(i) + "/set";
      mqttClient.subscribe(cmdTopic.c_str());
    }
    
    // Subscribe zu AC Dimmer Command Topics
    String acCmdTopic = String(MQTT_BASE_TOPIC) + "/ac_dimmer/set";
    mqttClient.subscribe(acCmdTopic.c_str());
    String acBrightnessCmdTopic = String(MQTT_BASE_TOPIC) + "/ac_dimmer/brightness/set";
    mqttClient.subscribe(acBrightnessCmdTopic.c_str());
    
    // Home Assistant Discovery senden
    sendHomeAssistantDiscovery();
    
    // Alle States publishen
    publishAllStates();
  } else {
    Serial.println(" ❌ Fehler: " + String(mqttClient.state()));
  }
}

void publishRelayState(int relayIndex) {
  if (!mqttClient.connected() || !mqttConfig.enabled) return;
  if (relayIndex < 0 || relayIndex >= 8) return;
  
  String stateTopic = String(MQTT_BASE_TOPIC) + "/relay/" + String(relayIndex + 16) + "/state";
  String statePayload = relayState[relayIndex] ? "ON" : "OFF";
  
  mqttClient.publish(stateTopic.c_str(), statePayload.c_str(), true);
}

void publishAllStates() {
  if (!mqttClient.connected() || !mqttConfig.enabled) return;
  
  for (int i = 0; i < 8; i++) {
    publishRelayState(i);
    delay(20);
  }
  publishACDimmerState();
}

void publishACDimmerState() {
  if (!mqttClient.connected() || !mqttConfig.enabled) return;
  
  String stateTopic = String(MQTT_BASE_TOPIC) + "/ac_dimmer/state";
  String brightnessTopic = String(MQTT_BASE_TOPIC) + "/ac_dimmer/brightness";
  
  String statePayload = (acDimmerBrightness > 0) ? "ON" : "OFF";
  int brightnessPercent = map(acDimmerBrightness, 0, 255, 0, 100);
  
  mqttClient.publish(stateTopic.c_str(), statePayload.c_str(), true);
  mqttClient.publish(brightnessTopic.c_str(), String(brightnessPercent).c_str(), true);
}

void sendHomeAssistantDiscovery() {
  if (!mqttClient.connected() || !mqttConfig.enabled) return;
  
  Serial.println("📡 Sende Home Assistant Discovery Messages...");
  
  String deviceInfo = "\"device\":{";
  deviceInfo += "\"identifiers\":[\"wt32_eg\"],";
  deviceInfo += "\"name\":\"WT32_EG\",";
  deviceInfo += "\"model\":\"WT32-ETH01\",";
  deviceInfo += "\"manufacturer\":\"Espressif\",";
  deviceInfo += "\"sw_version\":\"1.0\"";
  deviceInfo += "}";
  
  // Relais Discovery (R16-R23)
  for (int i = 0; i < 8; i++) {
    int relayNum = i + 16;
    String relayDeviceId = "wt32eg_relay_" + String(relayNum);
    String relayName = relayNames[i] + " (R" + String(relayNum) + ")";
    String relayObjectId = "relay_" + String(relayNum);
    
    String discoveryTopic = String(MQTT_DISCOVERY_PREFIX) + "/switch/" + relayDeviceId + "/config";
    String stateTopic = String(MQTT_BASE_TOPIC) + "/relay/" + String(relayNum) + "/state";
    String commandTopic = String(MQTT_BASE_TOPIC) + "/relay/" + String(relayNum) + "/set";
    
    String payload = "{";
    payload += "\"name\":\"" + relayName + "\",";
    payload += "\"unique_id\":\"" + relayDeviceId + "\",";
    payload += "\"object_id\":\"" + relayObjectId + "\",";
    payload += "\"state_topic\":\"" + stateTopic + "\",";
    payload += "\"command_topic\":\"" + commandTopic + "\",";
    payload += "\"payload_on\":\"ON\",";
    payload += "\"payload_off\":\"OFF\",";
    payload += "\"state_on\":\"ON\",";
    payload += "\"state_off\":\"OFF\",";
    payload += "\"optimistic\":false,";
    payload += deviceInfo + "}";
    
    mqttClient.publish(discoveryTopic.c_str(), payload.c_str(), true);
    Serial.println("  ✅ R" + String(relayNum) + ": " + relayNames[i]);
    delay(50);
  }
  
  // AC Dimmer Discovery (Light mit Brightness)
  if (acDimmerHAEnabled) {
    String acDeviceId = "wt32eg_ac_dimmer";
    String acObjectId = "ac_dimmer";
    String acDiscoveryTopic = String(MQTT_DISCOVERY_PREFIX) + "/light/" + acDeviceId + "/config";
    String acStateTopic = String(MQTT_BASE_TOPIC) + "/ac_dimmer/state";
    String acCommandTopic = String(MQTT_BASE_TOPIC) + "/ac_dimmer/set";
    String acBrightnessStateTopic = String(MQTT_BASE_TOPIC) + "/ac_dimmer/brightness";
    String acBrightnessCommandTopic = String(MQTT_BASE_TOPIC) + "/ac_dimmer/brightness/set";
    
    String acPayload = "{";
    acPayload += "\"name\":\"" + acDimmerName + "\",";
    acPayload += "\"unique_id\":\"" + acDeviceId + "\",";
    acPayload += "\"object_id\":\"" + acObjectId + "\",";
    acPayload += "\"state_topic\":\"" + acStateTopic + "\",";
    acPayload += "\"command_topic\":\"" + acCommandTopic + "\",";
    acPayload += "\"brightness_state_topic\":\"" + acBrightnessStateTopic + "\",";
    acPayload += "\"brightness_command_topic\":\"" + acBrightnessCommandTopic + "\",";
    acPayload += "\"brightness_scale\":100,";
    acPayload += "\"payload_on\":\"ON\",";
    acPayload += "\"payload_off\":\"OFF\",";
    acPayload += "\"optimistic\":false,";
    acPayload += "\"icon\":\"mdi:ceiling-light\",";
    acPayload += deviceInfo;
    acPayload += "}";
    
    mqttClient.publish(acDiscoveryTopic.c_str(), acPayload.c_str(), true);
    Serial.println("  ✅ AC Dimmer: " + acDimmerName + " (Light mit Brightness)");
    delay(50);
  }
  
  Serial.println("📡 Discovery abgeschlossen!");
}

void handleMQTT() {
  String html = getHTMLHeader("mqtt");
  
  html += "<h3>📡 MQTT Einstellungen</h3>";
  html += "<div class='card'>";
  html += "<form action='/savemqtt' method='POST' style='padding:10px;'>";
  
  html += "<div style='margin:15px 0;'>";
  html += "<label><input type='checkbox' name='enabled' " + String(mqttConfig.enabled ? "checked" : "") + "> MQTT aktivieren</label>";
  html += "</div>";
  
  html += "<div style='margin:15px 0;'>";
  html += "<label><b>MQTT Broker IP:</b></label><br>";
  html += "<input type='text' name='server' value='" + mqttConfig.server + "' style='width:100%;padding:5px;background:#1a1a1a;border:1px solid #333;color:#eee;border-radius:3px;'>";
  html += "</div>";
  
  html += "<div style='margin:15px 0;'>";
  html += "<label><b>Port:</b></label><br>";
  html += "<input type='number' name='port' value='" + String(mqttConfig.port) + "' style='width:100%;padding:5px;background:#1a1a1a;border:1px solid #333;color:#eee;border-radius:3px;'>";
  html += "</div>";
  
  html += "<div style='margin:15px 0;'>";
  html += "<label><b>Benutzername:</b></label><br>";
  html += "<input type='text' name='user' value='" + mqttConfig.user + "' style='width:100%;padding:5px;background:#1a1a1a;border:1px solid #333;color:#eee;border-radius:3px;'>";
  html += "</div>";
  
  html += "<div style='margin:15px 0;'>";
  html += "<label><b>Passwort:</b></label><br>";
  html += "<input type='password' name='password' value='" + mqttConfig.password + "' style='width:100%;padding:5px;background:#1a1a1a;border:1px solid #333;color:#eee;border-radius:3px;'>";
  html += "</div>";
  
  html += "<div style='margin:20px 0;text-align:center;'>";
  html += "<button type='submit' class='btn btn-on' style='min-width:auto;padding:10px 30px;'>Speichern & Neu starten</button>";
  html += "</div>";
  
  html += "</form>";
  html += "</div>";
  
  html += getHTMLFooter();
  server.send(200, "text/html; charset=UTF-8", html);
}

void handleSaveMQTT() {
  mqttConfig.enabled = server.hasArg("enabled");
  mqttConfig.server = server.arg("server");
  mqttConfig.port = server.arg("port").toInt();
  mqttConfig.user = server.arg("user");
  mqttConfig.password = server.arg("password");
  
  preferences.putBool("mqtt_enabled", mqttConfig.enabled);
  preferences.putString("mqtt_server", mqttConfig.server);
  preferences.putInt("mqtt_port", mqttConfig.port);
  preferences.putString("mqtt_user", mqttConfig.user);
  preferences.putString("mqtt_pass", mqttConfig.password);
  
  String html = getHTMLHeader("mqtt");
  html += "<h3>✅ Einstellungen gespeichert!</h3>";
  html += "<div class='card'>";
  html += "<p style='text-align:center;padding:20px;'>";
  html += "MQTT-Konfiguration wurde gespeichert.<br><br>";
  html += "System wird neu gestartet...<br>";
  html += "Bitte warten Sie ca. 10 Sekunden.";
  html += "</p>";
  html += "</div>";
  html += "<script>";
  html += "setTimeout(function(){ window.location.href='/home'; }, 10000);";
  html += "</script>";
  html += getHTMLFooter();
  
  server.send(200, "text/html; charset=UTF-8", html);
  delay(1000);
  ESP.restart();
}
#endif

// ======================================================
// AC Dimmer-Funktionen (GPIO2, YYAC-3S)
// ======================================================
void setACDimmerBrightness(uint8_t brightness) {
  acDimmerBrightness = brightness;
  ledcWrite(PWM_CHANNEL_AC, brightness);
  Serial.println("AC Dimmer (YYAC-3S) Helligkeit: " + String(brightness) + " (" + String(brightness * 100 / 255) + "%)");
}

void handleACDimmer() {
  if (server.hasArg("brightness")) {
    int brightness = server.arg("brightness").toInt();
    if (brightness >= 0 && brightness <= 100) {
      uint8_t pwmValue = (brightness * 255) / 100;
      setACDimmerBrightness(pwmValue);
#ifdef MQTT_ENABLED
      publishACDimmerState();
#endif
    }
  }
  server.sendHeader("Location", "/");
  server.send(303);
}

// Berechne Helligkeit in Prozent basierend auf Dämmerungszeit (Minuten)
int berechneHelligkeit(int aktuelleMinute, int sunriseMinute, int sunsetMinute) {
  int minP = aussenMinPercent;
  int maxP = aussenMaxPercent;
  int daem = aussenDaemmerungMinutes;
  int dayMinutes = 24 * 60;

  // Helper: normalize minute to [0,1440)
  auto norm = [&](int m){ while(m < 0) m += dayMinutes; while(m >= dayMinutes) m -= dayMinutes; return m; };
  int sRise = norm(sunriseMinute);
  int sSet = norm(sunsetMinute);

  int morningStart = norm(sRise - daem);
  int morningEnd = sRise; // reach max at sunrise
  int eveningStart = sSet; // start dimming at sunset
  int eveningEnd = norm(sSet + daem);

  // If in full day range (after sunrise and before sunset) -> max
  bool inDay;
  if (sRise <= sSet) {
    inDay = (aktuelleMinute >= sRise && aktuelleMinute < sSet);
  } else {
    // Polar or wrap-around (rare) - treat accordingly
    inDay = !(aktuelleMinute >= sSet && aktuelleMinute < sRise);
  }
  if (inDay) return maxP;

  // Morning ramp (from morningStart .. morningEnd)
  if (morningStart <= morningEnd) {
    if (aktuelleMinute >= morningStart && aktuelleMinute <= morningEnd) {
      float frac = float(aktuelleMinute - morningStart) / float(max(1, morningEnd - morningStart));
      return minP + int(frac * (maxP - minP));
    }
  } else {
    // Wrapped morning interval
    if (aktuelleMinute >= morningStart || aktuelleMinute <= morningEnd) {
      int span = (dayMinutes - morningStart) + morningEnd;
      int rel = (aktuelleMinute >= morningStart) ? (aktuelleMinute - morningStart) : (dayMinutes - morningStart + aktuelleMinute);
      float frac = float(rel) / float(max(1, span));
      return minP + int(frac * (maxP - minP));
    }
  }

  // Evening ramp (from eveningStart .. eveningEnd)
  if (eveningStart <= eveningEnd) {
    if (aktuelleMinute >= eveningStart && aktuelleMinute <= eveningEnd) {
      float frac = float(aktuelleMinute - eveningStart) / float(max(1, eveningEnd - eveningStart));
      return maxP - int(frac * (maxP - minP));
    }
  } else {
    // Wrapped evening interval
    if (aktuelleMinute >= eveningStart || aktuelleMinute <= eveningEnd) {
      int span = (dayMinutes - eveningStart) + eveningEnd;
      int rel = (aktuelleMinute >= eveningStart) ? (aktuelleMinute - eveningStart) : (dayMinutes - eveningStart + aktuelleMinute);
      float frac = float(rel) / float(max(1, span));
      return maxP - int(frac * (maxP - minP));
    }
  }

  // Default: minimal
  return minP;
}

// Aktualisiert die Aussenlampe entsprechend Dämmerungsberechnung
void updateAussenlampe() {
  if (!aussenAutoEnabled) return;
  time_t now;
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) return;

  if (!todaySunTimes.valid) calculateSunTimes();

  int aktuelleMinute = timeinfo.tm_hour * 60 + timeinfo.tm_min;
  int sunriseMinute = todaySunTimes.sunriseHour * 60 + todaySunTimes.sunriseMinute;
  int sunsetMinute = todaySunTimes.sunsetHour * 60 + todaySunTimes.sunsetMinute;

  int percent = berechneHelligkeit(aktuelleMinute, sunriseMinute, sunsetMinute);
  int maxPWM = (1 << PWM_RESOLUTION) - 1;
  uint8_t pwmValue = (percent * maxPWM) / 100;

  if (pwmValue != acDimmerBrightness) {
    setACDimmerBrightness(pwmValue);
#ifdef MQTT_ENABLED
    publishACDimmerState();
#endif
  }
}

// HTTP-Handler um Aussenlampe-Einstellungen zu speichern
void handleSaveAussen() {
  // Expect POST form data: enabled (0/1), min, max, daem
  bool enabled = server.hasArg("enabled") && server.arg("enabled") == "1";
  int minv = server.hasArg("min") ? server.arg("min").toInt() : aussenMinPercent;
  int maxv = server.hasArg("max") ? server.arg("max").toInt() : aussenMaxPercent;
  int daem = server.hasArg("daem") ? server.arg("daem").toInt() : aussenDaemmerungMinutes;

  if (minv < 0) minv = 0; if (minv > 100) minv = 100;
  if (maxv < 0) maxv = 0; if (maxv > 100) maxv = 100;
  if (daem < 1) daem = 1; if (daem > 1440) daem = 1440;

  aussenAutoEnabled = enabled;
  aussenMinPercent = minv;
  aussenMaxPercent = maxv;
  aussenDaemmerungMinutes = daem;

  preferences.putBool("ac_auto", aussenAutoEnabled);
  preferences.putInt("ac_min", aussenMinPercent);
  preferences.putInt("ac_max", aussenMaxPercent);
  preferences.putInt("ac_daem", aussenDaemmerungMinutes);

  // Apply immediately
  updateAussenlampe();

  server.send(200, "application/json", "{\"success\":true}");
}

void handleSaveSpecial() {
  if (!server.hasArg("device") || !server.hasArg("name")) {
    server.send(400, "application/json", "{\"success\":false,\"error\":\"Missing parameters\"}");
    return;
  }
  
  int deviceIndex = server.arg("device").toInt();
  String newName = server.arg("name");
  bool newEnabled = server.hasArg("enabled") && server.arg("enabled") == "1";
  
  if (deviceIndex != 2) {
    server.send(400, "application/json", "{\"success\":false,\"error\":\"Invalid device index\"}");
    return;
  }
  
  if (newName.length() == 0 || newName.length() > 30) {
    server.send(400, "application/json", "{\"success\":false,\"error\":\"Name length must be 1-30 characters\"}");
    return;
  }
  
  // Storing config in the global WT32_EG namespace
  preferences.putString("ac_name", newName);
  preferences.putBool("ac_en", newEnabled);
  acDimmerName = newName;
  acDimmerHAEnabled = newEnabled;
  
  Serial.println("✅ AC Dimmer Config gespeichert: Name=" + newName + ", HA=" + String(newEnabled));
  
#ifdef MQTT_ENABLED
  if (mqttConfig.enabled && mqttClient.connected()) {
    Serial.println("🔄 MQTT Discovery wird neu gesendet...");
    sendHomeAssistantDiscovery();
  }
#endif
  
  String json = "{\"success\":true,\"device\":" + String(deviceIndex) + ",\"name\":\"" + newName + "\",\"deviceType\":\"AC Dimmer\",\"enabled\":" + String(newEnabled ? "true" : "false") + "}";
  server.send(200, "application/json", json);
}
