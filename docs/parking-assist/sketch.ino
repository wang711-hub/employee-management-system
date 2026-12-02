#include <Arduino.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include "monitor.h"

// 無料の Public Gateway を使うときだけ、両方の値を入力する。
constexpr char RELAY_URL[] = "";  // https://<名前>.trycloudflare.com/api/status
constexpr char RELAY_KEY[] = "";  // node relay.mjs が表示する一時キー

constexpr uint8_t TRIG_PIN = 25;
constexpr uint8_t ECHO_PIN = 26;
constexpr uint8_t LED_PIN = 19;
constexpr uint8_t BUZZER_PIN = 18;
constexpr int DANGER_DISTANCE_CM = 30;
constexpr int INVALID_DISTANCE = -1;
constexpr unsigned long SAMPLE_INTERVAL_MS = 200;
constexpr unsigned long REPORT_INTERVAL_MS = 1500;

struct ParkingStatus {
  int distanceCm;
  bool alarm;
};

ParkingStatus evaluateDistance(int distanceCm);
String statusJson(const ParkingStatus& status);

ParkingStatus currentStatus = {INVALID_DISTANCE, false};
QueueHandle_t reportQueue = nullptr;
WebServer server(80);
unsigned long lastSampleAt = 0;
bool serverStarted = false;
volatile unsigned long echoRiseUs = 0;
volatile unsigned long echoWidthUs = 0;
volatile bool echoHigh = false;

// 1. 距離取得：ECHO の両端を割り込みで記録し、時刻の差を測る。
void IRAM_ATTR captureEchoEdge() {
  const unsigned long now = micros();
  if (digitalRead(ECHO_PIN) == HIGH) {
    echoRiseUs = now;
    echoHigh = true;
  } else if (echoHigh) {
    echoWidthUs = now - echoRiseUs;
    echoHigh = false;
  }
}

int measureDistanceCm() {
  echoHigh = false;
  echoWidthUs = 0;
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(12);
  digitalWrite(TRIG_PIN, LOW);

  const unsigned long triggeredAt = micros();
  while (echoWidthUs == 0 && micros() - triggeredAt < 26000) {
    delay(1);
  }
  // 音速を約 340 m/s とし、往復時間に 0.017 cm/µs を掛けて四捨五入する。
  const int distanceCm = (echoWidthUs * 17 + 500) / 1000;
  return distanceCm >= 2 && distanceCm <= 400 ? distanceCm : INVALID_DISTANCE;
}

// 2. 制御判定：有効な測定値が 30 cm 以下なら警報を出す。
ParkingStatus evaluateDistance(int distanceCm) {
  return {distanceCm, distanceCm != INVALID_DISTANCE && distanceCm <= DANGER_DISTANCE_CM};
}

// 3. 出力：同じ警報フラグで LED とブザーを切り替える。
void applyAlarm(bool alarm) {
  digitalWrite(LED_PIN, alarm ? HIGH : LOW);
  if (alarm) {
    tone(BUZZER_PIN, 1800);
  } else {
    noTone(BUZZER_PIN);
  }
}

// 4. ネットワーク：内蔵サーバーと中継で同じ JSON を使う。
String statusJson(const ParkingStatus& status) {
  const bool valid = status.distanceCm != INVALID_DISTANCE;
  const char* state = !valid ? "invalid" : (status.alarm ? "danger" : "safe");
  const char* output = status.alarm ? "true" : "false";
  String json = F("{\"distanceCm\":");
  json += valid ? String(status.distanceCm) : String(F("null"));
  json += F(",\"state\":\"");
  json += state;
  json += F("\",\"led\":");
  json += output;
  json += F(",\"buzzer\":");
  json += output;
  json += '}';
  return json;
}

void handleWebServer() {
  if (WiFi.status() != WL_CONNECTED) {
    if (serverStarted) {
      server.stop();
      serverStarted = false;
      Serial.println(F("Wi-Fi disconnected"));
    }
    return;
  }
  if (!serverStarted) {
    server.begin();
    serverStarted = true;
    Serial.print(F("Wi-Fi connected: "));
    Serial.println(WiFi.localIP());
  }
  server.handleClient();
}

// HTTP の応答待ちで距離測定が止まらないよう、送信だけを別タスクで行う。
void sendToRelay(void*) {
  WiFiClientSecure client;
  // 仮想デモ用。機密データは送らず、TLS の証明書検証を省略する。
  client.setInsecure();
  client.setHandshakeTimeout(4);
  int lastCode = 0;

  while (true) {
    ParkingStatus status;
    if (WiFi.status() == WL_CONNECTED && xQueuePeek(reportQueue, &status, 0) == pdPASS) {
      HTTPClient http;
      http.setConnectTimeout(2000);
      http.setTimeout(2000);
      int code = -1;
      if (http.begin(client, RELAY_URL)) {
        http.addHeader("Content-Type", "application/json");
        http.addHeader("X-Parking-Key", RELAY_KEY);
        code = http.POST(statusJson(status));
        http.end();
      }
      if (code != lastCode) {
        Serial.printf("Relay HTTP: %d\n", code);
        lastCode = code;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(REPORT_INTERVAL_MS));
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  digitalWrite(TRIG_PIN, LOW);
  pinMode(ECHO_PIN, INPUT);
  attachInterrupt(ECHO_PIN, captureEchoEdge, CHANGE);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_PIN, LOW);

  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html; charset=utf-8", MONITOR_HTML);
  });
  server.on("/api/status", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", statusJson(currentStatus));
  });

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin("Wokwi-GUEST", "", 6);

  if (RELAY_URL[0] != '\0' && RELAY_KEY[0] != '\0') {
    reportQueue = xQueueCreate(1, sizeof(ParkingStatus));
    if (!reportQueue || xTaskCreate(sendToRelay, "relay", 8192, nullptr, 1, nullptr) != pdPASS) {
      Serial.println(F("Relay task unavailable"));
    }
  }
}

void loop() {
  const unsigned long now = millis();
  if (now - lastSampleAt >= SAMPLE_INTERVAL_MS) {
    lastSampleAt = now;
    const ParkingStatus next = evaluateDistance(measureDistanceCm());
    if (next.alarm != currentStatus.alarm) {
      applyAlarm(next.alarm);
    }
    if (next.distanceCm != currentStatus.distanceCm) {
      Serial.println(statusJson(next));
    }
    currentStatus = next;
    if (reportQueue) {
      xQueueOverwrite(reportQueue, &currentStatus);
    }
  }

  handleWebServer();
  delay(5);
}
