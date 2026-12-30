#include "vehicules.h"
#include "vehicules_utils.h"
#include "vehiculerepository.h"
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QInputDialog>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

using namespace VehiculesDetail;

QPushButton *vehicules::creerBoutonClavier()
{
    auto *bouton = new QPushButton("Clavier Arduino : désactivé");
    bouton->setObjectName("statsButton");
    bouton->setMinimumHeight(40);
    bouton->setCursor(Qt::PointingHandCursor);
    bouton->setToolTip("Choisir le port USB du clavier. * insère TU, C corrige, D efface, # recherche sur la carte.");
    auto *port = new QSerialPort(bouton);
    port->setBaudRate(QSerialPort::Baud9600);

    auto deconnecter = [this, port, bouton] {
        if (port->isOpen()) port->close();
        fermerSaisieArduino();
        bouton->setText("Clavier Arduino : désactivé");
    };
    connect(bouton, &QPushButton::clicked, this, [this, port, bouton, deconnecter] {
        if (port->isOpen()) {
            deconnecter();
            return;
        }
        QStringList ports;
        for (const auto &info : QSerialPortInfo::availablePorts())
            ports << info.portName();
        if (ports.isEmpty()) {
            toast(this, "Aucun port série détecté. Branchez le clavier Arduino.", "#b51c2a");
            return;
        }
        const QString nom = QInputDialog::getItem(this, "Clavier Arduino", "Port du clavier", ports, 0, false);
        if (nom.isEmpty()) return;
        port->setPortName(nom);
        if (!port->open(QIODevice::ReadOnly)) {
            toast(this, nom + " — " + port->errorString(), "#b51c2a");
            return;
        }
        bouton->setText("Clavier Arduino : " + nom);
    });
    connect(port, &QSerialPort::errorOccurred, this, [this, port, deconnecter](QSerialPort::SerialPortError erreur) {
        if (!port->isOpen() || (erreur != QSerialPort::ResourceError && erreur != QSerialPort::ReadError)) return;
        deconnecter();
        toast(this, "Clavier Arduino déconnecté", "#b51c2a");
    });
    connect(port, &QSerialPort::readyRead, this, [this, port] {
        while (port->canReadLine()) {
            const QByteArray ligne = port->readLine().trimmed();
            if (ligne.size() == 5 && ligne.startsWith("KEY|"))
                recevoirToucheArduino(ligne.at(4));
        }
    });
    return bouton;
}

void vehicules::creerSaisieArduino()
{
    dialogueArduino = new QDialog(this);
    dialogueArduino->setWindowTitle("État du véhicule");
    dialogueArduino->setMinimumWidth(390);
    auto *layout = new QVBoxLayout(dialogueArduino);
    auto *aide = new QLabel("* insère TU, C corrige, D efface le matricule.\nA : En mission     B : Disponible");
    layout->addWidget(aide);

    matriculeArduino = new QLineEdit;
    matriculeArduino->setAccessibleName("Matricule");
    matriculeArduino->setPlaceholderText("123TU456");
    matriculeArduino->setReadOnly(true);
    matriculeArduino->setAlignment(Qt::AlignCenter);
    layout->addWidget(matriculeArduino);

    messageArduino = new QLabel;
    messageArduino->setTextFormat(Qt::PlainText);
    messageArduino->setWordWrap(true);
    layout->addWidget(messageArduino);

    auto *boutons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    boutons->button(QDialogButtonBox::Cancel)->setText("Annuler");
    layout->addWidget(boutons);
    connect(boutons, &QDialogButtonBox::rejected, dialogueArduino, &QDialog::reject);
}

void vehicules::recevoirToucheArduino(char touche)
{
    if (!isVisible())
        return;
    const bool chiffre = touche >= '0' && touche <= '9';
    const QString texte = touche == '*' ? QStringLiteral("TU") : QString(QChar::fromLatin1(touche));

    // Le champ actif reçoit les touches sans déclencher de changement d’état.
    auto *champ = qobject_cast<QLineEdit *>(QApplication::focusWidget());
    QWidget *modal = QApplication::activeModalWidget();
    const bool formulaire = modal && modal->parentWidget() == this && champ
        && champ->window() == modal && champ->objectName() == "vehicleMatricule";
    const bool carte = champ && isAncestorOf(champ) && champ->objectName() == "mapVehicleReference";
    if (formulaire || (!modal && (champ == champRecherche || carte))) {
        if (touche == 'D') champ->clear();
        else if (touche == 'C') champ->backspace();
        else if (touche == '#' && carte) emit champ->returnPressed();
        else if (chiffre || touche == '*') champ->insert(texte);
        return;
    }

    if (modal && modal != dialogueArduino) return;
    if (!dialogueArduino || !dialogueArduino->isVisible()) {
        if (!chiffre && touche != 'D') return;
        if (!dialogueArduino) creerSaisieArduino();
        matriculeArduino->clear();
        messageArduino->clear();
        matriculeArduinoTropLong = false;
        dialogueArduino->open();
    }
    if (touche == 'D') {
        matriculeArduino->clear();
        messageArduino->clear();
        matriculeArduinoTropLong = false;
        return;
    }
    if (matriculeArduinoTropLong) return;
    if (touche == 'C') {
        matriculeArduino->setText(matriculeArduino->text().chopped(1));
        messageArduino->clear();
        return;
    }
    if (touche == 'A' || touche == 'B') {
        confirmerSaisieArduino(touche == 'A');
        return;
    }
    if (!chiffre && touche != '*') return;
    const QString saisie = matriculeArduino->text() + texte;
    if (saisie.size() > 20) {
        matriculeArduinoTropLong = true;
        messageArduino->setText("Matricule trop long. Appuyez sur D pour recommencer.");
        return;
    }
    matriculeArduino->setText(saisie);
    messageArduino->clear();
}

void vehicules::fermerSaisieArduino()
{
    if (dialogueArduino && dialogueArduino->isVisible())
        dialogueArduino->reject();
}

void vehicules::confirmerSaisieArduino(bool depart)
{
    const QString matricule = matriculeArduino->text();
    QString erreur;
    const bool succes = depart
        ? VehiculeRepository::confirmerDepartParMatricule(matricule, erreur)
        : VehiculeRepository::terminerMissionParMatricule(matricule, erreur);
    if (!succes) {
        messageArduino->setText(erreur);
        return;
    }

    dialogueArduino->accept();
    if (chargerDepuisBase())
        toast(this, matricule + (depart ? " — Véhicule en mission" : " — Véhicule disponible"));
}
