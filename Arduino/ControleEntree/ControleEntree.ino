// ============================================================================
//  Smart Fire Station — Scénario « Contrôle d'entrée du personnel »
//  Entrée (Chaima, Personnel) : lecteur RFID RC522 -> envoie "BADGE:<numéro>"
//  Sortie (Youssef) : servomoteur -> ouvre la porte d'entrée si Qt répond "OUVRIR"
//
//  Bibliothèques (Outils > Gérer les bibliothèques) : MFRC522, Servo
//  Branchement RC522 (3,3 V !) : SDA->10, SCK->13, MOSI->11, MISO->12,
//                                RST->9, GND->GND, 3.3V->3.3V
//  Servomoteur : signal->6, + -> 5V, - -> GND
//  Activité 2 de l'atelier (test de la liaison) :
//    lampe ON/OFF   : LED + résistance 220 ohms sur la broche 7
//    lampe intensité: LED + résistance 220 ohms sur la broche 5 (PWM)
//    (la broche 13 est prise par le lecteur RFID)
// ============================================================================
#include <SPI.h>
#include <MFRC522.h>
#include <Servo.h>

#define PIN_SS    10
#define PIN_RST    9
#define PIN_SERVO  6
#define PIN_LED1   7     // activité 2 : lampe ON / OFF
#define PIN_LED2   5     // activité 2 : lampe à intensité réglable (PWM)
#define PAS       20     // incrément de l'intensité

MFRC522 rfid(PIN_SS, PIN_RST);
Servo porte;
int intensite = 0;       // intensité de la lampe 2 (0 à 255)

void setup() {
  Serial.begin(9600);        // même vitesse que dans Qt (9600 bauds)
  SPI.begin();
  rfid.PCD_Init();
  porte.attach(PIN_SERVO);
  porte.write(0);            // porte fermée
  pinMode(PIN_LED1, OUTPUT);
  pinMode(PIN_LED2, OUTPUT);
  digitalWrite(PIN_LED1, LOW);
  analogWrite(PIN_LED2, 0);
}

void loop() {
  // ---- Partie Chaima : lire une carte et envoyer son numéro à Qt ----
  if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
    String badge = "";
    for (byte i = 0; i < rfid.uid.size; i++) {
      if (rfid.uid.uidByte[i] < 0x10) badge += "0";
      badge += String(rfid.uid.uidByte[i], HEX);
    }
    badge.toUpperCase();
    Serial.println("BADGE:" + badge);   // ex. BADGE:A1B2C3D4
    rfid.PICC_HaltA();
    delay(1500);                        // évite de lire la même carte plusieurs fois
  }

  // ---- Messages reçus de Qt (une commande par ligne) ----
  if (Serial.available() > 0) {
    String reponse = Serial.readStringUntil('\n');
    reponse.trim();

    // Activité 2 de l'atelier : commander les lampes depuis Qt
    if (reponse == "1") {                    // allumer la lampe 1
      digitalWrite(PIN_LED1, HIGH);
      Serial.println("LED:1");               // renvoyer le nouvel état à Qt
    } else if (reponse == "0") {             // éteindre la lampe 1
      digitalWrite(PIN_LED1, LOW);
      Serial.println("LED:0");
    } else if (reponse == "2") {             // lampe 2 plus forte
      intensite = min(intensite + PAS, 255);
      analogWrite(PIN_LED2, intensite);
    } else if (reponse == "3") {             // lampe 2 moins forte
      intensite = max(intensite - PAS, 0);
      analogWrite(PIN_LED2, intensite);
    }

    // ---- Partie Youssef : décision de Qt -> ouvrir la porte ----
    else if (reponse == "OUVRIR") {
      porte.write(90);       // ouvrir
      delay(5000);           // laisser entrer l'agent
      porte.write(0);        // refermer
    }
    // "REFUS" : la porte reste fermée
  }
}
