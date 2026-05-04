#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <Adafruit_Fingerprint.h>
#include <HardwareSerial.h>
#include <LiquidCrystal.h>

// ---------------- Wi-Fi ----------------
const char* WIFI_SSID = "Iphone";
const char* WIFI_PASS = "12345678";

// ---------------- Telegram ----------------
const char* BOT_TOKEN = "8574960675:AAEd9833z0W58NAXbxlfksMrdiirkzKvKzE";
const int64_t ADMIN_CHAT_ID = 7437009900;
const char* TG_HOST = "api.telegram.org";
const int TG_PORT = 443;

// ---------------- Fingerprint & LCD ----------------
#define RXD2 16
#define TXD2 17
LiquidCrystal lcd(13, 12, 14, 27, 26, 25);
HardwareSerial fingerSerial(2);
Adafruit_Fingerprint finger(&fingerSerial);

// ---------------- Trigger to UNO ----------------
const int TRIG_PIN = 4;
const unsigned long TRIG_PULSE_MS = 150;

// ---------------- Known users ----------------
int64_t knownUsers[30];
int knownUserCount = 0;

// ---------------- Helpers ----------------
void lcdMsg(const char* l1,const char* l2="") {
  lcd.clear();
  lcd.setCursor(0,0); lcd.print(l1);
  lcd.setCursor(0,1); lcd.print(l2);
}

void addUser(int64_t id) {
  if (id <= 0) return;
  for (int i=0;i<knownUserCount;i++) if (knownUsers[i]==id) return;
  if (knownUserCount < 30) knownUsers[knownUserCount++] = id;
}

String urlEncode(const String &s) {
  String out; char c;
  for (size_t i=0;i<s.length();i++){
    c=s[i];
    if (isalnum(c)||c=='-'||c=='_'||c=='.'||c=='~') out+=c;
    else { char buf[4]; sprintf(buf,"%%%02X",(uint8_t)c); out+=buf; }
  }
  return out;
}

void sendTelegram(int64_t chatID, const String &text) {
  if (WiFi.status()!=WL_CONNECTED) return;
  WiFiClientSecure client; client.setInsecure();
  String path="/bot"+String(BOT_TOKEN)+"/sendMessage?chat_id="+String(chatID)+"&text="+urlEncode(text);
  if (!client.connect(TG_HOST,TG_PORT)) return;
  client.print(String("GET ")+path+" HTTP/1.1\r\nHost: "+TG_HOST+"\r\nConnection: close\r\n\r\n");
  delay(100);
  client.stop();
}

void broadcast(const String &msg) {
  for (int i=0;i<knownUserCount;i++) sendTelegram(knownUsers[i],msg);
  bool adminKnown=false; for (int i=0;i<knownUserCount;i++) if(knownUsers[i]==ADMIN_CHAT_ID) adminKnown=true;
  if(!adminKnown) sendTelegram(ADMIN_CHAT_ID,msg);
}

void wifiConnect() {
  if (WiFi.status()==WL_CONNECTED) return;
  lcdMsg("Connecting WiFi", WIFI_SSID);
  WiFi.begin(WIFI_SSID,WIFI_PASS);
  unsigned long start=millis();
  while(WiFi.status()!=WL_CONNECTED && millis()-start<15000) { delay(300); }
  if (WiFi.status()==WL_CONNECTED){
    lcdMsg("WiFi Connected", "");
    sendTelegram(ADMIN_CHAT_ID,"✅ Connected to "+String(WIFI_SSID)+"\nIP: "+WiFi.localIP().toString());
  } else lcdMsg("WiFi Failed","");
}

void pulseTriggerToUNO() {
  pinMode(TRIG_PIN,OUTPUT);
  digitalWrite(TRIG_PIN,LOW);
  delay(TRIG_PULSE_MS);
  pinMode(TRIG_PIN,INPUT);
}

String listEnrolledIDs(){
  String out=""; bool found=false;
  for(int i=1;i<=199;i++){
    if(finger.loadModel(i)==FINGERPRINT_OK){
      if(found) out+=", "; out+=String(i); found=true;
    }
  }
  if(!found) out="No fingerprints stored";
  return out;
}

// ---------------- Enrollment ----------------
void enrollFingerByID(int id) {
  if (id<1||id>199){ sendTelegram(ADMIN_CHAT_ID,"❌ Invalid ID"); return; }
  sendTelegram(ADMIN_CHAT_ID,"🟡 Enroll ID "+String(id));
  lcdMsg("Enroll",String(id).c_str());
  int p=-1;

  sendTelegram(ADMIN_CHAT_ID,"👉 Place finger (1/2)");
  while((p=finger.getImage())!=FINGERPRINT_OK) delay(50);
  if(finger.image2Tz(1)!=FINGERPRINT_OK){ sendTelegram(ADMIN_CHAT_ID,"❌ Error first image"); return; }

  sendTelegram(ADMIN_CHAT_ID,"✋ Remove finger");
  delay(1000); while(finger.getImage()!=FINGERPRINT_NOFINGER) delay(50);

  sendTelegram(ADMIN_CHAT_ID,"👉 Place again (2/2)");
  while((p=finger.getImage())!=FINGERPRINT_OK) delay(50);
  if(finger.image2Tz(2)!=FINGERPRINT_OK){ sendTelegram(ADMIN_CHAT_ID,"❌ Error second image"); return; }

  if(finger.createModel()!=FINGERPRINT_OK){ sendTelegram(ADMIN_CHAT_ID,"❌ Model creation failed"); return; }
  if(finger.storeModel(id)==FINGERPRINT_OK){
    sendTelegram(ADMIN_CHAT_ID,"✅ Stored ID "+String(id));
    lcdMsg("Stored OK",String(id).c_str());
  } else sendTelegram(ADMIN_CHAT_ID,"❌ Store failed");
  delay(1000);
  lcdMsg("Ready","Place finger");
}

void deleteFingerID(int id){
  if(id<1||id>199){ sendTelegram(ADMIN_CHAT_ID,"❌ Invalid ID"); return; }
  int p=finger.deleteModel(id);
  if(p==FINGERPRINT_OK) sendTelegram(ADMIN_CHAT_ID,"🗑️ Deleted ID "+String(id));
  else sendTelegram(ADMIN_CHAT_ID,"❌ Delete failed");
}

// ---------------- Setup ----------------
void setup(){
  Serial.begin(115200);
  lcd.begin(16,2);
  lcdMsg("Booting...","");
  pinMode(TRIG_PIN,INPUT);
  wifiConnect();

  fingerSerial.begin(57600,SERIAL_8N1,RXD2,TXD2);
  delay(100);
  finger.begin(57600);
  if(finger.verifyPassword()){
    lcdMsg("Sensor Ready","Place finger");
    sendTelegram(ADMIN_CHAT_ID,"🔍 Fingerprint sensor ready!");
  } else {
    lcdMsg("Sensor Error!","");
    sendTelegram(ADMIN_CHAT_ID,"❌ Fingerprint sensor not found!");
    while(1) delay(100);
  }

  sendTelegram(ADMIN_CHAT_ID,"🔐 Locker online.\nCommands:\n/enroll <id>\n/delete <id>\n/showids\n/status");
}

// ---------------- Loop ----------------
void loop(){
  static unsigned long lastCmdPoll=0;
  static long lastUpdateId=0;

  // --- Fingerprint check (always runs) ---
  int p=finger.getImage();
  if(p==FINGERPRINT_OK){
    p=finger.image2Tz(1);
    if(p==FINGERPRINT_OK){
      p=finger.fingerSearch();
      if(p==FINGERPRINT_OK){
        uint16_t id=finger.fingerID, conf=finger.confidence;
        lcdMsg("Access Granted",("ID "+String(id)).c_str());
        broadcast("✅ Access Granted!\nID: "+String(id)+"\nConfidence: "+String(conf));
        pulseTriggerToUNO();
        delay(600);
        lcdMsg("Locked","Place finger");
      } else if(p==FINGERPRINT_NOTFOUND){
        lcdMsg("Access Denied","Not Found");
        sendTelegram(ADMIN_CHAT_ID,"🚫 Unauthorized attempt detected!");
        delay(700);
        lcdMsg("Ready","Place finger");
      }
    }
  }

  // --- Telegram commands (non-blocking) ---
  if(millis()-lastCmdPoll>1500){
    lastCmdPoll=millis();
    WiFiClientSecure client; client.setInsecure();
    String path="/bot"+String(BOT_TOKEN)+"/getUpdates?offset="+String(lastUpdateId+1);
    if(client.connect(TG_HOST,TG_PORT)){
      client.print(String("GET ")+path+" HTTP/1.1\r\nHost: "+TG_HOST+"\r\nConnection: close\r\n\r\n");
      String payload="",line; bool headers=false; unsigned long t0=millis();
      while(millis()-t0<1500){
        while(client.available()){
          line=client.readStringUntil('\n');
          if(!headers&&line=="\r"){headers=true;continue;}
          if(headers)payload+=line+'\n'; t0=millis();
        }
      }
      client.stop();

      int idStart=payload.indexOf("\"update_id\":");
      if(idStart>0){
        idStart+=12; String idStr="";
        while(isdigit(payload[idStart])) idStr+=payload[idStart++];
        long upd=idStr.toInt(); if(upd>lastUpdateId) lastUpdateId=upd;
      }

      int chatStart=payload.indexOf("\"chat\":{\"id\":");
      if(chatStart>0){
        chatStart+=13; String chatStr="";
        while(isdigit(payload[chatStart])) chatStr+=payload[chatStart++];
        int64_t chatID=strtoll(chatStr.c_str(),NULL,10);
        addUser(chatID);

        int t1=payload.indexOf("\"text\":\"");
        if(t1>0){
          int t2=payload.indexOf("\"",t1+8);
          String cmd=payload.substring(t1+8,t2); cmd.trim();
          if(cmd=="/start") sendTelegram(chatID,"🤖 Welcome! Use /showids /status. Admin: /enroll /delete");
          else if(cmd=="/showids") sendTelegram(chatID,"📋 Stored IDs: "+listEnrolledIDs());
          else if(cmd=="/status") sendTelegram(chatID,"📶 Wi-Fi: "+String(WiFi.SSID())+"\nIP: "+WiFi.localIP().toString());
          else if(cmd.startsWith("/enroll")){
            if(chatID==ADMIN_CHAT_ID){
              int sp=cmd.indexOf(' ');
              if(sp>0) enrollFingerByID(cmd.substring(sp+1).toInt());
              else sendTelegram(chatID,"Usage: /enroll <id>");
            } else sendTelegram(chatID,"⛔ Only admin can enroll.");
          }
          else if(cmd.startsWith("/delete")){
            if(chatID==ADMIN_CHAT_ID){
              int sp=cmd.indexOf(' ');
              if(sp>0) deleteFingerID(cmd.substring(sp+1).toInt());
              else sendTelegram(chatID,"Usage: /delete <id>");
            } else sendTelegram(chatID,"⛔ Only admin can delete.");
          }
        }
      }
    }
  }
}
