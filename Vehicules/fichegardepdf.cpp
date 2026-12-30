#include "fichegardepdf.h"
#include "cartevehicules.h"
#include <QAbstractTextDocumentLayout>
#include <QLocale>
#include <QMap>
#include <QPainter>
#include <QPalette>
#include <QPdfWriter>
#include <QSaveFile>
#include <QTextDocument>
#include <algorithm>

namespace {
enum class Groupe { Bloque, Mission, Mobilisable };

struct LigneGarde {
    const VehiculeRecord *vehicule;
    Groupe groupe;
    QStringList actions;
};

LigneGarde evaluer(const VehiculeRecord &v, const QDate &date)
{
    QStringList actions;
    const bool enMission = v.etat == "En mission";
    const bool disponible = v.etat == "Disponible" && v.disponibilite == "Disponible";
    const bool carburantSuffisant = v.carburant > 0 && v.carburant >= v.seuil;
    const bool entretienEnRetard = v.prochainEntretien.isValid() && v.prochainEntretien < date;
    double latitude, longitude;
    const bool positionValide = CarteVehicules::lireCoordonnees(v.localisation, latitude, longitude);

    if (enMission) actions << "Suivre le retour de mission";
    else if (v.etat == "En maintenance") actions << "Vérifier la date de sortie d’atelier";
    else if (v.etat == "Hors service") actions << "Prévoir un véhicule de remplacement";
    else if (!disponible) actions << "Vérifier l’indisponibilité";
    if (!carburantSuffisant) actions << (enMission ? "Ravitailler au retour" : "Ravitailler");
    if (entretienEnRetard)
        actions << "Traiter l’entretien en retard depuis le " + v.prochainEntretien.toString(VehiculesDetail::FMT);
    else if (v.prochainEntretien.isValid() && date.daysTo(v.prochainEntretien) <= 7)
        actions << "Entretien prévu le " + v.prochainEntretien.toString(VehiculesDetail::FMT);
    else if (!v.prochainEntretien.isValid()) actions << "Renseigner l’échéance d’entretien";
    if (!positionValide) actions << (enMission ? "Renseigner la position au retour" : "Renseigner la position sur la carte");

    const bool mobilisable = disponible && carburantSuffisant && !entretienEnRetard && positionValide;
    return {&v, enMission ? Groupe::Mission : (mobilisable ? Groupe::Mobilisable : Groupe::Bloque), actions};
}

struct ContenuFiche {
    QString entete;
    QString tableau;
    QStringList lignes;
    QString releve;
};

ContenuFiche contenuFiche(const QVector<VehiculeRecord> &flotte, const QDateTime &dateExport)
{
    QVector<LigneGarde> lignes;
    QMap<QString, QPair<int, int>> parType;
    int mobilisables = 0;
    int enMission = 0;
    for (const VehiculeRecord &v : flotte) {
        const LigneGarde ligne = evaluer(v, dateExport.date());
        auto &compte = parType[v.type];
        ++compte.second;
        if (ligne.groupe == Groupe::Mobilisable) { ++mobilisables; ++compte.first; }
        if (ligne.groupe == Groupe::Mission) ++enMission;
        lignes.append(ligne);
    }
    std::stable_sort(lignes.begin(), lignes.end(), [](const LigneGarde &a, const LigneGarde &b) {
        if (a.groupe != b.groupe) return a.groupe < b.groupe;
        return a.vehicule->matricule < b.vehicule->matricule;
    });

    ContenuFiche contenu;
    contenu.entete = QStringLiteral(
        "<p style='margin:0 0 4px;color:#9e202e;font-size:9pt;font-weight:600'>SMART FIRE STATION | EXPLOITATION DU PARC</p>"
        "<h1 style='margin:0 0 4px;color:#24252b;font-size:22pt'>Fiche de prise de garde</h1>"
        "<p style='margin:0 0 8px;color:#555761'>Situation du parc au %1 | %2 véhicule(s)</p>"
        "<table width='100%' cellspacing='0' cellpadding='6'><tr>"
        "<td width='33%' bgcolor='#eaf4ef'><b>%3</b><br>Mobilisables</td>"
        "<td width='33%' bgcolor='#eaf0f7'><b>%4</b><br>En mission</td>"
        "<td width='34%' bgcolor='#f8e9e9'><b>%5</b><br>Bloqués</td></tr></table>")
        .arg(dateExport.toString("dd/MM/yyyy 'à' HH:mm"))
        .arg(flotte.size()).arg(mobilisables).arg(enMission).arg(flotte.size() - mobilisables - enMission);
    if (flotte.isEmpty()) {
        contenu.entete += "<p>Aucun véhicule enregistré dans le parc.</p>";
    } else {
        QStringList capacites;
        for (auto it = parType.cbegin(); it != parType.cend(); ++it) {
            const QString compte = QString("%1/%2").arg(it.value().first).arg(it.value().second);
            const QString type = it.key().toHtmlEscaped();
            capacites << (it.value().first == 0 ? "<b style='color:#a31e2a'>" + type + " " + compte + "</b>"
                                               : type + " <b>" + compte + "</b>");
        }
        contenu.entete += "<h2 style='margin:10px 0 3px;font-size:13pt'>Couverture par type</h2>"
                "<p style='margin:0 0 4px;color:#555761'>Véhicules mobilisables / total par type</p><p style='margin:0 0 10px'>"
                + capacites.join(" &nbsp;|&nbsp; ") + "</p>";
        contenu.entete += "<h2 style='margin:0 0 3px;font-size:13pt'>Actions et situation des véhicules</h2>";
        contenu.tableau = "<table width='100%' cellspacing='0' cellpadding='3'><thead><tr bgcolor='#521c27'>"
                "<th width='24%' style='color:white'>Véhicule</th>"
                "<th width='19%' style='color:white'>Situation</th>"
                "<th width='14%' style='color:white'>Carburant</th>"
                "<th width='43%' style='color:white'>Actions / échéances</th></tr></thead>";
        int index = 0;
        for (const LigneGarde &ligne : lignes) {
            const auto &v = *ligne.vehicule;
            QString situation = "Mobilisable";
            QString couleur = "#1c6243";
            if (ligne.groupe == Groupe::Bloque) { situation = "Bloqué"; couleur = "#a31e2a"; }
            if (ligne.groupe == Groupe::Mission) { situation = "En mission"; couleur = "#244e7a"; }
            const QString etatDetail = ligne.groupe == Groupe::Bloque && !v.etat.isEmpty()
                && (v.etat != "Disponible" || v.disponibilite != "Disponible")
                ? "<br>" + (v.disponibilite != "Disponible" && v.etat == "Disponible"
                    ? v.disponibilite : v.etat).toHtmlEscaped() : QString();
            QStringList actions;
            for (const auto &action : ligne.actions) actions << action.toHtmlEscaped();
            const QString consignes = actions.isEmpty() ? QStringLiteral("Aucune action signalée") : actions.join("<br>");
            contenu.lignes << QString("<tr bgcolor='%1'><td><b>%2</b><br>%3</td>"
                            "<td><b style='color:%4'>%5</b>%6</td>"
                            "<td align='center'><b>%7 %</b><br>Min. %8 %</td><td>%9</td></tr>")
                .arg(index++ % 2 == 0 ? "#f3f4f6" : "#ffffff", v.matricule.toHtmlEscaped(),
                     v.type.toHtmlEscaped(), couleur, situation, etatDetail)
                .arg(v.carburant).arg(v.seuil).arg(consignes);
        }
        contenu.releve = "<p style='margin:8px 0 4px;color:#555761'>Mobilisable selon les données renseignées dans l’application. "
                "Entretien à surveiller dans les 7 prochains jours.</p>";
    }
    contenu.releve += "<h2 style='margin:9px 0 4px;font-size:13pt'>Consignes de relève</h2>"
            "<p style='margin:0 0 5px'>Chef de garde _____________________________________</p>"
            "<p style='margin:0 0 5px'>_________________________________________________________________</p>"
            "<p style='margin:0'>_________________________________________________________________</p>";
    return contenu;
}

ContenuFiche contenuMaintenance(const VehiculeRecord &v, const QDateTime &dateExport)
{
    const bool datePrevue = v.prochainEntretien.isValid();
    const qint64 jours = datePrevue ? dateExport.date().daysTo(v.prochainEntretien) : 0;
    QString delai;
    QString action;
    QString couleur = "#244e7a";
    QString fond = "#eaf0f7";
    if (!datePrevue) {
        delai = "Échéance non renseignée";
        action = "Renseigner la date du prochain entretien.";
    } else if (jours < 0) {
        delai = QString("Retard de %1 jour(s)").arg(-jours);
        action = "Confirmer la prise en charge de l’entretien en retard avec l’atelier.";
        couleur = "#a31e2a";
        fond = "#f8e9e9";
    } else if (jours == 0) {
        delai = "Entretien prévu aujourd’hui";
        action = "Confirmer le rendez-vous et la prise en charge avec l’atelier.";
    } else {
        delai = QString("Entretien prévu dans %1 jour(s)").arg(jours);
        action = "Préparer la remise du véhicule à l’atelier pour la date prévue.";
    }
    if (v.etat == "En maintenance") action += " Suivre l’intervention en cours.";
    if (v.etat == "Hors service") action += " Confirmer le motif de l’immobilisation avec l’atelier.";

    const QString matricule = v.matricule.toHtmlEscaped();
    const QString modele = (v.marque + ' ' + v.modele).simplified().toHtmlEscaped();
    const QString notes = v.remarques.simplified().toHtmlEscaped();
    const auto dateTexte = [](const QDate &date) {
        return date.isValid() ? date.toString(VehiculesDetail::FMT) : QStringLiteral("Non renseigné");
    };
    ContenuFiche contenu;
    contenu.entete = QStringLiteral(
        "<p style='margin:0 0 5px;color:#9e202e;font-size:9pt;font-weight:600'>SMART FIRE STATION | ATELIER</p>"
        "<h1 style='margin:0 0 5px;color:#24252b;font-size:22pt'>Fiche de maintenance</h1>"
        "<p style='margin:0 0 14px;color:#555761'>Éditée le %1</p>"
        "<h2 style='margin:0 0 4px;font-size:15pt'>%2</h2>"
        "<p style='margin:0 0 5px'>ID %3 | %4</p>"
        "<p style='margin:0 0 12px'>État enregistré : <b>%5</b> | Kilométrage : <b>%6 km</b></p>"
        "<table width='100%' cellspacing='0' cellpadding='8'><tr>"
        "<td width='38%' bgcolor='%7'><b>Prochain entretien</b><br>%8</td>"
        "<td width='38%' bgcolor='%7'><b style='color:%9'>Échéance</b><br><b>%10</b></td>"
        "<td width='24%' bgcolor='#f3f4f6'><b>Dernier entretien</b><br>%11</td></tr></table>")
        .arg(dateExport.toString("dd/MM/yyyy 'à' HH:mm"), matricule, v.id.toHtmlEscaped(),
             v.type.toHtmlEscaped() + (modele.isEmpty() ? QString() : " | " + modele), v.etat.toHtmlEscaped(),
             QLocale().toString(v.kilometrage), fond, dateTexte(v.prochainEntretien), couleur, delai,
             dateTexte(v.entretien));
    contenu.releve = "<h2 style='margin:14px 0 5px;font-size:13pt'>Observations enregistrées</h2>"
                      "<p style='margin:0 0 10px'>"
        + (notes.isEmpty() ? QStringLiteral("Aucune remarque enregistrée pour ce véhicule.") : notes)
        + "</p><h2 style='margin:12px 0 5px;font-size:13pt'>Action de suivi</h2>"
          "<p style='margin:0 0 10px'>" + action.toHtmlEscaped()
        + "</p><h2 style='margin:12px 0 5px;font-size:13pt'>Compte rendu de l’atelier</h2>"
          "<p>Date d’intervention ____________________ &nbsp;&nbsp; Technicien ____________________</p>"
          "<p>Constat / travaux effectués</p>"
          "<p>__________________________________________________________________</p>"
          "<p>__________________________________________________________________</p>"
          "<p>__________________________________________________________________</p>";
    return contenu;
}

QStringList paginer(const ContenuFiche &contenu, const QString &titre, QTextDocument &document, qreal hauteur)
{
    const QString suite = "<h2 style='margin:0 0 5px;color:#521c27;font-size:13pt'>" + titre.toHtmlEscaped() + " | Suite</h2>";
    const QString finTableau = "</table>";
    auto tient = [&](const QString &html) {
        document.setHtml(html);
        return document.size().height() <= hauteur;
    };

    QStringList pages;
    QString page = contenu.entete;
    if (!contenu.lignes.isEmpty()) {
        page += contenu.tableau;
        for (const QString &ligne : contenu.lignes) {
            if (!tient(page + ligne + finTableau)) {
                pages << page + finTableau;
                page = suite + contenu.tableau;
            }
            page += ligne;
        }
        page += finTableau;
    }
    if (!tient(page + contenu.releve)) {
        pages << page;
        page = suite;
    }
    pages << page + contenu.releve;
    return pages;
}

bool ecrirePdf(const QString &chemin, const QString &titre, const ContenuFiche &contenu, QString &erreur)
{
    QSaveFile fichier(chemin);
    if (!fichier.open(QIODevice::WriteOnly)) { erreur = fichier.errorString(); return false; }
    {
        QPdfWriter pdf(&fichier);
        pdf.setCreator("Smart Fire Station");
        pdf.setTitle(titre);
        pdf.setResolution(72);
        pdf.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait,
                                      QMarginsF(12, 12, 12, 11), QPageLayout::Millimeter));
        const QSize taille = pdf.pageLayout().paintRectPoints().size();
        QTextDocument document;
        document.documentLayout()->setPaintDevice(&pdf);
        document.setDocumentMargin(0);
        document.setDefaultFont(QFont("Segoe UI", 9));
        document.setTextWidth(taille.width());
        const QStringList pages = paginer(contenu, titre, document, taille.height() - 20);
        QAbstractTextDocumentLayout::PaintContext contexte;
        contexte.palette.setColor(QPalette::Text, QColor("#24252b"));
        QPainter painter;
        if (!painter.begin(&pdf)) { erreur = "La génération du PDF a échoué."; return false; }
        for (int i = 0; i < pages.size(); ++i) {
            if (i > 0 && !pdf.newPage()) { erreur = "Impossible d’ajouter une page au PDF."; return false; }
            document.setHtml(pages.at(i));
            document.documentLayout()->draw(&painter, contexte);
            const int lignePied = taille.height() - 15;
            painter.setPen(QColor("#d7d8db"));
            painter.drawLine(0, lignePied, taille.width(), lignePied);
            painter.setPen(QColor("#555761"));
            painter.setFont(QFont("Segoe UI", 8));
            painter.drawText(QRect(0, lignePied + 2, taille.width(), 13), Qt::AlignRight | Qt::AlignVCenter,
                             QString("%1 / %2").arg(i + 1).arg(pages.size()));
        }
        if (!painter.end()) { erreur = "Impossible de finaliser le PDF."; return false; }
    }
    if (fichier.pos() == 0) { erreur = "La génération du PDF a échoué."; return false; }
    if (!fichier.commit()) { erreur = fichier.errorString(); return false; }
    erreur.clear();
    return true;
}
}

bool ecrireFicheGardePdf(const QString &chemin, const QVector<VehiculeRecord> &flotte,
                        const QDateTime &dateExport, QString &erreur)
{
    return ecrirePdf(chemin, "Fiche de prise de garde", contenuFiche(flotte, dateExport), erreur);
}

bool ecrireFicheMaintenancePdf(const QString &chemin, const VehiculeRecord &vehicule,
                              const QDateTime &dateExport, QString &erreur)
{
    return ecrirePdf(chemin, "Fiche de maintenance", contenuMaintenance(vehicule, dateExport), erreur);
}
