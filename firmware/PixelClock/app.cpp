#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <sys/time.h>
#include <esp_sntp.h>
#include "app.h"
#include "config.h"
#include "panel_output.h"
#include "pairing_routes.h"
#include "pairing_page.h"
#include "ui.h"
#include "brightness.h"
#include "buzzer_sfx.h"
#include "faces.h"
#include "original_gfx.h"
using namespace clockcore;
ClockConfig cfg;
GFXcanvas16 canvas(64,64);
static MatrixPanel_I2S_DMA* panel=nullptr;
static Preferences prefs;
static WebServer server(80);
static DNSServer pairingDNS;
static AlarmEngine alarmEngine;
static Debouncer keys;
static String ssid,password,deviceName,apPassword,apiToken;
static bool apiStarted=false,apRunning=false,mdnsStarted=false,timeSynced=false;
static volatile bool ntpEvent=false;
static uint32_t nextConnect=0,connectStarted=0,nextRender=0,lastSave=0;
static uint8_t attempts=0;
static bool connecting=false,hadIP=false;
static bool pendingWiFiChange=false;
static bool displayTest=false;
static unsigned displayTestPage=0;
static uint32_t disableWiFiAt=0;
static int64_t savedEpoch=0;
static int alarmIndex=0,menu=0,setting=0,faceSelection=0,faceSetting=0;
static void saveRainConfig(){
 prefs.putUChar("rainMode",ogfx::g_rainCtrl.mode);
 prefs.putBool("rainBolt",ogfx::g_rainCtrl.lightning);
 prefs.putBool("puddleTxt",ogfx::g_rainCtrl.rippleText);
}
static void saveFaceFx(){
 prefs.putBytes("faceFx",&ogfx::g_faceFx,sizeof(ogfx::g_faceFx));
}
static int faceFxMenuCount(unsigned face){
 switch(face){
  case 19: return 2; // 夜雨: 雨量, 闪电
  case 20: return 3; // 水滩: 雨量, 闪电, 水波字
  case 21: return 3; // 泳池: 锦鲤, 波光, 联动
  case 22: return 3; // 极光: 配色, 流星, 倒影
  case 23: return 3; // 霓虹巷: 霓虹, 雨势, 飞车
  case 24: return 2; // 樱鸟居: 时段, 风势
  case 25: return 2; // 电车: 窗景, 车速
  case 26: return 2; // 云海: 天色, 航灯
  case 27: return 3; // 月浪: 浪高, 月色, 浪花
  default: return 0;
 }
}
static unsigned lastFace=FACE_COUNT;
static uint32_t faceStarted=0;
static AlarmEditor alarmEditor;
static AutoBrightness ambientBrightness;
static bool autoBrightness=true;
static int ldrLow=15,ldrHigh=800;
static int lightAdc=0;
static uint32_t nextLightSample=0;
static uint8_t effectiveBrightness=8;
static void brightnessTick(bool force=false){
 uint32_t ms=millis();if(!force&&(int32_t)(ms-nextLightSample)<0)return;
 nextLightSample=ms+400;lightAdc=analogRead(PIN_LDR);
 uint8_t value=ambientBrightness.sample(lightAdc,cfg.brightness,autoBrightness);
 if(force||value!=effectiveBrightness){effectiveBrightness=value;if(panel)panel->setBrightness8(value);}
}
static void saveAutoBrightness(){
 prefs.putBool("autoBright",autoBrightness);
 prefs.putInt("ldrLow",ldrLow);
 prefs.putInt("ldrHigh",ldrHigh);
 ambientBrightness.calibrate(ldrLow,ldrHigh);
 ambientBrightness.reset();
 brightnessTick(true);
}
static int calendarYear=2026,calendarMonth=11;
static WeatherData weather;
static int weatherPage=0;
static bool weatherFetchDue=false;
static uint32_t nextWeatherFetch=0;
enum Screen{FACE,MENU,CALENDAR,WEATHER,ALARM_LIST,ALARM_EDIT,NETWORK,SETTINGS,FACE_PICK,FACE_SETTINGS};
static Screen screen=FACE;
static String notice;
static uint32_t noticeUntil=0;
static uint16_t WHITE=0xffff,CYAN=0x4e7f,GOLD=0xfde0,RED=0xf986,DIM=0x6b70;
static void save(){prefs.putBytes("config",&cfg,sizeof(cfg));}
static void message(const String&s){notice=s;noticeUntil=millis()+2200;}
static bool saneTime(int64_t t){return t>=1577836800LL&&t<7258118400LL;}
static tm localNow(){time_t t=time(nullptr);tm r={};localtime_r(&t,&r);return r;}
static String timezoneName(){String t="UTC";int minutes=cfg.utcOffsetMinutes;t+=minutes>=0?'-':'+';minutes=abs(minutes);t+=String(minutes/60);t+=':';if(minutes%60<10)t+='0';t+=String(minutes%60);return t;}
static void timezone(){setenv("TZ",timezoneName().c_str(),1);tzset();}
static void syncTime(){configTzTime(timezoneName().c_str(),"ntp.aliyun.com","ntp.tencent.com","pool.ntp.org");}
static void ntpDone(timeval*){ntpEvent=true;}
static ActiveBuzzerSfx buzzer;
static bool soundEnabled=true,hourlyChime=true;
static int lastChimeHour=-1;
static void playSfx(SfxId id){buzzer.play(id,millis(),soundEnabled);}
static void saveSoundConfig(){prefs.putBool("sound",soundEnabled);prefs.putBool("chime",hourlyChime);}
static void alarmOff(){buzzer.stop();}
static bool wifiStandby=false;
static uint32_t nextAutoSyncAt=0;
static void enterWifiStandby(){
 if(apRunning||screen==NETWORK)return;
 connecting=false;hadIP=false;attempts=0;
 server.stop();apiStarted=false;
 WiFi.disconnect(false,false);
 WiFi.mode(WIFI_OFF);
 wifiStandby=true;
 nextAutoSyncAt=millis()+900000UL; // Wake every 15 min for weather & NTP
}
static void wakeWifiForSync(){
 if(!cfg.wifiEnabled||ssid.isEmpty())return;
 wifiStandby=false;
 nextConnect=millis()+50;
}
static void connectWiFi(){
 if(!cfg.wifiEnabled||ssid.isEmpty())return;
 wifiStandby=false;
 WiFi.mode(apRunning?WIFI_AP_STA:WIFI_STA);
 WiFi.setSleep(WIFI_PS_MAX_MODEM);
 WiFi.setTxPower(WIFI_POWER_8_5dBm);
 WiFi.begin(ssid.c_str(),password.c_str());connecting=true;connectStarted=millis();
}
static void stopWiFi(){
 cfg.wifiEnabled=false;save();connecting=false;hadIP=false;attempts=0;wifiStandby=false;
 pendingWiFiChange=false;WiFi.disconnect(false,false);if(!apRunning){server.stop();apiStarted=false;WiFi.mode(WIFI_OFF);}message("已关闭联网");
}
static void startPairing(){
 wifiStandby=false;connecting=false;hadIP=false;
 WiFi.disconnect(false,false);
 WiFi.mode(WIFI_AP); // Pure AP mode (avoid AP+STA dual-radio flicker)
 WiFi.setTxPower(WIFI_POWER_8_5dBm);
 if(!WiFi.softAP(deviceName.c_str(),apPassword.c_str())){message("热点开启失败");return;}
 apRunning=true;pairingDNS.start(53,"*",WiFi.softAPIP());message("配网热点已开");
}
static void closePairing(){pairingDNS.stop();WiFi.softAPdisconnect(true);apRunning=false;if(!cfg.wifiEnabled){server.stop();apiStarted=false;}WiFi.mode(cfg.wifiEnabled?WIFI_STA:WIFI_OFF);message("配网热点已关");}
static void jsonReply(int code,const JsonDocument&d){String b;serializeJson(d,b);server.sendHeader("Cache-Control","no-store");server.send(code,"application/json; charset=utf-8",b);}
static void error(int code,const char*why){JsonDocument d;d["error"]=why;jsonReply(code,d);}
static bool authorized(){if(server.header("X-Clock-Token")!=apiToken){error(401,"需要配对码");return false;}return true;}
static bool readJson(JsonDocument&d){if(server.arg("plain").length()>8192){error(413,"请求过大");return false;}if(deserializeJson(d,server.arg("plain"))||!d.is<JsonObject>()){error(400,"JSON格式错误");return false;}return true;}
static void saveWeatherConfig(){
 prefs.putString("wName",weather.locName);
 prefs.putFloat("wLat",weather.lat);
 prefs.putFloat("wLon",weather.lon);
}
static void fetchWeather(){
 if(WiFi.status()!=WL_CONNECTED){weather.loading=false;return;}
 weather.loading=true;
 HTTPClient http;
 char url[280];
 snprintf(url,sizeof(url),
  "http://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,is_day&daily=temperature_2m_max,temperature_2m_min,weather_code&timezone=Asia%%2FShanghai&forecast_days=3",
  weather.lat,weather.lon);
 http.setConnectTimeout(3500);
 http.setTimeout(4500);
 bool ok=false;
 if(http.begin(url)){
  int code=http.GET();
  if(code==200){
   JsonDocument doc;
   if(!deserializeJson(doc,http.getString())){
    JsonObject cur=doc["current"];
    JsonObject daily=doc["daily"];
    if(!cur.isNull()&&!daily.isNull()){
     weather.temp=(int16_t)roundf(cur["temperature_2m"]|0.0f);
     weather.humidity=(int16_t)roundf(cur["relative_humidity_2m"]|0.0f);
     weather.wind=(int16_t)roundf(cur["wind_speed_10m"]|0.0f);
     weather.code=(uint8_t)(cur["weather_code"]|0);
     weather.isDay=(cur["is_day"]|1)!=0;
     JsonArray mx=daily["temperature_2m_max"],mn=daily["temperature_2m_min"],wc=daily["weather_code"];
     for(int i=0;i<3;i++){
      weather.days[i].maxT=(int16_t)roundf(mx[i]|0.0f);
      weather.days[i].minT=(int16_t)roundf(mn[i]|0.0f);
      weather.days[i].code=(uint8_t)(wc[i]|0);
     }
     weather.valid=true;
     weather.updatedAt=millis();
     ok=true;
    }
   }
  }
  http.end();
 }
 weather.loading=false;
 nextWeatherFetch=millis()+(ok?900000UL:300000UL);
}
static void status(){
 JsonDocument d;d["name"]=deviceName;d["version"]=CLOCK_FW_VERSION;d["profile"]=CLOCK_ADC_KEYS?"six-key-adc":"legacy-joystick";
 d["epoch"]=(int64_t)time(nullptr);d["timeSynced"]=timeSynced;d["hasTime"]=saneTime(time(nullptr));
 d["wifiEnabled"]=cfg.wifiEnabled;d["connected"]=WiFi.status()==WL_CONNECTED;d["ssid"]=ssid;
 d["ip"]=WiFi.status()==WL_CONNECTED?WiFi.localIP().toString():"";d["pairing"]=apRunning;
 d["autoBrightness"]=autoBrightness;d["effectiveBrightness"]=effectiveBrightness;d["lightAdc"]=lightAdc;
 d["ldrLow"]=ldrLow;d["ldrHigh"]=ldrHigh;
 d["soundEnabled"]=soundEnabled;d["hourlyChime"]=hourlyChime;
 d["rainMode"]=ogfx::g_rainCtrl.mode;d["rainLightning"]=ogfx::g_rainCtrl.lightning;d["puddleRippleText"]=ogfx::g_rainCtrl.rippleText;
 d["brightness"]=cfg.brightness;d["rotation"]=cfg.rotation;d["swapGB"]=cfg.swapGB;d["clockPhase"]=cfg.clockPhase;
 d["utcOffsetMinutes"]=cfg.utcOffsetMinutes;d["snoozeMinutes"]=cfg.snoozeMinutes;d["face"]=cfg.face;
 JsonArray faces=d["faces"].to<JsonArray>();for(unsigned i=0;i<FACE_COUNT;i++){JsonObject f=faces.add<JsonObject>();f["id"]=i;f["key"]=faceKey(i);f["name"]=faceName(i);}
 d["activeAlarm"]=alarmEngine.active;d["snoozeAt"]=alarmEngine.snoozeAt;
 JsonArray a=d["alarms"].to<JsonArray>();for(int i=0;i<MAX_ALARMS;i++){JsonObject x=a.add<JsonObject>();x["id"]=i;x["enabled"]=cfg.alarms[i].enabled;x["hour"]=cfg.alarms[i].hour;x["minute"]=cfg.alarms[i].minute;x["days"]=cfg.alarms[i].days;}
 JsonObject w=d["weather"].to<JsonObject>();w["name"]=weather.locName;w["lat"]=weather.lat;w["lon"]=weather.lon;w["valid"]=weather.valid;w["temp"]=weather.temp;w["humidity"]=weather.humidity;w["code"]=weather.code;w["desc"]=weatherDesc(weather.code);
 jsonReply(200,d);
}
static bool integer(JsonVariantConst v,int lo,int hi){return v.is<int>()&&v.as<int>()>=lo&&v.as<int>()<=hi;}
static void setupAPI(){
 registerPairingPages(server,[]{server.sendHeader("Cache-Control","no-store");server.send_P(200,"text/html; charset=utf-8",PAIRING_PAGE);});
 const char* headers[]={"X-Clock-Token","Origin"};server.collectHeaders(headers,2);
 server.on("/api/v1/hello",HTTP_GET,[]{JsonDocument d;d["name"]=deviceName;d["api"]=1;d["paired"]=server.header("X-Clock-Token")==apiToken;jsonReply(200,d);});
 server.on("/api/v1/state",HTTP_GET,[]{if(authorized())status();});
 server.on("/api/v1/config",HTTP_PUT,[]{
  if(!authorized())return;JsonDocument d;if(!readJson(d))return;
  ClockConfig next=cfg;
  struct Bound{const char*key;int lo,hi;};
  for(auto b:{Bound{"brightness",8,128},Bound{"rotation",0,3},Bound{"face",0,FACE_COUNT-1},Bound{"snoozeMinutes",1,30},Bound{"utcOffsetMinutes",-720,840}})
   if(!d[b.key].isNull()&&!integer(d[b.key],b.lo,b.hi)){error(400,"设置超出范围");return;}
  if(!d["swapGB"].isNull()&&!d["swapGB"].is<bool>()){error(400,"颜色设置无效");return;}
  if(!d["autoBrightness"].isNull()&&!d["autoBrightness"].is<bool>()){error(400,"自动亮度设置无效");return;}
  if(!d["soundEnabled"].isNull()&&!d["soundEnabled"].is<bool>()){error(400,"音效设置无效");return;}
  if(!d["hourlyChime"].isNull()&&!d["hourlyChime"].is<bool>()){error(400,"整点报时设置无效");return;}
  if(!d["rainMode"].isNull()&&!integer(d["rainMode"],0,3)){error(400,"雨量模式超出范围");return;}
  if(!d["rainLightning"].isNull()&&!d["rainLightning"].is<bool>()){error(400,"闪电设置无效");return;}
  if(!d["puddleRippleText"].isNull()&&!d["puddleRippleText"].is<bool>()){error(400,"水波文字设置无效");return;}
  if(!d["ldrLow"].isNull()&&!integer(d["ldrLow"],0,2000)){error(400,"光敏下限超出范围");return;}
  if(!d["ldrHigh"].isNull()&&!integer(d["ldrHigh"],150,4095)){error(400,"光敏上限超出范围");return;}
  int nextLow=d["ldrLow"]|ldrLow,nextHigh=d["ldrHigh"]|ldrHigh;
  if(nextHigh-nextLow<64){error(400,"光敏上下限差值过小");return;}
  ldrLow=nextLow;ldrHigh=nextHigh;
  autoBrightness=d["autoBrightness"]|autoBrightness;
  soundEnabled=d["soundEnabled"]|soundEnabled;
  hourlyChime=d["hourlyChime"]|hourlyChime;
  ogfx::g_rainCtrl.mode=(uint8_t)(d["rainMode"]|(int)ogfx::g_rainCtrl.mode);
  ogfx::g_rainCtrl.lightning=d["rainLightning"]|ogfx::g_rainCtrl.lightning;
  ogfx::g_rainCtrl.rippleText=d["puddleRippleText"]|ogfx::g_rainCtrl.rippleText;
  if(!soundEnabled)buzzer.stop();
  next.brightness=d["brightness"]|next.brightness;next.rotation=d["rotation"]|next.rotation;next.face=d["face"]|next.face;
  next.snoozeMinutes=d["snoozeMinutes"]|next.snoozeMinutes;next.utcOffsetMinutes=d["utcOffsetMinutes"]|next.utcOffsetMinutes;next.swapGB=d["swapGB"]|next.swapGB;
  cfg=next;timezone();saveAutoBrightness();saveSoundConfig();saveRainConfig();save();status();
 });
 server.on("/api/v1/alarms",HTTP_PUT,[]{
  if(!authorized())return;JsonDocument d;if(!readJson(d))return;JsonArray a=d["alarms"].as<JsonArray>();
  if(a.isNull()||a.size()!=MAX_ALARMS){error(400,"必须包含8个闹钟");return;}
  Alarm copy[MAX_ALARMS];int i=0;
  for(JsonObject x:a){if(!x["enabled"].is<bool>()||!integer(x["hour"],0,23)||!integer(x["minute"],0,59)||!integer(x["days"],0,127)){error(400,"闹钟参数无效");return;}copy[i++]={x["enabled"].as<bool>(),x["hour"].as<uint8_t>(),x["minute"].as<uint8_t>(),x["days"].as<uint8_t>()};}
  memcpy(cfg.alarms,copy,sizeof(copy));alarmEngine.dismiss();alarmOff();save();status();
 });
 server.on("/api/v1/wifi",HTTP_PUT,[]{
  if(!authorized())return;JsonDocument d;if(!readJson(d))return;
  if(!d["ssid"].is<const char*>()||!d["password"].is<const char*>()){error(400,"缺少WiFi名称或密码");return;}
  String s=d["ssid"].as<String>(),p=d["password"].as<String>();
  if(s.length()<1||s.length()>32||(p.length()!=0&&(p.length()<8||p.length()>63))){error(400,"WiFi名称1到32字节，密码8到63字节或留空");return;}
  ssid=s;password=p;prefs.putString("ssid",ssid);prefs.putString("password",password);cfg.wifiEnabled=true;save();
  nextConnect=millis()+4000;pendingWiFiChange=true;connecting=false;JsonDocument r;r["saved"]=true;r["message"]="已保存，时钟将连接目标Wi-Fi并校时。";jsonReply(200,r);
 });
 server.on("/api/v1/network",HTTP_POST,[]{if(!authorized())return;JsonDocument d;if(!readJson(d))return;if(!d["enabled"].is<bool>()){error(400,"enabled无效");return;}if(d["enabled"].as<bool>()){disableWiFiAt=0;cfg.wifiEnabled=true;save();nextConnect=millis()+150;attempts=0;}else{cfg.wifiEnabled=false;save();disableWiFiAt=millis()+500;}status();});
 server.on("/api/v1/sync",HTTP_POST,[]{if(!authorized())return;if(WiFi.status()!=WL_CONNECTED){error(409,"先连接WiFi");return;}syncTime();JsonDocument r;r["queued"]=true;jsonReply(202,r);});
 server.on("/api/v1/alarm-action",HTTP_POST,[]{if(!authorized())return;JsonDocument d;if(!readJson(d))return;String action=d["action"]|"";if(action=="snooze")alarmEngine.snooze(time(nullptr),cfg.snoozeMinutes);else if(action=="dismiss")alarmEngine.dismiss();else{error(400,"action无效");return;}alarmOff();status();});
 server.on("/api/v1/weather",HTTP_PUT,[]{
  if(!authorized())return;JsonDocument d;if(!readJson(d))return;
  if(!d["lat"].is<float>()&&!d["lat"].is<double>()&&!d["lat"].is<int>()){error(400,"缺少纬度");return;}
  if(!d["lon"].is<float>()&&!d["lon"].is<double>()&&!d["lon"].is<int>()){error(400,"缺少经度");return;}
  float lat=d["lat"].as<float>(),lon=d["lon"].as<float>();
  if(lat<3.0f||lat>55.0f||lon<72.0f||lon>136.0f){error(400,"经纬度超出中国范围");return;}
  String nm=d["name"]|"中国";nm.trim();if(nm.isEmpty())nm="中国";
  strncpy(weather.locName,nm.c_str(),sizeof(weather.locName)-1);weather.locName[sizeof(weather.locName)-1]='\0';
  weather.lat=lat;weather.lon=lon;weather.valid=false;saveWeatherConfig();
  weatherFetchDue=true;nextWeatherFetch=millis()+300;
  status();
 });
 server.on("/api/v1/weather/refresh",HTTP_POST,[]{if(!authorized())return;weatherFetchDue=true;nextWeatherFetch=millis()+100;JsonDocument r;r["queued"]=true;jsonReply(202,r);});
 server.onNotFound([]{if(apRunning&&server.method()==HTTP_GET&&!server.uri().startsWith("/api/")){server.sendHeader("Location","http://192.168.4.1/");server.send(302,"text/plain","");return;}error(404,"接口不存在");});
}
static void networkTick(){
 if(apRunning)pairingDNS.processNextRequest();
 uint32_t ms=millis();bool online=WiFi.status()==WL_CONNECTED;
 if(disableWiFiAt&&(int32_t)(ms-disableWiFiAt)>=0){disableWiFiAt=0;stopWiFi();online=false;}
 if(pendingWiFiChange&&(int32_t)(ms-nextConnect)>=0){pendingWiFiChange=false;if(apRunning){pairingDNS.stop();WiFi.softAPdisconnect(true);apRunning=false;}WiFi.disconnect(false,false);hadIP=false;online=false;connectWiFi();}
 if(online&&!hadIP){hadIP=true;connecting=false;attempts=0;
  syncTime();
  weatherFetchDue=true;nextWeatherFetch=millis()+2000;
  if(!mdnsStarted&&MDNS.begin(deviceName.c_str())){MDNS.addService("pixelclock","tcp",80);mdnsStarted=true;}
 }
 if(online&&(weatherFetchDue||(nextWeatherFetch&&(int32_t)(ms-nextWeatherFetch)>=0))){
  weatherFetchDue=false;
  fetchWeather();
 }
 if(!online){hadIP=false;
  if(wifiStandby){
   if(cfg.wifiEnabled&&!ssid.isEmpty()&&(screen==NETWORK||weatherFetchDue||(nextAutoSyncAt&&(int32_t)(ms-nextAutoSyncAt)>=0))){
    wakeWifiForSync();
   }
  }else{
   if(connecting&&ms-connectStarted>16000){connecting=false;attempts=min(6,(int)attempts+1);nextConnect=ms+min(60000,3000*(1<<attempts));WiFi.disconnect(false,false);}
   if(cfg.wifiEnabled&&!ssid.isEmpty()&&!apRunning&&!connecting&&(int32_t)(ms-nextConnect)>=0)connectWiFi();
  }
 }
 if(online&&!apRunning&&screen!=NETWORK&&timeSynced&&weather.valid&&!weatherFetchDue&&!weather.loading&&(int32_t)(ms-weather.updatedAt)>3000){
  enterWifiStandby();
 }
 if(ntpEvent){ntpEvent=false;timeSynced=true;savedEpoch=time(nullptr);prefs.putLong64("lastEpoch",savedEpoch);lastSave=ms;tm nt=localNow();lastChimeHour=nt.tm_hour;message("网络对时成功");playSfx(SFX_SYNC);}
 if(timeSynced&&ms-lastSave>3600000){lastSave=ms;prefs.putLong64("lastEpoch",(int64_t)time(nullptr));}
 if((apRunning||online)&&!apiStarted){server.begin();apiStarted=true;}
 if(apiStarted&&(apRunning||online))server.handleClient();
}
static Key rawKey(){
 if(!digitalRead(PIN_SET))return CONFIRM;if(!digitalRead(PIN_BACK))return BACK;
 if(CLOCK_ADC_KEYS){
  static uint32_t nextAdcMs=0;static Key lastAdc=NONE;
  uint32_t now=millis();
  if((int32_t)(now-nextAdcMs)>=0){nextAdcMs=now+20;lastAdc=adcKey(analogReadMilliVolts(PIN_ADC));}
  return lastAdc;
 }
 if(!digitalRead(PIN_CENTER))return CONFIRM;
 if(!digitalRead(LEGACY_UP))return UP;if(!digitalRead(LEGACY_DOWN))return DOWN;
 if(!digitalRead(LEGACY_LEFT))return LEFT;if(!digitalRead(LEGACY_RIGHT))return RIGHT;
 return NONE;
}
static void keyAction(Key k){
 if(k==NONE)return;
 if(displayTest){if(k==BACK){displayTest=false;screen=FACE;}else if(k==CONFIRM)displayTestPage=(displayTestPage+1)%3;return;}
 if(alarmEngine.active>=0){if(k==CONFIRM)alarmEngine.snooze(time(nullptr),cfg.snoozeMinutes);else alarmEngine.dismiss();alarmOff();return;}
 if(screen==ALARM_EDIT){auto result=alarmEditor.handle(k,cfg.alarms[alarmIndex]);if(result==AlarmEditor::SAVE){save();playSfx(SFX_CONFIRM);}else if(result==AlarmEditor::LEAVE){screen=ALARM_LIST;playSfx(SFX_BACK);}else playSfx(k==CONFIRM?SFX_CONFIRM:SFX_TICK);return;}
 if(k==BACK){
  if(screen==FACE){
   ogfx::g_faceAction.faceId=cfg.face;
   ogfx::g_faceAction.nonce++;
   ogfx::g_faceAction.lastMs=millis();
   if(cfg.face==19||cfg.face==20)ogfx::g_rainCtrl.boltNonce++;
   playSfx(SFX_CONFIRM);
   return;
  }
  screen=FACE;playSfx(SFX_BACK);return;
 }
 if(!(screen==SETTINGS&&(setting==5||setting==6)&&(k==LEFT||k==RIGHT)))playSfx(k==CONFIRM?SFX_CONFIRM:SFX_TICK);
 tm now=localNow();
 switch(screen){
 case FACE:
  if(k==CONFIRM)screen=MENU;
  else if(k==UP){
   if(faceFxMenuCount(cfg.face)>0){faceSetting=0;screen=FACE_SETTINGS;}
   else{faceSelection=cfg.face;screen=FACE_PICK;}
  }
  else if(k==DOWN){screen=CALENDAR;calendarYear=now.tm_year+1900;calendarMonth=now.tm_mon+1;}
  else if(k==LEFT||k==RIGHT){cfg.face=(cfg.face+(k==RIGHT?1:(FACE_COUNT-1)))%FACE_COUNT;save();}
  break;
 case FACE_SETTINGS:{
  int cnt=faceFxMenuCount(cfg.face);
  if(cnt<=0){screen=FACE;break;}
  if(k==UP)faceSetting=(faceSetting+cnt-1)%cnt;
  if(k==DOWN)faceSetting=(faceSetting+1)%cnt;
  if(k==LEFT||k==RIGHT){
   int d=k==RIGHT?1:-1;
   auto& fx=ogfx::g_faceFx;
   switch(cfg.face){
    case 19: // 夜雨
     if(faceSetting==0){ogfx::g_rainCtrl.mode=(uint8_t)((ogfx::g_rainCtrl.mode+4+d)%4);saveRainConfig();}
     else{ogfx::g_rainCtrl.lightning=!ogfx::g_rainCtrl.lightning;if(ogfx::g_rainCtrl.lightning)ogfx::g_rainCtrl.boltNonce++;saveRainConfig();}
     break;
    case 20: // 水滩
     if(faceSetting==0){ogfx::g_rainCtrl.mode=(uint8_t)((ogfx::g_rainCtrl.mode+4+d)%4);saveRainConfig();}
     else if(faceSetting==1){ogfx::g_rainCtrl.lightning=!ogfx::g_rainCtrl.lightning;if(ogfx::g_rainCtrl.lightning)ogfx::g_rainCtrl.boltNonce++;saveRainConfig();}
     else{ogfx::g_rainCtrl.rippleText=!ogfx::g_rainCtrl.rippleText;saveRainConfig();}
     break;
    case 21: // 泳池
     if(faceSetting==0)fx.poolKoi=(uint8_t)((fx.poolKoi+4+d)%4);
     else if(faceSetting==1)fx.poolCaustic=(uint8_t)((fx.poolCaustic+3+d)%3);
     else fx.poolDayAuto=!fx.poolDayAuto;
     saveFaceFx();break;
    case 22: // 极光
     if(faceSetting==0)fx.auroraPal=(uint8_t)((fx.auroraPal+3+d)%3);
     else if(faceSetting==1)fx.auroraMeteor=(uint8_t)((fx.auroraMeteor+3+d)%3);
     else fx.auroraReflect=!fx.auroraReflect;
     saveFaceFx();break;
    case 23: // 霓虹巷
     if(faceSetting==0)fx.cyberTheme=(uint8_t)((fx.cyberTheme+3+d)%3);
     else if(faceSetting==1)fx.cyberRain=(uint8_t)((fx.cyberRain+3+d)%3);
     else fx.cyberTraffic=!fx.cyberTraffic;
     saveFaceFx();break;
    case 24: // 樱鸟居
     if(faceSetting==0)fx.sakuraTime=(uint8_t)((fx.sakuraTime+4+d)%4);
     else fx.sakuraWind=(uint8_t)((fx.sakuraWind+3+d)%3);
     saveFaceFx();break;
    case 25: // 电车
     if(faceSetting==0)fx.trainTime=(uint8_t)((fx.trainTime+4+d)%4);
     else fx.trainSpeed=(uint8_t)((fx.trainSpeed+3+d)%3);
     saveFaceFx();break;
    case 26: // 云海
     if(faceSetting==0)fx.cloudMode=(uint8_t)((fx.cloudMode+4+d)%4);
     else fx.cloudStrobe=!fx.cloudStrobe;
     saveFaceFx();break;
    case 27: // 月浪
     if(faceSetting==0)fx.waveSwell=(uint8_t)((fx.waveSwell+3+d)%3);
     else if(faceSetting==1)fx.waveStyle=(uint8_t)((fx.waveStyle+3+d)%3);
     else fx.waveSpray=!fx.waveSpray;
     saveFaceFx();break;
   }
  }
  if(k==CONFIRM){screen=FACE;saveRainConfig();saveFaceFx();}
  break;
 }
 case MENU:
  if(k==UP)menu=(menu+5)%6;if(k==DOWN)menu=(menu+1)%6;
  if(k==CONFIRM){const Screen targets[]={FACE_PICK,CALENDAR,WEATHER,ALARM_LIST,NETWORK,SETTINGS};screen=targets[menu];setting=0;weatherPage=0;faceSelection=cfg.face;calendarYear=now.tm_year+1900;calendarMonth=now.tm_mon+1;}break;
 case WEATHER:
  if(k==LEFT||k==RIGHT||k==UP||k==DOWN)weatherPage=1-weatherPage;
  if(k==CONFIRM){if(cfg.wifiEnabled&&!ssid.isEmpty()){weatherFetchDue=true;nextWeatherFetch=millis();wakeWifiForSync();message("刷新天气");}else message("请先联网");}break;
 case FACE_PICK:
  if(k==LEFT||k==UP)faceSelection=(faceSelection+FACE_COUNT-1)%FACE_COUNT;
  if(k==RIGHT||k==DOWN)faceSelection=(faceSelection+1)%FACE_COUNT;
  if(k==CONFIRM){cfg.face=faceSelection;save();screen=FACE;}break;
 case CALENDAR:
  if(k==LEFT){if(--calendarMonth<1){calendarMonth=12;calendarYear--;}}
  if(k==RIGHT){if(++calendarMonth>12){calendarMonth=1;calendarYear++;}}
  if(k==DOWN){screen=ALARM_LIST;break;}
  if(k==UP){screen=FACE;break;}
  if(k==CONFIRM){calendarYear=now.tm_year+1900;calendarMonth=now.tm_mon+1;}calendarYear=constrain(calendarYear,2020,2199);break;
 case ALARM_LIST:
  if(k==UP||k==LEFT)alarmIndex=(alarmIndex+7)%8;if(k==DOWN||k==RIGHT)alarmIndex=(alarmIndex+1)%8;
  if(k==CONFIRM){alarmEditor.reset();screen=ALARM_EDIT;}break;
 case ALARM_EDIT:break; // Handled before the global BACK action.
 case NETWORK:
  if(k==UP||k==DOWN)setting=1-setting;
  if(k==CONFIRM){if(setting==0){if(cfg.wifiEnabled)stopWiFi();else if(ssid.isEmpty())message("请先配网");else{cfg.wifiEnabled=true;save();nextConnect=millis()+100;message("连接WiFi");}}else{if(apRunning)closePairing();else startPairing();}}break;
 case SETTINGS:
  if(k==UP)setting=(setting+6)%7;if(k==DOWN)setting=(setting+1)%7;
  if(k==LEFT||k==RIGHT){int d=k==RIGHT?1:-1;if(setting==0){cfg.brightness=constrain((int)cfg.brightness+d*8,8,128);brightnessTick(true);}else if(setting==1)cfg.rotation=(cfg.rotation+4+d)%4;else if(setting==2)cfg.swapGB=!cfg.swapGB;else if(setting==3){autoBrightness=!autoBrightness;saveAutoBrightness();}else if(setting==4){ldrHigh=constrain(ldrHigh+d*50,150,3000);saveAutoBrightness();}else if(setting==5){soundEnabled=!soundEnabled;saveSoundConfig();if(soundEnabled)playSfx(SFX_CONFIRM);else buzzer.stop();}else{hourlyChime=!hourlyChime;saveSoundConfig();if(hourlyChime&&soundEnabled)playSfx(SFX_HOURLY);else playSfx(SFX_TICK);}save();}
  if(k==CONFIRM){screen=FACE;save();}break;
 }
}
static void small(const String&s,int x,int y,uint16_t c=0xffff){uiText(canvas,s.c_str(),x,y,c);}
static void title(const char*s){canvas.fillScreen(0x0863);canvas.drawFastHLine(0,10,64,CYAN);small(s,3,1,GOLD);}
static void row(int y,const String&s,bool selected){if(selected){canvas.fillRect(2,y-1,60,10,0x1949);canvas.fillTriangle(3,y+2,3,y+6,6,y+4,GOLD);}small(s,9,y,selected?WHITE:DIM);}
static void render(){
 tm t=localNow();bool valid=saneTime(time(nullptr));canvas.setRotation(0);
 if(screen==FACE){
  ogfx::g_rainCtrl.weatherValid=weather.valid;
  ogfx::g_rainCtrl.weatherCode=weather.code;
  ogfx::g_rainCtrl.windSpeed=weather.wind;
  ogfx::g_rainCtrl.isDay=weather.isDay;
  if(lastFace!=cfg.face){lastFace=cfg.face;faceStarted=millis();}
  renderFace(canvas,cfg.face,t,valid,millis()-faceStarted);
 }
 else if(screen==FACE_SETTINGS){
  const auto& fx=ogfx::g_faceFx;
  static const char* const RM_NAMES[4]={"自动","小雨","中雨","暴雨"};
  static const char* const KOI_NAMES[4]={"无鱼","1条","2条","3条"};
  static const char* const CAUST_NAMES[3]={"柔和","标准","强烈"};
  static const char* const AUR_NAMES[3]={"翡翠","冰青","绯红"};
  static const char* const MET_NAMES[3]={"关","适中","频繁"};
  static const char* const CYB_NAMES[3]={"青粉","金蓝","毒绿"};
  static const char* const CRAIN_NAMES[3]={"关","微雨","大雨"};
  static const char* const SAK_T[4]={"暮色","夜樱","晴昼","自动"};
  static const char* const SAK_W[3]={"微风","中等","吹雪"};
  static const char* const TRN_T[4]={"日落","夜景","晴空","自动"};
  static const char* const TRN_S[3]={"慢行","标准","疾驰"};
  static const char* const CLD_M[4]={"日出","星空","晴昼","自动"};
  static const char* const WAV_H[3]={"平缓","标准","巨浪"};
  static const char* const WAV_C[3]={"金月","赤月","蓝月"};
  const char* hdr="表盘设置";
  String rows[3];int cnt=faceFxMenuCount(cfg.face);
  String foot="左右切换 A返回";uint16_t footCol=DIM;
  switch(cfg.face){
   case 19:
    hdr="夜雨设置";
    rows[0]=String("雨量 ")+RM_NAMES[ogfx::g_rainCtrl.mode&3];
    rows[1]=ogfx::g_rainCtrl.lightning?"闪电 开":"闪电 关";
    if(ogfx::g_rainCtrl.mode==0){foot=weather.valid?(String("联动:")+weatherDesc(weather.code)):"联动:未联网";footCol=CYAN;}
    break;
   case 20:
    hdr="水滩设置";
    rows[0]=String("雨量 ")+RM_NAMES[ogfx::g_rainCtrl.mode&3];
    rows[1]=ogfx::g_rainCtrl.lightning?"闪电 开":"闪电 关";
    rows[2]=ogfx::g_rainCtrl.rippleText?"水波字 开":"水波字 关";
    if(ogfx::g_rainCtrl.mode==0){foot=weather.valid?(String("联动:")+weatherDesc(weather.code)):"联动:未联网";footCol=CYAN;}
    break;
   case 21:
    hdr="泳池设置";
    rows[0]=String("锦鲤 ")+KOI_NAMES[fx.poolKoi&3];
    rows[1]=String("波光 ")+CAUST_NAMES[fx.poolCaustic%3];
    rows[2]=fx.poolDayAuto?"联动 开":"联动 关";
    if(fx.poolDayAuto&&weather.valid){foot=String("天色:")+weatherDesc(weather.code);footCol=CYAN;}
    break;
   case 22:
    hdr="极光设置";
    rows[0]=String("配色 ")+AUR_NAMES[fx.auroraPal%3];
    rows[1]=String("流星 ")+MET_NAMES[fx.auroraMeteor%3];
    rows[2]=fx.auroraReflect?"倒影 开":"倒影 关";
    break;
   case 23:
    hdr="雨巷设置";
    rows[0]=String("霓虹 ")+CYB_NAMES[fx.cyberTheme%3];
    rows[1]=String("雨势 ")+CRAIN_NAMES[fx.cyberRain%3];
    rows[2]=fx.cyberTraffic?"飞车 开":"飞车 关";
    break;
   case 24:
    hdr="樱花设置";
    rows[0]=String("时段 ")+SAK_T[fx.sakuraTime&3];
    rows[1]=String("风势 ")+SAK_W[fx.sakuraWind%3];
    break;
   case 25:
    hdr="电车设置";
    rows[0]=String("窗景 ")+TRN_T[fx.trainTime&3];
    rows[1]=String("车速 ")+TRN_S[fx.trainSpeed%3];
    break;
   case 26:
    hdr="云海设置";
    rows[0]=String("天色 ")+CLD_M[fx.cloudMode&3];
    rows[1]=fx.cloudStrobe?"航灯 开":"航灯 关";
    break;
   case 27:
    hdr="月浪设置";
    rows[0]=String("浪高 ")+WAV_H[fx.waveSwell%3];
    rows[1]=String("月色 ")+WAV_C[fx.waveStyle%3];
    rows[2]=fx.waveSpray?"浪花 开":"浪花 关";
    break;
  }
  title(hdr);
  for(int j=0;j<cnt;j++)row(14+j*12,rows[j],j==faceSetting);
  small(foot,0,56,footCol);
 }
 else if(screen==MENU){uiMenu(canvas,menu,millis());}
 else if(screen==FACE_PICK){title("选择表盘");for(int j=0;j<4;j++){int i=(faceSelection/4)*4+j;if(i<FACE_COUNT)row(13+j*10,String(i+1)+" "+faceName(i),i==faceSelection);}small("A确认 B返回",0,55,DIM);}
 else if(screen==CALENDAR){uiCalendar(canvas,calendarYear,calendarMonth,t,valid,millis());}
 else if(screen==WEATHER){uiWeather(canvas,weather,weatherPage,millis());}
 else if(screen==ALARM_LIST){title("闹钟");for(int j=0;j<4;j++){int i=(alarmIndex/4)*4+j;Alarm&a=cfg.alarms[i];char b[22];snprintf(b,sizeof(b),"%d %02d:%02d %c",i+1,a.hour,a.minute,a.enabled?'+':'-');row(14+j*11,b,i==alarmIndex);}small("A选择 B返回",0,56,DIM);}
 else if(screen==ALARM_EDIT){title(alarmEditor.editing?"修改闹钟":"选择项目");Alarm&a=cfg.alarms[alarmIndex];int field=alarmEditor.field;uint16_t active=alarmEditor.editing?CYAN:GOLD;char b[15];snprintf(b,sizeof(b),"%02d",a.hour);small(b,14,19,field==0?active:WHITE);small(":",27,19);snprintf(b,sizeof(b),"%02d",a.minute);small(b,34,19,field==1?active:WHITE);small(a.days==31?"工作日":a.days==96?"周末":a.days==0?"仅一次":a.days==127?"每天":"自定义",9,35,field==2?active:WHITE);small(a.enabled?"已开启":"已关闭",9,47,field==3?active:WHITE);small(alarmEditor.editing?"A/B保存":"A编辑 B返回",0,56,DIM);}
 else if(screen==NETWORK){title("WiFi配网");row(13,cfg.wifiEnabled?"联网 开":"联网 关",setting==0);row(24,uiPairingLabel(apRunning),setting==1);
  if(apRunning){small("码:"+apiToken,0,36,GOLD);small("192.168.",0,46);small("4.1",0,55);}
  else if(WiFi.status()==WL_CONNECTED){String ip=WiFi.localIP().toString();int cut=ip.lastIndexOf('.');small(ip.substring(0,cut+1),0,38);small(ip.substring(cut+1),0,48);small(timeSynced?"已对时":"对时中",0,56,timeSynced?CYAN:GOLD);}
  else small(connecting?"连接中":ssid.isEmpty()?"请先配网":"等待WiFi",0,43,GOLD);
 }
 else if(screen==SETTINGS){
  title("设置");
  String rows[7]={"亮度 "+String(cfg.brightness),"旋转 "+String(cfg.rotation*90),cfg.swapGB?"色序 RBG":"色序 RGB",autoBrightness?"光敏 开":"光敏 关","阈值 "+String(ldrHigh),soundEnabled?"音效 开":"音效 关",hourlyChime?"报时 开":"报时 关"};
  int first=setting<4?0:setting-3;
  for(int j=0;j<4;j++){int i=first+j;row(13+j*10,rows[i],i==setting);}
  if(setting==3||setting==4)small("光:"+String(lightAdc)+" 亮:"+String(effectiveBrightness),0,56,CYAN);
  else if(setting==6)small("8-22点报时",0,56,CYAN);
  else small("左右调节 A返回",0,56,DIM);
 }
 if(alarmEngine.active>=0){canvas.fillScreen((millis()/500)%2?0x18a3:0x0000);small("闹钟响了",0,5,GOLD);char b[12];snprintf(b,sizeof(b),"%02d:%02d",t.tm_hour,t.tm_min);small(b,12,25);small("A稍后提醒",0,44,CYAN);small("B停止",8,55);}
 else if((int32_t)(noticeUntil-millis())>0){canvas.fillRect(0,54,64,10,0);small(notice,0,55,GOLD);}
 if(displayTest)uiPanelTest(canvas,displayTestPage,millis());
 if(panel){panel->setRotation(cfg.rotation);uint16_t* b=canvas.getBuffer();
  for(int y=0;y<64;y++){
   uint16_t* row=b+y*64;
   for(int x=0;x<64;x++){
    uint16_t c=row[x];
    if(cfg.swapGB){uint8_t r=(c>>11)&31,g=(c>>5)&63,bl=c&31;panel->drawPixel(x,y,(r<<11)|((bl<<1)<<5)|(g>>1));}
    else panel->drawPixel(x,y,c);
   }
  }
  panel->flipDMABuffer();
 }
}
void clockSetup(){
 buzzer.begin(PIN_BUZZER);Serial.begin(115200);Serial0.begin(115200);prefs.begin("pixelclock",false);
 ClockConfig stored;if(prefs.getBytesLength("config")==sizeof(stored)){prefs.getBytes("config",&stored,sizeof(stored));if(stored.magic==cfg.magic&&(stored.version==1||stored.version==2))cfg=stored;}
 bool migrated=migrateDisplayProfile(cfg);
 autoBrightness=prefs.getBool("autoBright",true);
 soundEnabled=prefs.getBool("sound",true);
 hourlyChime=prefs.getBool("chime",true);
 ogfx::g_rainCtrl.mode=prefs.getUChar("rainMode",0);
 if(ogfx::g_rainCtrl.mode>3)ogfx::g_rainCtrl.mode=0;
 ogfx::g_rainCtrl.lightning=prefs.getBool("rainBolt",true);
 ogfx::g_rainCtrl.rippleText=prefs.getBool("puddleTxt",true);
 if(prefs.getBytesLength("faceFx")==sizeof(ogfx::FaceFxConfig)){
  ogfx::FaceFxConfig tmp;
  prefs.getBytes("faceFx",&tmp,sizeof(tmp));
  if(tmp.magic==0x46&&tmp.version==1){
   tmp.poolKoi&=3; tmp.poolCaustic%=3;
   tmp.auroraPal%=3; tmp.auroraMeteor%=3;
   tmp.cyberTheme%=3; tmp.cyberRain%=3;
   tmp.sakuraTime&=3; tmp.sakuraWind%=3;
   tmp.trainTime&=3; tmp.trainSpeed%=3;
   tmp.cloudMode&=3;
   tmp.waveSwell%=3; tmp.waveStyle%=3;
   ogfx::g_faceFx=tmp;
  }
 }
 ldrLow=prefs.getInt("ldrLow",15);
 ldrHigh=prefs.getInt("ldrHigh",800);
 if(ldrLow<0||ldrLow>2000||ldrHigh<150||ldrHigh>4095||ldrHigh-ldrLow<64){ldrLow=15;ldrHigh=800;}
 ambientBrightness.calibrate(ldrLow,ldrHigh);
 if(cfg.brightness<8||cfg.brightness>128)cfg.brightness=64;if(cfg.rotation>3)cfg.rotation=0;
 if(cfg.utcOffsetMinutes< -720||cfg.utcOffsetMinutes>840)cfg.utcOffsetMinutes=480;
 if(cfg.snoozeMinutes<1||cfg.snoozeMinutes>30)cfg.snoozeMinutes=5;if(cfg.face>=FACE_COUNT)cfg.face=0;
 for(auto&a:cfg.alarms)if(!validAlarm(a))a=Alarm();
 if(migrated)save();
 ssid=prefs.getString("ssid","");password=prefs.getString("password","");apiToken=prefs.getString("token","");
 String wn=prefs.getString("wName","北京");strncpy(weather.locName,wn.c_str(),sizeof(weather.locName)-1);weather.locName[sizeof(weather.locName)-1]='\0';
 float wlat=prefs.getFloat("wLat",39.9042f),wlon=prefs.getFloat("wLon",116.4074f);
 if(wlat>=3.0f&&wlat<=55.0f&&wlon>=72.0f&&wlon<=136.0f){weather.lat=wlat;weather.lon=wlon;}
 apiToken="00000000";prefs.putString("token",apiToken);
 apPassword=apiToken;uint32_t mac=(uint32_t)ESP.getEfuseMac();char n[24];snprintf(n,sizeof(n),"PixelClock-%04X",(unsigned)(mac&65535));deviceName=n;
 timezone();savedEpoch=prefs.getLong64("lastEpoch",0);if(saneTime(savedEpoch)){timeval tv={(time_t)savedEpoch,0};settimeofday(&tv,nullptr);tm bt=localNow();lastChimeHour=bt.tm_hour;}
 pinMode(PIN_SET,INPUT_PULLUP);pinMode(PIN_BACK,INPUT_PULLUP);
 displayTest=!digitalRead(PIN_BACK); // Hold B during power-on for panel diagnostics.
 if(CLOCK_ADC_KEYS){pinMode(PIN_ADC,INPUT);analogReadResolution(12);analogSetPinAttenuation(PIN_ADC,ADC_11db);}
 else for(int p:{LEGACY_UP,LEGACY_DOWN,LEGACY_LEFT,LEGACY_RIGHT,PIN_CENTER})pinMode(p,INPUT_PULLUP);
 pinMode(PIN_LDR,INPUT);analogReadResolution(12);analogSetPinAttenuation(PIN_LDR,ADC_11db);brightnessTick(true);
 HUB75_I2S_CFG hw(64,64,1);hw.gpio={PIN_R1,PIN_G1,PIN_B1,PIN_R2,PIN_G2,PIN_B2,PIN_A,PIN_B,PIN_C,PIN_D,PIN_E,PIN_LAT,PIN_OE,PIN_CLK};
 hw.double_buff=true;hw.latch_blanking=2;hw.min_refresh_rate=240;hw.i2sspeed=HUB75_I2S_CFG::HZ_16M;hw.clkphase=cfg.clockPhase;
 hw.setPixelColorDepthBits(6);
 panel=new MatrixPanel_I2S_DMA(hw);if(!startClockPanel(*panel,effectiveBrightness)){Serial.println("ERROR display initialization");Serial0.println("ERROR display initialization");delete panel;panel=nullptr;}
 screen=FACE;render(); // Display first. Wi-Fi and NTP never gate startup.
 playSfx(SFX_BOOT);
 sntp_set_time_sync_notification_cb(ntpDone);setupAPI();nextConnect=millis()+1200;
 int refreshHz=panel?panel->calculated_refresh_rate:0;
 Serial.printf("PixelClock %s profile=%s display=%s 64x64 hz=%d dbuf=1 RGB=%s rotation=%u phase=%u test=%u ldr=%d(%d..%d) eff=%u sfx=%u/%u\n",CLOCK_FW_VERSION,CLOCK_ADC_KEYS?"ADC":"legacy",panel?"ready":"failed",refreshHz,cfg.swapGB?"RBG":"RGB",cfg.rotation*90,cfg.clockPhase,displayTest,lightAdc,ldrLow,ldrHigh,effectiveBrightness,soundEnabled,hourlyChime);
 Serial0.printf("PixelClock %s profile=%s display=%s 64x64 hz=%d dbuf=1 RGB=%s rotation=%u phase=%u test=%u ldr=%d(%d..%d) eff=%u sfx=%u/%u\n",CLOCK_FW_VERSION,CLOCK_ADC_KEYS?"ADC":"legacy",panel?"ready":"failed",refreshHz,cfg.swapGB?"RBG":"RGB",cfg.rotation*90,cfg.clockPhase,displayTest,lightAdc,ldrLow,ldrHigh,effectiveBrightness,soundEnabled,hourlyChime);
}
void clockLoop(){
 uint32_t ms=millis();
 Key rk=rawKey();
 bool canRepeat=
  (screen==ALARM_EDIT&&alarmEditor.editing&&(alarmEditor.field==0||alarmEditor.field==1))||
  (screen==SETTINGS&&(setting==0||setting==4)&&(rk==LEFT||rk==RIGHT))||
  (screen==CALENDAR&&(rk==LEFT||rk==RIGHT));
 keyAction(keys.update(rk,ms,canRepeat));
 brightnessTick();networkTick();tm t=localNow();
 int fired=alarmEngine.tick(cfg.alarms,time(nullptr),(t.tm_wday+6)%7,t.tm_hour,t.tm_min,timeSynced);
 if(fired>=0&&!cfg.alarms[fired].days)save();
 if(saneTime(time(nullptr))){
  if(lastChimeHour<0)lastChimeHour=t.tm_hour;
  else if(t.tm_hour!=lastChimeHour){
   lastChimeHour=t.tm_hour;
   if(soundEnabled&&hourlyChime&&t.tm_min==0&&t.tm_sec<=3&&t.tm_hour>=8&&t.tm_hour<=22&&alarmEngine.active<0)playSfx(SFX_HOURLY);
  }
 }
 buzzer.tick(ms,alarmEngine.active>=0);
 if((int32_t)(ms-nextRender)>=0){nextRender=ms+33;render();}
 delay(1);
}
