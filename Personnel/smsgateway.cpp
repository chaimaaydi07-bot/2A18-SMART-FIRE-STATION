#include "smsgateway.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrlQuery>

#ifndef DOSSIER_SOURCES
#define DOSSIER_SOURCES "."
#endif

// Cherche sms_config.ini à côté de l'exécutable, puis dans le dossier des sources
SmsGateway::SmsGateway(QObject *parent)
    : QObject(parent), m_reseau(new QNetworkAccessManager(this))
{
    const QStringList candidats = {
        QCoreApplication::applicationDirPath() + "/sms_config.ini",
        QString(DOSSIER_SOURCES) + "/sms_config.ini"
    };
    for (const QString &chemin : candidats) {
        if (!QFileInfo::exists(chemin)) continue;
        QSettings ini(chemin, QSettings::IniFormat);
        m_cheminConfig = QDir::toNativeSeparators(chemin);
        m_fournisseur  = ini.value("sms/fournisseur", m_fournisseur).toString().trimmed().toLower();
        m_cle          = ini.value("sms/cle").toString().trimmed();
        m_expediteur   = ini.value("sms/expediteur", m_expediteur).toString().trimmed().left(11);
        m_url          = ini.value("sms/url").toString().trimmed();
        m_appareil     = ini.value("sms/appareil").toString().trimmed();   // TextBee : Device ID
        m_rappelsReels = ini.value("sms/rappels_reels", false).toBool();
        break;
    }
}

QString SmsGateway::formatInternational(QString numero)
{
    numero.remove(' ').remove('-').remove('.');
    if (numero.startsWith("00"))  numero = "+" + numero.mid(2);
    if (!numero.startsWith("+"))  numero = "+216" + numero;     // numéro tunisien à 8 chiffres
    return numero;
}

QString SmsGateway::texteSmsSimple(const QString &texte)
{
    QString t = texte;
    // Signes typographiques -> équivalents simples
    t.replace(QChar(0x2014), "-").replace(QChar(0x2013), "-")          // — et –
        .replace(QChar(0x00AB), "\"").replace(QChar(0x00BB), "\"")        // « et »
        .replace(QChar(0x2019), "'").replace(QChar(0x2018), "'")          // ’ et ‘
        .replace(QChar(0x201C), "\"").replace(QChar(0x201D), "\"")        // “ et ”
        .replace(QChar(0x2026), "...").replace(QChar(0x00A0), " ")        // … et espace insécable
        .replace(QChar(0x0153), "oe").replace(QChar(0x0152), "OE");       // œ et Œ
    // Accents : é -> e, à -> a, ç -> c ... (décomposition puis suppression des accents)
    const QString decompose = t.normalized(QString::NormalizationForm_D);
    QString resultat;
    for (const QChar c : decompose)
        if (c.category() != QChar::Mark_NonSpacing && c.unicode() < 128)
            resultat += c;
    resultat = resultat.simplified();
    if (resultat.size() > 160)                    // un seul SMS
        resultat = resultat.left(157) + "...";
    return resultat;
}

void SmsGateway::envoyer(const QString &numero, const QString &texteOriginal)
{
    const QString texte = texteSmsSimple(texteOriginal);
    const QString destinataire = formatInternational(numero);
    if (!estConfigure()) {
        emit termine(false, destinataire, "clé API absente (sms_config.ini)");
        return;
    }

    QNetworkRequest requete;
    requete.setTransferTimeout(20000);
    QByteArray corps;

    if (m_fournisseur == "textbelt") {
        // Textbelt : formulaire phone / message / key
        requete.setUrl(QUrl(m_url.isEmpty() ? "https://textbelt.com/text" : m_url));
        requete.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
        QUrlQuery formulaire;
        formulaire.addQueryItem("phone",   destinataire);
        formulaire.addQueryItem("message", texte);
        formulaire.addQueryItem("key",     m_cle);
        corps = formulaire.toString(QUrl::FullyEncoded).toUtf8();
        corps.replace("+", "%2B");          // le « + » du numéro ne doit pas devenir un espace
    } else if (m_fournisseur == "textbee") {
        // TextBee : JSON {recipients, message, deviceId}, clé dans l'en-tête x-api-key
        requete.setUrl(QUrl(m_url.isEmpty() ? "https://api.textbee.dev/api/v1/gateway/send-sms" : m_url));
        requete.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        requete.setRawHeader("x-api-key", m_cle.toUtf8());
        QJsonObject json{
            {"recipients", QJsonArray{destinataire}},
            {"message",    texte}
        };
        if (!m_appareil.isEmpty())
            json.insert("deviceId", m_appareil);
        corps = QJsonDocument(json).toJson(QJsonDocument::Compact);
    } else {
        // Brevo : JSON {sender, recipient, content, type}, clé dans l'en-tête api-key
        requete.setUrl(QUrl(m_url.isEmpty() ? "https://api.brevo.com/v3/transactionalSMS/sms" : m_url));
        requete.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        requete.setRawHeader("accept", "application/json");
        requete.setRawHeader("api-key", m_cle.toUtf8());
        const QJsonObject json{
            {"sender",    m_expediteur},                  // 11 caractères maximum
            {"recipient", QString(destinataire).remove('+')},
            {"content",   texte},
            {"type",      "transactional"}
        };
        corps = QJsonDocument(json).toJson(QJsonDocument::Compact);
    }

    QNetworkReply *reponse = m_reseau->post(requete, corps);
    connect(reponse, &QNetworkReply::finished, this, [this, reponse, destinataire] {
        const QJsonObject json = QJsonDocument::fromJson(reponse->readAll()).object();
        const int code = reponse->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        bool ok;
        QString detail;
        if (m_fournisseur == "textbelt") {
            // {"success":true,"quotaRemaining":0} ou {"success":false,"error":"..."}
            ok = reponse->error() == QNetworkReply::NoError && json.value("success").toBool();
            detail = ok ? QString("SMS restants aujourd'hui : %1").arg(json.value("quotaRemaining").toInt())
                        : json.value("error").toString(reponse->errorString());
        } else if (m_fournisseur == "textbee") {
            // {"data":{"success":true,"message":"SMS added to queue for processing",...}}
            const QJsonObject data = json.value("data").toObject();
            ok = reponse->error() == QNetworkReply::NoError && data.value("success").toBool();
            detail = ok ? data.value("message").toString("SMS en file d'envoi")
                     : json.value("message").toVariant().toString().isEmpty()
                         ? reponse->errorString() : json.value("message").toVariant().toString();
        } else {
            // Brevo : 201 + {"messageId":..., "remainingCredits":...} ou {"code":"...","message":"..."}
            ok = reponse->error() == QNetworkReply::NoError && code >= 200 && code < 300;
            detail = ok ? QString("crédits restants : %1").arg(json.value("remainingCredits").toDouble())
                        : json.value("message").toString(reponse->errorString());
        }
        emit termine(ok, destinataire, detail);
        reponse->deleteLater();
    });
}