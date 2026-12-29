// ============================================================================
//  Partie Maram — moteur SG90 (porte d'entrée)
//
//  Branchement : orange (signal)->6   rouge (+)->5V   marron (-)->GND
//  Bibliothèque : Servo
//
//  Qt envoie "OUVRIR" quand le pointage est accepté (agent connu, pas en
//  congé) et "REFUS" sinon.
// ============================================================================
#include <Servo.h>
#include <Arduino.h>

#define PIN_MOTEUR       6
#define ANGLE_FERME      0
#define ANGLE_OUVERT    90
#define DUREE_OUVERTE 5000   // millisecondes

static Servo moteur;

// Déclarations des fonctions
void initPorte();
static void ouvrirPorte();
void traiterCommande(const String &cmd);

void initPorte() {
  moteur.attach(PIN_MOTEUR);
  moteur.write(ANGLE_FERME);   // porte fermée au démarrage
}

static void ouvrirPorte() {
  moteur.write(ANGLE_OUVERT);
  delay(DUREE_OUVERTE);        // laisser passer l'agent
  moteur.write(ANGLE_FERME);
}

void traiterCommande(const String &cmd) {
  if (cmd == "OUVRIR")
    ouvrirPorte();
  // "REFUS" : la porte reste fermée
}

void setup() {
  Serial.begin(9600);
  initPorte();
}

void loop() {
  if (Serial.available() > 0) {
    String commande = Serial.readStringUntil('\n');
    commande.trim();
    traiterCommande(commande);
  }
}
