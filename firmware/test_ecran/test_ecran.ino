// Test d'ecran v2 : CrowPanel Advance 7" (ESP32-S3)
// But : allumer le retroeclairage, afficher des couleurs et un texte,
// et montrer les coordonnees du doigt. Rien d'autre (pas de radio, pas de Wi-Fi).
#include <Arduino.h>
#include <Wire.h>
#include "ecran_lovyan.h"

LGFX gfx;

// Le petit microcontroleur de la carte (adresse 0x30) gere le retroeclairage.
// 0 = lumiere maxi ... 244 = mini, 245 = eteint.
static void stc8(uint8_t valeur) {
  Wire.beginTransmission(0x30);
  Wire.write(valeur);
  uint8_t err = Wire.endTransmission();
  Serial.printf("STC8 <- %u : %s (code %u)\n", valeur, err == 0 ? "ok" : "ERREUR", err);
}

static bool repond(uint8_t adresse) {
  Wire.beginTransmission(adresse);
  return Wire.endTransmission() == 0;
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== Test ecran CrowPanel 7 pouces ===");

  Wire.begin(15, 16);  // SDA=15, SCL=16 (partages : tactile, horloge, STC8)
  delay(50);

  Serial.printf("I2C 0x30 (STC8, retroeclairage) : %s\n", repond(0x30) ? "present" : "ABSENT");
  Serial.printf("I2C 0x5D (tactile GT911)        : %s\n", repond(0x5D) ? "present" : "ABSENT");
  Serial.printf("I2C 0x51 (horloge PCF8563)      : %s\n", repond(0x51) ? "present" : "ABSENT");

  stc8(0);  // lumiere maxi

  Serial.println("Init ecran...");
  gfx.init();
  Serial.printf("Ecran : %d x %d\n", gfx.width(), gfx.height());

  // Bandes de couleur : rouge, vert, bleu, blanc
  int w = gfx.width(), h = gfx.height();
  gfx.fillRect(0,        0, w / 4, h, TFT_RED);
  gfx.fillRect(w / 4,    0, w / 4, h, TFT_GREEN);
  gfx.fillRect(w / 2,    0, w / 4, h, TFT_BLUE);
  gfx.fillRect(3 * w / 4, 0, w / 4, h, TFT_WHITE);

  gfx.fillRect(100, 150, 600, 180, TFT_BLACK);
  gfx.setTextColor(TFT_WHITE, TFT_BLACK);
  gfx.setTextSize(4);
  gfx.setCursor(130, 180);
  gfx.print("Poele MCZ v2");
  gfx.setTextSize(3);
  gfx.setCursor(130, 250);
  gfx.print("Ecran OK - touchez l'ecran");
  Serial.println("Affichage termine.");
}

void loop() {
  uint16_t x, y;
  if (gfx.getTouch(&x, &y)) {
    Serial.printf("Touche : x=%u y=%u\n", x, y);
    gfx.fillCircle(x, y, 8, TFT_YELLOW);
  }
  delay(10);
}
