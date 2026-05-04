// ===== UNO: Receives trigger from ESP32 and controls the relay =====

// Relay module connections
const int RELAY_PIN = 7;               // Relay IN pin
const bool RELAY_ACTIVE_LOW = true;    // true for LOW-trigger relay modules (like SRD-05VDC)
const int TRIG_IN = 8;                 // Signal wire from ESP32 GPIO 4
const unsigned long UNLOCK_MS = 3000;  // Lock open time (milliseconds)

// Debounce guard (ignore extra pulses within this time)
const unsigned long RETRIGGER_GUARD_MS = 500;

unsigned long lastTriggerMs = 0;

// -------------------------- Setup --------------------------
void setup() {
  Serial.begin(115200);
  Serial.println("UNO Relay Controller Starting...");

  // Keep relay OFF at boot
  digitalWrite(RELAY_PIN, RELAY_ACTIVE_LOW ? HIGH : LOW);
  pinMode(RELAY_PIN, OUTPUT);

  // Trigger input — use internal pull-up, ESP32 pulls LOW to trigger
  pinMode(TRIG_IN, INPUT_PULLUP);

  Serial.println("Relay ready. Waiting for trigger from ESP32...");
}

// -------------------------- Helpers --------------------------
void relayOn() {
  digitalWrite(RELAY_PIN, RELAY_ACTIVE_LOW ? LOW : HIGH);
}
void relayOff() {
  digitalWrite(RELAY_PIN, RELAY_ACTIVE_LOW ? HIGH : LOW);
}

// -------------------------- Main Loop --------------------------
void loop() {
  // Check for LOW pulse from ESP32
  if (digitalRead(TRIG_IN) == LOW) {
    unsigned long now = millis();

    // Debounce guard: ignore repeated triggers within short period
    if (now - lastTriggerMs > RETRIGGER_GUARD_MS) {
      lastTriggerMs = now;

      Serial.println("Trigger received → Unlocking...");
      relayOn();
      delay(UNLOCK_MS);
      relayOff();
      Serial.println("Lock closed again.");
    }

    // Wait until the ESP32 line returns HIGH (end of pulse)
    while (digitalRead(TRIG_IN) == LOW) {
      delay(1);
    }
  }
}
