#ifndef VEHICULES_UTILS_H
#define VEHICULES_UTILS_H

// Declarations internes partagees entre le controleur et la vue Qt.
#include <QDate>
#include <QString>
#include <QStringList>
#include <cmath>
#include <limits>
class QFrame;
class QLabel;
class QWidget;
class QTableWidget;

namespace VehiculesDetail {
inline const QStringList typesVehicules = {
    "Incendie", "Ambulance", "Commandement", "Secours médical", "Intervention technique"
};
inline const QString FMT("dd/MM/yyyy");

inline bool coordonneesValides(double latitude, double longitude)
{
    return std::isfinite(latitude) && std::isfinite(longitude)
        && latitude >= 30.0 && latitude <= 37.6 && longitude >= 7.4 && longitude <= 11.7;
}

inline QString texteCoordonnees(double latitude, double longitude)
{
    constexpr int precision = std::numeric_limits<double>::max_digits10;
    return QString::number(latitude, 'g', precision) + ", " + QString::number(longitude, 'g', precision);
}

inline bool matriculeValide(const QString &m)
{
    const int pos = m.indexOf("TU");
    if (pos <= 0 || pos + 2 >= m.size())
        return false;

    for (int i = 0; i < m.size(); ++i) {
        if (i == pos || i == pos + 1)
            continue;
        if (m[i] < '0' || m[i] > '9')
            return false;
    }
    return true;
}

// Une seule definition des colonnes pour eviter les nombres comme item(ligne, 5).
// L'ordre correspond aux titres dans creerListeVehicules().
enum ColonneVehicule {
    ColIcone, ColMatricule, ColModele, ColType, ColCarburant, ColEtat,
    ColDernierEntretien, ColProchainEntretien, ColActions,
    // Données cachées utilisées par le formulaire et les actions.
    ColId, ColSeuilCarburant, ColLocalisation, ColDateAchat, ColMarque,
    ColRemarques, ColKilometrage, ColDisponibilite,
    NombreColonnes
};

// Calculs metier et identification des lignes : vehicules.cpp.
int scoreSante(const QString &etat, const QDate &achat, const QDate &derniere, const QDate &prochaine);
QStringList facteursSante(const QString &etat, const QDate &achat, const QDate &derniere, const QDate &prochaine);
QString recommandation(int score, const QDate &prochaine, QDate &suggeree);
bool ligneVehiculeComplete(QTableWidget *tableauVehicules, int row);
int trouverLigneParId(QTableWidget *tableauVehicules, const QString &id);

// Presentation : vehicules_view.cpp.
void ombre(QWidget *w);
void fondu(QWidget *w);
QFrame *creerCarte();
QLabel *creerTitreCarte(const QString &texte);
void toast(QWidget *parent, const QString &message, const QString &couleur = "#2e7d32");
void installerBadges(QTableWidget *table, int colonne);
void exporterFicheGarde(QWidget *parent);
}
#endif
