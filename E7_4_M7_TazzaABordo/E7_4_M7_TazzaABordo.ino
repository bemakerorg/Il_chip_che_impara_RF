/*
 * IL CHIP CHE IMPARA — Modulo 7, esercizio E7.3
 * "Classificare un'immagine"
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense, con la scheda Sense innestata.
 *          Niente microSD: qui la scheda guarda e decide, non salva.
 * Scopo:   scattare una foto, ridurla alla misura del modello e chiedergli
 *          se sul tavolo c'e' la tazza. Il LED si accende quando c'e'.
 *          Il monitor seriale mostra le due confidenze e quanto tempo ha
 *          richiesto ogni passaggio: sono i numeri da scrivere sul quaderno.
 *
 * PRIMA di caricare:
 *   - la libreria del tuo progetto Vista: Deployment -> Arduino library ->
 *     Build, poi Sketch -> #include libreria -> Aggiungi libreria .ZIP
 *   - Strumenti -> PSRAM -> OPI PSRAM
 *   - Strumenti -> Partition Scheme -> Maximum APP (da verificare se serve)
 *
 * Core arduino-esp32 3.x. Monitor seriale a 115200 baud.
 */

// ---- Il nome di questo file cambia con il nome del tuo progetto ----------
#include <Vista_inferencing.h>

#include "edge-impulse-sdk/dsp/image/image.hpp"
#include "esp_camera.h"
#include "img_converters.h"

#if EI_CLASSIFIER_SENSOR != EI_CLASSIFIER_SENSOR_CAMERA
#error "Questa libreria non e' di un progetto di immagini: hai incluso quella giusta?"
#endif

// ---- La fotocamera, esattamente come in E7.1 ------------------------------
#define PWDN_GPIO_NUM   -1
#define RESET_GPIO_NUM  -1
#define XCLK_GPIO_NUM   10
#define SIOD_GPIO_NUM   40
#define SIOC_GPIO_NUM   39
#define Y9_GPIO_NUM     48
#define Y8_GPIO_NUM     11
#define Y7_GPIO_NUM     12
#define Y6_GPIO_NUM     14
#define Y5_GPIO_NUM     16
#define Y4_GPIO_NUM     18
#define Y3_GPIO_NUM     17
#define Y2_GPIO_NUM     15
#define VSYNC_GPIO_NUM  38
#define HREF_GPIO_NUM   47
#define PCLK_GPIO_NUM   13

const int LED_UTENTE = 21;      // acceso a livello BASSO. Qui la microSD non c'e'.
const int LATO = 240;           // la foto e' quella di E7.1: 240x240
const float SOGLIA = 0.70f;

// Il fotogramma decompresso: 240 x 240 pixel x 3 colori = 172 800 byte.
// Nella memoria interna non ci sta insieme al modello: va nella PSRAM.
static uint8_t *immagine = nullptr;

bool avviaFotocamera() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk  = XCLK_GPIO_NUM;
  config.pin_pclk  = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href  = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn  = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.frame_size   = FRAMESIZE_240X240;   // come le foto del dataset
  config.pixel_format = PIXFORMAT_JPEG;      // come le foto del dataset
  config.jpeg_quality = 10;
  config.fb_count     = 1;
  config.fb_location  = CAMERA_FB_IN_PSRAM;
  config.grab_mode    = CAMERA_GRAB_LATEST;
  return esp_camera_init(&config) == ESP_OK;
}

// Scatta, decomprime e riduce alla misura del modello (di solito 96x96).
// E' la stessa strada che hanno fatto le foto del dataset: JPEG a 240x240,
// poi ridotte. Se la scheda prendesse una scorciatoia — per esempio chiedere
// alla fotocamera direttamente 96x96 — il modello vedrebbe immagini un po'
// diverse da quelle su cui ha studiato. E' la lezione del 3.1.
bool guarda() {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) return false;
  bool ok = fmt2rgb888(fb->buf, fb->len, PIXFORMAT_JPEG, immagine);
  esp_camera_fb_return(fb);
  if (!ok) return false;

  ei::image::processing::crop_and_interpolate_rgb888(
    immagine, LATO, LATO,
    immagine, EI_CLASSIFIER_INPUT_WIDTH, EI_CLASSIFIER_INPUT_HEIGHT);
  return true;
}

// Il modello chiede i pixel uno alla volta, ciascuno impacchettato in un
// numero solo: rosso, verde e blu uno accanto all'altro.
// fmt2rgb888 li consegna nell'ordine blu-verde-rosso: qui si rimettono a
// posto. Se ti dimentichi di farlo, il modello vede il mondo coi colori
// scambiati, e non te lo dice.
static int dammi_pixel(size_t offset, size_t length, float *out_ptr) {
  size_t i = offset * 3;
  for (size_t k = 0; k < length; k++) {
    out_ptr[k] = (immagine[i + 2] << 16) + (immagine[i + 1] << 8) + immagine[i];
    i += 3;
  }
  return 0;
}

void setup() {
  Serial.begin(115200);

  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) {
    delay(50);
  }

  pinMode(LED_UTENTE, OUTPUT);
  digitalWrite(LED_UTENTE, HIGH);   // spento

  if (!psramFound()) {
    Serial.println("PSRAM non attiva: Strumenti -> PSRAM -> OPI PSRAM, poi ricarica.");
    while (true) delay(1000);
  }
  immagine = (uint8_t *)ps_malloc(LATO * LATO * 3);
  if (!immagine) {
    Serial.println("Non c'e' posto nella PSRAM per il fotogramma.");
    while (true) delay(1000);
  }
  if (!avviaFotocamera()) {
    Serial.println("Fotocamera NON avviata. La scheda Sense e' innestata bene?");
    while (true) delay(1000);
  }
  for (int i = 0; i < 10; i++) {    // la luce si assesta, come in E7.1
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb) esp_camera_fb_return(fb);
  }

  Serial.print("Il modello guarda immagini da ");
  Serial.print(EI_CLASSIFIER_INPUT_WIDTH);
  Serial.print("x");
  Serial.print(EI_CLASSIFIER_INPUT_HEIGHT);
  Serial.println(" pixel. Pronto.");
}

void loop() {
  unsigned long t0 = millis();
  if (!guarda()) {
    Serial.println("Scatto fallito.");
    delay(500);
    return;
  }
  unsigned long msScatto = millis() - t0;

  signal_t segnale;
  segnale.total_length = EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT;
  segnale.get_data = &dammi_pixel;

  ei_impulse_result_t risultato = { 0 };
  if (run_classifier(&segnale, &risultato, false) != EI_IMPULSE_OK) {
    Serial.println("run_classifier ha restituito un errore.");
    delay(500);
    return;
  }

  float tazza = 0.0f;
  for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    Serial.print(risultato.classification[i].label);
    Serial.print(" ");
    Serial.print(risultato.classification[i].value, 2);
    Serial.print("   ");
    if (strcmp(risultato.classification[i].label, "tazza") == 0) {
      tazza = risultato.classification[i].value;
    }
  }

  // I tre tempi che vanno sul quaderno.
  Serial.print("| scatto ");
  Serial.print(msScatto);
  Serial.print(" ms, DSP ");
  Serial.print(risultato.timing.dsp);
  Serial.print(" ms, inferenza ");
  Serial.print(risultato.timing.classification);
  Serial.println(" ms");

  digitalWrite(LED_UTENTE, tazza >= SOGLIA ? LOW : HIGH);   // LOW = acceso
}
