import serial
import time
import sys

# --- KONFIGURATION ---
SERIAL_PORT = '/dev/cu.usbserial-0001' 
BAUD_RATE = 9600

ser = None

def init_serial():
    global ser
    try:
        ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1)
        print(f"✓ Verbunden mit {SERIAL_PORT}")
        return True
    except serial.SerialException as e:
        print(f"✗ Fehler: Keine Verbindung zu {SERIAL_PORT}. ({e})")
        return False

def send_pure_command(command_bytes, description):
    """Sendet einen Steuerbefehl und zeigt die exakten Hex-Bytes an."""
    if not ser:
        return False
    try:
        ser.reset_input_buffer()
        ser.write(bytes(command_bytes))
        # Hier siehst du die exakten Bytes im Terminal:
        hex_string = ' '.join([f'0x{b:02X}' for b in command_bytes])
        print(f"→ Gesendet ({description}): {hex_string}")
        return True
    except Exception as e:
        print(f"✗ Fehler beim Senden von {description}: {e}")
        return False

def play_track_by_index(track_number):
    """Spielt einen Track per Index (Befehl 0x07)."""
    high_byte = (track_number >> 8) & 0xFF
    low_byte = track_number & 0xFF
    cmd = [0xAA, 0x07, 0x02, high_byte, low_byte]
    checksum = sum(cmd) & 0xFF
    cmd.append(checksum)
    return send_pure_command(cmd, f"Play Track {track_number}")

def set_volume(volume):
    """Setzt die Lautstärke (0-30) und berechnet die Checksumme."""
    if volume < 0 or volume > 30:
        print("✗ Lautstärke muss zwischen 0 und 30 liegen!")
        return False
    
    # Aufbau des Befehls:
    # 0xAA = Start-Byte
    # 0x13 = Befehl für Lautstärke
    # 0x01 = Länge des Daten-Bytes (1 Byte)
    # volume = Die Lautstärke als Zahl (0 bis 30)
    cmd = [0xAA, 0x13, 0x01, volume]
    
    # Checksumme berechnen (Summe aller vorherigen Bytes)
    checksum = sum(cmd) & 0xFF
    cmd.append(checksum)
    
    return send_pure_command(cmd, f"Volume {volume}")

def pause_playback():
    return send_pure_command([0xAA, 0x03, 0x00, 0xAD], "Pause")

def stop_playback():
    return send_pure_command([0xAA, 0x04, 0x00, 0xAE], "Stop")

def get_song_count():
    if not ser:
        return None
    try:
        cmd = [0xAA, 0x0C, 0x00, 0xB6]
        ser.reset_input_buffer()
        ser.write(bytes(cmd))
        print("🔍 Sende Song-Abfrage...")
        time.sleep(0.1)
        if ser.in_waiting > 0:
            response = ser.read(ser.in_waiting)
            if len(response) >= 5 and response[1] == 0x0C:
                song_count = (response[3] << 8) + response[4]
                print(f"✓ {song_count} MP3-Dateien gefunden!")
                return song_count
        print("⚠ Modul hat nicht wie erwartet geantwortet.")
        return None
    except Exception as e:
        print(f"✗ Fehler bei Abfrage: {e}")
        return None

def run_volume_verification():
    """Gibt die exakten Hex-Befehle für wichtige Lautstärkestufen aus."""
    print("\n--- LAUTSTÄRKE VERIFIKATIONSTABELLE ---")
    print("Hier sind die exakten Befehlsketten für deine Dokumentation:")
    
    # Wir testen markante Stufen: 0 (Mute), 5, 10, 15, 20, 25, 30 (Max)
    test_levels = [0, 5, 10, 15, 20, 25, 30]
    
    for vol in test_levels:
        cmd = [0xAA, 0x13, 0x01, vol]
        checksum = sum(cmd) & 0xFF
        cmd.append(checksum)
        
        hex_formatted = ' '.join([f'{b:02X}' for b in cmd])
        print(f"Lautstärke {vol:2d}/30  ->  Bytes: {hex_formatted}  (Checksumme: {checksum:02X})")
    print("-" * 40)

if __name__ == "__main__":
    if not init_serial():
        sys.exit(1)
        
    track_count = get_song_count()
    time.sleep(0.2)
    
    set_volume(20)
    time.sleep(0.2)
    
    print("\nBereit! Tasten: '1-28' für Songs, 'p' = Pause, 's' = Stop, 'v' = Lautstärke ändern.")
    print("Tippe 'vtest' ein, um alle Hex-Befehle für die Lautstärken anzuzeigen!")
    
    try:
        while True:
            user_input = input("\nBefehl > ").strip().lower()
            if user_input == 'q':
                break
            elif user_input == 'p':
                pause_playback()
            elif user_input == 's':
                stop_playback()
            elif user_input == 'vtest':
                run_volume_verification()
            elif user_input == 'v':
                try:
                    vol = int(input("Neue Lautstärke (0-30): "))
                    set_volume(vol)
                except ValueError:
                    print("Ungültige Eingabe!")
            else:
                try:
                    track = int(user_input)
                    play_track_by_index(track)
                except ValueError:
                    print("Ungültiger Befehl!")
    finally:
        if ser and ser.is_open:
            ser.close()
            print("Verbindung geschlossen.")
