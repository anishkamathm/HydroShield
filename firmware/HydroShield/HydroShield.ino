#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <time.h>
#include "secrets.h"
#define PIN_TEMP 4
#define PIN_TDS 34
#define PIN_TURB 35
#define PIN_LED 25
const float DIV_TURB = 1.5f;
const int SAMPLES = 30;
const unsigned long UPLOAD_MS = 15000;
float V_CLEAR=4.2f, V_DIRTY=2.5f, TDS_K=1.0f;
const float TDS_MAX=500, CLARITY_MIN=50;
OneWire oneWire(PIN_TEMP);
DallasTemperature tempSensor(&oneWire);
unsigned long lastSample=0, lastReconnect=0;
bool first=true, attemptedWiFi=false;
float readPinVolts(int pin){
  int v[SAMPLES];
  for(int i=0;i<SAMPLES;i++){v[i]=analogReadMilliVolts(pin);delay(5);}
  for(int i=0;i<SAMPLES-1;i++)for(int j=i+1;j<SAMPLES;j++)if(v[j]<v[i]){int t=v[i];v[i]=v[j];v[j]=t;}
  return (v[SAMPLES/2-1]+v[SAMPLES/2])/2000.0f;
}
void maintainWiFi(){
  if(WiFi.status()==WL_CONNECTED)return;
  if(!attemptedWiFi||millis()-lastReconnect>=10000){attemptedWiFi=true;lastReconnect=millis();WiFi.begin(WIFI_SSID,WIFI_PASS);Serial.println("Connecting to Wi-Fi...");}
}
String numberOrNull(float v,bool valid,int precision){return valid?String(v,precision):String("null");}
const char* jsonBool(bool value){return value?"true":"false";}
void setup(){
  Serial.begin(115200);pinMode(PIN_LED,OUTPUT);digitalWrite(PIN_LED,LOW);
  analogReadResolution(12);analogSetAttenuation(ADC_11db);tempSensor.begin();
  WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(true);maintainWiFi();
  configTime(0,0,"pool.ntp.org","time.nist.gov");
}
void loop(){
  maintainWiFi();
  if(!first&&millis()-lastSample<UPLOAD_MS){delay(50);return;}
  first=false;lastSample=millis();
  tempSensor.requestTemperatures();float tempC=tempSensor.getTempCByIndex(0);
  bool tempValid=isfinite(tempC)&&tempC!=DEVICE_DISCONNECTED_C&&tempC>=-55&&tempC<=125;
  float vTds=readPinVolts(PIN_TDS);
  float coefficient=1.0f+0.02f*(tempC-25.0f);
  // Do not present a compensated estimate as valid if temperature is unavailable.
  bool tdsValid=tempValid&&coefficient>0.1f&&isfinite(vTds)&&vTds>=0&&vTds<3.1f&&TDS_K>0;
  float tds=0;
  if(tdsValid){float vc=vTds/coefficient;tds=(133.42f*vc*vc*vc-255.86f*vc*vc+857.39f*vc)*0.5f*TDS_K;tds=max(0.0f,tds);tdsValid=isfinite(tds)&&tds<=10000;}
  float vPin=readPinVolts(PIN_TURB),vTurb=vPin*DIV_TURB;
  bool clarityValid=isfinite(vPin)&&vPin>0.01f&&vPin<3.1f&&V_CLEAR>V_DIRTY;
  float clarity=0;
  if(clarityValid)clarity=constrain((vTurb-V_DIRTY)/(V_CLEAR-V_DIRTY)*100.0f,0.0f,100.0f);
  // LED now also warns on invalid measurements (fail-safe); physical thresholds unchanged.
  bool alert=!tempValid||!tdsValid||!clarityValid||(tdsValid&&tds>TDS_MAX)||(clarityValid&&clarity<CLARITY_MIN);
  digitalWrite(PIN_LED,alert?HIGH:LOW);
  String payload=String("{\"deviceId\":\"")+HYDRO_DEVICE_ID+"\",\"temperature\":"+numberOrNull(tempC,tempValid,1)+",\"tds\":"+numberOrNull(tds,tdsValid,1)+",\"clarity\":"+numberOrNull(clarity,clarityValid,1)+",\"alert\":"+jsonBool(alert)+",\"temperatureValid\":"+jsonBool(tempValid)+",\"tdsValid\":"+jsonBool(tdsValid)+",\"clarityValid\":"+jsonBool(clarityValid)+"}";
  Serial.println(payload);
  if(WiFi.status()!=WL_CONNECTED){Serial.println("Offline; local alert remains active.");return;}
  if(time(nullptr)<1700000000){Serial.println("Waiting for NTP clock before verified TLS connection.");return;}
  WiFiClientSecure tls;tls.setCACert(ROOT_CA);
  HTTPClient http;http.setConnectTimeout(5000);http.setTimeout(5000);
  if(!http.begin(tls,HYDRO_URL)){Serial.println("HTTPS initialization failed.");return;}
  http.addHeader("Content-Type","application/json");http.addHeader("X-Device-Key",HYDRO_DEVICE_KEY);
  int code=http.POST(payload);Serial.printf("HydroShield HTTP: %d\n",code);
  if(code<200||code>=300)Serial.println(code>0?http.getString():HTTPClient::errorToString(code));
  http.end();
}
