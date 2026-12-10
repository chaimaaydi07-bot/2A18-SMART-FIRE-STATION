// ============================================================================
//  Partie Chaima (module Personnel) — lecteur RFID RC522
//  Rôle : lire le badge de l'agent et envoyer son numéro à Qt.
// ============================================================================
#ifndef LECTEUR_RFID_H
#define LECTEUR_RFID_H

void initLecteur();     // à appeler dans setup()
void verifierBadge();   // à appeler dans loop() : envoie "BADGE:<numéro>"

#endif
