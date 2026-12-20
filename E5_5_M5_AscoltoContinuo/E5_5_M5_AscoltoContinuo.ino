/*
 * IL CHIP CHE IMPARA — Modulo 5, esercizio E5.5
 * "L'ascolto continuo"  (versione 2, 25/10/2026)
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense (nessun sensore esterno, nessuna microSD)
 * Scopo:   la scheda ascolta senza smettere. Tiene in memoria l'ultimo
 *          secondo di suono; ogni 250 millisecondi butta via il quarto piu'
 *          vecchio, aggiunge un quarto nuovo e chiede di nuovo al modello.
 *          Ogni istante di suono viene quindi guardato quattro volte, in
 *          quattro posizioni diverse della finestra: cosi' una parola a
 *          cavallo fra due finestre non sfugge.
 *
 *          Il LED della scheda si accende quando dici "accendi" e si spegne
 *          quando dici "spegni". In E5.6 al posto del LED c'e' un rele'.
 *
 * Sul monitor seriale compare una riga per ogni comando, con il suo numero,
 * e una riga di riepilogo ogni minuto: servono per i tre numeri da scrivere
 * sul quaderno (dieci "accendi" a un metro, dieci da lontano, dieci minuti
 * di televisione senza comandi).
 *
 * IL FILE build_opt.h, NELLA CARTELLA DI QUESTO SKETCH
 * E' lo stesso di E5.4, con la stessa riga sola:
 *     -DEI_CLASSIFIER_TFLITE_ENABLE_ESP_NN=0
 * Spegne l'acceleratore ESP-NN, che con il nostro modello int8 sulla
 * XIAO ESP32-S3 da' giudizi sbagliati. Deve esserci gia' alla prima
 * compilazione: se lo aggiungi dopo, chiudi e riapri l'IDE prima di caricare.
 *
 * PRIMA di caricare: la libreria del tuo progetto, come in E5.4, e lo stesso
 * menu Strumenti di E5.4:
 *   Scheda ............... XIAO_ESP32S3
 *   USB CDC On Boot ...... Enabled
 *   PSRAM ................ OPI PSRAM
 *   Partition Scheme ..... lo stesso di E5.4
 *
 * Il LED utente sta sul GPIO 21 ed e' ACCESO A LIVELLO BASSO (E0.3):
 * scrivere LOW lo accende. Il GPIO 21 e' lo stesso della microSD:
 * qui la microSD non serve, quindi il LED e' libero.
 *
 * Core arduino-esp32 3.x. Monitor seriale a 115200 baud.
 *
 * STATO: DA PROVARE SU SCHEDA. Versione 1 scritta il 16/09/2026, mai provata.
 *        Versione 2 (25/10/2026): build_opt.h; la sordina non riempie piu' la
 *        finestra di zeri ma di audio vero; contatori e riepilogo al minuto.
 *        In E5.4 DSP + inferenza = 57 ms, dentro i 250 ms del passo.
 */

// ---- Il nome di questo file cambia con il nome del tuo progetto ----------
#include <Voce_inferencing.h>

#include <ESP_I2S.h>

const int MIC_CLOCK = 42;
const int MIC_DATI  = 41;
const int LED_UTENTE = 21;      // acceso a livello BASSO

#define FINESTRA   EI_CLASSIFIER_RAW_SAMPLE_COUNT
#define FREQUENZA  EI_CLASSIFIER_FREQUENCY

// Il passo: quanto audio nuovo entra a ogni giro. Un quarto di secondo.
const size_t PASSO = FREQUENZA / 4;

// Le due regole che trasformano una risposta in una decisione.
const float SOGLIA = 0.80f;     // quanto deve essere sicuro il modello
const int   CONFERME = 2;       // e per quante finestre di fila

I2SClass microfono;
static int16_t finestra[FINESTRA];

// Quante volte di fila la stessa parola ha superato la soglia.
String parolaInCorso = "";
int conferme = 0;

// I numeri per il quaderno.
unsigned long comandiAccendi = 0;
unsigned long comandiSpegni = 0;
unsigned long giudizi = 0;              // giudizi dell'ultimo minuto
unsigned long ultimoRiepilogo = 0;
int minuto = 0;
int ultimoDsp = 0;
int ultimaInferenza = 0;

static int dammi_audio(size_t offset, size_t length, float *out_ptr) {
  numpy::int16_to_float(&finestra[offset], out_ptr, length);
  return 0;
}

bool riempi(int16_t *dove, size_t quanti) {
  size_t daLeggere = quanti * sizeof(int16_t);
  size_t letti = 0;
  while (letti < daLeggere) {
    size_t n = microfono.readBytes((char *)dove + letti, daLeggere - letti);
    if (n == 0) return false;
    letti += n;
  }
  return true;
}

// Dopo aver agito, la scheda si mette in sordina: per mezzo secondo legge
// l'audio e lo butta, poi riempie di nuovo TUTTA la finestra con audio
// fresco. Cosi' la parola appena riconosciuta esce dalla finestra e non
// viene contata una seconda volta (e, in E5.6, la scheda non sente lo
// scatto del rele'). Le orecchie restano chiuse un secondo e mezzo in tutto.
void sordina(unsigned long millisecondi) {
  unsigned long fine = millis() + millisecondi;
  while (millis() < fine) {
    if (!riempi(finestra, PASSO)) break;
  }
  riempi(finestra, FINESTRA);
  parolaInCorso = "";
  conferme = 0;
}

void setup() {
  Serial.begin(115200);

  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) {
    delay(50);
  }

  pinMode(LED_UTENTE, OUTPUT);
  digitalWrite(LED_UTENTE, HIGH);   // HIGH = spento

  Serial.println("--- E5.5 — l'ascolto continuo ---");

  microfono.setPinsPdmRx(MIC_CLOCK, MIC_DATI);
  if (!microfono.begin(I2S_MODE_PDM_RX, FREQUENZA, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO)) {
    Serial.println("Microfono NON avviato. Controlla di aver scelto la scheda XIAO_ESP32S3.");
    while (true) delay(1000);
  }

  // Il primo mezzo secondo di un microfono PDM appena acceso non e'
  // affidabile: lo leggiamo e lo buttiamo via (come in E4.1).
  for (int i = 0; i < 5; i++) riempi(finestra, FREQUENZA / 10);

  // La prima finestra va riempita tutta, altrimenti il primo giudizio
  // sarebbe dato su tre quarti di silenzio inventato.
  if (!riempi(finestra, FINESTRA)) {
    Serial.println("Lettura del microfono fallita.");
    while (true) delay(1000);
  }

  ultimoRiepilogo = millis();
  Serial.println("In ascolto. Di' \"accendi\" oppure \"spegni\".");
}

void loop() {
  // 1. La finestra scorre: via il quarto piu' vecchio, dentro un quarto nuovo.
  memmove(finestra, finestra + PASSO, (FINESTRA - PASSO) * sizeof(int16_t));
  if (!riempi(finestra + FINESTRA - PASSO, PASSO)) {
    Serial.println("Lettura del microfono fallita.");
    delay(200);
    return;
  }

  // 2. Si chiede al modello.
  signal_t segnale;
  segnale.total_length = FINESTRA;
  segnale.get_data = &dammi_audio;

  ei_impulse_result_t risultato = { 0 };
  if (run_classifier(&segnale, &risultato, false) != EI_IMPULSE_OK) {
    Serial.println("run_classifier ha restituito un errore.");
    delay(200);
    return;
  }
  giudizi++;
  ultimoDsp = risultato.timing.dsp;
  ultimaInferenza = risultato.timing.classification;

  // 3. Si cerca la classe con la confidenza piu' alta.
  const char *vincente = "";
  float valore = 0.0f;
  for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    if (risultato.classification[i].value > valore) {
      valore = risultato.classification[i].value;
      vincente = risultato.classification[i].label;
    }
  }

  // 4. Le due regole. Una finestra sola non e' una decisione: la stessa
  //    parola deve vincere, sopra soglia, in due finestre consecutive.
  bool eComando = (strcmp(vincente, "accendi") == 0 || strcmp(vincente, "spegni") == 0);

  if (eComando && valore >= SOGLIA) {
    if (parolaInCorso == vincente) {
      conferme++;
    } else {
      parolaInCorso = vincente;
      conferme = 1;
    }
  } else {
    parolaInCorso = "";
    conferme = 0;
  }

  if (conferme >= CONFERME) {
    // Una riga per comando: quando (secondi dall'accensione), quale, quanto
    // era sicuro il modello, e il numero del comando.
    Serial.print("[");
    Serial.print(millis() / 1000.0f, 1);
    Serial.print(" s] ");
    if (parolaInCorso == "accendi") {
      digitalWrite(LED_UTENTE, LOW);      // LOW = acceso
      comandiAccendi++;
      Serial.print("ACCENDI ");
      Serial.print(valore, 2);
      Serial.print("  - accendi n. ");
      Serial.println(comandiAccendi);
    } else {
      digitalWrite(LED_UTENTE, HIGH);
      comandiSpegni++;
      Serial.print("SPEGNI ");
      Serial.print(valore, 2);
      Serial.print("  - spegni n. ");
      Serial.println(comandiSpegni);
    }
    sordina(500);
  }

  // 5. Ogni minuto, una riga di riepilogo. Senza comandi la scheda da'
  //    quattro giudizi al secondo, quindi circa 240 al minuto: se sono
  //    molti meno, la scheda sta perdendo audio mentre pensa.
  if (millis() - ultimoRiepilogo >= 60000UL) {
    minuto++;
    Serial.print("-- minuto ");
    Serial.print(minuto);
    Serial.print(": ");
    Serial.print(giudizi);
    Serial.print(" giudizi, DSP ");
    Serial.print(ultimoDsp);
    Serial.print(" ms + inferenza ");
    Serial.print(ultimaInferenza);
    Serial.print(" ms. Comandi finora: accendi ");
    Serial.print(comandiAccendi);
    Serial.print(", spegni ");
    Serial.println(comandiSpegni);
    giudizi = 0;
    ultimoRiepilogo += 60000UL;
  }
}
