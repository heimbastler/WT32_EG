#!/bin/sh
set -eu

if [ "$#" -gt 1 ]; then
  printf 'Usage: sh %s [preview.html]\n' "$0" >&2
  exit 2
fi

root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -f -- "$tmp/check.cpp" "$tmp/check"; rmdir "$tmp"' EXIT

cat > "$tmp/check.cpp" <<'CPP'
#include <cassert>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#define PROGMEM
#define PSTR(s) (s)
#define FPSTR(s) (s)
#define F(s) (s)
#define CONTENT_LENGTH_UNKNOWN ((size_t)-1)

class String {
 public:
  std::string value;
  String() = default;
  String(const char *s) : value(s) {}
  String(const std::string &s) : value(s) {}
  String(int n) : value(std::to_string(n)) {}
  void reserve(size_t n) { value.reserve(n); }
  void concat(const char *s, size_t n) { value.append(s, n); }
  char operator[](size_t i) const { return value[i]; }
  unsigned int length() const { return value.size(); }
  const char *c_str() const { return value.c_str(); }
  long toInt() const { return std::strtol(value.c_str(), nullptr, 10); }
  String &operator+=(char c) { value += c; return *this; }
  String &operator+=(const char *s) { value += s; return *this; }
  String &operator+=(const String &s) { value += s.value; return *this; }
  friend String operator+(const String &a, const String &b) { return a.value + b.value; }
  friend bool operator==(const String &a, const String &b) { return a.value == b.value; }
  friend bool operator!=(const String &a, const String &b) { return !(a == b); }
};

struct FakePreferences {
  std::map<std::string, String> strings;
  std::map<std::string, bool> bools;
  bool failWrites = false;
  String getString(const char *key, const String &fallback) {
    return strings.count(key) ? strings.at(key) : fallback;
  }
  bool getBool(const char *key, bool fallback) {
    return bools.count(key) ? bools.at(key) : fallback;
  }
  size_t putString(const char *key, const String &value) {
    if (failWrites || std::string(key).size() > 15) return 0;
    strings[key] = value;
    return value.length();
  }
  size_t putBool(const char *key, bool value) {
    if (failWrites || std::string(key).size() > 15) return 0;
    bools[key] = value;
    return 1;
  }
} preferences;
struct FakeSerial {
  std::vector<std::string> messages;
  template<typename... Args> void printf(const char *, Args...) {}
  void println(const char *text) { messages.push_back(text); }
  void println(const String &text) { messages.push_back(text.value); }
} Serial;
#ifdef MQTT_ENABLED
struct { bool enabled = false; } mqttConfig;
struct FakeMqtt {
  struct Message { std::string topic; std::string payload; bool retained; };
  std::vector<Message> messages;
  bool fail = false;
  bool connected() { return true; }
  bool publish(const char *topic, const char *payload, bool retained) {
    messages.push_back({topic, payload, retained});
    return !fail && 5 + 2 + std::string(topic).size() + std::string(payload).size() <= 1024;
  }
} mqttClient;
const char *MQTT_DISCOVERY_PREFIX = "homeassistant";
const char *MQTT_BASE_TOPIC = "WT32_EG";
#endif

struct FakeEthernet {
  FakeEthernet localIP() { return *this; }
  String toString() { return "192.0.2.1"; }
  String macAddress() { return "00:00:00:00:00:00"; }
} ETH;

struct FakeServer {
  std::string html;
  std::string json;
  std::string text;
  int statusCode = 0;
  std::map<std::string, String> args;
  bool hasArg(const char *name) { return args.count(name) != 0; }
  String arg(const char *name) { return hasArg(name) ? args.at(name) : String(); }
  size_t contentLength = 0;
  int chunks = 0;
  int flashChunks = 0;
  bool finalized = false;
  void sendHeader(const char *name, const char *value) {
    assert(std::string(name) == "Cache-Control");
    assert(std::string(value) == "no-store");
  }
  void setContentLength(size_t length) { contentLength = length; }
  void send_P(int status, const char *type, const char *body) {
    assert(status == 200);
    assert(std::string(type) == "text/html; charset=UTF-8");
    html += body;
    ++flashChunks;
  }
  void send(int status, const char *type, const String &body) {
    statusCode = status;
    assert(status == 200 || status == 400 || status == 500);
    if (std::string(type) == "text/html; charset=UTF-8") html = body.value;
    else if (std::string(type) == "application/json") json = body.value;
    else if (std::string(type) == "text/plain") text = body.value;
    else assert(false);
  }
  void sendContent(const String &body) {
    html += body.value;
    ++chunks;
  }
  void sendContent(const char *body) {
    html += body;
  }
  void sendContent_P(const char *body) {
    html += body;
    ++flashChunks;
  }
} server;

int relayState[8] = {0, 1, 0, 1, 0, 1, 0, 1};
String relayNames[8] = {"Lampe <Eingang>", "Relais & Licht", "R18", "R19 \"Süd\"", "R20", "R21", "R22", "R23"};
String acDimmerName = "AC <Dimmer> & \"West\"";
int acDimmerBrightness = 128;
String acDimmerNameUnused;
bool acDimmerHAEnabled = true;
String relayHATypes[8] = {"switch","switch","switch","switch","switch","switch","switch","switch"};
bool relayHAEnabled[8] = {true,true,true,true,true,true,true,true};
CPP

awk '
  /^struct SolarTimer \{/ { printing = 1 }
  printing { print }
  /^SolarTimer solarTimers\[MAX_SOLAR_TIMERS\];/ { exit }
' "$root/src/main.cpp" >> "$tmp/check.cpp"
awk '
  /^inline String escapeHTML/ { printing = 1 }
  printing { print }
  printing && /^}$/ { exit }
' "$root/src/html_utils.h" >> "$tmp/check.cpp"
awk '
  /^inline String escapeJSONString/ { printing = 1 }
  printing { print }
  printing && /^}$/ { exit }
' "$root/src/html_utils.h" >> "$tmp/check.cpp"
awk '
  /^inline bool parseStrictInteger/ { printing = 1 }
  /^inline bool parseStrictDouble/ { printing = 1 }
  /^#endif/ { exit }
  printing { print }
' "$root/src/index_validation.h" >> "$tmp/check.cpp"

# Compile the actual layout helpers and Home handler, not a second HTML template.
awk '
  /^static const char HTML_HEADER_START\[\]/ { printing = 1 }
  /^void handleRoot\(\) \{/ { printing = 0 }
  printing { print }
' "$root/src/main.cpp" >> "$tmp/check.cpp"
awk '
  /^void handleHome\(\) \{/ { printing = 1 }
  printing { print }
  printing && /^}/ { exit }
' "$root/src/main.cpp" >> "$tmp/check.cpp"
awk '
  /^void handleHomeState\(\) \{/ { printing = 1 }
  printing { print }
  printing && /^}/ { exit }
' "$root/src/main.cpp" >> "$tmp/check.cpp"
awk '
  /^void handleEdit\(\) \{/ { printing = 1 }
  printing { print }
  printing && /^}/ { exit }
' "$root/src/main.cpp" >> "$tmp/check.cpp"
cat >> "$tmp/check.cpp" <<'CPP'
void toggleRelay(int index) {
  assert(index >= 0 && index < 8);
  relayState[index] = relayState[index] ? 0 : 1;
}
CPP
awk '
  /^void handleToggle\(\) \{/ { printing = 1 }
  printing { print }
  printing && /^}/ { exit }
' "$root/src/main.cpp" >> "$tmp/check.cpp"
printf '#ifdef MQTT_ENABLED\n' >> "$tmp/check.cpp"
awk '
  /^void sendHomeAssistantDiscovery\(\) \{/ { printing = 1 }
  printing { print }
  printing && /^}/ { exit }
' "$root/src/main.cpp" >> "$tmp/check.cpp"
printf '#endif\n' >> "$tmp/check.cpp"
awk '
  /^void handleSaveName\(\) \{/ { printing = 1 }
  printing { print }
  printing && /^}/ { exit }
' "$root/src/main.cpp" >> "$tmp/check.cpp"
awk '
  /^void handleSaveTime\(\) \{/ { printing = 1 }
  printing { print }
  printing && /^}/ { exit }
' "$root/src/main.cpp" >> "$tmp/check.cpp"

cat >> "$tmp/check.cpp" <<'CPP'
size_t count(const std::string &text, const std::string &part) {
  size_t result = 0, pos = 0;
  while ((pos = text.find(part, pos)) != std::string::npos) {
    ++result;
    pos += part.size();
  }
  return result;
}

int main(int argc, char **argv) {
  int strictValue = -1;
  assert(!parseStrictInteger(String(""), strictValue));
  assert(!parseStrictInteger(String("-1"), strictValue) || strictValue == -1);
  assert(!parseStrictInteger(String("7x"), strictValue));
  assert(!parseStrictInteger(String("999999999999999999999999"), strictValue));
  assert(!parseStrictInteger(String("-999999999999999999999999"), strictValue));
  assert(!parseStrictInteger(String("2147483648"), strictValue));
  assert(parseStrictInteger(String("-2147483648"), strictValue) && strictValue == (-2147483647 - 1));
  assert(parseRange(String("7"), 0, 7, strictValue) && strictValue == 7);
  assert(!parseRange(String("-1"), 0, 7, strictValue));
  assert(!parseRange(String("8"), 0, 7, strictValue));
  assert(parseRange(String("1883"), 1, 65535, strictValue));
  assert(!parseRange(String("65536"), 1, 65535, strictValue));
  const char *tabs[] = {"home", "edit", "info", "time", "http", "sound", "update",
#ifdef MQTT_ENABLED
                       "mqtt",
#endif
  };
  for (const char *active : tabs) {
    const std::string html = getHTMLHeader(active).value + getHTMLFooter().value;
    assert(count(html, "class='tab active'") == 1);
    assert(count(html, "<a href='/") == sizeof(tabs) / sizeof(tabs[0]));
    for (const char *tab : tabs) {
      const std::string link = std::string("<a href='/") + tab + "' class='tab" +
          (std::string(tab) == active ? " active" : "") + "'>";
      assert(html.find(link) != std::string::npos);
    }
    assert(html.find("WT32-KG") == std::string::npos);
    assert(html.find("href='/espnow'") == std::string::npos);
    assert(html.find("href='/edit'") != std::string::npos);
    assert(html.find("</nav><div class='content'>") != std::string::npos);
  }
#ifndef MQTT_ENABLED
  assert(getHTMLHeader("home").value.find("href='/mqtt'") == std::string::npos);
#endif
  handleHome();
  for (int i = 0; i < 8; ++i) {
    assert(server.html.find("id='relay-" + std::to_string(i) + "'") != std::string::npos);
    assert(server.html.find("(R" + std::to_string(i + 16) + ")") != std::string::npos);
  }
  assert(count(server.html, "onclick='toggleRelay(") == 8);
  assert(server.html.find("id='acSlider'") != std::string::npos);
  assert(server.html.find("oninput='updateACDimmer(this.value,false)'") != std::string::npos);
  assert(server.html.find("onchange='updateACDimmer(this.value,true)'") != std::string::npos);
  assert(server.html.find("fetch('/toggle?relay='+r+'&ajax=1'") != std::string::npos);
  const std::string header = getHTMLHeader("home").value;
  assert(header.find(",250);") != std::string::npos);
  assert(header.find("setTimeout(function(){controller.abort();},5000)") != std::string::npos);
  assert(header.find("retries<1") != std::string::npos);
  assert(header.find("var wasOn=btn.classList.contains") == std::string::npos);
  assert(header.find("Invalid relay response") != std::string::npos);
  assert(header.find("Relais R'+(r+16)+' konnte nicht geschaltet werden.") != std::string::npos);
  assert(header.find("fetch('/home_state',{cache:'no-store',signal:controller.signal})") != std::string::npos);
  assert(header.find("setTimeout(function(){controller.abort();},5000)") != std::string::npos);
  assert(header.find("Math.min(homePollErrorDelay*2,8000)") != std::string::npos);
  assert(header.find("scheduleHomeState(success?1000:homePollDelay)") != std::string::npos);
  assert(header.find("relays.length===8") != std::string::npos);
  assert(header.find("Live-Status nicht erreichbar.") != std::string::npos);
  assert(server.html.find("id='home-status-error'") != std::string::npos);
  assert(server.html.find("Lampe &lt;Eingang&gt;") != std::string::npos);
  assert(server.html.find("Relais &amp; Licht") != std::string::npos);
  assert(server.html.find("AC &lt;Dimmer&gt; &amp; &quot;West&quot;") != std::string::npos);
  assert(server.html.find("<Eingang>") == std::string::npos);
  assert(escapeJSONString(String("A\\\"<&")).value == "A\\\\\\\"<&");
  assert(escapeJSONString(String(std::string("A\1B", 3))).value == "A\\u0001B");
  assert(server.contentLength == CONTENT_LENGTH_UNKNOWN);
  assert(server.chunks >= 8);
  assert(server.flashChunks >= 8);
  assert(server.html.find("</div></div></body></html>") != std::string::npos);
  handleEdit();
  assert(server.html.find("R16") != std::string::npos);
  assert(server.html.find("R23") != std::string::npos);
  assert(server.html.find("AC-Dimmer") != std::string::npos);
  handleHomeState();
  assert(server.json == "{\"relays\":[0,1,0,1,0,1,0,1],\"acBrightness\":50,\"acDimmerOn\":true}");
  for (int percent = 0; percent <= 100; ++percent) {
    acDimmerBrightness = percent * 255 / 100;
    handleHomeState();
    assert(server.json.find("\"acBrightness\":" + std::to_string(percent) + ",") != std::string::npos);
  }
  server.args.clear();
  server.args["relay"] = String("3");
  server.args["ajax"] = String("1");
  handleToggle();
  assert(server.json == "{\"success\":true,\"relay\":3,\"state\":0}");
  server.args.clear();
  server.args["relay"] = String("x");
  handleToggle();
  assert(server.text == "Ungültiger relay-Index");
  assert(server.statusCode == 400);
  server.args.clear();
  server.args["relay"] = "0";
  server.args["name"] = "Wohnzimmer";
  server.args["type"] = "light";
  server.args["enabled"] = "0";
  handleSaveName();
  assert(server.statusCode == 200);
  assert(preferences.getString("relay_16_hatype", "") == "light");
  assert(!preferences.getBool("relay_16_ha_en", true));
  server.args.erase("type");
  server.args.erase("enabled");
  server.args["name"] = "Wohnraum";
  handleSaveName();
  assert(server.statusCode == 200 && relayHATypes[0] == "light" && !relayHAEnabled[0]);
  preferences.failWrites = true;
  server.args["type"] = "switch";
  handleSaveName();
  assert(server.statusCode == 500 && relayHATypes[0] == "light");
  preferences.failWrites = false;
  server.args.clear();
  server.args["event"] = "2";
  server.args["relay"] = "16";
  server.args["action"] = "1";
  handleSaveTime();
  assert(server.statusCode == 400 && !solarTimers[0].active);
  server.args["timeHH"] = "24";
  server.args["timeMM"] = "0";
  server.args["timeSS"] = "0";
  handleSaveTime();
  assert(server.statusCode == 400 && !solarTimers[0].active);
  server.args["timeHH"] = "23";
  preferences.failWrites = true;
  handleSaveTime();
  assert(server.statusCode == 500 && !solarTimers[0].active);
  preferences.failWrites = false;
  handleSaveTime();
  assert(server.statusCode == 200 && solarTimers[0].active && solarTimers[0].absoluteHour == 23);
  server.args.clear();
  server.args["event"] = "0";
  server.args["relay"] = "23";
  server.args["action"] = "0";
  server.args["deltaSign"] = "invalid";
  server.args["deltaHH"] = "1";
  server.args["deltaMM"] = "2";
  server.args["deltaSS"] = "3";
  handleSaveTime();
  assert(server.statusCode == 400 && !solarTimers[1].active);
  server.args["deltaSign"] = "-";
  handleSaveTime();
  assert(server.statusCode == 200 && solarTimers[1].active && solarTimers[1].deltaSeconds == -3723);
  server.args["deltaSign"] = " ";
  handleSaveTime();
  assert(server.statusCode == 200 && solarTimers[2].active && solarTimers[2].deltaSeconds == 3723);
#ifdef MQTT_ENABLED
  mqttConfig.enabled = true;
  for (int i = 0; i < 8; ++i) {
    relayNames[i] = String(std::string(30, '\1'));
    relayHATypes[i] = i == 0 ? "light" : "switch";
    relayHAEnabled[i] = true;
  }
  acDimmerName = String(std::string(30, '\1'));
  acDimmerHAEnabled = true;
  mqttClient.messages.clear();
  Serial.messages.clear();
  sendHomeAssistantDiscovery();
  assert(mqttClient.messages.size() == 9);
  assert(mqttClient.messages[0].topic == "homeassistant/light/wt32eg_relay_16/config");
  assert(mqttClient.messages[1].topic == "homeassistant/switch/wt32eg_relay_17/config");
  assert(mqttClient.messages[8].topic == "homeassistant/light/wt32eg_ac_dimmer/config");
  for (const auto &message : mqttClient.messages) {
    assert(message.retained);
    assert(5 + 2 + message.topic.size() + message.payload.size() <= 1024);
    assert(message.payload.find("\\u0001") != std::string::npos);
  }
  for (const auto &message : Serial.messages) assert(message.find("❌") == std::string::npos);
  mqttClient.fail = true;
  Serial.messages.clear();
  sendHomeAssistantDiscovery();
  bool loggedFailure = false;
  for (const auto &message : Serial.messages) {
    if (message.find("konnte nicht veröffentlicht werden") != std::string::npos) loggedFailure = true;
  }
  assert(loggedFailure);
  mqttClient.fail = false;
#endif
  if (argc > 1 && argv[1][0]) {
    std::ofstream preview(argv[1]);
    preview << server.html;
    assert(preview.good());
  }
}
CPP

c++ -std=c++11 -Wall -Wextra -Werror "$tmp/check.cpp" -o "$tmp/check"
"$tmp/check"
c++ -std=c++11 -Wall -Wextra -Werror -DMQTT_ENABLED "$tmp/check.cpp" -o "$tmp/check"
"$tmp/check" "${1:-}"
printf 'Web layout and navigation: PASS (MQTT disabled/enabled)\n'
