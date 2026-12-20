/*
 * IL CHIP CHE IMPARA — Modulo 7, esercizi E7.1 ed E7.2
 * "Il primo scatto" e "Il dataset fatto dalla scheda"
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense, con la scheda Sense innestata e una
 *          microSD inserita (fino a 32 GB, formattata FAT32)
 * Scopo:   scattare foto quadrate da 240x240 pixel e salvarle sulla microSD
 *          con un nome che Edge Impulse sa trasformare da solo in etichetta.
 *          Scrivi l'etichetta nel monitor seriale e premi Invio: la scheda
 *          scatta una raffica di foto, una al secondo. I file si chiamano,
 *          per esempio, tazza.001.jpg, tazza.002.jpg, e così via.
 *          E' lo stesso registratore di E4.2, con la fotocamera al posto
 *          del microfono.
 *
 * Prima di caricare, in Arduino IDE -> Strumenti:
 *   Scheda ............... XIAO_ESP32S3
 *   USB CDC On Boot ...... Enabled
 *   PSRAM ................ OPI PSRAM    <- indispensabile: il fotogramma
 *                                          vive nella PSRAM
 *
 * Core arduino-esp32 3.x (scritto per la 3.3.11).
 * Monitor seriale a 115200 baud, con "A capo (NL)" selezionato in basso.
 *
 * STATO: COMPILA, DA PROVARE SU SCHEDA. Scritto il 18/09/2026.
 *        Da verificare: che fotocamera e microSD convivano senza errori,
 *        il PID stampato all'avvio, il peso tipico di una foto in KB,
 *        e se l'immagine esce diritta o capovolta.
 */

#include "esp_camera.h"
#include <FS.h>
#include <SD.h>

// I piedini della fotocamera sulla XIAO ESP32-S3 Sense. Sono fissi, saldati
// sulla scheda: non si scelgono, si copiano.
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

// Come in E4.2: la microSD usa il GPIO 21, che e' anche il LED della scheda.
// Per questo qui il LED non si usa.
const int SD_CS = 21;

const int FOTO_PER_RAFFICA = 10;
const unsigned long PAUSA_MS = 1000;   // il tempo di spostare un po' l'oggetto

String etichetta = "";

// Tiene solo lettere minuscole, cifre e trattino, come in E4.2.
String pulisci(String testo) {
  testo.trim();
  testo.toLowerCase();
  String risultato = "";
  for (size_t i = 0; i < testo.length(); i++) {
    char c = testo[i];
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-') risultato += c;
  }
  return risultato;
}

// Cerca il primo numero libero: tazza.001.jpg, tazza.002.jpg, ...
// Tre cifre invece delle due di E4.2: qui le foto sono centinaia.
String prossimoNomeFile(const String &nome) {
  for (int n = 1; n <= 999; n++) {
    char percorso[48];
    snprintf(percorso, sizeof(percorso), "/%s.%03d.jpg", nome.c_str(), n);
    if (!SD.exists(percorso)) return String(percorso);
  }
  return "";
}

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

  // Quadrata, e non 320x240: il modello vuole un quadrato, e se la foto lo
  // e' gia' non c'e' niente da tagliare ne' da schiacciare.
  config.frame_size   = FRAMESIZE_240X240;
  config.pixel_format = PIXFORMAT_JPEG;
  config.jpeg_quality = 10;                  // piu' basso = piu' fedele
  config.fb_count     = 1;
  config.fb_location  = CAMERA_FB_IN_PSRAM;  // il fotogramma sta nella PSRAM
  config.grab_mode    = CAMERA_GRAB_LATEST;

  if (esp_camera_init(&config) != ESP_OK) return false;

  // Chi e' la fotocamera: 0x26 per la OV2640, 0x3660 per la OV3660, che
  // Seeed monta sulle schede piu' recenti. Per questo libro vanno bene tutte e due.
  sensor_t *s = esp_camera_sensor_get();
  Serial.print("Fotocamera avviata, PID 0x");
  Serial.println(s->id.PID, HEX);
  return true;
}

// Butta via qualche fotogramma: esposizione e bilanciamento del bianco
// hanno bisogno di un attimo per adattarsi alla luce.
void scaldaFotocamera(int quanti) {
  for (int i = 0; i < quanti; i++) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb) esp_camera_fb_return(fb);
  }
}

bool scatta(const String &percorso) {
  scaldaFotocamera(1);                 // il fotogramma vecchio non ci serve
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Nessun fotogramma dalla fotocamera.");
    return false;
  }

  File file = SD.open(percorso, FILE_WRITE);
  if (!file) {
    Serial.println("Impossibile creare il file sulla microSD.");
    esp_camera_fb_return(fb);
    return false;
  }
  size_t scritti = file.write(fb->buf, fb->len);
  size_t dimensione = fb->len;
  file.close();
  esp_camera_fb_return(fb);   // il fotogramma va restituito, come la memoria di E4.2

  if (scritti != dimensione) {
    Serial.println("Il file e' stato scritto solo in parte. La microSD e' piena?");
    return false;
  }

  Serial.print("Salvato ");
  Serial.print(percorso);
  Serial.print(" (");
  Serial.print(dimensione / 1024);
  Serial.println(" KB)");
  return true;
}

void raffica() {
  Serial.print("Raffica di ");
  Serial.print(FOTO_PER_RAFFICA);
  Serial.println(" foto. Fra uno scatto e l'altro sposta un poco l'oggetto.");
  for (int i = 3; i > 0; i--) {
    Serial.print(i);
    Serial.println("...");
    delay(1000);
  }

  for (int i = 0; i < FOTO_PER_RAFFICA; i++) {
    String percorso = prossimoNomeFile(etichetta);
    if (percorso == "") {
      Serial.println("Ci sono gia' 999 foto con questa etichetta. Usane un'altra.");
      return;
    }
    if (!scatta(percorso)) return;
    delay(PAUSA_MS);
  }
}

void setup() {
  Serial.begin(115200);

  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) {
    delay(50);
  }

  if (!psramFound()) {
    Serial.println("PSRAM non attiva: la fotocamera non ha dove mettere il fotogramma.");
    Serial.println("Strumenti -> PSRAM -> OPI PSRAM, poi ricarica lo sketch.");
    while (true) delay(1000);
  }

  if (!avviaFotocamera()) {
    Serial.println("Fotocamera NON avviata.");
    Serial.println("La scheda Sense e' innestata bene? Il connettore della fotocamera e' chiuso?");
    while (true) delay(1000);
  }
  scaldaFotocamera(10);

  if (!SD.begin(SD_CS)) {
    Serial.println("microSD non trovata.");
    Serial.println("E' inserita fino in fondo? E' da 32 GB al massimo, formattata FAT32?");
    while (true) delay(1000);
  }

  Serial.println("Fotografo pronto.");
  Serial.println("Scrivi l'etichetta (per esempio: tazza) e premi Invio.");
  Serial.println("Premendo solo Invio, scatti un'altra raffica con l'ultima etichetta.");
}

void loop() {
  if (!Serial.available()) {
    delay(20);
    return;
  }

  String riga = Serial.readStringUntil('\n');
  String nuova = pulisci(riga);
  if (nuova.length() > 0) etichetta = nuova;

  if (etichetta.length() == 0) {
    Serial.println("Prima scrivi un'etichetta.");
    return;
  }

  raffica();
  Serial.println("Scrivi un'altra etichetta, oppure premi Invio per un'altra raffica.");
}
