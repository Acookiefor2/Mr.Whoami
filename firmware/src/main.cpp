// Mr. Whoami? firmware
// Board: ESP32-S3-DevKitC-1 N16R8
//
// this is just the body: screen, buttons, lights, sound, keyboard.
// the thinking happens in brain/brain.py on the laptop, we only pass lines around:
//   we send:  START     Q:3:are you human?     GUESS:AI
//   we get:   A:3:I am a program.     RESULT:WRONG:SCRIPT     ERR:something
// the 3 is just the question number, so we can tell if an answer is old

#include <Arduino.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <Adafruit_NeoPixel.h>
#include <ESP_I2S.h>
#include <EspUsbHost.h>

// pins, all from the schematic
const int BTN_SCRIPT = 15;
const int BTN_AI     = 16;
const int BTN_START  = 17;

const int LED_SCRIPT = 18;  // these two go through the transistors, HIGH = on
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

// ---------- screen ----------
// lovyangfx wants a whole class just to know the pins
class Screen : public lgfx::LGFX_Device {
  lgfx::Panel_ST7796 panel;
  lgfx::Bus_SPI bus;

public:
  Screen() {
    auto b = bus.config();
    b.spi_host = SPI2_HOST;
    b.freq_write = 27000000;  // could go faster but dupont wires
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
    p.invert = false;     // looks like a photo negative? make this true
    p.rgb_order = false;  // red and blue swapped? make this true
    panel.config(p);
    setPanel(&panel);
  }
};

Screen tft;
Adafruit_NeoPixel ring(12, LED_RING, NEO_GRB + NEO_KHZ800);
I2SClass amp;
bool ampOk = false;
EspUsbHost usb;

// the keyboard library calls us from its own task, so keys go in a queue
// and loop() picks them up. touching the string from both sides = random crashes
QueueHandle_t keys;

// what we are doing right now
const int IDLE = 0;     // waiting for START
const int ASKING = 1;   // typing a question or picking a button
const int WAITING = 2;  // sent something, laptop is thinking
int state = IDLE;

String typed = "";     // question being typed
String fromLaptop = ""; // line coming in, one letter at a time
unsigned long waitStart = 0;
int questionNumber = 0;  // never goes back to 0, not even in a new round
bool guessed = false;    // are we waiting for a RESULT or for an answer

// for the buttons, so holding one down only counts once
bool lastScript = HIGH;
bool lastAi     = HIGH;
bool lastStart  = HIGH;

// ---------- sound ----------
void beep(int freq, int ms) {
  if (!ampOk) return;
  int total = 16 * ms;  // 16000 samples a second
  for (int i = 0; i < total; i++) {
    int16_t s = sin(2 * PI * freq * i / 16000.0) * 6000;  // 6000 = volume, max is 32767
    int16_t both[2] = {s, s};
    amp.write((uint8_t*)both, 4);
  }
  // bit of silence or it clicks
  int16_t nothing[2] = {0, 0};
  for (int i = 0; i < 300; i++) amp.write((uint8_t*)nothing, 4);
}

// ---------- lights ----------
void ringColor(int r, int g, int b) {
  for (int i = 0; i < 12; i++) ring.setPixelColor(i, ring.Color(r, g, b));
  ring.show();
}

void buttonLights(bool on) {
  digitalWrite(LED_SCRIPT, on);
  digitalWrite(LED_AI, on);
}

// ---------- drawing ----------
// prints text without cutting words in half. 40 letters fit on a line
void printWrapped(String text, int y, int color) {
  tft.setTextSize(2);
  tft.setTextColor(color);
  while (text.length() > 0) {
    int cut = text.length();
    if (cut > 38) {
      cut = text.lastIndexOf(' ', 38);
      if (cut <= 0) cut = 38;  // one giant word, just chop it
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
  // only leave the one you picked on
  digitalWrite(LED_SCRIPT, strcmp(guess, "SCRIPT") == 0);
  digitalWrite(LED_AI, strcmp(guess, "AI") == 0);
  bottomText("you said " + String(guess) + "...");
  state = WAITING;
  waitStart = millis();
}

// the fun part. blocks everything for a few seconds but nothing else is going on anyway
void reveal(bool right, String secret) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE);
  tft.setTextSize(4);
  tft.setCursor(120, 130);
  tft.print("it was...");

  // spin the ring, getting slower
  for (int i = 0; i < 30; i++) {
    ring.clear();
    ring.setPixelColor(i % 12, ring.Color(60, 60, 60));
    ring.show();
    beep(300 + i * 15, 15);
    delay(20 + i * 4);
  }

  // light up what it really was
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

// ---------- messages from the laptop ----------
void gotLine(String line) {
  line.trim();
  if (state != WAITING) return;  // didn't ask for anything, probably an old answer

  if (line.startsWith("A:")) {
    // A:3:I am a program.
    String start = "A:" + String(questionNumber) + ":";
    if (guessed || !line.startsWith(start)) return;  // late answer to some older question
    printWrapped(line.substring(start.length()), 100, TFT_GREEN);
    bottomText("ENTER = ask    SCRIPT / AI = guess");
    buttonLights(true);
    beep(500, 50);
    state = ASKING;
  } else if (line.startsWith("RESULT:")) {
    // RESULT:WRONG:SCRIPT
    if (!guessed) return;
    bool right = line.startsWith("RESULT:RIGHT");
    String secret = line.substring(line.lastIndexOf(':') + 1);
    reveal(right, secret);
  } else if (line.startsWith("ERR:")) {
    // mostly happens if the brain got restarted in the middle of a round
    bottomText(line);
    beep(200, 200);
    delay(2000);
    idleScreen();
  }
}

// ---------- keyboard ----------
void onKey(const EspUsbHostKeyboardEvent& e) {
  if (!e.pressed) return;
  char c = 0;
  if (e.keycode == 0x28 || e.keycode == 0x58) c = '\n';  // enter + numpad enter
  else if (e.keycode == 0x2A) c = '\b';                  // backspace
  else if (e.ascii >= 32 && e.ascii < 127) c = e.ascii;
  if (c) xQueueSend(keys, &c, 0);
}

void handleKeys() {
  char c;
  bool changed = false;
  while (xQueueReceive(keys, &c, 0)) {
    if (state != ASKING) continue;  // throw away anything typed at the wrong time
    if (c == '\n') {
      sendQuestion();
      changed = false;
    } else if (c == '\b') {
      if (typed.length() > 0) typed.remove(typed.length() - 1);
      changed = true;
    } else if (typed.length() < 80) {  // more than this doesn't fit on the screen
      typed += c;
      changed = true;
    }
  }
  if (changed) drawTyped();
}

// true only at the moment the button goes down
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
  tft.setRotation(1);  // landscape. upside down in the box? use 3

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

  // answers take 4 seconds, so 10 means nobody is home
  if (state == WAITING && millis() - waitStart > 10000) {
    bottomText("no reply. is brain.py running?");
    beep(200, 200);
    delay(2500);
    idleScreen();
  }

  delay(20);  // debounce, good enough
}
