#include "vehicules.h"
#include "vehicules_utils.h"
#include "vehiculerepository.h"
#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QStyle>
#include <QTableWidget>
#include <QTextEdit>
#include <QVBoxLayout>

using namespace VehiculesDetail;

static void marquerErreur(QWidget *w, bool err)
{
    w->setProperty("erreur", err);
    w->style()->unpolish(w);
    w->style()->polish(w);
    w->update();

    if (err) {   // petite secousse du champ
        if (!w->property("pos0").isValid())
            w->setProperty("pos0", w->pos());
        QPoint p0 = w->property("pos0").toPoint();
        QPropertyAnimation *a = new QPropertyAnimation(w, "pos", w);
        a->setDuration(320);
        a->setKeyValueAt(0.0, p0);
        a->setKeyValueAt(0.2, p0 + QPoint(-8, 0));
        a->setKeyValueAt(0.4, p0 + QPoint(8, 0));
        a->setKeyValueAt(0.6, p0 + QPoint(-5, 0));
        a->setKeyValueAt(0.8, p0 + QPoint(5, 0));
        a->setKeyValueAt(1.0, p0);
        a->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

void vehicules::ouvrirFormulaireVehicule(bool edition, int ligne)
{
    if (edition && ligne < 0)
        ligne = tableauVehicules->currentRow();
    if (edition && ligne < 0) {
        toast(this, "Sélectionnez un véhicule à modifier", "#ef6c00");
        return;
    }

    QDialog dlg(this);
    dlg.setWindowTitle(edition ? "Modifier le véhicule" : "Nouveau véhicule");
    dlg.resize(760, 740);
    dlg.setStyleSheet(
        "QDialog{background:#f4f2ef;}"
        "QLabel#dialogTitle{font-size:22px;font-weight:800;color:#981a27;}"
        "QLabel#fieldLabel{color:#302934;font-weight:700;font-size:12px;}"
        "QFrame#formSection{background:white;border:1px solid #e4e0da;border-radius:10px;}"
        "QPushButton#dialogPrimary{background:#b51c2a;color:white;border:2px solid #8f1420;border-radius:8px;"
        "padding:9px 18px;font-weight:700;}"
        "QPushButton#dialogPrimary:hover{background:#cf2635;}"
        "QPushButton#dialogCancel{background:white;color:#981a27;border:2px solid #c94d59;border-radius:8px;"
        "padding:9px 18px;}"
        "QPushButton#dialogCancel:hover{background:#fff1f2;}"
        "QLineEdit,QComboBox,QSpinBox,QDateEdit,QTextEdit{background:#fbfbfc;border:2px solid #dfe2e7;"
        "border-radius:8px;padding:7px 10px;min-height:24px;}"
        "QLineEdit:focus,QComboBox:focus,QSpinBox:focus,QDateEdit:focus,QTextEdit:focus{border:2px solid #bd1e2c;background:white;}"
        "QLineEdit[erreur=\"true\"],QComboBox[erreur=\"true\"]{border:1px solid #b51c2a;background:#FFF5F5;}");

    QVBoxLayout *root = new QVBoxLayout(&dlg);
    root->setContentsMargins(20, 18, 20, 18);
    root->setSpacing(14);
    QLabel *title = new QLabel(edition ? "Modifier le véhicule" : "Nouveau véhicule");
    title->setObjectName("dialogTitle");
    root->addWidget(title);

    QFrame *section = new QFrame;
    section->setObjectName("formSection");
    QGridLayout *grid = new QGridLayout(section);
    grid->setContentsMargins(18, 16, 18, 16);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(10);

    auto field = [](const QString &label, QWidget *editor, QLabel *erreur = nullptr) {
        QWidget *box = new QWidget;
        QVBoxLayout *l = new QVBoxLayout(box);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(4);
        QLabel *lb = new QLabel(label);
        lb->setObjectName("fieldLabel");
        l->addWidget(lb);
        l->addWidget(editor);
        if (erreur)
            l->addWidget(erreur);
        return box;
    };

    QLineEdit *dlgMatricule = new QLineEdit;
    dlgMatricule->setObjectName("vehicleMatricule");
    dlgMatricule->setPlaceholderText("Ex : 123TU1234");
    dlgMatricule->setMaxLength(20);
    dlgMatricule->setToolTip("Des chiffres avant et après TU en majuscules (ex. : 123TU1234).");
    QComboBox *dlgType = new QComboBox;
    dlgType->addItem("Sélectionner un type");
    dlgType->addItems(typesVehicules);
    QLineEdit *dlgMarque = new QLineEdit;
    QLineEdit *dlgModele = new QLineEdit;
    dlgModele->setMaxLength(50);
    dlgMarque->setMaxLength(50);
    QSpinBox *dlgCarburant = new QSpinBox;
    dlgCarburant->setRange(0, 100);
    dlgCarburant->setSuffix(" %");
    dlgCarburant->setValue(80);
    QSpinBox *dlgSeuil = new QSpinBox;
    dlgSeuil->setRange(0, 100);
    dlgSeuil->setSuffix(" %");
    dlgSeuil->setValue(25);
    QComboBox *dlgEtat = new QComboBox;
    dlgEtat->addItems({"Disponible", "En mission", "En maintenance", "Hors service"});
    const QString id = edition ? tableauVehicules->item(ligne, ColId)->text() : QString();
    const QString localisationExistante = edition
        ? tableauVehicules->item(ligne, ColLocalisation)->text() : QString();
    QLineEdit *dlgKilometrage = new QLineEdit("0");
    dlgKilometrage->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{1,10}"), dlgKilometrage));
    QComboBox *dlgDisponibilite = new QComboBox;
    dlgDisponibilite->addItems({"Disponible", "Indisponible"});
    QDateEdit *dlgAchat = new QDateEdit(QDate::currentDate());
    QDateEdit *dlgDerniere = new QDateEdit(QDate::currentDate());
    QDateEdit *dlgProchaine = new QDateEdit(QDate::currentDate().addMonths(6));
    QTextEdit *dlgRemarques = new QTextEdit;
    dlgRemarques->setFixedHeight(76);
    const QDate dateVide(1900, 1, 1);
    for (auto *date : {dlgAchat, dlgDerniere, dlgProchaine}) {
        date->setCalendarPopup(true);
        date->setDisplayFormat(FMT);
        date->setDateRange(dateVide, QDate(2100, 12, 31));
        date->setKeyboardTracking(false);
        date->setToolTip("Format : jj/mm/aaaa ; année entre 1900 et 2100.");
        date->setSpecialValueText("Non renseignée");
    }
    if (edition) {
        auto valeur = [&](int col) { return tableauVehicules->item(ligne, col)->text(); };
        auto choisir = [](QComboBox *champ, const QString &texte) {
            if (champ->findText(texte) < 0) champ->addItem(texte);
            champ->setCurrentText(texte);
        };
        auto date = [&](int col) {
            const QDate d = QDate::fromString(valeur(col), FMT);
            return d.isValid() ? d : dateVide;
        };
        dlgMatricule->setText(valeur(ColMatricule));
        choisir(dlgType, valeur(ColType));
        choisir(dlgEtat, valeur(ColEtat));
        choisir(dlgDisponibilite, valeur(ColDisponibilite));
        dlgCarburant->setValue(valeur(ColCarburant).toInt());
        dlgSeuil->setValue(valeur(ColSeuilCarburant).toInt());
        dlgAchat->setDate(date(ColDateAchat));
        dlgDerniere->setDate(date(ColDernierEntretien));
        dlgProchaine->setDate(date(ColProchainEntretien));
        dlgKilometrage->setText(valeur(ColKilometrage));
        dlgMarque->setText(valeur(ColMarque));
        dlgModele->setText(valeur(ColModele));
        dlgRemarques->setPlainText(valeur(ColRemarques));
    }

    // Connecter apres le chargement pour conserver une prochaine date personnalisee.
    if (dlgDerniere->date() > dateVide && dlgProchaine->date() > dateVide)
        dlgProchaine->setMinimumDate(qMin(dlgDerniere->date().addDays(1), QDate(2100, 12, 31)));
    connect(dlgDerniere, &QDateEdit::dateChanged, &dlg, [=](const QDate &d) {
        if (d <= dateVide) {
            dlgProchaine->setMinimumDate(dateVide);
            dlgProchaine->setDate(dateVide);
            return;
        }
        dlgProchaine->setMinimumDate(qMin(d.addDays(1), QDate(2100, 12, 31)));
        dlgProchaine->setDate(d.addMonths(6));
    });
    dlgProchaine->setToolTip("Calculée à six mois après la dernière maintenance. Vous pouvez choisir une autre date après celle-ci.");

    auto creerErreur = []() {
        QLabel *label = new QLabel;
        label->setWordWrap(true);
        label->setStyleSheet("color: #c62828; font-size: 12px;");
        label->hide();
        return label;
    };
    QLabel *erreurMatricule = creerErreur();
    QLabel *erreurAchat = creerErreur();
    QLabel *erreurDerniere = creerErreur();
    QLabel *erreurProchaine = creerErreur();
    auto afficherErreur = [](QWidget *champ, QLabel *label, const QString &message) {
        label->setText(message);
        label->setVisible(!message.isEmpty());
        champ->setProperty("erreur", !message.isEmpty());
        champ->style()->unpolish(champ);
        champ->style()->polish(champ);
        champ->update();
    };
    connect(dlgMatricule, &QLineEdit::textEdited, &dlg, [=](const QString &texte) {
        afficherErreur(dlgMatricule, erreurMatricule, matriculeValide(texte.trimmed()) ? QString()
            : "Matricule invalide : chiffres + TU + chiffres (ex. : 123TU1234).");
    });

    // Lire le texte en cours de frappe, meme avant la validation de QDateEdit.
    auto verifierDates = [=]() {
        auto lireDate = [=](QDateEdit *champ, QLabel *label) {
            if (champ->text() == champ->specialValueText()) {
                afficherErreur(champ, label, QString());
                return QDate();
            }
            const QString texte = champ->text();
            const QDate date = QDate::fromString(texte, FMT);
            const bool valide = date.isValid() && date.toString(FMT) == texte
                                && date >= dateVide && date <= QDate(2100, 12, 31);
            afficherErreur(champ, label, valide ? QString()
                : "Date invalide : jj/mm/aaaa, jour 01–31, mois 01–12, année 1900–2100.");
            return valide ? date : QDate();
        };
        const QDate achat = lireDate(dlgAchat, erreurAchat);
        const QDate derniere = lireDate(dlgDerniere, erreurDerniere);
        const QDate prochaine = lireDate(dlgProchaine, erreurProchaine);
        if (achat.isValid() && derniere.isValid() && derniere <= achat)
            afficherErreur(dlgDerniere, erreurDerniere, "La dernière maintenance doit être après la date d'achat.");
        if (derniere.isValid() && prochaine.isValid() && prochaine <= derniere)
            afficherErreur(dlgProchaine, erreurProchaine, "La prochaine maintenance doit être après la dernière.");
    };
    const QVector<QPair<QDateEdit *, QLabel *>> champsDates = {
        {dlgAchat, erreurAchat}, {dlgDerniere, erreurDerniere}, {dlgProchaine, erreurProchaine}
    };
    for (const auto &champ : champsDates) {
        QDateEdit *date = champ.first;
        QLabel *label = champ.second;
        if (QLineEdit *saisie = date->findChild<QLineEdit *>()) {
            connect(saisie, &QLineEdit::textEdited, &dlg, [=](const QString &) { verifierDates(); });
            connect(saisie, &QLineEdit::inputRejected, &dlg, [=]() {
                afficherErreur(date, label, date == dlgProchaine
                    ? "Date refusée : jj/mm/aaaa (1900–2100), après la dernière maintenance."
                    : "Date refusée : jour valide, mois 01–12, année 1900–2100 (jj/mm/aaaa).");
            });
        }
        connect(date, &QDateEdit::dateChanged, &dlg, [=](const QDate &) { verifierDates(); });
        connect(date, &QDateEdit::editingFinished, &dlg, verifierDates);
    }

    grid->addWidget(field("Matricule *", dlgMatricule, erreurMatricule), 0, 0);
    grid->addWidget(field("Type *", dlgType), 0, 1);
    grid->addWidget(field("Marque", dlgMarque), 1, 0);
    grid->addWidget(field("Modèle", dlgModele), 1, 1);
    grid->addWidget(field("Carburant (%)", dlgCarburant), 2, 0);
    grid->addWidget(field("Carburant minimum (%)", dlgSeuil), 2, 1);
    grid->addWidget(field("État", dlgEtat), 3, 0);
    grid->addWidget(field("Date d'achat", dlgAchat, erreurAchat), 3, 1);
    grid->addWidget(field("Dernière date d'achat", dlgDerniere, erreurDerniere), 4, 0);
    grid->addWidget(field("Prochaine date d'achat", dlgProchaine, erreurProchaine), 4, 1);
    grid->addWidget(field("Remarques", dlgRemarques), 5, 0, 1, 2);
    grid->addWidget(field("Kilométrage (km)", dlgKilometrage), 6, 0);
    grid->addWidget(field("Disponibilité", dlgDisponibilite), 6, 1);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    root->addWidget(section, 1);

    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addStretch();
    QPushButton *cancel = new QPushButton("Annuler");
    cancel->setObjectName("dialogCancel");
    QPushButton *save = new QPushButton("Enregistrer");
    save->setObjectName("dialogPrimary");
    buttons->addWidget(cancel);
    buttons->addWidget(save);
    root->addLayout(buttons);

    connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(save, &QPushButton::clicked, &dlg, [&]() {
        bool okMatricule = matriculeValide(dlgMatricule->text().trimmed());
        bool okType = dlgType->currentIndex() != 0;
        marquerErreur(dlgMatricule, !okMatricule);
        marquerErreur(dlgType, !okType);
        if (!okMatricule) {
            toast(this, "Matricule invalide : utilisez le format 123TU1234 (chiffres avant et après TU)", "#c62828");
            dlgMatricule->setFocus();
            return;
        }
        if (!okType) {
            toast(this, "Le type est obligatoire", "#c62828");
            return;
        }
        const bool derniereInvalide = dlgAchat->date() > dateVide && dlgDerniere->date() > dateVide
                                      && dlgDerniere->date() <= dlgAchat->date();
        marquerErreur(dlgDerniere, derniereInvalide);
        if (derniereInvalide) {
            toast(this, "La dernière maintenance doit être après la date d'achat", "#c62828");
            dlgDerniere->setFocus();
            return;
        }
        if (dlgProchaine->date() > dateVide && dlgDerniere->date() > dateVide && dlgProchaine->date() <= dlgDerniere->date()) {
            toast(this, "La prochaine maintenance doit être après la dernière", "#c62828");
            return;
        }

        VehiculeRecord v;
        bool kmValide = false;
        v.kilometrage = dlgKilometrage->text().toLongLong(&kmValide);
        if (!kmValide || v.kilometrage < 0) {
            QMessageBox::critical(&dlg, "Enregistrement impossible", "Saisissez un kilométrage entier positif ou nul.");
            return;
        }
        if (edition) v.id = id;
        v.matricule = dlgMatricule->text().trimmed();
        v.type = dlgType->currentText();
        v.marque = dlgMarque->text();
        v.modele = dlgModele->text();
        v.carburant = dlgCarburant->value();
        v.seuil = dlgSeuil->value();
        v.etat = dlgEtat->currentText();
        v.localisation = localisationExistante;
        v.disponibilite = dlgDisponibilite->currentText();
        v.remarques = dlgRemarques->toPlainText();
        if (dlgAchat->date() > dateVide) v.achat = dlgAchat->date();
        if (dlgDerniere->date() > dateVide) v.entretien = dlgDerniere->date();
        if (dlgProchaine->date() > dateVide) v.prochainEntretien = dlgProchaine->date();

        if (sauvegarder(v, edition)) dlg.accept();
    });

    fondu(&dlg);
    dlg.exec();
}

void vehicules::afficherDetailsVehicule(int ligne)
{
    if (ligne < 0 || ligne >= tableauVehicules->rowCount())
        return;

    QDialog dlg(this);
    dlg.setWindowTitle("Détails du véhicule");
    dlg.resize(560, 520);
    dlg.setStyleSheet(
        "QDialog{background:#f4f2ef;}"
        "QFrame{background:white;border:1px solid #e4e0da;border-radius:10px;}"
        "QLabel#detailsTitle{font-size:22px;font-weight:700;color:#302934;}"
        "QLabel#detailsLine{font-size:13px;color:#302934;padding:3px 0;}"
        "QPushButton{background:#b51c2a;color:white;border:none;border-radius:8px;padding:8px 18px;font-weight:700;}");

    QVBoxLayout *root = new QVBoxLayout(&dlg);
    root->setContentsMargins(20, 18, 20, 18);
    QLabel *title = new QLabel(tableauVehicules->item(ligne, ColId)->text() + " - " + tableauVehicules->item(ligne, ColMatricule)->text());
    title->setObjectName("detailsTitle");
    root->addWidget(title);

    QFrame *box = new QFrame;
    QGridLayout *grid = new QGridLayout(box);
    grid->setContentsMargins(18, 16, 18, 16);
    grid->setHorizontalSpacing(20);
    grid->setVerticalSpacing(8);

    auto addLine = [&](int row, const QString &label, const QString &value) {
        QLabel *l = new QLabel("<b>" + label.toHtmlEscaped() + "</b>");
        l->setObjectName("detailsLine");
        QLabel *v = new QLabel(value.toHtmlEscaped());
        v->setObjectName("detailsLine");
        v->setWordWrap(true);
        grid->addWidget(l, row, 0);
        grid->addWidget(v, row, 1);
    };

    addLine(0, "Matricule", tableauVehicules->item(ligne, ColMatricule)->text());
    addLine(1, "Type", tableauVehicules->item(ligne, ColType)->text());
    addLine(2, "Marque", tableauVehicules->item(ligne, ColMarque)->text());
    addLine(3, "Modèle", tableauVehicules->item(ligne, ColModele)->text());
    addLine(4, "Carburant", tableauVehicules->item(ligne, ColCarburant)->text() + " %");
    addLine(5, "Carburant minimum", tableauVehicules->item(ligne, ColSeuilCarburant)->text() + " %");
    addLine(6, "État", tableauVehicules->item(ligne, ColEtat)->text());
    addLine(7, "Localisation", tableauVehicules->item(ligne, ColLocalisation)->text());
    addLine(8, "Date d'achat", tableauVehicules->item(ligne, ColDateAchat)->text());
    addLine(9, "Dernière maintenance", tableauVehicules->item(ligne, ColDernierEntretien)->text());
    addLine(10, "Prochaine maintenance", tableauVehicules->item(ligne, ColProchainEntretien)->text());
    addLine(11, "Remarques", tableauVehicules->item(ligne, ColRemarques)->text());
    addLine(12, "Kilométrage", tableauVehicules->item(ligne, ColKilometrage)->text() + " km");
    addLine(13, "Disponibilité", tableauVehicules->item(ligne, ColDisponibilite)->text());
    dlg.resize(560, 620);
    root->addWidget(box, 1);

    QPushButton *close = new QPushButton("Fermer");
    connect(close, &QPushButton::clicked, &dlg, &QDialog::accept);
    root->addWidget(close, 0, Qt::AlignRight);
    fondu(&dlg);
    dlg.exec();
}
