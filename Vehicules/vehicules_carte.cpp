#include "vehicules.h"
#include "vehicules_utils.h"
#include "vehiculerepository.h"
#include "cartevehicules.h"
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace VehiculesDetail;

QWidget *vehicules::creerCarteLocalisation()
{
    auto *card = creerCarte();
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->addWidget(creerTitreCarte("Localisation des véhicules — Tunisie"));
    auto *tools = new QHBoxLayout;
    auto *reference = new QLineEdit;
    reference->setObjectName("mapVehicleReference");
    reference->setPlaceholderText("Matricule du véhicule (ex. 111TU2222)");
    reference->setMaxLength(20);
    auto *show = new QPushButton("Afficher le véhicule");
    show->setObjectName("secondaryButton");
    auto *save = new QPushButton("Enregistrer la position");
    save->setObjectName("primaryButton");
    save->setEnabled(false);
    tools->addWidget(reference, 1); tools->addWidget(show); tools->addWidget(save);
    layout->addLayout(tools);
    auto *status = new QLabel("Cliquez sur la carte pour choisir une position.");
    status->setObjectName("mapVehicleStatus");
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    layout->addWidget(status);
    auto *map = new CarteVehicules;
    carteLocalisation = map;
    map->setObjectName("vehicleMap");
    layout->addWidget(map);
    auto *navigation = new QHBoxLayout;
    auto *plus = new QPushButton("Zoom +");
    auto *minus = new QPushButton("Zoom −");
    auto *reset = new QPushButton("Vue Tunisie");
    auto *all = new QPushButton("Tous les véhicules");
    auto *retry = new QPushButton("Réessayer le chargement");
    for (auto *button : {plus, minus, reset, all, retry}) {
        button->setObjectName("statsButton"); navigation->addWidget(button);
    }
    navigation->addStretch();
    auto *credit = new QLabel("© <a href='https://www.openstreetmap.org/copyright'>OpenStreetMap</a> contributors");
    credit->setOpenExternalLinks(true);
    navigation->addWidget(credit);
    layout->addLayout(navigation);
    connect(plus, &QPushButton::clicked, map, [map] { map->zoomer(1); });
    connect(minus, &QPushButton::clicked, map, [map] { map->zoomer(-1); });
    connect(reset, &QPushButton::clicked, map, [map] { map->tunisie(); });
    connect(all, &QPushButton::clicked, map, [map] { map->afficherTous(); });
    connect(retry, &QPushButton::clicked, map, [map] { map->reessayer(); });

    auto majPositionChoisie = [map, reference, status, save] {
        const QVariant choix = map->property("pendingPosition");
        const bool referenceSaisie = !reference->text().trimmed().isEmpty();
        save->setEnabled(choix.isValid() && referenceSaisie);
        if (!choix.isValid()) {
            status->setText("Cliquez sur la carte pour choisir une position.");
            return;
        }
        const QPointF point = choix.toPointF();
        status->setText("Position choisie : " + texteCoordonnees(point.x(), point.y())
            + (referenceSaisie ? " — Cliquez sur Enregistrer la position." : " — Saisissez le matricule du véhicule."));
    };
    auto afficherVehicule = [this, reference, status, map, majPositionChoisie](int ligne) {
        if (!ligneVehiculeComplete(tableauVehicules, ligne)) return;
        const QString id = tableauVehicules->item(ligne, ColId)->text();
        const QString plate = tableauVehicules->item(ligne, ColMatricule)->text();
        const QString location = tableauVehicules->item(ligne, ColLocalisation)->text();
        const QSignalBlocker bloqueReference(reference);
        reference->setText(plate);
        map->setProperty("selectedId", id);
        selectionnerVehicule(id);
        majPositionChoisie();
        if (map->property("pendingPosition").isValid()) {
            map->update();
            return;
        }
        double latitude = 0, longitude = 0;
        if (CarteVehicules::lireCoordonnees(location, latitude, longitude)) {
            map->afficherPosition(latitude, longitude);
            map->effacerPosition();
        } else map->tunisie();
        status->setText(plate + " — Localisation actuelle : "
                        + (location.isEmpty() ? "non renseignée" : location) + ". Cliquez sur la carte pour la modifier.");
    };
    auto trouverVehicule = [this, reference, status] {
        const QString value = reference->text().trimmed();
        int found = -1;
        for (int r = 0; r < tableauVehicules->rowCount(); ++r) {
            if (!ligneVehiculeComplete(tableauVehicules, r)) continue;
            const QString matricule = tableauVehicules->item(r, ColMatricule)->text();
            if (value.isEmpty() || matricule.compare(value, Qt::CaseInsensitive) != 0) continue;
            if (found >= 0) {
                status->setText("Plusieurs véhicules ont ce matricule.");
                return -1;
            }
            found = r;
        }
        if (found < 0) status->setText("Véhicule introuvable. Vérifiez son matricule.");
        return found;
    };
    auto select = [trouverVehicule, afficherVehicule] {
        afficherVehicule(trouverVehicule());
    };
    connect(show, &QPushButton::clicked, this, select);
    connect(reference, &QLineEdit::returnPressed, this, select);
    connect(tableauVehicules, &QTableWidget::cellClicked, this, afficherVehicule);
    connect(reference, &QLineEdit::textChanged, map, [map, majPositionChoisie] {
        map->setProperty("selectedId", QString());
        map->update();
        majPositionChoisie();
    });
    map->positionChoisie = [map, majPositionChoisie](double latitude, double longitude) {
        map->setProperty("pendingPosition", QPointF(latitude, longitude));
        majPositionChoisie();
    };
    connect(save, &QPushButton::clicked, this, [this, map, status, trouverVehicule, majPositionChoisie] {
        const QVariant choix = map->property("pendingPosition");
        if (!choix.isValid()) return;
        const int ligne = trouverVehicule();
        if (ligne < 0) return;
        const QString id = tableauVehicules->item(ligne, ColId)->text();
        const QString matricule = tableauVehicules->item(ligne, ColMatricule)->text();
        const QPointF point = choix.toPointF();
        QString error;
        if (!VehiculeRepository::localiser(id, point.x(), point.y(), error)) {
            status->setText("Position non enregistrée dans Oracle. " + error);
            return;
        }
        const QString position = texteCoordonnees(point.x(), point.y());
        tableauVehicules->item(ligne, ColLocalisation)->setText(position);
        rechercher();
        selectionnerVehicule(id);
        map->setProperty("selectedId", id);
        map->setProperty("pendingPosition", QVariant());
        majLocalisationsCarte();
        map->effacerPosition();
        majPositionChoisie();
        status->setText(matricule + " — Position enregistrée dans Oracle : " + position);
    });
    return card;
}

void vehicules::majLocalisationsCarte()
{
    if (!carteLocalisation) return;
    QVector<CarteVehicules::PositionVehicule> positions;
    // Include the full fleet, independently of search and type filters.
    for (int r = 0; r < tableauVehicules->rowCount(); ++r) {
        if (!ligneVehiculeComplete(tableauVehicules, r)) continue;
        double latitude = 0, longitude = 0;
        const bool surCarte = CarteVehicules::lireCoordonnees(
            tableauVehicules->item(r, ColLocalisation)->text(), latitude, longitude);
        auto *indicateur = tableauVehicules->item(r, ColIcone);
        indicateur->setData(Qt::UserRole, surCarte);
        const QString description = surCarte ? "Véhicule affiché sur la carte"
                                             : "Absent de la carte — coordonnées manquantes ou invalides";
        indicateur->setToolTip(description);
        indicateur->setData(Qt::AccessibleTextRole, description);
        if (!surCarte) continue;
        positions.append({tableauVehicules->item(r, ColId)->text(),
                          tableauVehicules->item(r, ColMatricule)->text(), latitude, longitude});
    }
    carteLocalisation->definirVehicules(positions);
    if (!carteLocalisation->property("fleetLoaded").toBool()) {
        carteLocalisation->afficherTous();
        carteLocalisation->setProperty("fleetLoaded", true);
    }
}
