// Il chip che impara — E3.2
// Stampa X, Y, Z in un formato che il Serial Plotter sa disegnare.
#include "LIS3DHTR.h"

LIS3DHTR<TwoWire> accelerometro;

void setup() {
  Serial.begin(115200);
  Wire.begin();
  accelerometro.begin(Wire, 0x19);
  accelerometro.setOutputDataRate(LIS3DHTR_DATARATE_100HZ);
  accelerometro.setFullScaleRange(LIS3DHTR_RANGE_2G);
}

void loop() {
  Serial.print(accelerometro.getAccelerationX()); Serial.print('\t');
  Serial.print(accelerometro.getAccelerationY()); Serial.print('\t');
  Serial.println(accelerometro.getAccelerationZ());
  delay(16); // circa 62 letture al secondo
}
