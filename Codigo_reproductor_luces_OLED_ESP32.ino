#include "AudioTools.h"
#include "BluetoothA2DPSink.h"
#include <FastLED.h>
#include <Wire.h>
#include <U8g2lib.h>

// ===== LEDs =====
#define LED_PIN 5
#define NUM_LEDS 24
CRGB leds[NUM_LEDS];

// ===== OLED =====
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0);

// ===== AUDIO =====
I2SStream i2s;
BluetoothA2DPSink a2dp_sink(i2s);

volatile int audioLevel = 0;
String songTitle = "Sin musica";

// ===== UI VARIABLES =====
int scrollX = 0;
unsigned long lastScroll = 0;
const int scrollSpeed = 25;

bool isPlaying = false;
bool btConnected = false;
unsigned long lastAudioTime = 0;

// ===== CALLBACK AUDIO =====
void audio_data_callback(const uint8_t *data, uint32_t len) {
  int samples = len / 2;
  int32_t sum = 0;

  for (int i = 0; i < samples; i++) {
    int16_t sample = ((int16_t*)data)[i];
    sum += abs(sample);
  }

  audioLevel = sum / samples;

  if (audioLevel > 200) {
    isPlaying = true;
    lastAudioTime = millis();
  } else {
    isPlaying = false;
  }
}

// ===== CALLBACK METADATA =====
void metadata_callback(uint8_t id, const uint8_t *text) {
  if (id == 1) {
    songTitle = String((char*)text);
  }
}

// ===== CALLBACK BLUETOOTH =====
void connection_state_changed(esp_a2d_connection_state_t state, void *ptr) {

  if (state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
    btConnected = true;
    songTitle = "Conectado";
  }

  if (state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
    btConnected = false;
    songTitle = "Bluetooth desconectado";
  }
}

void setup() {

  // ===== LEDs =====
  FastLED.addLeds<WS2812B, LED_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(120);

  // ===== OLED =====
  Wire.begin(21, 22);
  u8g2.begin();

  // ===== I2S =====
  auto cfg = i2s.defaultConfig();

  cfg.pin_bck = 14;
  cfg.pin_ws = 15;
  cfg.pin_data = 26;

  cfg.sample_rate = 44100;
  cfg.bits_per_sample = 16;
  cfg.channels = 2;
  cfg.i2s_format = I2S_STD_FORMAT;

  i2s.begin(cfg);

  // ===== Bluetooth =====
  a2dp_sink.set_stream_reader(audio_data_callback);
  a2dp_sink.set_avrc_metadata_callback(metadata_callback);
  a2dp_sink.set_on_connection_state_changed(connection_state_changed); 
  a2dp_sink.start("Game-of-ohms");
}

void loop() {

  int margin = 6;

  // ===== LÓGICA SIN AUDIO =====
  if (btConnected && millis() - lastAudioTime > 3000) {
    songTitle = "Sin musica";
  }

  // ===== LEDS =====
  int level = audioLevel;

  int bass = level * 1.2;
  int mid = level;
  int treble = level * 0.6;

  int bassLeds = constrain(map(bass, 0, 3000, 0, 8), 0, 8);
  int midLeds = constrain(map(mid, 0, 3000, 0, 8), 0, 8);
  int trebleLeds = constrain(map(treble, 0, 3000, 0, 8), 0, 8);

  FastLED.clear();

  for (int i = 0; i < bassLeds; i++) leds[i] = CRGB(180, 0, 128);
  for (int i = 8; i < 8 + midLeds; i++) leds[i] = CRGB(80, 0, 120);
  for (int i = 16; i < 16 + trebleLeds; i++) leds[i] = CRGB(0, 100, 255);

  FastLED.show();

  // ===== OLED UI =====
  u8g2.clearBuffer();

  // título
  u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.drawStr(margin,10,"Reproduciendo");

  // línea
  u8g2.drawLine(margin, 14, 128 - margin, 14);

  // ===== TEXTO SEGÚN ESTADO =====
  String displayText = songTitle;

  if (!btConnected) {
    displayText = "Esperando conexion...";
  }

  // ===== SCROLL INFINITO =====
  int textWidth = u8g2.getStrWidth(displayText.c_str());
  String scrollText = displayText + "   •   " + displayText;

  if (millis() - lastScroll > scrollSpeed) {
    scrollX--;
    lastScroll = millis();
  }

  if (scrollX < -textWidth - 40) {
    scrollX = 0;
  }

  u8g2.drawStr(margin + scrollX, 28, scrollText.c_str());

  // ===== PLAY / PAUSE =====
  if (isPlaying) {
    u8g2.drawBox(margin,40,3,12);
    u8g2.drawBox(margin+6,40,3,12);
  } else {
    u8g2.drawTriangle(margin,40, margin,52, margin+10,46);
  }

  // ===== BARRA SUAVE =====
  int barWidth = map(level, 0, 3000, 0, 60);
  barWidth = constrain(barWidth, 0, 60);

  static int smoothBar = 0;
  smoothBar = (smoothBar * 3 + barWidth) / 4;

  u8g2.drawFrame(margin + 14, 44, 60, 6);
  u8g2.drawBox(margin + 14, 44, smoothBar, 6);

  // ===== ICONO VOLUMEN =====
  u8g2.drawBox(margin,58,2,3);
  u8g2.drawTriangle(margin+2,58, margin+2,61, margin+6,59);

  // ===== NIVEL =====
  char buffer[10];
  sprintf(buffer, "%d", level);

  u8g2.setFont(u8g2_font_5x8_tr);
  u8g2.drawStr(margin + 12, 61, buffer);

  u8g2.sendBuffer();

  delay(10);
}
