// Voltify sensor node for Arduino Uno.
// Wiring (edit the constants below if your parts differ):
//   Cell + --- R_TOP --- A0 --- R_BOT --- GND     (voltage divider, never connect the cell straight to A0)
//   ACS712 module: VCC to 5V, GND to GND, OUT to A1 (current sensor in series with the cell)
//   Cell GND, divider GND, ACS712 GND and Arduino GND must all be common.
// Output: one text line every PERIOD_MS at 115200 baud:
//   S,<cell_mV>,<pin_mV>,<mA>,<t10>,<present>,<flags>
//   t10 = 32767 (no temperature sensor), flags bit0 = current sensor fitted
// Current sign: charging must be positive. If it shows negative, set CURRENT_SIGN to -1.

const unsigned long BAUD = 115200;
const unsigned long PERIOD_MS = 200;

const int PIN_V = A0;
const int PIN_I = A1;

const float R_TOP = 10000.0;   // ohms, cell + to A0
const float R_BOT = 10000.0;   // ohms, A0 to GND

const bool  HAS_CURRENT_SENSOR = true;
const float ACS_MV_PER_A = 185.0;   // 185 for the 5 A module, 100 for 20 A, 66 for 30 A
const int   CURRENT_SIGN = 1;       // 1 or -1
const bool  ZERO_AT_BOOT = true;    // true: measure the zero-current level at power-up (cell must be idle then)

const int PRESENT_MV = 2500;        // below this the cell is treated as not inserted

float zeroMv = 2500.0;

long readVccMv() {
  // Measures the real 5 V rail against the internal 1.1 V reference (ATmega328P).
  ADMUX = _BV(REFS0) | _BV(MUX3) | _BV(MUX2) | _BV(MUX1);
  delay(3);
  ADCSRA |= _BV(ADSC);
  while (bit_is_set(ADCSRA, ADSC)) { }
  long raw = ADC;
  return 1125300L / raw;
}

float pinMv(int pin, long vccMv) {
  analogRead(pin);                 // throwaway read after the reference switch
  long sum = 0;
  for (int i = 0; i < 16; i++) sum += analogRead(pin);
  return (sum / 16.0) * vccMv / 1023.0;
}

void setup() {
  Serial.begin(BAUD);
  if (HAS_CURRENT_SENSOR) {
    long vcc = readVccMv();
    if (ZERO_AT_BOOT) {
      float acc = 0;
      for (int i = 0; i < 32; i++) acc += pinMv(PIN_I, vcc);
      zeroMv = acc / 32.0;
    } else {
      zeroMv = vcc / 2.0;
    }
  }
}

void loop() {
  static unsigned long last = 0;
  unsigned long now = millis();
  if (now - last < PERIOD_MS) return;
  last = now;

  long vcc = readVccMv();

  float vPin = pinMv(PIN_V, vcc);
  int cellMv = (int)(vPin * (R_TOP + R_BOT) / R_BOT + 0.5);

  int ma = 0;
  int flags = 0;
  if (HAS_CURRENT_SENSOR) {
    float iPin = pinMv(PIN_I, vcc);
    float sens = ACS_MV_PER_A * vcc / 5000.0;       // sensitivity scales with the supply
    float amps = (iPin - zeroMv) / sens;
    long v = (long)(amps * 1000.0 * CURRENT_SIGN);
    if (v > 4000) v = 4000;
    if (v < -4000) v = -4000;
    ma = (int)v;
    flags = 1;
  }

  int present = (cellMv >= PRESENT_MV) ? 1 : 0;
  if (!present) ma = 0;

  char line[64];
  snprintf(line, sizeof(line), "S,%d,%d,%d,%d,%d,%d", cellMv, (int)(vPin + 0.5), ma, 32767, present, flags);
  Serial.println(line);
}
