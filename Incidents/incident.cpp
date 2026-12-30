#include "incident.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QRegularExpression>
#include <utility>

Incident::Incident()
{
}

QString Incident::getId() const
{
    return id;
}

void Incident::setId(const QString & valeur)
{
    id = valeur;
}

QString Incident::getCode() const
{
    return code;
}

void Incident::setCode(const QString & valeur)
{
    code = valeur;
}

QString Incident::getType() const
{
    return type;
}

void Incident::setType(const QString & valeur)
{
    type = valeur;
}

QDateTime Incident::getDate() const
{
    return date;
}

void Incident::setDate(const QDateTime & valeur)
{
    date = valeur;
}

QString Incident::getAddress() const
{
    return address;
}

void Incident::setAddress(const QString & valeur)
{
    address = valeur;
}

QString Incident::getGravity() const
{
    return gravity;
}

void Incident::setGravity(const QString & valeur)
{
    gravity = valeur;
}

int Incident::getVictims() const
{
    return victims;
}

void Incident::setVictims(int valeur)
{
    victims = valeur;
}

QString Incident::getDescription() const
{
    return description;
}

void Incident::setDescription(const QString & valeur)
{
    description = valeur;
}

QString Incident::getStatus() const
{
    return status;
}

void Incident::setStatus(const QString & valeur)
{
    status = valeur;
}

bool Incident::getArchived() const
{
    return archived;
}

void Incident::setArchived(bool valeur)
{
    archived = valeur;
}

// Exécuter une écriture avec une requête préparée.
bool Incident::executer(const QString &sql,
                        const QVariantList &valeurs,
                        QString &erreur,
                        bool verifierExistence)
{
    erreur.clear();

    // Réutiliser la connexion ouverte par le Singleton.
    QSqlDatabase db = QSqlDatabase::database(
        QSqlDatabase::defaultConnection, false);

    if (!db.isValid() || !db.isOpen()) {
        erreur = "La connexion Oracle est fermée.";
        return false;
    }

    if (!db.transaction()) {
        erreur = db.lastError().text();
        return false;
    }

    QSqlQuery query(db);

    if (!query.prepare(sql)) {
        erreur = query.lastError().text();
        query.finish();
        db.rollback();
        return false;
    }

    for (const QVariant &valeur : valeurs) {
        query.addBindValue(valeur);
    }

    if (!query.exec()) {
        erreur = query.lastError().text();
        if (erreur.contains("ORA-00001") &&
            erreur.contains("UQ_INCIDENT_CODE", Qt::CaseInsensitive)) {
            erreur = "Ce code est déjà utilisé par un autre incident (y compris archivé).";
        }
        query.finish();
        db.rollback();
        return false;
    }

    const qint64 lignes = query.numRowsAffected();
    query.finish();

    if (verifierExistence && lignes == 0) {
        erreur = "Incident introuvable ou déjà archivé. "
                 "Actualisez la liste.";
        db.rollback();
        return false;
    }

    if (!db.commit()) {
        erreur = db.lastError().text();
        db.rollback();
        return false;
    }

    return true;
}


QString Incident::motifAdresse()
{
    return QStringLiteral("[\\p{L}\\p{M}\\p{N} ,.'’/()-]*");
}

bool Incident::adresseValide(const QString &saisie)
{
    static const QRegularExpression motif(QRegularExpression::anchoredPattern(motifAdresse()));
    const QString adresse = saisie.trimmed();
    int lettres = 0;
    for (const QChar caractere : adresse) {
        if (caractere.isLetter()) ++lettres;
    }
    return lettres >= 3 && adresse.toUtf8().size() <= 150 && motif.match(adresse).hasMatch();
}

// Même contrôle pour toute écriture, y compris hors du formulaire.
static bool validerSaisieIncident(const Incident &incident, QString &erreur)
{
    if (!Incident::adresseValide(incident.getAddress())) {
        erreur = "Adresse invalide : au moins 3 lettres et 150 octets maximum.";
        return false;
    }
    if (!QRegularExpression("^INC-[0-9]{4}-[0-9]{3}$")
             .match(incident.getCode().trimmed()).hasMatch()) {
        erreur = "Code obligatoire au format INC-2026-001.";
        return false;
    }
    return true;
}

// CREATE : ajouter un incident.
bool Incident::ajouter(QString &erreur) const
{
    if (!validerSaisieIncident(*this, erreur)) return false;
    const QString sql =
        "INSERT INTO INCIDENT "
        "(id_incident, type, date_heure, adresse, "
        "niveau_gravite, nb_victimes, description, statut, code) "
        "VALUES (?, ?, "
        "TO_DATE(?, 'YYYY-MM-DD HH24:MI:SS'), "
        "?, ?, ?, ?, ?, ?)";

    const QVariantList valeurs {
        id,
        type,
        date.toString("yyyy-MM-dd HH:mm:ss"),
        address,
        gravity,
        victims,
        description,
        status,
        code.trimmed()
    };

    return executer(sql, valeurs, erreur);
}

// READ : lire les incidents depuis Oracle.
bool Incident::afficher(std::vector<Incident> &liste,
                        QString &erreur)
{
    erreur.clear();

    QSqlDatabase db = QSqlDatabase::database(
        QSqlDatabase::defaultConnection, false);

    if (!db.isValid() || !db.isOpen()) {
        erreur = "La connexion Oracle est fermée.";
        return false;
    }

    QSqlQuery query(db);
    query.setForwardOnly(true);

    const QString sql =
        "SELECT id_incident, type, "
        "TO_CHAR(date_heure, 'YYYY-MM-DD HH24:MI:SS'), "
        "adresse, niveau_gravite, nb_victimes, "
        "description, statut, code "
        "FROM INCIDENT "
        "ORDER BY date_heure DESC, id_incident";

    if (!query.prepare(sql)) {
        erreur = query.lastError().text();
        return false;
    }

    if (!query.exec()) {
        erreur = query.lastError().text();
        return false;
    }

    std::vector<Incident> resultat;

    while (query.next()) {
        Incident incident;

        incident.id = query.value(0).toString();
        incident.type = query.value(1).toString();

        incident.date = QDateTime::fromString(
            query.value(2).toString(),
            "yyyy-MM-dd HH:mm:ss");

        incident.address = query.value(3).toString();
        incident.gravity = query.value(4).toString();
        incident.victims = query.value(5).toInt();
        incident.description = query.value(6).toString();
        incident.status = query.value(7).toString();
        incident.code = query.value(8).toString();
        incident.archived = incident.status == "Archivé";

        resultat.push_back(incident);
    }

    if (query.lastError().isValid()) {
        erreur = query.lastError().text();
        return false;
    }

    liste = std::move(resultat);
    return true;
}

// UPDATE : modifier un incident.
bool Incident::modifier(QString &erreur) const
{
    if (!validerSaisieIncident(*this, erreur)) return false;
    const QString sql =
        "UPDATE INCIDENT SET "
        "type = ?, "
        "date_heure = TO_DATE(?, 'YYYY-MM-DD HH24:MI:SS'), "
        "adresse = ?, "
        "niveau_gravite = ?, "
        "nb_victimes = ?, "
        "description = ?, "
        "statut = ?, code = ? "
        "WHERE id_incident = ? "
        "AND statut <> 'Archivé'";

    const QVariantList valeurs {
        type,
        date.toString("yyyy-MM-dd HH:mm:ss"),
        address,
        gravity,
        victims,
        description,
        status,
        code.trimmed(),
        id
    };

    return executer(sql, valeurs, erreur, true);
}

// DELETE : supprimer un incident.
bool Incident::supprimer(const QString &id,
                         QString &erreur)
{
    const QString sql =
        "DELETE FROM INCIDENT WHERE id_incident = ?";

    return executer(sql, QVariantList {id}, erreur, true);
}

// Archiver sans supprimer la ligne.
bool Incident::archiver(const QString &id,
                        QString &erreur)
{
    const QString sql =
        "UPDATE INCIDENT SET statut = 'Archivé' "
        "WHERE id_incident = ? "
        "AND statut <> 'Archivé'";

    return executer(sql, QVariantList {id}, erreur, true);
}

// Restaurer la ligne existante sans changer son code ni son identifiant.
bool Incident::restaurer(const QString &id, const QString &statut,
                         QString &erreur)
{
    if (statut != "Signalé" && statut != "En cours" && statut != "Terminé") {
        erreur = "Statut de restauration invalide.";
        return false;
    }

    return executer(
        "UPDATE INCIDENT SET statut = ? WHERE id_incident = ? AND statut = 'Archivé'",
        QVariantList {statut, id}, erreur, true);
}
