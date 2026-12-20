/*
 * IL CHIP CHE IMPARA — Modulo 5, esercizio E5.4
 * "Il primo ascolto a bordo"  (versione 3, 11/10/2026 — build_opt.h aggiunto il 24/10/2026)
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense (nessun sensore esterno, nessuna microSD)
 * Scopo:   far girare sulla scheda il modello della voce addestrato in E5.2.
 *          Premi Invio nel monitor seriale: la scheda conta 3, 2, 1, poi
 *          ascolta TRE secondi. Il modello pero' giudica un secondo alla
 *          volta: la scheda fa scorrere la finestra da un secondo lungo la
 *          registrazione, un quarto di secondo per volta, e stampa il giudizio
 *          di ogni finestra con i due tempi che ci interessano: i millisecondi
 *          dell'elaborazione (DSP) e quelli della rete neurale.
 *          Alla fine stampa il giudizio piu' sicuro.
 *
 * Perche' tre secondi: con un secondo solo bisogna azzeccare l'istante
 * giusto per parlare. Con tre c'e' tempo, e la finestra che scorre trova
 * da sola il punto in cui hai parlato. E' un'anteprima di E5.5.
 *
 * IL FILE build_opt.h, NELLA CARTELLA DI QUESTO SKETCH
 * Contiene una riga sola:   -DEI_CLASSIFIER_TFLITE_ENABLE_ESP_NN=0
 * Quando la libreria di Edge Impulse viene compilata per la ESP32-S3, accende
 * da sola un acceleratore della rete neurale, ESP-NN. Con il nostro modello
 * ridotto (int8) quell'acceleratore da' giudizi sbagliati: la stessa finestra
 * che sul computer e' "accendi 1.00", sulla scheda diventava "unknown 0.95".
 * La riga di build_opt.h dice all'IDE di compilare la libreria SENZA ESP-NN.
 * Non va toccata la libreria, e vale anche dopo ogni nuovo Deployment.
 * Il file deve esserci gia' alla prima compilazione: se lo aggiungi dopo,
 * chiudi e riapri l'IDE prima di caricare.
 *
 * PRIMA di caricare:
 *   1. Deployment -> Arduino library -> Build, nel tuo progetto Voce.
 *   2. Arduino IDE -> Sketch -> Includi Libreria -> Aggiungi libreria da file .ZIP
 *   3. Cambia la riga dell'#include qui sotto con il nome del TUO progetto.
 *
 * Arduino IDE -> Strumenti:
 *   Scheda ............... XIAO_ESP32S3
 *   USB CDC On Boot ...... Enabled
 *   PSRAM ................ OPI PSRAM
 *   Partition Scheme ..... quello di serie
 *
 * Core arduino-esp32 3.x (il microfono usa ESP_I2S, come in E4.1 ed E5.1).
 * Monitor seriale a 115200 baud, con "A capo (NL)" selezionato in basso,
 * come in E5.1: senza, il tasto Invio non manda niente alla scheda.
 *
 * STATO: DA PROVARE nella forma esatta (v3 + build_opt.h). Provato il 24/10
 *        come E5_4_diagnosi_CosaSenteIlModello (v3 + microSD) con ESP-NN spento:
 *        8 ascolti su 8 giusti.
 */

// ---- Il nome di questo file cambia con il nome del tuo progetto ----------
#include <Voce_inferencing.h>

#include <ESP_I2S.h>

// Il microfono PDM della XIAO Sense: clock sul GPIO 42, dati sul GPIO 41.
const int MIC_CLOCK = 42;
const int MIC_DATI  = 41;

// Questi due numeri non li scegliamo noi: li dichiara il modello che hai
// scaricato. Con una finestra da un secondo a 16 000 Hz, FINESTRA vale
// 16 000. Se domani cambierai l'impulse, il programma si adegua da solo.
#define FINESTRA    EI_CLASSIFIER_RAW_SAMPLE_COUNT
#define FREQUENZA   EI_CLASSIFIER_FREQUENCY

// Questi invece li scegliamo noi.
const int SECONDI = 3;                      // quanto dura l'ascolto
const int CAMPIONI = SECONDI * (int)FREQUENZA;  // 48 000 campioni
const int PASSO = (int)FREQUENZA / 4;           // la finestra avanza di 250 ms

I2SClass microfono;

// Tre secondi di audio a 16 bit: 96 000 byte. Stanno nella memoria interna.
static int16_t registrazione[CAMPIONI];

// Dove comincia la finestra che il modello sta giudicando.
static int16_t *inizioFinestra = registrazione;

// Edge Impulse non legge il microfono e non sa nemmeno che esista.
// Chiede a noi dei pezzi della finestra, e li vuole in virgola mobile:
// questa funzione fa solo quella conversione, un pezzo alla volta.
static int dammi_audio(size_t offset, size_t length, float *out_ptr) {
  numpy::int16_to_float(&inizioFinestra[offset], out_ptr, length);
  return 0;
}

// Riempie di audio "quanti" campioni a partire da "dove".
// readBytes puo' restituire meno byte di quelli chiesti: si insiste.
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

void setup() {
  Serial.begin(115200);

  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) {
    delay(50);
  }

  Serial.println("--- E5.4 — un ascolto alla volta ---");
  Serial.print("Finestra del modello: ");
  Serial.print(FINESTRA);
  Serial.print(" campioni a ");
  Serial.print(FREQUENZA);
  Serial.println(" Hz");
  Serial.print("Classi del modello: ");
  Serial.println(EI_CLASSIFIER_LABEL_COUNT);

  microfono.setPinsPdmRx(MIC_CLOCK, MIC_DATI);
  if (!microfono.begin(I2S_MODE_PDM_RX, FREQUENZA, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO)) {
    Serial.println("Microfono NON avviato. Controlla di aver scelto la scheda XIAO_ESP32S3.");
    while (true) delay(1000);
  }

  // Il primo mezzo secondo di un microfono PDM appena acceso non e'
  // affidabile: lo leggiamo e lo buttiamo via (come in E4.1).
  for (int i = 0; i < 5; i++) riempi(registrazione, FREQUENZA / 10);

  Serial.println("Pronto. Premi Invio, e dopo il VIA di' la parola.");
}

void loop() {
  // Si aspetta l'Invio. Qualunque cosa sia stata scritta, si butta via.
  if (!Serial.available()) {
    delay(20);
    return;
  }
  delay(50);
  while (Serial.available()) Serial.read();

  // Il conto alla rovescia. Mentre conta, la scheda continua a leggere il
  // microfono e a buttare via quello che sente: cosi', al VIA, l'audio che
  // arriva e' quello di adesso e non quello di qualche istante prima.
  Serial.println();
  for (int i = 3; i > 0; i--) {
    Serial.print(i);
    Serial.println("...");
    riempi(registrazione, FREQUENZA);   // un secondo ascoltato e buttato via
  }
  Serial.println("VIA! Hai tre secondi: di' la parola.");

  if (!riempi(registrazione, CAMPIONI)) {
    Serial.println("Lettura del microfono fallita.");
    return;
  }
  Serial.println("Fatto. Il modello giudica un secondo alla volta:");

  // Il giudizio piu' sicuro fra tutte le finestre. Il rumore (noise) non
  // conta: nel silenzio prima e dopo la parola vincerebbe sempre lui.
  float migliore = 0;
  const char *etichettaMigliore = "";
  int finestraMigliore = 0;

  // La finestra da un secondo scorre lungo i tre secondi registrati:
  // parte da 0, poi da 0,25 s, da 0,50 s ... fino a 2,00 s. Nove giudizi.
  for (int da = 0; da + FINESTRA <= CAMPIONI; da += PASSO) {
    inizioFinestra = &registrazione[da];

    // Il "segnale" e' il modo con cui l'SDK chiede i dati: non glieli
    // passiamo, gli passiamo il nome della funzione che sa darglieli.
    signal_t segnale;
    segnale.total_length = FINESTRA;
    segnale.get_data = &dammi_audio;

    ei_impulse_result_t risultato = { 0 };
    EI_IMPULSE_ERROR esito = run_classifier(&segnale, &risultato, false);
    if (esito != EI_IMPULSE_OK) {
      Serial.print("run_classifier ha restituito errore ");
      Serial.println(esito);
      return;
    }

    // Una riga per finestra: da quando parte, le quattro confidenze, i tempi.
    Serial.print("  da ");
    Serial.print((float)da / FREQUENZA, 2);
    Serial.print(" s  ");
    for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
      Serial.print(risultato.classification[i].label);
      Serial.print(" ");
      Serial.print(risultato.classification[i].value, 2);
      Serial.print("  ");

      if (strcmp(risultato.classification[i].label, "noise") != 0 &&
          risultato.classification[i].value > migliore) {
        migliore = risultato.classification[i].value;
        etichettaMigliore = risultato.classification[i].label;
        finestraMigliore = da;
      }
    }
    // I due numeri da annotare sul quaderno. La loro somma e' il tempo che la
    // scheda impiega a giudicare un secondo di suono: in E5.5 dovra' stare
    // dentro i 250 millisecondi del passo.
    Serial.print("| DSP ");
    Serial.print(risultato.timing.dsp);
    Serial.print(" ms + inferenza ");
    Serial.print(risultato.timing.classification);
    Serial.println(" ms");
  }

  Serial.print("Il giudizio piu' sicuro (noise escluso): ");
  Serial.print(etichettaMigliore);
  Serial.print(" ");
  Serial.print(migliore, 2);
  Serial.print(" (finestra da ");
  Serial.print((float)finestraMigliore / FREQUENZA, 2);
  Serial.println(" s)");
  Serial.println("Premi Invio per un altro ascolto.");
}
