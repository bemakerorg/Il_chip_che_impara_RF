/*
 * IL CHIP CHE IMPARA — Modulo 7, esercizio E7.6
 * "La scheda conta i tappi"
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense, con la scheda Sense innestata,
 *          fissata sul supporto e rivolta verso il tavolo.
 * Scopo:   contare i tappi di bottiglia nell'inquadratura e dire dove
 *          stanno. E misurare quanti fotogrammi al secondo la scheda
 *          riesce davvero a guardare: e' il numero da scrivere sul quaderno,
 *          al posto di quelli che trovi in giro.
 *
 * PRIMA di caricare:
 *   - la libreria del progetto Tappi di E7.5 (Sketch -> Includi libreria ->
 *     Aggiungi libreria .ZIP)
 *   - accanto a questo file deve esserci build_opt.h: spegne ESP-NN, come
 *     in E7.4. Senza, la scheda si riavvia all'infinito
 *   - Strumenti -> PSRAM -> OPI PSRAM
 *   - Strumenti -> Partition Scheme -> Maximum APP (7.9MB APP No OTA/No FS)
 *
 * Core arduino-esp32 3.x. Monitor seriale a 115200 baud.
 *
 * STATO: PROVATO SU SCHEDA IL 20/11/2026. Sketch 430 555 byte (5%),
 *        variabili 12%. Circa 0,3 fotogrammi al secondo: inferenza di
 *        circa 3,5 secondi, perche' ESP-NN e' spento.
 */

// ---- Il nome di questo file cambia con il nome del tuo progetto ----------
#include <Tappi_inferencing.h>

#include "edge-impulse-sdk/dsp/image/image.hpp"
#include "esp_camera.h"
#include "img_converters.h"

#if EI_CLASSIFIER_OBJECT_DETECTION != 1
#error "Questa libreria non e' di un progetto FOMO: hai incluso quella giusta?"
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

const int LATO = 240;
static uint8_t *immagine = nullptr;

// Per la media dei fotogrammi al secondo: un fotogramma solo mente,
// dieci di fila dicono la verita'.
const int MEDIA_SU = 10;
unsigned long sommaMs = 0;
int fotogrammi = 0;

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
  config.frame_size   = FRAMESIZE_240X240;
  config.pixel_format = PIXFORMAT_JPEG;
  config.jpeg_quality = 10;
  config.fb_count     = 1;
  config.fb_location  = CAMERA_FB_IN_PSRAM;
  config.grab_mode    = CAMERA_GRAB_LATEST;
  return esp_camera_init(&config) == ESP_OK;
}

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

// Come in E7.4: da blu-verde-rosso a rosso-verde-blu.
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

  if (!psramFound()) {
    Serial.println("PSRAM non attiva: Strumenti -> PSRAM -> OPI PSRAM, poi ricarica.");
    while (true) delay(1000);
  }
  immagine = (uint8_t *)ps_malloc(LATO * LATO * 3);
  if (!immagine || !avviaFotocamera()) {
    Serial.println("Fotocamera NON avviata, o PSRAM piena.");
    while (true) delay(1000);
  }
  for (int i = 0; i < 10; i++) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb) esp_camera_fb_return(fb);
  }
  Serial.println("Conto i tappi.");
}

void loop() {
  unsigned long t0 = millis();
  if (!guarda()) {
    Serial.println("Scatto fallito.");
    delay(500);
    return;
  }

  signal_t segnale;
  segnale.total_length = EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT;
  segnale.get_data = &dammi_pixel;

  ei_impulse_result_t risultato = { 0 };
  if (run_classifier(&segnale, &risultato, false) != EI_IMPULSE_OK) {
    Serial.println("run_classifier ha restituito un errore.");
    delay(500);
    return;
  }
  unsigned long msGiro = millis() - t0;   // scatto + DSP + inferenza: tutto

  // FOMO non restituisce riquadri veri: restituisce le celle della griglia
  // in cui ha visto il centro di un oggetto. Ogni cella accesa e' un tappo.
  int tappi = 0;
  for (uint32_t i = 0; i < risultato.bounding_boxes_count; i++) {
    ei_impulse_result_bounding_box_t c = risultato.bounding_boxes[i];
    if (c.value == 0) continue;           // cella vuota
    tappi++;
    Serial.print("  ");
    Serial.print(c.label);
    Serial.print(" in (");
    Serial.print(c.x + c.width / 2);      // il centro, in pixel del modello
    Serial.print(", ");
    Serial.print(c.y + c.height / 2);
    Serial.print(") sicuro al ");
    Serial.print(c.value * 100, 0);
    Serial.println("%");
  }
  Serial.print("TAPPI: ");
  Serial.print(tappi);
  Serial.print("   (DSP ");
  Serial.print(risultato.timing.dsp);
  Serial.print(" ms, inferenza ");
  Serial.print(risultato.timing.classification);
  Serial.print(" ms, giro completo ");
  Serial.print(msGiro);
  Serial.println(" ms)");

  sommaMs += msGiro;
  fotogrammi++;
  if (fotogrammi == MEDIA_SU) {
    Serial.print("=== Fotogrammi al secondo, media degli ultimi ");
    Serial.print(MEDIA_SU);
    Serial.print(": ");
    Serial.print(1000.0f * MEDIA_SU / sommaMs, 1);
    Serial.println(" ===");
    sommaMs = 0;
    fotogrammi = 0;
  }
}
