// Il chip che impara — E3.5 (versione 3, da provare)
// Legge l'accelerometro, chiede al modello, accende il LED se la scheda e' agitata.
//
// PRIMA DI COMPILARE: sostituisci il nome qui sotto con quello della libreria
// scaricata da Deployment (il nome del progetto + _inferencing.h).
// Per il progetto Vibra e':  #include <Vibra_inferencing.h>
//
// Differenze dalla versione del libro:
// 1. setFullScaleRange(LIS3DHTR_RANGE_2G): la stessa scala usata in E3.3 per
//    raccogliere i dati. I campioni di "agitato" arrivano al fondo scala di
//    2 g: se qui la scala fosse un'altra, il segnale non somiglierebbe piu'
//    a quello di addestramento e il modello potrebbe non riconoscerlo.
// 2. Il ritmo non e' piu' scritto a mano (16 ms): lo prende dal modello, con
//    EI_CLASSIFIER_INTERVAL_MS. Su questo modello vale 16,129 ms.
// 3. Il LED e' quello utente a bordo della XIAO (GPIO 21), non un LED esterno:
//    cosi' non si cabla niente e la Grove Base resta innestata.
// 4. Tre lampeggi all'accensione, per sapere che il programma e' partito anche
//    quando la scheda va a batteria e il monitor seriale non c'e' (E3.6).

#include <NOME_PROGETTO_inferencing.h>
#include "LIS3DHTR.h"

LIS3DHTR<TwoWire> accelerometro;

// Il LED utente della XIAO sta sul GPIO 21. E' libero fino al Modulo 4,
// dove lo stesso pin serve alla microSD.
const int LED = LED_BUILTIN;

// Su questa scheda il LED utente e' a logica invertita: LOW lo accende.
// Se sulla tua fosse il contrario, metti false qui sotto.
const bool LED_INVERTITO = true;

const float SOGLIA = 0.80f;

// Ogni quanto leggere il sensore, in microsecondi. Il modello porta con se'
// l'intervallo con cui sono stati raccolti i dati.
const unsigned long INTERVALLO_US =
    (unsigned long)(EI_CLASSIFIER_INTERVAL_MS * 1000.0f);

// Il modello vuole una finestra intera di campioni, tre valori ciascuno.
static float finestra[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE];

void led(bool acceso) {
  if (LED_INVERTITO) acceso = !acceso;
  digitalWrite(LED, acceso ? HIGH : LOW);
}

// L'SDK chiama questa funzione per farsi dare i numeri a blocchi.
int leggi_finestra(size_t offset, size_t lunghezza, float *destinazione) {
  memcpy(destinazione, finestra + offset, lunghezza * sizeof(float));
  return 0;
}

void setup() {
  // Niente attesa del monitor seriale: in E3.6 la scheda va a batteria
  // e il monitor non c'e'. Il programma deve partire lo stesso.
  Serial.begin(115200);

  pinMode(LED, OUTPUT);
  led(false);

  Wire.begin();
  accelerometro.begin(Wire, 0x19);
  accelerometro.setOutputDataRate(LIS3DHTR_DATARATE_100HZ);
  accelerometro.setFullScaleRange(LIS3DHTR_RANGE_2G);

  // Tre lampeggi: il programma e' partito.
  for (int i = 0; i < 3; i++) {
    led(true);  delay(120);
    led(false); delay(120);
  }

  Serial.println("Pronto. Scuoti la scheda.");
  Serial.print("Finestra: ");
  Serial.print(EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE);
  Serial.print(" numeri, una lettura ogni ");
  Serial.print(EI_CLASSIFIER_INTERVAL_MS, 3);
  Serial.println(" ms.");
}

void loop() {
  // 1. Riempi la finestra leggendo il sensore al ritmo giusto
  for (size_t i = 0; i < EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE; i += 3) {
    unsigned long t = micros();
    finestra[i + 0] = accelerometro.getAccelerationX();
    finestra[i + 1] = accelerometro.getAccelerationY();
    finestra[i + 2] = accelerometro.getAccelerationZ();
    while (micros() - t < INTERVALLO_US) { /* attendi il prossimo momento */ }
  }

  // 2. Costruisci il segnale e chiedi al modello che ne pensa
  signal_t segnale;
  segnale.total_length = EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE;
  segnale.get_data = &leggi_finestra;
  ei_impulse_result_t risultato = { 0 };
  if (run_classifier(&segnale, &risultato, false) != EI_IMPULSE_OK) return;

  // 3. Se e' agitato con abbastanza sicurezza, accendi
  for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    Serial.print(risultato.classification[i].label);
    Serial.print(": ");
    Serial.println(risultato.classification[i].value, 3);
    if (strcmp(risultato.classification[i].label, "agitato") == 0
        && risultato.classification[i].value > SOGLIA) {
      led(true);
    } else if (strcmp(risultato.classification[i].label, "fermo") == 0
               && risultato.classification[i].value > SOGLIA) {
      led(false);
    }
  }

  Serial.print("(DSP ");
  Serial.print(risultato.timing.dsp);
  Serial.print(" ms, inferenza ");
  Serial.print(risultato.timing.classification);
  Serial.println(" ms)");
  Serial.println();
}
