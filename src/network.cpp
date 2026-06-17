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
  
  // ✅ GEPRÜFT & FUNKTIONIEREND
  // ETH.begin() ohne Parameter verwendet WT32-ETH01 Board-Defaults
  // Hardware-reservierte GPIOs: 0, 18, 19, 21, 22, 23, 25, 26, 27
  // 🔴 NIEMALS mit manuellen GPIO-Parametern aufrufen!
  ETH.begin();
  
  Serial.println("Warte auf Ethernet-Verbindung...");
  delay(2000);
  
  // Prüfen ob Ethernet verbunden ist
  if (ETH.linkUp()) {
    Serial.println("✅ Ethernet Kabel erkannt");
    ethConnected = true;
    
    #ifdef ETH_USE_STATIC_IP
    // DNS-Server für Namensauflösung (wichtig für NTP!)
    IPAddress dns1(8, 8, 8, 8);        // Google DNS
    IPAddress dns2(192, 168, 178, 1);  // Router DNS
    ETH.config(ETH_STATIC_IP, ETH_GATEWAY, ETH_SUBNET, dns1, dns2);
    Serial.println("📌 Ethernet: Statische IP konfiguriert");
    Serial.print("   IP: ");
    Serial.println(ETH.localIP());
    Serial.print("   Gateway: ");
    Serial.println(ETH_GATEWAY);
    Serial.print("   DNS: 8.8.8.8, 192.168.178.1");
    Serial.println();
    #else
    // Warte auf DHCP IP-Zuweisung
    int timeout = 0;
    while (ETH.localIP() == IPAddress(0, 0, 0, 0) && timeout < 20) {
      delay(500);
      Serial.print(".");
      timeout++;
    }
    Serial.println();
    
    if (ETH.localIP() != IPAddress(0, 0, 0, 0)) {
      Serial.println("✅ DHCP IP-Adresse erhalten");
      Serial.print("   IP: ");
      Serial.println(ETH.localIP());
      Serial.print("   MAC: ");
      Serial.println(ETH.macAddress());
      Serial.print("   Hostname: ");
      Serial.println(HOSTNAME);
      Serial.println();
      Serial.println("╔═══════════════════════════════════════╗");
      Serial.print("║  WEB-INTERFACE: http://");
      Serial.print(ETH.localIP());
      Serial.println("  ║");
      Serial.println("╚═══════════════════════════════════════╝");
    } else {
      Serial.println("❌ FEHLER: Keine DHCP IP-Adresse erhalten!");
    }
    #endif
  } else {
    Serial.println("❌ FEHLER: Kein Ethernet Kabel erkannt!");
    Serial.println("   Bitte Ethernet-Kabel anschließen und neu starten.");
    ethConnected = false;
  }
}
