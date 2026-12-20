/*
 * IL CHIP CHE IMPARA — Modulo 8, esercizio E8.3
 * "La ventola che avvisa"
 *
 * Scheda:  il banco di prova del Modulo 6, tale e quale: XIAO ESP32-S3
 *          Sense + Grove Base + accelerometro fissato alla ventola + rele'
 *          in serie alla ventola. In piu', l'antenna Wi-Fi agganciata.
 * Scopo:   il sorvegliante di E6.6, identico, che in piu' appende in
 *          bacheca, una volta al secondo, il punteggio di anomalia e lo
 *          stato della ventola.
 *
 * LA REGOLA DI QUESTO PROGRAMMA
 *   La rete non deve MAI poter fermare la sorveglianza. Collegarsi a una
 *   bacheca che non risponde puo' tenere occupato il programma per
 *   diversi secondi: se succedesse nel loop, per quei secondi nessuno
 *   guarderebbe la ventola. Per questo la rete vive in un compito a parte,
 *   sull'altro nucleo del processore (il nucleo 0), e il loop — sul
 *   nucleo 1 — non aspetta mai niente e nessuno.
 *
 * COSA APPENDE IN BACHECA (il tuo <id> lo stampa il programma all'avvio)
 *   chipcheimpara/<id>/ventola   {"punteggio":5.350,"soglia":10.000,"stato":"normale"}
 *                                stato: normale, sospetto, fermata
 *   chipcheimpara/<id>/presenza  "online" — e "offline", scritto dalla
 *                                bacheca stessa quando la scheda sparisce
 *
 * LA SCHEDA PARLA, NON ASCOLTA. Non si iscrive a niente: su una bacheca
 * pubblica chiunque potrebbe mandarle un comando. La ventola si riarma
 * solo col pulsante R, davanti alla ventola.
 *
 * PRIMA di caricare: la libreria del tuo progetto Vibrazioni e la tua
 * SOGLIA, come in E6.6; PubSubClient e segreti.h, come in E8.2.
 *
 * Core arduino-esp32 3.x. Monitor seriale a 115200 baud.
 *
 * STATO: compilato e caricato sulla scheda il 29/11/2026 (957 586 byte,
 *        Partition Scheme Maximum APP), soglia 10 da E6.5. Le prove del
 *        router spento e della scheda staccata sono esercitazioni del libro.
 */

// ---- Il nome di questo file cambia con il nome del tuo progetto ----------
#include <Vibrazioni_inferencing.h>

#include "LIS3DHTR.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include "segreti.h"

LIS3DHTR<TwoWire> accelerometro;

const int  RELE       = D1;
const int  LED_UTENTE = 21;        // acceso a livello BASSO
const bool RELE_ATTIVO_BASSO = true;

const float SOGLIA = 10.0f;        // la TUA, da E6.5
const int   CONFERME = 3;
const unsigned long INTERVALLO_US = 5000;   // 200 Hz, come in E6.3

const char *BROKER = "broker.hivemq.com";
const int   PORTA  = 1883;

static float finestra[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE];
int  conferme = 0;
bool allarme = false;

// ---- Quello che il loop lascia al compito della rete ----------------------
// Il loop scrive, la rete legge. Sono valori da 32 bit: il processore li
// scrive in un colpo solo, e la rete non puo' trovarli a meta'.
volatile float ultimoPunteggio = 0.0f;
volatile int   ultimoStato = 0;          // 0 normale, 1 sospetto, 2 fermata
volatile bool  datoNuovo = false;
const char *NOMI_STATO[] = { "normale", "sospetto", "fermata" };

char identita[7];
char topicVentola[64];
char topicPresenza[64];

int leggi_finestra(size_t offset, size_t lunghezza, float *destinazione) {
  memcpy(destinazione, finestra + offset, lunghezza * sizeof(float));
  return 0;
}

void ventola(bool accesa) {
  bool attivo = RELE_ATTIVO_BASSO ? !accesa : accesa;
  digitalWrite(RELE, attivo ? HIGH : LOW);
  digitalWrite(LED_UTENTE, accesa ? HIGH : LOW);
}

// ===========================================================================
//  IL COMPITO DELLA RETE — gira sul nucleo 0, per conto suo
// ===========================================================================
void compitoRete(void *) {
  WiFiClient rete;
  PubSubClient bacheca(rete);
  bacheca.setServer(BROKER, PORTA);

  char nomeCliente[32];
  snprintf(nomeCliente, sizeof(nomeCliente), "chipcheimpara-%s", identita);

  unsigned long ultimoTentativo = 0;
  unsigned long ultimoInvio = 0;

  while (true) {
    if (WiFi.status() == WL_CONNECTED && !bacheca.connected() &&
        millis() - ultimoTentativo > 5000) {
      ultimoTentativo = millis();
      // Il "testamento": se la scheda sparisce senza salutare, la bacheca
      // appende da se' "offline" al suo posto. Cosi' il pannello sa
      // distinguere una ventola sana da una scheda spenta.
      if (bacheca.connect(nomeCliente, topicPresenza, 1, true, "offline")) {
        bacheca.publish(topicPresenza, "online", true);
        Serial.println("[rete] bacheca collegata");
      }
    }
    bacheca.loop();

    // Un messaggio a ogni finestra nuova; da fermata, uno ogni cinque
    // secondi, perche' chi apre il pannello dopo sappia com'e' finita.
    bool daInviare = datoNuovo || (ultimoStato == 2 && millis() - ultimoInvio > 5000);
    if (bacheca.connected() && daInviare) {
      datoNuovo = false;
      ultimoInvio = millis();
      char messaggio[96];
      snprintf(messaggio, sizeof(messaggio),
               "{\"punteggio\":%.3f,\"soglia\":%.3f,\"stato\":\"%s\"}",
               ultimoPunteggio, SOGLIA, NOMI_STATO[ultimoStato]);
      // "true" = messaggio conservato: chi arriva dopo trova l'ultimo.
      bacheca.publish(topicVentola, messaggio, true);
    }
    delay(20);
  }
}

// ===========================================================================
//  LA SORVEGLIANZA — il loop di E6.6, sul nucleo 1
// ===========================================================================
void setup() {
  Serial.begin(115200);
  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) {
    delay(50);
  }

  pinMode(RELE, OUTPUT);
  pinMode(LED_UTENTE, OUTPUT);

  Wire.begin();
  Wire.setClock(400000);
  accelerometro.begin(Wire, 0x19);
  accelerometro.setOutputDataRate(LIS3DHTR_DATARATE_400HZ);
  accelerometro.setFullScaleRange(LIS3DHTR_RANGE_2G);
  if (!accelerometro.isConnection()) {
    Serial.println("Accelerometro NON trovato. Usa lo scanner di E3.1.");
    while (true) delay(1000);
  }

  // Il Wi-Fi si avvia e si lascia fare: NON si aspetta che sia collegato.
  // La ventola parte comunque, con o senza rete.
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_NOME, WIFI_PASSWORD);

  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(identita, sizeof(identita), "%02x%02x%02x", mac[3], mac[4], mac[5]);
  snprintf(topicVentola, sizeof(topicVentola), "chipcheimpara/%s/ventola", identita);
  snprintf(topicPresenza, sizeof(topicPresenza), "chipcheimpara/%s/presenza", identita);
  Serial.print("La tua identita', da scrivere nel pannello: ");
  Serial.println(identita);

  // Nucleo 0 per la rete, priorita' bassa, 8 KB di memoria per i suoi conti.
  xTaskCreatePinnedToCore(compitoRete, "rete", 8192, NULL, 1, NULL, 0);

  Serial.println("Sorveglianza avviata. Accendo la ventola.");
  ventola(true);
  delay(1500);
}

void loop() {
  if (allarme) {
    // Come in E6.6, ma senza delay lunghi: il lampeggio si fa guardando
    // l'orologio. (La rete non ne avrebbe bisogno — sta sull'altro
    // nucleo — ma e' una buona abitudine.)
    digitalWrite(LED_UTENTE, (millis() % 1000) < 200 ? LOW : HIGH);
    delay(10);
    return;
  }

  unsigned long prossima = micros();
  for (size_t i = 0; i < EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE; i += 3) {
    finestra[i + 0] = accelerometro.getAccelerationX();
    finestra[i + 1] = accelerometro.getAccelerationY();
    finestra[i + 2] = accelerometro.getAccelerationZ();
    prossima += INTERVALLO_US;
    while ((long)(micros() - prossima) < 0) { /* aspetta */ }
  }

  signal_t segnale;
  segnale.total_length = EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE;
  segnale.get_data = &leggi_finestra;
  ei_impulse_result_t risultato = { 0 };
  if (run_classifier(&segnale, &risultato, false) != EI_IMPULSE_OK) {
    Serial.println("run_classifier ha restituito un errore.");
    return;
  }

#if EI_CLASSIFIER_HAS_ANOMALY
  float punteggio = risultato.anomaly;
  if (punteggio > SOGLIA) conferme++;
  else                    conferme = 0;

  int stato = (conferme == 0) ? 0 : 1;
  if (conferme >= CONFERME) {
    Serial.println("*** ANOMALIA CONFERMATA: fermo la ventola. ***");
    ventola(false);
    allarme = true;
    stato = 2;
  }

  // Il loop lascia il dato e riparte. Se la rete non c'e', il dato resta
  // li' e viene sovrascritto dal prossimo: nessuno aspetta nessuno.
  ultimoPunteggio = punteggio;
  ultimoStato = stato;
  datoNuovo = true;

  Serial.print("anomalia: ");
  Serial.print(punteggio, 3);
  Serial.print("   stato: ");
  Serial.println(NOMI_STATO[stato]);
#endif
}
