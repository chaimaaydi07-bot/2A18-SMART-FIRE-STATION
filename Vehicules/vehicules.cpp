// Controleur du module Vehicules : donnees, actions CRUD et calculs metier.
#include "vehicules.h"
#include "vehicules_utils.h"
#include "vehiculerepository.h"
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QTableWidget>
#include <QTableWidgetItem>

using namespace VehiculesDetail;

// =====================================================================
//  MÉTIER INNOVANT : maintenance prédictive
//  Score de santé d'un véhicule (0 - 100 %), calculé automatiquement :
//   - part du cycle de maintenance déjà écoulée (dernière -> prochaine)
//   - âge du véhicule
//   - état (en maintenance / hors service)
// =====================================================================
int VehiculesDetail::scoreSante(const QString &etat, const QDate &achat, const QDate &derniere, const QDate &prochaine)
{
    QDate today = QDate::currentDate();
    double score = 100.0;

    if (derniere.isValid() && prochaine.isValid() && prochaine > derniere) {
        double total  = derniere.daysTo(prochaine);
        double ecoule = derniere.daysTo(today);
        double ratio  = ecoule / total;
        if (ratio < 0) ratio = 0;
        if (ratio <= 1.0) score -= 40.0 * ratio;
        else              score -= 40.0 + qMin(30.0, (ratio - 1.0) * 60.0);
    }
    if (achat.isValid()) {
        double ans = achat.daysTo(today) / 365.0;
        if (ans > 0) score -= qMin(20.0, ans * 3.0);
    }
    if (etat == "En maintenance") score -= 15.0;
    if (etat == "Hors service")   score = qMin(score, 15.0);

    if (score < 0) score = 0;
    if (score > 100) score = 100;
    return int(score + 0.5);
}

QStringList VehiculesDetail::facteursSante(const QString &etat, const QDate &achat, const QDate &derniere, const QDate &prochaine)
{
    QDate today = QDate::currentDate();
    QStringList f;
    if (etat == "Hors service")   f << "véhicule hors service";
    if (etat == "En maintenance") f << "en cours de maintenance";
    if (prochaine.isValid()) {
        int d = int(today.daysTo(prochaine));
        if (d < 0)
            f << QString("maintenance en retard de %1 jour(s)").arg(-d);
        else if (derniere.isValid() && prochaine > derniere) {
            double ratio = double(derniere.daysTo(today)) / double(derniere.daysTo(prochaine));
            if (ratio >= 0.8)
                f << QString("maintenance dans %1 jour(s)").arg(d);
        }
    }
    if (achat.isValid()) {
        int ans = int(achat.daysTo(today) / 365);
        if (ans >= 3) f << QString("âge : %1 an(s)").arg(ans);
    }
    if (f.isEmpty()) f << "aucun facteur de risque";
    return f;
}

QString VehiculesDetail::recommandation(int score, const QDate &pm, QDate &suggeree)
{
    QDate today = QDate::currentDate();
    if (score < 40) { suggeree = today;              return "Intervention immédiate"; }
    if (score < 70) { suggeree = today.addDays(15);  return "Planifier sous 15 jours"; }
    suggeree = pm;
    return "Aucune action requise";
}

bool VehiculesDetail::ligneVehiculeComplete(QTableWidget *tableauVehicules, int row)
{
    if (!tableauVehicules || row < 0 || row >= tableauVehicules->rowCount()) return false;
    for (int col = 0; col < NombreColonnes; ++col)
        if (col != ColActions && !tableauVehicules->item(row, col)) return false;
    return true;
}

int VehiculesDetail::trouverLigneParId(QTableWidget *tableauVehicules, const QString &id)
{
    if (!tableauVehicules || id.isEmpty()) return -1;
    for (int r = 0; r < tableauVehicules->rowCount(); ++r)
        if (tableauVehicules->item(r, ColId) && tableauVehicules->item(r, ColId)->text() == id)
            return r;
    return -1;
}

bool vehicules::sauvegarder(VehiculeRecord &vehicule, bool modification)
{
    QString erreur;
    if (!VehiculeRepository::enregistrer(vehicule, modification, erreur)) {
        QMessageBox::critical(this, "Enregistrement impossible", erreur);
        return false;
    }

    if (chargerDepuisBase()) {
        selectionnerVehicule(vehicule.id);
    }

    toast(this, modification ? "Véhicule modifié dans la base de données"
                             : "Véhicule ajouté dans la base de données");
    return true;
}

void vehicules::supprimerVehicule(const QString &id)
{
    QString erreur;
    if (!VehiculeRepository::supprimer(id, erreur)) {
        QMessageBox::critical(this, "Suppression impossible", erreur);
        return;
    }
    chargerDepuisBase();
    toast(this, "Véhicule supprimé de la base de données", "#c62828");
}

void vehicules::setUtilisateur(const QString &, const QString &)
{
    chargerDepuisBase();
}

bool vehicules::chargerDepuisBase()
{
    QVector<VehiculeRecord> vehicules;
    QString erreur;

    if (!VehiculeRepository::charger(vehicules, erreur)) {
        QMessageBox::critical(this, "Chargement des véhicules", erreur);
        return false;
    }

    QString idSelectionne;
    int ligneSelectionnee = tableauVehicules->currentRow();
    if (ligneSelectionnee >= 0) {
        idSelectionne = tableauVehicules->item(ligneSelectionnee, ColId)->text();
    }

    // Suspendre le tri pendant l'ajout des lignes pour ne pas melanger leurs cellules.
    bool triActif = tableauVehicules->isSortingEnabled();
    tableauVehicules->setSortingEnabled(false);
    tableauVehicules->setRowCount(0);

    for (const VehiculeRecord &vehicule : vehicules) {
        ajouterLigne(vehicule);
    }

    tableauVehicules->setSortingEnabled(triActif);
    rechercher();
    selectionnerVehicule(idSelectionne);
    majLocalisationsCarte();
    return true;
}

void vehicules::selectionnerVehicule(const QString &id)
{
    int ligne = trouverLigneParId(tableauVehicules, id);
    if (ligne >= 0) {
        tableauVehicules->setCurrentCell(ligne, ColMatricule);
    }
}

void vehicules::rechercher()
{
    const QString texte = champRecherche->text();
    const QString typeRecherche = filtreType->currentIndex() > 0 ? filtreType->currentText() : QString();
    bool resultat = false;
    for (int ligne = 0; ligne < tableauVehicules->rowCount(); ligne++) {
        bool texteTrouve = false;
        for (int colonne = 0; colonne < tableauVehicules->columnCount(); colonne++) {
            QTableWidgetItem *cellule = tableauVehicules->item(ligne, colonne);
            if (cellule && cellule->text().contains(texte, Qt::CaseInsensitive)) {
                texteTrouve = true;
                break;
            }
        }

        QString typeVehicule = tableauVehicules->item(ligne, ColType)->text();
        bool typeCorrespond = typeRecherche.isEmpty() || typeVehicule == typeRecherche;
        bool afficherLigne = texteTrouve && typeCorrespond;
        tableauVehicules->setRowHidden(ligne, !afficherLigne);
        if (afficherLigne) resultat = true;
    }
    messageVide->setText(tableauVehicules->rowCount() == 0
        ? "📭\nAucun véhicule\nAjoutez-en un avec le formulaire"
        : "🔍\nAucun résultat\nEssayez une autre recherche");
    messageVide->setVisible(!resultat);
}

void vehicules::trier()
{
    if (choixTri->currentIndex() < 0) return;
    const int colonne = choixTri->currentData().toInt();
    tableauVehicules->sortItems(colonne, Qt::AscendingOrder);
    rechercher();
}
