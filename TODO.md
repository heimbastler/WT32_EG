Die Ansteuerung eines AC-Dimmers (Phasenanschnitt oder Phasenabschnitt) mit einem ESP32-basierten Board wie dem WT32 erfordert ein präzises Timing, da Wechselstrom (50\,\text{Hz} in Europa) gesteuert werden muss.
Ein typisches AC-Dimmer-Modul (z. B. von RobotDyn oder ähnlichen Herstellern) benötigt dafür zwei Steuerleitungen zum ESP32:
 * Zero-Crossing (ZC) / Nulldurchgangsdetektion: Informiert den ESP32 exakt in dem Moment, in dem die Sinuskurve der Netzspannung die 0\,\text{V}-Linie kreuzt (alle 10\,\text{ms} bei 50\,\text{Hz}). Dies muss zwingend an einen Interrupt-fähigen GPIO angeschlossen werden.
 * DIM / GATE (PWM): Über diesen Pin zündet der ESP32 den Triac des Dimmers. Je länger der ESP32 nach dem Nulldurchgang wartet, bevor er den Pin auf HIGH zieht, desto weniger Energie fließt zum Leuchtmittel (Phasenanschnitt).
1. Die Hardware-Verkabelung
Da du ein WT32-Board nutzt (oft das WT32-ETH01 mit Ethernet oder WT32-SC01 mit Display), musst du freie, Interrupt-fähige GPIOs wählen.
| Dimmer-Modul Pin | WT32 GPIO (Beispiel) | Beschreibung |
|---|---|---|
| VCC | 5V (oder 3.3V je nach Modul) | Spannungsversorgung des Optokopplers |
| GND | GND | Gemeinsame Masse |
| Z-C (Zero Cross) | GPIO 39 (bzw. ein freier Input-Pin mit Interrupt-Support) | Meldet den Nulldurchgang an das Board |
| DIM / GATE | GPIO 22 (oder dein bisheriger Relais-Pin) | Steuert das Zünden des Triacs |
> ⚠️ ACHTUNG NETZSPANNUNG: Die AC-Seite des Moduls (AC-IN und LOAD) führt lebensgefährliche 230\,\text{V} Wechselspannung. Achte peinlichst genau auf Berührungsschutz und saubere Trennung zwischen der Niederspannungsseite (ESP32) und der Hochspannungsseite!
> 
2. Die Software-Ansteuerung
Da du deinen eigenen C++ Code nutzt, ist die Verwendung einer fertigen, stabilen Library extrem ratsam. Die manuelle Berechnung von Interrupts und Timer-Delays per Hand blockiert schnell andere Prozesse (wie WLAN/Ethernet oder Webserver) auf dem ESP32.
Die etablierteste Library für ESP32 ist RBDdimmer (von RobotDyn). Sie lagert die präzise Timer-Arbeit im Hintergrund aus.
Einbindung im Code (PlatformIO / Arduino IDE)
Füge die Library RBDdimmer zu deinem Projekt hinzu (z.B. in der platformio.ini unter lib_deps = RobotDyn DoubleDimmer oder direkt über die Bibliotheksverwaltung).
Hier ist das Grundgerüst, wie du den Dimmer im Code initialisierst und die von dir gewünschten Dimm-Werte (0 bis 100 %) setzt:
#include <Arduino.h>
#include <RBDdimmer.h>

#define zeroCrossPin  39  // Z-C Pin am WT32 (Interrupt-fähig)
#define pulsePin      22  // GATE/DIM Pin zum Triac (dein altes Relais 22)

// Initialisierung des Dimmers
dimmerLamp dimmer(pulsePin, zeroCrossPin); 

int targetDimValue = 0;   // Zielwert (0 - 100%)
int currentDimValue = 0;  // Aktueller Wert beim Faden

void setup() {
    Serial.begin(115200);
    
    // Dimmer starten
    dimmer.begin(NORMAL_MODE, ON); 
    dimmer.setPower(0); // Standardmäßig aus
    Serial.println("AC Dimmer initialisiert.");
}

void loop() {
    // Beispiel für ein softes Faden (Fading-Logik aus der vorherigen Antwort)
    static unsigned long lastFadeMillis = 0;
    if (millis() - lastFadeMillis >= 30) { // Alle 30ms einen Schritt faden
        lastFadeMillis = millis();
        
        if (currentDimValue < targetDimValue) {
            currentDimValue++;
            dimmer.setPower(currentDimValue); // Wert an die Hardware senden
        } else if (currentDimValue > targetDimValue) {
            currentDimValue--;
            dimmer.setPower(currentDimValue); // Wert an die Hardware senden
        }
    }

    // Hier läuft dein restlicher Code (NTP, Webserver, Doorbird-Trigger)
}

3. Besonderheit bei LED-Leuchtmitteln
Wenn du eine dimmbare 230V-LED-Birne nutzt, verhalten sich Triac-Dimmer manchmal etwas unlinear:
 * Mindesthelligkeit (Min-Power): LEDs leuchten oft erst ab ca. 15\,\% bis 20\,\% Dimmwert stabil. Setzt du den Wert darunter, fangen sie an zu flackern oder gehen ganz aus.
 * Schnittstelle im Code begrenzen: Du solltest in deiner Software den Dimmbereich einschränken, damit deine "20% Dimmstufe" nicht im unschönen Flackerbereich liegt:
   // Begrenzt den Wert auf einen stabilen Arbeitsbereich der LED
int safeValue = map(currentDimValue, 0, 100, 18, 95); 
dimmer.setPower(safeValue);

