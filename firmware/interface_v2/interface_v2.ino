// Interface v2 : telecommande du poele MCZ (CrowPanel 7", ESP32-S3)
// Etape : l'ecran seul avec des valeurs SIMULEES. Pas de radio, pas de Wi-Fi.
// Chaque action est ecrite sur le port serie ("ORDRE ...").
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <time.h>
#include <LittleFS.h>
#include <ArduinoOTA.h>
#include <esp_http_server.h>
#include <esp_task_wdt.h>
#include <lwip/sockets.h>
#define CPT 240   // points maximum d'une courbe de temperature
struct CSerie { float p[CPT], e[CPT], c[CPT]; uint16_t np[CPT], ne[CPT], nc[CPT]; int n; uint32_t t0; int dur; };
// 1 : pilote d'ecran d'Espressif avec tampon intermediaire (anti-scintillement) ; 0 : ancien pilote LovyanGFX
#define PILOTE_ESP_LCD 1
#if PILOTE_ESP_LCD
#include <esp_lcd_panel_rgb.h>
#include <esp_lcd_panel_ops.h>
#endif
#include "secrets.h"
#ifndef METEO_URL
#define METEO_URL ""   // adresse de l'API meteo (voir secrets.example.h) ; vide = pas de meteo
#endif
#include "mcz_decode.h"     // calcul des trames du poele (repris tel quel de la v1)
#include "mcz_emission.h"
#include "mcz_autotest.h"
// SECURITE : tant que EMISSION_AUTORISEE n'est pas mis a true dans secrets.h, rien n'est emis vers le poele
#ifndef EMISSION_AUTORISEE
#define EMISSION_AUTORISEE false
#endif
// L'emission exige aussi l'autotest au demarrage (12/12) : des tables fausses ne partent jamais vers le poele
static bool g_autotest_ok = false;
#define EMISSION_OK (EMISSION_AUTORISEE && g_autotest_ok)
#include "page_web.h"   // pages du telephone, compressees (genere par outils/web_vers_h.py)
#include <lvgl.h>
#include "ecran_lovyan.h"
#include "icones.h"

LV_FONT_DECLARE(f_txt14) LV_FONT_DECLARE(f_txt16) LV_FONT_DECLARE(f_txt18)
LV_FONT_DECLARE(f_txt22) LV_FONT_DECLARE(f_txt28)
LV_FONT_DECLARE(f_num100) LV_FONT_DECLARE(f_num64) LV_FONT_DECLARE(f_num40)
LV_FONT_DECLARE(f_ico18) LV_FONT_DECLARE(f_ico24) LV_FONT_DECLARE(f_ico36) LV_FONT_DECLARE(f_ico56)

struct Ic { const char *g; uint32_t c; };
struct WCmd { char type[10]; char val[64]; uint32_t seq; char qui[14]; };
// programme horaire (ici a cause des prototypes Arduino). flamme : MAN seulement (1 a 5). vent : 0 a 5, 6 = auto, 7 = ne pas toucher
struct Prog { char nom[14]; uint8_t h1, m1, h2, m2, jours, mode, cons2; bool actif; uint8_t flamme; uint8_t vent[3]; };
struct ProgV1 { char nom[14]; uint8_t h1, m1, h2, m2, jours, mode, cons2; bool actif; };   // ancien format de sauvegarde   // ordre recu du telephone (ici a cause des prototypes Arduino)

LGFX gfx;

// ---------- etat simule ----------
struct Etat {
  bool marche = true;
  int mode = 1;               // 0 MAN, 1 AUTO, 2 ECO
  int flamme = 3;             // 1..5
  int vent[3] = {3, 2, 4};    // 0..5
  bool vauto[3] = {false, true, false};
  int consigne2 = 42;         // consigne en demi-degres (21.0)
  float temperature = 20.4f;
  float exterieur = 8.6f;
  bool noair = false, sleep_ = false;
  int pfl = 3; int sleep_h = 23, sleep_m = 30;
} E;

// Sonde de temperature de la piece. Pas encore cablee : aucune mesure, donc rien n'est affiche (jamais de chiffre fictif).
// Quand elle existera, elle met sonde_ok a true, sonde_temp a la mesure et sonde_quand a millis().
// Une mesure de plus de 10 min est consideree perdue : l'ecran affiche "--.-" et le thermostat n'envoie plus rien.
static float sonde_brut = 0;   // mesure de la sonde avant la correction des Reglages
static bool sonde_ok = false; static float sonde_temp = 0, sonde_hum = 0; static uint32_t sonde_quand = 0;   // sonde_hum : humidite de la piece (meme sonde)
static bool sonde_valide() { return sonde_ok && millis() - sonde_quand < 600000UL; }
// evenements de la sonde, poses par la tache de lecture et inscrits au journal par la boucle principale
// 0 rien, 1 sonde muette puis relancee (g_dht_niv : niveau de la ligne), 2 sonde revenue apres g_dht_n echecs
static volatile uint8_t g_dht_evt = 0, g_dht_niv = 0; static volatile int g_dht_n = 0;

// ---------- affichage / tactile ----------
static const int LARGEUR = 800, HAUTEUR = 480, LIGNES_TAMPON = 20;   // 30 avant : la place liberee en memoire interne sert au tampon de l'ecran (20 lignes au lieu de 10)
static lv_disp_draw_buf_t tampon;
static lv_disp_drv_t pilote;
static lv_indev_drv_t pilote_tactile;

static void stc8(uint8_t v) { Wire.beginTransmission(0x30); Wire.write(v); Wire.endTransmission(); }
static uint8_t rtc_bcd2d(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
static uint8_t rtc_d2bcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static bool rtc_lire(struct tm &t) {
  Wire.beginTransmission(0x51); Wire.write((uint8_t)0x02); if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(0x51, 7) != 7) return false;
  uint8_t r[7]; for (int i = 0; i < 7; i++) r[i] = Wire.read();
  if (r[0] & 0x80) return false;   // pile faible ou horloge jamais reglee
  t.tm_sec = rtc_bcd2d(r[0] & 0x7F); t.tm_min = rtc_bcd2d(r[1] & 0x7F); t.tm_hour = rtc_bcd2d(r[2] & 0x3F);
  t.tm_mday = rtc_bcd2d(r[3] & 0x3F); t.tm_wday = r[4] & 0x07; t.tm_mon = rtc_bcd2d(r[5] & 0x1F) - 1;
  t.tm_year = rtc_bcd2d(r[6]) + 100; t.tm_isdst = -1;
  return t.tm_mon >= 0 && t.tm_mon < 12 && t.tm_mday >= 1 && t.tm_mday <= 31;
}
static void rtc_ecrire(const struct tm &t) {
  uint8_t r[7] = { rtc_d2bcd(t.tm_sec), rtc_d2bcd(t.tm_min), rtc_d2bcd(t.tm_hour), rtc_d2bcd(t.tm_mday),
                   (uint8_t)t.tm_wday, rtc_d2bcd(t.tm_mon + 1), rtc_d2bcd(t.tm_year % 100) };
  Wire.beginTransmission(0x51); Wire.write((uint8_t)0x02); for (int i = 0; i < 7; i++) Wire.write(r[i]); Wire.endTransmission();
}

static uint32_t g_dernier_contact = 0;
static bool g_noir = false, g_avale = false;   // ecran eteint ; toucher de reveil a ignorer
static bool tactile_filtre(bool appui);
#if PILOTE_ESP_LCD
// ---------- ecran : pilote d'Espressif, avec tampon intermediaire en memoire interne ----------
// L'image reste en memoire externe (PSRAM), mais l'ecran la lit par morceaux de 10 lignes copies en
// memoire interne : il ne depend plus de la PSRAM a chaque instant, ce qui evite les scintillements.
// Memes broches et memes reglages de signal que l'ancien pilote (ecran_lovyan.h).
static esp_lcd_panel_handle_t panneau = nullptr;
static bool IRAM_ATTR ecran_fin_image(esp_lcd_panel_handle_t p, const esp_lcd_rgb_panel_event_data_t *, void *) {
  esp_lcd_rgb_panel_restart(p);   // ne fait que lever un drapeau : le pilote repart au debut de l'image suivante
  return false;
}
static bool ecran_init() {
  esp_lcd_rgb_panel_config_t pc; memset(&pc, 0, sizeof pc);
  pc.clk_src = LCD_CLK_SRC_DEFAULT;
  pc.timings.pclk_hz = 20000000;   // 16 MHz essaye : pire (image decalee en permanence), on garde 20
  pc.timings.h_res = 800; pc.timings.v_res = 480;
  pc.timings.hsync_pulse_width = 4; pc.timings.hsync_back_porch = 8; pc.timings.hsync_front_porch = 8;
  pc.timings.vsync_pulse_width = 4; pc.timings.vsync_back_porch = 8; pc.timings.vsync_front_porch = 8;
  pc.timings.flags.hsync_idle_low = 1; pc.timings.flags.vsync_idle_low = 1; pc.timings.flags.pclk_idle_high = 1; pc.timings.flags.pclk_active_neg = 1;
  pc.data_width = 16; pc.bits_per_pixel = 16; pc.num_fbs = 1;
  pc.bounce_buffer_size_px = 800 * 20;   // 10 lignes avant : plus de reserve quand la memoire externe est occupee
  pc.sram_trans_align = 4; pc.psram_trans_align = 64;
  pc.hsync_gpio_num = 40; pc.vsync_gpio_num = 41; pc.de_gpio_num = 42; pc.pclk_gpio_num = 39; pc.disp_gpio_num = -1;
  static const int d[16] = {21, 47, 48, 45, 38, 9, 10, 11, 12, 13, 14, 7, 17, 18, 3, 46};   // B0-B4, G0-G5, R0-R4
  for (int i = 0; i < 16; i++) pc.data_gpio_nums[i] = d[i];
  pc.flags.fb_in_psram = 1;
  if (esp_lcd_new_rgb_panel(&pc, &panneau) != ESP_OK) return false;
  // Si la memoire externe tarde un instant, l'ecran perd sa place dans l'image et reste decale (menu en haut).
  // Comme l'option d'Espressif "LCD_RGB_RESTART_IN_VSYNC" : a chaque fin d'image, la lecture repart du debut.
  // Un decalage ne peut donc plus durer qu'une seule image (1/40 s).
  { esp_lcd_rgb_panel_event_callbacks_t cb; memset(&cb, 0, sizeof cb); cb.on_vsync = ecran_fin_image;
    esp_lcd_rgb_panel_register_event_callbacks(panneau, &cb, nullptr); }
  esp_lcd_panel_reset(panneau);
  return esp_lcd_panel_init(panneau) == ESP_OK;
}
static void envoyer_ecran(lv_disp_drv_t *drv, const lv_area_t *zone, lv_color_t *px) {
  // par tranches de 4 lignes : une longue copie d'un seul bloc occupe la memoire externe et l'ecran attend ses donnees
  int w = zone->x2 - zone->x1 + 1;
  for (int y = zone->y1; y <= zone->y2; y += 4) {
    int y2 = y + 4 > zone->y2 + 1 ? zone->y2 + 1 : y + 4;
    esp_lcd_panel_draw_bitmap(panneau, zone->x1, y, zone->x2 + 1, y2, px + (size_t)(y - zone->y1) * w);
    esp_rom_delay_us(50);
  }
  lv_disp_flush_ready(drv);
}
// tactile GT911 (adresse 0x5D sur le bus I2C de la carte), lu directement
static bool gt_lire(uint16_t reg, uint8_t *b, int n) {
  Wire.beginTransmission(0x5D); Wire.write(reg >> 8); Wire.write(reg & 0xFF);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom(0x5D, n) != n) return false;
  for (int i = 0; i < n; i++) b[i] = Wire.read();
  return true;
}
static void lire_tactile(lv_indev_drv_t *, lv_indev_data_t *d) {
  static bool appui = false; static uint16_t lx = 0, ly = 0;
  uint8_t st;
  if (gt_lire(0x814E, &st, 1) && (st & 0x80)) {   // nouvelle mesure disponible
    int nb = st & 0x0F; uint8_t p[4];
    if (nb > 0 && nb <= 5 && gt_lire(0x8150, p, 4)) {
      lx = p[0] | (p[1] << 8); ly = p[2] | (p[3] << 8);
      if (lx > 799) lx = 799; if (ly > 479) ly = 479;
      appui = true;
    } else appui = false;
    Wire.beginTransmission(0x5D); Wire.write(0x81); Wire.write(0x4E); Wire.write(0); Wire.endTransmission();   // mesure lue
  }
  if (appui) g_dernier_contact = millis();
  if (tactile_filtre(appui)) { d->state = LV_INDEV_STATE_PR; d->point.x = lx; d->point.y = ly; }
  else d->state = LV_INDEV_STATE_REL;
}
#else
static void envoyer_ecran(lv_disp_drv_t *drv, const lv_area_t *zone, lv_color_t *px) {
  uint32_t w = zone->x2 - zone->x1 + 1, h = zone->y2 - zone->y1 + 1;
  if (gfx.getStartCount() > 0) gfx.endWrite();
  gfx.pushImage(zone->x1, zone->y1, w, h, (lgfx::rgb565_t *)&px->full);
  lv_disp_flush_ready(drv);
}
static void lire_tactile(lv_indev_drv_t *, lv_indev_data_t *d) {
  uint16_t x, y;
  if (gfx.getTouch(&x, &y)) { d->state = LV_INDEV_STATE_PR; d->point.x = x; d->point.y = y; g_dernier_contact = millis(); }
  else d->state = LV_INDEV_STATE_REL;
}
#endif

// ---------- couleurs ----------
#define C(h) lv_color_hex(h)
static const lv_color_t SF = C(0x121212), LN = C(0x262626), MU = C(0x8a8a8a), TR = C(0x242424),
                        SOFT = C(0xcfcfcf), OR = C(0xffb000), VERT = C(0x3ddc97), BL = C(0xffffff);

static void ordre(const char *t) { Serial.printf("ORDRE %s\n", t); }

// ---------- reglages (luminosite, veille, bip) ----------
struct Reglages { int lumi = 80; int veille_min = 2; bool nuit_auto = false; int nuit_h1 = 22, nuit_m1 = 0, nuit_h2 = 7, nuit_m2 = 0; int nuit_lumi = 20; bool bip = true; bool noir_nuit = false, noir_jour = false; int reveil_s = 30; int corr = 0; };   // corr : correction de la sonde en dixiemes de degre (-50 a +50)
static Reglages R;
static int g_pct_actuel = 80, g_page = 0;
static void appliquer_lumi(int pct) { pct = pct < 0 ? 0 : pct > 100 ? 100 : pct; g_pct_actuel = pct; int b = (100 - pct) * 240 / 100; stc8((uint8_t)b); }
// ecran eteint : le premier toucher rallume seulement l'ecran, il ne declenche aucun bouton
static bool tactile_filtre(bool appui) {
  if (!appui) { g_avale = false; return false; }
  if (g_noir) { g_noir = false; g_avale = true; appliquer_lumi(g_pct_actuel); }
  return !g_avale;
}
static bool en_nuit(int hh, int mm) {
  int n = hh * 60 + mm, a = R.nuit_h1 * 60 + R.nuit_m1, b = R.nuit_h2 * 60 + R.nuit_m2;
  if (a == b) return false;
  if (a < b) return n >= a && n < b;
  return n >= a || n < b;   // plage qui traverse minuit
}
static void bip() { if (!R.bip) return; stc8(246); delay(25); stc8(247); appliquer_lumi(g_pct_actuel); }
static void retour_tactile(struct _lv_indev_drv_t *, uint8_t code) { if (code == LV_EVENT_CLICKED) bip(); }


// ---------- journal du poele (garde dans la memoire de la carte) ----------
struct Evt { uint32_t t; uint8_t ic; char txt[44]; char qui[14]; };
struct EvtV1 { uint32_t t; uint8_t ic; char txt[44]; };
static const char *g_qui = "Écran";   // qui est a l'origine de l'evenement journalise
static const int JMAX = 200;
static Evt JR[JMAX];
static int jnb = 0;            // nombre d'evenements ; JR[0] est le plus ancien
static uint32_t diag_boots = 0, diag_prev_mini = 0, diag_ecrit = 0;   // diagnostic
static uint32_t jsale = 0;     // heure du dernier evenement non sauve (0 = rien a sauver)
static portMUX_TYPE jmux = portMUX_INITIALIZER_UNLOCKED;   // protege le journal : l'ecran l'ecrit, la page web le lit
static bool jvu = false;      // la liste affichee n'est plus a jour
static void journal_sauve() {
  File f = LittleFS.open("/journal.bin", "w"); if (!f) return;
  uint32_t m = 0x4A524E32; f.write((uint8_t *)&m, 4); f.write((uint8_t *)&jnb, 4);
  f.write((uint8_t *)JR, jnb * sizeof(Evt)); f.close();
}
static void journal_charge() {
  if (!LittleFS.begin(true)) return;
  File f = LittleFS.open("/journal.bin", "r"); if (!f) return;
  uint32_t m = 0; int n = 0; f.read((uint8_t *)&m, 4); f.read((uint8_t *)&n, 4);
  if (m == 0x4A524E32 && n > 0 && n <= JMAX) { f.read((uint8_t *)JR, n * sizeof(Evt)); jnb = n; }
  else if (m == 0x4A524E31 && n > 0 && n <= JMAX) {   // ancien format, sans l'origine
    for (int i = 0; i < n; i++) { EvtV1 o; if (f.read((uint8_t *)&o, sizeof o) != sizeof o) break; JR[i].t = o.t; JR[i].ic = o.ic; memcpy(JR[i].txt, o.txt, sizeof o.txt); JR[i].qui[0] = 0; jnb = i + 1; }
  }
  f.close();
}
// ic : 0 marche, 1 flamme, 2 ventilos, 3 consigne, 4 sleep/no air, 5 programme, 6 mode
static void journal(uint8_t ic, const char *txt) {
  time_t now = time(nullptr);
  taskENTER_CRITICAL(&jmux);
  if (jnb == JMAX) { memmove(JR, JR + 1, (JMAX - 1) * sizeof(Evt)); jnb = JMAX - 1; }
  JR[jnb].t = now > 1700000000 ? (uint32_t)now : 0; JR[jnb].ic = ic;
  strlcpy(JR[jnb].txt, txt, sizeof JR[jnb].txt); strlcpy(JR[jnb].qui, g_qui, sizeof JR[jnb].qui); jnb++; jvu = true;
  taskEXIT_CRITICAL(&jmux);
  jsale = millis() | 1;   // ecriture flash differee : elle fait scintiller l'ecran
}
// filtre de l'historique : 0 principal (marche, mode, sleep/no air), 1 reglages (flamme, ventilos, consigne), 2 auto/radio (programmes, divers), 3 tout
static bool jgroupe_ok(uint8_t ic, int g) {
  if (g >= 3) return true;
  int k = (ic == 0 || ic == 6 || ic == 4) ? 0 : (ic >= 1 && ic <= 3) ? 1 : 2;
  return k == g;
}
static void journalf(uint8_t ic, const char *fmt, int a, int b = 0) {
  char t[44]; snprintf(t, sizeof t, fmt, a, b); journal(ic, t);
}

// ---------- petits outils de construction ----------
static lv_obj_t *tuile(lv_obj_t *p, int x, int y, int w, int h) {
  lv_obj_t *c = lv_obj_create(p);
  lv_obj_set_pos(c, x, y); lv_obj_set_size(c, w, h);
  lv_obj_set_style_bg_color(c, SF, 0); lv_obj_set_style_border_color(c, LN, 0);
  lv_obj_set_style_border_width(c, 1, 0); lv_obj_set_style_radius(c, 18, 0);
  lv_obj_set_style_pad_all(c, 0, 0); lv_obj_set_style_shadow_width(c, 0, 0);
  lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
  return c;
}
static lv_obj_t *txt(lv_obj_t *p, const char *t, const lv_font_t *f, lv_color_t col, int x, int y) {
  lv_obj_t *l = lv_label_create(p);
  lv_label_set_text(l, t); lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, col, 0); lv_obj_set_pos(l, x, y);
  return l;
}
static lv_obj_t *txt_c(lv_obj_t *p, const char *t, const lv_font_t *f, lv_color_t col, int x, int y, int w) {
  lv_obj_t *l = txt(p, t, f, col, x, y);
  lv_obj_set_width(l, w); lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  return l;
}
static void style_slider(lv_obj_t *s, bool actif = true) {
  lv_obj_set_style_bg_color(s, TR, LV_PART_MAIN); lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(s, actif ? OR : MU, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(s, BL, LV_PART_KNOB);
  lv_obj_set_style_pad_all(s, 4, LV_PART_KNOB);
  lv_obj_set_style_radius(s, 20, LV_PART_MAIN); lv_obj_set_style_radius(s, 20, LV_PART_INDICATOR);
}

// ---------- elements a rafraichir ----------
static lv_obj_t *lb_heure[5], *lb_temp[2], *lb_cons[3], *lb_ext[3], *lb_flnum, *lb_vv[3];
static lv_obj_t *sl_cons, *sl_vent[3], *pill_auto[3], *barre[5], *mat_mode, *sw_noair, *sw_sleep;
static void ouvrir_hist(lv_event_t *);
static void remplir_hist();
static void ouvrir_courbe(lv_event_t *);
static lv_obj_t *bouton_courbe(lv_obj_t *p, int x, int y) {
  lv_obj_t *b = tuile(p, x, y, 96, 34); lv_obj_set_style_radius(b, 17, 0);
  lv_obj_add_event_cb(b, ouvrir_courbe, LV_EVENT_CLICKED, NULL);
  lv_obj_t *l = lv_label_create(b); lv_label_set_text(l, "Courbe"); lv_obj_set_style_text_font(l, &f_txt16, 0);
  lv_obj_set_style_text_color(l, OR, 0); lv_obj_center(l);
  return b;
}
static void ouvrir_sleep(lv_event_t *);
static void ouvrir_veille(lv_event_t *);
static void ouvrir_noir(lv_event_t *);
static void ouvrir_avance(lv_event_t *);
static lv_color_t ACC = lv_color_hex(0xffb000);
static lv_obj_t *tile_cons, *acc_cons[3], *lb_fl_info, *lb_vent_info, *lb_sleep_val, *lb_sleep_sub;
static lv_obj_t *acc_pill, *acc_pill_lbl, *acc_fl_ico, *acc_flbar[5], *acc_hum_lbl;
static lv_obj_t *acc_hr_t[5], *acc_hr_i[5], *acc_hr_v[5], *acc_hr_p[5], *acc_hr_u[5];
static lv_obj_t *btn_power, *lb_power, *lb_etat_acc, *nav_btn[5], *lb_aff_flamme;


static void st(lv_obj_t *l, const char *t) { if (strcmp(lv_label_get_text(l), t)) lv_label_set_text(l, t); }
static void bgc(lv_obj_t *o, lv_color_t c, lv_style_selector_t sel = 0) { if (lv_obj_get_style_bg_color(o, sel).full != c.full) lv_obj_set_style_bg_color(o, c, sel); }
static void txc(lv_obj_t *o, lv_color_t c, lv_style_selector_t sel = 0) { if (lv_obj_get_style_text_color(o, sel).full != c.full) lv_obj_set_style_text_color(o, c, sel); }
static void sx(lv_obj_t *o, int x) { if (lv_obj_get_x(o) != x) lv_obj_set_x(o, x); }
static void vis(lv_obj_t *o, bool v) { bool h = lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN); if (v && h) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN); else if (!v && !h) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }

static void rafraichir() {
  marquer_sale();
  char t[48];
  bool man = (E.mode == 0), noair = E.noair;
  ACC = man ? C(0xc4533f) : E.mode == 2 ? C(0x3ddc97) : C(0xffb000);
  lv_color_t SUR = man ? C(0xffffff) : C(0x000000);       // texte posé sur la couleur d'accent
  snprintf(t, sizeof t, "%d°", E.consigne2 / 2);
  for (int i = 0; i < 3; i++) if (lb_cons[i]) st(lb_cons[i], t);
  txc(lb_cons[1], ACC, 0);
  vis(acc_cons[0], !man);
  vis(tile_cons, !man);
  lv_slider_set_value(sl_cons, E.consigne2 / 2, LV_ANIM_OFF);
  bgc(sl_cons, ACC, LV_PART_INDICATOR);
  // flamme : reglable en MAN seulement
  bool flamme_libre = man && !noair;
  lv_color_t fc = flamme_libre ? ACC : lv_color_mix(ACC, C(0x141414), 110);
  snprintf(t, sizeof t, "%d", E.flamme); st(lb_flnum, t);
  txc(lb_flnum, fc, 0);
  for (int i = 0; i < 5; i++) {
    bgc(barre[i], i < E.flamme ? fc : TR, 0);
    if (flamme_libre) lv_obj_add_flag(barre[i], LV_OBJ_FLAG_CLICKABLE); else lv_obj_clear_flag(barre[i], LV_OBJ_FLAG_CLICKABLE);
  }
  st(lb_fl_info, noair ? "NO AIR" : man ? "" : "automatique");
  // ventilateurs : grises des l'activation de NO AIR
  st(lb_vent_info, noair ? "NO AIR : coupés" : "");
  for (int i = 0; i < 3; i++) {
    bool a = E.vauto[i] && !noair;
    snprintf(t, sizeof t, noair ? "0" : (E.vauto[i] ? "A" : "%d"), E.vent[i]); st(lb_vv[i], t);
    txc(lb_vv[i], noair ? MU : BL, 0);
    lv_slider_set_value(sl_vent[i], noair ? 0 : E.vent[i], LV_ANIM_OFF);
    { static int ls[3] = {-1, -1, -1}; int k = (!a && !noair) ? 1 : 0; if (ls[i] != k) { ls[i] = k; style_slider(sl_vent[i], k); } }
    bgc(sl_vent[i], (a || noair) ? MU : ACC, LV_PART_INDICATOR);
    // en auto : plus de curseur ni de remplissage, piste grisee (le niveau manuel est garde pour le retour)
    lv_obj_set_style_bg_opa(sl_vent[i], a ? LV_OPA_TRANSP : LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(sl_vent[i], a ? LV_OPA_TRANSP : LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_bg_color(sl_vent[i], a ? lv_color_mix(MU, TR, 60) : TR, LV_PART_MAIN);
    if (noair) { lv_obj_add_state(sl_vent[i], LV_STATE_DISABLED); lv_obj_add_state(pill_auto[i], LV_STATE_DISABLED); }
    else { lv_obj_clear_state(sl_vent[i], LV_STATE_DISABLED); lv_obj_clear_state(pill_auto[i], LV_STATE_DISABLED); }
    bgc(pill_auto[i], a ? ACC : SF, 0);
    txc(lv_obj_get_child(pill_auto[i], 0), a ? SUR : MU, 0);
  }
  bgc(mat_mode, ACC, LV_PART_ITEMS | LV_STATE_CHECKED);
  txc(mat_mode, SUR, LV_PART_ITEMS | LV_STATE_CHECKED);
  for (int i = 0; i < 3; i++) { bool c = lv_btnmatrix_has_btn_ctrl(mat_mode, i, LV_BTNMATRIX_CTRL_CHECKED); if (i == E.mode && !c) lv_btnmatrix_set_btn_ctrl(mat_mode, i, LV_BTNMATRIX_CTRL_CHECKED); else if (i != E.mode && c) lv_btnmatrix_clear_btn_ctrl(mat_mode, i, LV_BTNMATRIX_CTRL_CHECKED); }
  bgc(btn_power, E.marche ? ACC : SF, 0);
  txc(lb_power, E.marche ? SUR : MU, 0);
  bgc(sw_noair, ACC, LV_PART_INDICATOR | LV_STATE_CHECKED);
  if (E.sleep_) { snprintf(t, sizeof t, "%02d:%02d", E.sleep_h, E.sleep_m); st(lb_sleep_val, t);
                  txc(lb_sleep_val, ACC, 0); st(lb_sleep_sub, "arrêt prévu"); }
  else { st(lb_sleep_val, "--:--"); txc(lb_sleep_val, MU, 0); st(lb_sleep_sub, "heure d'arrêt"); }
  static const char *NM[] = {"MAN", "AUTO", "ECO"};
  snprintf(t, sizeof t, E.marche ? "Poêle allumé  -  %s  -  flamme %d" : "Poêle éteint", NM[E.mode], E.flamme);
  st(lb_etat_acc, t);
  txc(lb_etat_acc, E.marche ? VERT : MU, 0);
  if (E.noair != lv_obj_has_state(sw_noair, LV_STATE_CHECKED)) { if (E.noair) lv_obj_add_state(sw_noair, LV_STATE_CHECKED); else lv_obj_clear_state(sw_noair, LV_STATE_CHECKED); }
  // accueil : pastille de mode + barres de flamme (affichage seul, pas de reglage)
  if (acc_pill) {
    bgc(acc_pill, ACC, 0); st(acc_pill_lbl, NM[E.mode]); txc(acc_pill_lbl, SUR, 0);
    for (int i = 0; i < 5; i++) bgc(acc_flbar[i], i < E.flamme ? fc : TR, 0);
    txc(acc_fl_ico, fc, 0);
  }
}

// ---------- callbacks ----------
static void cb_power(lv_event_t *) { E.marche = !E.marche; ordre(E.marche ? "marche on" : "marche off"); journal(0, E.marche ? "Poêle allumé" : "Poêle éteint"); rafraichir(); }
static void cb_mode(lv_event_t *e) {
  uint32_t i = lv_btnmatrix_get_selected_btn(lv_event_get_target(e));
  if (i > 2) return; if (E.mode != (int)i) { static const char *NMJ[3] = {"Mode MAN", "Mode AUTO", "Mode ECO"}; journal(6, NMJ[i]); }
  E.mode = i; Serial.printf("ORDRE mode %d\n", (int)i); rafraichir();
}
static void cb_cons(lv_event_t *e) {
  E.consigne2 = lv_slider_get_value(lv_event_get_target(e)) * 2;
  if (lv_event_get_code(e) == LV_EVENT_RELEASED) { Serial.printf("CONSIGNE %d\n", E.consigne2 / 2); char t[44]; snprintf(t, sizeof t, "Consigne %d°", E.consigne2 / 2); journal(3, t); }
  rafraichir();
}
static void cb_vent(lv_event_t *e) {
  int n = (int)(intptr_t)lv_event_get_user_data(e);
  E.vent[n] = lv_slider_get_value(lv_event_get_target(e)); E.vauto[n] = false;
  if (lv_event_get_code(e) == LV_EVENT_RELEASED) { Serial.printf("ORDRE vent%d %d\n", n + 1, E.vent[n]); journalf(2, "Ventilateur %d : %d", n + 1, E.vent[n]); }
  rafraichir();
}
static void cb_auto(lv_event_t *e) {
  int n = (int)(intptr_t)lv_event_get_user_data(e);
  E.vauto[n] = !E.vauto[n]; Serial.printf("ORDRE vent%d auto %d\n", n + 1, E.vauto[n]);
  if (E.vauto[n]) journalf(2, "Ventilateur %d : auto", n + 1); else journalf(2, "Ventilateur %d : %d", n + 1, E.vent[n]);
  rafraichir();
}
static void cb_barre(lv_event_t *e) {
  int nv = (int)(intptr_t)lv_event_get_user_data(e) + 1;
  if (nv != E.flamme) journalf(1, "Flamme %d", nv);
  E.flamme = nv; Serial.printf("ORDRE flamme %d\n", E.flamme); rafraichir();
}
static void cb_sw(lv_event_t *e) {
  bool on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
  E.noair = on;
  if (on) { E.pfl = E.flamme; E.flamme = 1; } else E.flamme = E.pfl;
  ordre(on ? "noair on" : "noair off"); journal(4, on ? "NO AIR activé" : "NO AIR désactivé");
  rafraichir();
}
static void maj_nav(int sel) {
  for (int i = 0; i < 5; i++) {
    lv_color_t c = (i == sel) ? OR : MU;
    for (int k = 0; k < 2; k++) lv_obj_set_style_text_color(lv_obj_get_child(nav_btn[i], k), c, 0);
  }
}
static lv_obj_t *pg[5];
static void cb_nav(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  for (int k = 0; k < 5; k++) { if (k == i) lv_obj_clear_flag(pg[k], LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(pg[k], LV_OBJ_FLAG_HIDDEN); }
  maj_nav(i); g_page = i; g_dernier_contact = millis();
}

// ---------- reseau (tache sur l'autre coeur : l'ecran ne se bloque jamais) ----------
static volatile int net_cmd = 0;            // 1 = scanner, 2 = se connecter
static char net_ssid[40], net_pass[72];
static char mem_ssid[40] = "", mem_pass[72] = "";   // reseau enregistre : on y revient tout seul apres un echec
static const int SCMAX = 24;
static char sc_ssid[SCMAX][34]; static int sc_rssi[SCMAX]; static volatile int sc_n = 0; static volatile bool sc_pret = false;
static volatile int wifi_raison = 0;        // code de la derniere deconnexion (donne par le pilote Wi-Fi)
static volatile int wifi_etat = 0;          // 0 rien, 1 connexion, 2 connecte, 3 echec
static char wifi_nom[40] = "";
static bool http_get(const char *url, String &out);
struct Meteo { volatile bool ok = false; float temp = 0, hum = 0, hpa = 0, d1 = 0, d24 = 0; char prev[24] = ""; uint32_t t = 0; };
static Meteo M;
struct Prev { volatile bool ok = false; uint32_t t = 0; int n = 0; int h[48]; float temp[48]; int pprob[48]; int code[48]; int uv[48];
              float dmax[7], dmin[7]; int dcode[7], dpp[7], dwd[7], djr[7], nd = 0; char lever[8] = "", coucher[8] = ""; volatile int ver = 0; };
struct Air { volatile bool ok = false; uint32_t t = 0; int aqi = 0; float pm25 = 0, pm10 = 0; char lvl[20] = ""; };
static Air AQ;
static Prev P;
static bool jnum_c(const char *p, const char *k, float *o) {
  char cle[24]; snprintf(cle, sizeof cle, "\"%s\":", k); const char *q = strstr(p, cle);
  if (!q) return false; *o = atof(q + strlen(cle)); return true;
}
static void recup_prev() {
  String b; if (!http_get(METEO_URL "?action=forecast", b)) return;
  const char *s = b.c_str(); const char *fin = strstr(s, "\"daily\""); if (!fin) fin = s + b.length();
  int n = 0; const char *p = s; char ob[200]; float v;
  while (n < 48) {
    p = strstr(p, "{\"time\":\""); if (!p || p > fin) break;
    const char *e = strchr(p, '}'); if (!e) break;
    int L = e - p + 1; if (L > 199) L = 199; memcpy(ob, p, L); ob[L] = 0;
    P.h[n] = atoi(p + 9);
    P.temp[n] = jnum_c(ob, "temp", &v) ? v : 0; P.pprob[n] = jnum_c(ob, "pprob", &v) ? (int)v : 0; P.code[n] = jnum_c(ob, "code", &v) ? (int)v : 3;
    P.uv[n] = jnum_c(ob, "uv", &v) ? (int)v : 0;
    n++; p = e;
  }
  const char *d = fin; int k = 0;
  while (k < 7) {
    d = strstr(d, "{\"date\""); if (!d) break;
    const char *e = strchr(d, '}'); if (!e) break;
    int L = e - d + 1; if (L > 199) L = 199; memcpy(ob, d, L); ob[L] = 0;
    { int yy = atoi(d + 9), mm = atoi(d + 14), dd = atoi(d + 17); struct tm tq; memset(&tq, 0, sizeof tq); tq.tm_year = yy - 1900; tq.tm_mon = mm - 1; tq.tm_mday = dd; tq.tm_hour = 12; mktime(&tq); P.dwd[k] = tq.tm_wday; P.djr[k] = dd; }
    P.dpp[k] = jnum_c(ob, "pprob", &v) ? (int)v : 0;
    P.dmax[k] = jnum_c(ob, "max", &v) ? v : 0; P.dmin[k] = jnum_c(ob, "min", &v) ? v : 0; P.dcode[k] = jnum_c(ob, "code", &v) ? (int)v : 3;
    if (k == 0) {
      const char *a = strstr(ob, "\"sunrise\":\""); if (a) { memcpy(P.lever, a + 11 + 11, 5); P.lever[5] = 0; }
      a = strstr(ob, "\"sunset\":\""); if (a) { memcpy(P.coucher, a + 10 + 11, 5); P.coucher[5] = 0; }
    }
    k++; d = e;
  }
  P.nd = k;
  if (n > 0) { P.n = n; P.t = millis(); P.ok = true; P.ver++; }
}

static void recup_air() {
  String b; if (!http_get(METEO_URL "?action=air_quality", b)) return;
  const char *s = b.c_str(); float v; if (!jnum_c(s, "aqi", &v)) return;
  AQ.aqi = (int)v; AQ.pm25 = jnum_c(s, "pm25", &v) ? v : 0; AQ.pm10 = jnum_c(s, "pm10", &v) ? v : 0;
  const char *q = strstr(s, "\"level\":\""); AQ.lvl[0] = 0;
  if (q) { q += 9; const char *e = strchr(q, 34); if (e) { int L = e - q; if (L > 19) L = 19; memcpy(AQ.lvl, q, L); AQ.lvl[L] = 0; } }
  AQ.t = millis(); AQ.ok = true;
}
static bool jnum(const String &b, const char *k, float *o) {
  String cle = String("\"") + k + "\":"; int i = b.indexOf(cle); if (i < 0) return false;
  *o = b.substring(i + cle.length()).toFloat(); return true;
}
static void jstr(const String &b, const char *k, char *o, int n) {
  String cle = String("\"") + k + "\":\""; int i = b.indexOf(cle); o[0] = 0; if (i < 0) return;
  i += cle.length(); int j = b.indexOf('"', i); if (j < 0) return;
  b.substring(i, j).toCharArray(o, n);
}
static bool http_get(const char *url, String &out) {
  if (!METEO_URL[0]) return false;   // pas d'API meteo configuree
  HTTPClient h; h.setConnectTimeout(1500); h.setTimeout(3000);
  if (!h.begin(url)) return false;
  int c = h.GET(); if (c == 200) out = h.getString(); h.end(); return c == 200;
}
static void recup_meteo() {
  String b; float v;
  if (http_get(METEO_URL "?action=current", b)) {
    if (jnum(b, "temperature", &v)) M.temp = v;
    if (jnum(b, "humidity", &v)) M.hum = v;
    M.ok = true; M.t = millis();
  } else return;   // le Pi ne repond pas : on ne perd pas de temps sur la 2e requete
  b = "";
  if (http_get(METEO_URL "?action=pressure", b)) {
    if (jnum(b, "hpa", &v)) M.hpa = v;
    if (jnum(b, "delta1h", &v)) M.d1 = v;
    if (jnum(b, "delta24h", &v)) M.d24 = v;
    jstr(b, "forecast", M.prev, sizeof M.prev);
  }
}
// ---------- serveur web : la telecommande sur le telephone ----------
// La carte repond au meme format que le PHP du Pi (v1) : la page de la v1 marche presque sans changement.
// Les ordres recus sont passes a la boucle de l'ecran (seule autorisee a toucher a l'affichage),
// qui les applique exactement comme les boutons de la tablette (journal, sauvegarde, rafraichissement).
static QueueHandle_t web_q = nullptr;
static volatile uint32_t web_fait = 0;
static uint32_t web_seq = 0;
static httpd_handle_t web = nullptr;

static esp_err_t web_json(httpd_req_t *r, const char *j) {
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_sendstr(r, j);
}
static esp_err_t web_page(httpd_req_t *r) {
  httpd_resp_set_type(r, "text/html; charset=utf-8");
  httpd_resp_set_hdr(r, "Content-Encoding", "gzip");
  httpd_resp_set_hdr(r, "Cache-Control", "no-cache");
  return httpd_resp_send(r, (const char *)PAGE_TELECOMMANDE, PAGE_TELECOMMANDE_LEN);
}
// fichiers de l'installation sur le telephone (icone, manifeste, service worker)
struct FichierWeb { const uint8_t *d; unsigned int n; const char *type; bool gz; const char *cache; };
static const FichierWeb FW_MANIF = {PAGE_MANIFESTE, PAGE_MANIFESTE_LEN, "application/manifest+json", true, "no-cache"};
static const FichierWeb FW_SW = {PAGE_SW, PAGE_SW_LEN, "application/javascript", true, "no-cache"};
static const FichierWeb FW_I192 = {ICONE_192, ICONE_192_LEN, "image/png", false, "max-age=604800"};
static const FichierWeb FW_I512 = {ICONE_512, ICONE_512_LEN, "image/png", false, "max-age=604800"};
static const FichierWeb FW_IAPL = {ICONE_APPLE, ICONE_APPLE_LEN, "image/png", false, "max-age=604800"};
static esp_err_t web_fichier(httpd_req_t *r) {
  const FichierWeb *f = (const FichierWeb *)r->user_ctx;
  httpd_resp_set_type(r, f->type);
  if (f->gz) httpd_resp_set_hdr(r, "Content-Encoding", "gzip");
  httpd_resp_set_hdr(r, "Cache-Control", f->cache);
  return httpd_resp_send(r, (const char *)f->d, f->n);
}
static esp_err_t web_etat(httpd_req_t *r) {
  static const char *NM[3] = {"MAN", "AUTO", "ECO"};
  char j[560], tstr[16] = "null", astr[16] = "null", hstr[16] = "null";
  if (sonde_valide()) { snprintf(hstr, sizeof hstr, "%.0f", sonde_hum); snprintf(tstr, sizeof tstr, "%.1f", sonde_temp); snprintf(astr, sizeof astr, "%lu", (unsigned long)((millis() - sonde_quand) / 1000)); }
  snprintf(j, sizeof j,
    "{\"poele\":\"%s\",\"mode\":\"%s\",\"flamme\":%d,\"vent1\":%d,\"vent2\":%d,\"vent3\":%d,\"nuit\":%s,\"nuit_sauve\":null,"
    "\"esp_connecte\":true,\"temperature\":%s,\"humidite\":%s,\"mesure_age\":%s,\"commandes\":[],\"programmes\":[],\"minuteurs\":[],\"sleep\":{\"actif\":%s,\"h\":%d,\"m\":%d},\"maintenant\":%lu}",
    E.marche ? "allume" : "eteint", NM[E.mode % 3], E.flamme,
    E.vauto[0] ? 6 : E.vent[0], E.vauto[1] ? 6 : E.vent[1], E.vauto[2] ? 6 : E.vent[2],
    E.noair ? "true" : "false", tstr, hstr, astr, E.sleep_ ? "true" : "false", E.sleep_h, E.sleep_m, (unsigned long)time(nullptr));
  return web_json(r, j);
}
static esp_err_t web_reglages(httpd_req_t *r) {
  char j[80]; snprintf(j, sizeof j, "{\"consigne\":%d,\"mode_fonct\":\"remplacement\"}", E.consigne2 / 2);
  return web_json(r, j);
}
// lit "cle":"texte" ou "cle":nombre/true/false dans un petit JSON
static bool web_val(const char *b, const char *k, char *o, int n) {
  char c[24]; snprintf(c, sizeof c, "\"%s\":", k);
  const char *p = strstr(b, c); if (!p) return false;
  p += strlen(c); while (*p == ' ') p++;
  int i = 0;
  if (*p == '"') { p++; while (*p && *p != '"' && i < n - 1) o[i++] = *p++; }
  else { while (*p && *p != ',' && *p != '}' && *p != ' ' && i < n - 1) o[i++] = *p++; }
  o[i] = 0; return true;
}
static esp_err_t web_ordre(httpd_req_t *r, const char *type_fixe) {
  char hx[16];   // meme protection que la v1 : un autre site ne peut pas envoyer d'ordre a la place de la page
  if (httpd_req_get_hdr_value_str(r, "X-Requested-With", hx, sizeof hx) != ESP_OK || strcmp(hx, "poele")) {
    httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "refuse"); return ESP_FAIL;
  }
  char b[300]; int n = httpd_req_recv(r, b, sizeof b - 1);
  if (n <= 0) { httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "vide"); return ESP_FAIL; }
  b[n] = 0;
  WCmd c; memset(&c, 0, sizeof c);
  if (type_fixe) strlcpy(c.type, type_fixe, sizeof c.type); else web_val(b, "type", c.type, sizeof c.type);
  if (!web_val(b, strcmp(c.type, "nuit") ? "valeur" : "actif", c.val, sizeof c.val)) { httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "valeur"); return ESP_FAIL; }
  c.seq = ++web_seq;
  {   // origine : nom donne par la page + fin de l'adresse du telephone
    char nm[10] = ""; httpd_req_get_hdr_value_str(r, "X-Appareil", nm, sizeof nm);
    for (char *q = nm; *q; q++) if ((uint8_t)*q < 32 || (uint8_t)*q > 126) *q = '?';
    char ip[20] = ""; int fd = httpd_req_to_sockfd(r); struct sockaddr_in6 sa; socklen_t sl = sizeof sa;
    if (getpeername(fd, (struct sockaddr *)&sa, &sl) == 0) {
      uint32_t a = (sa.sin6_family == AF_INET6) ? ((uint32_t *)&sa.sin6_addr)[3] : ((struct sockaddr_in *)&sa)->sin_addr.s_addr;
      snprintf(ip, sizeof ip, ".%u", (unsigned)(a >> 24) & 255);
    }
    snprintf(c.qui, sizeof c.qui, "%s %s", nm[0] ? nm : "Web", ip);
  }
  if (!web_q || xQueueSend(web_q, &c, pdMS_TO_TICKS(200)) != pdTRUE) { httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR, "occupe"); return ESP_FAIL; }
  for (int i = 0; i < 60 && web_fait < c.seq; i++) vTaskDelay(pdMS_TO_TICKS(10));   // attend que l'ecran l'ait applique
  return web_json(r, "{\"ok\":true}");
}
static esp_err_t web_commande(httpd_req_t *r) { return web_ordre(r, nullptr); }
static esp_err_t web_nuit(httpd_req_t *r) { return web_ordre(r, "nuit"); }
static esp_err_t web_consigne(httpd_req_t *r) { return web_ordre(r, "consigne"); }
static esp_err_t web_sleep(httpd_req_t *r) { return web_ordre(r, "sleep"); }
static esp_err_t web_prog_post(httpd_req_t *r) { return web_ordre(r, "prog"); }
struct Prog;   // defini plus bas
static int web_prog_json(char *o, int n);
static esp_err_t web_prog_get(httpd_req_t *r) {
  static char j[1400];
  web_prog_json(j, sizeof j);
  return web_json(r, j);
}
static void jesc(const char *s, char *o, int n);
static esp_err_t web_journal(httpd_req_t *r) {
  httpd_resp_set_type(r, "application/json"); httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  httpd_resp_send_chunk(r, "[", 1);
  taskENTER_CRITICAL(&jmux); int total = jnb; taskEXIT_CRITICAL(&jmux);
  int g = 3;   // filtre : 0 principal, 1 reglages, 2 auto/radio, 3 tout
  { char q[32], vq[8]; if (httpd_req_get_url_query_str(r, q, sizeof q) == ESP_OK && httpd_query_key_value(q, "g", vq, sizeof vq) == ESP_OK) g = atoi(vq); }
  bool prem = true; int envoyes = 0;
  for (int k = total - 1; k >= 0 && envoyes < 100; k--) {
    Evt v; bool ok;   // une ligne a la fois, copiee sous verrou
    taskENTER_CRITICAL(&jmux); ok = k < jnb; if (ok) v = JR[k]; taskEXIT_CRITICAL(&jmux);
    if (!ok || !jgroupe_ok(v.ic, g)) continue;
    envoyes++;
    char e1[48], e2[16], l[140]; jesc(v.txt, e1, sizeof e1); jesc(v.qui, e2, sizeof e2);
    int n = snprintf(l, sizeof l, "%s[%lu,%d,\"%s\",\"%s\"]", prem ? "" : ",", (unsigned long)v.t, v.ic, e1, e2);
    httpd_resp_send_chunk(r, l, n); prem = false;
  }
  httpd_resp_send_chunk(r, "]", 1); httpd_resp_send_chunk(r, nullptr, 0); return ESP_OK;
}
// ---------- courbe de temperature : une mesure toutes les 5 min, 7 jours gardes en memoire (perdus au redemarrage) ----------
struct Pt { uint32_t t; int16_t p, e; uint8_t c; };   // heure, piece x10, exterieur x10 (-32768 = inconnu), consigne x2 (0 = aucune)
#define CMAX 2016
static Pt *CR = nullptr; static int cnb = 0;          // CR[0] est le plus ancien ; tableau en PSRAM (la memoire interne est comptee)
static portMUX_TYPE cmux = portMUX_INITIALIZER_UNLOCKED;
static bool courbe_alloc() {
  if (!CR) CR = (Pt *)heap_caps_calloc(CMAX, sizeof(Pt), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return CR != nullptr;
}
// sauvegarde en flash (toutes les 2 h et avant un redemarrage) pour garder la courbe
static void courbe_sauve() {
  if (!CR || cnb == 0) return;
  File f = LittleFS.open("/courbe.bin", "w"); if (!f) return;
  uint32_t m = 0x43525631, n = cnb; f.write((uint8_t *)&m, 4); f.write((uint8_t *)&n, 4);
  f.write((uint8_t *)CR, n * sizeof(Pt)); f.close();
}
static void courbe_charge() {
  File f = LittleFS.open("/courbe.bin", "r"); if (!f) return;
  uint32_t m = 0, n = 0; f.read((uint8_t *)&m, 4); f.read((uint8_t *)&n, 4);
  if (m == 0x43525631 && n > 0 && n <= CMAX && courbe_alloc() && f.read((uint8_t *)CR, n * sizeof(Pt)) == n * sizeof(Pt)) cnb = n;
  f.close();
}
static bool courbe_ajoute(time_t now) {
  int16_t p = sonde_valide() ? (int16_t)lroundf(sonde_temp * 10) : (int16_t)-32768;
  int16_t e = (M.ok && millis() - M.t < 900000UL) ? (int16_t)lroundf(M.temp * 10) : (int16_t)-32768;
  if (p == -32768 && e == -32768) return false;
  if (!courbe_alloc()) return false;
  Pt q = {(uint32_t)now, p, e, (uint8_t)((E.marche && E.mode != 0) ? E.consigne2 : 0)};
  taskENTER_CRITICAL(&cmux);
  if (cnb == CMAX) { memmove(CR, CR + 1, (CMAX - 1) * sizeof(Pt)); cnb = CMAX - 1; }
  CR[cnb++] = q;
  taskEXIT_CRITICAL(&cmux);
  return true;
}
// moyenne par tranche de temps sur les 'heures' dernieres heures ; NAN = pas de mesure
static void courbe_serie(CSerie *S, int heures) {
  time_t now = time(nullptr); S->dur = heures * 3600; S->t0 = (uint32_t)now - S->dur;
  S->n = S->dur / 300 < CPT ? S->dur / 300 : CPT;
  for (int i = 0; i < CPT; i++) { S->p[i] = S->e[i] = S->c[i] = 0; S->np[i] = S->ne[i] = S->nc[i] = 0; }
  taskENTER_CRITICAL(&cmux);
  for (int k = 0; CR && k < cnb; k++) {
    if (CR[k].t < S->t0 || CR[k].t > (uint32_t)now) continue;
    int i = (int)((uint64_t)(CR[k].t - S->t0) * S->n / S->dur); if (i >= S->n) i = S->n - 1;
    if (CR[k].p != -32768) { S->p[i] += CR[k].p; S->np[i]++; }
    if (CR[k].e != -32768) { S->e[i] += CR[k].e; S->ne[i]++; }
    if (CR[k].c) { S->c[i] += CR[k].c; S->nc[i]++; }
  }
  taskEXIT_CRITICAL(&cmux);
  for (int i = 0; i < S->n; i++) {
    S->p[i] = S->np[i] ? S->p[i] / S->np[i] / 10.0f : NAN;
    S->e[i] = S->ne[i] ? S->e[i] / S->ne[i] / 10.0f : NAN;
    S->c[i] = S->nc[i] ? S->c[i] / S->nc[i] / 2.0f : NAN;
  }
}
static void json_serie(httpd_req_t *r, const char *nom, const float *v, int n) {
  char b[200]; int k = snprintf(b, sizeof b, ",\"%s\":[", nom); httpd_resp_send_chunk(r, b, k); k = 0;
  for (int i = 0; i < n; i++) {
    if (isnan(v[i])) k += snprintf(b + k, sizeof b - k, "%snull", i ? "," : ""); else k += snprintf(b + k, sizeof b - k, "%s%.1f", i ? "," : "", v[i]);
    if (k > 150 || i == n - 1) { httpd_resp_send_chunk(r, b, k); k = 0; }
  }
  httpd_resp_send_chunk(r, "]", 1);
}
static esp_err_t web_courbe(httpd_req_t *r) {
  int h = 24;
  { char q[32], vq[8]; if (httpd_req_get_url_query_str(r, q, sizeof q) == ESP_OK && httpd_query_key_value(q, "h", vq, sizeof vq) == ESP_OK) h = atoi(vq); }
  if (h != 6 && h != 24 && h != 168) h = 24;
  CSerie *S = (CSerie *)heap_caps_malloc(sizeof(CSerie), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!S) { httpd_resp_send_500(r); return ESP_FAIL; }
  courbe_serie(S, h);
  httpd_resp_set_type(r, "application/json"); httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  char d[80]; int k = snprintf(d, sizeof d, "{\"t0\":%lu,\"dur\":%d,\"n\":%d", (unsigned long)S->t0, S->dur, S->n); httpd_resp_send_chunk(r, d, k);
  json_serie(r, "p", S->p, S->n); json_serie(r, "e", S->e, S->n); json_serie(r, "c", S->c, S->n);
  httpd_resp_send_chunk(r, "}", 1); httpd_resp_send_chunk(r, nullptr, 0);
  heap_caps_free(S); return ESP_OK;
}
static esp_err_t web_reboot(httpd_req_t *r) { return web_ordre(r, "reboot"); }
static uint32_t reboot_a = 0;   // redemarrage demande (la reponse part avant)
static esp_err_t web_sauvegarde(httpd_req_t *r);   // definis apres la liste des programmes
static esp_err_t web_restaurer(httpd_req_t *r);

// onglet Exterieur : donnees de la station et previsions, deja recuperees par la carte pour l'ecran
static const char *lib_code(int c);
static bool radio_ok();
static void jesc(const char *s, char *o, int n) { int i = 0; for (; s && *s && i < n - 1; s++) o[i++] = (*s == '"' || *s == '\\' || (uint8_t)*s < 32) ? ' ' : *s; o[i] = 0;
  for (int k = 1; k <= 3 && k <= i; k++) { uint8_t c = (uint8_t)o[i - k]; if (c >= 0xC0) { int need = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2; if (need > k) o[i - k] = 0; break; } if (c < 0x80) break; } }
static int web_ext_json(char *o, int n) {
  char e[64];
  int k = snprintf(o, n, "{\"ok\":%s", M.ok ? "true" : "false");
  if (M.ok) { jesc(M.prev, e, sizeof e); k += snprintf(o + k, n - k, ",\"temp\":%.1f,\"hum\":%.0f,\"hpa\":%.0f,\"d1\":%.1f,\"d24\":%.1f,\"tend\":\"%s\"", M.temp, M.hum, M.hpa, M.d1, M.d24, e); }
  if (AQ.ok) { jesc(AQ.lvl, e, sizeof e); k += snprintf(o + k, n - k, ",\"aqi\":%d,\"pm25\":%.0f,\"pm10\":%.0f,\"lvl\":\"%s\"", AQ.aqi, AQ.pm25, AQ.pm10, e); }
  if (P.ok) {
    k += snprintf(o + k, n - k, ",\"lever\":\"%s\",\"coucher\":\"%s\",\"cond\":\"%s\",\"code\":%d,\"heures\":[", P.lever, P.coucher, lib_code(P.code[0]), P.code[0]);
    for (int i = 0; i < P.n && i < 24; i++) k += snprintf(o + k, n - k, "%s[%d,%.0f,%d,\"%s\",%d,%d]", i ? "," : "", P.h[i], P.temp[i], P.pprob[i], lib_code(P.code[i]), P.uv[i], P.code[i]);
    k += snprintf(o + k, n - k, "],\"jours\":[");
    for (int i = 0; i < P.nd; i++) k += snprintf(o + k, n - k, "%s{\"wd\":%d,\"jr\":%d,\"min\":%.0f,\"max\":%.0f,\"cond\":\"%s\",\"code\":%d,\"pp\":%d}", i ? "," : "", P.dwd[i], P.djr[i], P.dmin[i], P.dmax[i], lib_code(P.dcode[i]), P.dcode[i], P.dpp[i]);
    k += snprintf(o + k, n - k, "]");
  }
  snprintf(o + k, n - k, "}");
  return k;
}
static esp_err_t web_ext_get(httpd_req_t *r) {
  static char j[4200];
  web_ext_json(j, sizeof j);
  return web_json(r, j);
}
// onglet Reglages : heure, version, reseau
static esp_err_t web_info(httpd_req_t *r) {
  char j[760], ss[48], ip[20], hh[12] = "null", dd[16] = "null";
  time_t now = time(nullptr);
  if (now > 1700000000) { struct tm t; localtime_r(&now, &t); snprintf(hh, sizeof hh, "\"%02d:%02d:%02d\"", t.tm_hour, t.tm_min, t.tm_sec); snprintf(dd, sizeof dd, "\"%02d/%02d/%04d\"", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900); }
  jesc(WiFi.SSID().c_str(), ss, sizeof ss); snprintf(ip, sizeof ip, "%s", WiFi.localIP().toString().c_str());
  snprintf(j, sizeof j, "{\"version\":\"%s %s\",\"heure\":%s,\"date\":%s,\"ip\":\"%s\",\"wifi\":\"%s\",\"rssi\":%d,\"uptime\":%lu,\"radio\":%s,\"emission\":%s,\"sonde\":%s}",
    __DATE__, __TIME__, hh, dd, ip, ss, (int)WiFi.RSSI(), (unsigned long)(millis() / 1000), radio_ok() ? "true" : "false", EMISSION_OK ? "true" : "false", sonde_valide() ? "true" : "false");
  { int k = strlen(j) - 1; j[k] = 0;
    snprintf(j + k, sizeof j - k, ",\"av\":{\"libre\":%u,\"mini\":%u,\"bloc\":%u,\"psram\":%u,\"temp\":%.0f,\"boots\":%u,\"prev\":%u}}",
      (unsigned)esp_get_free_heap_size(), (unsigned)esp_get_minimum_free_heap_size(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
      (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), temperatureRead(), (unsigned)diag_boots, (unsigned)diag_prev_mini); }
  return web_json(r, j);
}

static void web_demarrer() {
  if (web) return;
  if (!web_q) web_q = xQueueCreate(8, sizeof(WCmd));
  httpd_config_t cf = HTTPD_DEFAULT_CONFIG();
  cf.server_port = 80; cf.max_uri_handlers = 24; cf.max_open_sockets = 4; cf.lru_purge_enable = true; cf.stack_size = 8192; cf.core_id = 0;
  if (httpd_start(&web, &cf) != ESP_OK) { web = nullptr; Serial.println("WEB echec du demarrage"); return; }
  static const httpd_uri_t u[] = {
    {"/", HTTP_GET, web_page, nullptr},
    {"/manifest.webmanifest", HTTP_GET, web_fichier, (void *)&FW_MANIF},
    {"/sw.js", HTTP_GET, web_fichier, (void *)&FW_SW},
    {"/icon-192.png", HTTP_GET, web_fichier, (void *)&FW_I192},
    {"/icon-512.png", HTTP_GET, web_fichier, (void *)&FW_I512},
    {"/apple-touch-icon.png", HTTP_GET, web_fichier, (void *)&FW_IAPL},
    {"/api/etat", HTTP_GET, web_etat, nullptr},
    {"/api/reglages", HTTP_GET, web_reglages, nullptr},
    {"/api/commande", HTTP_POST, web_commande, nullptr},
    {"/api/nuit", HTTP_POST, web_nuit, nullptr},
    {"/api/consigne", HTTP_POST, web_consigne, nullptr},
    {"/api/sleep", HTTP_POST, web_sleep, nullptr},
    {"/api/prog", HTTP_GET, web_prog_get, nullptr},
    {"/api/prog", HTTP_POST, web_prog_post, nullptr},
    {"/api/exterieur", HTTP_GET, web_ext_get, nullptr},
    {"/api/info", HTTP_GET, web_info, nullptr},
    {"/api/journal", HTTP_GET, web_journal, nullptr},
    {"/api/courbe", HTTP_GET, web_courbe, nullptr},
    {"/api/sauvegarde", HTTP_GET, web_sauvegarde, nullptr},
    {"/api/restaurer", HTTP_POST, web_restaurer, nullptr},
    {"/api/redemarrer", HTTP_POST, web_reboot, nullptr}};
  for (const auto &x : u) httpd_register_uri_handler(web, &x);
  Serial.printf("WEB demarre, RAM interne libre %u octets\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
}
static void web_arreter() { if (web) { httpd_stop(web); web = nullptr; } }

static void web_prog_appliquer(const char *v);   // defini apres la liste des programmes
// applique un ordre du telephone, comme les boutons de l'ecran (appele par la boucle de l'ecran)
static void appliquer_web2(const WCmd &c) {
  int v = atoi(c.val);
  if (!strcmp(c.type, "prog")) { web_prog_appliquer(c.val); return; }
  if (!strcmp(c.type, "reboot")) { journal(5, "Redémarrage demandé (téléphone)"); reboot_a = millis() + 1500; return; }
  if (!strcmp(c.type, "sleep")) {
    int hh, mm;
    if (!strcmp(c.val, "off")) { if (E.sleep_) { E.sleep_ = false; journal(4, "SLEEP annulé"); } }
    else if (sscanf(c.val, "%d:%d", &hh, &mm) == 2 && hh >= 0 && hh < 24 && mm >= 0 && mm < 60) {
      E.sleep_h = hh; E.sleep_m = mm; E.sleep_ = true;
      char t[44]; snprintf(t, sizeof t, "SLEEP : arrêt à %02d:%02d", hh, mm); journal(4, t);
    }
    rafraichir(); return;
  }
  if (!strcmp(c.type, "marche")) {
    bool on = !strcmp(c.val, "on");
    if (on != E.marche) { E.marche = on; ordre(on ? "marche on" : "marche off"); journal(0, on ? "Poêle allumé" : "Poêle éteint"); }
  } else if (!strcmp(c.type, "mode")) {
    int i = !strcmp(c.val, "MAN") ? 0 : !strcmp(c.val, "AUTO") ? 1 : !strcmp(c.val, "ECO") ? 2 : -1;
    if (i >= 0 && i != E.mode) { static const char *NMJ[3] = {"Mode MAN", "Mode AUTO", "Mode ECO"}; journal(6, NMJ[i]); E.mode = i; Serial.printf("ORDRE mode %d\n", i); }
  } else if (!strcmp(c.type, "flamme")) {
    if (v >= 1 && v <= 5 && v != E.flamme && !E.noair) { journalf(1, "Flamme %d", v); E.flamme = v; Serial.printf("ORDRE flamme %d\n", v); }
  } else if (!strncmp(c.type, "vent", 4) && c.type[4] >= '1' && c.type[4] <= '3' && !c.type[5]) {
    int n = c.type[4] - '1';
    if (v == 6) { if (!E.vauto[n]) { E.vauto[n] = true; Serial.printf("ORDRE vent%d auto 1\n", n + 1); journalf(2, "Ventilateur %d : auto", n + 1); } }
    else if (v >= 0 && v <= 5) { E.vauto[n] = false; E.vent[n] = v; Serial.printf("ORDRE vent%d %d\n", n + 1, v); journalf(2, "Ventilateur %d : %d", n + 1, v); }
  } else if (!strcmp(c.type, "nuit")) {
    bool on = !strcmp(c.val, "true");
    if (on != E.noair) {
      E.noair = on; if (on) { E.pfl = E.flamme; E.flamme = 1; } else E.flamme = E.pfl;
      ordre(on ? "noair on" : "noair off"); journal(4, on ? "NO AIR activé" : "NO AIR désactivé");
    }
  } else if (!strcmp(c.type, "consigne")) {
    int k = constrain(v, 15, 30);
    if (k * 2 != E.consigne2) { E.consigne2 = k * 2; Serial.printf("CONSIGNE %d\n", k); char t[44]; snprintf(t, sizeof t, "Consigne %d°", k); journal(3, t); }
  }
  rafraichir();
}
static void appliquer_web(const WCmd &c) { g_qui = c.qui; appliquer_web2(c); g_qui = "Écran"; }

static uint32_t portail_debut = 0;
static WebServer *srv = nullptr; static DNSServer dns; static volatile bool portail = false;
static const char PAGE_HEAD[] = "<!doctype html><meta name=viewport content='width=device-width,initial-scale=1'><meta charset=utf-8>"
  "<body style='font-family:sans-serif;background:#000;color:#fff;padding:20px;max-width:420px;margin:auto'>"
  "<h2 style='color:#ffb000'>Poele MCZ</h2><p>Choisis ton Wi-Fi maison et tape son mot de passe.</p>";
static String html_esc(const char *s) {
  String o;
  for (; *s; s++) {
    char c = *s;
    if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;"; else if (c == '\'') o += "&#39;"; else o += c;
  }
  return o;
}
static void portail_page() {
  String h = PAGE_HEAD;
  h += "<form method=post action=/save><p>Ton reseau :</p>";
  h += "<select name=s1 style='width:100%;font-size:20px;padding:10px;background:#1c1c1c;color:#fff;border:1px solid #444;border-radius:10px'>";
  for (int i = 0; i < sc_n; i++) {
    String e = html_esc(sc_ssid[i]);
    h += "<option value=\""; h += e; h += "\">"; h += e;
    h += sc_rssi[i] > -60 ? " (fort)" : sc_rssi[i] > -75 ? " (moyen)" : " (faible)";
    h += "</option>";
  }
  h += "</select>";
  h += "<p style='color:#aaa;font-size:15px'>La carte ne voit que les reseaux 2,4 GHz. Pas dans la liste ? Tape son nom :<br>";
  h += "<input name=s2 style='width:100%;font-size:20px;padding:8px'></p>";
  h += "<p>Mot de passe<br><input name=p type=password style='width:100%;font-size:20px;padding:8px'></p>";
  h += "<button style='width:100%;font-size:22px;padding:12px;background:#ffb000;border:0;border-radius:10px'>Connecter</button></form>";
  srv->send(200, "text/html", h);
}
static bool connecter(const char *s, const char *p);
static void portail_save() {
  String s = srv->arg("s2"), p = srv->arg("p");
  s.trim(); if (!s.length()) s = srv->arg("s1");
  srv->send(200, "text/html", String(PAGE_HEAD) + "<p>Connexion en cours... Regarde l'ecran de la carte. Tu peux fermer cette page.</p>");
  delay(400);
  s.toCharArray(net_ssid, sizeof net_ssid); p.toCharArray(net_pass, sizeof net_pass); net_cmd = 2;
}
static void portail_demarrer() {
  if (portail) return;
  web_arreter();   // le portail Wi-Fi prend le port 80 le temps du reglage

  WiFi.mode(WIFI_AP_STA); WiFi.softAP("MCZ-Poele", "poele1234");
  dns.start(53, "*", WiFi.softAPIP());
  if (!srv) srv = new WebServer(80);
  srv->on("/", portail_page); srv->on("/save", HTTP_POST, portail_save);
  srv->onNotFound([]() { srv->sendHeader("Location", "http://192.168.4.1/"); srv->send(302, "text/plain", ""); });
  srv->begin(); portail = true; portail_debut = millis();
}
static void portail_arreter() { if (!portail) return; srv->stop(); dns.stop(); WiFi.softAPdisconnect(true); portail = false; if (WiFi.status() != WL_CONNECTED) WiFi.mode(WIFI_STA); else WiFi.mode(WIFI_STA); }
static bool connecter(const char *s, const char *p) {
  portail_arreter();
  // on coupe seulement la connexion en cours, sans eteindre le Wi-Fi : le rallumer redemande
  // toute sa memoire interne d'un coup, et elle manque sur cette carte
  wifi_etat = 1; wifi_raison = 0; WiFi.disconnect(); delay(100); WiFi.begin(s, p);
  uint32_t d = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - d < 15000) delay(250);
  if (WiFi.status() == WL_CONNECTED) {
    strlcpy(wifi_nom, s, sizeof wifi_nom); wifi_etat = 2;
    configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
    // mise a jour par le Wi-Fi (OTA), sans annonce mDNS (inutile ici, et elle coute de la memoire)
    static bool ota_pret = false;
    if (!ota_pret) {
      ArduinoOTA.setHostname("mcz-poele"); ArduinoOTA.setPassword(OTA_MDP); ArduinoOTA.setMdnsEnabled(false);
      ArduinoOTA.onStart([]() { courbe_sauve(); });
      ArduinoOTA.begin(); ota_pret = true;
    }
    Serial.printf("WIFI connecte, adresse %s, RAM interne libre %u octets\n", WiFi.localIP().toString().c_str(), (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    return true;
  }
  WiFi.disconnect();   // arrete les nouvelles tentatives sur ce reseau
  wifi_etat = 3; return false;
}
static void wifi_evt_raison(WiFiEvent_t, WiFiEventInfo_t info) { wifi_raison = info.wifi_sta_disconnected.reason; }
static const char *raison_txt(int r) {
  switch (r) {
    case 2: case 15: case 202: case 204: return "mot de passe refusé par la box";
    case 201: return "réseau introuvable (2,4 GHz seulement)";
    case 0: return "aucune réponse de la box";
    default: return nullptr;
  }
}
static void scan_wifi() {
  int n = WiFi.scanNetworks();
  if (n < 0) { WiFi.disconnect(); delay(300); n = WiFi.scanNetworks(); }   // recherche impossible pendant une tentative de connexion
  int k = 0;
  for (int i = 0; i < n && k < SCMAX; i++) {
    String q = WiFi.SSID(i); if (!q.length()) continue;
    bool deja = false;
    for (int j = 0; j < k; j++) if (q == sc_ssid[j]) { deja = true; if (WiFi.RSSI(i) > sc_rssi[j]) sc_rssi[j] = WiFi.RSSI(i); break; }
    if (deja) continue;
    q.toCharArray(sc_ssid[k], 34); sc_rssi[k] = WiFi.RSSI(i); k++;
  }
  for (int a = 0; a < k; a++) for (int b = a + 1; b < k; b++) if (sc_rssi[b] > sc_rssi[a]) {
    char t[34]; memcpy(t, sc_ssid[a], 34); memcpy(sc_ssid[a], sc_ssid[b], 34); memcpy(sc_ssid[b], t, 34);
    int r = sc_rssi[a]; sc_rssi[a] = sc_rssi[b]; sc_rssi[b] = r;
  }
  sc_n = k; WiFi.scanDelete();
}
static void wifi_evt(WiFiEvent_t e) {
  switch (e) {
    case ARDUINO_EVENT_WIFI_AP_START: Serial.println("WIFI_EVT AP_START"); break;
    case ARDUINO_EVENT_WIFI_AP_STACONNECTED: Serial.println("WIFI_EVT STA_CONNECTED (telephone associe)"); break;
    case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED: Serial.println("WIFI_EVT STA_DISCONNECTED (telephone deconnecte)"); break;
    case ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED: Serial.println("WIFI_EVT STAIPASSIGNED (adresse IP donnee au telephone)"); break;
    case ARDUINO_EVENT_WIFI_AP_PROBEREQRECVED: break;
    case ARDUINO_EVENT_WIFI_STA_CONNECTED: Serial.println("WIFI_EVT STA_CONNECTED (carte connectee au routeur)"); break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED: Serial.println("WIFI_EVT STA_DISCONNECTED (carte deconnectee du routeur)"); break;
    default: Serial.printf("WIFI_EVT %d\n", (int)e); break;
  }
}
static volatile bool net_reboot = false;   // demande de redemarrage (Wi-Fi perdu trop longtemps)
static void tache_reseau(void *) {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);   // essai anti-scintillement : pas de veille Wi-Fi par a-coups
  WiFi.onEvent(wifi_evt);
  WiFi.onEvent(wifi_evt_raison, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  { Preferences pr; pr.begin("wifi", true); String s = pr.getString("ssid", ""), p = pr.getString("pass", ""); pr.end();
    if (s.length()) { s.toCharArray(mem_ssid, sizeof mem_ssid); p.toCharArray(mem_pass, sizeof mem_pass); connecter(mem_ssid, mem_pass); } }
  uint32_t dernier_essai = millis();
  uint32_t sans_wifi = 0;   // depuis quand le Wi-Fi enregistre est absent (0 = present)
  uint32_t dernier = 0, dernier_prev = 0;
  for (;;) {
    if (net_cmd == 1) {
      net_cmd = 0; scan_wifi(); sc_pret = true;
    } else if (net_cmd == 4) {
      net_cmd = 0; portail_arreter();
    } else if (net_cmd == 3) {
      net_cmd = 0; scan_wifi(); portail_demarrer();
    } else if (net_cmd == 2) {
      net_cmd = 0;
      if (connecter(net_ssid, net_pass)) {
        Preferences pr; pr.begin("wifi", false); pr.putString("ssid", net_ssid); pr.putString("pass", net_pass); pr.end();
        strlcpy(mem_ssid, net_ssid, sizeof mem_ssid); strlcpy(mem_pass, net_pass, sizeof mem_pass);
        dernier = 0;
      } else portail_demarrer();   // echec : MCZ-Poele revient pour reessayer depuis le telephone
    }
    if (WiFi.status() == WL_CONNECTED && (dernier == 0 || millis() - dernier > 60000)) { dernier = millis() ? millis() : 1; recup_meteo(); }
    if (WiFi.status() == WL_CONNECTED && (dernier_prev == 0 || millis() - dernier_prev > 600000)) { dernier_prev = millis() ? millis() : 1; recup_prev(); recup_air(); }
    if (portail && millis() - portail_debut > 600000) portail_arreter();
    if (wifi_etat == 2) ArduinoOTA.handle();
    if (!web && !portail && wifi_etat == 2) web_demarrer();
    if (web && portail) web_arreter();
    // echec avec le reseau enregistre (box qui redemarre, refus momentane...) : on reessaie toutes les 10 s
    if (wifi_etat == 3 && !portail && mem_ssid[0] && millis() - dernier_essai > 10000) {
      dernier_essai = millis();
      if (connecter(mem_ssid, mem_pass)) dernier = 0;
    }
    if (WiFi.status() == WL_CONNECTED || portail || !mem_ssid[0]) sans_wifi = 0;
    else if (!sans_wifi) sans_wifi = millis() | 1;
    else if (millis() - sans_wifi > 300000UL) { net_reboot = true; sans_wifi = 0; }
    if (portail) { dns.processNextRequest(); srv->handleClient(); vTaskDelay(pdMS_TO_TICKS(5)); } else vTaskDelay(pdMS_TO_TICKS(200));
  }
}

// ---------- en-tete commune ----------
static lv_obj_t *entete(lv_obj_t *p, int idx, const char *titre) {
  lb_heure[idx] = txt(p, "18:42", &f_num40, BL, 20, 6);
  if (titre) txt(p, titre, &f_txt22, SOFT, 150, 20);
  return lb_heure[idx];
}

// ---------- page 0 : accueil / tableau de bord ----------
static lv_obj_t *lb_date, *ext_val[4], *ext_sub[4];
static lv_obj_t *lb_lumi_val, *sw_bip, *lb_veille_val, *lb_wifi_ip;
static lv_obj_t *acc_halo, *acc_ico, *acc_cond, *ext_halo, *ext_ico, *ext_cond, *ext_h, *ext_j, *lb_deg3, *lb_air_lvl, *air_mark, *lb_sol2;
static lv_obj_t *lb_deg2;
static lv_obj_t *marq_t, *lb_deg[2];

// rectangle degrade horizontal (ou plein si c1 == c2)
static lv_obj_t *seg(lv_obj_t *p, int x, int y, int w, int h, uint32_t c1, uint32_t c2) {
  lv_obj_t *o = lv_obj_create(p);
  lv_obj_set_pos(o, x, y); lv_obj_set_size(o, w, h);
  lv_obj_set_style_radius(o, 0, 0); lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_pad_all(o, 0, 0); lv_obj_set_style_shadow_width(o, 0, 0);
  lv_obj_set_style_bg_color(o, C(c1), 0);
  if (c1 != c2) { lv_obj_set_style_bg_grad_color(o, C(c2), 0); lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_HOR, 0); }
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  return o;
}
// barre arrondie faite de morceaux : tableau {debut%, fin%, couleur1, couleur2}
static lv_obj_t *barre_deg(lv_obj_t *p, int x, int y, int w, int h, const uint32_t (*s)[4], int n) {
  lv_obj_t *c = lv_obj_create(p);
  lv_obj_set_pos(c, x, y); lv_obj_set_size(c, w, h);
  lv_obj_set_style_radius(c, h / 2, 0); lv_obj_set_style_clip_corner(c, true, 0);
  lv_obj_set_style_border_width(c, 0, 0); lv_obj_set_style_pad_all(c, 0, 0);
  lv_obj_set_style_bg_opa(c, LV_OPA_TRANSP, 0); lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
  for (int i = 0; i < n; i++) {
    int x1 = w * s[i][0] / 1000, x2 = w * s[i][1] / 1000;
    seg(c, x1, 0, x2 - x1 + 1, h, s[i][2], s[i][3]);
  }
  return c;
}
static lv_obj_t *rond(lv_obj_t *p, int x, int y, int d, lv_color_t fond, lv_color_t bord, int bw) {
  lv_obj_t *o = lv_obj_create(p);
  lv_obj_set_pos(o, x, y); lv_obj_set_size(o, d, d);
  lv_obj_set_style_radius(o, d / 2, 0); lv_obj_set_style_bg_color(o, fond, 0);
  lv_obj_set_style_border_color(o, bord, 0); lv_obj_set_style_border_width(o, bw, 0);
  lv_obj_set_style_pad_all(o, 0, 0); lv_obj_set_style_shadow_width(o, 10, 0);
  lv_obj_set_style_shadow_color(o, C(0xffffff), 0); lv_obj_set_style_shadow_opa(o, LV_OPA_60, 0);
  lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  return o;
}
static void lueur(lv_obj_t *t, uint32_t bord, uint32_t ombre, uint32_t haut) {
  lv_obj_set_style_bg_color(t, C(haut), 0); lv_obj_set_style_bg_grad_color(t, SF, 0);
  lv_obj_set_style_bg_grad_dir(t, LV_GRAD_DIR_VER, 0); lv_obj_set_style_bg_grad_stop(t, 255, 0);
  lv_obj_set_style_bg_main_stop(t, 0, 0);
  lv_obj_set_style_border_color(t, C(bord), 0); lv_obj_set_style_border_opa(t, LV_OPA_50, 0);
  lv_obj_set_style_shadow_width(t, 30, 0); lv_obj_set_style_shadow_color(t, C(ombre), 0);
  lv_obj_set_style_shadow_opa(t, LV_OPA_30, 0);
}
static lv_obj_t *capt(lv_obj_t *p, const char *t, lv_color_t col, int x, int y) {
  lv_obj_t *l = txt(p, t, &f_txt14, col, x, y);
  lv_obj_set_style_text_letter_space(l, 2, 0);
  return l;
}
#define XH(hh) (40 + (hh) * 700 / 24)

static void maj_marq() {
  if (sonde_valide()) {
    float tt = constrain((E.temperature - 10.0f) / 20.0f, 0.0f, 1.0f);
    sx(marq_t, 18 + (int)(tt * 464) - 10); lv_obj_clear_flag(marq_t, LV_OBJ_FLAG_HIDDEN);
  } else lv_obj_add_flag(marq_t, LV_OBJ_FLAG_HIDDEN);
  if (lb_temp[1] && lb_deg2) { lv_obj_update_layout(lb_temp[1]); sx(lb_deg2, lv_obj_get_x(lb_temp[1]) + lv_obj_get_width(lb_temp[1]) + 6); }
  if (lb_ext[2] && lb_deg3) { lv_obj_update_layout(lb_ext[2]); sx(lb_deg3, lv_obj_get_x(lb_ext[2]) + lv_obj_get_width(lb_ext[2]) + 6); }
  lv_obj_update_layout(lb_temp[0]); sx(lb_deg[0], lv_obj_get_x(lb_temp[0]) + lv_obj_get_width(lb_temp[0]) + 4);
  sx(lb_deg[1], lv_obj_get_x(lb_ext[0]) + lv_obj_get_width(lb_ext[0]) + 4);
}

static void page_accueil(lv_obj_t *p) {
  entete(p, 0, nullptr);
  txt(p, IC_CAL, &f_ico18, MU, 150, 27); lb_date = txt(p, "", &f_txt18, MU, 176, 24); lv_obj_set_width(lb_date, 240);
  lb_etat_acc = txt(p, "", &f_txt18, VERT, 440, 24);
  lv_obj_set_width(lb_etat_acc, 340); lv_obj_set_style_text_align(lb_etat_acc, LV_TEXT_ALIGN_RIGHT, 0);

  // --- dans la piece : affichage seul, aucun reglage sur cette page ---
  lv_obj_t *a = tuile(p, 20, 72, 500, 344); lueur(a, 0xffb000, 0xff961e, 0x2a1a06);
  txt(a, IC_HOME, &f_ico18, C(0xe8b86a), 18, 10); capt(a, "DANS LA PIÈCE", C(0xe8b86a), 42, 12);
  bouton_courbe(a, 250, 6);
  lb_temp[0] = txt(a, "--", &f_num100, C(0xfff1d6), 14, 54);
  lb_deg[0] = txt(a, "°C", &f_txt28, C(0xc9a46a), 230, 92);
  acc_fl_ico = txt(a, IC_FLAME, &f_ico56, OR, 400, 18);
  acc_pill = lv_obj_create(a); lv_obj_set_pos(acc_pill, 382, 86); lv_obj_set_size(acc_pill, 104, 32);
  lv_obj_set_style_radius(acc_pill, 16, 0); lv_obj_set_style_border_width(acc_pill, 0, 0); lv_obj_set_style_pad_all(acc_pill, 0, 0);
  lv_obj_set_style_shadow_width(acc_pill, 0, 0); lv_obj_clear_flag(acc_pill, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  acc_pill_lbl = txt_c(acc_pill, "AUTO", &f_txt18, C(0x000000), 0, 6, 104);
  static const uint32_t S1[4][4] = {{0, 250, 0x3a9bff, 0x2cc9c0}, {250, 500, 0x2cc9c0, 0x4fd37a},
                                    {500, 750, 0x4fd37a, 0xffb000}, {750, 1000, 0xffb000, 0xff4a3a}};
  barre_deg(a, 18, 182, 464, 8, S1, 4);
  marq_t = rond(a, 18, 177, 20, BL, C(0x1a1206), 4);
  txt(a, "10°", &f_txt14, MU, 18, 198); txt_c(a, "20°", &f_txt14, MU, 200, 198, 100); txt_c(a, "30°", &f_txt14, MU, 400, 198, 82);
  // trois cartes d'info, lecture seule (le reglage se fait sur la page Poêle)
  lv_obj_t *k1 = tuile(a, 18, 226, 148, 92); acc_cons[0] = k1;
  txt(k1, IC_TEMP, &f_ico18, OR, 12, 10); capt(k1, "CONSIGNE", MU, 36, 12);
  lb_cons[0] = txt(k1, "--", &f_txt28, OR, 12, 42);
  lv_obj_t *k2 = tuile(a, 176, 226, 148, 92);
  txt(k2, IC_FLAME, &f_ico18, OR, 12, 10); capt(k2, "FLAMME", MU, 36, 12);
  for (int i = 0; i < 5; i++) {
    int hh = 14 + i * 8;
    acc_flbar[i] = lv_obj_create(k2); lv_obj_set_pos(acc_flbar[i], 12 + i * 24, 78 - hh); lv_obj_set_size(acc_flbar[i], 16, hh);
    lv_obj_set_style_radius(acc_flbar[i], 4, 0); lv_obj_set_style_border_width(acc_flbar[i], 0, 0); lv_obj_set_style_pad_all(acc_flbar[i], 0, 0);
    lv_obj_set_style_shadow_width(acc_flbar[i], 0, 0); lv_obj_clear_flag(acc_flbar[i], LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  }
  lv_obj_t *k3 = tuile(a, 334, 226, 148, 92);
  txt(k3, IC_DROP, &f_ico18, C(0x8fc4ff), 12, 10); capt(k3, "HUMIDITÉ", MU, 36, 12);
  acc_hum_lbl = txt(k3, "-- %", &f_txt28, BL, 12, 42);

  // --- exterieur : carte compacte ---
  lv_obj_t *b = tuile(p, 540, 72, 240, 130); lueur(b, 0x6ab7ff, 0x50a0ff, 0x0f2036);
  txt(b, IC_SUN, &f_ico18, C(0x8fc4ff), 16, 10); capt(b, "EXTÉRIEUR", C(0x8fc4ff), 40, 12);
  acc_halo = rond(b, 0, 0, 2, C(0x000000), C(0x000000), 0); lv_obj_add_flag(acc_halo, LV_OBJ_FLAG_HIDDEN);   // plus de rond bleu derriere l'icone
  acc_ico = txt_c(b, IC_CLOUD, &f_ico56, C(0x9fd0ff), 170, 30, 64);
  lv_obj_add_flag(acc_ico, LV_OBJ_FLAG_HIDDEN);
  lb_ext[0] = txt(b, "--", &f_num64, C(0xe6f3ff), 14, 34);
  lb_deg[1] = txt(b, "°C", &f_txt22, C(0x7fa6cf), 110, 50);
  acc_cond = txt_c(b, "", &f_txt14, SOFT, 0, 100, 224);

  // --- prochaines heures (remplace l'ancienne liste de programmes) ---
  lv_obj_t *h = tuile(p, 540, 212, 240, 204);
  txt(h, IC_CLOCK, &f_ico18, MU, 16, 10); capt(h, "PROCHAINES HEURES", MU, 40, 12);
  for (int i = 0; i < 5; i++) {
    int y = 34 + i * 34;
    acc_hr_t[i] = txt(h, "", &f_txt14, MU, 14, y + 8);
    acc_hr_i[i] = txt(h, "", &f_ico18, C(0x9fd0ff), 46, y + 4);
    acc_hr_v[i] = txt(h, "", &f_txt16, BL, 74, y + 6);
    acc_hr_p[i] = txt_c(h, "", &f_txt14, C(0x9fd0ff), 110, y + 8, 40);
    acc_hr_u[i] = txt_c(h, "", &f_txt14, C(0xffd27a), 152, y + 8, 50);
  }
  maj_marq();
}

// ---------- page 1 : poele ----------
static void page_poele(lv_obj_t *p) {
  entete(p, 1, nullptr);
  static const char *MAP[] = {"MAN", "AUTO", "ECO", ""};
  mat_mode = lv_btnmatrix_create(p);
  lv_btnmatrix_set_map(mat_mode, MAP); lv_btnmatrix_set_btn_ctrl_all(mat_mode, LV_BTNMATRIX_CTRL_CHECKABLE);
  lv_btnmatrix_set_one_checked(mat_mode, true);
  lv_obj_set_pos(mat_mode, 250, 8); lv_obj_set_size(mat_mode, 300, 46);
  lv_obj_set_style_bg_opa(mat_mode, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(mat_mode, 0, 0);
  lv_obj_set_style_pad_all(mat_mode, 0, 0); lv_obj_set_style_pad_gap(mat_mode, 8, 0);
  lv_obj_set_style_bg_color(mat_mode, SF, LV_PART_ITEMS);
  lv_obj_set_style_border_width(mat_mode, 1, LV_PART_ITEMS); lv_obj_set_style_border_color(mat_mode, LN, LV_PART_ITEMS);
  lv_obj_set_style_text_color(mat_mode, MU, LV_PART_ITEMS); lv_obj_set_style_text_font(mat_mode, &f_txt18, LV_PART_ITEMS);
  lv_obj_set_style_radius(mat_mode, 23, LV_PART_ITEMS); lv_obj_set_style_shadow_width(mat_mode, 0, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(mat_mode, OR, LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_text_color(mat_mode, C(0x000000), LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_add_event_cb(mat_mode, cb_mode, LV_EVENT_VALUE_CHANGED, NULL);

  lv_obj_t *bh = tuile(p, 150, 6, 90, 50); lv_obj_add_event_cb(bh, ouvrir_hist, LV_EVENT_CLICKED, NULL);
  txt_c(bh, IC_CLOCK, &f_ico24, OR, 0, 2, 90); txt_c(bh, "Historique", &f_txt14, SOFT, 0, 29, 90);
  btn_power = lv_btn_create(p);
  lv_obj_set_pos(btn_power, 716, 6); lv_obj_set_size(btn_power, 64, 50);
  lv_obj_set_style_radius(btn_power, 25, 0); lv_obj_set_style_shadow_width(btn_power, 0, 0);
  lv_obj_set_style_border_width(btn_power, 1, 0); lv_obj_set_style_border_color(btn_power, LN, 0);
  lb_power = lv_label_create(btn_power); lv_label_set_text(lb_power, IC_POWER);
  lv_obj_set_style_text_font(lb_power, &f_ico24, 0); lv_obj_center(lb_power);
  lv_obj_add_event_cb(btn_power, cb_power, LV_EVENT_CLICKED, NULL);

  // temperature de la piece
  lv_obj_t *a = tuile(p, 20, 72, 360, 130);
  txt(a, IC_HOME, &f_ico18, OR, 20, 11); txt(a, "Dans la pièce", &f_txt16, MU, 46, 12);
  bouton_courbe(a, 246, 8);
  lb_temp[1] = txt(a, "--", &f_num100, BL, 20, 42);
  lb_deg2 = txt(a, "°C", &f_txt28, MU, 200, 62);
  // consigne
  lv_obj_t *c = tuile(p, 20, 212, 360, 84); tile_cons = c;
  txt(c, IC_TEMP, &f_ico18, OR, 20, 11); txt(c, "Consigne", &f_txt16, MU, 46, 10);
  lb_cons[1] = txt(c, "21°", &f_txt28, OR, 280, 6);
  sl_cons = lv_slider_create(c); lv_slider_set_range(sl_cons, 15, 30);
  lv_obj_set_pos(sl_cons, 20, 50); lv_obj_set_size(sl_cons, 320, 16); style_slider(sl_cons);
  lv_obj_add_event_cb(sl_cons, cb_cons, LV_EVENT_VALUE_CHANGED, NULL);
  lv_obj_add_event_cb(sl_cons, cb_cons, LV_EVENT_RELEASED, NULL);
  // petites tuiles
  lv_obj_t *e = tuile(p, 20, 306, 112, 106);
  txt(e, IC_SUN, &f_ico18, C(0x8fc4ff), 12, 8); txt(e, "Dehors", &f_txt14, MU, 36, 10);
  lb_ext[1] = txt(e, "--", &f_num40, BL, 12, 40);
  lv_obj_t *n = tuile(p, 144, 306, 112, 106);
  txt(n, IC_WIND, &f_ico18, OR, 12, 8); txt(n, "NO AIR", &f_txt14, MU, 36, 10);
  sw_noair = lv_switch_create(n); lv_obj_set_pos(sw_noair, 12, 48); lv_obj_set_size(sw_noair, 70, 36);
  lv_obj_t *s = tuile(p, 268, 306, 112, 106);
  txt(s, IC_BED, &f_ico18, OR, 12, 8); txt(s, "SLEEP", &f_txt14, MU, 36, 10);
  lb_sleep_val = txt(s, "--:--", &f_txt28, MU, 12, 40);
  lb_sleep_sub = txt(s, "heure d'arrêt", &f_txt14, MU, 12, 78);
  lv_obj_add_event_cb(s, ouvrir_sleep, LV_EVENT_CLICKED, NULL);
  lv_obj_set_style_bg_color(sw_noair, TR, LV_PART_MAIN); lv_obj_set_style_bg_color(sw_noair, BL, LV_PART_KNOB);
  lv_obj_add_event_cb(sw_noair, cb_sw, LV_EVENT_VALUE_CHANGED, NULL);
  // flamme
  lv_obj_t *f = tuile(p, 400, 72, 380, 106);
  txt(f, IC_FLAME, &f_ico18, OR, 20, 11); txt(f, "Flamme", &f_txt16, MU, 46, 12);
  lb_fl_info = txt(f, "", &f_txt14, MU, 284, 78);
  for (int i = 0; i < 5; i++) {
    int h = 22 + i * 12;
    lv_obj_t *b = lv_obj_create(f);
    lv_obj_set_size(b, 38, h); lv_obj_set_pos(b, 20 + i * 48, 92 - h);
    lv_obj_set_style_radius(b, 7, 0); lv_obj_set_style_border_width(b, 0, 0); lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE); lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_ext_click_area(b, 5);
    lv_obj_add_event_cb(b, cb_barre, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    barre[i] = b;
  }
  lb_flnum = txt(f, "3", &f_num64, OR, 290, 14);
  // ventilos
  lv_obj_t *v = tuile(p, 400, 188, 380, 224);
  txt(v, IC_WIND, &f_ico18, OR, 20, 11); txt(v, "Ventilateurs", &f_txt16, MU, 46, 12);
  lb_vent_info = txt(v, "", &f_txt14, MU, 170, 14);
  for (int i = 0; i < 3; i++) {
    int y = 46 + i * 56; char t[8]; snprintf(t, sizeof t, "V%d", i + 1);
    txt(v, t, &f_txt18, SOFT, 20, y + 6);
    sl_vent[i] = lv_slider_create(v); lv_slider_set_range(sl_vent[i], 0, 5);
    lv_obj_set_pos(sl_vent[i], 60, y + 12); lv_obj_set_size(sl_vent[i], 170, 14); style_slider(sl_vent[i]); lv_obj_set_style_opa(sl_vent[i], 110, LV_STATE_DISABLED);
    lv_obj_add_event_cb(sl_vent[i], cb_vent, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)i);
    lv_obj_add_event_cb(sl_vent[i], cb_vent, LV_EVENT_RELEASED, (void *)(intptr_t)i);
    lb_vv[i] = txt_c(v, "3", &f_txt28, BL, 242, y, 36);
    pill_auto[i] = lv_btn_create(v);
    lv_obj_set_pos(pill_auto[i], 286, y + 2); lv_obj_set_size(pill_auto[i], 76, 36);
    lv_obj_set_style_radius(pill_auto[i], 18, 0); lv_obj_set_style_shadow_width(pill_auto[i], 0, 0);
    lv_obj_set_style_border_width(pill_auto[i], 1, 0); lv_obj_set_style_border_color(pill_auto[i], LN, 0);
    lv_obj_set_style_opa(pill_auto[i], 110, LV_STATE_DISABLED);
    lv_obj_t *l = lv_label_create(pill_auto[i]); lv_label_set_text(l, "AUTO");
    lv_obj_set_style_text_font(l, &f_txt14, 0); lv_obj_center(l);
    lv_obj_add_event_cb(pill_auto[i], cb_auto, LV_EVENT_CLICKED, (void *)(intptr_t)i);
  }
}

// ---------- page 2 : programmes + editeur ----------
static Prog PR[8] = {
  {"MATIN", 6, 30, 8, 30, 0x1F, 1, 40, true, 3, {7, 7, 7}},
  {"SOIR", 17, 0, 22, 30, 0x7F, 1, 42, true, 3, {7, 7, 7}},
  {"NUIT", 23, 0, 6, 0, 0x60, 2, 38, false, 3, {7, 7, 7}}};
static int nprog = 3, ed_idx = -1;

static uint32_t cfg_sale = 0;   // meme principe que le journal : ecriture differee, pour ne pas faire scintiller l'ecran
static void marquer_sale() { cfg_sale = millis() | 1; }
static bool g_import = false;   // une restauration est en cours : on n'ecrase plus les fichiers avec l'etat en memoire
static void sauver_config() {
  if (g_import) return;
  { File f = LittleFS.open("/reglages.bin", "w"); if (f) { uint32_t m = 0x52474C31; f.write((uint8_t *)&m, 4); f.write((uint8_t *)&R, sizeof R); f.close(); } }
  { File f = LittleFS.open("/etat.bin", "w"); if (f) { uint32_t m = 0x45544131; f.write((uint8_t *)&m, 4); f.write((uint8_t *)&E, sizeof E); f.close(); } }
  { File f = LittleFS.open("/prog.bin", "w"); if (f) { uint32_t m = 0x50524F32; f.write((uint8_t *)&m, 4); f.write((uint8_t *)&nprog, 4); f.write((uint8_t *)PR, sizeof PR); f.close(); } }
}
static void charger_config() {
  { File f = LittleFS.open("/reglages.bin", "r"); if (f) { uint32_t m = 0; f.read((uint8_t *)&m, 4); if (m == 0x52474C31) f.read((uint8_t *)&R, sizeof R); f.close(); } }
  { File f = LittleFS.open("/etat.bin", "r"); if (f) { uint32_t m = 0; f.read((uint8_t *)&m, 4); if (m == 0x45544131) f.read((uint8_t *)&E, sizeof E); f.close(); } }
  { File f = LittleFS.open("/prog.bin", "r"); if (f) {
      uint32_t m = 0; int n = 0; f.read((uint8_t *)&m, 4); f.read((uint8_t *)&n, 4);
      if (m == 0x50524F32 && n >= 0 && n <= 8) { nprog = n; f.read((uint8_t *)PR, sizeof PR); }
      else if (m == 0x50524F47 && n >= 0 && n <= 8) {   // ancienne sauvegarde : on garde les programmes, ventilos "ne pas toucher"
        ProgV1 o[8]; f.read((uint8_t *)o, sizeof o); nprog = n;
        for (int i = 0; i < n; i++) { memcpy(&PR[i], &o[i], sizeof(ProgV1)); PR[i].flamme = 3; PR[i].vent[0] = PR[i].vent[1] = PR[i].vent[2] = 7; }
      }
      f.close(); } }
}
// ---------- sauvegarde / restauration des reglages (fichier sur le PC ou le telephone, via la page web) ----------
// contenu : reglages (luminosite, ecran noir...) et programmes. Ni mot de passe, ni etat du poele.
struct EnteteSv { uint32_t magic, tailleR, taillePR; int32_t nprog; uint32_t somme; };
static uint32_t sv_somme(const uint8_t *d, size_t n) { uint32_t s = 0; for (size_t i = 0; i < n; i++) s = s * 31 + d[i]; return s; }
static esp_err_t web_sauvegarde(httpd_req_t *r) {
  const size_t n = sizeof(EnteteSv) + sizeof R + sizeof PR;
  uint8_t *b = (uint8_t *)malloc(n); if (!b) { httpd_resp_send_500(r); return ESP_FAIL; }
  EnteteSv h = {0x4D5A5331, (uint32_t)sizeof R, (uint32_t)sizeof PR, nprog, 0};
  memcpy(b + sizeof h, &R, sizeof R); memcpy(b + sizeof h + sizeof R, PR, sizeof PR);
  h.somme = sv_somme(b + sizeof h, n - sizeof h); memcpy(b, &h, sizeof h);
  httpd_resp_set_type(r, "application/octet-stream"); httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  httpd_resp_set_hdr(r, "Content-Disposition", "attachment; filename=\"mcz-reglages.bin\"");
  esp_err_t e = httpd_resp_send(r, (const char *)b, n); free(b); return e;
}
static esp_err_t web_restaurer(httpd_req_t *r) {
  const size_t n = sizeof(EnteteSv) + sizeof R + sizeof PR;
  if (r->content_len != n) { httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "Fichier non reconnu"); return ESP_FAIL; }
  uint8_t *b = (uint8_t *)malloc(n); if (!b) { httpd_resp_send_500(r); return ESP_FAIL; }
  size_t lu = 0;
  while (lu < n) { int k = httpd_req_recv(r, (char *)b + lu, n - lu); if (k <= 0) { free(b); httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "Fichier incomplet"); return ESP_FAIL; } lu += k; }
  EnteteSv h; memcpy(&h, b, sizeof h);
  if (h.magic != 0x4D5A5331 || h.tailleR != sizeof R || h.taillePR != sizeof PR || h.nprog < 0 || h.nprog > 8 || h.somme != sv_somme(b + sizeof h, n - sizeof h)) {
    free(b); httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "Fichier non reconnu"); return ESP_FAIL;
  }
  g_import = true;   // plus aucune ecriture de l'etat en memoire d'ici le redemarrage
  { File f = LittleFS.open("/reglages.bin", "w"); if (f) { uint32_t m = 0x52474C31; f.write((uint8_t *)&m, 4); f.write(b + sizeof h, sizeof R); f.close(); } }
  { File f = LittleFS.open("/prog.bin", "w"); if (f) { uint32_t m = 0x50524F32; int np = h.nprog; f.write((uint8_t *)&m, 4); f.write((uint8_t *)&np, 4); f.write(b + sizeof h + sizeof R, sizeof PR); f.close(); } }
  free(b);
  reboot_a = millis() + 1500;
  return web_json(r, "{\"ok\":true}");
}

static lv_obj_t *edl[4];
static int edv[4];   // h1, m1, h2, m2
static int edfl = 3, edvent[3] = {7, 7, 7};   // flamme (MAN) et ventilos du programme en cours d'edition
static lv_obj_t *pg_edit2, *ed2_l[4], *ed2_s[4];
static void ed2_maj() {
  for (int i = 0; i < 3; i++) { char t[4]; if (edvent[i] <= 5) snprintf(t, sizeof t, "%d", edvent[i]); else strcpy(t, edvent[i] == 6 ? "A" : "-"); lv_label_set_text(ed2_l[i], t); lv_slider_set_value(ed2_s[i], edvent[i], LV_ANIM_OFF); }
  char t[4]; snprintf(t, sizeof t, "%d", edfl); lv_label_set_text(ed2_l[3], t); lv_slider_set_value(ed2_s[3], edfl, LV_ANIM_OFF);
}
static void ed_maj() { for (int i = 0; i < 4; i++) { char t[4]; snprintf(t, sizeof t, "%02d", edv[i]); lv_label_set_text(edl[i], t); } }
static lv_obj_t *prog_liste, *pg_edit, *ed_j[7], *ed_mode, *ed_cons, *ed_lcons, *ed_titre, *ed_sup;

static void fermer_edit(lv_event_t *) { lv_obj_add_flag(pg_edit, LV_OBJ_FLAG_HIDDEN); }
static void remplir_prog();
static void ouvrir_edit_i(int i) {
  ed_idx = i;
  Prog q = (i >= 0) ? PR[i] : Prog{"", 7, 0, 9, 0, 0x1F, 1, 42, true, 3, {7, 7, 7}};
  edfl = q.flamme >= 1 && q.flamme <= 5 ? q.flamme : 3; for (int k = 0; k < 3; k++) edvent[k] = q.vent[k] <= 7 ? q.vent[k] : 7;
  edv[0] = q.h1; edv[1] = q.m1; edv[2] = q.h2; edv[3] = q.m2; ed_maj();
  for (int d = 0; d < 7; d++) {
    if (q.jours & (1 << d)) lv_obj_add_state(ed_j[d], LV_STATE_CHECKED); else lv_obj_clear_state(ed_j[d], LV_STATE_CHECKED);
  }
  lv_btnmatrix_set_btn_ctrl(ed_mode, q.mode, LV_BTNMATRIX_CTRL_CHECKED);
  for (int k = 0; k < 3; k++) if (k != q.mode) lv_btnmatrix_clear_btn_ctrl(ed_mode, k, LV_BTNMATRIX_CTRL_CHECKED);
  lv_slider_set_value(ed_cons, q.cons2 / 2, LV_ANIM_OFF);
  char t[12]; snprintf(t, sizeof t, "%d°", q.cons2 / 2); lv_label_set_text(ed_lcons, t);
  lv_label_set_text(ed_titre, i >= 0 ? "Modifier le programme" : "Nouveau programme");
  if (i >= 0) lv_obj_clear_flag(ed_sup, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(ed_sup, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(pg_edit, LV_OBJ_FLAG_HIDDEN);
}
static void cb_ouvrir_edit(lv_event_t *e) { ouvrir_edit_i((int)(intptr_t)lv_event_get_user_data(e)); }
static void cb_ed_cons(lv_event_t *e) {
  char t[12]; snprintf(t, sizeof t, "%d°", (int)lv_slider_get_value(lv_event_get_target(e))); lv_label_set_text(ed_lcons, t);
}
static void cb_ed_save(lv_event_t *) {
  Prog q; memset(&q, 0, sizeof q);
  q.h1 = edv[0]; q.m1 = edv[1]; q.h2 = edv[2]; q.m2 = edv[3];
  for (int d = 0; d < 7; d++) if (lv_obj_has_state(ed_j[d], LV_STATE_CHECKED)) q.jours |= 1 << d;
  uint32_t m = lv_btnmatrix_get_selected_btn(ed_mode); q.mode = m > 2 ? 1 : m;
  q.cons2 = lv_slider_get_value(ed_cons) * 2; q.actif = true;
  q.flamme = edfl; for (int k = 0; k < 3; k++) q.vent[k] = edvent[k];
  if (ed_idx >= 0) { strlcpy(q.nom, PR[ed_idx].nom, sizeof q.nom); q.actif = PR[ed_idx].actif; PR[ed_idx] = q; }
  else if (nprog < 8) { snprintf(q.nom, sizeof q.nom, "PROG %d", nprog + 1); PR[nprog++] = q; }
  Serial.printf("PROGRAMME %s %02d:%02d-%02d:%02d jours=%02X mode=%d consigne=%.1f\n", q.nom, q.h1, q.m1, q.h2, q.m2, q.jours, q.mode, q.cons2 / 2.0f);
  { char jt[44]; snprintf(jt, sizeof jt, ed_idx >= 0 ? "Programme %s modifié" : "Programme %s créé", q.nom); journal(5, jt); }
  marquer_sale(); remplir_prog(); lv_obj_add_flag(pg_edit, LV_OBJ_FLAG_HIDDEN);
}
static void cb_ed_sup(lv_event_t *) {
  if (ed_idx >= 0) { char jt[44]; snprintf(jt, sizeof jt, "Programme %s supprimé", PR[ed_idx].nom); journal(5, jt);
    for (int i = ed_idx; i < nprog - 1; i++) PR[i] = PR[i + 1]; nprog--; }
  marquer_sale(); remplir_prog(); lv_obj_add_flag(pg_edit, LV_OBJ_FLAG_HIDDEN);
}
static void cb_prog_sw(lv_event_t *e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  PR[i].actif = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
  { char jt[44]; snprintf(jt, sizeof jt, PR[i].actif ? "Programme %s activé" : "Programme %s désactivé", PR[i].nom); journal(5, jt); }
  marquer_sale(); remplir_prog();
}

static void remplir_prog() {
  lv_obj_clean(prog_liste);
  static const char *LJ[7] = {"L", "M", "M", "J", "V", "S", "D"};
  static const char *NM[3] = {"MAN", "AUTO", "ECO"};
  for (int k = 0; k < nprog; k++) {
    Prog &q = PR[k]; char b[24];
    lv_obj_t *t = tuile(prog_liste, 0, k * 92, 760, 84);
    lv_obj_add_event_cb(t, cb_ouvrir_edit, LV_EVENT_CLICKED, (void *)(intptr_t)k);
    capt(t, q.nom, MU, 18, 5);
    lv_color_t tc = q.actif ? BL : MU;
    snprintf(b, sizeof b, "%02d:%02d", q.h1, q.m1); txt(t, b, &f_num40, tc, 18, 30);
    txt(t, IC_RGT, &f_ico24, q.actif ? OR : MU, 138, 44);
    snprintf(b, sizeof b, "%02d:%02d", q.h2, q.m2); txt(t, b, &f_num40, tc, 176, 30);
    for (int d = 0; d < 7; d++) {
      bool on = q.jours & (1 << d);
      lv_obj_t *c = rond(t, 330 + d * 32, 34, 28, on ? (q.actif ? OR : C(0x5a4a1a)) : TR, on ? (q.actif ? OR : C(0x5a4a1a)) : TR, 0);
      lv_obj_set_style_shadow_width(c, 0, 0);
      txt_c(c, LJ[d], &f_txt14, on ? C(0x000000) : MU, 0, 5, 28);
    }
    snprintf(b, sizeof b, "%s %d°", NM[q.mode], q.cons2 / 2);
    txt(t, b, &f_txt18, q.actif ? OR : MU, 568, 34);
    lv_obj_t *sw = lv_switch_create(t); lv_obj_set_pos(sw, 680, 26); lv_obj_set_size(sw, 62, 36);
    lv_obj_set_style_bg_color(sw, TR, LV_PART_MAIN); lv_obj_set_style_bg_color(sw, OR, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, BL, LV_PART_KNOB);
    if (q.actif) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, cb_prog_sw, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)k);
  }
  if (nprog < 8) {
    lv_obj_t *n = lv_obj_create(prog_liste);
    lv_obj_set_pos(n, 0, nprog * 92); lv_obj_set_size(n, 760, 56);
    lv_obj_set_style_bg_opa(n, LV_OPA_TRANSP, 0); lv_obj_set_style_radius(n, 14, 0);
    lv_obj_set_style_border_width(n, 2, 0); lv_obj_set_style_border_color(n, C(0x4a3d12), 0);
    lv_obj_set_style_border_opa(n, LV_OPA_COVER, 0); lv_obj_set_style_pad_all(n, 0, 0);
    lv_obj_clear_flag(n, LV_OBJ_FLAG_SCROLLABLE);
    txt(n, IC_PLUS, &f_ico24, OR, 262, 14); txt(n, "Nouveau programme", &f_txt22, OR, 300, 12);
    lv_obj_add_event_cb(n, cb_ouvrir_edit, LV_EVENT_CLICKED, (void *)(intptr_t)-1);
  }
}

// ---- programmes vus depuis le telephone (meme liste PR que la tablette) ----
static int web_prog_json(char *o, int n) {
  int k = snprintf(o, n, "[");
  for (int i = 0; i < nprog; i++) {
    char nom[14]; strlcpy(nom, PR[i].nom, sizeof nom);
    for (char *q = nom; *q; q++) if (*q == '"' || *q == '\\') *q = ' ';
    k += snprintf(o + k, n - k, "%s{\"i\":%d,\"nom\":\"%s\",\"h1\":%d,\"m1\":%d,\"h2\":%d,\"m2\":%d,\"jours\":%d,\"mode\":%d,\"cons\":%d,\"fl\":%d,\"v\":[%d,%d,%d],\"actif\":%s}",
      i ? "," : "", i, nom, PR[i].h1, PR[i].m1, PR[i].h2, PR[i].m2, PR[i].jours, PR[i].mode, PR[i].cons2 / 2, PR[i].flamme, PR[i].vent[0], PR[i].vent[1], PR[i].vent[2], PR[i].actif ? "true" : "false");
  }
  snprintf(o + k, n - k, "]");
  return k;
}
// valeurs recues : "s,idx,h1,m1,h2,m2,jours,mode,cons,actif,nom" (idx -1 = nouveau), "d,idx" (supprimer), "a,idx,0|1" (activer)
static void web_prog_appliquer(const char *v) {
  int idx = -1;
  if (v[0] == 'd' && sscanf(v + 2, "%d", &idx) == 1) {
    if (idx >= 0 && idx < nprog) { char jt[44]; snprintf(jt, sizeof jt, "Programme %s supprimé", PR[idx].nom); journal(5, jt);
      for (int i = idx; i < nprog - 1; i++) PR[i] = PR[i + 1]; nprog--; }
  } else if (v[0] == 'a') {
    int ac = 0;
    if (sscanf(v + 2, "%d,%d", &idx, &ac) == 2 && idx >= 0 && idx < nprog) {
      PR[idx].actif = ac != 0;
      char jt[44]; snprintf(jt, sizeof jt, ac ? "Programme %s activé" : "Programme %s désactivé", PR[idx].nom); journal(5, jt);
    }
  } else if (v[0] == 's') {
    int h1, m1, h2, m2, j, mo, c, ac, fl, v1, v2, v3; char nom[14] = "";
    int n = sscanf(v + 2, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%13[^\n]", &idx, &h1, &m1, &h2, &m2, &j, &mo, &c, &ac, &fl, &v1, &v2, &v3, nom);
    if (n >= 13 && fl >= 1 && fl <= 5 && v1 >= 0 && v1 <= 7 && v2 >= 0 && v2 <= 7 && v3 >= 0 && v3 <= 7 && h1 >= 0 && h1 < 24 && h2 >= 0 && h2 < 24 && m1 >= 0 && m1 < 60 && m2 >= 0 && m2 < 60 && mo >= 0 && mo <= 2 && c >= 15 && c <= 30 && j > 0 && j <= 0x7F) {
      Prog q; memset(&q, 0, sizeof q);
      q.h1 = h1; q.m1 = m1; q.h2 = h2; q.m2 = m2; q.jours = j; q.mode = mo; q.cons2 = c * 2; q.actif = ac != 0; q.flamme = fl; q.vent[0] = v1; q.vent[1] = v2; q.vent[2] = v3;
      for (char *p = nom; *p; p++) if (*p == '"' || *p == '\\' || (uint8_t)*p < 32) *p = ' ';
      if (idx >= 0 && idx < nprog) { strlcpy(q.nom, nom[0] ? nom : PR[idx].nom, sizeof q.nom); PR[idx] = q; char jt[44]; snprintf(jt, sizeof jt, "Programme %s modifié", q.nom); journal(5, jt); }
      else if (nprog < 8) { if (nom[0]) strlcpy(q.nom, nom, sizeof q.nom); else snprintf(q.nom, sizeof q.nom, "PROG %d", nprog + 1); PR[nprog++] = q; char jt[44]; snprintf(jt, sizeof jt, "Programme %s créé", q.nom); journal(5, jt); }
    }
  }
  marquer_sale(); remplir_prog();
}

// ---- execution des programmes : a l'heure de debut la carte allume (mode, consigne, flamme, ventilos), a l'heure de fin elle eteint ----
// Seules les transitions comptent : au demarrage de la carte ou apres une modification de la liste, rien n'est declenche.
static bool prog_devrait(const Prog &p, const struct tm &t) {
  int now = t.tm_hour * 60 + t.tm_min, s = p.h1 * 60 + p.m1, e = p.h2 * 60 + p.m2;
  int auj = (t.tm_wday + 6) % 7, hier = (auj + 6) % 7;   // lundi = bit 0
  if (s == e) return false;
  if (s < e) return ((p.jours >> auj) & 1) && now >= s && now < e;
  return (((p.jours >> auj) & 1) && now >= s) || (((p.jours >> hier) & 1) && now < e);   // passe minuit
}
static void programmes_executer(const struct tm &t) {
  static bool prev[8]; static bool init = false; static int min_vue = -1; static uint32_t hash = 0;
  int minute = t.tm_hour * 60 + t.tm_min;
  uint32_t h = 2166136261u; for (size_t i = 0; i < sizeof PR; i++) { h ^= ((uint8_t *)PR)[i]; h *= 16777619u; } h ^= nprog;
  if (!init || h != hash) {                            // demarrage ou liste modifiee : on prend l'etat du moment, sans rien declencher
    hash = h; init = true; min_vue = minute;
    for (int i = 0; i < 8; i++) prev[i] = i < nprog && PR[i].actif && prog_devrait(PR[i], t);
    return;
  }
  if (minute == min_vue) return;
  min_vue = minute;
  for (int i = 0; i < nprog; i++) {
    bool d = PR[i].actif && prog_devrait(PR[i], t);
    if (d != prev[i]) {
      const Prog &p = PR[i];
      if (d) {
        E.marche = true; E.mode = p.mode; E.consigne2 = p.cons2;
        if (!E.noair) {
          if (p.mode == 0 && p.flamme >= 1 && p.flamme <= 5) E.flamme = p.flamme;
          for (int k = 0; k < 3; k++) { if (p.vent[k] == 6) E.vauto[k] = true; else if (p.vent[k] <= 5) { E.vauto[k] = false; E.vent[k] = p.vent[k]; } }
        }
        char jt[44]; snprintf(jt, sizeof jt, "Programme %s : démarrage", p.nom); journal(5, jt); ordre("programme demarrage");
      } else if (E.marche) {
        E.marche = false;
        char jt[44]; snprintf(jt, sizeof jt, "Programme %s : arrêt", p.nom); journal(5, jt); ordre("programme arret");
      }
      rafraichir();
    }
    prev[i] = d;
  }
}

static void page_prog(lv_obj_t *p) {
  entete(p, 2, nullptr);
  txt(p, IC_CAL, &f_ico24, OR, 150, 20); txt(p, "Programmes", &f_txt22, SOFT, 184, 20);
  prog_liste = lv_obj_create(p);
  lv_obj_set_pos(prog_liste, 20, 72); lv_obj_set_size(prog_liste, 760, 344);
  lv_obj_set_style_bg_opa(prog_liste, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(prog_liste, 0, 0);
  lv_obj_set_style_pad_all(prog_liste, 0, 0); lv_obj_set_scroll_dir(prog_liste, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(prog_liste, LV_SCROLLBAR_MODE_OFF);
  remplir_prog();
}

static lv_obj_t *roller(lv_obj_t *p, int x, bool heures, int pas = 5) {
  lv_obj_t *r = lv_roller_create(p);
  String o;
  if (heures) { for (int i = 0; i < 24; i++) { char b[6]; snprintf(b, sizeof b, "%02d%s", i, i < 23 ? "\n" : ""); o += b; } }
  else { int nn = 60 / pas; for (int i = 0; i < nn; i++) { char b[6]; snprintf(b, sizeof b, "%02d%s", i * pas, i < nn - 1 ? "\n" : ""); o += b; } }
  lv_roller_set_options(r, o.c_str(), LV_ROLLER_MODE_INFINITE);
  lv_roller_set_visible_row_count(r, 2);
  lv_obj_set_pos(r, x, 30); lv_obj_set_width(r, 110);
  lv_obj_set_style_bg_opa(r, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(r, 0, 0);
  lv_obj_set_style_text_font(r, &f_num40, 0); lv_obj_set_style_text_color(r, MU, 0);
  lv_obj_set_style_text_color(r, OR, LV_PART_SELECTED); lv_obj_set_style_bg_opa(r, LV_OPA_TRANSP, LV_PART_SELECTED);
  lv_obj_set_style_text_align(r, LV_TEXT_ALIGN_CENTER, 0);
  return r;
}
static void cb_ed_pm(lv_event_t *e) {
  int d = (int)(intptr_t)lv_event_get_user_data(e), k = d / 2; bool plus = (d % 2 == 0);
  int mod = (k % 2 == 0) ? 24 : 60, pas = (k % 2 == 0) ? 1 : 5;
  edv[k] = (edv[k] + (plus ? pas : mod - pas)) % mod; ed_maj();
}
static void ed_pm(lv_obj_t *p, int x, int y, bool plus, int k) {
  lv_obj_t *o = lv_obj_create(p);
  lv_obj_set_pos(o, x, y); lv_obj_set_size(o, 46, 48);
  lv_obj_set_style_bg_color(o, C(0x242424), 0); lv_obj_set_style_radius(o, 14, 0); lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_shadow_width(o, 0, 0); lv_obj_set_style_pad_all(o, 0, 0); lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scrollbar_mode(o, LV_SCROLLBAR_MODE_OFF);
  if (plus) txt_c(o, IC_PLUS, &f_ico24, OR, 0, 11, 46);
  else { lv_obj_t *m = lv_obj_create(o); lv_obj_set_size(m, 20, 4); lv_obj_set_pos(m, 13, 22); lv_obj_set_style_bg_color(m, OR, 0);
         lv_obj_set_style_radius(m, 2, 0); lv_obj_set_style_border_width(m, 0, 0); lv_obj_clear_flag(m, LV_OBJ_FLAG_CLICKABLE); }
  lv_obj_add_event_cb(o, cb_ed_pm, LV_EVENT_CLICKED, (void *)(intptr_t)(k * 2 + (plus ? 0 : 1)));
  lv_obj_add_event_cb(o, cb_ed_pm, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)(k * 2 + (plus ? 0 : 1)));
}
static void ed_bloc(lv_obj_t *t, int k0) {
  ed_pm(t, 10, 58, false, k0);     edl[k0] = txt_c(t, "00", &f_num40, OR, 56, 62, 56);   ed_pm(t, 114, 58, true, k0);
  txt_c(t, ":", &f_num40, MU, 160, 62, 50);
  ed_pm(t, 204, 58, false, k0 + 1); edl[k0 + 1] = txt_c(t, "00", &f_num40, OR, 250, 62, 56); ed_pm(t, 308, 58, true, k0 + 1);
}
static void fait_edit(lv_obj_t *ecran) {
  pg_edit = lv_obj_create(ecran);
  lv_obj_set_pos(pg_edit, 0, 0); lv_obj_set_size(pg_edit, LARGEUR, HAUTEUR);
  lv_obj_set_style_bg_color(pg_edit, C(0x000000), 0); lv_obj_set_style_radius(pg_edit, 0, 0);
  lv_obj_set_style_border_width(pg_edit, 0, 0); lv_obj_set_style_pad_all(pg_edit, 0, 0);
  lv_obj_clear_flag(pg_edit, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(pg_edit, LV_OBJ_FLAG_HIDDEN);
  ed_titre = txt(pg_edit, "Nouveau programme", &f_txt22, SOFT, 20, 18);
  lv_obj_t *a = tuile(pg_edit, 20, 72, 370, 126);
  txt(a, IC_CLOCK, &f_ico18, MU, 16, 8); capt(a, "DÉBUT", MU, 40, 10);
  ed_bloc(a, 0);
  lv_obj_t *b = tuile(pg_edit, 410, 72, 370, 126);
  txt(b, IC_CLOCK, &f_ico18, MU, 16, 8); capt(b, "FIN", MU, 40, 10);
  ed_bloc(b, 2);
  static const char *LJ[7] = {"LUN", "MAR", "MER", "JEU", "VEN", "SAM", "DIM"};
  for (int d = 0; d < 7; d++) {
    lv_obj_t *j = lv_btn_create(pg_edit); ed_j[d] = j;
    lv_obj_set_pos(j, 20 + d * 109, 208); lv_obj_set_size(j, 101, 56);
    lv_obj_add_flag(j, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_set_style_bg_color(j, TR, 0); lv_obj_set_style_bg_color(j, OR, LV_STATE_CHECKED);
    lv_obj_set_style_radius(j, 14, 0); lv_obj_set_style_shadow_width(j, 0, 0);
    lv_obj_t *l = lv_label_create(j); lv_label_set_text(l, LJ[d]); lv_obj_center(l);
    lv_obj_set_style_text_font(l, &f_txt18, 0); lv_obj_set_style_text_color(l, MU, 0);
    lv_obj_set_style_text_color(l, C(0x000000), LV_STATE_CHECKED);
    lv_obj_add_event_cb(j, [](lv_event_t *e) {
      lv_obj_t *j = lv_event_get_target(e), *l = lv_obj_get_child(j, 0);
      lv_obj_set_style_text_color(l, lv_obj_has_state(j, LV_STATE_CHECKED) ? C(0x000000) : MU, 0);
    }, LV_EVENT_VALUE_CHANGED, NULL);
  }
  lv_obj_t *m = tuile(pg_edit, 20, 272, 370, 130);
  txt(m, IC_FLAME, &f_ico18, OR, 16, 8); capt(m, "MODE", MU, 40, 10);
  static const char *MAP[] = {"MAN", "AUTO", "ECO", ""};
  ed_mode = lv_btnmatrix_create(m);
  lv_btnmatrix_set_map(ed_mode, MAP); lv_btnmatrix_set_btn_ctrl_all(ed_mode, LV_BTNMATRIX_CTRL_CHECKABLE);
  lv_btnmatrix_set_one_checked(ed_mode, true);
  lv_obj_set_pos(ed_mode, 14, 34); lv_obj_set_size(ed_mode, 340, 54);
  lv_obj_set_style_bg_opa(ed_mode, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(ed_mode, 0, 0);
  lv_obj_set_style_pad_all(ed_mode, 0, 0); lv_obj_set_style_pad_gap(ed_mode, 8, 0);
  lv_obj_set_style_bg_color(ed_mode, TR, LV_PART_ITEMS); lv_obj_set_style_text_color(ed_mode, MU, LV_PART_ITEMS);
  lv_obj_set_style_text_font(ed_mode, &f_txt18, LV_PART_ITEMS); lv_obj_set_style_radius(ed_mode, 14, LV_PART_ITEMS);
  lv_obj_set_style_shadow_width(ed_mode, 0, LV_PART_ITEMS); lv_obj_set_style_border_width(ed_mode, 0, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(ed_mode, OR, LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_text_color(ed_mode, C(0x000000), LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_t *vb = lv_btn_create(m);
  lv_obj_set_pos(vb, 14, 92); lv_obj_set_size(vb, 342, 32);
  lv_obj_set_style_bg_color(vb, TR, 0); lv_obj_set_style_radius(vb, 12, 0); lv_obj_set_style_shadow_width(vb, 0, 0);
  { lv_obj_t *l = lv_label_create(vb); lv_label_set_text(l, "Flamme et ventilos"); lv_obj_center(l); lv_obj_set_style_text_font(l, &f_txt16, 0); lv_obj_set_style_text_color(l, OR, 0); }
  lv_obj_add_event_cb(vb, [](lv_event_t *) { ed2_maj(); lv_obj_clear_flag(pg_edit2, LV_OBJ_FLAG_HIDDEN); }, LV_EVENT_CLICKED, NULL);
  lv_obj_t *c = tuile(pg_edit, 410, 272, 370, 130);
  txt(c, IC_TEMP, &f_ico18, OR, 16, 8); capt(c, "CONSIGNE", MU, 40, 10);
  ed_lcons = txt(c, "21°", &f_num40, OR, 16, 32);
  ed_cons = lv_slider_create(c); lv_slider_set_range(ed_cons, 15, 30);
  lv_obj_set_pos(ed_cons, 16, 92); lv_obj_set_size(ed_cons, 338, 16); style_slider(ed_cons);
  lv_obj_add_event_cb(ed_cons, cb_ed_cons, LV_EVENT_VALUE_CHANGED, NULL);
  // barre du bas
  lv_obj_t *bar = lv_obj_create(pg_edit);
  lv_obj_set_pos(bar, 0, 406); lv_obj_set_size(bar, LARGEUR, 62);
  lv_obj_set_style_bg_color(bar, SF, 0); lv_obj_set_style_radius(bar, 0, 0); lv_obj_set_style_border_width(bar, 0, 0);
  lv_obj_set_style_pad_all(bar, 0, 0); lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *an = lv_obj_create(bar); lv_obj_set_pos(an, 0, 0); lv_obj_set_size(an, 266, 62); lv_obj_set_style_pad_all(an, 0, 0); lv_obj_clear_flag(an, LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_scrollbar_mode(an, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_style_bg_opa(an, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(an, 0, 0); lv_obj_set_style_radius(an, 0, 0);
  txt_c(an, "Annuler", &f_txt22, SOFT, 0, 16, 266); lv_obj_add_event_cb(an, fermer_edit, LV_EVENT_CLICKED, NULL);
  ed_sup = lv_obj_create(bar); lv_obj_set_pos(ed_sup, 266, 0); lv_obj_set_size(ed_sup, 268, 62); lv_obj_set_style_pad_all(ed_sup, 0, 0); lv_obj_clear_flag(ed_sup, LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_scrollbar_mode(ed_sup, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_style_bg_opa(ed_sup, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(ed_sup, 0, 0); lv_obj_set_style_radius(ed_sup, 0, 0);
  txt_c(ed_sup, "Supprimer", &f_txt22, C(0xff6a5a), 0, 16, 268); lv_obj_add_event_cb(ed_sup, cb_ed_sup, LV_EVENT_CLICKED, NULL);
  lv_obj_t *sv = lv_obj_create(bar); lv_obj_set_pos(sv, 534, 0); lv_obj_set_size(sv, 266, 62); lv_obj_set_style_pad_all(sv, 0, 0); lv_obj_clear_flag(sv, LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_scrollbar_mode(sv, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_style_bg_color(sv, OR, 0); lv_obj_set_style_border_width(sv, 0, 0); lv_obj_set_style_radius(sv, 0, 0);
  txt_c(sv, "Enregistrer", &f_txt22, C(0x000000), 0, 16, 266); lv_obj_add_event_cb(sv, cb_ed_save, LV_EVENT_CLICKED, NULL);
}

// sous-page de l'editeur : flamme (MAN) et ventilos du programme
static void cb_ed2_sl(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e), v = lv_slider_get_value(lv_event_get_target(e));
  if (k < 3) edvent[k] = v; else edfl = v;
  char t[4]; if (k == 3 || v <= 5) snprintf(t, sizeof t, "%d", v); else strcpy(t, v == 6 ? "A" : "-");
  lv_label_set_text(ed2_l[k], t);
}
static void fait_edit2(lv_obj_t *ecran) {
  pg_edit2 = lv_obj_create(ecran);
  lv_obj_set_pos(pg_edit2, 0, 0); lv_obj_set_size(pg_edit2, LARGEUR, HAUTEUR);
  lv_obj_set_style_bg_color(pg_edit2, C(0x000000), 0); lv_obj_set_style_radius(pg_edit2, 0, 0);
  lv_obj_set_style_border_width(pg_edit2, 0, 0); lv_obj_set_style_pad_all(pg_edit2, 0, 0);
  lv_obj_clear_flag(pg_edit2, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(pg_edit2, LV_OBJ_FLAG_HIDDEN);
  txt(pg_edit2, "Flamme et ventilos du programme", &f_txt22, SOFT, 20, 18);
  for (int k = 0; k < 3; k++) {
    char nm[12]; snprintf(nm, sizeof nm, "VENTILO %d", k + 1);
    lv_obj_t *t = tuile(pg_edit2, 20 + k * 255, 72, 250, 170);
    capt(t, nm, MU, 16, 10);
    ed2_l[k] = txt_c(t, "-", &f_txt28, OR, 0, 44, 250);
    ed2_s[k] = lv_slider_create(t); lv_slider_set_range(ed2_s[k], 0, 7);
    lv_obj_set_pos(ed2_s[k], 20, 106); lv_obj_set_size(ed2_s[k], 210, 16); style_slider(ed2_s[k]);
    lv_obj_add_event_cb(ed2_s[k], cb_ed2_sl, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)k);
    txt_c(t, "0 à 5, A = auto, - = inchangé", &f_txt14, MU, 0, 138, 250);
  }
  lv_obj_t *f = tuile(pg_edit2, 20, 254, 760, 140);
  capt(f, "FLAMME (EN MODE MAN SEULEMENT)", MU, 16, 10);
  ed2_l[3] = txt_c(f, "3", &f_txt28, OR, 0, 42, 760);
  ed2_s[3] = lv_slider_create(f); lv_slider_set_range(ed2_s[3], 1, 5);
  lv_obj_set_pos(ed2_s[3], 40, 98); lv_obj_set_size(ed2_s[3], 680, 16); style_slider(ed2_s[3]);
  lv_obj_add_event_cb(ed2_s[3], cb_ed2_sl, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)3);
  lv_obj_t *bar = lv_obj_create(pg_edit2);
  lv_obj_set_pos(bar, 0, 406); lv_obj_set_size(bar, LARGEUR, 62);
  lv_obj_set_style_bg_color(bar, OR, 0); lv_obj_set_style_radius(bar, 0, 0); lv_obj_set_style_border_width(bar, 0, 0);
  lv_obj_set_style_pad_all(bar, 0, 0); lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  txt_c(bar, "OK", &f_txt22, C(0x000000), 0, 16, LARGEUR);
  lv_obj_add_event_cb(bar, [](lv_event_t *) { lv_obj_add_flag(pg_edit2, LV_OBJ_FLAG_HIDDEN); }, LV_EVENT_CLICKED, NULL);
}

// ---------- page 3 : exterieur ----------
static void page_ext(lv_obj_t *p) {
  entete(p, 3, nullptr);
  txt(p, IC_SUN, &f_ico24, OR, 150, 20); txt(p, "Extérieur", &f_txt22, SOFT, 184, 20);
  lv_obj_t *a = tuile(p, 20, 72, 270, 130); lueur(a, 0x6ab7ff, 0x50a0ff, 0x0f2036);
  txt(a, IC_SUN, &f_ico18, C(0x8fc4ff), 16, 10); capt(a, "EXTÉRIEUR", C(0x8fc4ff), 40, 12);
  ext_halo = rond(a, 0, 0, 2, C(0x000000), C(0x000000), 0); lv_obj_add_flag(ext_halo, LV_OBJ_FLAG_HIDDEN);   // plus de rond bleu derriere l'icone
  ext_ico = txt_c(a, IC_CLOUD, &f_ico56, C(0x9fd0ff), 196, 40, 64);
  lv_obj_add_flag(ext_ico, LV_OBJ_FLAG_HIDDEN);
  lb_ext[2] = txt(a, "--", &f_num64, C(0xe6f3ff), 14, 32);
  lb_deg3 = txt(a, "°C", &f_txt22, C(0x7fa6cf), 130, 50);
  ext_cond = txt(a, "", &f_txt16, SOFT, 16, 100);

  // quatre petites cartes
  static const char *cap[4] = {"HUMIDITÉ", "PRESSION", "AIR", "SOLEIL"};
  const char *ico[4] = {IC_DROP, IC_GAUGE, IC_WIND, IC_SUN};
  uint32_t cc[4] = {0x8fc4ff, 0xffb000, 0x3ddc97, 0xffb000};
  for (int i = 0; i < 4; i++) {
    lv_obj_t *t = tuile(p, 20 + (i % 2) * 140, 212 + (i / 2) * 106, 130, i < 2 ? 96 : 98);
    txt(t, ico[i], &f_ico18, C(cc[i]), 10, 8); capt(t, cap[i], MU, 34, 10);
    lv_obj_set_style_text_font(lv_obj_get_child(t, 1), &f_txt14, 0);
    ext_val[i] = txt(t, "--", i == 3 ? &f_txt22 : &f_txt28, i == 3 ? C(0xffd27a) : BL, 10, i == 3 ? 28 : 30);
    ext_sub[i] = txt(t, "", &f_txt14, SOFT, 10, i == 2 ? 76 : i == 3 ? 76 : 68);
    if (i == 2) {
      lb_air_lvl = txt(t, "", &f_txt14, C(0x3ddc97), 52, 38);
      static const uint32_t gc[3] = {0x3ddc97, 0xffb000, 0xe5604c}; static const int gw[3] = {36, 32, 40};
      int gx = 10; for (int g = 0; g < 3; g++) { lv_obj_t *q = lv_obj_create(t); lv_obj_set_pos(q, gx, 64); lv_obj_set_size(q, gw[g] - 2, 5);
        lv_obj_set_style_bg_color(q, C(gc[g]), 0); lv_obj_set_style_radius(q, 2, 0); lv_obj_set_style_border_width(q, 0, 0); lv_obj_clear_flag(q, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE); gx += gw[g]; }
      air_mark = lv_obj_create(t); lv_obj_set_size(air_mark, 3, 11); lv_obj_set_pos(air_mark, 10, 61);
      lv_obj_set_style_bg_color(air_mark, C(0xffffff), 0); lv_obj_set_style_radius(air_mark, 1, 0); lv_obj_set_style_border_width(air_mark, 0, 0);
      lv_obj_clear_flag(air_mark, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(air_mark, LV_OBJ_FLAG_HIDDEN);
    }
    if (i == 3) lb_sol2 = txt(t, "--", &f_txt22, C(0xff8a4c), 10, 50);
  }

  // heure par heure : defile avec le doigt dans cette bande seulement
  lv_obj_t *h = tuile(p, 300, 72, 480, 112);
  txt(h, IC_CLOCK, &f_ico18, MU, 14, 6); capt(h, "HEURE PAR HEURE", MU, 38, 8);
  ext_h = lv_obj_create(h);
  lv_obj_set_pos(ext_h, 0, 28); lv_obj_set_size(ext_h, 478, 82);
  lv_obj_set_style_bg_opa(ext_h, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(ext_h, 0, 0);
  lv_obj_set_style_pad_all(ext_h, 0, 0); lv_obj_set_style_radius(ext_h, 0, 0);
  lv_obj_set_scroll_dir(ext_h, LV_DIR_HOR); lv_obj_set_scrollbar_mode(ext_h, LV_SCROLLBAR_MODE_OFF);
  txt_c(ext_h, "Prévisions non disponibles", &f_txt18, MU, 0, 28, 478);

  // 7 prochains jours
  lv_obj_t *d = tuile(p, 300, 194, 480, 222);
  txt(d, IC_CAL, &f_ico18, MU, 14, 6); capt(d, "7 PROCHAINS JOURS", MU, 38, 8);
  ext_j = lv_obj_create(d);
  lv_obj_set_pos(ext_j, 0, 28); lv_obj_set_size(ext_j, 478, 192);
  lv_obj_set_style_bg_opa(ext_j, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(ext_j, 0, 0);
  lv_obj_set_style_pad_all(ext_j, 0, 0); lv_obj_clear_flag(ext_j, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  txt_c(ext_j, "Prévisions non disponibles", &f_txt18, MU, 0, 70, 478);
}

// ---------- sous-page SLEEP : heure d'extinction ----------
static lv_obj_t *pg_sleep, *sl_lh, *sl_lm, *sl_off;
static int sl_h = 23, sl_m = 30;
static void sl_maj() { char t[4]; snprintf(t, sizeof t, "%02d", sl_h); lv_label_set_text(sl_lh, t); snprintf(t, sizeof t, "%02d", sl_m); lv_label_set_text(sl_lm, t); }
static void ouvrir_sleep(lv_event_t *) {
  sl_h = E.sleep_h; sl_m = E.sleep_m; sl_maj();
  if (E.sleep_) lv_obj_clear_flag(sl_off, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(sl_off, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(pg_sleep, LV_OBJ_FLAG_HIDDEN);
}
static void cb_sl_pm(lv_event_t *e) {
  int k = (int)(intptr_t)lv_event_get_user_data(e);
  if (k == 0) sl_h = (sl_h + 1) % 24; else if (k == 1) sl_h = (sl_h + 23) % 24;
  else if (k == 2) sl_m = (sl_m + 10) % 60; else sl_m = (sl_m + 50) % 60;
  sl_maj();
}
static void cb_sleep_non(lv_event_t *) { lv_obj_add_flag(pg_sleep, LV_OBJ_FLAG_HIDDEN); }
static void cb_sleep_ok(lv_event_t *) {
  E.sleep_h = sl_h; E.sleep_m = sl_m; E.sleep_ = true;
  char t[44]; snprintf(t, sizeof t, "SLEEP : arrêt à %02d:%02d", E.sleep_h, E.sleep_m); journal(4, t);
  rafraichir(); lv_obj_add_flag(pg_sleep, LV_OBJ_FLAG_HIDDEN);
}
static void cb_sleep_off(lv_event_t *) { E.sleep_ = false; journal(4, "SLEEP annulé"); rafraichir(); lv_obj_add_flag(pg_sleep, LV_OBJ_FLAG_HIDDEN); }
static void bt_pm(lv_obj_t *p, int x, int y, bool plus, int k) {
  lv_obj_t *o = lv_obj_create(p);
  lv_obj_set_pos(o, x, y); lv_obj_set_size(o, 110, 48);
  lv_obj_set_style_bg_color(o, C(0x242424), 0); lv_obj_set_style_radius(o, 14, 0); lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_shadow_width(o, 0, 0); lv_obj_set_style_pad_all(o, 0, 0); lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  if (plus) txt_c(o, IC_PLUS, &f_ico24, OR, 0, 10, 110);
  else { lv_obj_t *m = lv_obj_create(o); lv_obj_set_size(m, 26, 4); lv_obj_set_pos(m, 42, 22); lv_obj_set_style_bg_color(m, OR, 0);
         lv_obj_set_style_radius(m, 2, 0); lv_obj_set_style_border_width(m, 0, 0); lv_obj_clear_flag(m, LV_OBJ_FLAG_CLICKABLE); }
  lv_obj_add_event_cb(o, cb_sl_pm, LV_EVENT_CLICKED, (void *)(intptr_t)k);
  lv_obj_add_event_cb(o, cb_sl_pm, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)k);
}
static void fait_sleep(lv_obj_t *ecran) {
  pg_sleep = lv_obj_create(ecran);
  lv_obj_set_pos(pg_sleep, 0, 0); lv_obj_set_size(pg_sleep, LARGEUR, HAUTEUR);
  lv_obj_set_style_bg_color(pg_sleep, C(0x000000), 0); lv_obj_set_style_radius(pg_sleep, 0, 0);
  lv_obj_set_style_border_width(pg_sleep, 0, 0); lv_obj_set_style_pad_all(pg_sleep, 0, 0);
  lv_obj_clear_flag(pg_sleep, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(pg_sleep, LV_OBJ_FLAG_HIDDEN);
  txt(pg_sleep, IC_BED, &f_ico24, OR, 20, 18); txt(pg_sleep, "SLEEP : éteindre le poêle à une heure précise", &f_txt22, SOFT, 56, 18);
  lv_obj_t *a = tuile(pg_sleep, 190, 70, 420, 236);
  txt(a, IC_CLOCK, &f_ico18, MU, 16, 10); capt(a, "HEURE D'EXTINCTION", MU, 40, 12);
  bt_pm(a, 50, 40, true, 0);  bt_pm(a, 260, 40, true, 2);
  sl_lh = txt_c(a, "23", &f_num64, OR, 50, 96, 110); sl_lm = txt_c(a, "30", &f_num64, OR, 260, 96, 110);
  txt_c(a, ":", &f_num40, MU, 160, 104, 100);
  bt_pm(a, 50, 172, false, 1); bt_pm(a, 260, 172, false, 3);
  txt_c(pg_sleep, "À cette heure, la carte éteint le poêle (minutes par pas de 10).", &f_txt16, MU, 0, 316, LARGEUR);
  lv_obj_t *bar = lv_obj_create(pg_sleep);
  lv_obj_set_pos(bar, 0, 406); lv_obj_set_size(bar, LARGEUR, 62);
  lv_obj_set_style_bg_color(bar, SF, 0); lv_obj_set_style_radius(bar, 0, 0); lv_obj_set_style_border_width(bar, 0, 0);
  lv_obj_set_style_pad_all(bar, 0, 0); lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *an = lv_obj_create(bar); lv_obj_set_pos(an, 0, 0); lv_obj_set_size(an, 266, 62); lv_obj_set_style_pad_all(an, 0, 0); lv_obj_clear_flag(an, LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_scrollbar_mode(an, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_style_bg_opa(an, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(an, 0, 0); lv_obj_set_style_radius(an, 0, 0);
  txt_c(an, "Annuler", &f_txt22, SOFT, 0, 16, 266); lv_obj_add_event_cb(an, cb_sleep_non, LV_EVENT_CLICKED, NULL);
  sl_off = lv_obj_create(bar); lv_obj_set_pos(sl_off, 266, 0); lv_obj_set_size(sl_off, 268, 62); lv_obj_set_style_pad_all(sl_off, 0, 0); lv_obj_clear_flag(sl_off, LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_scrollbar_mode(sl_off, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_style_bg_opa(sl_off, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(sl_off, 0, 0); lv_obj_set_style_radius(sl_off, 0, 0);
  txt_c(sl_off, "Désactiver SLEEP", &f_txt22, C(0xff6a5a), 0, 16, 268); lv_obj_add_event_cb(sl_off, cb_sleep_off, LV_EVENT_CLICKED, NULL);
  lv_obj_t *ok = lv_obj_create(bar); lv_obj_set_pos(ok, 534, 0); lv_obj_set_size(ok, 266, 62); lv_obj_set_style_pad_all(ok, 0, 0); lv_obj_clear_flag(ok, LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_scrollbar_mode(ok, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_style_bg_color(ok, OR, 0); lv_obj_set_style_border_width(ok, 0, 0); lv_obj_set_style_radius(ok, 0, 0);
  txt_c(ok, "Valider", &f_txt22, C(0x000000), 0, 16, 266); lv_obj_add_event_cb(ok, cb_sleep_ok, LV_EVENT_CLICKED, NULL);
}

// ---------- sous-page VEILLE : delai avant retour a l'accueil + luminosite de nuit ----------
static lv_obj_t *pg_veille, *mat_veille, *sw_nuit, *lh1, *lm1, *lh2, *lm2, *sl_nlumi, *lb_nlumi_v;
static int ve_h1, ve_m1, ve_h2, ve_m2;
static const int VD[5] = {0, 1, 2, 5, 10};
static void ve_maj_heures() {
  char t[4]; snprintf(t, sizeof t, "%02d", ve_h1); lv_label_set_text(lh1, t);
  snprintf(t, sizeof t, "%02d", ve_m1); lv_label_set_text(lm1, t);
  snprintf(t, sizeof t, "%02d", ve_h2); lv_label_set_text(lh2, t);
  snprintf(t, sizeof t, "%02d", ve_m2); lv_label_set_text(lm2, t);
}
static void cb_ve_pm(lv_event_t *e) {
  int d = (int)(intptr_t)lv_event_get_user_data(e); int k = d / 2; bool plus = (d % 2 == 0);
  int mod = (k % 2 == 0) ? 24 : 60, pas = (k % 2 == 0) ? 1 : 10;
  int *v = k == 0 ? &ve_h1 : k == 1 ? &ve_m1 : k == 2 ? &ve_h2 : &ve_m2;
  *v = (*v + (plus ? pas : mod - pas)) % mod; ve_maj_heures();
}
static void ve_pm(lv_obj_t *p, int x, int y, bool plus, int k) {
  lv_obj_t *o = lv_obj_create(p);
  lv_obj_set_pos(o, x, y); lv_obj_set_size(o, 46, 44);
  lv_obj_set_style_bg_color(o, C(0x242424), 0); lv_obj_set_style_radius(o, 12, 0); lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_shadow_width(o, 0, 0); lv_obj_set_style_pad_all(o, 0, 0); lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scrollbar_mode(o, LV_SCROLLBAR_MODE_OFF);
  if (plus) txt_c(o, IC_PLUS, &f_ico24, OR, 0, 9, 46);
  else { lv_obj_t *m = lv_obj_create(o); lv_obj_set_size(m, 18, 4); lv_obj_set_pos(m, 14, 20); lv_obj_set_style_bg_color(m, OR, 0);
         lv_obj_set_style_radius(m, 2, 0); lv_obj_set_style_border_width(m, 0, 0); lv_obj_clear_flag(m, LV_OBJ_FLAG_CLICKABLE); }
  lv_obj_add_event_cb(o, cb_ve_pm, LV_EVENT_CLICKED, (void *)(intptr_t)(k * 2 + (plus ? 0 : 1)));
  lv_obj_add_event_cb(o, cb_ve_pm, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)(k * 2 + (plus ? 0 : 1)));
}
static void cb_ve_nlumi(lv_event_t *e) { char t[8]; snprintf(t, sizeof t, "%d %%", (int)lv_slider_get_value(lv_event_get_target(e))); lv_label_set_text(lb_nlumi_v, t); }
static void maj_veille_aff() {
  char t[32];
  if (R.veille_min == 0) snprintf(t, sizeof t, "Jamais");
  else snprintf(t, sizeof t, R.nuit_auto ? "%d min + nuit" : "%d min", R.veille_min);
  lv_label_set_text(lb_veille_val, t);
}
static void ouvrir_veille(lv_event_t *) {
  int idx = 0; for (int i = 0; i < 5; i++) if (VD[i] == R.veille_min) idx = i;
  lv_btnmatrix_set_btn_ctrl(mat_veille, idx, LV_BTNMATRIX_CTRL_CHECKED);
  for (int i = 0; i < 5; i++) if (i != idx) lv_btnmatrix_clear_btn_ctrl(mat_veille, i, LV_BTNMATRIX_CTRL_CHECKED);
  if (R.nuit_auto) lv_obj_add_state(sw_nuit, LV_STATE_CHECKED); else lv_obj_clear_state(sw_nuit, LV_STATE_CHECKED);
  ve_h1 = R.nuit_h1; ve_m1 = R.nuit_m1; ve_h2 = R.nuit_h2; ve_m2 = R.nuit_m2; ve_maj_heures();
  lv_slider_set_value(sl_nlumi, R.nuit_lumi, LV_ANIM_OFF);
  char t[8]; snprintf(t, sizeof t, "%d %%", R.nuit_lumi); lv_label_set_text(lb_nlumi_v, t);
  lv_obj_clear_flag(pg_veille, LV_OBJ_FLAG_HIDDEN);
}
static void cb_ve_annuler(lv_event_t *) { lv_obj_add_flag(pg_veille, LV_OBJ_FLAG_HIDDEN); }
static void cb_ve_valider(lv_event_t *) {
  uint32_t sel = lv_btnmatrix_get_selected_btn(mat_veille); R.veille_min = sel < 5 ? VD[sel] : 2;
  R.nuit_auto = lv_obj_has_state(sw_nuit, LV_STATE_CHECKED);
  R.nuit_h1 = ve_h1; R.nuit_m1 = ve_m1; R.nuit_h2 = ve_h2; R.nuit_m2 = ve_m2;
  R.nuit_lumi = lv_slider_get_value(sl_nlumi);
  maj_veille_aff(); g_dernier_contact = millis(); marquer_sale();
  lv_obj_add_flag(pg_veille, LV_OBJ_FLAG_HIDDEN);
}
static void fait_veille(lv_obj_t *ecran) {
  pg_veille = lv_obj_create(ecran);
  lv_obj_set_pos(pg_veille, 0, 0); lv_obj_set_size(pg_veille, LARGEUR, HAUTEUR);
  lv_obj_set_style_bg_color(pg_veille, C(0x000000), 0); lv_obj_set_style_radius(pg_veille, 0, 0);
  lv_obj_set_style_border_width(pg_veille, 0, 0); lv_obj_set_style_pad_all(pg_veille, 0, 0);
  lv_obj_clear_flag(pg_veille, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(pg_veille, LV_OBJ_FLAG_HIDDEN);
  txt(pg_veille, IC_MOON, &f_ico24, OR, 20, 18); txt(pg_veille, "Veille et luminosité de nuit", &f_txt22, SOFT, 56, 18);

  lv_obj_t *bn = tuile(pg_veille, 560, 8, 220, 50); lv_obj_add_event_cb(bn, ouvrir_noir, LV_EVENT_CLICKED, NULL);
  txt_c(bn, "Écran éteint", &f_txt16, OR, 0, 14, 220);
  lv_obj_t *d = tuile(pg_veille, 150, 70, 500, 80);
  txt(d, IC_CLOCK, &f_ico18, MU, 16, 10); capt(d, "RETOUR À L'ACCUEIL APRÈS", MU, 40, 12);
  static const char *MD[] = {"Jamais", "1 min", "2 min", "5 min", "10 min", ""};
  mat_veille = lv_btnmatrix_create(d); lv_btnmatrix_set_map(mat_veille, MD); lv_btnmatrix_set_btn_ctrl_all(mat_veille, LV_BTNMATRIX_CTRL_CHECKABLE);
  lv_btnmatrix_set_one_checked(mat_veille, true); lv_obj_set_pos(mat_veille, 16, 36); lv_obj_set_size(mat_veille, 468, 36);
  lv_obj_set_style_bg_opa(mat_veille, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(mat_veille, 0, 0);
  lv_obj_set_style_pad_all(mat_veille, 0, 0); lv_obj_set_style_pad_gap(mat_veille, 6, 0);
  lv_obj_set_style_bg_color(mat_veille, TR, LV_PART_ITEMS); lv_obj_set_style_text_color(mat_veille, MU, LV_PART_ITEMS);
  lv_obj_set_style_text_font(mat_veille, &f_txt14, LV_PART_ITEMS); lv_obj_set_style_radius(mat_veille, 10, LV_PART_ITEMS);
  lv_obj_set_style_shadow_width(mat_veille, 0, LV_PART_ITEMS); lv_obj_set_style_border_width(mat_veille, 0, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(mat_veille, OR, LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_text_color(mat_veille, C(0x000000), LV_PART_ITEMS | LV_STATE_CHECKED);

  lv_obj_t *n = tuile(pg_veille, 150, 164, 500, 212);
  txt(n, IC_MOON, &f_ico18, OR, 16, 10); capt(n, "LUMINOSITÉ AUTOMATIQUE LA NUIT", MU, 40, 12);
  sw_nuit = lv_switch_create(n); lv_obj_set_pos(sw_nuit, 436, 8); lv_obj_set_size(sw_nuit, 60, 34);
  lv_obj_set_style_bg_color(sw_nuit, TR, LV_PART_MAIN); lv_obj_set_style_bg_color(sw_nuit, BL, LV_PART_KNOB);
  lv_obj_set_style_bg_color(sw_nuit, OR, LV_PART_INDICATOR | LV_STATE_CHECKED);
  txt(n, "De", &f_txt16, MU, 20, 50);
  ve_pm(n, 50, 42, false, 0); lh1 = txt_c(n, "22", &f_num40, OR, 100, 40, 60); ve_pm(n, 164, 42, true, 0);
  txt_c(n, ":", &f_num40, MU, 212, 40, 20);
  ve_pm(n, 236, 42, false, 1); lm1 = txt_c(n, "00", &f_num40, OR, 286, 40, 60); ve_pm(n, 350, 42, true, 1);
  txt(n, "à", &f_txt16, MU, 20, 108);
  ve_pm(n, 50, 100, false, 2); lh2 = txt_c(n, "07", &f_num40, OR, 100, 98, 60); ve_pm(n, 164, 100, true, 2);
  txt_c(n, ":", &f_num40, MU, 212, 98, 20);
  ve_pm(n, 236, 100, false, 3); lm2 = txt_c(n, "00", &f_num40, OR, 286, 98, 60); ve_pm(n, 350, 100, true, 3);
  txt(n, "Luminosité la nuit", &f_txt16, MU, 20, 162);
  sl_nlumi = lv_slider_create(n); lv_slider_set_range(sl_nlumi, 1, 100);
  lv_obj_set_pos(sl_nlumi, 20, 188); lv_obj_set_size(sl_nlumi, 340, 16); style_slider(sl_nlumi);
  lv_obj_add_event_cb(sl_nlumi, cb_ve_nlumi, LV_EVENT_VALUE_CHANGED, NULL);
  lb_nlumi_v = txt(n, "20 %", &f_txt18, OR, 380, 182);

  lv_obj_t *bar = lv_obj_create(pg_veille);
  lv_obj_set_pos(bar, 0, 424); lv_obj_set_size(bar, LARGEUR, 56);
  lv_obj_set_style_bg_color(bar, SF, 0); lv_obj_set_style_radius(bar, 0, 0); lv_obj_set_style_border_width(bar, 0, 0);
  lv_obj_set_style_pad_all(bar, 0, 0); lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *an = lv_obj_create(bar); lv_obj_set_pos(an, 0, 0); lv_obj_set_size(an, 400, 56);
  lv_obj_set_style_bg_opa(an, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(an, 0, 0); lv_obj_set_style_radius(an, 0, 0);
  lv_obj_set_style_pad_all(an, 0, 0); lv_obj_clear_flag(an, LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_scrollbar_mode(an, LV_SCROLLBAR_MODE_OFF);
  txt_c(an, "Annuler", &f_txt22, SOFT, 0, 14, 400); lv_obj_add_event_cb(an, cb_ve_annuler, LV_EVENT_CLICKED, NULL);
  lv_obj_t *ok = lv_obj_create(bar); lv_obj_set_pos(ok, 400, 0); lv_obj_set_size(ok, 400, 56);
  lv_obj_set_style_bg_color(ok, OR, 0); lv_obj_set_style_border_width(ok, 0, 0); lv_obj_set_style_radius(ok, 0, 0);
  lv_obj_set_style_pad_all(ok, 0, 0); lv_obj_clear_flag(ok, LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_scrollbar_mode(ok, LV_SCROLLBAR_MODE_OFF);
  txt_c(ok, "Valider", &f_txt22, C(0x000000), 0, 14, 400); lv_obj_add_event_cb(ok, cb_ve_valider, LV_EVENT_CLICKED, NULL);
  maj_veille_aff();
}

// ---------- sous-page Ecran eteint (depuis Veille) ----------
static lv_obj_t *pg_noir, *sw_noir_n, *sw_noir_j, *mat_reveil;
static const int RVS[3] = {10, 30, 60};
static void ouvrir_noir(lv_event_t *) {
  if (R.noir_nuit) lv_obj_add_state(sw_noir_n, LV_STATE_CHECKED); else lv_obj_clear_state(sw_noir_n, LV_STATE_CHECKED);
  if (R.noir_jour) lv_obj_add_state(sw_noir_j, LV_STATE_CHECKED); else lv_obj_clear_state(sw_noir_j, LV_STATE_CHECKED);
  int idx = 1; for (int i = 0; i < 3; i++) if (RVS[i] == R.reveil_s) idx = i;
  for (int i = 0; i < 3; i++) { if (i == idx) lv_btnmatrix_set_btn_ctrl(mat_reveil, i, LV_BTNMATRIX_CTRL_CHECKED); else lv_btnmatrix_clear_btn_ctrl(mat_reveil, i, LV_BTNMATRIX_CTRL_CHECKED); }
  lv_obj_clear_flag(pg_noir, LV_OBJ_FLAG_HIDDEN);
}
static void cb_noir_annuler(lv_event_t *) { lv_obj_add_flag(pg_noir, LV_OBJ_FLAG_HIDDEN); }
static void cb_noir_valider(lv_event_t *) {
  R.noir_nuit = lv_obj_has_state(sw_noir_n, LV_STATE_CHECKED); R.noir_jour = lv_obj_has_state(sw_noir_j, LV_STATE_CHECKED);
  uint32_t sel = lv_btnmatrix_get_selected_btn(mat_reveil); if (sel < 3) R.reveil_s = RVS[sel];
  g_dernier_contact = millis(); marquer_sale();
  lv_obj_add_flag(pg_noir, LV_OBJ_FLAG_HIDDEN);
}
static lv_obj_t *sw_style(lv_obj_t *p, int x, int y) {
  lv_obj_t *w = lv_switch_create(p); lv_obj_set_pos(w, x, y); lv_obj_set_size(w, 60, 34);
  lv_obj_set_style_bg_color(w, TR, LV_PART_MAIN); lv_obj_set_style_bg_color(w, BL, LV_PART_KNOB);
  lv_obj_set_style_bg_color(w, OR, LV_PART_INDICATOR | LV_STATE_CHECKED);
  return w;
}
static void fait_noir(lv_obj_t *ecran) {
  pg_noir = lv_obj_create(ecran);
  lv_obj_set_pos(pg_noir, 0, 0); lv_obj_set_size(pg_noir, LARGEUR, HAUTEUR);
  lv_obj_set_style_bg_color(pg_noir, C(0x000000), 0); lv_obj_set_style_radius(pg_noir, 0, 0);
  lv_obj_set_style_border_width(pg_noir, 0, 0); lv_obj_set_style_pad_all(pg_noir, 0, 0);
  lv_obj_clear_flag(pg_noir, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(pg_noir, LV_OBJ_FLAG_HIDDEN);
  txt(pg_noir, IC_MOON, &f_ico24, OR, 20, 18); txt(pg_noir, "Écran éteint", &f_txt22, SOFT, 56, 18);
  lv_obj_t *t = tuile(pg_noir, 100, 66, 600, 320);
  txt(t, "Éteindre l'écran la nuit", &f_txt18, BL, 20, 24); sw_noir_n = sw_style(t, 520, 16);
  txt(t, "Après le délai ci-dessous, sans toucher", &f_txt14, MU, 20, 50);
  txt(t, "Éteindre aussi en journée", &f_txt18, BL, 20, 100); sw_noir_j = sw_style(t, 520, 92);
  txt(t, "Après le délai de veille (si la veille n'est pas sur Jamais)", &f_txt14, MU, 20, 126);
  txt(t, "Allumé après un toucher, la nuit", &f_txt18, BL, 20, 176);
  static const char *MRV[] = {"10 s", "30 s", "1 min", ""};
  mat_reveil = lv_btnmatrix_create(t); lv_btnmatrix_set_map(mat_reveil, MRV); lv_btnmatrix_set_btn_ctrl_all(mat_reveil, LV_BTNMATRIX_CTRL_CHECKABLE);
  lv_btnmatrix_set_one_checked(mat_reveil, true); lv_obj_set_pos(mat_reveil, 20, 210); lv_obj_set_size(mat_reveil, 560, 44);
  lv_obj_set_style_bg_opa(mat_reveil, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(mat_reveil, 0, 0);
  lv_obj_set_style_pad_all(mat_reveil, 0, 0); lv_obj_set_style_pad_gap(mat_reveil, 8, 0);
  lv_obj_set_style_bg_color(mat_reveil, TR, LV_PART_ITEMS); lv_obj_set_style_text_color(mat_reveil, MU, LV_PART_ITEMS);
  lv_obj_set_style_text_font(mat_reveil, &f_txt16, LV_PART_ITEMS); lv_obj_set_style_radius(mat_reveil, 10, LV_PART_ITEMS);
  lv_obj_set_style_shadow_width(mat_reveil, 0, LV_PART_ITEMS); lv_obj_set_style_border_width(mat_reveil, 0, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(mat_reveil, OR, LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_text_color(mat_reveil, C(0x000000), LV_PART_ITEMS | LV_STATE_CHECKED);
  txt(t, "Le premier toucher rallume seulement l'écran, il ne commande rien.", &f_txt14, SOFT, 20, 276);
  lv_obj_t *bar = lv_obj_create(pg_noir);
  lv_obj_set_pos(bar, 0, 406); lv_obj_set_size(bar, LARGEUR, 62);
  lv_obj_set_style_bg_color(bar, SF, 0); lv_obj_set_style_radius(bar, 0, 0); lv_obj_set_style_border_width(bar, 0, 0);
  lv_obj_set_style_pad_all(bar, 0, 0); lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *an = lv_obj_create(bar); lv_obj_set_pos(an, 0, 0); lv_obj_set_size(an, 400, 62);
  lv_obj_set_style_bg_opa(an, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(an, 0, 0); lv_obj_set_style_radius(an, 0, 0);
  lv_obj_set_style_pad_all(an, 0, 0); lv_obj_clear_flag(an, LV_OBJ_FLAG_SCROLLABLE);
  txt_c(an, "Annuler", &f_txt22, SOFT, 0, 18, 400); lv_obj_add_event_cb(an, cb_noir_annuler, LV_EVENT_CLICKED, NULL);
  lv_obj_t *ok = lv_obj_create(bar); lv_obj_set_pos(ok, 400, 0); lv_obj_set_size(ok, 400, 62);
  lv_obj_set_style_bg_color(ok, OR, 0); lv_obj_set_style_border_width(ok, 0, 0); lv_obj_set_style_radius(ok, 0, 0);
  lv_obj_set_style_pad_all(ok, 0, 0); lv_obj_clear_flag(ok, LV_OBJ_FLAG_SCROLLABLE);
  txt_c(ok, "Valider", &f_txt22, C(0x000000), 0, 18, 400); lv_obj_add_event_cb(ok, cb_noir_valider, LV_EVENT_CLICKED, NULL);
}

// ---------- sous-page AVANCE : version, redemarrer, vider l'historique ----------
// ---------- radio CC1101 (etape 1 : verification du cablage, aucune emission) ----------
// Branchement (voir le schema) : SCK IO5, MISO IO4, MOSI IO6, CSN IO8, GDO0 IO2.
static SPIClass radio_spi(FSPI);
static const int R_SCK = 5, R_MISO = 4, R_MOSI = 6, R_CSN = 8, R_GDO0 = 2;
static int radio_partnum = -1, radio_version = -1;
static lv_obj_t *lb_radio;
static void cc_attendre() { uint32_t t = millis(); while (digitalRead(R_MISO) == HIGH && millis() - t < 100) {} }   // le CC1101 baisse MISO quand il est pret
static uint8_t cc_lire_etat(uint8_t reg) {   // registre d'etat : acces 0xC0
  digitalWrite(R_CSN, LOW); cc_attendre();
  radio_spi.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  radio_spi.transfer(reg | 0xC0); uint8_t v = radio_spi.transfer(0);
  radio_spi.endTransaction(); digitalWrite(R_CSN, HIGH);
  return v;
}
static void cc_reg(uint8_t a, uint8_t v);
static bool radio_ok() { return radio_version == 0x14 || radio_version == 0x04 || radio_version == 0x17; }
static void radio_init() {
  pinMode(R_CSN, OUTPUT); digitalWrite(R_CSN, HIGH); pinMode(R_GDO0, INPUT);
  radio_spi.begin(R_SCK, R_MISO, R_MOSI, -1);
  // remise a zero du CC1101, comme la v1 (sequence du fabricant)
  digitalWrite(R_CSN, LOW); delayMicroseconds(10); digitalWrite(R_CSN, HIGH); delayMicroseconds(60);
  digitalWrite(R_CSN, LOW); cc_attendre();
  radio_spi.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0)); radio_spi.transfer(0x30); radio_spi.endTransaction();   // SRES
  cc_attendre(); digitalWrite(R_CSN, HIGH); delay(5);
  radio_partnum = cc_lire_etat(0x30); radio_version = cc_lire_etat(0x31);
  Serial.printf("CC1101 : partnum 0x%02X, version 0x%02X -> %s\n", radio_partnum, radio_version, radio_ok() ? "OK" : "PAS DE REPONSE");
  if (radio_ok()) {   // frequence du poele : 434,5 MHz
    uint32_t mot = (uint32_t)(434.5 * 65536.0 / 26.0 + 0.5);
    cc_reg(0x0D, (mot >> 16) & 0xFF); cc_reg(0x0E, (mot >> 8) & 0xFF); cc_reg(0x0F, mot & 0xFF);
    cc_reg(0x18, 0x14);   // MCSM0 : calibration automatique du synthetiseur de frequence (la v1 le faisait ; sans cela l'emission part sur une frequence imprecise)
  }
}

// ---------- sonde de temperature DHT22 (lecture reprise de la v1) ----------
// Branchee sur la prise UART1-OUT : donnees sur IO20, alimentation 3V3 et GND de la meme prise.
// Tache sur le coeur 0 (l'ecran tourne sur le coeur 1) : la lecture coupe les interruptions de ce coeur seulement.
static const int DHT_PIN = 20;
// Alimentation de la sonde par IO19 (meme prise UART1-OUT, fil "+" sur IO19-RX1 au lieu de 3V3) : une DHT22 figee
// ne repart qu'en lui coupant le courant. Sans ce fil, IO19 reste simplement a l'etat haut, sans effet.
static const int DHT_ALIM = 19;
static bool dht_niveau(int niveau, uint32_t maxUs) {
  uint32_t t0 = micros();
  while (digitalRead(DHT_PIN) != niveau) { if (micros() - t0 > maxUs) return false; }
  return true;
}
static bool dht_lire(float &t, float &h) {   // une lecture brute (40 bits) ; false si muet ou somme fausse
  uint8_t d[5] = {0, 0, 0, 0, 0};
  pinMode(DHT_PIN, OUTPUT); digitalWrite(DHT_PIN, LOW); delay(2);
  noInterrupts();
  pinMode(DHT_PIN, INPUT_PULLUP);
  bool ok = dht_niveau(LOW, 200) && dht_niveau(HIGH, 150) && dht_niveau(LOW, 150);
  for (int i = 0; ok && i < 40; i++) {
    if (!dht_niveau(HIGH, 100)) { ok = false; break; }
    uint32_t t0 = micros();
    if (!dht_niveau(LOW, 150)) { ok = false; break; }
    d[i / 8] <<= 1;
    if (micros() - t0 > 50) d[i / 8] |= 1;
  }
  interrupts();
  if (!ok || (((d[0] + d[1] + d[2] + d[3]) & 0xFF) != d[4])) return false;
  h = ((d[0] << 8) | d[1]) / 10.0f;
  t = (((d[2] & 0x7F) << 8) | d[3]) / 10.0f; if (d[2] & 0x80) t = -t;
  return true;
}
static float dht_mediane(const float *v, int n) {
  float c[5]; for (int i = 0; i < n; i++) c[i] = v[i];
  for (int i = 1; i < n; i++) { float x = c[i]; int j = i - 1; while (j >= 0 && c[j] > x) { c[j + 1] = c[j]; j--; } c[j + 1] = x; }
  return c[n / 2];
}
static void tache_dht(void *) {
  float hist[5], hhist[5]; int n = 0, pos = 0, rejets = 0, echecs = 0; float derniere = NAN;
  pinMode(DHT_ALIM, OUTPUT); digitalWrite(DHT_ALIM, HIGH);   // alimente la sonde (si son "+" est sur IO19)
  pinMode(DHT_PIN, INPUT_PULLUP);
  vTaskDelay(pdMS_TO_TICKS(3000));
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(5000));
    float t, h;
    if (!dht_lire(t, h)) {
      if (++echecs == 1 || echecs % 12 == 0) Serial.printf("SONDE : lecture impossible (%d)\n", echecs);
      if (echecs % 24 == 0) {   // muette depuis 2 minutes : on note l'etat de la ligne, puis on lui coupe le courant 3 s
        pinMode(DHT_PIN, INPUT_PULLUP); delay(2);
        g_dht_niv = digitalRead(DHT_PIN) ? 1 : 0; g_dht_n = echecs; g_dht_evt = 1;
        pinMode(DHT_PIN, OUTPUT); digitalWrite(DHT_PIN, LOW);      // donnees a 0 aussi : la sonde ne s'alimente pas par la ligne
        digitalWrite(DHT_ALIM, LOW); vTaskDelay(pdMS_TO_TICKS(3000));
        digitalWrite(DHT_ALIM, HIGH); pinMode(DHT_PIN, INPUT_PULLUP);
        vTaskDelay(pdMS_TO_TICKS(2000));                           // la DHT22 demande 1 a 2 s apres mise sous tension
      }
      continue;
    }
    if (echecs >= 24) { g_dht_n = echecs; g_dht_evt = 2; }
    echecs = 0;
    if (t < -10 || t > 45 || h < 0 || h > 100) { rejets++; Serial.printf("SONDE : valeur rejetee %.1f\n", t); continue; }
    if (!isnan(derniere) && fabsf(t - derniere) > 3.0f && rejets < 4) { rejets++; Serial.printf("SONDE : saut rejete %.1f\n", t); continue; }
    rejets = 0; derniere = t;
    hist[pos] = t; hhist[pos] = h; pos = (pos + 1) % 5; if (n < 5) n++;
    if (n >= 3) { sonde_brut = dht_mediane(hist, n); sonde_temp = sonde_brut + R.corr / 10.0f; sonde_hum = dht_mediane(hhist, n); sonde_quand = millis(); sonde_ok = true; }
    Serial.printf("SONDE : %.1f C, %.1f %%\n", t, h);
  }
}

// ---------- emission des trames MCZ (calcul et envoi repris de la v1) ----------
static void cc_cmd(uint8_t c) {
  digitalWrite(R_CSN, LOW); cc_attendre();
  radio_spi.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0)); radio_spi.transfer(c); radio_spi.endTransaction();
  digitalWrite(R_CSN, HIGH);
}
static void cc_reg(uint8_t a, uint8_t v) {
  digitalWrite(R_CSN, LOW); cc_attendre();
  radio_spi.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0)); radio_spi.transfer(a); radio_spi.transfer(v); radio_spi.endTransaction();
  digitalWrite(R_CSN, HIGH);
}
static void cc_patable(const uint8_t *v, int n) {
  digitalWrite(R_CSN, LOW); cc_attendre();
  radio_spi.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0)); radio_spi.transfer(0x3E | 0x40); for (int i = 0; i < n; i++) radio_spi.transfer(v[i]); radio_spi.endTransaction();
  digitalWrite(R_CSN, HIGH);
}
// Seul endroit qui emet vraiment. Appele uniquement si EMISSION_OK (emission autorisee et autotest 12/12).
static void radio_emettre(const uint16_t *d, int n) {
  cc_cmd(0x36);                       // IDLE
  { uint32_t mot = (uint32_t)(434.5 * 65536.0 / 26.0 + 0.5); cc_reg(0x0D, (mot >> 16) & 0xFF); cc_reg(0x0E, (mot >> 8) & 0xFF); cc_reg(0x0F, mot & 0xFF); }
  cc_reg(0x18, 0x14);                 // calibration automatique en passant en TX
  cc_reg(0x10, 0xF6); cc_reg(0x11, 0x83); cc_reg(0x12, 0x30);   // debit ~2,4 kbauds, OOK
  cc_reg(0x08, 0x32); cc_reg(0x02, 0x2E); cc_reg(0x22, 0x11);   // mode serie asynchrone, GDO0 = entree, OOK
  const uint8_t pa[8] = {0x00, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}; cc_patable(pa, 8);
  pinMode(R_GDO0, OUTPUT); digitalWrite(R_GDO0, LOW);
  cc_cmd(0x35); delay(3);             // TX, calibration
  // Les impulsions sont produites par le peripherique RMT de la puce, a la microseconde pres :
  // le processeur (occupe aussi par l'ecran) n'intervient plus dans le minutage. 192 symboles de reserve
  // = plus de 70 ms de marge pour recharger la suite, largement assez.
  static rmt_data_t sy[460]; int ns = 0;
  for (int i = 0; i < n && ns < 460; i += 2, ns++) {
    sy[ns].level0 = 1; sy[ns].duration0 = d[i];
    sy[ns].level1 = 0; sy[ns].duration1 = i + 1 < n ? d[i + 1] : 0;
  }
  bool ok = rmtInit(R_GDO0, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_4, 1000000);
  if (ok) { rmtSetEOT(R_GDO0, LOW); ok = rmtWrite(R_GDO0, sy, ns, 3000); rmtDeinit(R_GDO0); }
  pinMode(R_GDO0, OUTPUT); digitalWrite(R_GDO0, LOW);
  cc_cmd(0x36); pinMode(R_GDO0, INPUT);
  { const char *q = g_qui; g_qui = "Carte"; journalf(5, ok ? "Radio : envoyé (%d impulsions)" : "Radio : ÉCHEC d'envoi (%d)", n); g_qui = q; }
}

static int rd_x[18], rd_y[18];       // etat suppose du poele (bits de la derniere trame)
static bool rd_ok = false;
static uint32_t rd_dern = 0;

static void rd_base_depuis(const char *const *mots, int *x, int *y) {
  int xb[12];
  for (int m = 3; m < 7; m++) {
    mcz_cumulBrut(mots[m], xb);
    for (int i = 0; i < 9; i++) { if (m == 3) x[i] = xb[i]; else if (m == 4) x[9 + i] = xb[i]; else if (m == 5) y[i] = xb[i]; else y[9 + i] = xb[i]; }
  }
}
static int rd_mode_voulu() { return !E.marche ? 2 : (E.mode == 0 ? 0 : E.mode == 1 ? 6 : 4); }
static int rd_vent_voulu(int i) { return E.vauto[i] ? 6 : E.vent[i]; }

// Autotest au demarrage : calcul seulement, rien n'est emis
static void radio_autotest() {
  int justes = 0;
  for (int k = 0; k < NB_VECTEURS; k++) {
    const VecteurTest &v = VECTEURS[k];
    int x[18], y[18], x2[18], y2[18]; char mots[7][13];
    rd_base_depuis(v.a, x, y);
    bool ok = mcz_changer(x, y, (ChampMCZ)v.champ, v.valeur, x2, y2);
    // blocs 4 a 7 seulement : les blocs 1 a 3 sont l'adresse, propre a chaque telecommande
    if (ok) { mcz_mots_depuis(x2, y2, mots); for (int m = 3; m < 7; m++) if (strcmp(mots[m], v.b[m]) != 0) ok = false; }
    if (ok) justes++;
  }
  g_autotest_ok = (justes == NB_VECTEURS);
  Serial.printf("AUTOTEST generateur : %d/%d ; EMISSION : %s\n", justes, NB_VECTEURS, EMISSION_OK ? "AUTORISEE" : "BLOQUEE");
  if (!g_autotest_ok) { const char *q = g_qui; g_qui = "Carte"; journalf(5, "Autotest radio %d/%d : émission bloquée", justes, NB_VECTEURS); g_qui = q; }
}

// Etat suppose au demarrage = etat memorise de l'ecran (aucun ordre renvoye au poele)
static void radio_base() {
  rd_base_depuis(VECTEURS[0].a, rd_x, rd_y);
  struct { ChampMCZ c; int v; } l[5] = {{CH_MODE, rd_mode_voulu()}, {CH_FLAMME, E.flamme}, {CH_FAN1, rd_vent_voulu(0)}, {CH_FAN2, rd_vent_voulu(1)}, {CH_FAN3, rd_vent_voulu(2)}};
  for (int k = 0; k < 5; k++) { int x2[18], y2[18]; if (mcz_changer(rd_x, rd_y, l[k].c, l[k].v, x2, y2)) for (int i = 0; i < 18; i++) { rd_x[i] = x2[i]; rd_y[i] = y2[i]; } }
  rd_ok = true;
}

// Appele dans loop() : compare l'etat voulu (ecran, telephone) a l'etat suppose du poele, et envoie UN changement a la fois
static void radio_sync() {
  if (!radio_ok()) return;
  if (!rd_ok) { radio_base(); return; }
  if (rd_dern && millis() - rd_dern < 3000) return;          // au plus une trame toutes les 3 s
  // NO AIR (mesure sur la vraie telecommande) : 5 min apres l'activation, une trame silencieuse coupe les 3 ventilos ;
  // a la sortie, une trame remet les ventilos voulus (avec bip)
  static bool na_vu = false, na_coupe = false; static uint32_t na_debut = 0, na_sortie = 0;
  if (E.noair && !na_vu) { na_vu = true; na_debut = millis(); Serial.println("RADIO : NO AIR, coupure des ventilos dans 5 min"); }
  if (!E.noair && na_vu) { na_vu = false; na_sortie = millis(); }
  if (rd_mode_voulu() != 2 && mcz_valeur(rd_x, CH_MODE) == rd_mode_voulu()) {
    int f[3] = {0, 0, 0}; bool drap = false, faire = false;
    if (E.noair && !na_coupe && millis() - na_debut >= 300000UL) { faire = true; na_coupe = true; }
    else if (!E.noair && na_coupe && millis() - na_sortie >= 8000UL) { for (int i = 0; i < 3; i++) f[i] = rd_vent_voulu(i); drap = true; faire = true; na_coupe = false; }
    if (faire) {
      int a[18], b[18], c[18], d[18], e[18], g[18];
      rd_dern = millis();
      if (mcz_changer(rd_x, rd_y, CH_FAN1, f[0], a, b) && mcz_changer(a, b, CH_FAN2, f[1], c, d) && mcz_changer(c, d, CH_FAN3, f[2], e, g)) {
        mcz_drapeau(e, g, drap ? 1 : 0);
        if (EMISSION_OK) {
          char mots[7][13]; static char flux[260]; static uint16_t imp[900];
          mcz_mots_depuis(e, g, mots);
          int nu = mcz_unites(mots, flux), ni = mcz_durees(flux, nu, 5, imp, 900);
          radio_emettre(imp, ni);
        }
        Serial.printf("RADIO : NO AIR ventilos %d/%d/%d (%s)\n", f[0], f[1], f[2], EMISSION_OK ? "envoye" : "BLOQUE");
        for (int i = 0; i < 18; i++) { rd_x[i] = e[i]; rd_y[i] = g[i]; }
      }
      return;
    }
  }
  ChampMCZ ch = CH_MODE; int val = 0; bool besoin = false;
  int mv = rd_mode_voulu();
  if (mcz_valeur(rd_x, CH_MODE) != mv) { ch = CH_MODE; val = mv; besoin = true; }
  else if (mv != 2) {                                       // eteint : rien d'autre
    // la flamme ne se regle qu'en MAN ; en NO AIR elle vaut 1 (comme la vraie telecommande), la flamme d'avant revient a la sortie
    if (mv == 0 && mcz_valeur(rd_x, CH_FLAMME) != E.flamme) { ch = CH_FLAMME; val = E.flamme; besoin = true; }
    else if (!E.noair) for (int i = 0; i < 3 && !besoin; i++) {   // en NO AIR, les ventilateurs sont geres plus haut (coupure a 5 min)
      ChampMCZ c = i == 0 ? CH_FAN1 : i == 1 ? CH_FAN2 : CH_FAN3;
      if (mcz_valeur(rd_x, c) != rd_vent_voulu(i)) { ch = c; val = rd_vent_voulu(i); besoin = true; }
    }
  }
  if (!besoin) return;
  int x2[18], y2[18];
  rd_dern = millis();
  if (!mcz_changer(rd_x, rd_y, ch, val, x2, y2)) { Serial.printf("RADIO : valeur inconnue (champ %d, %d)\n", (int)ch, val); return; }
  mcz_drapeau(x2, y2, 1);                                    // action d'utilisateur : le poele confirme par un bip
  if (EMISSION_OK) {
    char mots[7][13]; static char flux[260]; static uint16_t imp[900];
    mcz_mots_depuis(x2, y2, mots);
    int nu = mcz_unites(mots, flux), ni = mcz_durees(flux, nu, 5, imp, 900);
    radio_emettre(imp, ni);
  }
  Serial.printf("RADIO : champ %d = %d (%s)\n", (int)ch, val, EMISSION_OK ? "envoye" : "BLOQUE, rien emis");
  for (int i = 0; i < 18; i++) { rd_x[i] = x2[i]; rd_y[i] = y2[i]; }
}

// ---------- thermostat (modes AUTO et ECO) : meme regle que la v1, mesuree sur la vraie telecommande ----------
// Toutes les minutes : consigne au-dessus de la temperature entiere (virgule ignoree) -> flamme +1, sinon -1 (de 1 a 5).
// La trame est renvoyee au moins toutes les 20 min. ECO : arret apres 20 min a la consigne, rallumage a consigne-2
// (5 min au moins apres l'arret). Envois automatiques : sans bip (drapeau 0).
// SECURITE : inactif tant qu'il n'y a pas de mesure de sonde recente (voir sonde_valide).
static void radio_thermo() {
  static bool actif = false, aEnvoyer = false, ecoVeille = false, ecoPrec = false, nuitPrec = false;
  static int puis = 3; static uint32_t prochain = 0, dernierEnvoi = 0, ecoTenue = 0, ecoArretT = 0;
  bool ok = EMISSION_OK && radio_ok() && rd_ok && E.marche && (E.mode == 1 || E.mode == 2) && mcz_valeur(rd_x, CH_MODE) == rd_mode_voulu();
  if (!ok) { actif = false; aEnvoyer = false; return; }
  if (!actif) {
    actif = true; puis = mcz_valeur(rd_x, CH_FLAMME);
    ecoVeille = (E.mode == 2 && puis == 0); ecoArretT = millis(); ecoTenue = 0;
    if (puis < 1 && !ecoVeille) puis = 1;
    if (puis > 5) puis = 5;
    prochain = millis() + 5000; dernierEnvoi = millis();
    Serial.printf("THERMO : actif, puissance de depart %d\n", puis);
  }
  bool nuit = E.noair;
  if (nuit != nuitPrec) {
    nuitPrec = nuit; prochain = millis() + 60000UL;
    if (nuit) puis = 1; else { puis = mcz_valeur(rd_x, CH_FLAMME); if (puis < 1) puis = 1; if (puis > 5) puis = 5; }
  }
  bool capteurOk = sonde_valide();
  float consigne = E.consigne2 / 2.0f;
  bool eco = (E.mode == 2);
  if (eco != ecoPrec) {
    ecoPrec = eco; ecoTenue = 0;
    if (!eco && ecoVeille) { ecoVeille = false; puis = 1; aEnvoyer = true; prochain = millis() + 60000UL; }
  }
  if (eco && !nuit && capteurOk) {
    int t = (int)floorf(sonde_temp);
    if (!ecoVeille) {
      if (!(consigne > (float)t)) { if (ecoTenue == 0) ecoTenue = millis(); } else ecoTenue = 0;
      if (ecoTenue != 0 && millis() - ecoTenue >= 1200000UL) { ecoVeille = true; puis = 0; aEnvoyer = true; ecoArretT = millis(); Serial.println("THERMO : ECO arret"); }
    } else if (millis() - ecoArretT >= 300000UL && (float)t <= consigne - 2.0f) {
      ecoVeille = false; ecoTenue = 0; puis = 3; aEnvoyer = true; prochain = millis() + 60000UL; Serial.println("THERMO : ECO rallumage");
    }
  }
  if (nuit) puis = 1;
  else if (!ecoVeille && capteurOk && (long)(millis() - prochain) >= 0) {
    prochain = millis() + 60000UL;
    int t = (int)floorf(sonde_temp);
    int cible = puis + ((consigne > (float)t) ? 1 : -1);
    if (cible < 1) cible = 1; if (cible > 5) cible = 5;
    Serial.printf("THERMO : temp %.1f (retenue %d) consigne %.1f puissance %d -> %d\n", sonde_temp, t, consigne, puis, cible);
    if (cible != puis) { puis = cible; aEnvoyer = true; }
  }
  if (!ecoVeille && millis() - dernierEnvoi >= 1200000UL) aEnvoyer = true;
  if (aEnvoyer && (rd_dern == 0 || millis() - rd_dern >= 3000)) {
    int x2[18], y2[18];
    if (mcz_changer(rd_x, rd_y, CH_FLAMME, puis, x2, y2)) {
      mcz_drapeau(x2, y2, 0);
      char mots[7][13]; static char flux[260]; static uint16_t imp[900];
      mcz_mots_depuis(x2, y2, mots);
      int nu = mcz_unites(mots, flux), ni = mcz_durees(flux, nu, 5, imp, 900);
      radio_emettre(imp, ni);
      rd_dern = millis();
      Serial.printf("THERMO : emission puissance %d\n", puis);
      if (puis >= 1 && puis <= 5 && E.flamme != puis) { E.flamme = puis; rafraichir(); }   // l'ecran et la page web montrent la puissance demandee par le thermostat
      for (int i = 0; i < 18; i++) { rd_x[i] = x2[i]; rd_y[i] = y2[i]; }
    }
    dernierEnvoi = millis(); aEnvoyer = false;
  }
}

static lv_obj_t *pg_avance, *av_confirm, *av_confirm_txt;
static void ouvrir_diag(lv_event_t *);
static int av_action = 0;   // 0 rien, 1 redemarrer, 2 vider l'historique
static void ouvrir_avance(lv_event_t *) { lv_obj_add_flag(av_confirm, LV_OBJ_FLAG_HIDDEN); av_action = 0; lv_obj_clear_flag(pg_avance, LV_OBJ_FLAG_HIDDEN); }
static void cb_av_fermer(lv_event_t *) { lv_obj_add_flag(pg_avance, LV_OBJ_FLAG_HIDDEN); }
static void cb_av_redemarrer_demande(lv_event_t *) {
  av_action = 1; lv_label_set_text(av_confirm_txt, "Redémarrer la carte maintenant ?"); lv_obj_clear_flag(av_confirm, LV_OBJ_FLAG_HIDDEN);
}
static void cb_av_vider_demande(lv_event_t *) {
  av_action = 2; lv_label_set_text(av_confirm_txt, "Effacer tout l'historique ? Impossible à annuler."); lv_obj_clear_flag(av_confirm, LV_OBJ_FLAG_HIDDEN);
}
static void cb_av_annuler(lv_event_t *) { lv_obj_add_flag(av_confirm, LV_OBJ_FLAG_HIDDEN); av_action = 0; }
static void cb_av_confirmer(lv_event_t *) {
  if (av_action == 1) { courbe_sauve(); ESP.restart(); }
  else if (av_action == 2) { jnb = 0; journal(5, "Historique vidé"); remplir_hist(); }
  lv_obj_add_flag(av_confirm, LV_OBJ_FLAG_HIDDEN); av_action = 0;
}
static void fait_avance(lv_obj_t *ecran) {
  pg_avance = lv_obj_create(ecran);
  lv_obj_set_pos(pg_avance, 0, 0); lv_obj_set_size(pg_avance, LARGEUR, HAUTEUR);
  lv_obj_set_style_bg_color(pg_avance, C(0x000000), 0); lv_obj_set_style_radius(pg_avance, 0, 0);
  lv_obj_set_style_border_width(pg_avance, 0, 0); lv_obj_set_style_pad_all(pg_avance, 0, 0);
  lv_obj_clear_flag(pg_avance, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(pg_avance, LV_OBJ_FLAG_HIDDEN);
  txt(pg_avance, IC_SET, &f_ico24, OR, 20, 18); txt(pg_avance, "Avancé", &f_txt22, SOFT, 56, 18);

  lv_obj_t *v = tuile(pg_avance, 150, 62, 500, 80);
  txt(v, IC_SET, &f_ico18, MU, 16, 10); capt(v, "VERSION DU FIRMWARE", MU, 40, 12);
  txt(v, "Compilé le " __DATE__ " à " __TIME__, &f_txt16, BL, 16, 32);
  lb_radio = txt(v, "Radio : pas encore testée", &f_txt14, SOFT, 16, 56);

  lv_obj_t *re = tuile(pg_avance, 150, 146, 500, 80);
  txt(re, IC_SET, &f_ico18, OR, 16, 10); capt(re, "REDÉMARRER LA CARTE", MU, 40, 12);
  lv_obj_t *br = lv_obj_create(re); lv_obj_set_pos(br, 350, 18); lv_obj_set_size(br, 134, 46);
  lv_obj_set_style_bg_color(br, C(0x242424), 0); lv_obj_set_style_radius(br, 12, 0); lv_obj_set_style_border_width(br, 0, 0);
  lv_obj_set_style_shadow_width(br, 0, 0); lv_obj_set_style_pad_all(br, 0, 0); lv_obj_clear_flag(br, LV_OBJ_FLAG_SCROLLABLE);
  txt_c(br, "Redémarrer", &f_txt16, OR, 0, 14, 134); lv_obj_add_event_cb(br, cb_av_redemarrer_demande, LV_EVENT_CLICKED, NULL);

  lv_obj_t *hi = tuile(pg_avance, 150, 230, 500, 80);
  txt(hi, IC_CAL, &f_ico18, C(0xff6a5a), 16, 10); capt(hi, "VIDER L'HISTORIQUE", MU, 40, 12);
  lv_obj_t *bh = lv_obj_create(hi); lv_obj_set_pos(bh, 350, 18); lv_obj_set_size(bh, 134, 46);
  lv_obj_set_style_bg_color(bh, C(0x242424), 0); lv_obj_set_style_radius(bh, 12, 0); lv_obj_set_style_border_width(bh, 0, 0);
  lv_obj_set_style_shadow_width(bh, 0, 0); lv_obj_set_style_pad_all(bh, 0, 0); lv_obj_clear_flag(bh, LV_OBJ_FLAG_SCROLLABLE);
  txt_c(bh, "Vider", &f_txt16, C(0xff6a5a), 0, 14, 134); lv_obj_add_event_cb(bh, cb_av_vider_demande, LV_EVENT_CLICKED, NULL);

  lv_obj_t *di = tuile(pg_avance, 150, 314, 500, 80);
  txt(di, IC_SET, &f_ico18, MU, 16, 10); capt(di, "DIAGNOSTIC DE LA CARTE", MU, 40, 12);
  txt(di, "Mémoire, température, démarrages", &f_txt14, SOFT, 16, 40);
  lv_obj_t *bd = lv_obj_create(di); lv_obj_set_pos(bd, 350, 18); lv_obj_set_size(bd, 134, 46);
  lv_obj_set_style_bg_color(bd, C(0x242424), 0); lv_obj_set_style_radius(bd, 12, 0); lv_obj_set_style_border_width(bd, 0, 0);
  lv_obj_set_style_shadow_width(bd, 0, 0); lv_obj_set_style_pad_all(bd, 0, 0); lv_obj_clear_flag(bd, LV_OBJ_FLAG_SCROLLABLE);
  txt_c(bd, "Ouvrir", &f_txt16, OR, 0, 14, 134); lv_obj_add_event_cb(bd, ouvrir_diag, LV_EVENT_CLICKED, NULL);

  av_confirm = lv_obj_create(pg_avance);
  lv_obj_set_pos(av_confirm, 150, 332); lv_obj_set_size(av_confirm, 500, 64);
  lv_obj_set_style_bg_color(av_confirm, C(0x241414), 0); lv_obj_set_style_border_color(av_confirm, C(0x6a2a20), 0);
  lv_obj_set_style_border_width(av_confirm, 1, 0); lv_obj_set_style_radius(av_confirm, 14, 0);
  lv_obj_set_style_pad_all(av_confirm, 0, 0); lv_obj_clear_flag(av_confirm, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(av_confirm, LV_OBJ_FLAG_HIDDEN);
  av_confirm_txt = txt_c(av_confirm, "", &f_txt16, C(0xffcfc8), 10, 10, 300);
  lv_obj_t *an = lv_obj_create(av_confirm); lv_obj_set_pos(an, 318, 8); lv_obj_set_size(an, 80, 48);
  lv_obj_set_style_bg_color(an, SF, 0); lv_obj_set_style_radius(an, 10, 0); lv_obj_set_style_border_width(an, 0, 0);
  lv_obj_set_style_shadow_width(an, 0, 0); lv_obj_set_style_pad_all(an, 0, 0); lv_obj_clear_flag(an, LV_OBJ_FLAG_SCROLLABLE);
  txt_c(an, "Non", &f_txt16, SOFT, 0, 13, 80); lv_obj_add_event_cb(an, cb_av_annuler, LV_EVENT_CLICKED, NULL);
  lv_obj_t *oo = lv_obj_create(av_confirm); lv_obj_set_pos(oo, 406, 8); lv_obj_set_size(oo, 84, 48);
  lv_obj_set_style_bg_color(oo, C(0xff6a5a), 0); lv_obj_set_style_radius(oo, 10, 0); lv_obj_set_style_border_width(oo, 0, 0);
  lv_obj_set_style_shadow_width(oo, 0, 0); lv_obj_set_style_pad_all(oo, 0, 0); lv_obj_clear_flag(oo, LV_OBJ_FLAG_SCROLLABLE);
  txt_c(oo, "Oui", &f_txt16, C(0x000000), 0, 13, 84); lv_obj_add_event_cb(oo, cb_av_confirmer, LV_EVENT_CLICKED, NULL);

  lv_obj_t *bar = lv_obj_create(pg_avance);
  lv_obj_set_pos(bar, 0, 406); lv_obj_set_size(bar, LARGEUR, 62);
  lv_obj_set_style_bg_color(bar, SF, 0); lv_obj_set_style_radius(bar, 0, 0); lv_obj_set_style_border_width(bar, 0, 0);
  lv_obj_set_style_pad_all(bar, 0, 0); lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  txt_c(bar, "Fermer", &f_txt22, SOFT, 0, 14, LARGEUR); lv_obj_add_event_cb(bar, cb_av_fermer, LV_EVENT_CLICKED, NULL);
}

// ---------- sous-page Diagnostic (depuis Avance) ----------
static lv_obj_t *pg_diag, *lb_dg[8];
static void ouvrir_diag(lv_event_t *) {
  char b[48]; int l = 0;
  auto val = [&](const char *v) { lv_label_set_text(lb_dg[l++], v); };
  snprintf(b, sizeof b, "%u Ko", (unsigned)(esp_get_free_heap_size() / 1024)); val(b);
  snprintf(b, sizeof b, "%u Ko", (unsigned)(esp_get_minimum_free_heap_size() / 1024)); val(b);
  snprintf(b, sizeof b, "%u Ko", (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024)); val(b);
  snprintf(b, sizeof b, "%.1f Mo", heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1048576.0f); val(b);
  snprintf(b, sizeof b, "%.0f °C", temperatureRead()); val(b);
  snprintf(b, sizeof b, "%u", (unsigned)diag_boots); val(b);
  if (diag_prev_mini) snprintf(b, sizeof b, "%u Ko", (unsigned)(diag_prev_mini / 1024)); else snprintf(b, sizeof b, "inconnu"); val(b);
  unsigned up = millis() / 1000; snprintf(b, sizeof b, "%u j %u h %u min", up / 86400, up / 3600 % 24, up / 60 % 60); val(b);
  lv_obj_clear_flag(pg_diag, LV_OBJ_FLAG_HIDDEN);
}
static void fermer_diag(lv_event_t *) { lv_obj_add_flag(pg_diag, LV_OBJ_FLAG_HIDDEN); }
static void fait_diag(lv_obj_t *ecran) {
  pg_diag = lv_obj_create(ecran);
  lv_obj_set_pos(pg_diag, 0, 0); lv_obj_set_size(pg_diag, LARGEUR, HAUTEUR);
  lv_obj_set_style_bg_color(pg_diag, C(0x000000), 0); lv_obj_set_style_radius(pg_diag, 0, 0);
  lv_obj_set_style_border_width(pg_diag, 0, 0); lv_obj_set_style_pad_all(pg_diag, 0, 0);
  lv_obj_clear_flag(pg_diag, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(pg_diag, LV_OBJ_FLAG_HIDDEN);
  txt(pg_diag, IC_SET, &f_ico24, OR, 20, 18); txt(pg_diag, "Diagnostic de la carte", &f_txt22, SOFT, 56, 18);
  static const char *NOM[8] = {"Mémoire libre", "Mémoire minimum", "Plus grand bloc", "Mémoire PSRAM libre", "Température de la puce", "Démarrages", "Minimum avant le dernier démarrage", "Allumée depuis"};
  lv_obj_t *t = tuile(pg_diag, 100, 66, 600, 340);
  for (int i = 0; i < 8; i++) { txt(t, NOM[i], &f_txt18, SOFT, 20, 16 + i * 39); lb_dg[i] = txt(t, "", &f_txt18, BL, 400, 16 + i * 39); }
  lv_obj_t *bar = lv_obj_create(pg_diag);
  lv_obj_set_pos(bar, 0, 406); lv_obj_set_size(bar, LARGEUR, 62);
  lv_obj_set_style_bg_color(bar, SF, 0); lv_obj_set_style_radius(bar, 0, 0); lv_obj_set_style_border_width(bar, 0, 0);
  lv_obj_set_style_pad_all(bar, 0, 0); lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  txt_c(bar, "Fermer", &f_txt22, SOFT, 0, 14, LARGEUR); lv_obj_add_event_cb(bar, fermer_diag, LV_EVENT_CLICKED, NULL);
}

// ---------- sous-page Wi-Fi (plein ecran) ----------
static lv_obj_t *pg_wifi, *wf_liste, *wf_pw, *wf_nom, *wf_msg, *lb_wifi_val;
static char wf_choix[34]; static lv_obj_t *wf_tel;

static lv_obj_t *wf_bouton;
static void ouvrir_wifi(lv_event_t *) {
  lv_obj_clear_flag(pg_wifi, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(wf_bouton, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(wf_tel, LV_OBJ_FLAG_HIDDEN);
  if (wifi_etat == 2) { char b[80]; snprintf(b, sizeof b, "Connecté à %s", wifi_nom); lv_label_set_text(wf_msg, b); }
  else lv_label_set_text(wf_msg, "");
}
static void cb_demarrer_tel(lv_event_t *) {
  lv_obj_add_flag(wf_bouton, LV_OBJ_FLAG_HIDDEN); lv_obj_clear_flag(wf_tel, LV_OBJ_FLAG_HIDDEN);
  lv_label_set_text(wf_msg, "En attente de ton téléphone..."); net_cmd = 3;
}
static void fermer_wifi(lv_event_t *) { lv_obj_add_flag(pg_wifi, LV_OBJ_FLAG_HIDDEN); net_cmd = 4; }
static void fait_wifi(lv_obj_t *ecran) {
  pg_wifi = lv_obj_create(ecran);
  lv_obj_set_pos(pg_wifi, 0, 0); lv_obj_set_size(pg_wifi, LARGEUR, HAUTEUR);
  lv_obj_set_style_bg_color(pg_wifi, C(0x000000), 0); lv_obj_set_style_radius(pg_wifi, 0, 0);
  lv_obj_set_style_border_width(pg_wifi, 0, 0); lv_obj_set_style_pad_all(pg_wifi, 0, 0);
  lv_obj_clear_flag(pg_wifi, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(pg_wifi, LV_OBJ_FLAG_HIDDEN);
  lv_obj_t *r = tuile(pg_wifi, 20, 8, 92, 50); lv_obj_add_event_cb(r, fermer_wifi, LV_EVENT_CLICKED, NULL);
  txt_c(r, IC_LFT, &f_ico24, OR, 0, 12, 92);
  txt(pg_wifi, IC_WIFI, &f_ico24, OR, 130, 18); txt(pg_wifi, "Wi-Fi", &f_txt22, SOFT, 164, 18);
  wf_bouton = tuile(pg_wifi, 20, 72, 760, 150); lueur(wf_bouton, 0xffb000, 0xff961e, 0x2a1a06);
  txt_c(wf_bouton, "Connecter la carte à mon Wi-Fi avec mon téléphone", &f_txt22, OR, 0, 34, 760);
  txt_c(wf_bouton, "La carte crée un Wi-Fi temporaire « MCZ-Poele » pour que tu choisisses ton réseau sur ton téléphone.", &f_txt16, SOFT, 40, 76, 680);
  txt_c(wf_bouton, "Touche ici pour commencer", &f_txt16, MU, 0, 112, 760);
  lv_obj_add_event_cb(wf_bouton, cb_demarrer_tel, LV_EVENT_CLICKED, NULL);
  wf_tel = tuile(pg_wifi, 20, 72, 760, 250); lueur(wf_tel, 0xffb000, 0xff961e, 0x2a1a06);
  lv_obj_add_flag(wf_tel, LV_OBJ_FLAG_HIDDEN);
  txt(wf_tel, "Connecte la carte à ton Wi-Fi avec ton téléphone", &f_txt22, OR, 24, 18);
  txt(wf_tel, "1", &f_num40, OR, 24, 70); txt(wf_tel, "Sur ton téléphone, va dans les réglages Wi-Fi et choisis", &f_txt18, SOFT, 70, 76);
  txt(wf_tel, "« MCZ-Poele »   mot de passe : poele1234", &f_txt22, BL, 70, 104);
  txt(wf_tel, "2", &f_num40, OR, 24, 150); txt(wf_tel, "Une page s'ouvre (sinon ouvre 192.168.4.1 dans le navigateur)", &f_txt18, SOFT, 70, 156);
  txt(wf_tel, "3", &f_num40, OR, 24, 196); txt(wf_tel, "Touche ton réseau, tape son mot de passe, valide", &f_txt18, SOFT, 70, 202);
  wf_msg = txt(pg_wifi, "", &f_txt22, VERT, 24, 340);
  lv_obj_set_width(wf_msg, 752); lv_label_set_long_mode(wf_msg, LV_LABEL_LONG_WRAP);
}

// ---------- sous-page Historique du poele ----------
static lv_obj_t *pg_hist, *hist_liste, *hist_b[4];
static int hist_f = 0;   // filtre affiche : 0 principal par defaut
static void remplir_hist();
static void cb_hist_f(lv_event_t *e) { hist_f = (int)(intptr_t)lv_event_get_user_data(e); remplir_hist(); lv_obj_scroll_to_y(hist_liste, 0, LV_ANIM_OFF); }
static const char *JNOM[7] = {"DIMANCHE", "LUNDI", "MARDI", "MERCREDI", "JEUDI", "VENDREDI", "SAMEDI"};
static const char *MNOM[12] = {"JANVIER", "FÉVRIER", "MARS", "AVRIL", "MAI", "JUIN", "JUILLET", "AOÛT", "SEPTEMBRE", "OCTOBRE", "NOVEMBRE", "DÉCEMBRE"};
static void remplir_hist() {
  lv_obj_clean(hist_liste);
  static const char *IJ[7] = {IC_POWER, IC_FLAME, IC_WIND, IC_TEMP, IC_BED, IC_CAL, IC_FLAME};
  static const uint32_t CJ[7] = {0x3ddc97, 0xffb000, 0x8fc4ff, 0xffb000, 0xb9c4ff, 0xcfcfcf, 0xffb000};
  int y = 0, jour_prec = -1;
  if (jnb == 0) { txt_c(hist_liste, "Rien pour l'instant", &f_txt22, MU, 0, 30, 760); y = 100; }
  for (int i = 0; i < 4; i++) { bgc(hist_b[i], i == hist_f ? ACC : SF, 0); txc(lv_obj_get_child(hist_b[i], 0), i == hist_f ? C(0x000000) : MU, 0); }
  bool vide = true; for (int k = 0; k < jnb; k++) if (jgroupe_ok(JR[k].ic, hist_f)) { vide = false; break; }
  if (vide && jnb > 0) { txt_c(hist_liste, "Rien dans ce filtre", &f_txt22, MU, 0, 30, 760); y = 100; }
  for (int k = jnb - 1; k >= 0; k--) {
    if (!jgroupe_ok(JR[k].ic, hist_f)) continue;
    Evt &v = JR[k]; char b[48]; int jour = -2;
    struct tm tm; bool h = v.t > 0;
    if (h) { time_t tt = v.t; localtime_r(&tt, &tm); jour = tm.tm_yday + tm.tm_year * 400; }
    if (jour != jour_prec) {
      jour_prec = jour;
      if (h) snprintf(b, sizeof b, "%s %d %s", JNOM[tm.tm_wday], tm.tm_mday, MNOM[tm.tm_mon]); else snprintf(b, sizeof b, "HEURE INCONNUE");
      capt(hist_liste, b, MU, 4, y + 6); y += 30;
    }
    lv_obj_t *t = tuile(hist_liste, 0, y, 760, 50);
    txt(t, IJ[v.ic < 7 ? v.ic : 0], &f_ico24, C(CJ[v.ic < 7 ? v.ic : 0]), 16, 12);
    if (v.qui[0]) { txt(t, v.txt, &f_txt18, BL, 64, 5); txt(t, v.qui, &f_txt14, MU, 64, 28); }
    else txt(t, v.txt, &f_txt18, BL, 64, 13);
    if (h) { snprintf(b, sizeof b, "%02d:%02d", tm.tm_hour, tm.tm_min); txt(t, b, &f_txt18, SOFT, 670, 13); }
    y += 56;
  }
  jvu = false;
}
static void ouvrir_hist(lv_event_t *) { remplir_hist(); lv_obj_scroll_to_y(hist_liste, 0, LV_ANIM_OFF); lv_obj_clear_flag(pg_hist, LV_OBJ_FLAG_HIDDEN); }
static void fermer_hist(lv_event_t *) { lv_obj_add_flag(pg_hist, LV_OBJ_FLAG_HIDDEN); }
static void fait_hist(lv_obj_t *ecran) {
  pg_hist = lv_obj_create(ecran);
  lv_obj_set_pos(pg_hist, 0, 0); lv_obj_set_size(pg_hist, LARGEUR, HAUTEUR);
  lv_obj_set_style_bg_color(pg_hist, C(0x000000), 0); lv_obj_set_style_radius(pg_hist, 0, 0);
  lv_obj_set_style_border_width(pg_hist, 0, 0); lv_obj_set_style_pad_all(pg_hist, 0, 0);
  lv_obj_clear_flag(pg_hist, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(pg_hist, LV_OBJ_FLAG_HIDDEN);
  lv_obj_t *r = tuile(pg_hist, 20, 8, 92, 50); lv_obj_add_event_cb(r, fermer_hist, LV_EVENT_CLICKED, NULL);
  txt_c(r, IC_LFT, &f_ico24, OR, 0, 12, 92);
  txt(pg_hist, IC_CLOCK, &f_ico24, OR, 130, 18); txt(pg_hist, "Historique du poêle", &f_txt22, SOFT, 164, 18);
  { static const char *FN[4] = {"Principal", "Réglages", "Diag", "Tout"};
    for (int i = 0; i < 4; i++) {
      hist_b[i] = tuile(pg_hist, 440 + i * 87, 8, 82, 50); lv_obj_add_event_cb(hist_b[i], cb_hist_f, LV_EVENT_CLICKED, (void *)(intptr_t)i);
      lv_obj_t *l = lv_label_create(hist_b[i]); lv_label_set_text(l, FN[i]); lv_obj_set_style_text_font(l, &f_txt14, 0); lv_obj_center(l);
    } }
  hist_liste = lv_obj_create(pg_hist);
  lv_obj_set_pos(hist_liste, 20, 68); lv_obj_set_size(hist_liste, 760, 404);
  lv_obj_set_style_bg_opa(hist_liste, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(hist_liste, 0, 0);
  lv_obj_set_style_pad_all(hist_liste, 0, 0); lv_obj_set_scroll_dir(hist_liste, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(hist_liste, LV_SCROLLBAR_MODE_OFF);
}

// ---------- sous-page Courbe de temperature (bouton Courbe sur les tuiles de temperature) ----------
static lv_obj_t *pg_courbe, *crb_chart, *crb_yl[3], *crb_x0, *crb_msg, *crb_b[3];
static lv_chart_series_t *crb_s[3];
static int crb_plage = 1;   // 0 : 6 h, 1 : 24 h, 2 : 7 jours
static CSerie *crb_S = nullptr;   // en PSRAM
static void remplir_courbe() {
  static const int HEURES[3] = {6, 24, 168};
  for (int i = 0; i < 3; i++) { bgc(crb_b[i], i == crb_plage ? ACC : SF, 0); txc(lv_obj_get_child(crb_b[i], 0), i == crb_plage ? C(0x000000) : MU, 0); }
  if (!crb_S) crb_S = (CSerie *)heap_caps_malloc(sizeof(CSerie), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!crb_S) return;
  CSerie *S = crb_S; courbe_serie(S, HEURES[crb_plage]);
  float mn = 1000, mx = -1000; int vus = 0;
  for (int i = 0; i < S->n; i++) {
    const float *v[3] = {&S->p[i], &S->e[i], &S->c[i]};
    for (int k = 0; k < 3; k++) if (!isnan(*v[k])) { vus++; if (*v[k] < mn) mn = *v[k]; if (*v[k] > mx) mx = *v[k]; }
  }
  vis(crb_msg, vus == 0);
  if (vus == 0) { mn = 15; mx = 25; }
  int lo = (int)floorf(mn) - 1, hi = (int)ceilf(mx) + 1; if (hi - lo < 4) hi = lo + 4;
  lv_chart_set_range(crb_chart, LV_CHART_AXIS_PRIMARY_Y, lo * 10, hi * 10);
  lv_chart_set_point_count(crb_chart, S->n);
  for (int k = 0; k < 3; k++) {
    const float *src = k == 0 ? S->p : k == 1 ? S->e : S->c;
    for (int i = 0; i < S->n; i++) lv_chart_set_value_by_id(crb_chart, crb_s[k], i, isnan(src[i]) ? LV_CHART_POINT_NONE : (lv_coord_t)lroundf(src[i] * 10));
  }
  lv_chart_refresh(crb_chart);
  char b[16];
  snprintf(b, sizeof b, "%d°", hi); st(crb_yl[0], b); snprintf(b, sizeof b, "%d°", (lo + hi) / 2); st(crb_yl[1], b); snprintf(b, sizeof b, "%d°", lo); st(crb_yl[2], b);
  static const char *DEB[3] = {"il y a 6 h", "il y a 24 h", "il y a 7 jours"};
  st(crb_x0, DEB[crb_plage]);
}
static void cb_courbe_plage(lv_event_t *e) { crb_plage = (int)(intptr_t)lv_event_get_user_data(e); remplir_courbe(); }
static void ouvrir_courbe(lv_event_t *) { remplir_courbe(); lv_obj_clear_flag(pg_courbe, LV_OBJ_FLAG_HIDDEN); }
static void fermer_courbe(lv_event_t *) { lv_obj_add_flag(pg_courbe, LV_OBJ_FLAG_HIDDEN); }
static void fait_courbe(lv_obj_t *ecran) {
  pg_courbe = lv_obj_create(ecran);
  lv_obj_set_pos(pg_courbe, 0, 0); lv_obj_set_size(pg_courbe, LARGEUR, HAUTEUR);
  lv_obj_set_style_bg_color(pg_courbe, C(0x000000), 0); lv_obj_set_style_radius(pg_courbe, 0, 0);
  lv_obj_set_style_border_width(pg_courbe, 0, 0); lv_obj_set_style_pad_all(pg_courbe, 0, 0);
  lv_obj_clear_flag(pg_courbe, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(pg_courbe, LV_OBJ_FLAG_HIDDEN);
  lv_obj_t *r = tuile(pg_courbe, 20, 8, 92, 50); lv_obj_add_event_cb(r, fermer_courbe, LV_EVENT_CLICKED, NULL);
  txt_c(r, IC_LFT, &f_ico24, OR, 0, 12, 92);
  txt(pg_courbe, IC_TEMP, &f_ico24, OR, 130, 18); txt(pg_courbe, "Courbe de température", &f_txt22, SOFT, 164, 18);
  static const char *FN[3] = {"6 h", "24 h", "7 jours"};
  for (int i = 0; i < 3; i++) {
    crb_b[i] = tuile(pg_courbe, 534 + i * 87, 8, 82, 50); lv_obj_add_event_cb(crb_b[i], cb_courbe_plage, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    lv_obj_t *l = lv_label_create(crb_b[i]); lv_label_set_text(l, FN[i]); lv_obj_set_style_text_font(l, &f_txt14, 0); lv_obj_center(l);
  }
  txt(pg_courbe, "Pièce", &f_txt16, OR, 80, 68); txt(pg_courbe, "Extérieur", &f_txt16, C(0x8fc4ff), 160, 68); txt(pg_courbe, "Consigne", &f_txt16, C(0x3ddc97), 270, 68);
  crb_chart = lv_chart_create(pg_courbe);
  lv_obj_set_pos(crb_chart, 80, 100); lv_obj_set_size(crb_chart, 700, 310);
  lv_chart_set_type(crb_chart, LV_CHART_TYPE_LINE);
  lv_chart_set_div_line_count(crb_chart, 5, 0);
  lv_obj_set_style_bg_opa(crb_chart, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(crb_chart, 0, 0);
  lv_obj_set_style_line_color(crb_chart, LN, LV_PART_MAIN);
  lv_obj_set_style_size(crb_chart, 0, LV_PART_INDICATOR);
  lv_obj_set_style_line_width(crb_chart, 3, LV_PART_ITEMS);
  crb_s[0] = lv_chart_add_series(crb_chart, OR, LV_CHART_AXIS_PRIMARY_Y);
  crb_s[1] = lv_chart_add_series(crb_chart, C(0x8fc4ff), LV_CHART_AXIS_PRIMARY_Y);
  crb_s[2] = lv_chart_add_series(crb_chart, C(0x3ddc97), LV_CHART_AXIS_PRIMARY_Y);
  crb_yl[0] = txt_c(pg_courbe, "", &f_txt14, MU, 16, 94, 58); crb_yl[1] = txt_c(pg_courbe, "", &f_txt14, MU, 16, 247, 58); crb_yl[2] = txt_c(pg_courbe, "", &f_txt14, MU, 16, 400, 58);
  crb_x0 = txt(pg_courbe, "", &f_txt14, MU, 80, 420);
  txt_c(pg_courbe, "maintenant", &f_txt14, MU, 680, 420, 100);
  crb_msg = txt_c(pg_courbe, "Pas encore de mesures : la courbe se remplit toutes les 5 minutes.", &f_txt18, MU, 80, 240, 700);
}

// ---------- sous-page Aide (depuis Reglages, bouton ? en haut a droite) ----------
static lv_obj_t *pg_aide, *aide_liste;
static void ouvrir_aide(lv_event_t *) { lv_obj_scroll_to_y(aide_liste, 0, LV_ANIM_OFF); lv_obj_clear_flag(pg_aide, LV_OBJ_FLAG_HIDDEN); }
static void fermer_aide(lv_event_t *) { lv_obj_add_flag(pg_aide, LV_OBJ_FLAG_HIDDEN); }
static void aide_section(const char *titre, const char *texte) {
  lv_obj_t *c = lv_obj_create(aide_liste);
  lv_obj_set_width(c, 740); lv_obj_set_height(c, LV_SIZE_CONTENT);
  lv_obj_set_style_bg_color(c, SF, 0); lv_obj_set_style_border_color(c, LN, 0); lv_obj_set_style_border_width(c, 1, 0);
  lv_obj_set_style_radius(c, 18, 0); lv_obj_set_style_pad_all(c, 16, 0); lv_obj_set_style_shadow_width(c, 0, 0);
  lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN); lv_obj_set_style_pad_row(c, 8, 0);
  lv_obj_t *a = lv_label_create(c); lv_label_set_text(a, titre); lv_obj_set_style_text_font(a, &f_txt22, 0); lv_obj_set_style_text_color(a, OR, 0);
  lv_obj_t *b = lv_label_create(c); lv_label_set_text(b, texte); lv_obj_set_style_text_font(b, &f_txt16, 0); lv_obj_set_style_text_color(b, BL, 0);
  lv_label_set_long_mode(b, LV_LABEL_LONG_WRAP); lv_obj_set_width(b, 706);
  lv_obj_set_style_text_line_space(b, 4, 0);
}
static void fait_aide(lv_obj_t *ecran) {
  pg_aide = lv_obj_create(ecran);
  lv_obj_set_pos(pg_aide, 0, 0); lv_obj_set_size(pg_aide, LARGEUR, HAUTEUR);
  lv_obj_set_style_bg_color(pg_aide, C(0x000000), 0); lv_obj_set_style_radius(pg_aide, 0, 0);
  lv_obj_set_style_border_width(pg_aide, 0, 0); lv_obj_set_style_pad_all(pg_aide, 0, 0);
  lv_obj_clear_flag(pg_aide, LV_OBJ_FLAG_SCROLLABLE); lv_obj_add_flag(pg_aide, LV_OBJ_FLAG_HIDDEN);
  lv_obj_t *r = tuile(pg_aide, 20, 8, 92, 50); lv_obj_add_event_cb(r, fermer_aide, LV_EVENT_CLICKED, NULL);
  txt_c(r, IC_LFT, &f_ico24, OR, 0, 12, 92);
  txt(pg_aide, "Aide", &f_txt22, SOFT, 130, 18);
  aide_liste = lv_obj_create(pg_aide);
  lv_obj_set_pos(aide_liste, 20, 68); lv_obj_set_size(aide_liste, 760, 404);
  lv_obj_set_style_bg_opa(aide_liste, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(aide_liste, 0, 0);
  lv_obj_set_style_pad_all(aide_liste, 0, 0); lv_obj_set_scroll_dir(aide_liste, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(aide_liste, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_flex_flow(aide_liste, LV_FLEX_FLOW_COLUMN); lv_obj_set_style_pad_row(aide_liste, 10, 0);

  aide_section("Quel mode choisir ?",
    "MAN : tu choisis la puissance du feu, de 1 (douce) a 5 (forte), avec + et -. Le poêle la garde, même si la pièce devient trop chaude.\n\n"
    "AUTO : tu choisis la température voulue. Chaque minute, la puissance monte d'un cran si la pièce est plus froide que la consigne, et baisse d'un cran sinon. Le poêle ne s'éteint pas, il tourne au minimum. Réglage conseillé : AUTO, les 3 ventilateurs sur A.\n\n"
    "ECO : comme AUTO, mais quand la température est tenue 20 minutes, le poêle s'arrête et reste en veille. Il se rallume quand la pièce perd 2°, sans bip. C'est normal, ce n'est pas une panne.\n\n"
    "En AUTO et ECO, la température vient de la sonde reliée à la carte, comparée en degrés entiers. Sans mesure valide, l'écran affiche --.- et le thermostat n'envoie rien.");
  aide_section("Mode nuit : la lune (NO AIR)",
    "Touche la lune pour dormir au calme : la flamme passe à 1 et, 5 minutes plus tard, les 3 ventilateurs s'arrêtent. Les autres réglages sont verrouillés. Disponible en MAN et en AUTO.\n\n"
    "Pour revenir, touche de nouveau la lune : la flamme et les ventilateurs d'avant sont remis.");
  aide_section("SLEEP et programmes",
    "SLEEP : touche SLEEP, choisis une heure, la carte éteint le poêle à cette heure.\n\n"
    "Programmes : choisis le nom, le début et la fin, les jours, le mode, la consigne, puis avec « Flamme et ventilos » la flamme et les 3 ventilateurs. À l'heure de début le poêle s'allume avec ces réglages, à l'heure de fin il s'éteint. Chaque programme a un interrupteur pour le couper sans le supprimer.\n\n"
    "C'est la carte qui exécute les programmes, sans téléphone ni ordinateur. Il faut seulement que son heure soit juste.");
  aide_section("Lire l'écran et les ventilateurs",
    "AMBIANCE : la température de la pièce. CONSIGNE : la température voulue. Les barres : la puissance de 1 à 5. V1, V2, V3 : les 3 ventilateurs, de 0 (arrêté) à 5, ou A (automatique).\n\n"
    "Un ventilateur sur A suit la flamme : flamme 1, niveau 1 ; flamme 2, niveau 2 ; flamme 3 à 5, niveau 3. Des ventilateurs trop bas limitent la flamme et la pièce chauffe mal.\n\n"
    "Le poêle ne répond pas à la télécommande : l'écran montre ce qui a été envoyé, pas ce que le poêle confirme.");
  aide_section("Écran, veille et luminosité",
    "Réglages, Veille écran : retour à l'accueil après un délai, luminosité de nuit avec ses horaires. Le bouton Écran éteint coupe l'écran la nuit (et en journée si tu le veux) : le premier toucher le rallume sans rien commander.\n\n"
    "Réglages, Wi-Fi : reconnecte la carte à ta box avec ton téléphone. Réglages, Avancé : version, redémarrage, historique et diagnostic de la carte.");
  aide_section("Sur le téléphone",
    "La carte sert la même télécommande sur ton réseau Wi-Fi : poêle, programmes, extérieur et réglages. Son adresse est affichée dans Réglages, Wi-Fi. Le journal indique qui a fait chaque action : l'écran, un appareil nommé, un programme (Auto) ou la carte.");
  aide_section("Codes d'erreur du poêle",
    "Le poêle s'arrête et affiche un code A et un nombre sur son panneau arrière. Pour effacer : attends qu'il soit froid et le problème réglé, éteins avec OFF. Si le code reste, sélecteur arrière sur OFF jusqu'à ce qu'il disparaisse, puis REMOTE, puis rallume.\n\n"
    "A01 le feu ne s'allume pas (granulés, creuset, résistance). A02 le feu s'est éteint (réservoir vide ?). A03 poêle trop chaud. A04 fumées trop chaudes. A05 conduit bouché, vent fort ou porte ouverte. A06 air de combustion insuffisant (nettoyer creuset et conduit). A08 ventilateur d'extraction des fumées. A09, A10, A11, A13 pièce défectueuse : service après-vente. A12 plus de signal de télécommande depuis 3 heures, le poêle continue. A14 une sonde en panne, il continue. SER entretien à faire par un technicien.");
}

// ---------- page 4 : reglages ----------
static void cb_lumi(lv_event_t *e) {
  int v = lv_slider_get_value(lv_event_get_target(e));
  appliquer_lumi(v); R.lumi = v; char t[8]; snprintf(t, sizeof t, "%d %%", v); lv_label_set_text(lb_lumi_val, t); marquer_sale();
}
static lv_obj_t *lb_corr_val = nullptr;
static void corr_afficher() {
  if (!lb_corr_val) return;
  char t[12]; snprintf(t, sizeof t, "%c%d,%d°", R.corr < 0 ? '-' : '+', abs(R.corr) / 10, abs(R.corr) % 10); lv_label_set_text(lb_corr_val, t);
}
// correction de la sonde : par pas de 0,1 degre, gardee en memoire (reglages.bin) et appliquee tout de suite
static void cb_corr(lv_event_t *e) {
  int d = (int)(intptr_t)lv_event_get_user_data(e);
  R.corr += d; if (R.corr > 50) R.corr = 50; if (R.corr < -50) R.corr = -50;
  if (sonde_ok) sonde_temp = sonde_brut + R.corr / 10.0f;
  corr_afficher(); marquer_sale();
  { char t[44]; snprintf(t, sizeof t, "Correction sonde %c%d,%d°", R.corr < 0 ? '-' : '+', abs(R.corr) / 10, abs(R.corr) % 10); journal(5, t); }
}
static void cb_bip(lv_event_t *e) { R.bip = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED); marquer_sale(); }
static void page_reg(lv_obj_t *p) {
  entete(p, 4, nullptr);
  txt(p, IC_SET, &f_ico24, OR, 150, 20); txt(p, "Réglages", &f_txt22, SOFT, 184, 20);
  { lv_obj_t *ba = tuile(p, 726, 8, 54, 46); lv_obj_set_style_radius(ba, 23, 0); lv_obj_add_event_cb(ba, ouvrir_aide, LV_EVENT_CLICKED, NULL);
    txt_c(ba, "?", &f_txt22, OR, 0, 8, 54); }
  const char *nom[6] = {"Luminosité", "Veille écran", "Bip des touches", "Correction sonde", "Wi-Fi", "Avancé"};
  const char *val[6] = {"", "", "", "", "non configuré", ""};
  for (int i = 0; i < 6; i++) {
    int x = 20 + (i % 2) * 385, y = 72 + (i / 2) * 114;
    lv_obj_t *t = tuile(p, x, y, 375, 102);
    const char *ri[6] = {IC_SUN, IC_MOON, IC_CLOCK, IC_TEMP, IC_WIFI, IC_SET};
    txt(t, ri[i], &f_ico24, OR, 20, 12); txt(t, nom[i], &f_txt18, SOFT, 54, 14);
    if (i == 0) {
      lv_obj_t *s = lv_slider_create(t); lv_slider_set_range(s, 1, 100); lv_slider_set_value(s, R.lumi, LV_ANIM_OFF);
      lv_obj_set_pos(s, 20, 62); lv_obj_set_size(s, 285, 16); style_slider(s);
      lv_obj_add_event_cb(s, cb_lumi, LV_EVENT_VALUE_CHANGED, NULL);
      char t0[8]; snprintf(t0, sizeof t0, "%d %%", R.lumi); lb_lumi_val = txt(t, t0, &f_txt18, OR, 312, 50);
    } else if (i == 1) {
      lb_veille_val = txt(t, "", &f_txt22, OR, 20, 50);
      txt(t, IC_RGT, &f_ico24, OR, 330, 14);
      lv_obj_add_event_cb(t, ouvrir_veille, LV_EVENT_CLICKED, NULL);
    } else if (i == 2) {
      sw_bip = lv_switch_create(t); lv_obj_set_pos(sw_bip, 300, 56); lv_obj_set_size(sw_bip, 60, 34);
      lv_obj_set_style_bg_color(sw_bip, TR, LV_PART_MAIN); lv_obj_set_style_bg_color(sw_bip, BL, LV_PART_KNOB);
      lv_obj_set_style_bg_color(sw_bip, OR, LV_PART_INDICATOR | LV_STATE_CHECKED);
      if (R.bip) lv_obj_add_state(sw_bip, LV_STATE_CHECKED);
      lv_obj_add_event_cb(sw_bip, cb_bip, LV_EVENT_VALUE_CHANGED, NULL);
      txt(t, "Un petit bip à chaque appui", &f_txt14, MU, 20, 56);
    } else if (i == 3) {
      lb_corr_val = txt(t, "", &f_txt28, OR, 20, 50); corr_afficher();
      txt(t, "par 0,1°", &f_txt14, MU, 150, 64);
      for (int k = 0; k < 2; k++) {   // boutons - et +
        lv_obj_t *b = tuile(t, k ? 300 : 230, 44, 58, 48); lv_obj_set_style_radius(b, 24, 0);
        txt_c(b, k ? "+" : "-", &f_txt28, OR, 0, 6, 58);
        lv_obj_add_event_cb(b, cb_corr, LV_EVENT_CLICKED, (void *)(intptr_t)(k ? 1 : -1));
      }
    } else if (i == 5) {
      txt(t, IC_RGT, &f_ico24, OR, 320, 14);
      txt(t, "Version, redémarrer, historique", &f_txt14, MU, 20, 56);
      lv_obj_add_event_cb(t, ouvrir_avance, LV_EVENT_CLICKED, NULL);
    } else {
      lv_obj_t *vl = txt(t, val[i], i == 4 ? &f_txt22 : &f_txt28, OR, 20, i == 4 ? 44 : 50);
      if (i == 4) {
        lb_wifi_val = vl; lv_label_set_long_mode(vl, LV_LABEL_LONG_DOT); lv_obj_set_width(vl, 300);
        lb_wifi_ip = txt(t, "", &f_txt14, SOFT, 20, 74); lv_obj_set_width(lb_wifi_ip, 340);
        txt(t, IC_RGT, &f_ico24, OR, 330, 14);
        lv_obj_add_event_cb(t, ouvrir_wifi, LV_EVENT_CLICKED, NULL);
      }
    }
  }
}

// ---------- barre du bas ----------
static void barre_nav(lv_obj_t *ecran) {
  lv_obj_t *nb = lv_obj_create(ecran);
  lv_obj_set_pos(nb, 0, 424); lv_obj_set_size(nb, LARGEUR, 56);
  lv_obj_set_style_bg_color(nb, C(0x000000), 0); lv_obj_set_style_radius(nb, 0, 0);
  lv_obj_set_style_border_width(nb, 0, 0); lv_obj_set_style_pad_all(nb, 0, 0);
  lv_obj_clear_flag(nb, LV_OBJ_FLAG_SCROLLABLE);
  const char *ic[5] = {IC_HOME, IC_FLAME, IC_CAL, IC_SUN, IC_SET};
  const char *nm[5] = {"Accueil", "Poêle", "Programmes", "Extérieur", "Réglages"};
  for (int i = 0; i < 5; i++) {
    lv_obj_t *b = lv_obj_create(nb);
    lv_obj_set_pos(b, i * 160, 0); lv_obj_set_size(b, 160, 56);
    lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 0, 0); lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    txt_c(b, ic[i], &f_ico24, MU, 0, 4, 160);
    txt_c(b, nm[i], &f_txt14, MU, 0, 32, 160);
    lv_obj_add_event_cb(b, cb_nav, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    nav_btn[i] = b;
  }
  maj_nav(0);
}

// ---------- ecran de demarrage (anime) ----------
static lv_obj_t *splash, *sp_flamme, *sp_halo, *sp_titre, *sp_sous, *sp_barre;
static void a_opa(void *o, int32_t v) { lv_obj_set_style_opa((lv_obj_t *)o, v, 0); }
static void a_halo(void *o, int32_t v) {
  lv_obj_set_style_shadow_width((lv_obj_t *)o, v, 0);
  lv_obj_set_style_shadow_spread((lv_obj_t *)o, v / 4, 0);
}
static void a_barre(void *o, int32_t v) { lv_bar_set_value((lv_obj_t *)o, v, LV_ANIM_OFF); }
static void anim(void *o, lv_anim_exec_xcb_t cb, int a, int b, int dur, int delay, bool aller_retour = false, lv_anim_path_cb_t path = lv_anim_path_ease_out) {
  lv_anim_t an; lv_anim_init(&an);
  lv_anim_set_var(&an, o); lv_anim_set_exec_cb(&an, cb); lv_anim_set_values(&an, a, b);
  lv_anim_set_time(&an, dur); lv_anim_set_delay(&an, delay); lv_anim_set_path_cb(&an, path);
  if (aller_retour) { lv_anim_set_playback_time(&an, dur); lv_anim_set_repeat_count(&an, LV_ANIM_REPEAT_INFINITE); }
  lv_anim_start(&an);
}
static void fin_splash_del(lv_anim_t *) { lv_obj_del(splash); }
static void fin_splash(lv_timer_t *t) {
  lv_anim_t an; lv_anim_init(&an);
  lv_anim_set_var(&an, splash); lv_anim_set_exec_cb(&an, a_opa); lv_anim_set_values(&an, 255, 0);
  lv_anim_set_time(&an, 450); lv_anim_set_ready_cb(&an, fin_splash_del);
  lv_anim_start(&an); lv_timer_del(t);
}
static void fait_splash() {
  splash = lv_obj_create(lv_layer_top());
  lv_obj_set_size(splash, LARGEUR, HAUTEUR); lv_obj_set_pos(splash, 0, 0);
  lv_obj_set_style_bg_color(splash, C(0x000000), 0); lv_obj_set_style_radius(splash, 0, 0);
  lv_obj_set_style_border_width(splash, 0, 0); lv_obj_clear_flag(splash, LV_OBJ_FLAG_SCROLLABLE);
  sp_halo = lv_obj_create(splash);
  lv_obj_set_size(sp_halo, 30, 30); lv_obj_set_pos(sp_halo, 385, 150);
  lv_obj_set_style_radius(sp_halo, 15, 0); lv_obj_set_style_bg_color(sp_halo, OR, 0); lv_obj_set_style_bg_opa(sp_halo, LV_OPA_20, 0);
  lv_obj_set_style_border_width(sp_halo, 0, 0); lv_obj_set_style_shadow_color(sp_halo, C(0xff8a2e), 0);
  lv_obj_set_style_shadow_opa(sp_halo, LV_OPA_50, 0);
  sp_flamme = txt_c(splash, IC_FLAME, &f_ico56, OR, 0, 130, LARGEUR);
  sp_titre = txt_c(splash, "MCZ Musa", &f_txt28, BL, 0, 215, LARGEUR);
  sp_sous = txt_c(splash, "Télécommande", &f_txt18, MU, 0, 258, LARGEUR);
  sp_barre = lv_bar_create(splash);
  lv_obj_set_pos(sp_barre, 300, 330); lv_obj_set_size(sp_barre, 200, 6); lv_bar_set_range(sp_barre, 0, 100);
  lv_obj_set_style_bg_color(sp_barre, TR, 0); lv_obj_set_style_bg_color(sp_barre, OR, LV_PART_INDICATOR);
  lv_obj_set_style_radius(sp_barre, 3, 0); lv_obj_set_style_radius(sp_barre, 3, LV_PART_INDICATOR);
  lv_obj_set_style_opa(sp_flamme, 0, 0); lv_obj_set_style_opa(sp_titre, 0, 0); lv_obj_set_style_opa(sp_sous, 0, 0);
  anim(sp_flamme, a_opa, 0, 255, 700, 100);
  anim(sp_halo, a_halo, 10, 70, 900, 0, true, lv_anim_path_ease_in_out);
  anim(sp_titre, a_opa, 0, 255, 600, 600);
  anim(sp_sous, a_opa, 0, 255, 600, 1000);
  anim(sp_barre, a_barre, 0, 100, 2000, 300, false, lv_anim_path_linear);
  lv_timer_create(fin_splash, 2700, NULL);
}

// ---------- previsions de la station ----------
static Ic ic_code(int code, int hh) {
  bool nuit = hh < 8 || hh >= 17;
  if (code <= 1) return nuit ? Ic{IC_MOON, 0xb9c4ff} : Ic{IC_SUN, 0xffb000};
  if (code <= 3 || code == 45 || code == 48) return Ic{IC_CLOUD, 0xcfcfcf};
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return Ic{IC_SNOW, 0x9fd0ff};
  return Ic{IC_RAIN, 0x9fd0ff};
}
static const char *lib_code(int c) {
  if (c == 0) return "Dégagé"; if (c == 1) return "Plutôt dégagé"; if (c == 2) return "Éclaircies"; if (c == 3) return "Couvert";
  if (c == 45 || c == 48) return "Brouillard"; if (c >= 51 && c <= 57) return "Bruine"; if (c == 66 || c == 67) return "Pluie verglaçante";
  if (c >= 61 && c <= 65) return "Pluie"; if (c >= 71 && c <= 77) return "Neige"; if (c >= 80 && c <= 82) return "Averses";
  if (c == 85 || c == 86) return "Averses de neige"; if (c >= 95) return "Orage"; return "";
}
static void remplir_prev(bool ok) {
  static int vue = -1;
  if (!ok) {
    if (vue != -2) {
      vue = -2;
      lv_obj_add_flag(acc_halo, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(acc_ico, LV_OBJ_FLAG_HIDDEN); lv_label_set_text(acc_cond, "");
      lv_obj_add_flag(ext_halo, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(ext_ico, LV_OBJ_FLAG_HIDDEN); lv_label_set_text(ext_cond, "");
      lv_obj_clean(ext_h); lv_obj_clean(ext_j);
      for (int i = 0; i < 5; i++) { lv_label_set_text(acc_hr_t[i], ""); lv_label_set_text(acc_hr_i[i], ""); lv_label_set_text(acc_hr_v[i], ""); lv_label_set_text(acc_hr_p[i], ""); lv_label_set_text(acc_hr_u[i], ""); }
      txt_c(ext_h, "Prévisions non disponibles", &f_txt18, MU, 0, 28, 478);
      txt_c(ext_j, "Prévisions non disponibles", &f_txt18, MU, 0, 70, 478);
      lv_label_set_text(ext_val[3], "--"); lv_label_set_text(ext_sub[3], ""); lv_label_set_text(lb_sol2, "");
    }
    return;
  }
  if (vue == P.ver) return;
  vue = P.ver; char b[40];
  Ic c0 = ic_code(P.code[0], P.h[0]);
  lv_label_set_text(acc_ico, c0.g); lv_obj_set_style_text_color(acc_ico, C(c0.c), 0);
  lv_label_set_text(ext_ico, c0.g); lv_obj_set_style_text_color(ext_ico, C(c0.c), 0);
  lv_obj_clear_flag(acc_halo, LV_OBJ_FLAG_HIDDEN); lv_obj_clear_flag(acc_ico, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(ext_halo, LV_OBJ_FLAG_HIDDEN); lv_obj_clear_flag(ext_ico, LV_OBJ_FLAG_HIDDEN);
  lv_label_set_text(acc_cond, lib_code(P.code[0]));
  { char cb[64]; snprintf(cb, sizeof cb, "%s  ·  %.0f° / %.0f°", lib_code(P.code[0]), P.dmin[0], P.dmax[0]); lv_label_set_text(ext_cond, cb); }
  for (int i = 0; i < 5; i++) {
    if (i < P.n) {
      char hb[8]; snprintf(hb, sizeof hb, "%d h", P.h[i]); lv_label_set_text(acc_hr_t[i], hb);
      Ic ic = ic_code(P.code[i], P.h[i]); lv_label_set_text(acc_hr_i[i], ic.g); lv_obj_set_style_text_color(acc_hr_i[i], C(ic.c), 0);
      char vb[8]; snprintf(vb, sizeof vb, "%.0f°", P.temp[i]); lv_label_set_text(acc_hr_v[i], vb);
      if (P.pprob[i] > 0) { char pb[8]; snprintf(pb, sizeof pb, "%d %%", P.pprob[i]); lv_label_set_text(acc_hr_p[i], pb); }
      else lv_label_set_text(acc_hr_p[i], "");
      { char ub[8]; snprintf(ub, sizeof ub, "UV %d", P.uv[i]); lv_label_set_text(acc_hr_u[i], ub); lv_obj_set_style_text_color(acc_hr_u[i], P.uv[i] > 0 ? C(0xffd27a) : MU, 0); }
    } else { lv_label_set_text(acc_hr_t[i], ""); lv_label_set_text(acc_hr_i[i], ""); lv_label_set_text(acc_hr_v[i], ""); lv_label_set_text(acc_hr_p[i], ""); lv_label_set_text(acc_hr_u[i], ""); }
  }
  lv_obj_clean(ext_h);
  int nh = P.n < 24 ? P.n : 24;
  for (int i = 0; i < nh; i++) {
    int w = 68;
    snprintf(b, sizeof b, "%d h", P.h[i]); txt_c(ext_h, b, &f_txt14, MU, i * w, 2, w);
    Ic ic = ic_code(P.code[i], P.h[i]); txt_c(ext_h, ic.g, &f_ico24, C(ic.c), i * w, 20, w);
    snprintf(b, sizeof b, "%.0f°", P.temp[i]); txt_c(ext_h, b, &f_txt18, BL, i * w, 48, w);
    if (P.pprob[i] > 0) { snprintf(b, sizeof b, "%d %%", P.pprob[i]); txt_c(ext_h, b, &f_txt14, C(0x9fd0ff), i * w, 66, w); }
    if (i) { lv_obj_t *l = lv_obj_create(ext_h); lv_obj_set_pos(l, i * w, 6); lv_obj_set_size(l, 1, 70);
             lv_obj_set_style_bg_color(l, LN, 0); lv_obj_set_style_border_width(l, 0, 0); lv_obj_set_style_radius(l, 0, 0); }
  }
  // 7 prochains jours : une ligne par jour
  lv_obj_clean(ext_j);
  static const char *JN[7] = {"Dim", "Lun", "Mar", "Mer", "Jeu", "Ven", "Sam"};
  float gmin = 99, gmax = -99;
  for (int k = 0; k < P.nd; k++) { if (P.dmin[k] < gmin) gmin = P.dmin[k]; if (P.dmax[k] > gmax) gmax = P.dmax[k]; }
  if (gmax - gmin < 4) gmax = gmin + 4;
  for (int k = 0; k < P.nd; k++) {
    int y = k * 27;
    if (k == 0) { lv_obj_t *fd = lv_obj_create(ext_j); lv_obj_set_pos(fd, 6, y); lv_obj_set_size(fd, 466, 26);
      lv_obj_set_style_bg_color(fd, C(0x2a1f08), 0); lv_obj_set_style_radius(fd, 8, 0); lv_obj_set_style_border_width(fd, 0, 0);
      lv_obj_clear_flag(fd, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE); }
    if (k == 0) snprintf(b, sizeof b, "Auj."); else snprintf(b, sizeof b, "%s %d", JN[P.dwd[k] % 7], P.djr[k]);
    txt(ext_j, b, &f_txt14, k ? MU : OR, 14, y + 4);
    Ic ic = ic_code(P.dcode[k], 12); txt_c(ext_j, ic.g, &f_ico24, C(ic.c), 76, y + 1, 30);
    txt(ext_j, lib_code(P.dcode[k]), &f_txt14, SOFT, 114, y + 4);
    snprintf(b, sizeof b, "%.0f°", P.dmin[k]); lv_obj_t *lo = txt(ext_j, b, &f_txt16, C(0x6ab7ff), 246, y + 3); lv_obj_set_width(lo, 40); lv_obj_set_style_text_align(lo, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_t *tr = lv_obj_create(ext_j); lv_obj_set_pos(tr, 296, y + 10); lv_obj_set_size(tr, 100, 6);
    lv_obj_set_style_bg_color(tr, C(0x222222), 0); lv_obj_set_style_radius(tr, 3, 0); lv_obj_set_style_border_width(tr, 0, 0); lv_obj_clear_flag(tr, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    int x0 = (int)((P.dmin[k] - gmin) / (gmax - gmin) * 100), x1 = (int)((P.dmax[k] - gmin) / (gmax - gmin) * 100); if (x1 - x0 < 8) x1 = x0 + 8; if (x1 > 100) { x0 -= x1 - 100; x1 = 100; }
    lv_obj_t *bf = lv_obj_create(tr); lv_obj_set_pos(bf, x0, 0); lv_obj_set_size(bf, x1 - x0, 6);
    lv_obj_set_style_bg_color(bf, C(0x6ab7ff), 0); lv_obj_set_style_bg_grad_color(bf, C(0xffb000), 0); lv_obj_set_style_bg_grad_dir(bf, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_radius(bf, 3, 0); lv_obj_set_style_border_width(bf, 0, 0); lv_obj_clear_flag(bf, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    snprintf(b, sizeof b, "%.0f°", P.dmax[k]); txt(ext_j, b, &f_txt16, BL, 406, y + 3);
    snprintf(b, sizeof b, "%d %%", P.dpp[k]); lv_obj_t *pp = txt(ext_j, b, &f_txt14, P.dpp[k] >= 30 ? C(0x9fd0ff) : MU, 424, y + 4); lv_obj_set_width(pp, 44); lv_obj_set_style_text_align(pp, LV_TEXT_ALIGN_RIGHT, 0);
  }
  // carte SOLEIL
  if (P.lever[0]) {
    lv_label_set_text(ext_val[3], P.lever); lv_label_set_text(lb_sol2, P.coucher);
    int l1 = atoi(P.lever) * 60 + atoi(P.lever + 3), l2 = atoi(P.coucher) * 60 + atoi(P.coucher + 3), dm = l2 - l1;
    snprintf(b, sizeof b, "jour %d h %02d", dm / 60, dm % 60); lv_label_set_text(ext_sub[3], b);
  }
}

// ---------- mise a jour des valeurs reelles ----------
static void maj_reel() {
  char t[48];
  bool frais = M.ok && WiFi.status() == WL_CONNECTED && (millis() - M.t < 300000);
  if (frais) {
    E.exterieur = M.temp;
    snprintf(t, sizeof t, "%.1f", M.temp);
    for (int i = 0; i < 3; i++) if (lb_ext[i]) st(lb_ext[i], t);
    snprintf(t, sizeof t, "%.0f %%", M.hum); st(ext_val[0], t);
    { float g = logf(fmaxf(M.hum, 1.0f) / 100.0f) + 17.62f * M.temp / (243.12f + M.temp); float dew = 243.12f * g / (17.62f - g); snprintf(t, sizeof t, "rosée %.0f°", dew); st(ext_sub[0], t); }
  } else {
    for (int i = 0; i < 3; i++) if (lb_ext[i]) st(lb_ext[i], "--");
    st(ext_val[0], "--"); st(ext_sub[0], "");
  }
  if (frais && M.hpa > 900) {
    const char *z = M.hpa < 980 ? "Tempête" : M.hpa < 1000 ? "Pluie" : M.hpa < 1015 ? "Variable" : M.hpa < 1030 ? "Beau" : "Très beau";
    float pos = constrain((M.hpa - 960.0f) / 90.0f, 0.0f, 1.0f);
    (void)pos; (void)z;
    const char *tend = M.d1 > 0.5f ? "en hausse" : M.d1 < -0.5f ? "en baisse" : "stable";
    snprintf(t, sizeof t, "%.0f", M.hpa); st(ext_val[1], t);
    snprintf(t, sizeof t, "hPa, %s", tend); st(ext_sub[1], t);
    if (P.n > 0) snprintf(t, sizeof t, "%s · %.0f hPa %s", lib_code(P.code[0]), M.hpa, tend);
    else snprintf(t, sizeof t, "%.0f hPa %s", M.hpa, tend);
    st(acc_cond, t);
  } else {
    st(ext_val[1], "--"); st(ext_sub[1], "");
    st(acc_cond, P.n > 0 ? lib_code(P.code[0]) : "");
  }
  remplir_prev(P.ok && WiFi.status() == WL_CONNECTED && (millis() - P.t < 1800000));
  // qualite de l'air
  if (AQ.ok && WiFi.status() == WL_CONNECTED && (millis() - AQ.t < 7200000)) {
    snprintf(t, sizeof t, "%d", AQ.aqi); st(ext_val[2], t);
    lv_color_t ac = AQ.aqi < 40 ? C(0x3ddc97) : AQ.aqi < 60 ? C(0xffb000) : C(0xe5604c);
    st(lb_air_lvl, AQ.lvl); txc(lb_air_lvl, ac);
    lv_obj_update_layout(ext_val[2]); sx(lb_air_lvl, 10 + lv_obj_get_width(ext_val[2]) + 8);
    snprintf(t, sizeof t, "PM2.5 %.0f · PM10 %.0f", AQ.pm25, AQ.pm10); st(ext_sub[2], t);
    sx(air_mark, 10 + constrain(AQ.aqi, 0, 100) * 108 / 100 - 1); lv_obj_clear_flag(air_mark, LV_OBJ_FLAG_HIDDEN);
  } else { st(ext_val[2], "--"); st(lb_air_lvl, ""); st(ext_sub[2], ""); lv_obj_add_flag(air_mark, LV_OBJ_FLAG_HIDDEN); }
  // wifi
  static int vu = -1;
  if (wifi_etat != vu) {
    vu = wifi_etat;
    const char *m = wifi_etat == 2 ? wifi_nom : wifi_etat == 1 ? "connexion..." : wifi_etat == 3 ? "échec" : "non configuré";
    st(lb_wifi_val, m);
    char b[128];
    if (wifi_etat == 2) {
      String ip = WiFi.localIP().toString();
      char t2[64]; snprintf(t2, sizeof t2, "Téléphone : http://%s", ip.c_str()); st(lb_wifi_ip, t2);
      snprintf(b, sizeof b, "Connecté à %s, adresse %s\nSur le téléphone, ouvre http://%s", wifi_nom, ip.c_str(), ip.c_str());
    } else st(lb_wifi_ip, "");
    if (wifi_etat == 2) {}
    else if (wifi_etat == 1) snprintf(b, sizeof b, "Connexion en cours...");
    else if (wifi_etat == 3) {
      const char *r = raison_txt(wifi_raison);
      if (r) snprintf(b, sizeof b, "Échec : %s. Réessaie depuis ton téléphone.", r);
      else snprintf(b, sizeof b, "Échec (code %d). Réessaie depuis ton téléphone.", (int)wifi_raison);
    }
    else b[0] = 0;
    if (b[0]) st(wf_msg, b);
  }
  if (sc_pret) {
    sc_pret = false;
  }
}

static void construire() {
  lv_obj_t *ecran = lv_scr_act();
  lv_obj_set_style_bg_color(ecran, C(0x000000), 0);
  lv_obj_clear_flag(ecran, LV_OBJ_FLAG_SCROLLABLE);
  for (int i = 0; i < 5; i++) {
    pg[i] = lv_obj_create(ecran);
    lv_obj_set_pos(pg[i], 0, 0); lv_obj_set_size(pg[i], LARGEUR, 424);
    lv_obj_set_style_bg_color(pg[i], C(0x000000), 0); lv_obj_set_style_border_width(pg[i], 0, 0);
    lv_obj_set_style_radius(pg[i], 0, 0); lv_obj_set_style_pad_all(pg[i], 0, 0);
    lv_obj_clear_flag(pg[i], LV_OBJ_FLAG_SCROLLABLE);
    if (i) lv_obj_add_flag(pg[i], LV_OBJ_FLAG_HIDDEN);
  }
  page_accueil(pg[0]); page_poele(pg[1]); page_prog(pg[2]); page_ext(pg[3]); page_reg(pg[4]);
  barre_nav(ecran);
  fait_wifi(ecran); fait_edit(ecran); fait_edit2(ecran); fait_hist(ecran); fait_courbe(ecran); fait_sleep(ecran); fait_veille(ecran); fait_noir(ecran); fait_avance(ecran); fait_diag(ecran); fait_aide(ecran);
  fait_splash();
  xTaskCreatePinnedToCore(tache_reseau, "net", 12288, NULL, 1, NULL, 0);
}

void setup() {
  Serial.begin(115200);
  journal_charge(); courbe_charge();
  charger_config();
  {   // cause du dernier redemarrage : visible dans l'historique (utile pour comprendre un plantage)
    esp_reset_reason_t rr = esp_reset_reason();
    const char *cause = rr == ESP_RST_POWERON ? "mise sous tension" : rr == ESP_RST_SW ? "logiciel (mise à jour)" : rr == ESP_RST_PANIC ? "PLANTAGE" :
      (rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT) ? "PLANTAGE (chien de garde)" : rr == ESP_RST_BROWNOUT ? "baisse de tension" : "autre";
    char jt[44]; snprintf(jt, sizeof jt, "Démarrage : %s", cause); g_qui = "Carte"; journal(5, jt); g_qui = "Écran";
    Serial.printf("DEMARRAGE : %s (code %d)\n", cause, (int)rr);
    { Preferences pr; pr.begin("diag", false); diag_boots = pr.getUInt("boots", 0) + 1; diag_prev_mini = pr.getUInt("hmin", 0); pr.putUInt("boots", diag_boots); pr.putUInt("hmin", 0); pr.end();
      if (diag_prev_mini) { char m[44]; snprintf(m, sizeof m, "Mémoire mini avant : %u Ko", (unsigned)(diag_prev_mini / 1024)); g_qui = "Carte"; journal(5, m); g_qui = "Écran"; } }
  }
  delay(500);
  Wire.begin(15, 16);
  delay(50);
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset();   // avant de lire la pile : sans ca mktime() ajoute une heure en trop
  { struct tm t0; memset(&t0, 0, sizeof t0); if (rtc_lire(t0)) { time_t tt = mktime(&t0); if (tt > 1700000000) { struct timeval tv = { tt, 0 }; settimeofday(&tv, nullptr); } } }
  stc8(0);
#if PILOTE_ESP_LCD
  if (!ecran_init()) Serial.println("ECRAN : echec du pilote");
  delay(100);
  stc8(0);
#else
  gfx.init();
  delay(100);
  stc8(0);
  gfx.initDMA();
  gfx.startWrite();
  gfx.fillScreen(TFT_BLACK);
#endif

  lv_init();
  size_t n = LARGEUR * LIGNES_TAMPON;
  lv_color_t *b1 = (lv_color_t *)heap_caps_malloc(n * sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  lv_color_t *b2 = (lv_color_t *)heap_caps_malloc(n * sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  lv_disp_draw_buf_init(&tampon, b1, b2, n);
  lv_disp_drv_init(&pilote);
  pilote.hor_res = LARGEUR; pilote.ver_res = HAUTEUR;
  pilote.flush_cb = envoyer_ecran; pilote.draw_buf = &tampon;
  lv_disp_drv_register(&pilote);
  lv_indev_drv_init(&pilote_tactile);
  pilote_tactile.type = LV_INDEV_TYPE_POINTER; pilote_tactile.read_cb = lire_tactile; pilote_tactile.feedback_cb = retour_tactile;
  lv_indev_drv_register(&pilote_tactile);

  construire();
  rafraichir();
  appliquer_lumi(R.lumi); g_dernier_contact = millis();
  Serial.println("Interface v2 prete.");
  radio_init(); radio_autotest();
  xTaskCreatePinnedToCore(tache_dht, "dht", 4096, nullptr, 1, nullptr, 0);   // sonde de temperature (IO20)
  { char t[80];
    if (radio_ok()) snprintf(t, sizeof t, "Radio CC1101 : détectée (version 0x%02X)", radio_version);
    else snprintf(t, sizeof t, "Radio CC1101 : pas de réponse (0x%02X) : vérifie le câblage", radio_version);
    lv_label_set_text(lb_radio, t); lv_obj_set_style_text_color(lb_radio, radio_ok() ? VERT : C(0xff6a5a), 0); }
  Serial.printf("RAM interne libre : %u octets\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  {   // si la boucle principale reste bloquee 20 s, la carte redemarre toute seule
    esp_task_wdt_config_t wc = {}; wc.timeout_ms = 20000; wc.idle_core_mask = 0; wc.trigger_panic = true;
    if (esp_task_wdt_reconfigure(&wc) != ESP_OK) esp_task_wdt_init(&wc);
    esp_task_wdt_add(NULL);
  }
}

// Capture d'ecran : la commande "SNAP" sur le port serie renvoie l'image en demi-resolution,
// ligne par ligne (marque A5 5A, numero de ligne, 400 pixels RGB565), a 460800 bauds
static void capture() {
  lv_img_dsc_t *im = lv_snapshot_take(lv_scr_act(), LV_IMG_CF_TRUE_COLOR);
  if (!im) { Serial.println("SNAP ERREUR"); return; }
  Serial.println("SNAPDEBUT"); Serial.flush();
  Serial.updateBaudRate(460800); delay(600);
  const uint16_t *px = (const uint16_t *)im->data;
  static uint8_t pk[4 + 800];
  for (int y = 0; y < 240; y++) {
    pk[0] = 0xA5; pk[1] = 0x5A; pk[2] = y & 255; pk[3] = y >> 8;
    for (int x = 0; x < 400; x++) { uint16_t v = px[(y * 2) * LARGEUR + x * 2]; pk[4 + x * 2] = v & 255; pk[5 + x * 2] = v >> 8; }
    Serial.write(pk, sizeof pk); Serial.flush(); delay(3);
  }
  Serial.flush(); delay(100);
  Serial.updateBaudRate(115200);
  lv_snapshot_free(im);
}

void loop() {
  esp_task_wdt_reset();
  if (Serial.available()) {
    static char cmd[8]; static int n = 0;
    while (Serial.available()) { char c = Serial.read(); if (c == 10 || c == 13) { cmd[n] = 0; if (!strcmp(cmd, "SNAP")) capture(); else if (cmd[0] == 80 && cmd[1] >= 48 && cmd[1] <= 52) { int k = cmd[1] - 48; for (int q = 0; q < 5; q++) { if (q == k) lv_obj_clear_flag(pg[q], LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(pg[q], LV_OBJ_FLAG_HIDDEN); } maj_nav(k); g_page = k; } else if (!strcmp(cmd, "WIFI")) ouvrir_wifi(NULL); else if (!strcmp(cmd, "HIST")) ouvrir_hist(NULL); else if (!strcmp(cmd, "SLP")) ouvrir_sleep(NULL); else if (!strcmp(cmd, "NEW")) ouvrir_edit_i(-1); else if (!strcmp(cmd, "AP")) net_cmd = 3; else if (!strcmp(cmd, "VEI")) ouvrir_veille(NULL); n = 0; } else if (n < 7) cmd[n++] = c; }
  }
  static uint32_t derniere = 0;
  if (millis() - derniere > 1000) {
    derniere = millis();
    uint32_t s = 0;
    static const char *JS[7] = {"Dimanche", "Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi"};
    static const char *MS[12] = {"janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre"};
    time_t now = time(nullptr);
    if (now > 1700000000) {
      struct tm tm; localtime_r(&now, &tm); s = tm.tm_hour * 3600 + tm.tm_min * 60 + tm.tm_sec;
      char dt[40]; snprintf(dt, sizeof dt, "%s %d %s", JS[tm.tm_wday], tm.tm_mday, MS[tm.tm_mon]); st(lb_date, dt);
    } else st(lb_date, "Heure non réglée");
    maj_reel();
    bool heure = now > 1700000000;
    if (heure) {
      struct tm tn; localtime_r(&now, &tn);
      int cible = (R.nuit_auto && en_nuit(tn.tm_hour, tn.tm_min)) ? R.nuit_lumi : R.lumi;
      if (cible != g_pct_actuel) { if (g_noir) g_pct_actuel = cible; else appliquer_lumi(cible); }
      bool nuit_ = R.nuit_auto && en_nuit(tn.tm_hour, tn.tm_min);
      uint32_t calme = millis() - g_dernier_contact;
      bool eteindre = nuit_ ? (R.noir_nuit && calme > (uint32_t)R.reveil_s * 1000UL)
                            : (R.noir_jour && R.veille_min > 0 && calme > (uint32_t)R.veille_min * 60000UL);
      if (eteindre && !g_noir) { g_noir = true; stc8(245); }   // 245 : retroeclairage coupe
      else if (!eteindre && g_noir) { g_noir = false; appliquer_lumi(g_pct_actuel); }   // plus de raison de rester eteint (fin de nuit, reglage change)
    }
    if (R.veille_min > 0 && g_page != 0 && millis() - g_dernier_contact > (uint32_t)R.veille_min * 60000UL) {
      bool ouvert = !lv_obj_has_flag(pg_edit, LV_OBJ_FLAG_HIDDEN) || !lv_obj_has_flag(pg_sleep, LV_OBJ_FLAG_HIDDEN) ||
                    !lv_obj_has_flag(pg_wifi, LV_OBJ_FLAG_HIDDEN) || !lv_obj_has_flag(pg_hist, LV_OBJ_FLAG_HIDDEN) || !lv_obj_has_flag(pg_veille, LV_OBJ_FLAG_HIDDEN);
      if (!ouvert) {
        for (int q = 0; q < 5; q++) { if (q == 0) lv_obj_clear_flag(pg[q], LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(pg[q], LV_OBJ_FLAG_HIDDEN); }
        maj_nav(0); g_page = 0; g_dernier_contact = millis();
      }
    }
    char t[8]; if (heure) snprintf(t, sizeof t, "%02u:%02u", (unsigned)(s / 3600 % 24), (unsigned)(s / 60 % 60)); else snprintf(t, sizeof t, "--:--");
    for (int i = 0; i < 5; i++) st(lb_heure[i], t);
    {
      static bool avait = false;
      bool v = sonde_valide();
      if (v) E.temperature = sonde_temp;
      if (avait && !v) { g_qui = "Carte"; journal(5, "Sonde de température perdue"); g_qui = "Écran"; }
      avait = v;
      char u[16]; if (v) snprintf(u, sizeof u, "%.1f", E.temperature); else snprintf(u, sizeof u, "--.-");
      for (int i = 0; i < 2; i++) st(lb_temp[i], u);
      { char hu[12]; if (v) snprintf(hu, sizeof hu, "%.0f %%", sonde_hum); else snprintf(hu, sizeof hu, "-- %%"); st(acc_hum_lbl, hu); }   // humidite de la piece, lue sur la sonde
    }
    { static uint32_t dernier_sv = 0; if (!dernier_sv) dernier_sv = millis() | 1; else if (millis() - dernier_sv >= 7200000UL) { dernier_sv = millis() | 1; courbe_sauve(); } }
    { static uint32_t dernier_cr = 0; if (heure && (dernier_cr == 0 || millis() - dernier_cr >= 300000UL) && courbe_ajoute(now)) dernier_cr = millis() | 1; }
    maj_marq();
    g_qui = "Auto";
    if (heure) { struct tm tp; time_t n3 = now; localtime_r(&n3, &tp); programmes_executer(tp); }
    if (E.sleep_ && heure) {
      struct tm t2; time_t n2 = now; localtime_r(&n2, &t2);
      if (t2.tm_hour == E.sleep_h && t2.tm_min == E.sleep_m) {
        E.sleep_ = false; if (E.marche) { E.marche = false; ordre("marche off (sleep)"); journal(0, "Poêle éteint (SLEEP)"); }
        rafraichir();
      }
    }
    g_qui = "Écran";
    // garde l'heure a jour dans l'horloge a pile, pour qu'elle soit juste des le demarrage sans Wi-Fi
    static bool rtc_ecrite = false; static uint32_t dernier_rtc = 0;
    if (heure && (!rtc_ecrite || millis() - dernier_rtc > 3600000)) {
      struct tm tw; localtime_r(&now, &tw); rtc_ecrire(tw); rtc_ecrite = true; dernier_rtc = millis();
    }
  }
  if (web_q) { WCmd c; while (xQueueReceive(web_q, &c, 0) == pdTRUE) { appliquer_web(c); web_fait = c.seq; } }   // ordres du telephone
  if (net_reboot) { net_reboot = false; g_qui = "Carte"; journal(5, "Wi-Fi perdu : redémarrage"); g_qui = "Écran"; reboot_a = millis() + 1500; }
  if (reboot_a && millis() > reboot_a) { journal_sauve(); courbe_sauve(); sauver_config(); delay(200); ESP.restart(); }
  radio_sync(); radio_thermo();
  if (jsale && millis() - jsale > 20000) { jsale = 0; journal_sauve(); }
  if (g_dht_evt) {
    uint8_t e = g_dht_evt; g_dht_evt = 0; char t[44];
    if (e == 1) snprintf(t, sizeof t, "Sonde muette (ligne %s), courant coupé 3 s", g_dht_niv ? "haute" : "basse");
    else snprintf(t, sizeof t, "Sonde revenue après %d échecs", (int)g_dht_n);
    g_qui = "Carte"; journal(5, t); g_qui = "Écran";
  }
  if (millis() - diag_ecrit > 300000UL) {
    diag_ecrit = millis(); uint32_t m = (uint32_t)esp_get_minimum_free_heap_size();
    Preferences pr; pr.begin("diag", false); if (pr.getUInt("hmin", 0) != m) pr.putUInt("hmin", m); pr.end();
  }
  if (cfg_sale && millis() - cfg_sale > 26000) { cfg_sale = 0; sauver_config(); }
  // flamme animee sur l'accueil, seulement quand le poele est allume
  if (acc_fl_ico) {
    static uint32_t danim = 0;
    if (E.marche) { if (millis() - danim > 60) { danim = millis();
      int op = 70 + (int)(30.0f * (0.5f + 0.5f * sinf(millis() / 350.0f))); lv_obj_set_style_text_opa(acc_fl_ico, op * 255 / 100, 0); } }
    else lv_obj_set_style_text_opa(acc_fl_ico, 255, 0);
  }
  lv_timer_handler();
  delay(5);
}
