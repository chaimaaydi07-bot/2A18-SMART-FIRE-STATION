#ifndef SMSGATEWAY_H
#define SMSGATEWAY_H

#include <QObject>
#include <QString>

class QNetworkAccessManager;

// ============================================================================
//  Classe SmsGateway : envoi RÉEL de SMS depuis l'application (API avec clé)
//
//  L'application envoie une requête HTTPS à un service SMS avec une clé API,
//  et le service envoie le SMS au numéro de l'agent (pris dans la table AGENT).
//  Services possibles (choisis dans sms_config.ini, clé « fournisseur ») :
//    - brevo    : POST https://api.brevo.com/v3/transactionalSMS/sms
//                 en-tête api-key, JSON {sender, recipient, content, type}
//    - textbelt : POST https://textbelt.com/text  (phone, message, key)
//    - textbee  : POST https://api.textbee.dev/api/v1/gateway/send-sms
//                 en-tête x-api-key, JSON {recipients, message, deviceId}
//                 (le SMS part d'un téléphone Android avec l'application TextBee)
//
//  La clé API est lue dans sms_config.ini, qui n'est JAMAIS poussé sur GitHub.
// ============================================================================
class SmsGateway : public QObject
{
    Q_OBJECT
public:
    explicit SmsGateway(QObject *parent = nullptr);

    bool    estConfigure() const   { return !m_cle.isEmpty(); }
    bool    rappelsReels() const   { return m_rappelsReels; }   // SMS automatiques aussi envoyés ?
    QString cheminConfig() const   { return m_cheminConfig; }

    // Envoie un SMS réel (asynchrone) : le résultat arrive par le signal termine()
    void envoyer(const QString &numero, const QString &texte);

    // Met un numéro tunisien au format international : "22 555 010" -> "+21622555010"
    static QString formatInternational(QString numero);

    // Texte compatible avec tous les réseaux : sans accents ni signes spéciaux,
    // 160 caractères au maximum (un seul SMS). Ex. "échéance — « RH »" -> "echeance - \"RH\""
    static QString texteSmsSimple(const QString &texte);

signals:
    void termine(bool ok, const QString &numero, const QString &detail);

private:
    QNetworkAccessManager *m_reseau;
    QString m_fournisseur = "brevo";
    QString m_url;
    QString m_cle, m_expediteur = "SmartFire", m_appareil, m_cheminConfig;
    bool    m_rappelsReels = false;
};

#endif // SMSGATEWAY_H