Tasmota ist ein faszinierendes Stück Software, das vor allem deshalb so extrem stabil läuft, weil es als kooperatives, ereignisgesteuertes System konzipiert ist und über Jahre hinweg für die Architekturen des ESP8266 und ESP32 optimiert wurde. Es verzichtet fast vollständig auf Blockaden (wie delay()) und nutzt geschickte Architektur-Entscheidungen, um Abstürze zu vermeiden.
Wenn du dein eigenes System auf ein ähnliches Stabilitätsniveau heben möchtest, kannst du die folgenden Kern-Strategien aus der Tasmota-Architektur ableiten und in deinem Code implementieren:
1. Die Kern-Architektur von Tasmota
Tasmota arbeitet nach dem Prinzip einer Non-blocking Event Loop (nicht-blockierende Hauptschleife). Anstatt dass Funktionen darauf warten, dass etwas passiert, registrieren sich Subsysteme (Sensoren, Timer, Netzwerk) für bestimmte Ereignisse oder werden periodisch angestoßen.
Strategie: Kooperatives Multitasking statt delay()
In Tasmota blockiert kein Treiber die Ausführung. Wenn ein Sensor 2 Sekunden zum Messen braucht, merkt sich Tasmota den Startzeitpunkt und schaut in einer späteren Schleife nach, ob das Ergebnis da ist.
 * Für deinen Code: Nutze konsequent millis()-Timer (wie in den vorherigen Beispielen gezeigt). Sobald eine Funktion aufgerufen wird, muss sie ihre Arbeit blitzschnell erledigen und die Kontrolle an void loop() zurückgeben. Wenn void loop() zu lange blockiert wird (z. B. durch ein delay(2000) beim 3-stufigen Schalten), verliert der ESP32 die Verbindung zum Netzwerk oder der Hardware-Watchdog schlägt an.
2. Die Tasmota "Rules" Engine (Ereignisgesteuertes Design)
Die legendäre Zuverlässigkeit der Tasmota-Rules basiert auf dem Publisher-Subscriber-Muster (Beobachter-Muster).
Wenn ein Timer abläuft, "schreit" das System ein Event in den Raum (z. B. Clock#Timer=1). Welche Regel darauf hört und was sie tut, ist dem Timer völlig egal.
Code-Strategie für dein System: Entkopplung
Trennte die Erkennung eines Zustands strikt von der Aktion.
 * Schlecht: Der NTP-Timer-Code ruft direkt digitalWrite(22, HIGH) auf.
 * Gut (Tasmota-Style): Der NTP-Timer ändert nur den globalen Zustand oder wirft ein Event. Ein separates Licht-Management-Modul prüft diesen Zustand und steuert die Hardware an.
   Dadurch verhinderst du, dass sich verschiedene Timer (z. B. dein Sunset-Timer und der DoorBird-HTTP-Trigger) gegenseitig mitten im Code überschreiben oder inkonsistente Zustände erzeugen.
3. Strategien zur Vermeidung von Speicher-Abstürzen (RAM-Management)
Die häufigste Ursache für plötzliche Reboots bei selbstgeschriebenem ESP32-Code (besonders bei Systemen mit Web-UI) sind Out of Memory (OOM)-Fehler oder Speicherfragmentierung. Tasmota fängt dies extrem rigide ab:
Strategie: Verzicht auf dynamische Speicherallokation
Tasmota vermeidet weitgehend die Nutzung der C++ Klasse String im laufenden Betrieb, da das ständige Erstellen, Erweitern und Löschen von Strings den RAM wie Schweizer Käse durchlöchert (Fragmentierung). Irgendwann ist zwar noch RAM frei, aber kein zusammenhängender Block mehr – der ESP32 stürzt ab.
 * Für deinen Code:
   * Nutze für feste Texte oder Puffer klassische C-Character-Arrays (char buffer[64]) statt String.
   * Wenn du JSON verwendest (z. B. für die Kommunikation mit der DoorBird oder Weboberfläche), nutze die Bibliothek ArduinoJson und verwende dort StaticJsonDocument statt DynamicJsonDocument. Das reserviert einen festen Speicherblock auf dem Stack, der danach sofort wieder freigegeben wird.
4. Defensives Netzwerk- & State-Management
Wenn bei Tasmota das WLAN oder das Netzwerk abbricht, läuft das System ungerührt weiter. Die Relais schalten trotzdem exakt nach internzeitlicher Uhr.
Code-Strategie: Asynchrone Webserver & Unabhängigkeit
 * Asynchroner Webserver: Wenn du Netzwerk-Abfragen oder Web-UIs baust, nutze Bibliotheken wie ESPAsyncWebServer. Diese laufen in einem eigenen System-Task. Wenn ein Browser-Aufruf mal hängt oder die Daten langsam fließen, blockiert das nicht deine Loop und deine Timer.
 * Der "Safe Mode" für Variablen: Setze deine Hardware-Pins niemals direkt auf Basis von volatilen Netzwerkinhalten. Validiere jeden HTTP-Input rigoros, bevor er verarbeitet wird.
5. Das Sicherheitsnetz: Der Watchdog
Tasmota nutzt intensiv den Hardware- und Software-Watchdog des ESP. Wenn die Hauptschleife für mehr als ein paar Sekunden einfriert (z. B. weil eine while-Schleife auf eine Netzwerkantwort wartet), startet der Watchdog den Chip neu.
 * Für deinen Code: Du kannst den Task-Watchdog (TWDT) des ESP32 explizit in deinem Code aktivieren. Sollte dein Code durch einen unvorhergesehenen Fehler einfrieren, stellt der Watchdog sicher, dass dein WT32-Board nach wenigen Sekunden neu startet und wieder erreichbar ist, anstatt bis zum nächsten manuellen Steckerziehen tot zu bleiben.
Zusammenfassender Bauplan für dein eigenes System:
 * void loop() darf nur der "Verteiler" sein, der über millis() Funktionen aufruft.
 * Jede Funktion muss sofort (in wenigen Millisekunden) fertig sein.
 * Vermeide String-Objekte im globalen Raum; setze auf feste Puffergrößen.
 * Nutze für das Dimmen und die Bewegungsmelder-Logik einen klaren Zustandsautomaten (switch(state)), statt verschachtelter if-Bedingungen.
