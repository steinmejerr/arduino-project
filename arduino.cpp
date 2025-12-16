// -----------------------------------------------------
//  DANSK LCD MED UTF-8 (æ ø å) VIA CUSTOM CHARACTERS
//  UDEN WIFI: bruger UNO R4's indbyggede RTC
// -----------------------------------------------------

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "RTC.h"   // <-- UNO R4 RTC library

int sensorPin = A0;

// LED til "nat"
const int ledPin = 6;   // <- DIN PIN TIL LED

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
// Time helpers
// -----------------------------------------------------
bool isLeapYear(int y) {
  if (y % 4 != 0) return false;
  if (y % 100 != 0) return true;
  return (y % 400 == 0);
}

unsigned long dateTimeToEpoch(int y, int m, int d, int h, int mi, int s) {
  unsigned long days = 0;

  for (int year = 1970; year < y; year++) {
    days += isLeapYear(year) ? 366UL : 365UL;
  }

  int ml[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
  if (isLeapYear(y)) ml[1] = 29;

  for (int month = 1; month < m; month++) {
    days += (unsigned long)ml[month - 1];
  }

  days += (unsigned long)(d - 1);

  return (((days * 24UL + (unsigned long)h) * 60UL + (unsigned long)mi) * 60UL + (unsigned long)s);
}

// 0=Sunday..6=Saturday
int dayOfWeekFromDate(int y, int m, int d) {
  static int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  y -= (m < 3);
  return (y + y/4 - y/100 + y/400 + t[m-1] + d) % 7;
}

void epochToDateTime(unsigned long t,
                     int &year, int &month, int &day,
                     int &hour, int &minute, int &second,
                     int &dow) {

  second = t % 60; t /= 60;
  minute = t % 60; t /= 60;
  hour   = t % 24; t /= 24;

  unsigned long days = t;
  dow = (days + 4) % 7; // 1970-01-01 was Thursday (4)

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

// EU sommertid beregnet ud fra UTC (som din gamle)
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

// Mapping til RTC enums
Month intToMonth(int m) {
  switch (m) {
    case 1: return Month::JANUARY;
    case 2: return Month::FEBRUARY;
    case 3: return Month::MARCH;
    case 4: return Month::APRIL;
    case 5: return Month::MAY;
    case 6: return Month::JUNE;
    case 7: return Month::JULY;
    case 8: return Month::AUGUST;
    case 9: return Month::SEPTEMBER;
    case 10: return Month::OCTOBER;
    case 11: return Month::NOVEMBER;
    default: return Month::DECEMBER;
  }
}

DayOfWeek intToDayOfWeek(int dow) {
  switch (dow) {
    case 0: return DayOfWeek::SUNDAY;
    case 1: return DayOfWeek::MONDAY;
    case 2: return DayOfWeek::TUESDAY;
    case 3: return DayOfWeek::WEDNESDAY;
    case 4: return DayOfWeek::THURSDAY;
    case 5: return DayOfWeek::FRIDAY;
    default: return DayOfWeek::SATURDAY;
  }
}

// Parse __DATE__ ("Dec 15 2025")
int monthFromDateStr(const char* s) {
  if (!strncmp(s, "Jan", 3)) return 1;
  if (!strncmp(s, "Feb", 3)) return 2;
  if (!strncmp(s, "Mar", 3)) return 3;
  if (!strncmp(s, "Apr", 3)) return 4;
  if (!strncmp(s, "May", 3)) return 5;
  if (!strncmp(s, "Jun", 3)) return 6;
  if (!strncmp(s, "Jul", 3)) return 7;
  if (!strncmp(s, "Aug", 3)) return 8;
  if (!strncmp(s, "Sep", 3)) return 9;
  if (!strncmp(s, "Oct", 3)) return 10;
  if (!strncmp(s, "Nov", 3)) return 11;
  return 12; // Dec
}

// Sæt RTC én gang ud fra compile-tid (antaget Europe/Copenhagen)
void setRTCFromCompileTime_DK() {
  const char* ds = __DATE__;
  const char* ts = __TIME__;

  int m = monthFromDateStr(ds);
  int d = atoi(ds + 4);
  int y = atoi(ds + 7);

  int hh = atoi(ts);
  int mm = atoi(ts + 3);
  int ss = atoi(ts + 6);

  // Compile-tiden er lokal DK-tid. Vi laver den om til UTC (CET/CEST).
  unsigned long epochLocal = dateTimeToEpoch(y, m, d, hh, mm, ss);

  // Gæt først CET (minus 1 time), og brug det til at finde ud af om DST er aktiv i UTC
  unsigned long epochGuessUTC = epochLocal - 3600UL;

  int yU,mU,dU,hU,minU,sU,dowU;
  epochToDateTime(epochGuessUTC, yU, mU, dU, hU, minU, sU, dowU);

  bool summer = isSummerTimeEU(yU, mU, dU, hU, dowU);
  unsigned long epochUTC = epochLocal - (summer ? 7200UL : 3600UL);

  int ySet,mSet,dSet,hSet,miSet,sSet,dowSet;
  epochToDateTime(epochUTC, ySet, mSet, dSet, hSet, miSet, sSet, dowSet);

  RTCTime startTime(
    dSet,
    intToMonth(mSet),
    ySet,
    hSet, miSet, sSet,
    intToDayOfWeek(dowSet),
    SaveLight::SAVING_TIME_INACTIVE
  );

  RTC.setTime(startTime);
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
  for (int i = 0; i < (int)s.length(); i++) {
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
  lcd.init();
  lcd.backlight();

  pinMode(ledPin, OUTPUT);

  lcd.createChar(0, aeChar);
  lcd.createChar(1, oeChar);
  lcd.createChar(2, aaChar);
  lcd.createChar(3, AeChar);
  lcd.createChar(4, OeChar);
  lcd.createChar(5, AaChar);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcdPrintUTF8("Starter...");

  // --- RTC init ---
  RTC.begin();

  // Hvis RTC ikke kører (fx første gang / uden VRTC-backup), så sæt den fra compile-tid:
  if (!RTC.isRunning()) {
    setRTCFromCompileTime_DK();
  }
}

// -----------------------------------------------------
// LOOP
// -----------------------------------------------------
void loop() {
  int raw = analogRead(sensorPin);

  // Hent UTC tid fra RTC
  RTCTime rtcNow;
  RTC.getTime(rtcNow);

  int yU = rtcNow.getYear();
  int mU = Month2int(rtcNow.getMonth());
  int dU = rtcNow.getDayOfMonth();
  int hU = rtcNow.getHour();
  int minU = rtcNow.getMinutes();
  int sU = rtcNow.getSeconds();

  int dowU = dayOfWeekFromDate(yU, mU, dU);

  // DST ud fra UTC (som før)
  bool summer = isSummerTimeEU(yU, mU, dU, hU, dowU);

  unsigned long epochUTC = dateTimeToEpoch(yU, mU, dU, hU, minU, sU);
  unsigned long epochLocal = epochUTC + 3600UL + (summer ? 3600UL : 0UL);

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

  // LED tænd/sluk efter nat
  if (period == "Nat" || raw < 50) digitalWrite(ledPin, HIGH);
  else digitalWrite(ledPin, LOW);

  // LCD lines
  String line1 = "Vejr: " + weather;
  String line2 = period;
  String line3 = "Dato: " + date;
  String line4 = "Kl: " + clock;

  if (line1 != lastLine1 || line2 != lastLine2 || line3 != lastLine3 || line4 != lastLine4) {
    lcd.clear();
    lcd.setCursor(0,0); lcdPrintUTF8(line1);
    lcd.setCursor(0,1); lcdPrintUTF8(line2);
    lcd.setCursor(0,2); lcdPrintUTF8(line3);
    lcd.setCursor(0,3); lcdPrintUTF8(line4);

    lastLine1=line1; lastLine2=line2; lastLine3=line3; lastLine4=line4;
  }

  delay(50);
}
