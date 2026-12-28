#include "agent.h"
#include <QSqlError>
#include <QObject>

Agent::Agent(QString id, QString nom, QString prenom, QString poste, QString grade,
             QString specialite, QString telephone, QString cin, QString disponibilite,
             QString certification, QDate dateObtention, QDate dateEcheance,
             QString motDePasse)
{
    this->id = id;
    this->nom = nom;
    this->prenom = prenom;
    this->poste = poste;
    this->grade = grade;
    this->specialite = specialite;
    this->telephone = telephone;
    this->cin = cin;
    this->disponibilite = disponibilite;
    this->certification = certification;
    this->dateObtention = dateObtention;
    this->dateEcheance = dateEcheance;
    this->motDePasse = motDePasse;
}

// Les dates sont envoyées sous forme de texte puis converties par Oracle (TO_DATE).
// Une date vide devient NULL dans la base.
static QString texteDate(const QDate &d)
{
    return d.isValid() ? d.toString("yyyy-MM-dd") : QString();
}

// ======================================================= Étape 1 : AFFICHER
QSqlQueryModel *Agent::afficher()
{
    QSqlQueryModel *model = new QSqlQueryModel();

    // Le nombre d'interventions de chaque agent vient de la table INTERVENTION
    // (association avec le module Incidents) : il sert aux statistiques.
    model->setQuery("SELECT a.id_agent, a.nom, a.prenom, a.poste, a.grade, a.specialite, "
                    "a.telephone, a.disponibilite, a.certification, "
                    "TO_CHAR(a.date_obtention, 'YYYY-MM-DD'), "
                    "TO_CHAR(a.date_echeance, 'YYYY-MM-DD'), a.mot_de_passe, "
                    "(SELECT COUNT(*) FROM INTERVENTION i WHERE i.id_agent = a.id_agent), "
                    "a.cin, a.badge, "
                    "TO_CHAR(a.derniere_entree, 'YYYY-MM-DD HH24:MI:SS'), "
                    "TO_CHAR(a.derniere_sortie, 'YYYY-MM-DD HH24:MI:SS') "
                    "FROM AGENT a ORDER BY a.id_agent");
    while (model->canFetchMore())       // charger toutes les lignes
        model->fetchMore();

    model->setHeaderData(0, Qt::Horizontal, QObject::tr("ID"));
    model->setHeaderData(1, Qt::Horizontal, QObject::tr("Nom"));
    model->setHeaderData(2, Qt::Horizontal, QObject::tr("Prénom"));
    model->setHeaderData(3, Qt::Horizontal, QObject::tr("Poste"));
    model->setHeaderData(4, Qt::Horizontal, QObject::tr("Grade"));
    model->setHeaderData(5, Qt::Horizontal, QObject::tr("Spécialité"));
    model->setHeaderData(6, Qt::Horizontal, QObject::tr("Téléphone"));
    model->setHeaderData(7, Qt::Horizontal, QObject::tr("Disponibilité"));
    model->setHeaderData(8, Qt::Horizontal, QObject::tr("Certification"));
    model->setHeaderData(9, Qt::Horizontal, QObject::tr("Date d'obtention"));
    model->setHeaderData(10, Qt::Horizontal, QObject::tr("Date d'échéance"));
    model->setHeaderData(11, Qt::Horizontal, QObject::tr("Mot de passe"));
    model->setHeaderData(12, Qt::Horizontal, QObject::tr("Interventions"));
    model->setHeaderData(13, Qt::Horizontal, QObject::tr("CIN"));
    model->setHeaderData(14, Qt::Horizontal, QObject::tr("Carte RFID"));
    model->setHeaderData(15, Qt::Horizontal, QObject::tr("Dernière entrée"));
    model->setHeaderData(16, Qt::Horizontal, QObject::tr("Dernière sortie"));

    erreur = model->lastError().isValid() ? model->lastError().text() : QString();
    return model;
}

// ======================================================= Étape 2 : AJOUTER
bool Agent::ajouter()
{
    QSqlQuery query;

    // prepare() prend la requête en paramètre pour la préparer à l'exécution.
    // id_agent n'est pas dans la requête : il est donné par la base
    // (séquence seq_agent_id + trigger trg_agent_id = auto-incrément).
    query.prepare("INSERT INTO AGENT (nom, prenom, poste, grade, specialite, "
                  "telephone, cin, disponibilite, certification, date_obtention, date_echeance, "
                  "mot_de_passe, badge) "
                  "VALUES (:nom, :prenom, :poste, :grade, :specialite, :telephone, :cin, "
                  ":disponibilite, :certification, TO_DATE(:obtention, 'YYYY-MM-DD'), "
                  "TO_DATE(:echeance, 'YYYY-MM-DD'), :motDePasse, :badge)");

    // Création des variables liées (protection contre l'injection SQL)
    query.bindValue(":nom", nom);
    query.bindValue(":prenom", prenom);
    query.bindValue(":poste", poste);
    query.bindValue(":grade", grade);
    query.bindValue(":specialite", specialite);
    query.bindValue(":telephone", telephone);
    query.bindValue(":cin", cin);
    query.bindValue(":disponibilite", disponibilite);
    query.bindValue(":certification", certification);
    query.bindValue(":obtention", texteDate(dateObtention));
    query.bindValue(":echeance", texteDate(dateEcheance));
    query.bindValue(":motDePasse", motDePasse);
    query.bindValue(":badge", badge);          // vide = NULL (pas de carte)

    // exec() envoie la requête pour l'exécuter.
    const bool ok = query.exec();
    erreur = ok ? QString() : query.lastError().text();
    return ok;
}

// Contrôle de saisie : vrai si un autre agent a déjà ce numéro
// (saufId = l'agent en cours de modification, vide pour un ajout).
bool Agent::telephoneExiste(QString telephone, QString saufId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM AGENT WHERE telephone = :telephone "
                  "AND id_agent <> :id");
    query.bindValue(":telephone", telephone);
    query.bindValue(":id", saufId.isEmpty() ? 0 : saufId.toInt());
    return query.exec() && query.next() && query.value(0).toInt() > 0;
}

// Contrôle de saisie : vrai si un autre agent a déjà ce CIN
bool Agent::cinExiste(QString cin, QString saufId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM AGENT WHERE cin = :cin "
                  "AND id_agent <> :id");
    query.bindValue(":cin", cin);
    query.bindValue(":id", saufId.isEmpty() ? 0 : saufId.toInt());
    return query.exec() && query.next() && query.value(0).toInt() > 0;
}

// Contrôle de cohérence : vrai si un autre agent occupe déjà ce poste
// (utilisé pour le Chef de caserne, qui doit être unique).
bool Agent::posteExiste(QString poste, QString saufId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM AGENT WHERE poste = :poste "
                  "AND id_agent <> :id");
    query.bindValue(":poste", poste);
    query.bindValue(":id", saufId.isEmpty() ? 0 : saufId.toInt());
    return query.exec() && query.next() && query.value(0).toInt() > 0;
}

// Contrôle de saisie : vrai si la carte est déjà affectée à un autre agent
bool Agent::badgeExiste(QString badge, QString saufId)
{
    QSqlQuery query;
    query.prepare("SELECT COUNT(*) FROM AGENT WHERE badge = :badge "
                  "AND id_agent <> :id");
    query.bindValue(":badge", badge);
    query.bindValue(":id", saufId.isEmpty() ? 0 : saufId.toInt());
    return query.exec() && query.next() && query.value(0).toInt() > 0;
}

// ======================================================= Étape 3 : MODIFIER
bool Agent::modifier()
{
    QSqlQuery query;
    query.prepare("UPDATE AGENT SET nom = :nom, prenom = :prenom, poste = :poste, "
                  "grade = :grade, specialite = :specialite, telephone = :telephone, "
                  "cin = :cin, disponibilite = :disponibilite, certification = :certification, "
                  "date_obtention = TO_DATE(:obtention, 'YYYY-MM-DD'), "
                  "date_echeance = TO_DATE(:echeance, 'YYYY-MM-DD'), "
                  "mot_de_passe = :motDePasse, badge = :badge "
                  "WHERE id_agent = :id");
    query.bindValue(":nom", nom);
    query.bindValue(":prenom", prenom);
    query.bindValue(":poste", poste);
    query.bindValue(":grade", grade);
    query.bindValue(":specialite", specialite);
    query.bindValue(":telephone", telephone);
    query.bindValue(":cin", cin);
    query.bindValue(":disponibilite", disponibilite);
    query.bindValue(":certification", certification);
    query.bindValue(":obtention", texteDate(dateObtention));
    query.bindValue(":echeance", texteDate(dateEcheance));
    query.bindValue(":motDePasse", motDePasse);
    query.bindValue(":badge", badge);          // carte affectée (vide = aucune)
    query.bindValue(":id", id.toInt());

    const bool ok = query.exec() && query.numRowsAffected() > 0;
    erreur = ok ? QString() : query.lastError().text();
    return ok;
}

// Mot de passe oublié (code reçu par SMS sur la page de connexion)
bool Agent::modifierMotDePasse(QString id, QString motDePasse)
{
    QSqlQuery query;
    query.prepare("UPDATE AGENT SET mot_de_passe = :motDePasse WHERE id_agent = :id");
    query.bindValue(":motDePasse", motDePasse);
    query.bindValue(":id", id.toInt());
    const bool ok = query.exec();
    erreur = ok ? QString() : query.lastError().text();
    return ok;
}

// ======================================================= Étape 4 : SUPPRIMER
bool Agent::supprimer(QString id)
{
    QSqlQuery query;
    query.prepare("DELETE FROM AGENT WHERE id_agent = :id");
    query.bindValue(":id", id.toInt());

    const bool ok = query.exec() && query.numRowsAffected() > 0;
    erreur = ok ? QString() : query.lastError().text();
    return ok;
}
// ============================================================================
//  Scénario Arduino : contrôle d'entrée du personnel par carte RFID
// ============================================================================
// Cherche dans AGENT l'agent dont la carte RFID (colonne badge) a été lue par
// l'Arduino. Remplit l'objet (id, nom, prénom, poste, disponibilité).
bool Agent::chargerParBadge(QString badge)
{
    QSqlQuery query;
    // present = 1 si l'agent est entré et pas encore sorti
    query.prepare("SELECT id_agent, nom, prenom, poste, disponibilite, "
                  "CASE WHEN derniere_entree IS NOT NULL AND derniere_sortie IS NULL "
                  "THEN 1 ELSE 0 END "
                  "FROM AGENT WHERE badge = :badge");
    query.bindValue(":badge", badge.trimmed().toUpper());

    if (!query.exec()) {
        erreur = query.lastError().text();
        return false;
    }
    if (!query.next()) {            // aucune carte enregistrée avec ce numéro
        erreur.clear();
        return false;
    }
    id            = query.value(0).toString();
    nom           = query.value(1).toString();
    prenom        = query.value(2).toString();
    poste         = query.value(3).toString();
    disponibilite = query.value(4).toString();
    present       = query.value(5).toInt() == 1;
    erreur.clear();
    return true;
}

// Met à jour la disponibilité d'un agent (ex. « En repos » -> « Disponible » à son arrivée)
bool Agent::changerDisponibilite(QString id, QString disponibilite)
{
    QSqlQuery query;
    query.prepare("UPDATE AGENT SET disponibilite = :dispo WHERE id_agent = :id");
    query.bindValue(":dispo", disponibilite);
    query.bindValue(":id", id.toInt());

    const bool ok = query.exec() && query.numRowsAffected() > 0;
    erreur = ok ? QString() : query.lastError().text();
    return ok;
}

// ============================================================================
//  Départ en intervention
// ============================================================================
// Quand un agent passe « En intervention », on l'affecte à l'incident le plus
// récent auquel il n'est pas encore affecté (table d'association INTERVENTION).
// Sa charge de travail (statistiques) augmente donc de 1.
bool Agent::enregistrerIntervention(QString id)
{
    QSqlQuery query;
    query.prepare("INSERT INTO INTERVENTION (id_agent, id_incident) "
                  "SELECT :id, id_incident FROM ("
                  "  SELECT i.id_incident FROM INCIDENT i "
                  "  WHERE NOT EXISTS (SELECT 1 FROM INTERVENTION x "
                  "                    WHERE x.id_agent = :id2 AND x.id_incident = i.id_incident) "
                  "  ORDER BY i.date_heure DESC) "
                  "WHERE ROWNUM = 1");
    query.bindValue(":id",  id.toInt());
    query.bindValue(":id2", id.toInt());

    const bool ok = query.exec();
    erreur = ok ? QString() : query.lastError().text();
    return ok;     // aucun incident disponible : 0 ligne insérée, ce n'est pas une erreur
}

// ============================================================================
//  Pointage : on garde seulement le DERNIER passage de l'agent (table AGENT)
// ============================================================================
// Entrée : heure actuelle dans derniere_entree, et la sortie précédente est vidée
// (derniere_sortie vide = l'agent est dans la caserne)
bool Agent::enregistrerEntree(QString id)
{
    QSqlQuery query;
    query.prepare("UPDATE AGENT SET derniere_entree = SYSDATE, derniere_sortie = NULL "
                  "WHERE id_agent = :id");
    query.bindValue(":id", id.toInt());
    const bool ok = query.exec() && query.numRowsAffected() > 0;
    erreur = ok ? QString() : query.lastError().text();
    return ok;
}

// Sortie : heure actuelle dans derniere_sortie
bool Agent::enregistrerSortie(QString id)
{
    QSqlQuery query;
    query.prepare("UPDATE AGENT SET derniere_sortie = SYSDATE WHERE id_agent = :id");
    query.bindValue(":id", id.toInt());
    const bool ok = query.exec() && query.numRowsAffected() > 0;
    erreur = ok ? QString() : query.lastError().text();
    return ok;
}