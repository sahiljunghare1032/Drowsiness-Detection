// DriveGuard DG1 - ESP32, original four outputs ACTIVE LOW.
// Added L293D alert LED and vibration motor: fixed polarity, both inputs LOW when off.
// Use appropriate current limiting/drivers and verify boot strap loading.
#include <Arduino.h>
#include <WiFi.h>
#include <esp_arduino_version.h>
#include <lwip/sockets.h>
const uint8_t YELLOW=15, GREEN=5, RED=22, BUZZER=23;
// Set true only for a passive transducer with a PWM-compatible active-low driver.
constexpr bool PASSIVE_BUZZER = false;
constexpr uint16_t WARNING_HZ = 1200;
constexpr uint16_t DANGER_HZ = 3000;
constexpr uint8_t BUZZER_CHANNEL = 0;
constexpr unsigned long FACE_TIMEOUT_MS = 10000UL;
constexpr unsigned long LINK_TIMEOUT_MS = 1500UL;

bool pwmReady = false;
const uint8_t pins[]={YELLOW,GREEN,RED,BUZZER};
const uint8_t ALERT_IN1=33, ALERT_IN2=32, MOTOR_IN1=26, MOTOR_IN2=25;
const uint8_t bridgePins[]={ALERT_IN1,ALERT_IN2,MOTOR_IN1,MOTOR_IN2};
const char* AP_NAME="DriveGuard-ESP32";
const char* AP_PASSWORD="123456789";
WiFiServer server(4210);
WiFiClient client;
bool wifiReady=false;
struct InputBuffer {
  char line[64];
  size_t used=0;
  bool overflow=false;
};
InputBuffer usbInput, wifiInput;
enum class Link { USB, WIFI };
Link owner=Link::USB;
unsigned long acceptedClientAt=0;
String mode="UNAVAILABLE"; unsigned long lastRx=0; bool received=false;
void drive(uint8_t pin,bool on){ digitalWrite(pin,on?LOW:HIGH); }
// Fixed polarity: IN1 HIGH / IN2 LOW = on, both LOW = off.
void driveBridge(uint8_t in1,uint8_t in2,bool on){
  digitalWrite(in2,LOW);
  digitalWrite(in1,on?HIGH:LOW);
}
void initBuzzer(){
  if(!PASSIVE_BUZZER)return;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  pwmReady=ledcAttach(BUZZER,WARNING_HZ,8);
  if(pwmReady)ledcWrite(BUZZER,255);
#else
  pwmReady=ledcSetup(BUZZER_CHANNEL,WARNING_HZ,8)>0;
  if(pwmReady){
    ledcWrite(BUZZER_CHANNEL,255);
    ledcAttachPin(BUZZER,BUZZER_CHANNEL);
  }
#endif
}

void sound(uint16_t frequency, uint8_t lowDuty){
  if(!pwmReady){
    drive(BUZZER,frequency!=0);
    return;
  }
  static uint16_t currentFrequency=WARNING_HZ;
  static uint8_t currentDuty=255;
  const uint8_t duty=255-lowDuty;  // Active-low: more LOW time means more drive.
  if(frequency && frequency!=currentFrequency){
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcChangeFrequency(BUZZER,frequency,8);
#else
    ledcSetup(BUZZER_CHANNEL,frequency,8);
#endif
    currentFrequency=frequency;
    currentDuty=0; // Reapply duty after changing timer frequency.
  }
  if(duty!=currentDuty){
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcWrite(BUZZER,duty);
#else
    ledcWrite(BUZZER_CHANNEL,duty);
#endif
    currentDuty=duty;
  }
}

bool validState(const String &s){
  return s=="NORMAL"||s=="WARNING"||s=="CRITICAL"||s=="UNAVAILABLE"||s=="REST"||s=="CALIBRATING"||s=="TEST";
}
void accept(InputBuffer& input, Link source){
  input.line[input.used]=0;
  String raw(input.line);
  if(raw.length()!=input.used)return;
  if(!raw.startsWith("DG1:"))return;
  int a=raw.indexOf(':',4), b=raw.indexOf(':',a+1);
  if(a!=12||b<a+2||b>a+7)return;
  for(int i=4;i<a;i++)if(!isDigit(raw[i]) && !(raw[i]>='a'&&raw[i]<='f'))return;
  for(int i=a+1;i<b;i++)if(!isDigit(raw[i]))return;
  String state=raw.substring(b+1);
  if(!validState(state))return;
  const unsigned long now=millis();
  if(received && now-lastRx<=1500 && source!=owner)return;
  owner=source;
  mode=state; lastRx=now; received=true;
  if(source==Link::USB){
    Serial.print("ACK:"); Serial.println(raw);
  }else{
    String reply="ACK:"+raw+"\n";
    if(send(client.fd(),reply.c_str(),reply.length(),MSG_DONTWAIT)!=int(reply.length())){
      client.stop();
      received=false;
    }
  }
}
void consume(InputBuffer& input, Link source, int byteValue){
  if(byteValue<0)return;
  const char c=char(byteValue);
  if(c=='\n'){
    if(!input.overflow)accept(input,source);
    input=InputBuffer{};
  }else if(c!='\r'&&!input.overflow){
    if(input.used<sizeof(input.line)-1)input.line[input.used++]=c;
    else input.overflow=true;
  }
}
void setup(){
  for(auto pin:pins){digitalWrite(pin,HIGH);pinMode(pin,OUTPUT);digitalWrite(pin,HIGH);}
  for(auto pin:bridgePins){digitalWrite(pin,LOW);pinMode(pin,OUTPUT);digitalWrite(pin,LOW);}
  initBuzzer();
  Serial.begin(115200);
  WiFi.mode(WIFI_AP);
  wifiReady=WiFi.softAPConfig(IPAddress(192,168,4,1),IPAddress(192,168,4,1),IPAddress(255,255,255,0))
            && WiFi.softAP(AP_NAME,AP_PASSWORD,1,false,1);
  if(wifiReady)server.begin();
}
void loop(){
  for(int n=0;n<128 && Serial.available();n++)
    consume(usbInput,Link::USB,Serial.read());
  if(wifiReady){
    if(client && millis()-acceptedClientAt>3500 &&
       (!received || owner!=Link::WIFI || millis()-lastRx>1500)){
      client.stop();
    }
    if(!client.connected()){
      if(received && owner==Link::WIFI)received=false;
      client.stop();
      client=server.available();
      wifiInput=InputBuffer{};
      if(client){
        acceptedClientAt=millis();
        client.setNoDelay(true);
      }
    }
    for(int n=0;n<128 && client.available();n++)
      consume(wifiInput,Link::WIFI,client.read());
  }
   const unsigned long now = millis();

  // Check communication status
  const bool connected =
      received && (now - lastRx <= LINK_TIMEOUT_MS);

  // Separate connection loss from face unavailability
  String state = connected ? mode : "WAITING";

  // Track continuous state duration
  static String previousState;
  static unsigned long stateStarted = 0;

  if (state != previousState) {
    previousState = state;
    stateStarted = now;
  }

  const unsigned long elapsed = now - stateStarted;

  // ========================================
  // WAITING FOR CONNECTION
  // ========================================

  if (!connected) {

    drive(YELLOW, true);
    drive(GREEN, false);
    drive(RED, false);

    // Short beep every 5 seconds
    if (elapsed % 5000 < 100)
      sound(WARNING_HZ, 38);
    else
      sound(0, 0);

    // Disable external alert LED and motor
    driveBridge(ALERT_IN1, ALERT_IN2, false);
    driveBridge(MOTOR_IN1, MOTOR_IN2, false);

    delay(5);
    return;
  }

  // ========================================
  // FACE UNAVAILABLE TIMEOUT
  // ========================================

  const bool faceUnavailable =
      state == "UNAVAILABLE";

  const bool faceTimeout =
      faceUnavailable && elapsed >= FACE_TIMEOUT_MS;

  const bool danger =
      state == "CRITICAL" ||
      state == "TEST" ||
      faceTimeout;

  const bool fault =
      faceUnavailable && !faceTimeout;

  const bool warning =
      state == "WARNING";

  const unsigned long alertElapsed =
      faceTimeout ? elapsed - FACE_TIMEOUT_MS : elapsed;

  // ========================================
  // ALERT PATTERNS
  // ========================================

  const bool faultBlink =
      fault && elapsed % 400 < 200;

  const bool warningBeep =
      warning && elapsed % 2000 < 100;

  const bool dangerBeep =
      danger && alertElapsed % 500 < 300;

  const bool faultBeep =
      fault && elapsed % 5000 < 120;

  const bool yellow =
      faultBlink ||
      (state == "CALIBRATING" && elapsed % 1200 < 150);

  // ========================================
  // STATUS LEDs
  // ========================================

  drive(YELLOW, yellow);
  drive(GREEN, state == "NORMAL");
  drive(RED, danger);

  // ========================================
  // BUZZER
  // ========================================

  if (dangerBeep)
    sound(DANGER_HZ, 128);
  else if (warningBeep || faultBeep)
    sound(WARNING_HZ, 38);
  else
    sound(0, 0);

  // ========================================
  // L293D OUTPUTS
  // ========================================

  driveBridge(
      ALERT_IN1,
      ALERT_IN2,
      danger || faultBlink
  );

  driveBridge(
      MOTOR_IN1,
      MOTOR_IN2,
      danger && alertElapsed % 1000 < 600
  );

  delay(5);
}