/*
  PROJECT: Infrared Emitter Test
  PURPOSE: Generate a 38 kHz infrared signal
           to test the YG1006 flame sensor.

  COMPONENTS:
  - Infrared LED 
  - Push button
*/

const int IR_PIN = 3;
const int BUTTON_PIN = 2;

bool irEncendido = false;
bool estadoAnterior = HIGH;

void setup() {
  pinMode(IR_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  noTone(IR_PIN);
}

void loop() {
  bool estadoActual = digitalRead(BUTTON_PIN);

  // Detect button press
  if (estadoAnterior == HIGH && estadoActual == LOW) {
    irEncendido = !irEncendido;

    if (irEncendido) {
      tone(IR_PIN, 38000);
    } else {
      noTone(IR_PIN);
    }

    delay(50); // Basic debounce
  }

  estadoAnterior = estadoActual;
}
