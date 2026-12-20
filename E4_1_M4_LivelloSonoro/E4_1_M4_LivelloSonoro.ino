/*
 * IL CHIP CHE IMPARA — Modulo 4, esercizio E4.1
 * "Il microfono è vivo?"
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense
 * Scopo:   leggere il microfono digitale della scheda e stampare, dieci volte
 *          al secondo, un numero che dice quanto è forte il suono. Batti le
 *          mani: il numero deve salire. Se sale, il microfono funziona e
 *          possiamo registrare il dataset.
 *
 * Prima di caricare, in Arduino IDE -> Strumenti:
 *   Scheda ............... XIAO_ESP32S3
 *   USB CDC On Boot ...... Enabled
 *   PSRAM ................ OPI PSRAM
 *
 * Core arduino-esp32 3.x (provato sulla 3.3.11). Con i core 2.x la libreria
 * del microfono ha un altro nome e altre funzioni: questo sketch non compila.
 *
 * Monitor seriale a 115200 baud, oppure Strumenti -> Serial Plotter.
 *
 * STATO: PROVATO SU SCHEDA il 15/09/2026. Silenzio in camera: circa 6-30.
 *        Battito di mani: 150-450; molto vicino o colpo sul tavolo: oltre 1500.
 */

#include <ESP_I2S.h>

// Il microfono della XIAO Sense è di tipo PDM e usa due soli fili:
// il clock sul GPIO 42 e i dati sul GPIO 41. Il microfono sta sulla scheda
// di espansione Sense (quella della fotocamera): deve essere innestata.
const int MIC_CLOCK = 42;
const int MIC_DATI  = 41;

const uint32_t FREQUENZA = 16000;  // campioni al secondo
const size_t   BLOCCO    = 1600;   // un decimo di secondo di audio

I2SClass microfono;
int16_t campioni[BLOCCO];

// Riempie il blocco di campioni. readBytes può restituire meno byte di
// quelli chiesti, quindi continuiamo finché il blocco è pieno.
bool leggiBlocco() {
  size_t daLeggere = sizeof(campioni);
  size_t letti = 0;
  while (letti < daLeggere) {
    size_t n = microfono.readBytes((char *)campioni + letti, daLeggere - letti);
    if (n == 0) return false;
    letti += n;
  }
  return true;
}

void setup() {
  Serial.begin(115200);

  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) {
    delay(50);
  }

  microfono.setPinsPdmRx(MIC_CLOCK, MIC_DATI);
  if (!microfono.begin(I2S_MODE_PDM_RX, FREQUENZA, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO)) {
    Serial.println("Microfono NON avviato. Controlla di aver scelto la scheda XIAO_ESP32S3.");
    while (true) delay(1000);
  }

  // Il primo mezzo secondo di un microfono PDM appena acceso non è affidabile:
  // lo leggiamo e lo buttiamo via.
  for (int i = 0; i < 5; i++) leggiBlocco();

  Serial.println("Microfono avviato. Batti le mani vicino alla scheda.");
}

void loop() {
  if (!leggiBlocco()) {
    Serial.println("Lettura fallita.");
    delay(500);
    return;
  }

  // Il segnale oscilla attorno a un valore medio che non sempre è zero.
  // Prima troviamo quel valore medio...
  long somma = 0;
  for (size_t i = 0; i < BLOCCO; i++) somma += campioni[i];
  long media = somma / (long)BLOCCO;

  // ...poi misuriamo quanto, in media, il segnale se ne allontana.
  // Più il suono è forte, più il segnale si allontana dalla media.
  long distanza = 0;
  for (size_t i = 0; i < BLOCCO; i++) distanza += labs((long)campioni[i] - media);
  long livello = distanza / (long)BLOCCO;

  // Formato "nome:valore": il Serial Plotter lo disegna come una curva.
  Serial.print("livello:");
  Serial.println(livello);
}
