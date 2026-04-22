/*
 * ============================================================
 *  SwaSemi IoT Industrial Data Logger — Firmware v4.1
 *  ASCII Protocol Sensor (Solar/Atmosphere)
 *  www.swasemi.in | Engineering Future Intelligence
 *
 *  CHANGES FROM v4:
 *  - Sensor MAX485 moved to UART1 (GPIO4 TX, GPIO5 RX)
 *    → frees UART0 (GPIO1/3) for USB Serial monitor
 *  - DE/RE pin added: GPIO2 → MAX485 DE + RE (tie both together)
 *  - SIM7672S on UART2: GPIO17(TX2) → SIM RXD, GPIO16(RX2) ← SIM TXD
 *  - Buttons: GPIO12, GPIO13, GPIO18, GPIO19
 *    (GPIO20 does NOT exist on ESP32 DevKit — use GPIO18 instead)
 *  - LEDs moved to GPIO25, GPIO26, GPIO27, GPIO32
 *  - Airtel SIM APN configured: airtelgprs.com
 *  - Step-by-step monitoring on both OLED and Serial monitor
 * ============================================================
 *
 *  ╔══════════════════════════════════════════════════════════╗
 *  ║  WIRING DIAGRAM — v4.1                                   ║
 *  ╠══════════════════════════════════════════════════════════╣
 *  ║  MAX485  →  ESP32 + Sensor                               ║
 *  ║  ─────────────────────────────────────────────────────   ║
 *  ║  MAX485 VCC  →  ESP32 VIN (5V from USB)                  ║
 *  ║  MAX485 GND  →  ESP32 GND (common ground)                ║
 *  ║  MAX485 DI   →  ESP32 GPIO4  (TX1 — sensor TX)          ║
 *  ║  MAX485 RO   →  ESP32 GPIO5  (RX1 — sensor RX)          ║
 *  ║  MAX485 DE   →  ESP32 GPIO2  ─┐ (tie DE and RE together)║
 *  ║  MAX485 RE   →  ESP32 GPIO2  ─┘                         ║
 *  ║  MAX485 A+   →  Sensor A+                                ║
 *  ║  MAX485 B-   →  Sensor B-                                ║
 *  ╠══════════════════════════════════════════════════════════╣
 *  ║  SIM7672S  →  ESP32 (UART2)                              ║
 *  ║  ─────────────────────────────────────────────────────   ║
 *  ║  SIM7672S RXD   →  ESP32 GPIO17 (TX2)                   ║
 *  ║  SIM7672S TXD   →  ESP32 GPIO16 (RX2)                   ║
 *  ║  SIM7672S PWRKEY→  ESP32 GPIO15                          ║
 *  ║  SIM7672S VCC   →  5V (dedicated supply, ≥2A)           ║
 *  ║  SIM7672S GND   →  Common GND                            ║
 *  ╠══════════════════════════════════════════════════════════╣
 *  ║  SSD1306 OLED  →  I2C                                    ║
 *  ║  ─────────────────────────────────────────────────────   ║
 *  ║  OLED VCC  →  ESP32 3.3V                                 ║
 *  ║  OLED GND  →  Common GND                                 ║
 *  ║  OLED SDA  →  ESP32 GPIO21                               ║
 *  ║  OLED SCL  →  ESP32 GPIO22                               ║
 *  ╠══════════════════════════════════════════════════════════╣
 *  ║  4 Buttons (Active LOW, common GND)                      ║
 *  ║  ─────────────────────────────────────────────────────   ║
 *  ║  Button UP    →  GPIO19  →  GND                          ║
 *  ║  Button DOWN  →  GPIO12  →  GND                          ║
 *  ║  Button MODE  →  GPIO13  →  GND                          ║
 *  ║  Button SEL   →  GPIO18  →  GND                          ║
 *  ║  ⚠ GPIO20 does NOT exist on ESP32 DevKit → use GPIO18   ║
 *  ╠══════════════════════════════════════════════════════════╣
 *  ║  Status LEDs (330Ω resistor in series to GND)            ║
 *  ║  ─────────────────────────────────────────────────────   ║
 *  ║  GPIO25  →  330Ω  →  GREEN  LED  →  GND  (Sensor OK)    ║
 *  ║  GPIO26  →  330Ω  →  BLUE   LED  →  GND  (MQTT sent)    ║
 *  ║  GPIO27  →  330Ω  →  RED    LED  →  GND  (Net error)    ║
 *  ║  GPIO32  →  330Ω  →  YELLOW LED  →  GND  (Sampling)     ║
 *  ╠══════════════════════════════════════════════════════════╣
 *  ║  FULL GPIO SUMMARY                                        ║
 *  ║  ─────────────────────────────────────────────────────   ║
 *  ║  GPIO1   TX0  →  USB Serial monitor (keep free)          ║
 *  ║  GPIO3   RX0  ←  USB Serial monitor (keep free)          ║
 *  ║  GPIO4   TX1  →  MAX485 DI  (sensor command out)         ║
 *  ║  GPIO5   RX1  ←  MAX485 RO  (sensor response in)         ║
 *  ║  GPIO2        →  MAX485 DE + RE (direction control)      ║
 *  ║  GPIO16  RX2  ←  SIM7672S TXD                            ║
 *  ║  GPIO17  TX2  →  SIM7672S RXD                            ║
 *  ║  GPIO15       →  SIM7672S PWRKEY                         ║
 *  ║  GPIO21  SDA  →  OLED SDA                                ║
 *  ║  GPIO22  SCL  →  OLED SCL                                ║
 *  ║  GPIO12       →  Button DOWN                             ║
 *  ║  GPIO13       →  Button MODE                             ║
 *  ║  GPIO18       →  Button SEL                              ║
 *  ║  GPIO19       →  Button UP                               ║
 *  ║  GPIO25       →  LED Green                               ║
 *  ║  GPIO26       →  LED Blue                                 ║
 *  ║  GPIO27       →  LED Red                                  ║
 *  ║  GPIO32       →  LED Yellow                               ║
 *  ║  3.3V         →  OLED VCC                                 ║
 *  ║  VIN (5V)     →  MAX485 VCC                              ║
 *  ║  5V ext       →  SIM7672S VCC  (separate supply!)        ║
 *  ║  GND          →  All GND (common)                        ║
 *  ╚══════════════════════════════════════════════════════════╝
 *
 *  LIBRARIES (install via Arduino Library Manager):
 *    - Adafruit SSD1306
 *    - Adafruit GFX Library
 * ============================================================
 */

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <time.h>

// ============================================================
//  USER CONFIGURATION
// ============================================================

#define MQTT_BROKER          "broker.emqx.io"
#define MQTT_PORT            1883
#define MQTT_KEEP_ALIVE      60

// Airtel SIM APN — try "airtelgprs.com" first.
// If that fails, try "airtel.net" or "airteliot.com"
#define APN                  "airtelgprs.com"

// Sensor protocol prefix/suffix — adjust address "??" / password "!!"
// if your sensor uses a specific device address or password.
#define CMD_PREFIX           "*[??!!"
#define CMD_SUFFIX           "]#"

#define SENSOR_BAUD          9600
#define SENSOR_TIMEOUT_MS    600   // ms to wait for each sensor response
#define SENSOR_CMD_DELAY_MS  80    // ms gap between consecutive commands

#define SAMPLING_DEFAULT     30
#define SAMPLING_MIN         10
#define SAMPLING_MAX         300
#define SAMPLING_STEP        10

#define DEVICE_ID_DEFAULT    1     // 0–99

// ============================================================
//  PIN DEFINITIONS
// ============================================================

// MAX485 — UART1 (moved from UART0 to free Serial monitor)
#define RS485_TX_PIN         4     // GPIO4  TX1 → MAX485 DI
#define RS485_RX_PIN         5     // GPIO5  RX1 ← MAX485 RO
#define RS485_DERE_PIN       2     // GPIO2  → MAX485 DE + RE (tie both to this pin)

// SIM7672S — UART2
#define SIM_TX_PIN           17    // GPIO17 TX2 → SIM7672S RXD
#define SIM_RX_PIN           16    // GPIO16 RX2 ← SIM7672S TXD
#define SIM_PWRKEY_PIN       15    // GPIO15 → SIM7672S PWRKEY

// OLED — I2C
#define OLED_SDA             21
#define OLED_SCL             22
#define OLED_I2C_ADDR        0x3C
#define OLED_WIDTH           128
#define OLED_HEIGHT          64

// Buttons — Active LOW, common GND
#define BTN_UP               19    // ▲ Increment / next value
#define BTN_DOWN             12    // ▼ Decrement / previous value
#define BTN_MODE             13    // Switch page / mode
#define BTN_SEL              18    // Select / confirm (was GPIO20 — DOES NOT EXIST on ESP32)

// Status LEDs — Active HIGH (330Ω to GND)
#define LED_GREEN            25    // Sensor read OK
#define LED_BLUE             26    // MQTT publish OK
#define LED_RED              27    // Network / LTE error
#define LED_YELLOW           32    // Sampling in progress

// ============================================================
//  OLED DISPLAY PAGES
//  BTN_MODE cycles through these pages on the OLED:
//    PAGE_LOG    : Scrolling boot/event log
//    PAGE_SENSOR : Live sensor values
//    PAGE_NETWORK: LTE + MQTT status
//    PAGE_DEVICE : Device ID + interval settings
//    PAGE_DETAILS: Version, SID, serial, constant
// ============================================================

enum DisplayPage {
    PAGE_LOG = 0,
    PAGE_SENSOR,
    PAGE_NETWORK,
    PAGE_DEVICE,
    PAGE_DETAILS,
    PAGE_COUNT
};

DisplayPage currentPage = PAGE_LOG;

// ============================================================
//  SCROLLING LOG (shown on PAGE_LOG and during boot)
// ============================================================

#define LOG_MAX  8
String   logBuf[LOG_MAX];
uint8_t  logCount = 0;
uint8_t  logScroll = 0;   // top line index when scrolling

// Add a message to both Serial monitor and the OLED log buffer
void logMsg(const String& msg) {
    Serial.println(msg);

    // Shift log up if full
    if (logCount < LOG_MAX) {
        logBuf[logCount++] = msg;
    } else {
        for (uint8_t i = 0; i < LOG_MAX - 1; i++) logBuf[i] = logBuf[i + 1];
        logBuf[LOG_MAX - 1] = msg;
    }
    logScroll = (logCount > 5) ? (logCount - 5) : 0;
}

// ============================================================
//  OBJECTS
// ============================================================

Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
HardwareSerial   sensorSerial(1);   // UART1 — MAX485 sensor
HardwareSerial   simSerial(2);      // UART2 — SIM7672S

// ============================================================
//  SENSOR DATA
// ============================================================

struct SensorData {
    String version;          // *[??!!A]#
    float  constant;         // *[??!!gcc]#
    float  radiation;        // *[??!!gsr]#  W/m²
    float  voltage;          // *[??!!gv1]#  V
    float  sunshineSec;      // *[??!!gsh]#
    float  sradThreshold;    // *[??!!gdm]#
    String sid;              // *[??!!CQQBC]#
    String serialNo;         // *[??!!srno]#
    bool   ok;
};

SensorData sData;

// ============================================================
//  RUNTIME STATE
// ============================================================

uint8_t      deviceID       = DEVICE_ID_DEFAULT;
uint16_t     sampleInterval = SAMPLING_DEFAULT;
bool         modeIsSampling = true;    // true=adjust interval, false=adjust ID

bool         networkOK      = false;
bool         mqttConnected  = false;
bool         mqttOK         = false;
int8_t       rssi           = 99;      // signal quality (lower=better, 99=no signal)
String       operatorName   = "---";

unsigned long lastSampleMs  = 0;
unsigned long lastBtnMs     = 0;
#define DEBOUNCE_MS  200

// ============================================================
//  UTILITY
// ============================================================

String deviceStr() {
    char b[20];
    snprintf(b, sizeof(b), "Device_ID%02d", deviceID);
    return String(b);
}

String mqttTopic()    { return deviceStr() + "/sensor/data"; }
String mqttClientID() { return "ESP32_" + deviceStr(); }

void led(uint8_t pin, bool on) { digitalWrite(pin, on ? HIGH : LOW); }

void blinkLed(uint8_t pin, uint8_t n, uint16_t ms) {
    for (uint8_t i = 0; i < n; i++) {
        digitalWrite(pin, HIGH); delay(ms);
        digitalWrite(pin, LOW);  delay(ms);
    }
}

// ============================================================
//  OLED RENDERING
// ============================================================

// Show the scrolling log — used during boot and on PAGE_LOG
void oledShowLog() {
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);

    // Title bar
    oled.setCursor(0, 0);
    oled.print("-- Log [");
    oled.print(logCount);
    oled.print(" msgs] --");

    // Up to 5 recent log lines (8px each, starting at y=12)
    uint8_t startIdx = (logCount > 5) ? (logCount - 5) : 0;
    for (uint8_t i = startIdx, row = 0; i < logCount && row < 5; i++, row++) {
        oled.setCursor(0, 12 + row * 10);
        // Truncate to 21 chars so it fits
        String line = logBuf[i];
        if (line.length() > 21) line = line.substring(0, 21);
        oled.print(line);
    }
    oled.display();
}

// Live sensor readings page
void oledShowSensor() {
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);

    oled.setCursor(0, 0);  oled.print("=== SENSOR DATA ===");

    oled.setCursor(0, 12);
    oled.print("Rad : ");
    if (sData.radiation >= 0) { oled.print(sData.radiation, 1); oled.print(" W/m2"); }
    else oled.print("---");

    oled.setCursor(0, 22);
    oled.print("Volt: ");
    if (sData.voltage >= 0) { oled.print(sData.voltage, 3); oled.print(" V"); }
    else oled.print("---");

    oled.setCursor(0, 32);
    oled.print("Sun : ");
    if (sData.sunshineSec >= 0) { oled.print(sData.sunshineSec, 0); oled.print(" s"); }
    else oled.print("---");

    oled.setCursor(0, 42);
    oled.print("Thr : ");
    if (sData.sradThreshold >= 0) { oled.print(sData.sradThreshold, 0); }
    else oled.print("---");

    oled.setCursor(0, 54);
    oled.print(sData.ok ? "[OK]" : "[ERR]");
    // Timestamp
    struct tm t;
    if (getLocalTime(&t)) {
        char buf[10];
        strftime(buf, sizeof(buf), " %H:%M:%S", &t);
        oled.print(buf);
    }

    oled.display();
}

// Network / LTE / MQTT status page
void oledShowNetwork() {
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);

    oled.setCursor(0,  0); oled.print("=== NETWORK ===");
    oled.setCursor(0, 12); oled.print("LTE : "); oled.print(networkOK ? "CONNECTED" : "NO SIGNAL");
    oled.setCursor(0, 22); oled.print("Op  : "); oled.print(operatorName);
    oled.setCursor(0, 32); oled.print("RSSI: ");
    if (rssi != 99) { oled.print(rssi); oled.print(" dBm"); }
    else oled.print("No signal");
    oled.setCursor(0, 42); oled.print("MQTT: ");
    if      (!networkOK)   oled.print("No LTE");
    else if (mqttConnected) oled.print(mqttOK ? "Published OK" : "Connected");
    else                   oled.print("Disconnected");
    oled.setCursor(0, 54); oled.print("APN : "); oled.print(APN);

    oled.display();
}

// Device settings page — editable with buttons
void oledShowDevice() {
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);

    oled.setCursor(0,  0); oled.print("=== DEVICE SETTINGS ===");
    oled.setCursor(0, 14); oled.print("Device ID : "); oled.print(deviceID);
    oled.setCursor(0, 24); oled.print("Interval  : "); oled.print(sampleInterval); oled.print("s");

    oled.setCursor(0, 38);
    oled.print("Edit: ");
    oled.print(modeIsSampling ? "> Interval" : "> Device ID");

    oled.setCursor(0, 50);
    oled.print("BTN_SEL = toggle edit");

    oled.display();
}

// Sensor meta details page
void oledShowDetails() {
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);

    oled.setCursor(0,  0); oled.print("=== SENSOR INFO ===");
    oled.setCursor(0, 12); oled.print("Ver : "); oled.print(sData.version);
    oled.setCursor(0, 22); oled.print("SID : "); oled.print(sData.sid);
    oled.setCursor(0, 32); oled.print("S/N : "); oled.print(sData.serialNo);
    oled.setCursor(0, 42); oled.print("K   : "); oled.print(sData.constant, 4);
    oled.setCursor(0, 54); oled.print("Broker: "); oled.print(MQTT_BROKER);

    oled.display();
}

// Page labels for the title bar
const char* pageLabel(DisplayPage p) {
    switch(p) {
        case PAGE_LOG:     return "LOG";
        case PAGE_SENSOR:  return "SENSOR";
        case PAGE_NETWORK: return "NETWORK";
        case PAGE_DEVICE:  return "DEVICE";
        case PAGE_DETAILS: return "INFO";
        default:           return "?";
    }
}

// Master display update — call continuously in loop()
void oledUpdate() {
    switch (currentPage) {
        case PAGE_LOG:     oledShowLog();     break;
        case PAGE_SENSOR:  oledShowSensor();  break;
        case PAGE_NETWORK: oledShowNetwork(); break;
        case PAGE_DEVICE:  oledShowDevice();  break;
        case PAGE_DETAILS: oledShowDetails(); break;
        default: break;
    }
}

// Boot splash helper — always writes to log buffer + shows on OLED
void oledBoot(const char* step, const char* detail = "") {
    String msg = String("[BOOT] ") + step;
    if (strlen(detail)) msg += String(" ") + detail;
    logMsg(msg);
    oledShowLog();
    delay(400);
}

// ============================================================
//  MAX485 DIRECTION CONTROL
// ============================================================

// Set DE/RE HIGH → transmit mode (ESP32 → sensor)
inline void rs485Tx() { digitalWrite(RS485_DERE_PIN, HIGH); delayMicroseconds(10); }

// Set DE/RE LOW  → receive mode (sensor → ESP32)
inline void rs485Rx() { delayMicroseconds(10); digitalWrite(RS485_DERE_PIN, LOW); }

// ============================================================
//  SENSOR ASCII PROTOCOL — UART1 via MAX485
// ============================================================

String sensorQuery(const String& cmd) {
    // Flush stale bytes
    while (sensorSerial.available()) sensorSerial.read();

    String fullCmd = String(CMD_PREFIX) + cmd + String(CMD_SUFFIX);

    // Switch MAX485 to transmit, send command, switch back to receive
    rs485Tx();
    sensorSerial.print(fullCmd);
    sensorSerial.flush();          // wait until all bytes are out
    rs485Rx();

    Serial.printf("  [SENSOR TX] %s\n", fullCmd.c_str());

    // Collect response until '#' or timeout
    String   resp  = "";
    uint32_t start = millis();
    while (millis() - start < SENSOR_TIMEOUT_MS) {
        while (sensorSerial.available()) {
            char c = (char)sensorSerial.read();
            resp += c;
            if (c == '#') goto done;
        }
    }
    done:
    resp.trim();
    Serial.printf("  [SENSOR RX] %s\n", resp.length() ? resp.c_str() : "<timeout>");
    return resp;
}

// Extract value between '=' and ']'
// e.g. "*[??!!gsr=850.5]#" → "850.5"
String parseValue(const String& resp) {
    int eq  = resp.indexOf('=');
    int brk = resp.indexOf(']', eq);
    if (eq == -1 || brk == -1 || brk <= eq + 1) return "";
    return resp.substring(eq + 1, brk);
}

// Query all 8 sensor fields, log each result
void readSensor() {
    logMsg("[SENSOR] Reading all fields...");
    bool allOK = true;
    String raw, val;

    // Helper lambda-style macro for float fields
    auto queryFloat = [&](const char* cmd, float& dest, const char* name) {
        delay(SENSOR_CMD_DELAY_MS);
        raw = sensorQuery(cmd);
        val = parseValue(raw);
        if (val.length()) {
            dest = val.toFloat();
            Serial.printf("  [OK] %s = %.3f\n", name, dest);
        } else {
            dest = -1.0f;
            allOK = false;
            Serial.printf("  [FAIL] %s — no response\n", name);
        }
    };

    auto queryStr = [&](const char* cmd, String& dest, const char* name) {
        delay(SENSOR_CMD_DELAY_MS);
        raw = sensorQuery(cmd);
        val = parseValue(raw);
        if (val.length()) {
            dest = val;
            Serial.printf("  [OK] %s = %s\n", name, val.c_str());
        } else {
            dest = "ERR";
            allOK = false;
            Serial.printf("  [FAIL] %s — no response\n", name);
        }
    };

    queryStr  ("A",     sData.version,       "Version");
    queryFloat("gcc",   sData.constant,      "Constant");
    queryFloat("gsr",   sData.radiation,     "Radiation");
    queryFloat("gv1",   sData.voltage,       "Voltage");
    queryFloat("gsh",   sData.sunshineSec,   "Sunshine");
    queryFloat("gdm",   sData.sradThreshold, "Threshold");
    queryStr  ("CQQBC", sData.sid,           "SID");
    queryStr  ("srno",  sData.serialNo,      "SerialNo");

    sData.ok = allOK;
    led(LED_GREEN, sData.ok);

    if (sData.ok) {
        logMsg("[SENSOR] All OK");
        Serial.printf("[SENSOR] Rad=%.2f W/m2  Volt=%.3fV  Sun=%.0fs\n",
                      sData.radiation, sData.voltage, sData.sunshineSec);
    } else {
        logMsg("[SENSOR] One/more ERR — check wiring");
    }
}

// ============================================================
//  SIM7672S AT COMMANDS — UART2
// ============================================================

// Send AT command, return response string, log both
String simAT(const String& cmd, uint16_t timeoutMs = 2000, bool logIt = true) {
    while (simSerial.available()) simSerial.read();
    simSerial.println(cmd);

    String   resp = "";
    uint32_t t    = millis();
    while (millis() - t < timeoutMs) {
        while (simSerial.available()) resp += (char)simSerial.read();
        if (resp.indexOf("OK")    != -1) break;
        if (resp.indexOf("ERROR") != -1) break;
        if (resp.indexOf(">")     != -1) break;
    }
    resp.trim();

    if (logIt) Serial.printf("[SIM] %s  =>  %s\n", cmd.c_str(), resp.c_str());
    return resp;
}

// Power on SIM7672S with detection of already-on state
void simPowerOn() {
    logMsg("[SIM] Probing power state...");
    simSerial.begin(115200, SERIAL_8N1, SIM_RX_PIN, SIM_TX_PIN);
    delay(500);

    // Check if module is already running
    simSerial.println("AT");
    delay(600);
    String probe = "";
    while (simSerial.available()) probe += (char)simSerial.read();

    if (probe.indexOf("OK") != -1) {
        logMsg("[SIM] Already ON — skip PWRKEY");
        Serial.println("[SIM] Module already powered on.");
        return;
    }

    logMsg("[SIM] Sending PWRKEY pulse...");
    Serial.println("[SIM] Module not responding — sending PWRKEY.");
    pinMode(SIM_PWRKEY_PIN, OUTPUT);
    digitalWrite(SIM_PWRKEY_PIN, LOW);
    delay(200);
    digitalWrite(SIM_PWRKEY_PIN, HIGH);
    delay(1500);
    digitalWrite(SIM_PWRKEY_PIN, LOW);
    delay(5000);    // wait for modem boot
    logMsg("[SIM] PWRKEY done. Waiting...");
}

// Detailed SIM diagnostics — logs each step
bool simDiagnostics() {
    logMsg("[SIM] Running diagnostics...");

    String r;

    // 1. Basic AT
    r = simAT("AT", 2000);
    logMsg(r.indexOf("OK") != -1 ? "[SIM] AT: OK" : "[SIM] AT: FAIL — check wiring");
    if (r.indexOf("OK") == -1) return false;

    simAT("ATE0", 1000);   // disable echo

    // 2. SIM card present?
    r = simAT("AT+CPIN?", 3000);
    if (r.indexOf("READY") != -1) {
        logMsg("[SIM] SIM card: READY");
    } else if (r.indexOf("NOT READY") != -1 || r.indexOf("ERROR") != -1) {
        logMsg("[SIM] SIM card: NOT FOUND!");
        Serial.println("[SIM] Check SIM insertion.");
        return false;
    } else {
        logMsg("[SIM] SIM: " + r.substring(0, 20));
    }

    // 3. IMSI (SIM identifier)
    r = simAT("AT+CIMI", 2000);
    Serial.printf("[SIM] IMSI: %s\n", r.c_str());

    // 4. Signal quality
    r = simAT("AT+CSQ", 2000);
    // Response: +CSQ: <rssi>,<ber>
    int idx = r.indexOf("+CSQ: ");
    if (idx != -1) {
        String csqVal = r.substring(idx + 6);
        rssi = csqVal.toInt();
        if (rssi == 99) {
            logMsg("[SIM] Signal: NO SIGNAL (99)");
        } else {
            // Convert CSQ to approximate dBm: dBm = -113 + 2*rssi
            int dBm = -113 + 2 * rssi;
            String sigMsg = "[SIM] CSQ=" + String(rssi) + " (" + String(dBm) + "dBm)";
            logMsg(sigMsg);
        }
    }

    // 5. Operator name
    r = simAT("AT+COPS?", 5000);
    if (r.indexOf("AIRTEL") != -1 || r.indexOf("airtel") != -1) {
        operatorName = "Airtel";
        logMsg("[SIM] Operator: Airtel OK");
    } else if (r.indexOf("+COPS:") != -1) {
        operatorName = r.substring(r.indexOf("+COPS:") + 6, r.indexOf("+COPS:") + 26);
        logMsg("[SIM] Op: " + operatorName);
    }

    return true;
}

// Set Airtel APN and activate PDP context
bool simSetAPN() {
    logMsg("[SIM] Setting Airtel APN...");
    String r;

    // Set network mode to LTE only + Cat-M1 for IoT
    simAT("AT+CNMP=38", 3000);        // 38 = LTE only
    simAT("AT+CMNB=1",  3000);        // 1  = Cat-M1
    delay(500);

    // Configure APN
    r = simAT("AT+CGDCONT=1,\"IP\",\"" + String(APN) + "\"", 3000);
    if (r.indexOf("OK") != -1) {
        logMsg("[SIM] APN set: " + String(APN));
    } else {
        logMsg("[SIM] APN set FAILED");
    }

    // Activate data context
    simAT("AT+CGACT=1,1", 5000);
    delay(1000);

    // Verify IP assigned
    r = simAT("AT+CGPADDR=1", 3000);
    Serial.printf("[SIM] IP: %s\n", r.c_str());
    if (r.indexOf("0.0.0.0") == -1 && r.indexOf("+CGPADDR") != -1) {
        logMsg("[SIM] IP assigned OK");
        return true;
    }

    logMsg("[SIM] No IP — check Airtel data");
    return false;
}

// Check LTE registration
bool simCheckNetwork() {
    logMsg("[SIM] Checking LTE registration...");
    String r;

    r = simAT("AT+CEREG?", 4000);
    networkOK = (r.indexOf(",1") != -1 || r.indexOf(",5") != -1);

    if (!networkOK) {
        r = simAT("AT+CGREG?", 4000);
        networkOK = (r.indexOf(",1") != -1 || r.indexOf(",5") != -1);
    }

    led(LED_RED, !networkOK);

    if (networkOK) {
        logMsg("[SIM] LTE registered!");
        simSetAPN();
    } else {
        logMsg("[SIM] NOT registered yet");
    }

    Serial.printf("[SIM] Network: %s\n", networkOK ? "OK" : "FAIL");
    return networkOK;
}

// ============================================================
//  MQTT via SIM7672S CMQTT
// ============================================================

bool mqttStart() {
    logMsg("[MQTT] Starting CMQTT stack...");
    String r = simAT("AT+CMQTTSTART", 5000);
    bool ok = (r.indexOf("OK") != -1 || r.indexOf("+CMQTTSTART: 0") != -1);
    logMsg(ok ? "[MQTT] Stack started" : "[MQTT] Stack start FAIL");
    return ok;
}

bool mqttAcquire() {
    simAT("AT+CMQTTREL=0", 2000);
    delay(400);
    String clientCmd = "AT+CMQTTACCQ=0,\"" + mqttClientID() + "\",0";
    String r = simAT(clientCmd, 3000);
    return (r.indexOf("OK") != -1);
}

bool mqttConnect() {
    if (!networkOK) { logMsg("[MQTT] No LTE — skip"); return false; }
    if (!mqttStart())   return false;
    if (!mqttAcquire()) { logMsg("[MQTT] Acquire FAIL"); return false; }

    String cmd = "AT+CMQTTCONNECT=0,\"tcp://";
    cmd += MQTT_BROKER; cmd += ":"; cmd += MQTT_PORT;
    cmd += "\","; cmd += MQTT_KEEP_ALIVE; cmd += ",1";

    logMsg("[MQTT] Connecting broker...");
    String r = simAT(cmd, 12000);
    mqttConnected = (r.indexOf("+CMQTTCONNECT: 0,0") != -1);

    logMsg(mqttConnected ? "[MQTT] Broker connected!" : "[MQTT] Broker FAIL");
    return mqttConnected;
}

bool mqttPublish(const String& topic, const String& payload) {
    if (!mqttConnected) {
        logMsg("[MQTT] Reconnecting...");
        mqttConnect();
        if (!mqttConnected) return false;
    }

    simAT("AT+CMQTTTOPIC=0," + String(topic.length()), 2000);
    delay(100);
    simSerial.print(topic);
    delay(300);

    simAT("AT+CMQTTPAYLOAD=0," + String(payload.length()), 2000);
    delay(100);
    simSerial.print(payload);
    delay(300);

    String r = simAT("AT+CMQTTPUB=0,1,60,0", 10000);
    mqttOK = (r.indexOf("+CMQTTPUB: 0,0") != -1);

    if (mqttOK) {
        blinkLed(LED_BLUE, 3, 80);
        logMsg("[MQTT] Published OK");
    } else {
        led(LED_BLUE, false);
        mqttConnected = false;
        logMsg("[MQTT] Publish FAIL");
    }

    return mqttOK;
}

// ============================================================
//  JSON PAYLOAD
// ============================================================

String buildPayload() {
    struct tm t;
    char ts[25] = "1970-01-01T00:00:00";
    if (getLocalTime(&t)) strftime(ts, sizeof(ts), "%Y-%m-%dT%H:%M:%S", &t);

    char buf[512];
    snprintf(buf, sizeof(buf),
        "{"
        "\"device\":\"%s\","
        "\"ts\":\"%s\","
        "\"version\":\"%s\","
        "\"constant\":%.4f,"
        "\"radiation_Wm2\":%.2f,"
        "\"voltage_V\":%.3f,"
        "\"sunshine_sec\":%.1f,"
        "\"srad_threshold_count\":%.0f,"
        "\"sid\":\"%s\","
        "\"serial_no\":\"%s\","
        "\"interval_s\":%d,"
        "\"rssi_csq\":%d"
        "}",
        deviceStr().c_str(), ts,
        sData.version.c_str(), sData.constant,
        sData.radiation, sData.voltage,
        sData.sunshineSec, sData.sradThreshold,
        sData.sid.c_str(), sData.serialNo.c_str(),
        sampleInterval, rssi
    );
    return String(buf);
}

// ============================================================
//  BUTTON HANDLING — 4 buttons
//
//  PAGE_DEVICE — modeIsSampling=true:
//    UP/DOWN adjust sampling interval
//  PAGE_DEVICE — modeIsSampling=false:
//    UP/DOWN adjust device ID
//  BTN_MODE: cycle OLED page
//  BTN_SEL : toggle modeIsSampling (on PAGE_DEVICE)
// ============================================================

void handleButtons() {
    if (millis() - lastBtnMs < DEBOUNCE_MS) return;

    bool up   = (digitalRead(BTN_UP)   == LOW);
    bool down = (digitalRead(BTN_DOWN) == LOW);
    bool mode = (digitalRead(BTN_MODE) == LOW);
    bool sel  = (digitalRead(BTN_SEL)  == LOW);

    if (!up && !down && !mode && !sel) return;
    lastBtnMs = millis();

    // MODE button — cycle through display pages
    if (mode) {
        currentPage = (DisplayPage)((currentPage + 1) % PAGE_COUNT);
        Serial.printf("[BTN] Page → %s\n", pageLabel(currentPage));
        return;
    }

    // SEL button — toggle what UP/DOWN edits on the device page
    if (sel) {
        modeIsSampling = !modeIsSampling;
        Serial.printf("[BTN] Edit mode: %s\n", modeIsSampling ? "Interval" : "Device ID");
        currentPage = PAGE_DEVICE;
        return;
    }

    // UP / DOWN — only meaningful on PAGE_DEVICE
    if (up || down) {
        currentPage = PAGE_DEVICE;
        if (modeIsSampling) {
            if (up   && sampleInterval < SAMPLING_MAX) sampleInterval += SAMPLING_STEP;
            if (down && sampleInterval > SAMPLING_MIN) sampleInterval -= SAMPLING_STEP;
            Serial.printf("[BTN] Interval: %ds\n", sampleInterval);
        } else {
            if (up)   deviceID = (deviceID >= 99) ? 0  : deviceID + 1;
            if (down) deviceID = (deviceID == 0)  ? 99 : deviceID - 1;
            Serial.printf("[BTN] Device ID: %02d\n", deviceID);
        }
    }
}

// ============================================================
//  SETUP — step-by-step with log on OLED and Serial
// ============================================================

void setup() {
    // Serial monitor — UART0 (GPIO1 TX, GPIO3 RX) — always available
    Serial.begin(115200);
    delay(300);
    Serial.println("\n\n==============================================");
    Serial.println("  SwaSemi IoT Gateway v4.1 — Booting...");
    Serial.println("==============================================\n");

    // ── LEDs ──────────────────────────────────────────────
    pinMode(LED_GREEN,  OUTPUT); led(LED_GREEN,  false);
    pinMode(LED_BLUE,   OUTPUT); led(LED_BLUE,   false);
    pinMode(LED_RED,    OUTPUT); led(LED_RED,    true);   // red ON until LTE OK
    pinMode(LED_YELLOW, OUTPUT); led(LED_YELLOW, false);

    // ── Buttons ───────────────────────────────────────────
    pinMode(BTN_UP,   INPUT_PULLUP);
    pinMode(BTN_DOWN, INPUT_PULLUP);
    pinMode(BTN_MODE, INPUT_PULLUP);
    pinMode(BTN_SEL,  INPUT_PULLUP);

    // ── MAX485 DE/RE ──────────────────────────────────────
    pinMode(RS485_DERE_PIN, OUTPUT);
    rs485Rx();    // start in receive mode

    // ── Sensor defaults ───────────────────────────────────
    sData = { "N/A", -1, -1, -1, -1, -1, "N/A", "N/A", false };

    // ── OLED ──────────────────────────────────────────────
    Wire.begin(OLED_SDA, OLED_SCL);
    if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR)) {
        Serial.println("[OLED] INIT FAILED — check SDA/SCL wiring");
    } else {
        oled.clearDisplay();
        oled.setTextSize(1);
        oled.setTextColor(SSD1306_WHITE);
        oled.setCursor(10, 20); oled.println("SwaSemi IoT v4.1");
        oled.setCursor(20, 36); oled.println("swasemi.in");
        oled.display();
        delay(1200);
        Serial.println("[OLED] Init OK");
    }

    // ── Sensor UART1 ──────────────────────────────────────
    sensorSerial.begin(SENSOR_BAUD, SERIAL_8N1, RS485_RX_PIN, RS485_TX_PIN);
    oledBoot("Sensor UART1 ready", "GPIO4/GPIO5");
    Serial.println("[SENSOR] UART1 on GPIO4(TX) / GPIO5(RX) / GPIO2(DE+RE)");

    // ── SIM7672S UART2 ────────────────────────────────────
    oledBoot("Starting SIM7672S...", "");
    simPowerOn();
    delay(2000);

    // ── SIM Diagnostics ───────────────────────────────────
    oledBoot("SIM diagnostics...", "");
    if (!simDiagnostics()) {
        logMsg("[SIM] Diagnostics FAILED!");
        logMsg("[SIM] Check: wiring, SIM card, 5V supply");
        oledUpdate();
        // Don't hang — continue so OLED still shows status
    }

    // ── LTE Registration (up to 10 attempts) ──────────────
    logMsg("[SIM] Registering on Airtel LTE...");
    for (int i = 0; i < 10; i++) {
        if (simCheckNetwork()) break;
        String attempt = "[SIM] Attempt " + String(i + 1) + "/10...";
        logMsg(attempt);
        oledUpdate();
        delay(3000);
    }

    if (!networkOK) {
        logMsg("[SIM] LTE FAILED after 10 tries");
        logMsg("[SIM] Try: check SIM, antenna, APN");
    }

    // ── Timestamp (placeholder — replace with NTP via SIM) ─
    if (networkOK) {
        struct timeval tv = { .tv_sec = 1700000000, .tv_usec = 0 };
        settimeofday(&tv, NULL);
        // Uncomment for live NTP sync via SIM7672S:
        // simAT("AT+CNTP=\"pool.ntp.org\",22", 3000);
        // simAT("AT+CNTP", 5000);
        logMsg("[TIME] RTC placeholder set");
    }

    // ── MQTT ──────────────────────────────────────────────
    oledUpdate();
    logMsg("[MQTT] Connecting to broker...");
    mqttConnect();

    // ── Done ──────────────────────────────────────────────
    logMsg("=== Boot complete! ===");
    logMsg("Topic: " + mqttTopic());
    Serial.println("\n[INIT] Boot complete. Entering main loop.\n");
    Serial.println("OLED PAGES — use BTN_MODE to cycle:");
    Serial.println("  0=Log  1=Sensor  2=Network  3=Device  4=Info");
    Serial.println("  BTN_SEL = toggle interval/ID edit on page 3\n");

    delay(500);
    currentPage = PAGE_SENSOR;   // start on sensor page after boot
}

// ============================================================
//  MAIN LOOP
// ============================================================

void loop() {
    handleButtons();

    unsigned long now      = millis();
    bool          doSample = (now - lastSampleMs) >=
                             ((unsigned long)sampleInterval * 1000UL);

    if (doSample) {
        lastSampleMs = now;
        led(LED_YELLOW, true);

        Serial.println("\n──────────── SAMPLING CYCLE ────────────");

        // 1. Read sensor
        readSensor();

        // 2. Build payload
        String payload = buildPayload();
        String topic   = mqttTopic();
        Serial.println("[CYCLE] Topic:   " + topic);
        Serial.println("[CYCLE] Payload: " + payload);

        // 3. Refresh network if lost
        if (!networkOK) {
            logMsg("[LTE] Re-checking network...");
            simCheckNetwork();
        }

        // 4. Update signal quality each cycle
        String csqResp = simAT("AT+CSQ", 1500, false);
        int ci = csqResp.indexOf("+CSQ: ");
        if (ci != -1) rssi = csqResp.substring(ci + 6).toInt();

        // 5. Publish
        if (networkOK) {
            mqttPublish(topic, payload);
        } else {
            mqttOK = false;
            led(LED_BLUE, false);
            logMsg("[CYCLE] Skipped — no LTE");
        }

        Serial.println("──────────── END CYCLE ─────────────────\n");
        led(LED_YELLOW, false);
    }

    oledUpdate();
    delay(100);
}
