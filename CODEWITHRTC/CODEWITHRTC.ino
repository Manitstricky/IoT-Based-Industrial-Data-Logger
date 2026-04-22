#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <RTClib.h>
#include <time.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64.
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
RTC_DS3231 rtc;

#define RAIN_PIN  4
#define BTN_1     26    // cycle resolution
#define BTN_2     27    // cycle sampling time
#define BTN_3     32    // show time
#define BTN_4     25    // reset

const char* ssid        = "POCO";
const char* password    = "Prashant";
const char* mqtt_server = "broker.emqx.io";
const int   mqtt_port   = 1883;
const char* topic       = "esp32/rain_gauge";

WiFiClient   espClient;
PubSubClient client(espClient);

bool rtcAvailable = false;

portMUX_TYPE mux                    = portMUX_INITIALIZER_UNLOCKED;
volatile int  tipCount              = 0;
volatile unsigned long lastTipTime  = 0;
const unsigned long TIP_DEBOUNCE_MS = 200;

float rain         = 0.0;
float windowRain   = 0.0;
bool  newTip       = false;       // tip-triggered publish
bool  windowPublish = false;      // ✅ sampling-timer-triggered publish
int   lastTipCount = 0;

float resolutionSteps[3]         = {0.1, 0.2, 0.5};
int   resIndex                   = 0;
float unit                       = 0.1;

unsigned long samplingWindows[4] = {1000UL, 60000UL, 600000UL, 3600000UL};
const char*   samplingLabels[4]  = {"1sec", "1min", "10min", "1hr"};
int           sampIndex          = 1;
unsigned long lastWindowTime     = 0;

bool          showingTime     = false;
unsigned long showTimeStart   = 0;
const unsigned long SHOW_TIME = 4000;

char currentTimestamp[25] = "0000-00-00 00:00:00";
unsigned long lastDisplayTick = 0;

bool          btn1Handled = false, btn2Handled = false;
bool          btn3Handled = false, btn4Handled = false;
unsigned long btn1Time    = 0,     btn2Time    = 0;
unsigned long btn3Time    = 0,     btn4Time    = 0;

/* ── ISR ── */
void IRAM_ATTR rainISR() {
  unsigned long now = millis();
  if (now - lastTipTime >= TIP_DEBOUNCE_MS) {
    portENTER_CRITICAL_ISR(&mux);
    tipCount++;
    portEXIT_CRITICAL_ISR(&mux);
    lastTipTime = now;
  }
}

/* ── OLED boot message ── */
void oledMsg(const char* line1, const char* line2 = "") {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(0, 20);
  display.println(line1);
  display.println(line2);
  display.display();
}

/* ── WiFi ── */
void connectWiFi() {
  oledMsg("Connecting WiFi...");
  Serial.print("WiFi");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); Serial.print(".");
  }
  Serial.println(" OK: " + WiFi.localIP().toString());
  oledMsg("WiFi OK!", WiFi.localIP().toString().c_str());
  delay(800);
}

/* ── NTP → IST sync ── */
void syncTime() {
  oledMsg("Syncing NTP...", "Please wait");
  Serial.println("NTP sync start");
  configTime(19800, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");

  Serial.print("Waiting for NTP");
  time_t nowEpoch = 0;
  int retries = 0;
  while (nowEpoch < 1700000000UL && retries < 60) {
    delay(500);
    nowEpoch = time(nullptr);
    Serial.print(".");
    retries++;
  }

  if (nowEpoch < 1700000000UL) {
    Serial.println("\nNTP FAILED");
    oledMsg("NTP Failed!", "Check WiFi");
    delay(2000);
    return;
  }

  struct tm* ist = localtime(&nowEpoch);
  Serial.printf("\nNTP OK → %04d-%02d-%02d %02d:%02d:%02d IST\n",
    ist->tm_year+1900, ist->tm_mon+1, ist->tm_mday,
    ist->tm_hour, ist->tm_min, ist->tm_sec);

  if (rtcAvailable) {
    rtc.adjust(DateTime(
      ist->tm_year+1900, ist->tm_mon+1, ist->tm_mday,
      ist->tm_hour, ist->tm_min, ist->tm_sec
    ));
    DateTime check = rtc.now();
    Serial.printf("RTC set → %04d-%02d-%02d %02d:%02d:%02d\n",
      check.year(), check.month(), check.day(),
      check.hour(), check.minute(), check.second());
  }

  char msg[22];
  snprintf(msg, sizeof(msg), "%02d:%02d:%02d IST",
    ist->tm_hour, ist->tm_min, ist->tm_sec);
  oledMsg("Time Synced!", msg);
  delay(1500);
}

/* ── Get time from best source ── */
void getCurrentTime(int &h, int &m, int &s, int &d, int &mo, int &y) {
  if (rtcAvailable) {
    DateTime now = rtc.now();
    h=now.hour(); m=now.minute(); s=now.second();
    d=now.day();  mo=now.month(); y=now.year();
  } else {
    time_t e     = time(nullptr);
    struct tm* t = localtime(&e);
    h=t->tm_hour;     m=t->tm_min;      s=t->tm_sec;
    d=t->tm_mday;     mo=t->tm_mon+1;   y=t->tm_year+1900;
  }
}

/* ── Timestamp ── */
void updateTimestamp() {
  int h,m,s,d,mo,y;
  getCurrentTime(h,m,s,d,mo,y);
  snprintf(currentTimestamp, sizeof(currentTimestamp),
    "%04d-%02d-%02d %02d:%02d:%02d", y,mo,d,h,m,s);
}

/* ── Build and publish MQTT payload ── */
void publishMQTT() {
  char payload[160];
  snprintf(payload, sizeof(payload),
    "{\"time\":\"%s\",\"total_mm\":%.1f,\"window_mm\":%.1f,\"unit\":%.1f,\"sample\":\"%s\"}",
    currentTimestamp, rain, windowRain, unit, samplingLabels[sampIndex]);
  client.publish(topic, payload);
  Serial.println("Published: " + String(payload));
}

/* ── MQTT task on Core 0 ── */
void mqttTask(void* parameter) {
  client.setServer(mqtt_server, mqtt_port);
  for (;;) {
    if (!client.connected()) {
      Serial.print("MQTT...");
      if (client.connect("ESP32RainGauge"))
        Serial.println("connected");
      else
        delay(3000);
    } else {
      client.loop();

      // ✅ Tip-triggered publish — instant on every tip
      if (newTip) {
        newTip = false;
        publishMQTT();
      }

      // ✅ Sampling-window publish — fires every interval regardless of rain
      if (windowPublish) {
        windowPublish = false;
        publishMQTT();
      }
    }
    delay(10);
  }
}

/* ── Main display with live clock ── */
void showRainDisplay() {
  int h,m,s,d,mo,y;
  getCurrentTime(h,m,s,d,mo,y);

  display.clearDisplay();

  // Live clock top row
  char topRow[22];
  snprintf(topRow, sizeof(topRow), "%02d:%02d:%02d  %02d/%02d/%04d",
    h,m,s,d,mo,y);
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(0, 0);
  display.print(topRow);
  display.drawLine(0, 10, 127, 10, WHITE);

  // Rain value
  display.setTextSize(3);
  display.setCursor(0, 15);
  display.print(rain, 1);
  display.setTextSize(2);
  display.setCursor(90, 20);
  display.print("mm");

  // Bottom: resolution + sampling
  display.setTextSize(1);
  display.setCursor(0, 56);
  display.print("Res:");
  display.print(unit, 1);
  display.print("mm Smp:");
  display.print(samplingLabels[sampIndex]);

  display.display();
}

/* ── Time screen ── */
void showTimeDisplay() {
  int h,m,s,d,mo,y;
  getCurrentTime(h,m,s,d,mo,y);

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(20, 0);
  display.print("IST Current Time");
  display.drawLine(0, 10, 127, 10, WHITE);

  display.setTextSize(2);
  display.setCursor(10, 15);
  char timeBuf[9];
  snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", h,m,s);
  display.print(timeBuf);

  display.setTextSize(1);
  display.setCursor(22, 38);
  char dateBuf[12];
  snprintf(dateBuf, sizeof(dateBuf), "%04d-%02d-%02d", y,mo,d);
  display.print(dateBuf);

  display.setCursor(25, 56);
  display.print("Rain: ");
  display.print(rain, 1);
  display.print(" mm");

  display.display();
}

void setup() {
  Serial.begin(115200);

  pinMode(RAIN_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(RAIN_PIN), rainISR, FALLING);
  pinMode(BTN_1, INPUT_PULLUP);
  pinMode(BTN_2, INPUT_PULLUP);
  pinMode(BTN_3, INPUT_PULLUP);
  pinMode(BTN_4, INPUT_PULLUP);

  Wire.begin(21, 22);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED failed"); while (true);
  }
  display.clearDisplay();
  display.setTextColor(WHITE);

  if (rtc.begin()) {
    rtcAvailable = true;
    Serial.println("DS3231 found");
    oledMsg("DS3231 found!", "Will sync to NTP");
    delay(800);
  } else {
    rtcAvailable = false;
    Serial.println("No DS3231 — using ESP32 NTP clock");
    oledMsg("No DS3231", "Using NTP clock");
    delay(1500);
  }

  connectWiFi();
  syncTime();

  lastWindowTime  = millis();
  lastDisplayTick = millis();
  showRainDisplay();

  xTaskCreatePinnedToCore(mqttTask, "mqttTask", 8192, NULL, 1, NULL, 0);
}

void loop() {

  /* ── Rain tip ── */
  int currentTipCount;
  portENTER_CRITICAL(&mux);
  currentTipCount = tipCount;
  portEXIT_CRITICAL(&mux);

  if (currentTipCount != lastTipCount) {
    int diff     = currentTipCount - lastTipCount;
    lastTipCount = currentTipCount;
    rain         += diff * unit;
    windowRain   += diff * unit;
    updateTimestamp();
    newTip = true;   // instant publish on tip
    Serial.printf("Tip! Rain=%.1f windowRain=%.1f\n", rain, windowRain);
    if (!showingTime) showRainDisplay();
  }

  /* ── ✅ Sampling window timer — publishes every interval no matter what ── */
  if (millis() - lastWindowTime >= samplingWindows[sampIndex]) {
    lastWindowTime = millis();
    updateTimestamp();
    windowPublish = true;    // trigger publish in MQTT task
    windowRain    = 0.0;     // reset window after publish
    Serial.printf("Window elapsed → publishing [%s]\n",
      samplingLabels[sampIndex]);
  }

  /* ── Live clock refresh every second ── */
  if (millis() - lastDisplayTick >= 1000) {
    lastDisplayTick = millis();
    if (!showingTime) showRainDisplay();
  }

  /* ── Time screen auto-return after 4s ── */
  if (showingTime) {
    showTimeDisplay();
    if (millis() - showTimeStart >= SHOW_TIME) {
      showingTime = false;
      showRainDisplay();
    }
  }
 
  /* ── BTN1: cycle resolution ── */
  bool btn1Pressed = (digitalRead(BTN_1) == LOW);
  if (btn1Pressed && !btn1Handled && (millis() - btn1Time > 300)) {
    btn1Handled = true; btn1Time = millis();
    resIndex = (resIndex + 1) % 3;
    unit     = resolutionSteps[resIndex];
    Serial.printf("Resolution → %.1f\n", unit);
    if (!showingTime) showRainDisplay();
  }
  if (!btn1Pressed) btn1Handled = false;

  /* ── BTN2: cycle sampling time ── */
  bool btn2Pressed = (digitalRead(BTN_2) == LOW);
  if (btn2Pressed && !btn2Handled && (millis() - btn2Time > 300)) {
    btn2Handled    = true; btn2Time = millis();
    sampIndex      = (sampIndex + 1) % 4;
    lastWindowTime = millis();   // restart window fresh
    windowRain     = 0.0;
    Serial.printf("Sampling → %s\n", samplingLabels[sampIndex]);
    if (!showingTime) showRainDisplay();
  }
  if (!btn2Pressed) btn2Handled = false;

  /* ── BTN3: show time screen ── */
  bool btn3Pressed = (digitalRead(BTN_3) == LOW);
  if (btn3Pressed && !btn3Handled && (millis() - btn3Time > 300)) {
    btn3Handled   = true; btn3Time = millis();
    showingTime   = true;
    showTimeStart = millis();
    Serial.println("Showing time");
  }
  if (!btn3Pressed) btn3Handled = false;

  /* ── BTN4: reset ── */
  bool btn4Pressed = (digitalRead(BTN_4) == LOW);
  if (btn4Pressed && !btn4Handled && (millis() - btn4Time > 300)) {
    btn4Handled = true; btn4Time = millis();
    rain = 0.0; windowRain = 0.0;
    portENTER_CRITICAL(&mux);
    tipCount = 0;
    portEXIT_CRITICAL(&mux);
    lastTipCount  = 0;
    windowPublish = true;   // publish the reset
    updateTimestamp();
    Serial.println("RESET");
    if (!showingTime) showRainDisplay();
  }
  if (!btn4Pressed) btn4Handled = false;

  delay(20);
}
