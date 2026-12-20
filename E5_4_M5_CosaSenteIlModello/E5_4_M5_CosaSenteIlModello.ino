/*
 * IL CHIP CHE IMPARA — Modulo 5, esercizio E5.4 (seconda parte)
 * "Che cosa sente davvero il modello?"  (24/10/2026)
 *
 * E' lo sketch di E5.4 identico, con UNA sola aggiunta: salva sulla microSD,
 * nella cartella /diagnosi, quello che il modello ha giudicato:
 *   ascolto_01_3s_intero.wav               i tre secondi registrati
 *   ascolto_01_da_0.00s_unknown_0.95.wav   la finestra da 0,00 s, con il
 *   ascolto_01_da_0.25s_accendi_0.80.wav   giudizio del modello nel nome
 *   ... nove finestre in tutto, da 0,00 s a 2,00 s
 * Ogni finestra e' scritta prendendo i campioni dallo stesso punto della
 * memoria da cui li legge il modello: e' proprio quello che il modello ha
 * sentito. Puoi ascoltarla, e puoi caricarla su Edge Impulse per vedere
 * come la giudica il modello "dalla parte del computer".
 * Serve quando la scheda sbaglia e non si capisce perche'.
 *
 * Il file build_opt.h nella cartella spegne l'acceleratore ESP-NN, come in
 * E5.4 (vedi la spiegazione in E5_4_M5_AscoltoSingolo.ino). Per vedere
 * l'errore di ESP-NN con i tuoi occhi, puoi provare a toglierlo: chiudi e
 * riapri l'IDE, ricarica, e confronta i nomi dei file.
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense, con la microSD inserita
 *          (la stessa del registratore di E5.1)
 *
 * Arduino IDE -> Strumenti:
 *   Scheda ............... XIAO_ESP32S3
 *   USB CDC On Boot ...... Enabled
 *   PSRAM ................ OPI PSRAM
 *   Partition Scheme ..... quello di serie
 * Monitor seriale a 115200 baud, con "A capo (NL)" selezionato in basso.
 *
 * STATO: PROVATO il 24/10/2026 (16 ascolti; dal 9 al 16 con ESP-NN spento).
 *        La versione con build_opt.h e' DA RIPROVARE.
 */

// ---- Il nome di questo file cambia con il nome del tuo progetto ----------
#include <Voce_inferencing.h>

#include <ESP_I2S.h>
#include <FS.h>
#include <SD.h>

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

// ---- Salvare sulla microSD quello che il modello sente --------
// Sulla XIAO Sense la microSD usa il GPIO 21 come selezione del chip
// (come nel registratore di E5.1).
const int SD_CS = 21;
static int numeroAscolto = 0;

// Scrive un file .wav: 16 bit, mono, 16 000 Hz, come i file di E5.1.
bool scriviWav(const char *percorso, const int16_t *campioni, int quanti) {
  File file = SD.open(percorso, FILE_WRITE);
  if (!file) return false;
  uint32_t byteDati = quanti * 2;
  uint32_t frequenza = (uint32_t)FREQUENZA;
  uint32_t byteAlSecondo = frequenza * 2;
  uint32_t lunghezza = 36 + byteDati;
  uint32_t sedici = 16;
  uint16_t formato = 1, canali = 1, blocco = 2, bit = 16;
  file.write((const uint8_t *)"RIFF", 4);
  file.write((const uint8_t *)&lunghezza, 4);
  file.write((const uint8_t *)"WAVEfmt ", 8);
  file.write((const uint8_t *)&sedici, 4);
  file.write((const uint8_t *)&formato, 2);
  file.write((const uint8_t *)&canali, 2);
  file.write((const uint8_t *)&frequenza, 4);
  file.write((const uint8_t *)&byteAlSecondo, 4);
  file.write((const uint8_t *)&blocco, 2);
  file.write((const uint8_t *)&bit, 2);
  file.write((const uint8_t *)"data", 4);
  file.write((const uint8_t *)&byteDati, 4);
  size_t scritti = file.write((const uint8_t *)campioni, byteDati);
  file.close();
  return scritti == byteDati;
}

void setup() {
  Serial.begin(115200);

  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) {
    delay(50);
  }

  Serial.println("--- E5.4 — un ascolto alla volta (salva sulla microSD) ---");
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

  if (!SD.begin(SD_CS)) {
    Serial.println("microSD non trovata: e' inserita fino in fondo? FAT32, al massimo 32 GB?");
    while (true) delay(1000);
  }
  SD.mkdir("/diagnosi");
  // Il primo numero libero, cosi' dopo un reset non si sovrascrive niente.
  char percorso[64];
  do {
    numeroAscolto++;
    snprintf(percorso, sizeof(percorso), "/diagnosi/ascolto_%02d_3s_intero.wav", numeroAscolto);
  } while (SD.exists(percorso));
  numeroAscolto--;
  Serial.println("microSD pronta: i file vanno nella cartella /diagnosi.");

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
  numeroAscolto++;
  Serial.print("Ascolto numero ");
  Serial.println(numeroAscolto);
  Serial.println("VIA! Hai tre secondi: di' la parola.");

  if (!riempi(registrazione, CAMPIONI)) {
    Serial.println("Lettura del microfono fallita.");
    return;
  }
  char nomeFile[80];
  snprintf(nomeFile, sizeof(nomeFile), "/diagnosi/ascolto_%02d_3s_intero.wav", numeroAscolto);
  if (!scriviWav(nomeFile, registrazione, CAMPIONI)) Serial.println("Errore scrivendo sulla microSD.");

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

    // La finestra appena giudicata, con il giudizio piu' alto
    // (noise compreso) nel nome del file. inizioFinestra e' lo stesso
    // puntatore da cui il modello ha appena letto i campioni.
    size_t primo = 0;
    for (size_t i = 1; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
      if (risultato.classification[i].value > risultato.classification[primo].value) primo = i;
    }
    snprintf(nomeFile, sizeof(nomeFile), "/diagnosi/ascolto_%02d_da_%.2fs_%s_%.2f.wav",
             numeroAscolto, (float)da / FREQUENZA,
             risultato.classification[primo].label, risultato.classification[primo].value);
    if (!scriviWav(nomeFile, inizioFinestra, FINESTRA)) Serial.println("Errore scrivendo sulla microSD.");
  }

  Serial.print("Il giudizio piu' sicuro (noise escluso): ");
  Serial.print(etichettaMigliore);
  Serial.print(" ");
  Serial.print(migliore, 2);
  Serial.print(" (finestra da ");
  Serial.print((float)finestraMigliore / FREQUENZA, 2);
  Serial.println(" s)");
  Serial.print("Salvati sulla microSD: /diagnosi/ascolto_");
  if (numeroAscolto < 10) Serial.print("0");
  Serial.print(numeroAscolto);
  Serial.println("_... (10 file)");
  Serial.println("Premi Invio per un altro ascolto.");
}
