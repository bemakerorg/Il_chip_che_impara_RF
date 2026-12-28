/*
 * IL CHIP CHE IMPARA — Modulo 5, esercizio E5.1
 * "Il dataset della voce"
 *
  */

#include <ESP_I2S.h>
#include <FS.h>
#include <SD.h>

const int MIC_CLOCK = 42;
const int MIC_DATI  = 41;

// Sulla XIAO Sense la microSD usa il GPIO 21 come selezione del chip.
// Lo stesso pin comanda il LED della scheda: per questo qui il LED non si usa.
const int SD_CS = 21;

const uint32_t FREQUENZA = 16000;
const size_t   SECONDI   = 10;

I2SClass microfono;
String etichetta = "";

// Tiene solo lettere minuscole, cifre e trattino: un nome di file sicuro,
// e un'etichetta che Edge Impulse legge senza sorprese.
String pulisci(String testo) {
  testo.trim();
  testo.toLowerCase();
  String risultato = "";
  for (size_t i = 0; i < testo.length(); i++) {
    char c = testo[i];
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-') risultato += c;
  }
  return risultato;
}

// Cerca il primo numero libero: fischio.01.wav, fischio.02.wav, ...
String prossimoNomeFile(const String &nome) {
  for (int n = 1; n <= 99; n++) {
    char percorso[48];
    snprintf(percorso, sizeof(percorso), "/%s.%02d.wav", nome.c_str(), n);
    if (!SD.exists(percorso)) return String(percorso);
  }
  return "";
}

void registra() {
  String percorso = prossimoNomeFile(etichetta);
  if (percorso == "") {
    Serial.println("Ci sono gia' 99 file con questa etichetta. Usane un'altra.");
    return;
  }

  Serial.print("Pronto per ");
  Serial.println(percorso);
  for (int i = 3; i > 0; i--) {
    Serial.print(i);
    Serial.println("...");
    delay(1000);
  }
  Serial.println("REGISTRO per 10 secondi.");

  size_t dimensione = 0;
  uint8_t *audio = microfono.recordWAV(SECONDI, &dimensione);
  if (audio == NULL) {
    Serial.println("Memoria insufficiente per la registrazione.");
    Serial.println("Quasi sempre e' la PSRAM spenta: Strumenti -> PSRAM -> OPI PSRAM.");
    return;
  }

  File file = SD.open(percorso, FILE_WRITE);
  if (!file) {
    Serial.println("Impossibile creare il file sulla microSD.");
    free(audio);
    return;
  }
  size_t scritti = file.write(audio, dimensione);
  file.close();
  free(audio);  // la memoria della registrazione va restituita a mano

  if (scritti != dimensione) {
    Serial.println("Il file e' stato scritto solo in parte. La microSD e' piena?");
    return;
  }

  Serial.print("Salvato ");
  Serial.print(percorso);
  Serial.print(" (");
  Serial.print(dimensione / 1024);
  Serial.println(" KB)");
}

void setup() {
  Serial.begin(115200);

  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) {
    delay(50);
  }

  if (!psramFound()) {
    Serial.println("PSRAM non attiva: la registrazione fallira'.");
    Serial.println("Strumenti -> PSRAM -> OPI PSRAM, poi ricarica lo sketch.");
  }

  microfono.setPinsPdmRx(MIC_CLOCK, MIC_DATI);
  if (!microfono.begin(I2S_MODE_PDM_RX, FREQUENZA, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO)) {
    Serial.println("Microfono NON avviato. Controlla di aver scelto la scheda XIAO_ESP32S3.");
    while (true) delay(1000);
  }

  if (!SD.begin(SD_CS)) {
    Serial.println("microSD non trovata.");
    Serial.println("E' inserita fino in fondo? E' da 32 GB al massimo, formattata FAT32?");
    while (true) delay(1000);
  }

  Serial.println("Registratore pronto.");
  Serial.println("Scrivi l'etichetta (per esempio: fischio) e premi Invio.");
  Serial.println("Premendo solo Invio, registri di nuovo con l'ultima etichetta.");
}

void loop() {
  if (!Serial.available()) {
    delay(20);
    return;
  }

  String riga = Serial.readStringUntil('\n');
  String nuova = pulisci(riga);
  if (nuova.length() > 0) etichetta = nuova;

  if (etichetta.length() == 0) {
    Serial.println("Prima scrivi un'etichetta.");
    return;
  }

  registra();
  Serial.println("Scrivi un'altra etichetta, oppure premi Invio per ripetere.");
}
