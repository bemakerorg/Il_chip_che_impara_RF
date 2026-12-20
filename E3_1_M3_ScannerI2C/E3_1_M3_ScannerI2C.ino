// Il chip che impara — E3.1
// Chiama tutti gli indirizzi del bus I2C e stampa chi risponde.
#include <Wire.h>

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 5000) delay(50);
  Wire.begin();
  Serial.println("Scansione del bus I2C...");
  int trovati = 0;
  for (uint8_t indirizzo = 1; indirizzo < 127; indirizzo++) {
    Wire.beginTransmission(indirizzo);
    if (Wire.endTransmission() == 0) {
      Serial.print(" dispositivo trovato all'indirizzo 0x");
      if (indirizzo < 16) Serial.print('0');
      Serial.println(indirizzo, HEX);
      trovati++;
    }
  }
  if (trovati == 0) {
    Serial.println(" NESSUN DISPOSITIVO. Controlla il cavetto.");
  }
}

void loop() { }
