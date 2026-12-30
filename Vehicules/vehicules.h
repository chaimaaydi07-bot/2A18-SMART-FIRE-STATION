#ifndef VEHICULES_H
#define VEHICULES_H
#include <QMainWindow>
#include <QString>
struct VehiculeRecord;
class CarteVehicules;
class QPushButton;
class QLineEdit;
class QComboBox;
class QDialog;
class QLabel;
class QTableWidget;
class vehicules : public QMainWindow {
    Q_OBJECT
public:
    vehicules(QWidget *parent = nullptr);
    void setUtilisateur(const QString &nomUtilisateur, const QString &role);
    void fermerSaisieArduino();

private:
    // Page principale
    void appliquerStyle();
    QWidget *creerEntete();
    QWidget *creerListeVehicules();
    QWidget *creerCarteLocalisation();
    void majLocalisationsCarte();
    CarteVehicules *carteLocalisation = nullptr;

    // Tableau et données
    bool chargerDepuisBase();
    bool sauvegarder(VehiculeRecord &vehicule, bool modification);
    void supprimerVehicule(const QString &id);
    void selectionnerVehicule(const QString &id);
    void rechercher();
    void trier();
    void ajouterLigne(const VehiculeRecord &vehicule);

    // Dialogues
    void afficherStatistiques();
    void afficherMaintenancePredictive();
    void ouvrirFormulaireVehicule(bool edition, int ligne = -1);
    void afficherDetailsVehicule(int ligne);
    void afficherMaintenances();

    // Clavier Arduino
    QPushButton *creerBoutonClavier();
    void recevoirToucheArduino(char touche);
    void creerSaisieArduino();
    void confirmerSaisieArduino(bool depart);
    QDialog *dialogueArduino = nullptr;
    QLineEdit *matriculeArduino = nullptr;
    QLabel *messageArduino = nullptr;
    bool matriculeArduinoTropLong = false;

    // Recherche, tri et tableau principal.
    QLabel *messageVide = nullptr;
    QLineEdit *champRecherche = nullptr;
    QComboBox *choixTri = nullptr;
    QComboBox *filtreType = nullptr;
    QTableWidget *tableauVehicules = nullptr;
};
#endif
