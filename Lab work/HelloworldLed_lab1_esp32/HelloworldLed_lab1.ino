const byte led_gpio = 2;

void setup() {
    pinMode(led_gpio, OUTPUT);
}

void loop() {
    digitalWrite(led_gpio, HIGH);
    delay(500);

    digitalWrite(led_gpio, LOW);
    delay(500);
}