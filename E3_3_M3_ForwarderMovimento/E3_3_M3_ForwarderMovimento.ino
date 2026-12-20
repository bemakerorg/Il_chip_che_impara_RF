// Il chip che impara — E3.3 (versione 2, da provare)
// Stessa lettura di E3.2, ma nel formato del data forwarder:
// tre numeri separati da virgola, 62,5 volte al secondo.
//
// Differenza dalla prima versione: se il programma resta indietro
// (per esempio mentre nessuno legge la porta USB), non recupera
// sparando righe di corsa, ma riparte dal momento attuale.
#include "LIS3DHTR.h"

LIS3DHTR<TwoWire> accelerometro;

const unsigned long INTERVALLO_US = 16000; // 16 ms = 62,5 Hz
unsigned long prossimaLettura = 0;

void setup() {
  Serial.begin(115200);
  Wire.begin();
  accelerometro.begin(Wire, 0x19);
  accelerometro.setOutputDataRate(LIS3DHTR_DATARATE_100HZ);
  accelerometro.setFullScaleRange(LIS3DHTR_RANGE_2G);
  prossimaLettura = micros();
}

void loop() {
  unsigned long adesso = micros();
  // Aspettiamo il momento esatto: il ritmo costante e' essenziale,
  // perche' Edge Impulse ricava la frequenza da questi tempi.
  if ((long)(adesso - prossimaLettura) < 0) return;

  // Se siamo in ritardo di piu' di un intervallo, niente recupero:
  // si riparte da adesso, cosi' il ritmo resta 62,5 righe al secondo.
  if (adesso - prossimaLettura > INTERVALLO_US) prossimaLettura = adesso;
  prossimaLettura += INTERVALLO_US;

  Serial.print(accelerometro.getAccelerationX(), 4); Serial.print(',');
  Serial.print(accelerometro.getAccelerationY(), 4); Serial.print(',');
  Serial.println(accelerometro.getAccelerationZ(), 4);
}
