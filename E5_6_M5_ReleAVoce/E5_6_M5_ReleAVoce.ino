/*
 * IL CHIP CHE IMPARA — Modulo 5, esercizio E5.6
 * "Il relè, e la prova che conta"  (versione 2, 25/10/2026)
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense + modulo relè optoisolato 5 V
 * Scopo:   lo stesso ascolto continuo di E5.5, ma al posto del LED c'e' un
 *          interruttore vero. "accendi" chiude il contatto, "spegni" lo apre.
 *          Il LED della scheda resta come spia: dice com'e' il relè anche
 *          quando il carico e' in un'altra stanza.
 *
 * COLLEGAMENTI
 *   relè VCC  ->  pin 5V della scheda   (il modulo vuole 5 V, la scheda
 *                                        lavora a 3,3 V: il 5V arriva
 *                                        dalla presa USB)
 *   relè GND  ->  GND
 *   relè IN   ->  D1                    (IN1 se il modulo ha piu' canali)
 *   Ponticello del modulo fra JD-VCC e VCC, come arriva di fabbrica.
 *
 * SICUREZZA — NON NEGOZIABILE
 *   Dall'altra parte del relè si collegano SOLO carichi in bassissima
 *   tensione, alimentati da se': una striscia LED a 5 V, una ventolina,
 *   una lampada a batteria. MAI la rete elettrica di casa, a nessuna
 *   tensione e per nessun motivo. Il relè sopporta i valori scritti sul
 *   suo corpo, ma il circuito che gli sta intorno — su una breadboard,
 *   con cavetti volanti — no.
 *
 * IL FILE build_opt.h, NELLA CARTELLA DI QUESTO SKETCH
 * E' lo stesso di E5.4 ed E5.5, con la stessa riga sola:
 *     -DEI_CLASSIFIER_TFLITE_ENABLE_ESP_NN=0
 * Spegne l'acceleratore ESP-NN, che con il nostro modello int8 sulla
 * XIAO ESP32-S3 da' giudizi sbagliati. Deve esserci gia' alla prima
 * compilazione: se lo aggiungi dopo, chiudi e riapri l'IDE prima di caricare.
 *
 * PRIMA di caricare: la libreria del tuo progetto, come in E5.4, e lo stesso
 * menu Strumenti di E5.5:
 *   Scheda ............... XIAO_ESP32S3
 *   USB CDC On Boot ...... Enabled
 *   PSRAM ................ OPI PSRAM
 *   Partition Scheme ..... quello di serie
 *
 * Core arduino-esp32 3.x. Monitor seriale a 115200 baud.
 *
 * STATO: DA PROVARE SU SCHEDA, relè compreso. Versione 1 scritta il
 *        16/09/2026, mai provata. Versione 2 (25/10/2026): costruita su
 *        E5.5 versione 2, PROVATA il 25/10 (build_opt.h, sordina con audio
 *        vero, contatori e riepilogo al minuto), piu' il relè su D1.
 *        Da verificare: che il modulo scatti comandato a 3,3 V e che si
 *        stacchi davvero quando D1 e' ALTO.
 */

// ---- Il nome di questo file cambia con il nome del tuo progetto ----------
#include <Voce_inferencing.h>

#include <ESP_I2S.h>

const int MIC_CLOCK  = 42;
const int MIC_DATI   = 41;
const int LED_UTENTE = 21;      // acceso a livello BASSO
const int RELE       = D1;

// Quasi tutti i moduli relè optoisolati da poco prezzo si comandano a
// livello BASSO: portando il pin IN a massa il relè scatta. E' anche la
// modalita' che funziona meglio con una scheda a 3,3 V, perche' la corrente
// del fotoaccoppiatore arriva dal 5 V del modulo e non dal nostro pin.
// Se il tuo modulo si comanda a livello ALTO, metti "false" qui.
const bool RELE_ATTIVO_BASSO = true;

#define FINESTRA   EI_CLASSIFIER_RAW_SAMPLE_COUNT
#define FREQUENZA  EI_CLASSIFIER_FREQUENCY

const size_t PASSO = FREQUENZA / 4;    // 250 ms di audio nuovo per giro
const float  SOGLIA = 0.80f;           // quanto deve essere sicuro il modello
const int    CONFERME = 2;             // e per quante finestre di fila

I2SClass microfono;
static int16_t finestra[FINESTRA];

String parolaInCorso = "";
int conferme = 0;
bool acceso = false;            // com'e' il carico adesso

// I numeri per il quaderno.
unsigned long comandiAccendi = 0;
unsigned long comandiSpegni = 0;
unsigned long scatti = 0;               // quante volte il relè si e' mosso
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

void comanda(bool nuovoStato) {
  acceso = nuovoStato;
  bool attivo = RELE_ATTIVO_BASSO ? !nuovoStato : nuovoStato;
  digitalWrite(RELE, attivo ? HIGH : LOW);
  digitalWrite(LED_UTENTE, nuovoStato ? LOW : HIGH);   // LOW = spia accesa
}

// Dopo ogni comando la scheda si mette in sordina: per mezzo secondo legge
// l'audio e lo butta, poi riempie di nuovo TUTTA la finestra con audio
// fresco. Serve contro tre cose: il clic del relè, il rumore del carico che
// parte, e la stessa parola che resterebbe dentro la finestra e verrebbe
// contata di nuovo. Le orecchie restano chiuse un secondo e mezzo in tutto.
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
  pinMode(RELE, OUTPUT);
  comanda(false);                 // all'accensione il carico e' spento

  Serial.println("--- E5.6 — il rele' a comando vocale ---");

  microfono.setPinsPdmRx(MIC_CLOCK, MIC_DATI);
  if (!microfono.begin(I2S_MODE_PDM_RX, FREQUENZA, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO)) {
    Serial.println("Microfono NON avviato. Controlla di aver scelto la scheda XIAO_ESP32S3.");
    while (true) delay(1000);
  }

  // Il primo mezzo secondo di un microfono PDM appena acceso non e'
  // affidabile: lo leggiamo e lo buttiamo via (come in E4.1).
  for (int i = 0; i < 5; i++) riempi(finestra, FREQUENZA / 10);

  // La prima finestra va riempita tutta.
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

  // 4. Le due regole: la stessa parola, sopra soglia, in due finestre di fila.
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
    bool chiedeAcceso = (parolaInCorso == "accendi");

    Serial.print("[");
    Serial.print(millis() / 1000.0f, 1);
    Serial.print(" s] ");
    if (chiedeAcceso) {
      comandiAccendi++;
      Serial.print("ACCENDI ");
      Serial.print(valore, 2);
      Serial.print("  - accendi n. ");
      Serial.print(comandiAccendi);
    } else {
      comandiSpegni++;
      Serial.print("SPEGNI ");
      Serial.print(valore, 2);
      Serial.print("  - spegni n. ");
      Serial.print(comandiSpegni);
    }

    // Se il carico e' gia' nello stato richiesto, il relè non si muove:
    // niente scatti inutili, e un contatto che dura piu' a lungo.
    if (chiedeAcceso != acceso) {
      comanda(chiedeAcceso);
      scatti++;
      Serial.println(chiedeAcceso ? "  -> rele' CHIUSO, carico acceso"
                                  : "  -> rele' APERTO, carico spento");
    } else {
      Serial.println("  (il carico era gia' cosi': il rele' non si muove)");
    }

    sordina(500);
  }

  // 5. Ogni minuto, una riga di riepilogo.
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
    Serial.print(comandiSpegni);
    Serial.print(". Scatti del rele': ");
    Serial.println(scatti);
    giudizi = 0;
    ultimoRiepilogo += 60000UL;
  }
}
