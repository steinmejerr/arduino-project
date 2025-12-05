#include "Arduino_LED_Matrix.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <WiFiS3.h>
#include <WiFiUdp.h>
#include <NTPClient.h>

ArduinoLEDMatrix matrix;
int sensorPin = A0;

// LED til "nat"
const int ledPin = 6;

// ---- WiFi ----
const char* WIFI_SSID = "Lab-ZBC";
const char* WIFI_PASS = "Prestige#PuzzledCASH48!";

// ---- NTP ----
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 0, 60000);

// ---- LCD 20x4 ----
LiquidCrystal_I2C lcd(0x27, 20, 4);

// Custom UTF-8 Danish characters
byte aeChar[8] = {B00000,B00000,B01110,B00001,B01111,B10001,B01111,B00000};
byte oeChar[8] = {B00000,B00000,B01110,B10001,B10011,B10001,B01110,B00000};
byte aaChar[8] = {B00100,B01010,B01110,B00001,B01111,B10001,B01111,B00000};

byte AeChar[8] = {B00100,B01010,B11111,B10000,B11110,B10001,B11111,B00000};
byte OeChar[8] = {B01110,B10001,B10011,B10101,B11001,B10001,B01110,B00000};
byte AaChar[8] = {B00100,B01010,B11111,B10000,B11110,B10001,B11111,B00000};

String lastLine1="", lastLine2="", lastLine3="", lastLine4="";


// -----------------------------------------------------
// LED MATRIX ANIMATIONS
// Hver frame er 3x uint32_t (12x8 leds)
// -----------------------------------------------------

// 1) Wave (din gamle)
const uint32_t animWave[][3] = {
  {0b00000000000000000000000000000000,
   0b00011000000110000000000000000000,
   0b00000000000000000000000000000000},

  {0b00000000000000000000000000000000,
   0b00111100001111000000000000000000,
   0b00000000000000000000000000000000},

  {0b00000000000000000000000000000000,
   0b01111110011111100000000000000000,
   0b00000000000000000000000000000000},

  {0b00000000000000000000000000000000,
   0b00111100001111000000000000000000,
   0b00000000000000000000000000000000},

  {0b00000000000000000000000000000000,
   0b00011000000110000000000000000000,
   0b00000000000000000000000000000000}
};
const int ANIM_WAVE_LEN = sizeof(animWave) / sizeof(animWave[0]);

// 2) Sol (pulserende cirkel)
const uint32_t animSun[][3] = {
  {0b00000000000000000000000000000000,
   0b00000000001110000000000000000000,
   0b00000000000000000000000000000000},

  {0b00000000000000000000000000000000,
   0b00001000011111000000000000000000,
   0b00000000000000000000000000000000},

  {0b00000000000000000000000000000000,
   0b00011100111111100000000000000000,
   0b00000000000000000000000000000000},

  {0b00000000000000000000000000000000,
   0b00001000011111000000000000000000,
   0b00000000000000000000000000000000}
};
const int ANIM_SUN_LEN = sizeof(animSun) / sizeof(animSun[0]);

// 3) Regn (striber der falder)
const uint32_t animRain[][3] = {
  {0b00000000000000000000000000000000,
   0b00100001000010000000000000000000,
   0b00000100000001000000000000000000},

  {0b00000000000000000000000000000000,
   0b00010000010000100000000000000000,
   0b00000010000000100000000000000000},

  {0b00000000000000000000000000000000,
   0b00001000001000010000000000000000,
   0b00000001000000010000000000000000},

  {0b00000000000000000000000000000000,
   0b00000100000100001000000000000000,
   0b00000000100000001000000000000000}
};
const int ANIM_RAIN_LEN = sizeof(animRain) / sizeof(animRain[0]);

// 4) Stjerner (nat, twinkle)
const uint32_t animStars[][3] = {
  {0b00000000000000000000000000000000,
   0b00010000001000000010000000000000,
   0b00000000000100000000000000000000},

  {0b00000000000000000000000000000000,
   0b00000000001000000000000000000000,
   0b00001000000000000001000000000000},

  {0b00000000000000000000000000000000,
   0b00010000000000000010000000000000,
   0b00000000000100000000000000000000}
};
const int ANIM_STARS_LEN = sizeof(animStars) / sizeof(animStars[0]);

int animFrame = 0;
unsigned long lastAnimUpdate = 0;
int animSpeed = 150; // default, ændres efter type


// -----------------------------------------------------
// Time helpers
// -----------------------------------------------------
bool isLeapYear(int y) {
  if (y % 4 != 0) return false;
  if (y % 100 != 0) return true;
  return (y % 400 == 0);
}

void epochToDateTime(unsigned long t,
                     int &year, int &month, int &day,
                     int &hour, int &minute, int &second,
                     int &dow) {

  second = t % 60; t /= 60;
  minute = t % 60; t /= 60;
  hour   = t % 24; t /= 24;

  unsigned long days = t;

  dow = (days + 4) % 7;

  year = 1970;
  while (true) {
    int d = isLeapYear(year) ? 366 : 365;
    if (days >= (unsigned long)d) { days -= d; year++; }
    else break;
  }

  int ml[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
  if (isLeapYear(year)) ml[1] = 29;

  month = 0;
  while (days >= (unsigned long)ml[month]) {
    days -= ml[month];
    month++;
  }
  month++;
  day = days + 1;
}

bool isSummerTimeEU(int y, int m, int d, int h, int dow) {
  if (m < 3 || m > 10) return false;
  if (m > 3 && m < 10) return true;

  int lastSunday = d - dow;

  if (m == 3) {
    if (lastSunday >= 25 && (d > lastSunday || (d == lastSunday && h >= 1)))
      return true;
    return false;
  }

  if (m == 10) {
    if (lastSunday >= 25 && (d > lastSunday || (d == lastSunday && h >= 1)))
      return false;
    return true;
  }
  return false;
}


// -----------------------------------------------------
// Danish text
// -----------------------------------------------------
String getTimePeriod(int hour) {
  if (hour >= 22 || hour < 5) return "Nat";
  if (hour >= 5  && hour < 9) return "Morgen";
  if (hour >= 9  && hour < 12) return "Formiddag";
  if (hour >= 12 && hour < 14) return "Middag";
  if (hour >= 14 && hour < 17) return "Eftermiddag";
  return "Aften";
}

String getWeekdayUTF8(int d) {
  switch (d) {
    case 0: return "Søndag";
    case 1: return "Mandag";
    case 2: return "Tirsdag";
    case 3: return "Onsdag";
    case 4: return "Torsdag";
    case 5: return "Fredag";
    case 6: return "Lørdag";
  }
  return "";
}


// -----------------------------------------------------
// UTF-8 → LCD converter
// -----------------------------------------------------
void lcdPrintUTF8(String s) {
  for (int i = 0; i < s.length(); i++) {

    if (s.substring(i).startsWith("æ")) { lcd.write(byte(0)); i++; continue; }
    if (s.substring(i).startsWith("ø")) { lcd.write(byte(1)); i++; continue; }
    if (s.substring(i).startsWith("å")) { lcd.write(byte(2)); i++; continue; }

    if (s.substring(i).startsWith("Æ")) { lcd.write(byte(3)); i++; continue; }
    if (s.substring(i).startsWith("Ø")) { lcd.write(byte(4)); i++; continue; }
    if (s.substring(i).startsWith("Å")) { lcd.write(byte(5)); i++; continue; }

    lcd.print(s[i]);
  }
}


// -----------------------------------------------------
// Format helpers
// -----------------------------------------------------
String formatClock(int h, int m) {
  char buf[6];
  sprintf(buf, "%02d:%02d", h, m);
  return String(buf);
}

String formatDate(int d, int m, int y) {
  char buf[11];
  sprintf(buf, "%02d-%02d-%04d", d, m, y);
  return String(buf);
}


// -----------------------------------------------------
// SETUP
// -----------------------------------------------------
void setup() {
  Serial.begin(9600);
  matrix.begin();
  lcd.init();
  lcd.backlight();

  pinMode(ledPin, OUTPUT);   // LED-pin som output

  lcd.createChar(0, aeChar);
  lcd.createChar(1, oeChar);
  lcd.createChar(2, aaChar);
  lcd.createChar(3, AeChar);
  lcd.createChar(4, OeChar);
  lcd.createChar(5, AaChar);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcdPrintUTF8("Starter...");

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) { delay(300); }

  timeClient.begin();
  timeClient.update();
}


// -----------------------------------------------------
// LOOP
// -----------------------------------------------------
void loop() {

  int raw = analogRead(sensorPin);

  if (WiFi.status() == WL_CONNECTED)
    timeClient.update();

  unsigned long epochUTC = timeClient.getEpochTime();

  int yU,mU,dU,hU,minU,sU,dowU;
  epochToDateTime(epochUTC, yU, mU, dU, hU, minU, sU, dowU);

  bool summer = isSummerTimeEU(yU, mU, dU, hU, dowU);

  unsigned long epochLocal = epochUTC + 3600 + (summer ? 3600 : 0);

  int y,m,d,h,min,s,dow;
  epochToDateTime(epochLocal, y, m, d, h, min, s, dow);

  String period  = getTimePeriod(h);
  String date    = formatDate(d, m, y);
  String clock   = formatClock(h, min);
  String weekday = getWeekdayUTF8(dow);

  // Weather classification (samme som før)
  String weather;
  if (period == "Nat") weather = "Zzz";
  else if (raw > 500)  weather = "Klart";
  else if (raw > 350)  weather = "Skyet";
  else                 weather = "Overskyet";

  // *** LED tænd/sluk efter nat ***
  if (period == "Nat" || raw < 50) {
    digitalWrite(ledPin, HIGH);   // tænd LED om natten
  } else {
    digitalWrite(ledPin, LOW);    // sluk resten af tiden
  }

  // -------------------------------------------------
  // Vælg ANIMATION efter vejr/tid
  // -------------------------------------------------
  const uint32_t (*frames)[3];
  int frameCount;

  if (period == "Nat") {
    frames = animStars;
    frameCount = ANIM_STARS_LEN;
    animSpeed = 250;
  }
  else if (weather == "Klart") {
    frames = animSun;
    frameCount = ANIM_SUN_LEN;
    animSpeed = 140;
  }
  else if (weather == "Skyet" || weather == "Overskyet") {
    frames = animRain;
    frameCount = ANIM_RAIN_LEN;
    animSpeed = 110;
  }
  else {
    frames = animWave;
    frameCount = ANIM_WAVE_LEN;
    animSpeed = 150;
  }

  // --- LED ANIMATION (non-blocking) ---
  unsigned long now = millis();
  if (now - lastAnimUpdate > (unsigned long)animSpeed) {
    lastAnimUpdate = now;
    matrix.loadFrame(frames[animFrame]);
    animFrame++;
    if (animFrame >= frameCount) animFrame = 0;
  }

  // LCD lines
  String line1 = "Vejr: " + weather;
  String line2 = period;
  String line3 = "Dato: " + date;
  String line4 = "Kl: " + clock;

  if (line1 != lastLine1 || line2 != lastLine2 ||
      line3 != lastLine3 || line4 != lastLine4)
  {
    lcd.clear();
    lcd.setCursor(0,0); lcdPrintUTF8(line1);
    lcd.setCursor(0,1); lcdPrintUTF8(line2);
    lcd.setCursor(0,2); lcdPrintUTF8(line3);
    lcd.setCursor(0,3); lcdPrintUTF8(line4);

    lastLine1=line1;
    lastLine2=line2;
    lastLine3=line3;
    lastLine4=line4;
  }

  delay(50);
}
