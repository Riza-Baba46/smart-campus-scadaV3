#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <Adafruit_VL53L0X.h>
#include <time.h>
#include <cstring>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif
#include "level.h"
#include "dashboard.h"

static_assert(THRESHOLD_EMPTY_MM > THRESHOLD_FULL_MM, "Invalid calibration");
const uint32_t SENSOR_INTERVAL_MS = 1000, WIFI_RETRY_INTERVAL = 10000, RETRY_MS = 15000;
Adafruit_VL53L0X lox;
WebServer server(80);
TowelStatus currentStatus = STATUS_UNKNOWN;
int currentDistanceMm = -1;
bool sensorReady = false, apReady = false, wasConnected = false, mdnsReady = false;
uint32_t lastSensorRead = 0, lastWifiAttempt = 0, lastInit = 0, lastValid = 0, sequence = 0;
bool everValid = false;
AlarmGate alarmGate;
struct Notice { int type; int distance; int percent; uint32_t uptime; };
QueueHandle_t queueHandle = nullptr;
std::atomic<uint32_t> dropped(0);
// -1 disabled, 0 not checked, 1 sending, 2 successful, 3 waiting/retry, 4 internal error.
std::atomic<int> telegramState(-1);
const bool telegramEnabled = BOT_TOKEN[0] != '\0' && CHAT_ID[0] != '\0';

String jsonString(const String& v) {
  String out = "\"";
  for (unsigned int i=0; i<v.length(); ++i) {
    char c=v[i];
    if(c=='\"' || c=='\\') { out+='\\'; out+=c; }
    else if((unsigned char)c < 32) { char buf[7]; snprintf(buf,sizeof(buf),"\\u%04x",(unsigned char)c); out+=buf; }
    else out+=c;
  }
  out+='\"'; return out;
}
const char* telegramText(int t) {
  switch(t) { case 0:return "NOT_CHECKED"; case 1:return "SENDING"; case 2:return "OK";
    case 3:return "RETRY"; case 4:return "ERROR"; default:return "DISABLED"; }
}
int readDistanceBurst() {
  int samples[5], validCount=0;
  for(int i=0;i<5;i++) {
    VL53L0X_RangingMeasurementData_t measure = {};
    auto err=lox.rangingTest(&measure,false);
    if(err==0 && measure.RangeStatus==0 && measure.RangeMilliMeter<2000 && measure.RangeMilliMeter>0)
      samples[validCount++]=measure.RangeMilliMeter;
    delay(15);
  }
  if(!validCount) return -1;
  for(int i=0;i<validCount-1;i++) for(int j=0;j<validCount-i-1;j++)
    if(samples[j]>samples[j+1]) { int t=samples[j]; samples[j]=samples[j+1]; samples[j+1]=t; }
  return samples[validCount/2];
}
void enqueueNotice(int type) {
  if(!type || !telegramEnabled) return;
  Notice n={type,currentDistanceMm,levelPercent(currentDistanceMm,THRESHOLD_FULL_MM,THRESHOLD_EMPTY_MM),millis()/1000};
  if(!queueHandle || xQueueSend(queueHandle,&n,0)!=pdTRUE) { dropped.fetch_add(1); Serial.println("[Telegram] Queue full/unavailable"); }
}
void readSensor() {
  if(!sensorReady) {
    if(millis()-lastInit>=10000) { lastInit=millis(); sensorReady=lox.begin(); }
    if(!sensorReady) { currentDistanceMm=-1; currentStatus=STATUS_UNKNOWN; alarmGate.update(currentStatus); ++sequence; return; }
  }
  int d=readDistanceBurst(); currentDistanceMm=d;
  TowelStatus s=classifyDistance(d,THRESHOLD_FULL_MM,THRESHOLD_EMPTY_MM);
  if(d>=0) { everValid=true; lastValid=millis(); }
  if(s!=currentStatus) Serial.printf("[Sensor] %s (%d mm)\n",statusText(s),d);
  currentStatus=s; ++sequence;
  enqueueNotice(alarmGate.update(s));
}
// Separate task: TLS/network timeouts do not block the local HTTP server.
void telegramWorker(void*) {
  WiFiClientSecure client;
  client.setCACert(TELEGRAM_CERTIFICATE_ROOT);
  client.setHandshakeTimeout(10);
  UniversalTelegramBot bot(BOT_TOKEN,client);
  Notice n;
  for(;;) {
    if(xQueuePeek(queueHandle,&n,pdMS_TO_TICKS(1000))!=pdTRUE) continue;
    if(WiFi.status()!=WL_CONNECTED || time(nullptr)<1700000000) {
      telegramState.store(3); vTaskDelay(pdMS_TO_TICKS(RETRY_MS)); continue;
    }
    telegramState.store(1);
    String msg=n.type==1?"⚠️ PEÇETE / KAĞIT BİTTİ":"✅ KAĞIT SEVİYESİ YENİDEN YETERLİ";
    msg+="\n"; msg+=LOCATION; msg+="\nCihaz: "; msg+=MDNS_HOST;
    msg+="\nOlay anındaki ölçüm: "; msg+=String(n.distance); msg+=" mm (%"; msg+=String(n.percent); msg+=")";
    msg+="\nOlay zamanı (cihaz çalışma süresi): "; msg+=String(n.uptime); msg+=" sn";
    bool ok=bot.sendMessage(CHAT_ID,msg,""); client.stop();
    if(ok) { xQueueReceive(queueHandle,&n,0); telegramState.store(2); Serial.println("[Telegram] Sent"); }
    else { telegramState.store(3); Serial.println("[Telegram] Retry in 15 s"); }
    vTaskDelay(pdMS_TO_TICKS(ok?300:RETRY_MS));
  }
}
void handleRoot() {
  server.sendHeader("Cache-Control","no-store");
  server.send_P(200,"text/html; charset=utf-8",DASHBOARD_HTML);
}
void handleApiReading() {
  bool connected=WiFi.status()==WL_CONNECTED;
  bool valid=currentDistanceMm>=0;
  String json="{";
  json+="\"device\":"+jsonString(MDNS_HOST)+",\"location\":"+jsonString(LOCATION);
  json+=",\"distance_mm\":"+String(currentDistanceMm)+",\"status\":"+jsonString(statusText(currentStatus));
  json+=",\"is_empty\":"+String(currentStatus==STATUS_EMPTY?"true":"false");
  json+=",\"rssi\":"+(connected?String(WiFi.RSSI()):String("null"));
  json+=",\"level_percent\":"+(valid?String(levelPercent(currentDistanceMm,THRESHOLD_FULL_MM,THRESHOLD_EMPTY_MM)):String("null"));
  json+=",\"sensor_valid\":"+String(valid?"true":"false");
  json+=",\"full_mm\":"+String(THRESHOLD_FULL_MM)+",\"empty_mm\":"+String(THRESHOLD_EMPTY_MM);
  json+=",\"wifi_connected\":"+String(connected?"true":"false")+",\"ap_active\":"+String(apReady?"true":"false");
  json+=",\"ip\":"+jsonString(connected?WiFi.localIP().toString():WiFi.softAPIP().toString());
  json+=",\"telegram_state\":"+jsonString(telegramText(telegramState.load()));
  json+=",\"pending\":"+String(queueHandle?uxQueueMessagesWaiting(queueHandle):0);
  json+=",\"dropped\":"+String(dropped.load());
  json+=",\"uptime_s\":"+String(millis()/1000)+",\"sequence\":"+String(sequence);
  json+=",\"sample_age_ms\":"+(everValid?String(millis()-lastValid):String("null"));
  json+="}";
  server.sendHeader("Cache-Control","no-store");
  // Same-origin dashboard; native phone apps may fetch this public-to-LAN endpoint.
  server.sendHeader("Access-Control-Allow-Origin","*");
  server.send(200,"application/json; charset=utf-8",json);
}
void maintainWifi(uint32_t now) {
  bool connected=WiFi.status()==WL_CONNECTED;
  if(connected && !wasConnected) {
    Serial.print("[LAN] http://"); Serial.println(WiFi.localIP());
    if(mdnsReady) MDNS.end();
    mdnsReady=MDNS.begin(MDNS_HOST);
    if(mdnsReady) { MDNS.addService("http","tcp",80); Serial.printf("[mDNS] http://%s.local\n",MDNS_HOST); }
    configTime(0,0,"pool.ntp.org","time.google.com");
  }
  if(!connected && wasConnected && mdnsReady) { MDNS.end(); mdnsReady=false; }
  wasConnected=connected;
  if(!connected && now-lastWifiAttempt>=WIFI_RETRY_INTERVAL) {
    lastWifiAttempt=now; WiFi.reconnect(); Serial.println("[WiFi] Reconnect");
  }
}
void setup() {
  Serial.begin(115200);
  Wire.begin(I2C_SDA_PIN,I2C_SCL_PIN); sensorReady=lox.begin(); lastInit=millis();
  if(!sensorReady) Serial.println("[Sensor] Not detected; retrying; dashboard remains available");
  WiFi.mode(WIFI_AP_STA); WiFi.setAutoReconnect(false);
  // An unconfigured fallback password disables the AP rather than exposing a shared default.
  if(strlen(AP_PASS)>=8 && strcmp(AP_PASS,"CHANGE_ME")!=0) apReady=WiFi.softAP(AP_SSID,AP_PASS);
  if(apReady) { Serial.print("[AP] http://"); Serial.println(WiFi.softAPIP()); }
  else Serial.println("[AP] Set a unique AP_PASS in config.h to enable fallback");
  WiFi.begin(WIFI_SSID,WIFI_PASS); lastWifiAttempt=millis();
  if(telegramEnabled) {
    queueHandle=xQueueCreate(32,sizeof(Notice));
    if(queueHandle && xTaskCreate(telegramWorker,"telegram",12288,nullptr,1,nullptr)==pdPASS) telegramState.store(0);
    else { if(queueHandle) vQueueDelete(queueHandle); queueHandle=nullptr; telegramState.store(4); }
  }
  server.on("/",HTTP_GET,handleRoot); server.on("/api/reading",HTTP_GET,handleApiReading);
  server.begin(); Serial.println("[HTTP] Port 80 ready");
}
void loop() {
  uint32_t now=millis(); server.handleClient(); maintainWifi(now);
  if(now-lastSensorRead>=SENSOR_INTERVAL_MS) { lastSensorRead=now; readSensor(); }
  delay(2);
}
