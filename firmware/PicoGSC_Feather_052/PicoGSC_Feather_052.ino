#include "Settings.h"
// Adafruit Feather RP2350 HSTX. Keep all .cpp and .h files beside this sketch.
#include "Console.h"
#include "Stream.h"
#include "Video.h"
#include "Menu.h"

void setup() {
  Serial.begin(115200);
  uint32_t start = millis();
  while (!Serial && millis() - start < 2000) {}
  gsc::begin_video();
  gsc::begin_menu();
  gsc::load_settings();
  Serial.print("PicoGSC ");
  Serial.println(gsc::FW_VERSION);
  Serial.println("M Menu | j DMA | j0 Pipeline | g Stop/Sequential | q Status | h Help");
}

void loop() {
  gsc::read_commands();
  gsc::poll_menu();
  if (gsc::menu_open()) delay(2);
  else gsc::run_bridge();
}
