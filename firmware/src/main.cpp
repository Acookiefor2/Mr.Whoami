// Mr. Whoami? firmware (ESP32-S3-DevKitC-1 N16R8)
// laptop runs brain.py; serial protocol:
//   out: START | Q:<n>:<text> | GUESS:<SCRIPT|AI>
//   in:  A:<n>:<text> | RESULT:<RIGHT|WRONG>:<SCRIPT|AI> | ERR:<msg>

#include <Arduino.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <Adafruit_NeoPixel.h>
#include <ESP_I2S.h>
#include <EspUsbHost.h>

const int BTN_SCRIPT = 15;
const int BTN_AI     = 16;
const int BTN_START  = 17;

const int LED_SCRIPT = 18; // via transistor, HIGH = on
const int LED_AI     = 8;
const int LED_RING   = 4;

const int AMP_BCLK = 5;
const int AMP_LRC  = 6;
const int AMP_DIN  = 7;

const int LCD_DC   = 9;
const int LCD_CS   = 10;
const int LCD_MOSI = 11;
const int LCD_SCK  = 12;
const int LCD_MISO = 13;
const int LCD_RST  = 14;

class Screen : public lgfx::LGFX_Device {
  lgfx::Panel_ST7796 panel;
  lgfx::Bus_SPI bus;

public:
  Screen() {
    auto b = bus.config();
    b.spi_host = SPI2_HOST;
    b.freq_write = 27000000; // dupont wires don't like much faster
    b.pin_sclk = LCD_SCK;
    b.pin_mosi = LCD_MOSI;
    b.pin_miso = LCD_MISO;
    b.pin_dc = LCD_DC;
    bus.config(b);
    panel.setBus(&bus);

    auto p = panel.config();
    p.pin_cs = LCD_CS;
    p.pin_rst = LCD_RST;
    p.panel_width = 320;
    p.panel_height = 480;
    p.readable = false;
    p.invert = false;    // flip if colors look inverted
    p.rgb_order = false; // flip if R/B swapped
    panel.config(p);
    setPanel(&panel);
  }
};

Screen tft;
Adafruit_NeoPixel ring(12, LED_RING, NEO_GRB + NEO_KHZ800);
I2SClass amp;
bool ampOk = false;
EspUsbHost usb;

// usb host callback runs on its own task so buffer keys through a queue
QueueHandle_t keys;

const int IDLE = 0;
const int ASKING = 1;
const int WAITING = 2;
int state = IDLE;

String typed = "";
String fromLaptop = "";
unsigned long waitStart = 0;
int questionNumber = 0; // monotonic across rounds so stale replies get dropped
bool guessed = false;

bool lastScript = HIGH;
bool lastAi     = HIGH;
bool lastStart  = HIGH;

void beep(int freq, int ms) {
  if (!ampOk) return;
  int total = 16 * ms; // 16kHz
  for (int i = 0; i < total; i++) {
    int16_t s = sin(2 * PI * freq * i / 16000.0) * 6000;
    int16_t both[2] = {s, s};
    amp.write((uint8_t*)both, 4);
  }
  int16_t zero[2] = {0, 0}; // pad silence to avoid click
  for (int i = 0; i < 300; i++) amp.write((uint8_t*)zero, 4);
}

void ringColor(int r, int g, int b) {
  for (int i = 0; i < 12; i++) ring.setPixelColor(i, ring.Color(r, g, b));
  ring.show();
}

void buttonLights(bool on) {
  digitalWrite(LED_SCRIPT, on);
  digitalWrite(LED_AI, on);
}

void printWrapped(String text, int y, int color) {
  tft.setTextSize(2);
  tft.setTextColor(color);
  while (text.length() > 0) {
    int cut = text.length();
    if (cut > 38) {
      cut = text.lastIndexOf(' ', 38);
      if (cut <= 0) cut = 38;
    }
    tft.setCursor(10, y);
    tft.print(text.substring(0, cut));
    text = text.substring(cut);
    text.trim();
    y += 22;
  }
}

void drawTyped() {
  tft.fillRect(0, 215, 480, 70, TFT_BLACK);
  printWrapped("> " + typed + "_", 220, TFT_WHITE);
}

void bottomText(String text) {
  tft.fillRect(0, 290, 480, 30, TFT_BLACK);
  printWrapped(text, 296, TFT_DARKGREY);
}

void idleScreen() {
  state = IDLE;
  typed = "";
  buttonLights(false);
  ringColor(0, 0, 25);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_CYAN);
  tft.setTextSize(5);
  tft.setCursor(60, 100);
  tft.print("Mr. Whoami?");
  tft.setTextSize(2);
  tft.setTextColor(TFT_WHITE);
  tft.setCursor(130, 190);
  tft.print("press START to play");
}

void startRound() {
  Serial.println("START");
  beep(600, 80);
  beep(900, 80);
  state = ASKING;
  typed = "";
  tft.fillScreen(TFT_BLACK);
  printWrapped("I am ready. Ask me something.", 20, TFT_GREEN);
  drawTyped();
  bottomText("ENTER = ask    SCRIPT / AI = guess");
  buttonLights(true);
  ringColor(25, 25, 25);
}

void sendQuestion() {
  typed.trim();
  if (typed == "") return;
  questionNumber++;
  Serial.println("Q:" + String(questionNumber) + ":" + typed);
  guessed = false;
  tft.fillRect(0, 0, 480, 210, TFT_BLACK);
  printWrapped("you: " + typed, 20, TFT_DARKGREY);
  typed = "";
  drawTyped();
  bottomText("thinking...");
  buttonLights(false);
  state = WAITING;
  waitStart = millis();
}

void sendGuess(const char* guess) {
  Serial.print("GUESS:");
  Serial.println(guess);
  guessed = true;
  beep(700, 60);
  digitalWrite(LED_SCRIPT, strcmp(guess, "SCRIPT") == 0);
  digitalWrite(LED_AI, strcmp(guess, "AI") == 0);
  bottomText("you said " + String(guess) + "...");
  state = WAITING;
  waitStart = millis();
}

void reveal(bool right, String secret) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE);
  tft.setTextSize(4);
  tft.setCursor(120, 130);
  tft.print("it was...");

  for (int i = 0; i < 30; i++) {
    ring.clear();
    ring.setPixelColor(i % 12, ring.Color(60, 60, 60));
    ring.show();
    beep(300 + i * 15, 15);
    delay(20 + i * 4);
  }

  digitalWrite(LED_SCRIPT, secret == "SCRIPT");
  digitalWrite(LED_AI, secret == "AI");

  tft.fillScreen(right ? TFT_DARKGREEN : TFT_MAROON);
  tft.setTextSize(5);
  tft.setCursor(70, 80);
  tft.print(secret == "AI" ? "an AI!" : "a SCRIPT!");
  tft.setTextSize(3);
  tft.setCursor(70, 170);
  tft.print(right ? "you got it" : "you got fooled");

  if (right) {
    ringColor(0, 60, 0);
    beep(523, 120);
    beep(659, 120);
    beep(784, 250);
  } else {
    ringColor(60, 0, 0);
    beep(300, 250);
    beep(200, 450);
  }
  delay(3500);
  idleScreen();
}

void gotLine(String line) {
  line.trim();
  if (state != WAITING) return;

  if (line.startsWith("A:")) {
    String prefix = "A:" + String(questionNumber) + ":";
    if (guessed || !line.startsWith(prefix)) return; // stale reply
    printWrapped(line.substring(prefix.length()), 100, TFT_GREEN);
    bottomText("ENTER = ask    SCRIPT / AI = guess");
    buttonLights(true);
    beep(500, 50);
    state = ASKING;
  } else if (line.startsWith("RESULT:")) {
    if (!guessed) return;
    bool right = line.startsWith("RESULT:RIGHT");
    String secret = line.substring(line.lastIndexOf(':') + 1);
    reveal(right, secret);
  } else if (line.startsWith("ERR:")) {
    bottomText(line);
    beep(200, 200);
    delay(2000);
    idleScreen();
  }
}

void onKey(const EspUsbHostKeyboardEvent& e) {
  if (!e.pressed) return;
  char c = 0;
  if (e.keycode == 0x28 || e.keycode == 0x58) c = '\n';
  else if (e.keycode == 0x2A) c = '\b';
  else if (e.ascii >= 32 && e.ascii < 127) c = e.ascii;
  if (c) xQueueSend(keys, &c, 0);
}

void handleKeys() {
  char c;
  bool changed = false;
  while (xQueueReceive(keys, &c, 0)) {
    if (state != ASKING) continue;
    if (c == '\n') {
      sendQuestion();
      changed = false;
    } else if (c == '\b') {
      if (typed.length() > 0) typed.remove(typed.length() - 1);
      changed = true;
    } else if (typed.length() < 80) {
      typed += c;
      changed = true;
    }
  }
  if (changed) drawTyped();
}

bool pressed(int pin, bool& last) {
  bool now = digitalRead(pin);
  bool hit = (last == HIGH && now == LOW);
  last = now;
  return hit;
}

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(BTN_SCRIPT, INPUT_PULLUP);
  pinMode(BTN_AI,     INPUT_PULLUP);
  pinMode(BTN_START,  INPUT_PULLUP);
  pinMode(LED_SCRIPT, OUTPUT);
  pinMode(LED_AI,     OUTPUT);

  ring.begin();

  tft.init();
  tft.setRotation(1); // use 3 if mounted upside down

  amp.setPins(AMP_BCLK, AMP_LRC, AMP_DIN);
  ampOk = amp.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  if (!ampOk) Serial.println("no sound, i2s didn't start");

  keys = xQueueCreate(32, sizeof(char));
  usb.setKeyboardLayout(ESP_USB_HOST_KEYBOARD_LAYOUT_EN_US);
  usb.onKeyboard(onKey);
  if (!usb.begin()) Serial.println("usb host didn't start, keyboard won't work");

  idleScreen();
  Serial.println("Mr. Whoami? is awake");
}

void loop() {
  bool scriptHit = pressed(BTN_SCRIPT, lastScript);
  bool aiHit     = pressed(BTN_AI, lastAi);
  bool startHit  = pressed(BTN_START, lastStart);

  if (state == IDLE && startHit) startRound();
  else if (state == ASKING && scriptHit) sendGuess("SCRIPT");
  else if (state == ASKING && aiHit) sendGuess("AI");

  handleKeys();

  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      String line = fromLaptop;
      fromLaptop = "";
      gotLine(line);
    } else if (fromLaptop.length() < 200) {
      fromLaptop += c;
    }
  }

  if (state == WAITING && millis() - waitStart > 10000) {
    bottomText("no reply. is brain.py running?");
    beep(200, 200);
    delay(2500);
    idleScreen();
  }

  delay(20);
}