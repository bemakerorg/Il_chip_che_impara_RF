/*
 * IL CHIP CHE IMPARA — Modulo 6, esercizio E6.3
 * "Registrare il normale" — versione 2 (28 ottobre 2026)
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense + Grove Base for XIAO
 *          + Grove 3-Axis Accelerometer LIS3DHTR su una presa I2C
 * Scopo:   mandare a Edge Impulse le vibrazioni della ventola, nel formato
 *          del data forwarder: tre numeri separati da virgola, in g,
 *          200 righe al secondo. E' lo stesso mestiere di E3.3, a 200 Hz
 *          invece di 62,5, per i motivi spiegati in E6.1.
 *
 * COME SI USA (come in E3.3, e Node.js e' gia' installato)
 *   1. Carica questo programma.
 *   2. CHIUDI il monitor seriale e l'Arduino IDE: tengono occupata la porta.
 *   3. Nel Prompt dei comandi:  edge-impulse-data-forwarder --clean
 *      (--clean perche' il forwarder ricorda il progetto di E3.3)
 *   4. Alla domanda sui nomi dei valori rispondi:  accX, accY, accZ
 *   5. Il forwarder deve dichiarare 200 Hz.
 *
 * QUESTO PROGRAMMA NON STAMPA ALTRO
 *   Nessun messaggio di avvio, nessun avviso: il data forwarder legge tutto
 *   quello che arriva sulla porta, e una riga di testo in mezzo ai numeri
 *   gli fa sbagliare la misura. La diagnostica sta in E6.1.
 *
 * Prima di caricare, in Arduino IDE -> Strumenti:
 *   Scheda ............... XIAO_ESP32S3
 *   USB CDC On Boot ...... Enabled
 *   Libreria ............. Seeed Arduino LIS3DHTR (come in E3.2)
 *
 * CHE COSA CAMBIA DALLA VERSIONE DI SETTEMBRE
 *   (le stesse correzioni della versione 4 di E6.1, provata il 26/10)
 *   - I tre assi si leggono in un colpo solo con getAcceleration().
 *   - setHighSolution(true): 12 bit, gradini da 1 mg invece di 4.
 *   - Wire.setClock(400000) dopo begin(), perche' begin() riaccende il bus.
 *   - Niente corse di recupero: se la scheda resta indietro (per esempio
 *     mentre nessuno legge la porta), riparte da adesso. E' la regola di
 *     E3.3: senza, il forwarder misurava 306 Hz invece di 62.
 *   La versione di settembre e' accanto:
 *   E6_3_M6_ForwarderVibrazioni_prima_versione.txt
 *
 * STATO: DA PROVARE SU SCHEDA.
 */

#include "LIS3DHTR.h"

LIS3DHTR<TwoWire> accelerometro;

// 200 Hz: un campione ogni 5 000 microsecondi.
const unsigned long INTERVALLO_US = 5000;
unsigned long prossimaLettura = 0;

void setup() {
  Serial.begin(115200);

  accelerometro.begin(Wire, 0x19);   // begin() accende anche il bus I2C
  Wire.setClock(400000);             // I2C veloce, dopo begin()

  // Il sensore aggiorna la misura piu' in fretta di quanto la leggiamo.
  accelerometro.setOutputDataRate(LIS3DHTR_DATARATE_400HZ);
  accelerometro.setFullScaleRange(LIS3DHTR_RANGE_2G);
  accelerometro.setHighSolution(true);   // 12 bit: gradini da 1 mg

  prossimaLettura = micros();
}

void loop() {
  unsigned long adesso = micros();
  // Aspettiamo il momento esatto: Edge Impulse ricava la frequenza dai
  // tempi di arrivo delle righe.
  if ((long)(adesso - prossimaLettura) < 0) return;

  // In ritardo di piu' di un intervallo? Niente recupero: si riparte da adesso.
  if (adesso - prossimaLettura > INTERVALLO_US) prossimaLettura = adesso;
  prossimaLettura += INTERVALLO_US;

  // Una sola lettura per i tre assi
  float x, y, z;
  accelerometro.getAcceleration(&x, &y, &z);

  // Tre decimali: il millesimo di g e' la risoluzione del sensore a 12 bit.
  Serial.print(x, 3); Serial.print(',');
  Serial.print(y, 3); Serial.print(',');
  Serial.println(z, 3);
}
