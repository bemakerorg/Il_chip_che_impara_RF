/*
 * IL CHIP CHE IMPARA — Modulo 0, esercizio E0.3
 * "La carta d'identità della scheda"
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense
 * Scopo:   verificare che la scheda sia quella che pensiamo, che l'ambiente
 *          di sviluppo sia configurato bene e — soprattutto — che la PSRAM
 *          sia attiva. Senza PSRAM non potrai registrare audio (Modulo 4)
 *          né usare la fotocamera (Modulo 7): meglio scoprirlo adesso.
 *
 * Prima di caricare, in Arduino IDE -> Strumenti:
 *   Scheda ............... XIAO_ESP32S3
 *   USB CDC On Boot ...... Enabled      <- senza questo il monitor resta muto
 *   PSRAM ................ OPI PSRAM    <- senza questo il test qui sotto fallisce
 *   Flash Size ........... 8MB (64Mb)
 *   Partition Scheme ..... Default with spiffs (3MB APP/1.5MB SPIFFS)
 *                          (per i modelli grandi: Maximum APP (7.9MB APP No OTA/No FS))
 *   Upload Speed ......... 921600
 *
 * Monitor seriale a 115200 baud.
 */

// Il LED utente del XIAO ESP32-S3 è sul GPIO 21 ed è ACCESO A LIVELLO BASSO:
// scrivere LOW lo accende, HIGH lo spegne. È il contrario di quello che
// istintivamente ci si aspetta, ed è la prima piccola sorpresa del corso.
#define LED_UTENTE 21

// Soglie minime attese per questa scheda
static const uint32_t PSRAM_ATTESA_MB = 8;
static const uint32_t FLASH_ATTESA_MB = 8;

bool esitoPsram = false;

// Stampa una riga "  Etichetta.......... valore".
// La riga viene costruita per intero e spedita con una sola istruzione:
// così, se la porta USB perde qualcosa all'avvio, non perde mezza riga.
void riga(const char *etichetta, const String &valore) {
  String s = "  " + String(etichetta);
  while (s.length() < 24) s += '.';
  Serial.println(s + " " + valore);
}

void titolo(const char *testo) {
  Serial.println();
  Serial.println("== " + String(testo) + " ==");
}

void setup() {
  pinMode(LED_UTENTE, OUTPUT);
  digitalWrite(LED_UTENTE, HIGH);  // spento

  Serial.begin(115200);

  // Aspettiamo il monitor seriale, ma non all'infinito: se la scheda viene
  // alimentata da un power bank non c'è nessun PC in ascolto e il programma
  // deve partire lo stesso. Cinque secondi sono un buon compromesso.
  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) {
    delay(50);
  }

  // Un secondo di pausa: il monitor ha il tempo di agganciarsi del tutto
  // prima che arrivino i primi dati.
  delay(1000);

  Serial.println();
  Serial.println("=========================================");
  Serial.println(" CARTA D'IDENTITA' DELLA SCHEDA");
  Serial.println(" Il chip che impara - Modulo 0, E0.3");
  Serial.println("=========================================");

  // ---------- Il processore ----------
  titolo("Processore");
  riga("Modello", String(ESP.getChipModel()));
  riga("Revisione silicio", String(ESP.getChipRevision()));
  riga("Numero di core", String(ESP.getChipCores()));
  riga("Frequenza", String(ESP.getCpuFreqMHz()) + " MHz");

  uint64_t mac = ESP.getEfuseMac();
  char macTesto[18];
  snprintf(macTesto, sizeof(macTesto), "%02X:%02X:%02X:%02X:%02X:%02X",
           (uint8_t)(mac >> 0),  (uint8_t)(mac >> 8),  (uint8_t)(mac >> 16),
           (uint8_t)(mac >> 24), (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
  riga("Identificativo", String(macTesto));

  // ---------- Le memorie ----------
  titolo("Memorie");

  uint32_t flashByte = ESP.getFlashChipSize();
  riga("Flash (programma)", String(flashByte / (1024.0 * 1024.0), 1) + " MB");
  riga("Velocita' Flash", String(ESP.getFlashChipSpeed() / 1000000) + " MHz");

  riga("RAM interna totale", String(ESP.getHeapSize() / 1024) + " KB");
  riga("RAM interna libera", String(ESP.getFreeHeap() / 1024) + " KB");

  size_t psramByte = ESP.getPsramSize();
  if (psramFound() && psramByte > 0) {
    esitoPsram = true;
    riga("PSRAM totale", String(psramByte / (1024.0 * 1024.0), 1) + " MB");
    riga("PSRAM libera", String(ESP.getFreePsram() / (1024.0 * 1024.0), 1) + " MB");
  } else {
    riga("PSRAM", "NON RILEVATA");
  }

  // ---------- L'ambiente di sviluppo ----------
  titolo("Ambiente di sviluppo");
#ifdef ESP_ARDUINO_VERSION_MAJOR
  riga("Core arduino-esp32", String(ESP_ARDUINO_VERSION_MAJOR) + "." +
                             String(ESP_ARDUINO_VERSION_MINOR) + "." +
                             String(ESP_ARDUINO_VERSION_PATCH));
#endif
  riga("SDK ESP-IDF", String(ESP.getSdkVersion()));
  riga("Compilato il", String(__DATE__) + " " + String(__TIME__));

  // ---------- Il verdetto ----------
  titolo("Verdetto");

  bool flashOk = (flashByte / (1024 * 1024)) >= FLASH_ATTESA_MB;
  uint32_t psramMB = esitoPsram ? (uint32_t)(psramByte / (1024 * 1024)) : 0;
  bool psramOk = esitoPsram && psramMB >= (PSRAM_ATTESA_MB - 1);  // tolleranza

  Serial.println("  Flash >= " + String(FLASH_ATTESA_MB) + " MB ......... " +
                 String(flashOk ? "OK" : "ATTENZIONE"));
  Serial.println("  PSRAM attiva ............ " + String(psramOk ? "OK" : "NO"));

  Serial.println();
  if (psramOk && flashOk) {
    Serial.println("  Tutto a posto. La scheda e' pronta per l'intero corso,");
    Serial.println("  visione artificiale compresa. Il LED lampeggia piano.");
  } else if (!psramOk) {
    Serial.println("  PSRAM non attiva. Non e' rotta la scheda: quasi sempre e'");
    Serial.println("  la voce Strumenti -> PSRAM impostata su 'Disabled'.");
    Serial.println("  Mettila su 'OPI PSRAM', ricarica lo sketch e riprova.");
    Serial.println("  Senza PSRAM il Modulo 7 (la scheda che vede) non partira'.");
    Serial.println("  Il LED lampeggia veloce: e' il segnale di allarme.");
  } else {
    Serial.println("  Flash inferiore all'atteso: controlla di aver selezionato");
    Serial.println("  la scheda giusta in Strumenti -> Scheda.");
  }
  Serial.println("=========================================");
}

void loop() {
  // Il LED racconta l'esito anche senza monitor seriale:
  // lento = tutto bene, veloce = manca la PSRAM.
  const int periodo = esitoPsram ? 900 : 120;

  digitalWrite(LED_UTENTE, LOW);   // acceso
  delay(periodo);
  digitalWrite(LED_UTENTE, HIGH);  // spento
  delay(periodo);
}