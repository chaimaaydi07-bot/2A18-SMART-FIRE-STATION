#include "agent.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>
// Maram : gestion des entrees et sorties
bool Agent::enregistrerPassage(const QString &carte)
{
    QSqlQuery q;
    if (!q.prepare(
            "UPDATE AGENT SET "
            "date_entree = CASE WHEN date_entree IS NOT NULL AND date_sortie IS NULL "
            "                   THEN date_entree ELSE SYSDATE END, "
            "date_sortie = CASE WHEN date_entree IS NOT NULL AND date_sortie IS NULL "
            "                   THEN SYSDATE ELSE NULL END "
            "WHERE id_agent = :id AND badge = :carte AND disponibilite <> :conge "
            "AND (date_entree IS NULL OR date_sortie IS NOT NULL OR date_entree <= SYSDATE)")) {
        erreur = q.lastError().text();
        return false;
    }
    q.bindValue(":id", id.toInt());
    q.bindValue(":carte", carte.trimmed().toUpper());
    q.bindValue(":conge", QString::fromUtf8("En congé"));
    if (!q.exec()) {
        erreur = q.lastError().text();
        return false;
    }
    if (q.numRowsAffected() != 1) {
        erreur = "Aucun passage confirmé pour cette carte.";
        return false;
    }
    erreur.clear();
    return true;
}
