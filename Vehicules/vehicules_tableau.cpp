#include "vehicules.h"
#include "vehicules_utils.h"
#include "vehiculerepository.h"
#include <QApplication>
#include <QComboBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QVBoxLayout>
#include <functional>

using namespace VehiculesDetail;

// ----- ligne du tableau survolée par la souris -----
static int g_hoverRow = -1;
static void surlignerHover(QPainter *p, const QRect &r, int row)
{
    if (row != g_hoverRow) return;
    p->fillRect(r, QColor(196, 0, 0, 20));
}

// couleur des badges (états et niveaux de santé)
static QColor couleurBadge(const QString &t)
{
    if (t == "Hors service" || t == "Critique") return QColor("#c62828");
    if (t == "En maintenance" || t == "À surveiller") return QColor("#ef6c00");
    if (t == "En mission") return QColor("#1565c0");
    return QColor("#2e7d32");
}

static QIcon emojiIcon(const QString &emoji, int size = 24)
{
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    QFont f("Segoe UI Emoji");
    f.setPixelSize(int(size * 0.78));
    p.setFont(f);
    p.drawText(pix.rect(), Qt::AlignCenter, emoji);
    return QIcon(pix);
}

namespace {
// tri numérique
class NumItem : public QTableWidgetItem {
public:
    explicit NumItem(const QString &t) : QTableWidgetItem(t) {}
    bool operator<(const QTableWidgetItem &o) const override {
        return text().toLongLong() < o.text().toLongLong();
    }
};
// tri par date
class DateItem : public QTableWidgetItem {
public:
    explicit DateItem(const QString &t) : QTableWidgetItem(t) {}
    bool operator<(const QTableWidgetItem &o) const override {
        return QDate::fromString(text(), FMT) < QDate::fromString(o.text(), FMT);
    }
};
// badge coloré pour la colonne "État"
class EtatDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override {
        QStyleOptionViewItem o(opt);
        initStyleOption(&o, idx);
        QString txt = o.text;
        o.text.clear();
        QStyle *st = o.widget ? o.widget->style() : QApplication::style();
        st->drawControl(QStyle::CE_ItemViewItem, &o, p, o.widget);
        surlignerHover(p, opt.rect, idx.row());

        QColor bg = couleurBadge(txt);

        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        QFontMetrics fm(o.font);
        QRect r(0, 0, fm.horizontalAdvance(txt) + 22, 24);
        r.moveCenter(opt.rect.center());
        p->setPen(Qt::NoPen);
        p->setBrush(bg);
        p->drawRoundedRect(r, 12, 12);
        p->setPen(Qt::white);
        p->setFont(o.font);
        p->drawText(r, Qt::AlignCenter, txt);
        p->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &idx) const override {
        QSize sz = QStyledItemDelegate::sizeHint(opt, idx);
        sz.setWidth(sz.width() + 14);
        return sz;
    }
};

// filtre d'événements générique (le comportement est donné par une fonction)
class EvtFilter : public QObject {
public:
    EvtFilter(QObject *parent, std::function<bool(QObject *, QEvent *)> f)
        : QObject(parent), fn(std::move(f)) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override { return fn(o, e); }
private:
    std::function<bool(QObject *, QEvent *)> fn;
};

// délégué par défaut du tableau : dessine normalement puis surligne la ligne survolée
class HoverDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override {
        QStyledItemDelegate::paint(p, opt, idx);
        if (idx.column() == ColIcone && idx.data(Qt::UserRole).isValid()) {
            p->save();
            p->setRenderHint(QPainter::Antialiasing);
            p->setPen(Qt::NoPen);
            p->setBrush(idx.data(Qt::UserRole).toBool() ? QColor("#168747") : QColor("#ce2635"));
            p->drawEllipse(QRectF(opt.rect).center(), 5.5, 5.5);
            p->restore();
        }
        surlignerHover(p, opt.rect, idx.row());
    }
};

}

void VehiculesDetail::installerBadges(QTableWidget *table, int colonne)
{
    table->setItemDelegateForColumn(colonne, new EtatDelegate(table));
}

QWidget *vehicules::creerListeVehicules()
{
    QFrame *tableCard = creerCarte();
    tableCard->setMinimumHeight(360);
    QVBoxLayout *tableLayout = new QVBoxLayout(tableCard);
    tableLayout->setContentsMargins(18, 16, 18, 16);
    tableLayout->setSpacing(12);

    tableLayout->addWidget(creerTitreCarte("Liste des véhicules"));

    QHBoxLayout *tableHead = new QHBoxLayout;
    tableHead->setSpacing(10);
    champRecherche = new QLineEdit;
    champRecherche->setObjectName("searchInput");
    champRecherche->setPlaceholderText("Rechercher un véhicule...");
    champRecherche->setMinimumWidth(300);
    champRecherche->setMinimumHeight(40);
    champRecherche->addAction(emojiIcon("🔎"), QLineEdit::LeadingPosition);
    filtreType = new QComboBox;
    filtreType->setObjectName("toolbarCombo");
    filtreType->addItem("Tous les types");
    filtreType->addItems(typesVehicules);
    filtreType->setMinimumHeight(40);
    choixTri = new QComboBox;
    choixTri->setObjectName("toolbarCombo");
    choixTri->addItem("Nom", ColMatricule);
    choixTri->addItem("État", ColEtat);
    choixTri->addItem("Date de maintenance", ColProchainEntretien);
    choixTri->addItem("Carburant (%)", ColCarburant);
    choixTri->setMinimumHeight(40);
    tableHead->addWidget(champRecherche, 5);
    tableHead->addWidget(filtreType, 2);
    tableHead->addWidget(choixTri, 2);
    tableLayout->addLayout(tableHead);

    tableauVehicules = new QTableWidget(0, NombreColonnes);
    tableauVehicules->setObjectName("vehiclesTable");
    tableauVehicules->setHorizontalHeaderLabels({
        "Carte", "Matricule", "Modèle", "Type", "Carburant", "État",
        "Dernière maintenance", "Prochaine maintenance", "Actions"
    });
    tableauVehicules->setAlternatingRowColors(true);
    tableauVehicules->setShowGrid(false);
    tableauVehicules->verticalHeader()->setVisible(false);
    tableauVehicules->verticalHeader()->setDefaultSectionSize(44);
    tableauVehicules->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableauVehicules->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableauVehicules->setFocusPolicy(Qt::NoFocus);
    tableauVehicules->setMouseTracking(true);
    tableauVehicules->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    tableauVehicules->horizontalHeader()->setMinimumSectionSize(36);
    tableauVehicules->horizontalHeader()->setStretchLastSection(false);
    installerBadges(tableauVehicules, ColEtat);
    tableauVehicules->setItemDelegate(new HoverDelegate(tableauVehicules));
    tableauVehicules->viewport()->installEventFilter(new EvtFilter(tableauVehicules, [this](QObject *, QEvent *e) {
        if (e->type() == QEvent::MouseMove) {
            QMouseEvent *me = static_cast<QMouseEvent *>(e);
            int r = tableauVehicules->rowAt(int(me->position().y()));
            if (r != g_hoverRow) { g_hoverRow = r; tableauVehicules->viewport()->update(); }
        } else if (e->type() == QEvent::Leave) {
            if (g_hoverRow != -1) { g_hoverRow = -1; tableauVehicules->viewport()->update(); }
        }
        return false;
    }));

    for (int col = ColId; col < NombreColonnes; ++col)
        tableauVehicules->hideColumn(col);
    tableauVehicules->setColumnWidth(ColIcone, 64);
    tableauVehicules->setColumnWidth(ColMatricule, 145);
    tableauVehicules->setColumnWidth(ColType, 126);
    tableauVehicules->setColumnWidth(ColCarburant, 82);
    tableauVehicules->setColumnWidth(ColEtat, 136);
    tableauVehicules->setColumnWidth(ColDernierEntretien, 132);
    tableauVehicules->setColumnWidth(ColProchainEntretien, 136);
    tableauVehicules->setColumnWidth(ColActions, 260);
    tableauVehicules->horizontalHeader()->setSectionResizeMode(ColMatricule, QHeaderView::Interactive);
    tableauVehicules->horizontalHeader()->setSectionResizeMode(ColActions, QHeaderView::Interactive);
    tableauVehicules->horizontalHeader()->setSectionResizeMode(ColModele, QHeaderView::Stretch);
    tableLayout->addWidget(tableauVehicules, 1);

    messageVide = new QLabel(tableauVehicules->viewport());
    messageVide->setAlignment(Qt::AlignCenter);
    messageVide->setStyleSheet("color:#8b8490;font-size:14px;");
    messageVide->hide();
    QVBoxLayout *vl = new QVBoxLayout(tableauVehicules->viewport());
    vl->addWidget(messageVide, 0, Qt::AlignCenter);

    tableauVehicules->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(tableauVehicules, &QWidget::customContextMenuRequested, this, [=](const QPoint &pos) {
        QMenu menu(this);
        menu.addAction("Exporter la fiche de garde (PDF)", this, [this] { exporterFicheGarde(this); });
        menu.addAction("Maintenance prédictive", this, &vehicules::afficherMaintenancePredictive);
        menu.exec(tableauVehicules->mapToGlobal(pos));
    });

    // Recherche, filtrage et tri.
    connect(champRecherche, &QLineEdit::textChanged, this, &vehicules::rechercher);
    connect(filtreType, &QComboBox::currentIndexChanged, this, &vehicules::rechercher);
    connect(choixTri, &QComboBox::currentIndexChanged, this, &vehicules::trier);
    return tableCard;
}

void vehicules::ajouterLigne(const VehiculeRecord &vehicule)
{
    const QString id = vehicule.id;

    int row = tableauVehicules->rowCount();

    tableauVehicules->insertRow(row);

    tableauVehicules->setItem(row, ColId, new NumItem(id));
    tableauVehicules->setItem(row, ColMatricule, new QTableWidgetItem(vehicule.matricule));
    tableauVehicules->setItem(row, ColType, new QTableWidgetItem(vehicule.type));
    tableauVehicules->setItem(row, ColCarburant, new NumItem(QString::number(vehicule.carburant)));
    tableauVehicules->setItem(row, ColSeuilCarburant, new NumItem(QString::number(vehicule.seuil)));
    tableauVehicules->setItem(row, ColEtat, new QTableWidgetItem(vehicule.etat));
    tableauVehicules->setItem(row, ColLocalisation, new QTableWidgetItem(vehicule.localisation));
    tableauVehicules->setItem(row, ColDateAchat, new DateItem(vehicule.achat.toString(FMT)));
    tableauVehicules->setItem(row, ColDernierEntretien, new DateItem(vehicule.entretien.toString(FMT)));
    tableauVehicules->setItem(row, ColProchainEntretien, new DateItem(vehicule.prochainEntretien.toString(FMT)));
    tableauVehicules->setItem(row, ColMarque, new QTableWidgetItem(vehicule.marque));
    tableauVehicules->setItem(row, ColModele, new QTableWidgetItem(vehicule.modele));
    tableauVehicules->setItem(row, ColRemarques, new QTableWidgetItem(vehicule.remarques));
    tableauVehicules->setItem(row, ColIcone, new QTableWidgetItem);
    tableauVehicules->setItem(row, ColKilometrage, new NumItem(QString::number(vehicule.kilometrage)));
    tableauVehicules->setItem(row, ColDisponibilite, new QTableWidgetItem(vehicule.disponibilite));

    QWidget *actions = new QWidget;
    actions->setObjectName("actCell");
    QHBoxLayout *actLayout = new QHBoxLayout(actions);
    actLayout->setContentsMargins(4, 5, 4, 5);
    actLayout->setSpacing(5);

    QPushButton *btnView = new QPushButton("Voir");
    QPushButton *btnEdit = new QPushButton("Modifier");
    QPushButton *btnDel  = new QPushButton("Supprimer");
    btnView->setToolTip("Voir les détails");
    btnEdit->setToolTip("Modifier le véhicule");
    btnDel->setToolTip("Supprimer le véhicule");
    btnView->setMinimumSize(56, 30);
    btnEdit->setMinimumSize(76, 30);
    btnDel->setMinimumSize(88, 30);
    btnView->setStyleSheet(
        "QPushButton{background:#fbf7f8;color:#302934;border:1px solid #dfe2e7;"
        "border-radius:6px;padding:4px 10px;font-weight:600;}"
        "QPushButton:hover{background:#e4e0da;}");
    btnEdit->setStyleSheet(
        "QPushButton{background:#FFFFFF;color:#b51c2a;border:1px solid #b51c2a;"
        "border-radius:6px;padding:4px 10px;font-weight:600;}"
        "QPushButton:hover{background:#ffe5e7;}");
    btnDel->setStyleSheet(
        "QPushButton{background:#b51c2a;color:#FFFFFF;border:1px solid #b51c2a;"
        "border-radius:6px;padding:4px 10px;font-weight:600;}"
        "QPushButton:hover{background:#8f1420;}");
    btnView->setCursor(Qt::PointingHandCursor);
    btnEdit->setCursor(Qt::PointingHandCursor);
    btnDel->setCursor(Qt::PointingHandCursor);
    actLayout->addWidget(btnView);
    actLayout->addWidget(btnEdit);
    actLayout->addWidget(btnDel);

    connect(btnView, &QPushButton::clicked, this, [=]() {
        int r = trouverLigneParId(tableauVehicules, id);
        if (r >= 0) afficherDetailsVehicule(r);
    });

    connect(btnDel, &QPushButton::clicked, this, [=]() {
        int r = trouverLigneParId(tableauVehicules, id);
        if (r < 0) return;
        if (QMessageBox::question(this, "Suppression", "Supprimer ce véhicule ?") == QMessageBox::Yes) {
            supprimerVehicule(id);
        }
    });

    connect(btnEdit, &QPushButton::clicked, this, [=]() {
        int r = trouverLigneParId(tableauVehicules, id);
        if (r < 0) return;
        tableauVehicules->selectRow(r);
        ouvrirFormulaireVehicule(true, r);
    });

    tableauVehicules->setCellWidget(row, ColActions, actions);

    QColor alerte;
    if (vehicule.etat == "Hors service") alerte = QColor("#f8d7da");
    else if (vehicule.carburant < vehicule.seuil) alerte = QColor("#ffe0b2");
    if (alerte.isValid()) {
        for (int col = 0; col < ColActions; ++col)
            tableauVehicules->item(row, col)->setBackground(alerte);
    }
    actions->setStyleSheet(QString("QWidget#actCell{background:%1;}")
                               .arg(alerte.isValid() ? alerte.name() : "transparent"));
}
