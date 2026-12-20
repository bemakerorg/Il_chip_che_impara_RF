/*
 * IL CHIP CHE IMPARA — Modulo 6, esercizio E6.6
 * "La macchina che si spegne"
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense + Grove Base for XIAO
 *          + Grove 3-Axis Accelerometer LIS3DHTR fissato alla ventola
 *          + modulo rele' optoisolato 5 V in serie all'alimentazione
 *            della ventola
 * Scopo:   la scheda accende la ventola, ne ascolta le vibrazioni un
 *          secondo alla volta e chiede al modello quanto sono lontane dal
 *          normale. Se lo sono per tre finestre di fila, stacca la
 *          corrente alla ventola e ci RESTA: si riarma solo col pulsante R.
 *
 * PERCHE' IL FERMO
 *   Nell'istante in cui la ventola si spegne la vibrazione sparisce, e con
 *   lei l'anomalia. Un programma ingenuo riaccenderebbe subito la ventola,
 *   sentirebbe di nuovo lo squilibrio, la spegnerebbe di nuovo: un
 *   allarme che lampeggia invece di fermare la macchina. Per questo lo
 *   stato di allarme non si toglie da solo.
 *
 * COLLEGAMENTI
 *   accelerometro  ->  una presa I2C del Grove Base (come in E3.2 ed E6.1)
 *   rele' VCC      ->  pin 5V della scheda
 *   rele' GND      ->  GND
 *   rele' IN       ->  D1               (IN1 se il modulo ha piu' canali)
 *   Ponticello del modulo fra JD-VCC e VCC, come in E5.6.
 *   La ventola resta sul suo pacco di due 18650 con l'interruttore (E6.1).
 *   Il contatto del rele' va in serie al filo rosso, come in E5.6:
 *     + delle batterie -> interruttore -> COM;  NO -> filo rosso della ventola;
 *     filo nero della ventola -> - delle batterie, diretto.
 *   Le batterie della ventola NON si collegano alla XIAO.
 *
 * SICUREZZA — NON NEGOZIABILE
 *   Dietro il rele' c'e' solo la ventola con le sue batterie, e in nessun
 *   caso la rete elettrica di casa: vale il riquadro del 5.5, parola per
 *   parola.
 *   Ferma sempre la ventola prima di avvicinare le dita alle pale, anche
 *   solo per attaccare il nastro di E6.5: interruttore su spento, una 18650
 *   fuori, pale ferme. L'interruttore resta il tuo arresto d'emergenza.
 *
 * IL FILE build_opt.h, NELLA CARTELLA DI QUESTO SKETCH
 *   Lo stesso di E5.4, E5.5 ed E5.6, con una riga sola:
 *       -DEI_CLASSIFIER_TFLITE_ENABLE_ESP_NN=0
 *
 * PRIMA di caricare: la libreria del tuo progetto Vibrazioni, come in E5.4,
 * e la soglia che hai scelto tu in E6.5 nella riga SOGLIA qui sotto.
 *   Scheda ............... XIAO_ESP32S3
 *   USB CDC On Boot ...... Enabled
 *   PSRAM ................ OPI PSRAM
 *   Partition Scheme ..... quello di serie
 *
 * Core arduino-esp32 3.x. Monitor seriale a 115200 baud.
 *
 * CHE COSA CAMBIA DALLA VERSIONE 2 (9 novembre 2026)
 *   Il sensore si legge come nello sketch di E6.3, con cui hai registrato
 *   il normale: se la scheda misura in un altro modo, il modello vede
 *   un'altra ventola.
 *   - I tre assi in un colpo solo con getAcceleration().
 *   - setHighSolution(true): 12 bit, gradini da 1 mg invece di 4.
 *   - Wire.setClock(400000) dopo begin(), perche' begin() riaccende il bus.
 *   - Niente recupero di corsa dentro la finestra.
 *   - Il rele' parte aperto: la ventola si accende solo dopo che la scheda
 *     ha trovato l'accelerometro.
 *   - La riga del monitor mostra le conferme gia' aggiornate.
 *   Versioni precedenti accanto: _prima_versione.txt (settembre),
 *   _versione_2.txt (soglia 10, 8 novembre).
 *
 * STATO: DA PROVARE SU SCHEDA (9 novembre 2026).
 */

// ---- Il nome di questo file cambia con il nome del tuo progetto ----------
#include <Vibrazioni_inferencing.h>

#include "LIS3DHTR.h"

LIS3DHTR<TwoWire> accelerometro;

const int RELE       = D1;
const int LED_UTENTE = 21;      // acceso a livello BASSO
const bool RELE_ATTIVO_BASSO = true;   // come in E5.6

// La soglia NON e' un valore di libro: e' quello che hai misurato in E6.5,
// piu' alto del punteggio piu' alto della ventola sana e piu' basso del
// punteggio piu' basso del guasto. Se i due si sovrappongono, non esiste
// una soglia buona: servono piu' registrazioni di normale.
const float SOGLIA = 10.0f;       // la mia, da E6.5 (8 novembre 2026)

// Quante finestre di fila sopra soglia prima di fermare la macchina.
// Una sola non basta: un urto sul tavolo non e' un guasto.
const int CONFERME = 3;

const unsigned long INTERVALLO_US = 5000;   // 200 Hz, come in E6.3

// La finestra intera, tre valori per campione: la dimensione la dichiara
// il modello, non la scriviamo noi.
static float finestra[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE];

int  conferme = 0;
bool allarme = false;

// L'SDK chiama questa funzione per farsi dare i numeri a blocchi,
// esattamente come in E3.5.
int leggi_finestra(size_t offset, size_t lunghezza, float *destinazione) {
  memcpy(destinazione, finestra + offset, lunghezza * sizeof(float));
  return 0;
}

// Il LED della scheda qui e' la spia di allarme, non lo specchio del rele':
// spento mentre la ventola gira, acceso quando e' stata fermata. Ricorda
// che si accende a livello BASSO (E0.3).
void ventola(bool accesa) {
  bool attivo = RELE_ATTIVO_BASSO ? !accesa : accesa;
  digitalWrite(RELE, attivo ? HIGH : LOW);
  digitalWrite(LED_UTENTE, accesa ? HIGH : LOW);
}

void setup() {
  Serial.begin(115200);

  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) {
    delay(50);
  }

  pinMode(RELE, OUTPUT);
  pinMode(LED_UTENTE, OUTPUT);
  ventola(false);                    // all'accensione il rele' e' aperto

  // Come nello sketch di E6.3: e' cosi' che hai registrato il normale.
  accelerometro.begin(Wire, 0x19);   // begin() accende anche il bus I2C
  Wire.setClock(400000);             // I2C veloce, dopo begin()
  accelerometro.setOutputDataRate(LIS3DHTR_DATARATE_400HZ);
  accelerometro.setFullScaleRange(LIS3DHTR_RANGE_2G);
  accelerometro.setHighSolution(true);   // 12 bit: gradini da 1 mg

  if (!accelerometro.isConnection()) {
    Serial.println("Accelerometro NON trovato. Usa lo scanner di E3.1.");
    while (true) delay(1000);
  }

  Serial.println("Sorveglianza avviata. Accendo la ventola.");
  ventola(true);

  // Il primo secondo e mezzo non si giudica: la ventola sta prendendo
  // giri, e una ventola che accelera non somiglia a niente di normale.
  delay(1500);
}

void loop() {
  if (allarme) {
    // Macchina fermata. Il LED lampeggia e non si ricomincia da soli:
    // premi R quando hai capito che cosa e' successo.
    digitalWrite(LED_UTENTE, LOW);
    delay(200);
    digitalWrite(LED_UTENTE, HIGH);
    delay(800);
    return;
  }

  // 1. Riempi la finestra al ritmo esatto di E6.3.
  unsigned long prossima = micros();
  for (size_t i = 0; i < EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE; i += 3) {
    // Una sola lettura per i tre assi, in g, come in E6.3
    accelerometro.getAcceleration(&finestra[i + 0], &finestra[i + 1], &finestra[i + 2]);

    prossima += INTERVALLO_US;
    long ritardo = (long)(micros() - prossima);
    if (ritardo > (long)INTERVALLO_US) {
      prossima = micros();             // niente recupero di corsa
    } else {
      while ((long)(micros() - prossima) < 0) { /* aspetta il momento esatto */ }
    }
  }

  // 2. Chiedi al modello. La finestra NON scorre, come in E5.5: un guasto
  //    non passa in mezzo secondo, resta li' finche' non lo aggiusti.
  signal_t segnale;
  segnale.total_length = EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE;
  segnale.get_data = &leggi_finestra;

  ei_impulse_result_t risultato = { 0 };
  if (run_classifier(&segnale, &risultato, false) != EI_IMPULSE_OK) {
    Serial.println("run_classifier ha restituito un errore.");
    return;
  }

#if EI_CLASSIFIER_HAS_ANOMALY
  // 3. Qui non c'e' una classe da leggere: c'e' una distanza. Piu' e'
  //    grande, piu' quello che la scheda sta sentendo e' lontano da tutto
  //    quello che le hai fatto sentire.
  float punteggio = risultato.anomaly;

  if (punteggio > SOGLIA) conferme++;
  else conferme = 0;

  Serial.print("anomalia: ");
  Serial.print(punteggio, 3);
  Serial.print("   conferme: ");
  Serial.println(conferme);

  if (conferme >= CONFERME) {
    Serial.println();
    Serial.println("*** ANOMALIA CONFERMATA: fermo la ventola. ***");
    Serial.print("Punteggio ");
    Serial.print(punteggio, 3);
    Serial.print(" sopra la soglia ");
    Serial.println(SOGLIA, 3);
    Serial.println("Premi R per riarmare.");
    ventola(false);
    allarme = true;
  }
#else
  Serial.println("Questo modello non ha un blocco di rilevamento anomalie.");
  Serial.println("Torna a E6.4 e aggiungi Anomaly Detection (K-means).");
  delay(2000);
#endif
}
