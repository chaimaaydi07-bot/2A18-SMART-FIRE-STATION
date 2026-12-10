// ============================================================================
//  Partie Maram — moteur SG90 (porte d'entrée)
//  Rôle : ouvrir la porte quand Qt l'autorise.
// ============================================================================
#ifndef PORTE_H
#define PORTE_H

#include <Arduino.h>

void initPorte();                          // à appeler dans setup()
void traiterCommande(const String &cmd);   // commande reçue de Qt

#endif
