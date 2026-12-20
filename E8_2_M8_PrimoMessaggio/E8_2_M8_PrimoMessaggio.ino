/*
 * IL CHIP CHE IMPARA — Modulo 8, esercizio E8.2
 * "Il primo messaggio in bacheca"
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense, con l'antenna agganciata
 * Scopo:   collegarsi al Wi-Fi come in E8.1, poi a una bacheca MQTT
 *          pubblica, e appenderci un messaggio ogni cinque secondi.
 *          Il messaggio lo leggi da un browser qualunque, con il client
 *          web del broker.
 *
 * PRIMA di caricare:
 *   - la libreria PubSubClient di Nick O'Leary: Strumenti -> Gestisci
 *     librerie, cerca "PubSubClient", Installa
 *   - "segreti.h" con nome e password della tua rete, come in E8.1
 *
 * LA BACHECA E' PUBBLICA. Chiunque conosca il nome del tuo topic puo'
 * leggerlo. Qui ci scriviamo soltanto "ciao" e un contatore.
 *
 * Core arduino-esp32 3.x. Monitor seriale a 115200 baud.
 *
 * STATO: COMPILA, DA PROVARE SU SCHEDA. Scritto il 18/09/2026.
 *        Da verificare: che broker.hivemq.com accetti ancora connessioni
 *        anonime sulla porta 1883, e il nome del suo client web.
 */

#include <WiFi.h>
#include <PubSubClient.h>
#include "segreti.h"

// La bacheca pubblica di prova. Non serve registrarsi.
const char *BROKER = "broker.hivemq.com";
const int   PORTA  = 1883;

WiFiClient rete;
PubSubClient bacheca(rete);

char identita[7];      // sei cifre, prese dall'indirizzo fisico della scheda
char topic[64];
unsigned long contatore = 0;
unsigned long ultimoInvio = 0;

void collegaWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_NOME, WIFI_PASSWORD);
  Serial.print("Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  Serial.println(" collegata.");
}

// Si collega alla bacheca. Ritorna subito se non ci riesce: sara' il loop
// a riprovare, senza bloccare niente.
bool collegaBacheca() {
  char nomeCliente[32];
  snprintf(nomeCliente, sizeof(nomeCliente), "chipcheimpara-%s", identita);
  Serial.print("Bacheca... ");
  if (bacheca.connect(nomeCliente)) {
    Serial.println("collegata.");
    return true;
  }
  Serial.print("non risponde (codice ");
  Serial.print(bacheca.state());
  Serial.println("). Riprovo fra cinque secondi.");
  return false;
}

void setup() {
  Serial.begin(115200);

  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) {
    delay(50);
  }

  collegaWiFi();

  // Un nome che nessun altro lettore del libro avra': le ultime tre
  // coppie dell'indirizzo fisico della TUA scheda.
  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(identita, sizeof(identita), "%02x%02x%02x", mac[3], mac[4], mac[5]);
  snprintf(topic, sizeof(topic), "chipcheimpara/%s/prova", identita);

  Serial.print("Il tuo topic e': ");
  Serial.println(topic);
  Serial.println("Scrivilo sul quaderno: ti servira' per leggere i messaggi.");

  bacheca.setServer(BROKER, PORTA);
}

void loop() {
  if (!bacheca.connected()) {
    static unsigned long ultimoTentativo = 0;
    if (millis() - ultimoTentativo > 5000) {
      ultimoTentativo = millis();
      collegaBacheca();
    }
  }
  bacheca.loop();   // tiene viva la connessione: va chiamata spesso

  if (bacheca.connected() && millis() - ultimoInvio > 5000) {
    ultimoInvio = millis();
    contatore++;
    char messaggio[80];
    snprintf(messaggio, sizeof(messaggio),
             "ciao, sono la scheda %s. Messaggio numero %lu.", identita, contatore);
    bacheca.publish(topic, messaggio);
    Serial.print("Appeso: ");
    Serial.println(messaggio);
  }
}
