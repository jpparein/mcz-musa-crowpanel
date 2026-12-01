// Test minimal : affiche un compteur sur le port serie, une fois par seconde.
// Sert uniquement a verifier que l'envoi du programme fonctionne.
void setup() {
  Serial.begin(115200);
}

void loop() {
  Serial.println("Bonjour, je tourne !");
  delay(1000);
}
