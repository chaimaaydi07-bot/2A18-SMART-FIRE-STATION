#include <string.h>
// Arduino Uno + MQ-2 analog output on A0. Serial: 9600 baud.
// Demonstration threshold; calibrate for the actual sensor and environment.
// This is not a certified fire or gas alarm.
const int CAPTEUR = A0;
const int SEUIL_ALERTE = 400;
const int SEUIL_RETOUR = 350;
const unsigned long PRECHAUFFAGE_MS = 30000UL;
const unsigned long INTERVALLE_MS = 200UL;
const unsigned long ETAT_MS = 1000UL;

unsigned long debut, derniereLecture = 0, dernierEtat = 0;
bool alerte = false;
byte lecturesHautes = 0, lecturesBasses = 0;

// USB link test only. This never changes the sensor alarm state.
char commande[32];
byte longueurCommande = 0;
bool commandeTropLongue = false;

void lireCommandes() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      commande[longueurCommande] = 0;
      if (!commandeTropLongue && strncmp(commande, "MQ2:TEST:", 9) == 0) {
        bool valide = longueurCommande > 9;
        for (byte i = 9; i < longueurCommande; ++i)
          if (commande[i] < '0' || commande[i] > '9') valide = false;
        if (valide) {
          Serial.print("MQ2:TEST_OK:");
          Serial.println(commande + 9);
        }
      }
      longueurCommande = 0;
      commandeTropLongue = false;
    } else if (longueurCommande < sizeof(commande) - 1 && !commandeTropLongue) {
      commande[longueurCommande++] = c;
    } else {
      commandeTropLongue = true;
    }
  }
}

void setup() {
  Serial.begin(9600);
  debut = millis();
}

void loop() {
  lireCommandes();
  unsigned long maintenant = millis();
  bool chaud = maintenant - debut >= PRECHAUFFAGE_MS;
  if (chaud && maintenant - derniereLecture >= INTERVALLE_MS) {
    derniereLecture = maintenant;
    int valeur = analogRead(CAPTEUR);
    if (!alerte) {
      lecturesHautes = valeur >= SEUIL_ALERTE ? lecturesHautes + 1 : 0;
      if (lecturesHautes >= 3) {
        alerte = true;
        lecturesBasses = 0;
        dernierEtat = maintenant;
        Serial.println("MQ2:ALERT");
      }
    } else {
      lecturesBasses = valeur <= SEUIL_RETOUR ? lecturesBasses + 1 : 0;
      if (lecturesBasses >= 3) {
        alerte = false;
        lecturesHautes = 0;
        dernierEtat = maintenant;
        Serial.println("MQ2:CLEAR");
      }
    }
  }
  if (maintenant - dernierEtat >= ETAT_MS) {
    dernierEtat = maintenant;
    Serial.println(!chaud ? "MQ2:WARMUP" : (alerte ? "MQ2:ALERT" : "MQ2:CLEAR"));
    Serial.print("MQ2:VALUE:");
    Serial.print(analogRead(CAPTEUR));
    Serial.print(":");
    Serial.println(SEUIL_ALERTE);
  }
}
