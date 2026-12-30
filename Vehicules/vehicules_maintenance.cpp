#include "fichegardepdf.h"
#include "vehicules.h"
#include "vehicules_utils.h"
#include "vehiculerepository.h"
#include <QDateTime>
#include <QApplication>
#include <QDialog>
#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QStandardPaths>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>

using namespace VehiculesDetail;

// barre de santé (maintenance prédictive)
class SanteDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override {
        QStyleOptionViewItem o(opt);
        initStyleOption(&o, idx);
        int score = o.text.toInt();
        o.text.clear();
        QStyle *st = o.widget ? o.widget->style() : QApplication::style();
        st->drawControl(QStyle::CE_ItemViewItem, &o, p, o.widget);

        QColor c("#2e7d32");
        if (score < 40)      c = QColor("#c62828");
        else if (score < 70) c = QColor("#ef6c00");

        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        QRectF piste(opt.rect.left() + 8, opt.rect.center().y() - 5, opt.rect.width() - 58, 10);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor("#f1f1f1"));
        p->drawRoundedRect(piste, 5, 5);
        p->setBrush(c);
        p->drawRoundedRect(QRectF(piste.left(), piste.top(), piste.width() * score / 100.0, piste.height()), 5, 5);
        p->setPen(QColor("#222222"));
        QFont f = o.font;
        f.setBold(true);
        p->setFont(f);
        p->drawText(QRectF(piste.right() + 4, opt.rect.top(), 46, opt.rect.height()),
                    Qt::AlignVCenter | Qt::AlignLeft, QString::number(score) + " %");
        p->restore();
    }
};

static QString choisirFichierPdf(QWidget *parent, const QString &titre, const QString &nom)
{
    const QString dossier = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QString fichier = QFileDialog::getSaveFileName(parent, titre, dossier + '/' + nom, "PDF (*.pdf)");
    if (!fichier.isEmpty() && !fichier.endsWith(".pdf", Qt::CaseInsensitive)) fichier += ".pdf";
    return fichier;
}

void VehiculesDetail::exporterFicheGarde(QWidget *parent)
{
    const QString nom = "fiche_garde_vehicules_" + QDate::currentDate().toString("yyyy-MM-dd") + ".pdf";
    const QString fichier = choisirFichierPdf(parent, "Exporter la fiche de garde", nom);
    if (fichier.isEmpty()) return;
    QVector<VehiculeRecord> flotte;
    QString erreur;
    if (!VehiculeRepository::charger(flotte, erreur)
        || !ecrireFicheGardePdf(fichier, flotte, QDateTime::currentDateTime(), erreur)) {
        QMessageBox::warning(parent, "Export de la fiche de garde", erreur);
        return;
    }
    QMessageBox::information(parent, "Export de la fiche de garde", "Fiche enregistrée dans\n" + fichier);
}

static void exporterFicheMaintenance(QWidget *parent, const QString &id, const QString &matricule)
{
    const QString titre = "Exporter la fiche de maintenance";
    const QString nom = "maintenance_" + matricule + '_' + QDate::currentDate().toString("yyyy-MM-dd") + ".pdf";
    const QString fichier = choisirFichierPdf(parent, titre, nom);
    if (fichier.isEmpty()) return;

    QVector<VehiculeRecord> flotte;
    QString erreur;
    if (!VehiculeRepository::charger(flotte, erreur)) {
        QMessageBox::warning(parent, titre, erreur);
        return;
    }
    const auto v = std::find_if(flotte.cbegin(), flotte.cend(), [&id](const VehiculeRecord &vehicule) {
        return vehicule.id == id;
    });
    if (v == flotte.cend()) {
        QMessageBox::warning(parent, titre, "Ce véhicule n’existe plus dans le parc.");
        return;
    }
    if (!ecrireFicheMaintenancePdf(fichier, *v, QDateTime::currentDateTime(), erreur)) {
        QMessageBox::warning(parent, titre, erreur);
        return;
    }
    QMessageBox::information(parent, titre, "Fiche enregistrée dans\n" + fichier);
}

void vehicules::afficherMaintenances()
{
    QDialog dlg(this);
    dlg.setWindowTitle("Maintenances");
    dlg.resize(870, 520);
    dlg.setStyleSheet(
        "QDialog{background:#f4f2ef;}"
        "QLabel#dialogTitle{font-size:22px;font-weight:800;color:#981a27;}"
        "QLabel#dialogSubtitle{font-size:13px;color:#777984;}"
        "QFrame#dialogCard{background:white;border:1px solid #e4e0da;border-radius:10px;}"
        "QPushButton{background:#b51c2a;color:white;border:none;border-radius:8px;padding:8px 18px;font-weight:700;}"
        "QPushButton:hover{background:#981a27;}"
        "QPushButton#maintenancePdf{background:white;color:#981a27;border:1px solid #e8b4b1;border-radius:6px;padding:4px 8px;}"
        "QPushButton#maintenancePdf:hover{background:#fff1f2;}"
        "QTableWidget{background:white;border:none;selection-background-color:#ffe5e7;selection-color:#302934;}"
        "QHeaderView::section{background:#5b1722;color:white;font-size:11px;font-weight:700;"
        "border:none;border-right:1px solid #762834;padding:12px 5px;}"
        "QTableWidget::item{border-bottom:1px solid #fbf7f8;padding:4px;}");

    QVBoxLayout *root = new QVBoxLayout(&dlg);
    root->setContentsMargins(20, 18, 20, 18);
    root->setSpacing(12);

    QLabel *title = new QLabel("Maintenances");
    title->setObjectName("dialogTitle");
    QLabel *subtitle = new QLabel("Prochaines maintenances triées par date prévue");
    subtitle->setObjectName("dialogSubtitle");
    root->addWidget(title);
    root->addWidget(subtitle);

    QFrame *card = new QFrame;
    card->setObjectName("dialogCard");
    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(16, 14, 16, 14);

    QTableWidget *t = new QTableWidget(0, 5);
    t->setHorizontalHeaderLabels({"Véhicule", "Type", "Date prévue", "Jours restants", "Fiche PDF"});
    t->verticalHeader()->setVisible(false);
    t->setShowGrid(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    t->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Fixed);
    t->setColumnWidth(4, 156);
    t->verticalHeader()->setDefaultSectionSize(40);

    struct Maint { QString id; QString matricule; QString type; QDate date; int jours; };
    QVector<Maint> rows;
    QDate today = QDate::currentDate();
    for (int r = 0; r < tableauVehicules->rowCount(); ++r) {
        if (!ligneVehiculeComplete(tableauVehicules, r)) continue;
        QDate date = QDate::fromString(tableauVehicules->item(r, ColProchainEntretien)->text(), FMT);
        if (!date.isValid()) continue;
        rows.push_back({tableauVehicules->item(r, ColId)->text(), tableauVehicules->item(r, ColMatricule)->text(),
                        tableauVehicules->item(r, ColType)->text(), date, int(today.daysTo(date))});
    }
    std::sort(rows.begin(), rows.end(), [](const Maint &a, const Maint &b) { return a.date < b.date; });

    for (const Maint &m : rows) {
        int r = t->rowCount();
        t->insertRow(r);
        t->setItem(r, 0, new QTableWidgetItem(m.matricule));
        t->setItem(r, 1, new QTableWidgetItem(m.type));
        t->setItem(r, 2, new QTableWidgetItem(m.date.toString(FMT)));
        QString jours = m.jours < 0 ? QString("Retard %1 j").arg(-m.jours) : QString("%1 j").arg(m.jours);
        QTableWidgetItem *it = new QTableWidgetItem(jours);
        QColor bg = m.jours < 0 || m.jours <= 7 ? QColor("#ffe5e7")
                                                : (m.jours <= 30 ? QColor("#FEF3C7") : QColor("#fbf7f8"));
        it->setBackground(bg);
        t->setItem(r, 3, it);
        auto *cellulePdf = new QWidget;
        auto *actionPdf = new QHBoxLayout(cellulePdf);
        actionPdf->setContentsMargins(5, 4, 5, 4);
        auto *boutonPdf = new QPushButton("Exporter PDF");
        boutonPdf->setObjectName("maintenancePdf");
        boutonPdf->setAccessibleName("Exporter la fiche de maintenance de " + m.matricule);
        actionPdf->addWidget(boutonPdf);
        t->setCellWidget(r, 4, cellulePdf);
        connect(boutonPdf, &QPushButton::clicked, &dlg, [&dlg, id = m.id, matricule = m.matricule] {
            exporterFicheMaintenance(&dlg, id, matricule);
        });
    }

    cardLayout->addWidget(t);
    root->addWidget(card, 1);

    QPushButton *close = new QPushButton("Fermer");
    connect(close, &QPushButton::clicked, &dlg, &QDialog::accept);
    root->addWidget(close, 0, Qt::AlignRight);

    fondu(&dlg);
    dlg.exec();
}

void vehicules::afficherMaintenancePredictive()
{
    QDate today = QDate::currentDate();

    struct Ligne { int row; int score; QString nom; QString facteurs; QString reco; QDate suggeree; };
    QVector<Ligne> lignes;

    for (int r = 0; r < tableauVehicules->rowCount(); r++) {
        if (!tableauVehicules->item(r, ColEtat) || !tableauVehicules->item(r, ColDateAchat) || !tableauVehicules->item(r, ColDernierEntretien) || !tableauVehicules->item(r, ColProchainEntretien))
            continue;
        QString e = tableauVehicules->item(r, ColEtat)->text();
        QDate da = QDate::fromString(tableauVehicules->item(r, ColDateAchat)->text(), FMT);
        QDate dm = QDate::fromString(tableauVehicules->item(r, ColDernierEntretien)->text(), FMT);
        QDate pm = QDate::fromString(tableauVehicules->item(r, ColProchainEntretien)->text(), FMT);

        int sc = scoreSante(e, da, dm, pm);
        QDate sug;
        QString reco = recommandation(sc, pm, sug);
        lignes.push_back({r, sc,
                          tableauVehicules->item(r, ColId)->text() + "  " + tableauVehicules->item(r, ColMatricule)->text(),
                          facteursSante(e, da, dm, pm).join("  •  "),
                          reco, sug});
    }
    std::sort(lignes.begin(), lignes.end(), [](const Ligne &a, const Ligne &b) { return a.score < b.score; });

    QDialog *dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle("Maintenance prédictive");
    dlg->resize(1020, 660);
    dlg->setStyleSheet("QDialog{background:#f4f2ef;} QLabel{border:none;background:transparent;}");

    QVBoxLayout *root = new QVBoxLayout(dlg);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    QFrame *banner = new QFrame;
    banner->setStyleSheet("QFrame{background:#b51c2a;}");
    banner->setFixedHeight(76);
    QVBoxLayout *bl = new QVBoxLayout(banner);
    bl->setContentsMargins(24, 10, 24, 10);
    bl->setSpacing(0);
    QLabel *bt = new QLabel("🛠  Maintenance prédictive");
    bt->setStyleSheet("color:white;font-size:20px;font-weight:bold;");
    QLabel *bs = new QLabel("Score de santé calculé automatiquement  •  " + today.toString(FMT));
    bs->setStyleSheet("color:#f1bec4;font-size:12px;");
    bl->addWidget(bt);
    bl->addWidget(bs);
    root->addWidget(banner);

    QWidget *corps = new QWidget;
    QVBoxLayout *cv = new QVBoxLayout(corps);
    cv->setContentsMargins(20, 16, 20, 12);
    cv->setSpacing(12);

    QFrame *info = new QFrame;
    info->setObjectName("infoBox");
    info->setStyleSheet("QFrame#infoBox{background:#fff8e1;border:1px solid #ffe082;border-radius:10px;}"
                        "QLabel{border:none;background:transparent;}");
    QVBoxLayout *il = new QVBoxLayout(info);
    il->setContentsMargins(16, 10, 16, 10);
    QLabel *infoTxt = new QLabel(
        "<b>Comment est calculé le score de santé ?</b><br>"
        "Le score (0 à 100 %) diminue avec la part du cycle de maintenance déjà écoulée, "
        "l'âge de du véhicule et son état (en maintenance / hors service).<br>"
        "<span style='color:#2e7d32'>● ≥ 70 % : bon</span> &nbsp;&nbsp; "
        "<span style='color:#ef6c00'>● 40 à 69 % : à surveiller</span> &nbsp;&nbsp; "
        "<span style='color:#c62828'>● &lt; 40 % : critique</span>");
    infoTxt->setWordWrap(true);
    infoTxt->setStyleSheet("color:#5d4b00;font-size:12px;");
    il->addWidget(infoTxt);
    cv->addWidget(info);

    QTableWidget *t = new QTableWidget(int(lignes.size()), 6);
    t->setHorizontalHeaderLabels({"Véhicule", "Santé", "Niveau", "Facteurs de risque",
                                  "Recommandation", "Date suggérée"});
    for (int i = 0; i < lignes.size(); i++) {
        const Ligne &l = lignes[i];
        QString niveau = l.score >= 70 ? "Bon" : (l.score >= 40 ? "À surveiller" : "Critique");
        t->setItem(i, 0, new QTableWidgetItem(l.nom));
        t->setItem(i, 1, new QTableWidgetItem(QString::number(l.score)));
        t->setItem(i, 2, new QTableWidgetItem(niveau));
        t->setItem(i, 3, new QTableWidgetItem(l.facteurs));
        t->setItem(i, 4, new QTableWidgetItem(l.reco));
        t->setItem(i, 5, new QTableWidgetItem(l.suggeree.isValid() ? l.suggeree.toString(FMT) : QString("—")));
    }
    t->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    t->setColumnWidth(1, 140);
    t->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    t->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    t->setItemDelegateForColumn(1, new SanteDelegate(t));
    installerBadges(t, 2);
    t->verticalHeader()->setVisible(false);
    t->verticalHeader()->setDefaultSectionSize(44);
    t->setAlternatingRowColors(true);
    t->setShowGrid(false);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setFocusPolicy(Qt::NoFocus);
    t->setStyleSheet(
        "QTableWidget{border:1px solid #e6e6e6;border-radius:8px;background:white;"
        "alternate-background-color:#fbf7f8;selection-background-color:#ffe5e7;selection-color:black;}"
        "QHeaderView::section{background:#5b1722;color:white;font-weight:bold;"
        "border:none;border-bottom:2px solid #b51c2a;padding:8px 6px;}");
    cv->addWidget(t, 1);
    root->addWidget(corps, 1);

    QFrame *foot = new QFrame;
    foot->setStyleSheet("QFrame{background:white;border-top:1px solid #e6e6e6;}");
    QHBoxLayout *fl = new QHBoxLayout(foot);
    fl->setContentsMargins(20, 10, 20, 10);
    QLabel *aide = new QLabel("La planification avance la prochaine maintenance des véhicules dont le score est inférieur à 70 %.");
    aide->setStyleSheet("color:#888;font-size:11px;");
    fl->addWidget(aide);
    fl->addStretch();

    QPushButton *btnPlan = new QPushButton("📅  Planifier automatiquement");
    btnPlan->setFixedHeight(34);
    btnPlan->setStyleSheet(
        "QPushButton{background:#6a1b9a;color:white;border:none;border-radius:6px;"
        "padding:6px 18px;font-weight:bold;}"
        "QPushButton:hover{background:#4a148c;}");
    fl->addWidget(btnPlan);

    QPushButton *fermer = new QPushButton("Fermer");
    fermer->setFixedHeight(34);
    fermer->setMinimumWidth(110);
    fermer->setStyleSheet(
        "QPushButton{background:#b51c2a;color:white;border:none;border-radius:6px;"
        "padding:6px 18px;font-weight:bold;}"
        "QPushButton:hover{background:#8f1420;}");
    connect(fermer, &QPushButton::clicked, dlg, &QDialog::accept);
    fl->addWidget(fermer);
    root->addWidget(foot);

    connect(btnPlan, &QPushButton::clicked, dlg, [=]() {
        QVector<QPair<QString, QDate>> dates;
        for (const Ligne &l : lignes) {
            if (l.score >= 70) continue;
            QTableWidgetItem *it = tableauVehicules->item(l.row, ColProchainEntretien);
            QDate ancienne = QDate::fromString(it->text(), FMT);
            QDate dm = QDate::fromString(tableauVehicules->item(l.row, ColDernierEntretien)->text(), FMT);
            QDate nouvelle = l.suggeree;
            if (dm.isValid() && nouvelle <= dm) nouvelle = dm.addDays(1);
            if (!ancienne.isValid() || nouvelle < ancienne) {
                dates.append({tableauVehicules->item(l.row, ColId)->text(), nouvelle});
            }
        }
        QString erreur;
        if (!dates.isEmpty() && !VehiculeRepository::planifier(dates, erreur)) {
            QMessageBox::critical(dlg, "Planification impossible", erreur);
            return;
        }
        const int n = dates.size();
        chargerDepuisBase();
        dlg->accept();
        if (n > 0)
            toast(this, QString("📅  %1 maintenance(s) planifiée(s) automatiquement").arg(n), "#6a1b9a");
        else
            toast(this, "✓  Aucune planification nécessaire");
    });

    fondu(dlg);
    dlg->exec();
}
