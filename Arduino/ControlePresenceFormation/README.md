# Présence en formation par RFID

## Scénario

1. Dans Qt, ouvrir **Gestion des inscriptions** et connecter le lecteur série à 9600 bauds.
2. Sélectionner un participant inscrit et cliquer **Associer le badge sélectionné**; présenter sa carte une fois pour enregistrer son UID dans `AGENT.BADGE`.
3. Présenter ensuite le badge à l'entrée de la formation. Qt cherche l'agent dans Oracle, vérifie son inscription et enregistre `INSCRIRE.PRESENCE='Présent'`.
4. La LED verte indique une présence acceptée; la LED rouge indique un badge inconnu, une absence d'inscription ou une inscription en liste d'attente.

Le scénario passe par la base Oracle: le lecteur envoie seulement l'UID à Qt; l'application décide à partir des tables `AGENT` et `INSCRIPTION`, puis renvoie le résultat à la carte.

## Branchement Arduino Uno et RC522

Le RC522 fonctionne en **3,3 V**. Ne pas le connecter à la sortie 5 V.

| RC522 / composant | Arduino Uno |
|---|---:|
| SDA / SS | D10 |
| SCK | D13 |
| MOSI | D11 |
| MISO | D12 |
| RST | D9 |
| 3.3V | 3.3V |
| GND | GND |
| LED verte (avec résistance 220–330 Ω) | D5 |
| LED rouge (avec résistance 220–330 Ω) | D6 |

Pour respecter la consigne de matériel recyclable, réutiliser une carte Uno, un lecteur RC522 et des fils déjà disponibles au laboratoire; les deux LED et leurs résistances peuvent être récupérées d'une maquette antérieure. Aucun servo ni écran n'est nécessaire.

Installer la bibliothèque `MFRC522`, téléverser `ControlePresenceFormation.ino`, puis choisir dans Qt le port série utilisé par l'Arduino.

## Pré-requis Qt

Le projet utilise `Qt SerialPort` pour communiquer avec le lecteur. Le kit Qt 6.7.3 MinGW 64 bits présent sur le poste contient ce module. Pour compiler avec Qt 6.12, ajouter le composant **Qt Serial Port** à cette version via le Maintenance Tool, puis reconfigurer le projet CMake dans Qt Creator.

Le champ AGENT.BADGE est créé par BaseDeDonnees/12_badge_rfid_agent.sql. Vérifier le schéma existant avant toute migration. Si le port est occupé par le MQ-2, le déconnecter dans Qt avant de connecter le lecteur RFID.
