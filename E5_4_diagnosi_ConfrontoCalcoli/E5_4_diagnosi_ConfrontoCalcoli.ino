/*
 * IL CHIP CHE IMPARA — DIAGNOSI di E5.4.
 *
 * La scheda giudica due finestre gia' registrate (sono nel file
 * finestre_di_prova.h, accanto a questo) e stampa due cose:
 *   1. alcuni numeri dell'MFCC (il calcolo che trasforma il suono in numeri);
 *   2. il giudizio del modello.
 *
 * Non serve il microfono, non serve la microSD. Strumenti come sempre:
 * XIAO_ESP32S3, USB CDC On Boot Enabled, PSRAM OPI PSRAM.
 */
#include <Voce_inferencing.h>
#include "finestre_di_prova.h"

static const int16_t *sorgente;
static int dammi_audio(size_t offset, size_t length, float *out_ptr) {
  numpy::int16_to_float(&sorgente[offset], out_ptr, length);
  return 0;
}

void prova(const char *nome, const int16_t *dati) {
  sorgente = dati;
  signal_t segnale;
  segnale.total_length = EI_CLASSIFIER_RAW_SAMPLE_COUNT;
  segnale.get_data = &dammi_audio;

  ei::matrix_t mfcc(1, EI_CLASSIFIER_NN_INPUT_FRAME_SIZE);
  extract_mfcc_features(&segnale, &mfcc, (void *)&ei_dsp_config_1135493_2, EI_CLASSIFIER_FREQUENCY);
  double somma = 0;
  float minimo = 1e9, massimo = -1e9;
  for (size_t i = 0; i < mfcc.cols; i++) {
    somma += mfcc.buffer[i];
    if (mfcc.buffer[i] < minimo) minimo = mfcc.buffer[i];
    if (mfcc.buffer[i] > massimo) massimo = mfcc.buffer[i];
  }
  Serial.printf("%s: MFCC somma %.3f  min %.3f  max %.3f  primi %.3f %.3f %.3f %.3f  ultimo %.3f\n",
                nome, somma, minimo, massimo, mfcc.buffer[0], mfcc.buffer[1], mfcc.buffer[2],
                mfcc.buffer[3], mfcc.buffer[649]);

  ei_impulse_result_t risultato = { 0 };
  run_classifier(&segnale, &risultato, false);
  Serial.print("         Modello:");
  for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    Serial.printf(" %s %.2f", risultato.classification[i].label, risultato.classification[i].value);
  }
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) delay(50);
  delay(1000);

  Serial.println("--- DIAGNOSI E5.4: confronto dei calcoli con il computer ---");
#ifdef ESP_NN
  Serial.println("Acceleratore della rete neurale (ESP-NN): ACCESO");
#else
  Serial.println("Acceleratore della rete neurale (ESP-NN): spento");
#endif
#if EIDSP_USE_ESP_DSP
  Serial.println("Acceleratore del calcolo del suono (ESP-DSP): ACCESO");
#else
  Serial.println("Acceleratore del calcolo del suono (ESP-DSP): spento");
#endif
  prova("accendi", finestra_accendi);
  prova("spegni ", finestra_spegni);
  Serial.println("Fine. (Premi Reset per ripetere.)");
}

void loop() {}
