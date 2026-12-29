# Detection fumee / gaz MQ-2

## Materiel
Arduino Uno : sortie analogique AO du module vers A0, VCC vers 5V et GND vers GND. Verifier les etiquettes du module et de la carte avant de brancher. Les numeros de rangees de la breadboard ne sont pas des broches Arduino.

## Utilisation
Le sketch Arduino/DetectionFumeeGaz/DetectionFumeeGaz.ino a ete charge sur l'Uno connecte a COM3. Il utilise 9600 bauds. Dans Qt Creator, ouvrir CMakeLists.txt avec le kit Qt 6.7.3 MinGW 64-bit et compiler. Se connecter a l'application puis ouvrir Formations. Si un seul port est disponible, la connexion est automatique. Sinon choisir le port de l'Uno et cliquer sur Connecter. Fermer le moniteur serie Arduino pour liberer le port.

La fenetre affiche Smoke / gas detected uniquement si le seuil est depasse pendant trois mesures consecutives. Une nouvelle alerte devient possible apres trois mesures sous le seuil de retour. Le prechauffage logiciel de 30 secondes est indicatif. Les seuils 400 et 350 sont des valeurs de demonstration a calibrer selon le module et l'environnement.

## Verification
Ne pas approcher de briquet, flamme ou gaz inflammable du capteur. Un MQ-2 ne permet pas d'identifier un gaz precis et ce montage n'est pas un detecteur de securite certifie. Le test logique sans materiel est dans tests/mq2_logic_test.cpp. Un essai physique de detection doit suivre les consignes du fabricant et du laboratoire avec un dispositif adapte.

Les scripts Oracle sont dans BaseDeDonnees. La base existante a ete mise a jour. Ne pas relancer les scripts de creation et de donnees sur une base deja peuplee. Les anciens scenarios Arduino restent dans leurs dossiers.


Diagnostic sur COM3 : les mesures observees etaient comprises entre 21 et 24 / 1023. Verifier les broches VCC (5V), GND et AO vers A0 hors tension. Une valeur faible ne confirme pas le bon fonctionnement. Le seuil de 400 reste un seuil de demonstration, a valider avec une procedure de test adaptee.
La fenetre d alerte apparait uniquement apres reception de MQ2:ALERT sur le port serie.

Tester l'alerte verifie un aller-retour USB avec Arduino. Le message de test est une simulation de l affichage, sans validation de fumee. Le bouton est desactive sans identification du sketch et le test expire sans reponse.
