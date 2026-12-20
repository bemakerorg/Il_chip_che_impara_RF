/*
 * IL CHIP CHE IMPARA — Modulo 8, esercizio E8.1
 * "Diagnostico: la scheda entra nel Wi-Fi"
 *
 * Scheda:  Seeed XIAO ESP32-S3 Sense, con l'antenna agganciata
 * Scopo:   collegarsi alla rete di casa e dire, ogni due secondi, quanto
 *          forte arriva il segnale. Nient'altro: una cosa nuova alla volta.
 *
 * PRIMA di caricare: apri la scheda "segreti.h" qui accanto e scrivici il
 * nome e la password della tua rete Wi-Fi.
 *
 * La scheda vede SOLO le reti a 2,4 GHz. Se il router ne ha due con nomi
 * diversi (spesso uno finisce con "5G"), scegli l'altra.
 *
 * Core arduino-esp32 3.x. Monitor seriale a 115200 baud.
 *
 * STATO: COMPILA, DA PROVARE SU SCHEDA. Scritto il 18/09/2026.
 *        Da verificare: i valori del segnale con e senza antenna.
 */

#include <WiFi.h>
#include "segreti.h"

const unsigned long ATTESA_MAX_MS = 20000;   // oltre, qualcosa non va

void setup() {
  Serial.begin(115200);

  unsigned long inizio = millis();
  while (!Serial && (millis() - inizio) < 5000) {
    delay(50);
  }

  Serial.print("Mi collego a \"");
  Serial.print(WIFI_NOME);
  Serial.println("\"...");

  WiFi.mode(WIFI_STA);          // la scheda fa da cliente, come un telefono
  WiFi.begin(WIFI_NOME, WIFI_PASSWORD);

  inizio = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - inizio > ATTESA_MAX_MS) {
      Serial.println();
      Serial.println("Non riesco a collegarmi. Tre sospetti, in quest'ordine:");
      Serial.println(" 1. nome o password in segreti.h (maiuscole comprese);");
      Serial.println(" 2. la rete e' a 5 GHz: la scheda vede solo quelle a 2,4 GHz;");
      Serial.println(" 3. l'antenna non e' agganciata, o la scheda e' troppo lontana.");
      Serial.println("Premi R per riprovare.");
      while (true) delay(1000);
    }
    Serial.print(".");
    delay(500);
  }

  Serial.println();
  Serial.println("Collegata.");
  Serial.print("Il mio indirizzo nella tua rete: ");
  Serial.println(WiFi.localIP());
  Serial.print("Il mio indirizzo fisico (MAC): ");
  Serial.println(WiFi.macAddress());
}

void loop() {
  // L'intensita' del segnale, in dBm: e' un numero negativo, e piu' e'
  // vicino a zero piu' il segnale e' forte. -50 e' ottimo, -70 va bene,
  // sotto -80 la connessione comincia a cadere.
  long segnale = WiFi.RSSI();

  Serial.print("Segnale: ");
  Serial.print(segnale);
  Serial.print(" dBm  ");
  if (WiFi.status() != WL_CONNECTED) Serial.println("(connessione PERSA)");
  else if (segnale > -60)            Serial.println("ottimo");
  else if (segnale > -70)            Serial.println("buono");
  else if (segnale > -80)            Serial.println("debole");
  else                               Serial.println("al limite");

  delay(2000);
}
