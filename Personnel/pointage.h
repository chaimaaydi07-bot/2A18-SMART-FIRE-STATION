#pragma once

#include <QAbstractItemView>
#include <QComboBox>
#include <QDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTableWidget>
#include <QVariant>
#include <QVBoxLayout>

namespace pointage {

inline void afficher(QWidget *parent)
{
    const QSqlDatabase db = QSqlDatabase::database();
    if (!db.isOpen()) {
        QMessageBox::warning(parent, "Pointage", "La connexion Oracle est fermée.");
        return;
    }

    QSqlQuery agents(db);
    if (!agents.exec("SELECT id_agent, prenom, nom FROM AGENT ORDER BY nom, prenom, id_agent")) {
        QMessageBox::warning(parent, "Pointage", agents.lastError().text());
        return;
    }

    QDialog dialog(parent);
    dialog.setWindowTitle("Pointage des agents");
    dialog.resize(640, 430);
    auto *layout = new QVBoxLayout(&dialog);
    auto *note = new QLabel("Mode simulation : les passages sont enregistrés dans Oracle. "
                            "La porte est simulée.");
    note->setWordWrap(true);
    layout->addWidget(note);

    auto *form = new QFormLayout;
    auto *agent = new QComboBox;
    agent->addItem("Sélectionner un agent");
    while (agents.next()) {
        agent->addItem(QString("%1 %2 (ID %3)")
                           .arg(agents.value(1).toString(), agents.value(2).toString(),
                                agents.value(0).toString()), agents.value(0));
    }
    agents.finish();
    auto *sens = new QComboBox;
    sens->addItem("Entrée", "ENTREE");
    sens->addItem("Sortie", "SORTIE");
    form->addRow("Agent de test", agent);
    form->addRow("Passage", sens);
    layout->addLayout(form);

    auto *etat = new QLabel("Porte simulée : fermée.");
    layout->addWidget(etat);
    auto *ouvrir = new QPushButton("Ouvrir et enregistrer");
    auto *fermer = new QPushButton("Fermer la porte");
    ouvrir->setEnabled(false);
    fermer->setEnabled(false);
    layout->addWidget(ouvrir);
    layout->addWidget(fermer);
    layout->addWidget(new QLabel("Historique Oracle de l’agent sélectionné"));

    auto *historique = new QTableWidget(0, 2);
    historique->setHorizontalHeaderLabels({"Passage", "Date et heure"});
    historique->setEditTriggers(QAbstractItemView::NoEditTriggers);
    historique->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    layout->addWidget(historique);

    auto chargerHistorique = [&]() -> bool {
        historique->setRowCount(0);
        if (!agent->currentData().isValid())
            return true;

        QSqlQuery query(db);
        if (!query.prepare("SELECT sens, TO_CHAR(heure_passage, 'DD/MM/YYYY HH24:MI:SS') FROM ("
                           "SELECT id_agent, id_pointage, 'ENTREE' sens, heure_entree heure_passage FROM POINTAGE "
                           "UNION ALL SELECT id_agent, id_pointage, 'SORTIE' sens, heure_sortie heure_passage "
                           "FROM POINTAGE WHERE heure_sortie IS NOT NULL) "
                           "WHERE id_agent = :id ORDER BY heure_passage DESC, id_pointage DESC")) {
            QMessageBox::warning(&dialog, "Historique du pointage",
                "Vérifiez que le script 13_pointage_agent.sql a été exécuté dans ce schéma Oracle.\n"
                + query.lastError().text());
            return false;
        }
        query.bindValue(":id", agent->currentData());
        if (!query.exec()) {
            QMessageBox::warning(&dialog, "Historique du pointage", query.lastError().text());
            return false;
        }

        while (query.next()) {
            const int row = historique->rowCount();
            historique->insertRow(row);
            historique->setItem(row, 0, new QTableWidgetItem(
                query.value(0).toString() == "ENTREE" ? "Entrée" : "Sortie"));
            historique->setItem(row, 1, new QTableWidgetItem(query.value(1).toString()));
        }
        return true;
    };

    QObject::connect(agent, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, [&](int) {
        ouvrir->setEnabled(agent->currentData().isValid() && chargerHistorique());
        if (!agent->currentData().isValid())
            historique->setRowCount(0);
    });
    QObject::connect(ouvrir, &QPushButton::clicked, &dialog, [&] {
        const QVariant id = agent->currentData();
        if (!id.isValid() || fermer->isEnabled())
            return;

        QSqlQuery query(db);
        const bool entree = sens->currentData().toString() == "ENTREE";
        QSqlQuery ouvert(db);
        if (!ouvert.prepare("SELECT id_pointage FROM POINTAGE WHERE id_agent = :id AND heure_sortie IS NULL")) {
            QMessageBox::warning(&dialog, "Pointage", ouvert.lastError().text());
            return;
        }
        ouvert.bindValue(":id", id);
        if (!ouvert.exec()) {
            QMessageBox::warning(&dialog, "Pointage", ouvert.lastError().text());
            return;
        }
        const bool existe = ouvert.next();
        const QVariant idOuvert = existe ? ouvert.value(0) : QVariant();
        ouvert.finish();
        if (entree && existe) {
            QMessageBox::warning(&dialog, "Pointage", "Une entree est deja ouverte pour cet agent.");
            return;
        }
        if (!entree && !existe) {
            QMessageBox::warning(&dialog, "Pointage", "Aucune entree ouverte pour cet agent.");
            return;
        }
        if (!query.prepare(entree
                ? "INSERT INTO POINTAGE (id_agent, heure_entree) VALUES (:id, SYSDATE)"
                : "UPDATE POINTAGE SET heure_sortie = SYSDATE WHERE id_pointage = :id AND heure_sortie IS NULL")) {
            QMessageBox::warning(&dialog, "Pointage", query.lastError().text());
            return;
        }
        query.bindValue(":id", entree ? id : idOuvert);
        if (!query.exec()) {
            QMessageBox::warning(&dialog, "Pointage non enregistre", query.lastError().text());
            return;
        }

        etat->setText(QString("Porte simulée : ouverte. %1 enregistrée pour %2.")
                          .arg(sens->currentText(), agent->currentText()));
        ouvrir->setEnabled(false);
        fermer->setEnabled(true);
        agent->setEnabled(false);
        sens->setEnabled(false);
        chargerHistorique();
    });
    QObject::connect(fermer, &QPushButton::clicked, &dialog, [&] {
        etat->setText("Porte simulée : fermée.");
        fermer->setEnabled(false);
        agent->setEnabled(true);
        sens->setEnabled(true);
        ouvrir->setEnabled(agent->currentData().isValid());
    });

    auto *quitter = new QPushButton("Quitter le pointage");
    layout->addWidget(quitter);
    QObject::connect(quitter, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

} // namespace pointage
