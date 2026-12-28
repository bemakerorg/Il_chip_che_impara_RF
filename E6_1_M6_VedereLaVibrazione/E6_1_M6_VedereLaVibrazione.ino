/*
 * IL CHIP CHE IMPARA — Modulo 6, esercizio E6.1
 * "Vedere la vibrazione" — versione 4 (26 ottobre 2026)
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense + Grove Base for XIAO
 *          + Grove 3-Axis Accelerometer LIS3DHTR su una presa I2C
 * Scopo:   lo stesso mestiere che E4.1 fa col microfono, ma per le
 *          vibrazioni. Legge l'accelerometro duecento volte al secondo e
 *          stampa, una volta al secondo, quanto vibra ciascuno dei tre
 *          assi. Accendi la ventola: i numeri devono salire.
 *
 *          Stampa anche il RITMO REALE di campionamento, ed e' il numero
 *          piu' importante di questo sketch: tutto il Modulo 6 e' costruito
 *          sull'ipotesi che la scheda tenga i 200 Hz.
 *
 * COME LEGGERE I NUMERI
 *   La gravita' e' un valore costante di circa 1 g su uno dei tre assi.
 *   Non ci interessa: in ogni decimo di secondo si sottrae la media e si
 *   misura solo quanto il segnale si allontana da essa, in millesimi di g
 *   (mg). La riga stampata e' la media dei dieci decimi di quel secondo.
 *   E' il filtro passa-alto dei poveri; in E6.4 lo fara' Edge Impulse
 *   per davvero, dentro Spectral Analysis.
 *
 * Prima di caricare, in Arduino IDE -> Strumenti:
 *   Scheda ............... XIAO_ESP32S3
 *   USB CDC On Boot ...... Enabled
 *   Libreria ............. Seeed Arduino LIS3DHTR (come in E3.2)
 *
 * Monitor seriale a 115200 baud (va bene anche il Serial Plotter).
 */

#include "LIS3DHTR.h"

LIS3DHTR<TwoWire> accelerometro;

const uint32_t FREQUENZA = 200;                      // campioni al secondo
const uint32_t INTERVALLO_US = 1000000 / FREQUENZA;  // 5 000 microsecondi
const size_t   BLOCCO = FREQUENZA / 10;              // un decimo di secondo
const size_t   BLOCCHI_PER_RIGA = 10;                // dieci decimi = una riga al secondo

float campioniX[BLOCCO], campioniY[BLOCCO], campioniZ[BLOCCO];

// Quante volte, nell'ultimo secondo, la scheda e' arrivata in ritardo sul
// suo appuntamento. Se questo numero non resta a zero, i 200 Hz sono troppi.
// Si azzera dopo ogni riga stampata.
unsigned long ritardi = 0;

unsigned long prossima = 0;            // l'appuntamento del prossimo campione
unsigned long fineRigaPrecedente = 0;  // per calcolare il ritmo vero

// Quanto il segnale si allontana, in media, dal suo valore medio.
// E' la stessa misura del "livello" di E4.1, in millesimi di g.
float vibrazione(const float *campioni) {
  float somma = 0;
  for (size_t i = 0; i < BLOCCO; i++) somma += campioni[i];
  float media = somma / BLOCCO;

  float distanza = 0;
  for (size_t i = 0; i < BLOCCO; i++) distanza += fabsf(campioni[i] - media);
  return distanza / BLOCCO * 1000.0f;   // da g a mg
}

void setup() {
  Serial.begin(115200);

  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) {
    delay(50);
  }

  accelerometro.begin(Wire, 0x19);   // begin() accende anche il bus I2C
  Wire.setClock(400000);             // I2C veloce: 200 letture al secondo

  if (!accelerometro.isConnection()) {
    Serial.println("Accelerometro NON trovato all'indirizzo 0x19.");
    Serial.println("Il cavetto Grove e' su una presa I2C? Usa lo scanner di E3.1.");
    while (true) delay(1000);
  }

  // Il sensore deve aggiornare la misura piu' in fretta di quanto la
  // leggiamo, altrimenti leggeremmo due volte lo stesso valore.
  accelerometro.setOutputDataRate(LIS3DHTR_DATARATE_400HZ);
  accelerometro.setFullScaleRange(LIS3DHTR_RANGE_2G);
  accelerometro.setHighSolution(true);   // 12 bit: gradini da 1 mg

  Serial.println("Accelerometro avviato: 200 letture al secondo, una riga al secondo.");
  Serial.println("vib = vibrazione in mg; ritmo deve stare a 200; ritardi deve restare 0.");

  prossima = micros();
  fineRigaPrecedente = prossima;
}

void loop() {
  float sommaX = 0, sommaY = 0, sommaZ = 0;

  for (size_t b = 0; b < BLOCCHI_PER_RIGA; b++) {
    for (size_t i = 0; i < BLOCCO; i++) {
      // Una sola lettura per i tre assi
      accelerometro.getAcceleration(&campioniX[i], &campioniY[i], &campioniZ[i]);

      prossima += INTERVALLO_US;
      long ritardo = (long)(micros() - prossima);   // > 0: siamo in ritardo
      if (ritardo > 0) {
        ritardi++;                // eravamo gia' oltre: niente attesa
        // Indietro di piu' di un intervallo? Niente recupero di corsa:
        // si riparte da adesso, come in E3.3.
        if (ritardo > (long)INTERVALLO_US) prossima = micros();
      } else {
        while ((long)(micros() - prossima) < 0) { /* aspetta il momento esatto */ }
      }
    }
    sommaX += vibrazione(campioniX);
    sommaY += vibrazione(campioniY);
    sommaZ += vibrazione(campioniZ);
  }

  // Il ritmo davvero ottenuto: 200 campioni nel tempo che ci e' voluto.
  unsigned long adesso = micros();
  float ritmo = BLOCCO * BLOCCHI_PER_RIGA * 1000000.0f / (float)(adesso - fineRigaPrecedente);
  fineRigaPrecedente = adesso;

  // Formato "nome:valore": anche il Serial Plotter lo sa disegnare.
  Serial.print("vibX:");
  Serial.print(sommaX / BLOCCHI_PER_RIGA, 1);
  Serial.print("\tvibY:");
  Serial.print(sommaY / BLOCCHI_PER_RIGA, 1);
  Serial.print("\tvibZ:");
  Serial.print(sommaZ / BLOCCHI_PER_RIGA, 1);
  Serial.print("\tritmo:");
  Serial.print(ritmo, 1);
  Serial.print("\tritardi:");
  Serial.println(ritardi);
  ritardi = 0;                          // si ricomincia a contare
}
