
#include <Arduino.h>
#include <U8g2lib.h>
#include <SPI.h>

// 128x64 SH1106 SPI OLED
U8G2_SH1106_128X64_NONAME_F_4W_HW_SPI display(
  U8G2_R0,
  10,  // CS
  9,   // DC
  8    // RESET
);

void setup() {

  Serial.begin(9600);

  display.begin();

  display.clearBuffer();

  // Title
  display.setFont(u8g2_font_helvB12_tr);
  display.drawStr(15, 18, "ARDUINO UNO");

  // Subtitle
  display.setFont(u8g2_font_6x10_tr);
  display.drawStr(20, 35, "SPI OLED DISPLAY");

  display.drawHLine(10, 40, 108);

  display.drawStr(15, 55, "SYSTEM ONLINE");

  display.sendBuffer();
}

void loop() {

}
