// Smart Fire Station — contrôle de présence à une formation par badge RFID.
// L'application Qt vérifie BADGE_RFID et INSCRIPTION dans Oracle avant d'autoriser.
#include <SPI.h>
#include <MFRC522.h>

constexpr byte PIN_SS = 10;
constexpr byte PIN_RST = 9;
constexpr byte PIN_VERT = 5;
constexpr byte PIN_ROUGE = 6;

MFRC522 lecteur(PIN_SS, PIN_RST);
String reponseQt;
unsigned long dernierBadge = 0;

void terminerLecture(const String &message)
{
  if (message == "PRESENCE_OK" || message == "BADGE_ASSOCIE") {
    digitalWrite(PIN_VERT, HIGH);
    digitalWrite(PIN_ROUGE, LOW);
  } else if (message == "PRESENCE_REFUS") {
    digitalWrite(PIN_VERT, LOW);
    digitalWrite(PIN_ROUGE, HIGH);
  }
}

void setup()
{
  pinMode(PIN_VERT, OUTPUT);
  pinMode(PIN_ROUGE, OUTPUT);
  digitalWrite(PIN_VERT, LOW);
  digitalWrite(PIN_ROUGE, LOW);
  Serial.begin(9600);
  SPI.begin();
  lecteur.PCD_Init();
  Serial.println("LECTEUR_PRET");
}

void loop()
{
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\n') {
      reponseQt.trim();
      terminerLecture(reponseQt);
      reponseQt = "";
    } else if (c != '\r' && reponseQt.length() < 40) {
      reponseQt += c;
    }
  }

  if (!lecteur.PICC_IsNewCardPresent() || !lecteur.PICC_ReadCardSerial()) return;

  String uid;
  for (byte i = 0; i < lecteur.uid.size; ++i) {
    if (lecteur.uid.uidByte[i] < 0x10) uid += '0';
    uid += String(lecteur.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();

  // Une temporisation courte évite de noter plusieurs fois le même passage.
  const unsigned long maintenant = millis();
  if (maintenant - dernierBadge >= 1200) {
    dernierBadge = maintenant;
    digitalWrite(PIN_VERT, LOW);
    digitalWrite(PIN_ROUGE, LOW);
    Serial.print("BADGE:");
    Serial.println(uid);
  }

  lecteur.PICC_HaltA();
  lecteur.PCD_StopCrypto1();
}
