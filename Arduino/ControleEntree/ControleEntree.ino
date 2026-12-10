// ============================================================================
//  Smart Fire Station — Scénario « Contrôle d'entrée du personnel »
//  Fichier COMMUN (intégration) : il appelle la partie de chacune.
//
//    lecteur_rfid.h / .cpp -> partie Chaima (entrée : badge RFID -> Qt)
//    porte.h / .cpp        -> partie Maram  (sortie : Qt -> moteur)
//
//  Échanges avec Qt (9600 bauds, une ligne par message) :
//    Arduino -> Qt : "BADGE:<numéro>"
//    Qt -> Arduino : "OUVRIR" ou "REFUS"
// ============================================================================
#include "lecteur_rfid.h"   // Chaima
#include "porte.h"          // Maram

void setup() {
  Serial.begin(9600);
  initLecteur();            // Chaima
  initPorte();              // Maram
}

void loop() {
  verifierBadge();          // Chaima : envoie "BADGE:..." si une carte passe

  if (Serial.available() > 0) {
    String commande = Serial.readStringUntil('\n');
    commande.trim();
    traiterCommande(commande);   // Maram : "OUVRIR" -> ouvre la porte
  }
}
