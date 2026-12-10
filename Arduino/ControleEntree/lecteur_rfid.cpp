// ============================================================================
//  Partie Chaima (module Personnel) — lecteur RFID RC522
//
//  Branchement (3,3 V !) :
//    SDA->10  SCK->13  MOSI->11  MISO->12  IRQ->rien  GND->GND  RST->9  3.3V->3.3V
//  Bibliothèque : MFRC522 (GithubCommunity)
//
//  Côté Qt, le numéro reçu est cherché dans AGENT.badge, puis l'heure
//  d'entrée ou de sortie est enregistrée dans la table POINTAGE.
// ============================================================================
#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>
#include "lecteur_rfid.h"

#define PIN_SS   10   // broche SDA du lecteur
#define PIN_RST   9   // broche RST du lecteur

static MFRC522 rfid(PIN_SS, PIN_RST);

void initLecteur() {
  SPI.begin();
  rfid.PCD_Init();

  // Vérification du branchement : le lecteur doit répondre avec sa version
  byte version = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  if (version == 0x00 || version == 0xFF)
    Serial.println("LECTEUR:ERREUR (verifier les fils et le 3.3V)");
  else
    Serial.println("LECTEUR:OK");
}

void verifierBadge() {
  // Pas de nouvelle carte devant le lecteur : on ne fait rien
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial())
    return;

  // Numéro de la carte (UID) en hexadécimal, ex. A1B2C3D4
  String badge = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) badge += "0";
    badge += String(rfid.uid.uidByte[i], HEX);
  }
  badge.toUpperCase();

  Serial.println("BADGE:" + badge);   // envoi à Qt

  rfid.PICC_HaltA();                  // fin de lecture de cette carte
  delay(1500);                        // évite de lire 2 fois la même carte
}
