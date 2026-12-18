// ╔══════════════════════════════════════════════════════════════════════════════╗
// ║                    WT32_EG - Network Setup (Ethernet Only)                   ║
// ╚══════════════════════════════════════════════════════════════════════════════╝

#include <WebServer.h>
#include <ETH.h>
#include "config.h"

// Externe Referenzen
extern WebServer server;

// Ethernet Status
bool ethConnected = false;

// Funktionsprototypen
void initNetworking();

// ======================================================
// Network Initialisierung (Ethernet Only)
// ⚠️  ETHERNET GPIO KONFIGURATION - NIEMALS ÄNDERN! ⚠️
// ======================================================
void initNetworking() {
  Serial.println("=== Network Setup (Ethernet Only) ===");

  // ETH.begin() ohne Parameter verwendet die WT32-ETH01 Board-Defaults.
  ETH.begin();

#ifdef ETH_USE_STATIC_IP
  IPAddress dns1(8, 8, 8, 8);
  IPAddress dns2(192, 168, 178, 1);
  ETH.config(ETH_STATIC_IP, ETH_GATEWAY, ETH_SUBNET, dns1, dns2);
  Serial.println("📌 Statische Ethernet-Konfiguration angefordert");
#else
  Serial.println("📡 Ethernet wartet auf Link und DHCP-Adresse");
#endif

  const unsigned long networkStartupTimeoutMs = 10000;
  const unsigned long startupStartedAt = millis();
  while (millis() - startupStartedAt < networkStartupTimeoutMs &&
         (!ETH.linkUp() || ETH.localIP() == IPAddress(0, 0, 0, 0))) {
    delay(100);
  }

  const bool linkUp = ETH.linkUp();
  const IPAddress localIP = ETH.localIP();
  ethConnected = linkUp && localIP != IPAddress(0, 0, 0, 0);

  if (!linkUp) {
    Serial.println("❌ Ethernet-Link nach 10 Sekunden nicht verfügbar; fahre offline fort.");
  } else if (localIP == IPAddress(0, 0, 0, 0)) {
#ifdef ETH_USE_STATIC_IP
    Serial.println("❌ Ethernet-Link steht, aber die statische IP wurde nicht aktiviert.");
#else
    Serial.println("❌ Ethernet-Link steht, aber DHCP lieferte innerhalb von 10 Sekunden keine IP.");
#endif
  } else {
#ifdef ETH_USE_STATIC_IP
    Serial.println("✅ Statische Ethernet-IP aktiv");
#else
    Serial.println("✅ DHCP IP-Adresse erhalten");
#endif
    Serial.print("   IP: ");
    Serial.println(localIP);
    Serial.print("   MAC: ");
    Serial.println(ETH.macAddress());
    Serial.print("   Hostname: ");
    Serial.println(HOSTNAME);
    Serial.println("╔═══════════════════════════════════════╗");
    Serial.print("║  WEB-INTERFACE: http://");
    Serial.print(localIP);
    Serial.println("  ║");
    Serial.println("╚═══════════════════════════════════════╝");
  }
}
