#ifndef INCIDENT_ARDUINO_DISPATCH_H
#define INCIDENT_ARDUINO_DISPATCH_H

#include "arduino.h"
#include <QLabel>
#include <QQueue>
#include <QTimer>

// Protocole de l'Uno LCD : nombre|adresse suivi du LF ajouté par Arduino::write_to_arduino.
class IncidentArduinoDispatch
{
public:
    explicit IncidentArduinoDispatch(Arduino &port) : port(port)
    {
        demarrage.setSingleShot(true);
        QObject::connect(&demarrage, &QTimer::timeout, &demarrage, [this] { transmettre(); });
        confirmation.setSingleShot(true);
        QObject::connect(&confirmation, &QTimer::timeout, &confirmation, [this] {
            confirmationsAttendues = 0;
            indiquer("LCD Arduino : alerte transmise, confirmation OK non reçue.");
        });
    }

    void afficherDans(QLabel *label) { statut = label; }

    void portOuvert()
    {
        demarrage.start(2000);
        indiquer("LCD Arduino : démarrage de la carte.");
    }

    void portFerme()
    {
        const bool alerteEnCours = !trames.isEmpty() || confirmationsAttendues > 0;
        demarrage.stop();
        confirmation.stop();
        trames.clear();
        confirmationsAttendues = 0;
        indiquer(alerteEnCours ? "LCD Arduino : port fermé avant confirmation." : QString());
    }

    void envoyer(const QString &adresse, int agents)
    {
        if (!port.getserial()->isOpen()) {
            indiquer("Incident enregistré. Alerte LCD non envoyée : Arduino déconnecté.");
            return;
        }
        const QByteArray message = trame(adresse, agents);
        if (message.isEmpty()) {
            indiquer("Incident enregistré. Indiquez le nombre d’agents pour l’alerte LCD.");
            return;
        }
        trames.enqueue(message);
        if (demarrage.isActive())
            indiquer("LCD Arduino : alerte en attente du démarrage de la carte.");
        else
            transmettre();
    }

    bool traiterReponse(const QByteArray &message)
    {
        if (message != "OK")
            return false;
        if (confirmationsAttendues > 0 && --confirmationsAttendues == 0) {
            confirmation.stop();
            indiquer("LCD Arduino : affichage de l’incident confirmé.");
        }
        return true;
    }

    static QByteArray trame(const QString &adresse, int agents)
    {
        if (agents < 1 || agents > 9999)
            return {};

        QByteArray lieu;
        for (const QChar caractere : adresse.simplified().normalized(QString::NormalizationForm_D)) {
            if (caractere.isMark())
                continue;
            const auto valeur = caractere.unicode();
            lieu.append(valeur >= 32 && valeur <= 126 ? static_cast<char>(valeur) : '?');
            if (lieu.size() == 150)
                break;
        }
        if (lieu.isEmpty())
            return {};
        return QByteArray::number(agents) + '|' + lieu;
    }

private:
    void indiquer(const QString &message)
    {
        statut->setText(message);
        statut->setVisible(!message.isEmpty());
    }

    void transmettre()
    {
        while (!trames.isEmpty()) {
            const QByteArray message = trames.dequeue();
            if (!port.write_to_arduino(message)) {
                trames.clear();
                indiquer("Incident enregistré. Échec de l’envoi au LCD Arduino : "
                         + port.getserial()->errorString());
                return;
            }
            ++confirmationsAttendues;
            confirmation.start(3000);
        }
        if (confirmationsAttendues > 0)
            indiquer("LCD Arduino : alerte transmise, confirmation en attente.");
        else if (port.getserial()->isOpen())
            indiquer("LCD Arduino prêt.");
    }

    Arduino &port;
    QLabel *statut = nullptr;
    QTimer demarrage;
    QTimer confirmation;
    QQueue<QByteArray> trames;
    int confirmationsAttendues = 0;
};

#endif
