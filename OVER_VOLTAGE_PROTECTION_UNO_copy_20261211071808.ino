/*
  Over-Voltage Protection System  (Arduino UNO)  - v3
  -------------------------------------------------
  INA219 (I2C A4/A5) : input voltage / current / power
  Thermistor 10k NTC : A2  (10k divider)
  Relay/SSR 1        : A0  (main supply cut-off)
  Relay/SSR 2        : A1  (load cut-off)
  Buzzer (active)    : A3
  LED bar            : D2..D7
  SH1106 OLED (SPI)  : CS=10, DC=9, RST=8, SCK=13, MOSI=11

  v3: added electronic boot animation (circuit traces, lightning bolt,
      typewriter title, progress bar, LED sweep, buzzer chirps)

  Libraries: Adafruit INA219, U8g2
*/

#include <Wire.h>
#include <SPI.h>
#include <Adafruit_INA219.h>
#include <U8g2lib.h>

// ======================= USER SETTINGS =======================
// Voltage thresholds (V)
const float OV_TRIP_V    = 14.5;
const float OV_WARN_V    = 13.8;
const float OV_RESET_V   = 13.0;

// Current thresholds (mA)
const float OC_TRIP_MA   = 1800.0;
const float OC_WARN_MA   = 1500.0;
const float OC_RESET_MA  = 1500.0;

// Temperature thresholds (C)
const float OT_TRIP_C    = 70.0;
const float OT_WARN_C    = 55.0;
const float OT_RESET_C   = 55.0;

// Output type: bare SSR / active-HIGH module = false, active-LOW relay module = true
const bool RELAY_ACTIVE_LOW = false;

// Thermistor wiring:
// true  : 5V -- 10k fixed -- A2 -- NTC -- GND
// false : 5V -- NTC -- A2 -- 10k fixed -- GND
const bool  THERMISTOR_TO_GND = true;
const float THERM_SERIES_R  = 10000.0;
const float THERM_NOMINAL_R = 10000.0;
const float THERM_NOMINAL_T = 25.0;
const float THERM_BETA      = 3950.0;
const float THERM_OFFSET_C  = 0.0;      // calibration correction (C)

// Startup / stabilisation
const unsigned long STARTUP_SETTLE_MS = 5000;  // minimum wait, outputs stay OFF
const unsigned long STABLE_HOLD_MS    = 2000;  // voltage must stay stable this long
const float         STABLE_BAND_V     = 0.3;   // +/- band counted as stable
const float         MIN_INPUT_V       = 0.5;   // supply must be present
const unsigned long RELAY2_DELAY_MS   = 500;   // stagger between output 1 and 2

// Behaviour
const bool          AUTO_RECOVER = true;
const unsigned long RECOVERY_MS  = 5000;
const uint8_t       TRIP_SAMPLES = 3;
const unsigned long SAMPLE_MS    = 50;
const unsigned long DISPLAY_MS   = 250;
const unsigned long SERIAL_MS    = 1000;

// Boot animation
const bool          BOOT_ANIMATION = true;   // set false to skip it
const bool          BOOT_SOUND     = true;   // set false for a silent animation
// =============================================================

// Pins
const uint8_t PIN_RELAY1 = A0;
const uint8_t PIN_RELAY2 = A1;
const uint8_t PIN_THERM  = A2;
const uint8_t PIN_BUZZER = A3;
const uint8_t LED_FIRST  = 2;
const uint8_t LED_LAST   = 7;
const uint8_t LED_COUNT  = LED_LAST - LED_FIRST + 1;

Adafruit_INA219 ina219;
U8G2_SH1106_128X64_NONAME_1_4W_HW_SPI display(U8G2_R0, 10, 9, 8);

// Fault flags
const uint8_t F_OV = 0x01;
const uint8_t F_OC = 0x02;
const uint8_t F_OT = 0x04;
const uint8_t F_SENSOR = 0x08;

enum State : uint8_t { ST_STARTUP, ST_NORMAL, ST_WARNING, ST_FAULT };
State state = ST_STARTUP;

// Measurements
float inputV = 0, currentMA = 0, powerMW = 0, tempC = 25.0;
bool  tempSensorBad = false;
bool  tempInit = false;
int   lastRaw = 0;
float lastRtherm = 0;

// Protection bookkeeping
uint8_t       faultFlags = 0;
uint8_t       tripCount = 0;
unsigned int  totalTrips = 0;
bool          relay1On = false, relay2On = false;
bool          relay2Pending = false;
unsigned long relay2At = 0;
unsigned long clearSince = 0;
bool          clearTiming = false;

// Startup bookkeeping
unsigned long startupBegin = 0;
unsigned long stableSince = 0;
bool          stableTiming = false;
float         vRef = 0;

// Timers
unsigned long tSample = 0, tDisplay = 0, tSerial = 0;

// ---------------------------------------------------------
void writeOutput(uint8_t pin, bool on) {
  digitalWrite(pin, (RELAY_ACTIVE_LOW ? !on : on) ? HIGH : LOW);
}

void outputsOff() {
  relay2Pending = false;
  relay1On = relay2On = false;
  writeOutput(PIN_RELAY1, false);
  writeOutput(PIN_RELAY2, false);
}

// Sequenced turn-on: output 1 now, output 2 after RELAY2_DELAY_MS
void outputsOnSequenced() {
  relay1On = true;
  writeOutput(PIN_RELAY1, true);
  relay2Pending = true;
  relay2At = millis() + RELAY2_DELAY_MS;
}

void serviceOutputs() {
  if (relay2Pending && (long)(millis() - relay2At) >= 0) {
    relay2Pending = false;
    if (state == ST_NORMAL || state == ST_WARNING) {   // never turn on during a fault
      relay2On = true;
      writeOutput(PIN_RELAY2, true);
    }
  }
}

const unsigned int BUZZER_FREQ = 3000;   // try 2000-4000 Hz and keep the loudest

void setBuzzer(bool on) {
  if (on) tone(PIN_BUZZER, BUZZER_FREQ);
  else    { noTone(PIN_BUZZER); digitalWrite(PIN_BUZZER, LOW); }
}

void setLedBar(uint8_t mask) {
  for (uint8_t i = 0; i < LED_COUNT; i++)
    digitalWrite(LED_FIRST + i, (mask >> i) & 1);
}

// ---------------------------------------------------------
//                  BOOT ANIMATION
// ---------------------------------------------------------
// Lightning bolt icon built from two triangles (16 x 32 px)
void drawBolt(int x, int y) {
  display.drawTriangle(x + 12, y,      x + 2,  y + 18, x + 9,  y + 18);
  display.drawTriangle(x + 7,  y + 13, x + 16, y + 13, x + 5,  y + 32);
  display.drawTriangle(x + 12, y,      x + 9,  y + 18, x + 16, y + 13);
}

void drawBootFrame(uint8_t f, uint8_t total) {
  const uint8_t SWEEP_END = 24;

  // typewriter title
  static const char TITLE[] = "OVP SYSTEM";
  char title[11];
  int n = (int)(f) - 12;
  n = n < 0 ? 0 : n / 2;
  if (n > 10) n = 10;
  for (int i = 0; i < n; i++) title[i] = TITLE[i];
  title[n] = '\0';

  // status text
  const char *status;
  if (f < SWEEP_END)        status = "Over-Voltage Guard";
  else if (f < 36)          status = "Init sensors...";
  else if (f < 48)          status = "Check outputs...";
  else if (f < total)       status = "Arming protection";
  else                      status = "SYSTEM READY";

  // circuit trace length (grows from both edges toward the centre)
  int len = f * 3;
  if (len > 64) len = 64;

  // progress bar
  int fill = 0;
  if (f >= SWEEP_END) fill = ((int)(f - SWEEP_END) * 104) / (total - SWEEP_END);
  if (fill > 104) fill = 104;

  display.firstPage();
  do {
    display.setDrawColor(1);

    // top & bottom traces with end nodes
    display.drawHLine(0, 2, len);
    display.drawHLine(128 - len, 2, len);
    display.drawHLine(0, 62, len);
    display.drawHLine(128 - len, 62, len);
    if (len < 64) {
      display.drawDisc(len, 2, 2);
      display.drawDisc(127 - len, 2, 2);
      display.drawDisc(len, 62, 2);
      display.drawDisc(127 - len, 62, 2);
    } else {
      display.drawDisc(64, 2, 2);
      display.drawDisc(64, 62, 2);
    }

    // lightning bolt (flickers on while the sweep runs) + pulse rings
    if (f >= 8) {
      bool boltOn = (f >= SWEEP_END) || ((f % 3) != 0);
      if (boltOn) drawBolt(8, 10);
      uint8_t r = 6 + (f * 2) % 9;           // rings 6..14 px
      display.drawCircle(16, 26, r);
      if (f >= 14) display.drawCircle(16, 26, 6 + ((f * 2 + 5) % 9));
    }

    // title + status
    if (f >= 12) {
      display.setFont(u8g2_font_7x13B_tr);
      display.drawStr(34, 26, title);
      if (n < 10 && (f % 2)) display.drawBox(34 + n * 7, 16, 6, 11);  // cursor
    }
    display.setFont(u8g2_font_5x7_tr);
    if (f >= 10) display.drawStr(34, 38, status);

    // progress bar
    if (f >= SWEEP_END) {
      display.drawFrame(8, 46, 112, 9);
      display.drawBox(10, 48, fill, 5);
      // little tick marks every 25%
      for (uint8_t t = 1; t < 4; t++) display.drawVLine(10 + t * 26, 55, 2);
    }
  } while (display.nextPage());
}

void bootAnimation() {
  const uint8_t TOTAL = 60;
  const uint8_t SWEEP_END = 24;

  for (uint8_t f = 0; f <= TOTAL; f++) {
    // ---- LED bar ----
    uint8_t mask;
    if (f < SWEEP_END) {
      // Knight-Rider bounce
      uint8_t p = f % 10;                         // 0..9
      uint8_t pos = (p < LED_COUNT) ? p : (2 * LED_COUNT - 2) - p;
      mask = (uint8_t)(1 << pos);
    } else {
      // fills up with the progress bar
      uint8_t lit = (uint8_t)(((uint16_t)(f - SWEEP_END) * LED_COUNT) / (TOTAL - SWEEP_END));
      if (lit > LED_COUNT) lit = LED_COUNT;
      mask = (uint8_t)((1 << lit) - 1);
    }
    setLedBar(mask);

    // ---- sound ----
    if (BOOT_SOUND) {
      if (f < SWEEP_END) {
        if (f % 2 == 0) tone(PIN_BUZZER, 1500 + (f % 10) * 200, 12);   // sweep ticks
      } else if (f == 24) tone(PIN_BUZZER, 1200, 60);
      else if (f == 36)   tone(PIN_BUZZER, 1800, 60);
      else if (f == 48)   tone(PIN_BUZZER, 2400, 60);
    }

    drawBootFrame(f, TOTAL);
    delay(12);
  }

  // finale: LED bar flashes twice, rising two-tone chirp
  for (uint8_t k = 0; k < 2; k++) {
    setLedBar(0b111111);
    if (BOOT_SOUND) tone(PIN_BUZZER, k == 0 ? 2600 : 3400, 90);
    delay(110);
    setLedBar(0);
    delay(70);
  }
  noTone(PIN_BUZZER);
  digitalWrite(PIN_BUZZER, LOW);
  setLedBar(0);
}

// ---------------------------------------------------------
float readTemperatureC() {
  analogRead(PIN_THERM);                       // discard first sample (mux settle)
  long sum = 0;
  for (uint8_t i = 0; i < 16; i++) { sum += analogRead(PIN_THERM); }
  float raw = sum / 16.0;
  lastRaw = (int)raw;

  if (raw < 5 || raw > 1018) {                 // open or shorted sensor
    tempSensorBad = true;
    return tempC;
  }
  tempSensorBad = false;

  float r = THERMISTOR_TO_GND
              ? THERM_SERIES_R * raw / (1023.0 - raw)
              : THERM_SERIES_R * (1023.0 - raw) / raw;
  lastRtherm = r;

  float steinhart = log(r / THERM_NOMINAL_R) / THERM_BETA
                    + 1.0 / (THERM_NOMINAL_T + 273.15);
  return 1.0 / steinhart - 273.15 + THERM_OFFSET_C;
}

void readSensors() {
  float shunt_mV = ina219.getShuntVoltage_mV();
  float bus_V    = ina219.getBusVoltage_V();
  currentMA      = ina219.getCurrent_mA();
  powerMW        = ina219.getPower_mW();
  inputV         = bus_V + shunt_mV / 1000.0;

  float t = readTemperatureC();
  if (!tempSensorBad) {
    if (!tempInit) { tempC = t; tempInit = true; }
    else           { tempC = tempC * 0.8 + t * 0.2; }   // smooth
  }
}

// ---------------------------------------------------------
uint8_t evaluateTrips() {
  uint8_t f = 0;
  if (inputV    >= OV_TRIP_V)   f |= F_OV;
  if (currentMA >= OC_TRIP_MA)  f |= F_OC;
  if (tempC     >= OT_TRIP_C)   f |= F_OT;
  if (tempSensorBad)            f |= F_SENSOR;
  return f;
}

bool isClear() {
  return inputV <= OV_RESET_V && currentMA < OC_RESET_MA &&
         tempC  <= OT_RESET_C && !tempSensorBad;
}

bool isWarning() {
  return inputV >= OV_WARN_V || currentMA >= OC_WARN_MA || tempC >= OT_WARN_C;
}

void enterFault(uint8_t flags) {
  outputsOff();                    // cut power first
  faultFlags = flags;
  state = ST_FAULT;
  totalTrips++;
  clearTiming = false;
}

void runProtection() {
  uint8_t trips = evaluateTrips();
  unsigned long now = millis();

  switch (state) {
    case ST_STARTUP: {
      // Outputs stay OFF. Trips still detected after settle time.
      if (now - startupBegin < STARTUP_SETTLE_MS) { stableTiming = false; break; }

      if (trips) {
        if (++tripCount >= TRIP_SAMPLES) { enterFault(trips); tripCount = 0; }
        break;
      }
      tripCount = 0;

      // wait for stable input voltage
      if (inputV < MIN_INPUT_V || !stableTiming || fabs(inputV - vRef) > STABLE_BAND_V) {
        vRef = inputV;
        stableSince = now;
        stableTiming = (inputV >= MIN_INPUT_V);
      } else if (now - stableSince >= STABLE_HOLD_MS) {
        faultFlags = 0;
        state = ST_NORMAL;
        outputsOnSequenced();
      }
      break;
    }

    case ST_NORMAL:
    case ST_WARNING:
      if (trips) {
        if (++tripCount >= TRIP_SAMPLES) { enterFault(trips); tripCount = 0; }
      } else {
        tripCount = 0;
        state = isWarning() ? ST_WARNING : ST_NORMAL;
      }
      break;

    case ST_FAULT:
      faultFlags = trips;
      if (AUTO_RECOVER && isClear()) {
        if (!clearTiming) { clearTiming = true; clearSince = now; }
        if (now - clearSince >= RECOVERY_MS) {
          faultFlags = 0;
          tripCount = 0;
          state = ST_NORMAL;
          outputsOnSequenced();
        }
      } else {
        clearTiming = false;
      }
      break;
  }
}

// ---------------------------------------------------------
void updateIndicators() {
  unsigned long now = millis();

  switch (state) {
    case ST_STARTUP: {
      // single LED chase while settling, no buzzer
      setLedBar(1 << ((now / 120) % LED_COUNT));
      setBuzzer(false);
      break;
    }
    case ST_NORMAL: {
      float ratio = constrain(inputV / OV_TRIP_V, 0.0, 1.0);
      uint8_t n = (uint8_t)(ratio * LED_COUNT + 0.5);
      uint8_t mask = 0;
      for (uint8_t i = 0; i < n; i++) mask |= (1 << i);
      setLedBar(mask);
      setBuzzer(false);
      break;
    }
    case ST_WARNING: {
      float ratio = constrain(inputV / OV_TRIP_V, 0.0, 1.0);
      uint8_t n = (uint8_t)(ratio * LED_COUNT + 0.5);
      if (n < 1) n = 1;
      uint8_t mask = 0;
      for (uint8_t i = 0; i < n; i++) mask |= (1 << i);
      if ((now / 250) % 2) mask &= ~(1 << (n - 1));
      setLedBar(mask);
      setBuzzer((now % 1000) < 80);
      break;
    }
    case ST_FAULT: {
      bool phase = (now / 150) % 2;
      setLedBar(phase ? 0b010101 : 0b101010);
      setBuzzer(phase);
      break;
    }
  }
}

// ---------------------------------------------------------
void faultText(char *buf, size_t len) {
  buf[0] = '\0';
  if (!faultFlags) { strncpy(buf, "waiting clear", len - 1); buf[len - 1] = 0; return; }
  if (faultFlags & F_OV)     strncat(buf, "OV ", len - strlen(buf) - 1);
  if (faultFlags & F_OC)     strncat(buf, "OC ", len - strlen(buf) - 1);
  if (faultFlags & F_OT)     strncat(buf, "OT ", len - strlen(buf) - 1);
  if (faultFlags & F_SENSOR) strncat(buf, "SENSOR", len - strlen(buf) - 1);
}

void drawDisplay() {
  char vb[8], tb[8], l1[24], l2[24], l3[24], l4[24], ft[16];
  dtostrf(inputV, 5, 2, vb);
  dtostrf(tempC, 4, 1, tb);

  snprintf(l1, sizeof(l1), "V:%sV I:%dmA", vb, (int)currentMA);
  snprintf(l2, sizeof(l2), "P:%dmW T:%sC", (int)powerMW, tb);
  snprintf(l3, sizeof(l3), "Trip V>%d.%d T>%d",
           (int)OV_TRIP_V, (int)(OV_TRIP_V * 10) % 10, (int)OT_TRIP_C);

  const char *title;
  if (state == ST_STARTUP)      title = "STARTING UP...";
  else if (state == ST_NORMAL)  title = "SYSTEM OK";
  else if (state == ST_WARNING) title = "! WARNING !";
  else                          title = "** PROTECTION TRIP **";

  if (state == ST_FAULT) {
    faultText(ft, sizeof(ft));
    snprintf(l4, sizeof(l4), "Fault:%s", ft);
  } else if (state == ST_STARTUP) {
    unsigned long el = millis() - startupBegin;
    if (el < STARTUP_SETTLE_MS)
      snprintf(l4, sizeof(l4), "Settling %lus", (STARTUP_SETTLE_MS - el) / 1000 + 1);
    else
      snprintf(l4, sizeof(l4), "Waiting stable V");
  } else {
    snprintf(l4, sizeof(l4), "Out:%s Trips:%u", relay1On ? "ON" : "OFF", totalTrips);
  }

  display.firstPage();
  do {
    display.setFont(u8g2_font_6x10_tr);
    display.setDrawColor(1);
    display.drawBox(0, 0, 128, 12);
    display.setDrawColor(0);
    display.drawStr(4, 10, title);
    display.setDrawColor(1);

    display.drawStr(0, 25, l1);
    display.drawStr(0, 37, l2);
    display.drawStr(0, 49, l3);
    display.drawStr(0, 61, l4);
  } while (display.nextPage());
}

void printSerial() {
  Serial.print(F("V="));       Serial.print(inputV, 2);
  Serial.print(F(" I="));      Serial.print(currentMA, 1);
  Serial.print(F("mA P="));    Serial.print(powerMW, 0);
  Serial.print(F("mW T="));    Serial.print(tempC, 1);
  Serial.print(F("C raw="));   Serial.print(lastRaw);
  Serial.print(F(" Rth="));    Serial.print(lastRtherm, 0);
  Serial.print(F(" State="));
  Serial.print(state == ST_STARTUP ? F("STARTUP") :
               state == ST_NORMAL  ? F("NORMAL")  :
               state == ST_WARNING ? F("WARNING") : F("FAULT"));
  Serial.print(F(" Flags=0x")); Serial.print(faultFlags, HEX);
  Serial.print(F(" Out1="));    Serial.print(relay1On ? F("ON") : F("OFF"));
  Serial.print(F(" Out2="));    Serial.println(relay2On ? F("ON") : F("OFF"));
}

// ---------------------------------------------------------
void haltFailSafe(const __FlashStringHelper *msg) {
  outputsOff();
  Serial.println(msg);
  display.firstPage();
  do {
    display.setFont(u8g2_font_6x10_tr);
    display.drawStr(0, 20, "FATAL ERROR");
    display.drawStr(0, 40, "INA219 not found");
    display.drawStr(0, 55, "Outputs OFF");
  } while (display.nextPage());
  while (1) {
    setBuzzer(true);  delay(100);
    setBuzzer(false); delay(400);
  }
}

void setup() {
  // Outputs OFF before enabling the pins
  digitalWrite(PIN_RELAY1, RELAY_ACTIVE_LOW ? HIGH : LOW);
  digitalWrite(PIN_RELAY2, RELAY_ACTIVE_LOW ? HIGH : LOW);
  pinMode(PIN_RELAY1, OUTPUT);
  pinMode(PIN_RELAY2, OUTPUT);
  outputsOff();

  pinMode(PIN_BUZZER, OUTPUT);
  setBuzzer(false);
  for (uint8_t p = LED_FIRST; p <= LED_LAST; p++) pinMode(p, OUTPUT);
  setLedBar(0);

  Serial.begin(115200);
  display.begin();

  // Boot animation (outputs are guaranteed OFF while it plays)
  if (BOOT_ANIMATION) bootAnimation();

  if (!ina219.begin()) haltFailSafe(F("Failed to find INA219 chip"));
  // ina219.setCalibration_32V_1A();

  // Warm up the smoothing filters; outputs remain OFF
  for (uint8_t i = 0; i < 10; i++) { readSensors(); delay(10); }

  startupBegin = millis();
  state = ST_STARTUP;

  Serial.println(F("Over-voltage protection v3: startup settling..."));
}

void loop() {
  unsigned long now = millis();

  if (now - tSample >= SAMPLE_MS) {
    tSample = now;
    readSensors();
    runProtection();
  }

  serviceOutputs();
  updateIndicators();

  if (now - tDisplay >= DISPLAY_MS) {
    tDisplay = now;
    drawDisplay();
  }

  if (now - tSerial >= SERIAL_MS) {
    tSerial = now;
    printSerial();
  }
}