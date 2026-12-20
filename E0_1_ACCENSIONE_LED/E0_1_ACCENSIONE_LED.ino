// Il chip che impara — E0.1
// Un LED esterno che lampeggia sul pin D0.
 
const int LED = D0;
 
void setup() {
  pinMode(LED, OUTPUT);   // questo pin diventa un'uscita
}
 
void loop() {
  digitalWrite(LED, HIGH);  // corrente sul pin: il LED si accende
  delay(500);               // aspetta mezzo secondo
  digitalWrite(LED, LOW);   // niente corrente: si spegne
  delay(500);
}