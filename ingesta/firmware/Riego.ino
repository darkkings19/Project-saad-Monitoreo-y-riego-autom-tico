/*
  SAAD_ESP8266_MQTT_HiveMQ_Cloud_Insecure_Serial.ino
  - Publlica telemetría por MQTT (HiveMQ Cloud 8883 con setInsecure) y muestra los datos por Serial.
  - Serial: JSON publicado y una línea CSV para verificación rápida.
*/

#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <ArduinoJson.h>

// -------- WiFi --------
const char* WIFI_SSID = "Moto";
const char* WIFI_PASS = "hola12345";

// -------- MQTT HiveMQ Cloud (TLS “inseguro”) --------
const char* MQTT_HOST = "e5d8bda8c429456ab87133788ded4f44.s1.eu.hivemq.cloud"; // tu cluster
const uint16_t MQTT_PORT = 8883;
const char* MQTT_USER = "adqui";
const char* MQTT_PASS = "Ri3go2025!";

WiFiClientSecure netClient;
PubSubClient mqtt(netClient);

// -------- Identidad / tópicos --------
String DEVICE_ID = "saad-esp8266-01";
String TOPIC_TEL = "saad/" + DEVICE_ID + "/telemetry";
String TOPIC_CMD = "saad/" + DEVICE_ID + "/cmd";

// -------- Pines --------
#define PIN_SOIL_A0   A0
#define PIN_DHT       D5
#define PIN_RELAY     D6
#define PIN_LDR_DO    D7

#define DHTTYPE DHT22
DHT dht(PIN_DHT, DHTTYPE);

// -------- Calibración / control --------
int SOIL_ADC_DRY = 920;
int SOIL_ADC_WET = 300;

float UMBRAL_BASE = 35.0;
float HISTERESIS  = 5.0;
float TEMP_HOT    = 30.0;
float DELTA_HOT   = 3.0;
float DELTA_LOW_LIGHT = -2.0;
float TEMP_SUSPENDER  = 32.0;

unsigned long T_MAX_CONT_MS = 4UL*60UL*1000UL;
unsigned long T_COOLDOWN_MS = 20UL*60UL*1000UL;
unsigned long T_ESTAB_MS    = 3UL*60UL*1000UL;
int MAX_CICLOS_DIA = 8;

float MIN_DELTA_HUM_AFTER=2.0;
int   MAX_FALLAS_SECAS=2;

enum Mode { AUTOMATICO, MANUAL, PROGRAMADO };
bool relayOn=false; Mode modo=AUTOMATICO;
unsigned long tStartWater=0, lastStopWater=0, tEstabilizaHasta=0, lastDayReset=0;
int ciclosHoy=0; bool bloqueoSeco=false; float humedadAntes=NAN; int fallas=0;

#define FILTER_N 10
int soilBuf[FILTER_N]; int f_idx=0; bool f_full=false;

// -------- Utilidades --------
int readADCFilt(){
  int v = analogRead(PIN_SOIL_A0);
  soilBuf[f_idx]=v; f_idx=(f_idx+1)%FILTER_N; if (f_idx==0) f_full=true;
  int n=f_full?FILTER_N:f_idx; long s=0; for(int i=0;i<n;i++) s+=soilBuf[i];
  return (int)(s/(n==0?1:n));
}
float mapSoilPct(int adc){
  if (SOIL_ADC_DRY==SOIL_ADC_WET) return 0;
  float pct = 100.0f * (float)(SOIL_ADC_DRY - adc) / (float)(SOIL_ADC_DRY - SOIL_ADC_WET);
  if (pct<0) pct=0; if (pct>100) pct=100; return pct;
}
void setRelay(bool on){ relayOn=on; digitalWrite(PIN_RELAY, on?HIGH:LOW); }
int minutoDelDia(){ return 12*60; }
bool dentroVentanas(){ return true; }

float calcUmbral(float tC, bool esDia){
  float u=UMBRAL_BASE;
  if (tC>=TEMP_HOT && tC<TEMP_SUSPENDER) u+=DELTA_HOT;
  if (!esDia) u+=DELTA_LOW_LIGHT;
  if (u<0) u=0; if (u>100) u=100; return u;
}
bool permitidoRegar(float tC, bool esDia){
  bool luzOK = (!esDia);
  bool tempOK= (tC<TEMP_SUSPENDER) || (tC==-1000);
  bool ventOK= dentroVentanas();
  bool cooldown=(millis()-lastStopWater)<T_COOLDOWN_MS;
  bool topeDia=(ciclosHoy>=MAX_CICLOS_DIA);
  bool estab=(millis()<tEstabilizaHasta);
  return luzOK && tempOK && ventOK && !cooldown && !topeDia && !estab && !bloqueoSeco;
}

// -------- MQTT callback --------
void onMessage(char* topic, byte* payload, unsigned int len){
  String msg; msg.reserve(len);
  for (unsigned int i=0;i<len;i++) msg += (char)payload[i];
  msg.trim(); String U=msg; U.toUpperCase();

  Serial.print("[MQTT IN] "); Serial.print(topic); Serial.print(" => "); Serial.println(msg);

  if (U=="A"){ modo=AUTOMATICO; }
  else if (U=="M"){ modo=MANUAL; }
  else if (U=="P"){ modo=PROGRAMADO; }
  else if (U=="ON" && modo==MANUAL){
    if (!relayOn){ float h=mapSoilPct(readADCFilt()); setRelay(true); tStartWater=millis(); humedadAntes=h; }
  } else if (U=="OFF" && modo==MANUAL){
    if (relayOn){ setRelay(false); lastStopWater=millis(); tEstabilizaHasta=lastStopWater+T_ESTAB_MS; ciclosHoy++; }
  } else if (U=="S"){
    float h=mapSoilPct(readADCFilt()); float t=dht.readTemperature(); if (isnan(t)) t=-1000;
    bool esDia = digitalRead(PIN_LDR_DO)==1;
    float umb=calcUmbral(t, esDia);
    StaticJsonDocument<256> doc;
    doc["ts"]=millis(); doc["h"]=h; doc["t"]=t; doc["r"]=relayOn?1:0; doc["m"]=(int)modo; doc["u"]=umb; doc["c"]=ciclosHoy; doc["d"]=esDia?1:0;
    char buf[256]; size_t n=serializeJson(doc, buf, sizeof(buf));
    mqtt.publish(TOPIC_TEL.c_str(), buf, n);
    Serial.print("[PUB] "); Serial.println(buf); // también muestra el JSON por Serial
  }
}

// -------- WiFi --------
void connectWiFi(){
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("[WiFi] Conectando");
  while (WiFi.status()!=WL_CONNECTED){ delay(500); Serial.print("."); }
  Serial.print("\n[WiFi] OK, IP="); Serial.println(WiFi.localIP());
}

// -------- MQTT --------
void ensureMqtt(){
  while (!mqtt.connected()){
    String clientId="saad-"+String(ESP.getChipId(), HEX);
    Serial.print("[MQTT] Conectando...");
    bool ok = mqtt.connect(clientId.c_str(), MQTT_USER, MQTT_PASS);
    if (ok){
      Serial.println("OK");
      mqtt.subscribe(TOPIC_CMD.c_str());
      Serial.print("[MQTT] Suscrito a "); Serial.println(TOPIC_CMD);
    } else {
      Serial.print("FALLO rc="); Serial.println(mqtt.state());
      delay(2000);
    }
  }
}

// -------- Setup / Loop --------
void setup(){
  Serial.begin(115200);
  pinMode(PIN_RELAY, OUTPUT); setRelay(false);
  pinMode(PIN_LDR_DO, INPUT);
  dht.begin();
  for(int i=0;i<FILTER_N;i++) soilBuf[i]=0;

  connectWiFi();

  // TLS sin verificación (SOLO TEST)
  netClient.setInsecure();

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMessage);
  ensureMqtt();

  Serial.println("# CSV Header: DATA,timestamp,humedad%,tempC,luzBin,cat,relay,modo,umbral%,ciclos");
}

void loop(){
  if (!mqtt.connected()) ensureMqtt();
  mqtt.loop();

  // Lecturas
  int   adc = readADCFilt();
  float h   = mapSoilPct(adc);
  float t   = dht.readTemperature(); if (isnan(t)) t=-1000;
  bool esDia= digitalRead(PIN_LDR_DO)==1;
  float umb = calcUmbral(t, esDia);

  // Control riego
  if (modo==AUTOMATICO || modo==PROGRAMADO){
    if (!relayOn){
      if (h<umb && permitidoRegar(t, esDia)){ setRelay(true); tStartWater=millis(); humedadAntes=h; Serial.println("[RIEGO] INICIO"); }
    } else {
      bool porHist = (h >= (umb + HISTERESIS));
      bool porMax  = (millis()-tStartWater) >= T_MAX_CONT_MS;
      if (porHist || porMax){
        setRelay(false); unsigned long dur=millis()-tStartWater; lastStopWater=millis();
        tEstabilizaHasta=lastStopWater+T_ESTAB_MS; ciclosHoy++;
        Serial.printf("[RIEGO] FIN dur=%lums h=%.1f%%\n", dur, h);
        if (!isnan(humedadAntes)){
          float delta=h-humedadAntes;
          if (delta<MIN_DELTA_HUM_AFTER){ if (++fallas>=MAX_FALLAS_SECAS){ bloqueoSeco=true; Serial.println("[BLOQUEO] Bomba seca"); } }
          else fallas=0;
        }
      }
    }
  } else if (modo==MANUAL){
    if (relayOn && (millis()-tStartWater)>=T_MAX_CONT_MS){
      setRelay(false); lastStopWater=millis(); tEstabilizaHasta=lastStopWater+T_ESTAB_MS; ciclosHoy++;
      Serial.println("[SEGURIDAD] Manual fin por tiempo");
    }
  }

  // Telemetría cada 5 s
  static unsigned long lastPub=0;
  if (millis()-lastPub>=5000){
    lastPub=millis();

    // JSON para MQTT
    StaticJsonDocument<256> doc;
    doc["ts"]=millis(); doc["h"]=h; doc["t"]=t; doc["d"]=esDia?1:0; doc["r"]=relayOn?1:0; doc["m"]=(int)modo; doc["u"]=umb; doc["c"]=ciclosHoy;
    char buf[256]; size_t n=serializeJson(doc, buf, sizeof(buf));

    // Publicar
    bool ok = mqtt.publish(TOPIC_TEL.c_str(), buf, n);
    Serial.print("[PUB] "); Serial.println(buf);
    Serial.printf("[PUB] topic=%s sent=%d\n", TOPIC_TEL.c_str(), ok?1:0);

    // CSV para inspección rápida
    Serial.print("DATA,");
    Serial.print(millis()); Serial.print(",");
    Serial.print(h,1);     Serial.print(",");
    Serial.print(t,1);     Serial.print(",");
    Serial.print(esDia?1:0); Serial.print(",");
    Serial.print(esDia?"DIA":"CREPUSCULO"); Serial.print(",");
    Serial.print(relayOn?1:0); Serial.print(",");
    Serial.print((int)modo);   Serial.print(",");
    Serial.print(umb,1);       Serial.print(",");
    Serial.println(ciclosHoy);
  }

  delay(50);
}
