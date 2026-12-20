// Il chip che impara — E0.2
// Il pulsante su D1 accende il LED su D0.
 
const int LED = D0;
const int PULSANTE = D1;
 
void setup() {
  pinMode(LED, OUTPUT);
  pinMode(PULSANTE, INPUT_PULLUP);   // vedi il testo qui sotto
  Serial.begin(115200);
}
 
void loop() {
  // Con INPUT_PULLUP il pin sta a HIGH da fermo
  // e scende a LOW quando premi. È invertito!
  bool premuto = (digitalRead(PULSANTE) == LOW);
 
  digitalWrite(LED, premuto ? HIGH : LOW);
  delay(10);
}