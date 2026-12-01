// ============================================================
// CAPTURE DES TRAMES DE LA TELECOMMANDE MCZ  (CrowPanel Advance 7" + CC1101)
//
// Ce programme ECOUTE SEULEMENT : il n'emet jamais rien.
// Il sert a (1) trouver la frequence, (2) enregistrer les impulsions radio de VOTRE
// telecommande, (3) lire l'adresse et l'etat contenus dans la trame.
//
// Utilisation (moniteur serie 115200 bauds, "Nouvelle ligne" activee) :
//   SCAN    : balaye 433,0 a 435,0 MHz ; appuyez sur une touche de la telecommande
//             en continu, la frequence qui donne le plus fort signal s'affiche.
//   F434.5  : fixe la frequence d'ecoute (434.5 par defaut).
//   S-70    : fixe le seuil de declenchement en dBm (-70 par defaut).
//   (rien)  : ecoute. Chaque appui sur la telecommande produit un bloc "CAPTURE".
//
// Cablage : voir docs/02-cablage.md (broches ci-dessous = celles de la carte).
// ============================================================
#define MCZ_SANS_ADRESSE            // le decodeur accepte n'importe quelle adresse (on ne la connait pas encore)
#include <SPI.h>
#include "../interface_v2/mcz_decode.h"

static SPIClass radio_spi(FSPI);
static const int R_SCK = 5, R_MISO = 4, R_MOSI = 6, R_CSN = 8, R_GDO0 = 2;

static float freq_mhz = 434.5;
static int seuil_rssi = -70;

// ---------- memoire des impulsions ----------
static const int MAX_BORDS = 3000;
static volatile uint16_t durees[MAX_BORDS];
static volatile int nb_bords = 0;
static volatile bool enregistre = false, premier_front = true, niveau_depart = false;
static volatile uint32_t dernier_temps = 0;

static void IRAM_ATTR sur_front() {
  if (!enregistre) return;
  uint32_t t = micros();
  if (premier_front) { premier_front = false; dernier_temps = t; niveau_depart = digitalRead(R_GDO0); return; }
  uint32_t d = t - dernier_temps; dernier_temps = t;
  if (d > 65535) d = 65535;
  if (nb_bords < MAX_BORDS) durees[nb_bords++] = (uint16_t)d;
}

// ---------- SPI avec le CC1101 ----------
static void attendre_pret() { uint32_t t = millis(); while (digitalRead(R_MISO) == HIGH && millis() - t < 100) {} }
static void cc_cmd(uint8_t c) {
  digitalWrite(R_CSN, LOW); attendre_pret();
  radio_spi.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0)); radio_spi.transfer(c); radio_spi.endTransaction();
  digitalWrite(R_CSN, HIGH);
}
static void cc_reg(uint8_t a, uint8_t v) {
  digitalWrite(R_CSN, LOW); attendre_pret();
  radio_spi.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0)); radio_spi.transfer(a); radio_spi.transfer(v); radio_spi.endTransaction();
  digitalWrite(R_CSN, HIGH);
}
static uint8_t cc_etat(uint8_t reg) {
  digitalWrite(R_CSN, LOW); attendre_pret();
  radio_spi.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  radio_spi.transfer(reg | 0xC0); uint8_t v = radio_spi.transfer(0);
  radio_spi.endTransaction(); digitalWrite(R_CSN, HIGH);
  return v;
}
static int lire_rssi() {
  uint8_t b = cc_etat(0x34);
  return (b >= 128) ? ((int)b - 256) / 2 - 74 : (int)b / 2 - 74;
}
static void regler_frequence(float mhz) {
  uint32_t mot = (uint32_t)(mhz * 65536.0 / 26.0 + 0.5);
  cc_reg(0x0D, (mot >> 16) & 0xFF); cc_reg(0x0E, (mot >> 8) & 0xFF); cc_reg(0x0F, mot & 0xFF);
}
static void config_reception() {
  cc_cmd(0x36);                 // IDLE
  regler_frequence(freq_mhz);
  cc_reg(0x10, 0x58);           // MDMCFG4 : largeur de bande de reception
  cc_reg(0x11, 0x22);           // MDMCFG3 : debit
  cc_reg(0x12, 0x30);           // MDMCFG2 : OOK (tout ou rien)
  cc_reg(0x08, 0x32);           // PKTCTRL0 : mode serie asynchrone (signal brut sur GDO0)
  cc_reg(0x02, 0x0D);           // IOCFG0 : GDO0 = donnees recues
  cc_reg(0x22, 0x10);           // FREND0
  cc_reg(0x18, 0x14);           // MCSM0
  pinMode(R_GDO0, INPUT);
  cc_cmd(0x34);                 // RX
  delay(10);
}
static bool radio_init() {
  pinMode(R_CSN, OUTPUT); digitalWrite(R_CSN, HIGH); pinMode(R_GDO0, INPUT);
  radio_spi.begin(R_SCK, R_MISO, R_MOSI, -1);
  digitalWrite(R_CSN, LOW); delayMicroseconds(10); digitalWrite(R_CSN, HIGH); delayMicroseconds(60);
  cc_cmd(0x30); delay(5);       // reset
  uint8_t part = cc_etat(0x30), ver = cc_etat(0x31);
  Serial.printf("CC1101 : partnum 0x%02X, version 0x%02X -> %s\n", part, ver, (ver == 0x14 || ver == 0x04 || ver == 0x17) ? "OK" : "PAS DE REPONSE : verifiez le cablage");
  return ver == 0x14 || ver == 0x04 || ver == 0x17;
}

// ---------- affichage d'une capture (format lu par analyse/dec.py) ----------
static void afficher_capture(int n) {
  Serial.println("================ CAPTURE ================");
  Serial.printf("Nombre de changements : %d\n", n);
  uint32_t somme = 0; for (int i = 0; i < n; i++) somme += durees[i];
  Serial.printf("Duree totale (ms)     : %u\n", (unsigned)(somme / 1000));
  Serial.println("--- Histogramme (duree en us : nombre) ---");
  static uint16_t h[200]; memset(h, 0, sizeof h);
  for (int i = 0; i < n; i++) { int c = durees[i] / 20; if (c < 200) h[c]++; }
  for (int c = 0; c < 200; c++) if (h[c] >= 3) Serial.printf("%d-%d : %d\n", c * 20, c * 20 + 19, h[c]);
  Serial.println("--- Premieres impulsions (H=haut, B=bas, en us) ---");
  bool niv = niveau_depart; int k = 0;
  for (int i = 0; i < n; i++) {
    Serial.printf("%c%u ", niv ? 'H' : 'B', (unsigned)durees[i]); niv = !niv;
    if (++k == 16) { Serial.println(); k = 0; }
  }
  if (k) Serial.println();
}

static void decoder_et_afficher(int n) {
  TrameMCZ t;
  if (mcz_decoder(durees, n, t)) {
    Serial.println("--- Decodage : trame valide ---");
    for (int i = 0; i < t.nbMots; i++) Serial.printf("bloc %d : %s%s\n", i + 1, t.mots[i], i < 3 ? "   <- adresse (identique a chaque appui)" : "");
    Serial.printf("ADRESSE A COPIER DANS mcz_decode.h :\n  MCZ_M1 = \"%s\"\n  MCZ_M2 = \"%s\"\n  MCZ_M3 = \"%s\"\n", t.mots[0], t.mots[1], t.mots[2]);
    Serial.printf("etat lu : mode=%s flamme=%d ventilo1=%d ventilo2=%d ventilo3=%d (%s)\n",
                  t.mode[0] ? t.mode : "arret", t.flamme, t.fan1, t.fan2, t.fan3, t.complet ? "trame complete" : "bloc 7 coupe");
  } else {
    Serial.println("--- Decodage : aucune trame valide (signal trop faible, parasite, ou autre type de telecommande) ---");
  }
}

static void balayage() {
  Serial.println("SCAN : appuyez sur une touche de la telecommande, en continu, pendant tout le balayage...");
  float meilleur = 0; int rmax = -200;
  for (float f = 433.0; f <= 435.001; f += 0.05) {
    freq_mhz = f; config_reception();
    int pic = -200; uint32_t t0 = millis();
    while (millis() - t0 < 600) { int r = lire_rssi(); if (r > pic) pic = r; }
    Serial.printf("%.2f MHz : %d dBm %s\n", f, pic, pic > -80 ? "<<<" : "");
    if (pic > rmax) { rmax = pic; meilleur = f; }
  }
  Serial.printf("Meilleure frequence : %.2f MHz (%d dBm). Fixez-la avec F%.2f si elle differe de 434.5.\n", meilleur, rmax, meilleur);
  freq_mhz = 434.5; config_reception();
}

static void lire_commande() {
  static char buf[16]; static int n = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      buf[n] = 0;
      if (!strcasecmp(buf, "SCAN")) balayage();
      else if (buf[0] == 'F' || buf[0] == 'f') { freq_mhz = atof(buf + 1); config_reception(); Serial.printf("Frequence : %.3f MHz\n", freq_mhz); }
      else if (buf[0] == 'S' || buf[0] == 's') { seuil_rssi = atoi(buf + 1); Serial.printf("Seuil : %d dBm\n", seuil_rssi); }
      n = 0;
    } else if (n < 15) buf[n++] = c;
  }
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("\n=== Capture des trames MCZ : ecoute seule, aucune emission ===");
  if (!radio_init()) return;
  config_reception();
  attachInterrupt(digitalPinToInterrupt(R_GDO0), sur_front, CHANGE);
  Serial.printf("Ecoute a %.2f MHz, seuil %d dBm. Appuyez sur une touche de la telecommande.\n", freq_mhz, seuil_rssi);
}

void loop() {
  lire_commande();
  if (lire_rssi() > seuil_rssi) {                 // un signal : on enregistre pendant 900 ms (une emission dure ~410 ms)
    nb_bords = 0; premier_front = true; enregistre = true;
    delay(900);
    enregistre = false;
    int n = nb_bords;
    if (n >= 200) {                               // moins : simple parasite
      afficher_capture(n);
      decoder_et_afficher(n);
      Serial.println();
    }
    while (lire_rssi() > seuil_rssi) delay(50);   // on attend la fin du signal
    delay(300);
  }
}
