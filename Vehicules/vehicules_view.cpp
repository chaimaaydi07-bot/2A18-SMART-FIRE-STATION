#include "vehicules.h"
#include "vehicules_utils.h"
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

using namespace VehiculesDetail;

// logo de l'application : cherche dans les ressources (les deux chemins possibles)
static QPixmap logoApp()
{
    static QPixmap pm;
    if (pm.isNull()) {
        pm = QPixmap(":/logo.png");
        if (pm.isNull())
            pm = QPixmap(":/images/logo.png");
    }
    return pm;
}

static void apparition(QWidget *w, int delai);
static void diapo(QWidget *w, QPoint decalage, int delai);

vehicules::vehicules(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("Smart Fire Station - Gestion des véhicules");
    setWindowIcon(QIcon(logoApp()));
    resize(1380, 820);
    appliquerStyle();

    auto *scroll = new QScrollArea;
    setCentralWidget(scroll);
    scroll->setWidgetResizable(true);
    QWidget *content = new QWidget;
    content->setObjectName("pageBg");
    QVBoxLayout *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(24, 22, 24, 24);
    contentLayout->setSpacing(18);
    scroll->setWidget(content);

    contentLayout->addWidget(creerEntete());
    QWidget *liste = creerListeVehicules();
    contentLayout->addWidget(liste, 1);
    contentLayout->addWidget(creerCarteLocalisation());

    chargerDepuisBase();
    apparition(liste, 250);
    diapo(liste, QPoint(0, 30), 250);
}

QWidget *vehicules::creerEntete()
{
    QWidget *entete = new QWidget;
    QHBoxLayout *header = new QHBoxLayout(entete);
    header->setContentsMargins(0, 0, 0, 0);
    header->setSpacing(12);
    QVBoxLayout *headerText = new QVBoxLayout;
    headerText->setSpacing(2);
    QLabel *breadcrumb = new QLabel("<span style='color:#777'>Caserne&nbsp;&nbsp;›&nbsp;&nbsp;</span><b style='color:#981a27'>Véhicules</b>");
    headerText->addWidget(breadcrumb);
    QLabel *title = new QLabel("Gestion des véhicules");
    title->setObjectName("pageTitle");
    headerText->addWidget(title);
    header->addLayout(headerText, 1);
    QPushButton *maintenanceAction = new QPushButton("Maintenances");
    maintenanceAction->setObjectName("secondaryButton");
    QPushButton *addAction = new QPushButton("+ Ajouter un véhicule");
    addAction->setObjectName("primaryButton");
    QPushButton *statsButton = new QPushButton("Statistiques");
    statsButton->setObjectName("statsButton");
    statsButton->setIcon(style()->standardIcon(QStyle::SP_FileDialogDetailedView));
    statsButton->setMinimumHeight(40);
    statsButton->setCursor(Qt::PointingHandCursor);
    header->addWidget(statsButton, 0, Qt::AlignTop);
    header->addWidget(maintenanceAction, 0, Qt::AlignTop);
    header->addWidget(creerBoutonClavier(), 0, Qt::AlignTop);
    header->addWidget(addAction, 0, Qt::AlignTop);

    // Relier chaque bouton a son action.
    connect(addAction, &QPushButton::clicked, this, [this]() { ouvrirFormulaireVehicule(false); });
    connect(maintenanceAction, &QPushButton::clicked, this, &vehicules::afficherMaintenances);
    connect(statsButton, &QPushButton::clicked, this, &vehicules::afficherStatistiques);
    return entete;
}

// notification flottante qui apparaît puis disparaît toute seule
void VehiculesDetail::toast(QWidget *parent, const QString &msg, const QString &couleur)
{
    QLabel *t = new QLabel(msg, parent);
    t->setStyleSheet(QString(
                         "background:%1;color:white;border-radius:18px;"
                         "padding:10px 22px;font-weight:bold;font-size:13px;").arg(couleur));
    t->setAlignment(Qt::AlignCenter);
    t->adjustSize();
    static int actifs = 0;           // nombre de notifications affichées (elles s'empilent)
    int rang = actifs++;
    QObject::connect(t, &QObject::destroyed, [](QObject *) { actifs--; });
    QPoint fin((parent->width() - t->width()) / 2,
               parent->height() - t->height() - 40 - rang * (t->height() + 10));
    t->move(fin + QPoint(0, 28));

    QGraphicsOpacityEffect *eff = new QGraphicsOpacityEffect(t);
    t->setGraphicsEffect(eff);
    t->show();
    t->raise();

    QPropertyAnimation *in = new QPropertyAnimation(eff, "opacity", t);
    in->setDuration(250);
    in->setStartValue(0.0);
    in->setEndValue(1.0);
    in->start();

    QPropertyAnimation *glisse = new QPropertyAnimation(t, "pos", t);
    glisse->setDuration(380);
    glisse->setStartValue(fin + QPoint(0, 28));
    glisse->setEndValue(fin);
    glisse->setEasingCurve(QEasingCurve::OutBack);
    glisse->start(QAbstractAnimation::DeleteWhenStopped);

    QTimer::singleShot(2400, t, [t, eff]() {
        QPropertyAnimation *out = new QPropertyAnimation(eff, "opacity", t);
        out->setDuration(450);
        out->setStartValue(1.0);
        out->setEndValue(0.0);
        QObject::connect(out, &QPropertyAnimation::finished, t, &QLabel::deleteLater);
        out->start();
    });
}

// ombre douce sous une carte
void VehiculesDetail::ombre(QWidget *w)
{
    QGraphicsDropShadowEffect *e = new QGraphicsDropShadowEffect(w);
    e->setBlurRadius(18);
    e->setOffset(0, 2);
    e->setColor(QColor(39, 5, 12, 18));
    w->setGraphicsEffect(e);
}

// apparition en fondu d'un widget (avec délai), l'effet est retiré à la fin
static void apparition(QWidget *w, int delai)
{
    QGraphicsOpacityEffect *eff = new QGraphicsOpacityEffect(w);
    eff->setOpacity(0.0);
    w->setGraphicsEffect(eff);
    QTimer::singleShot(delai, w, [w, eff]() {
        QPropertyAnimation *a = new QPropertyAnimation(eff, "opacity", w);
        a->setDuration(480);
        a->setStartValue(0.0);
        a->setEndValue(1.0);
        a->setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(a, &QPropertyAnimation::finished, w, [w]() {
            QTimer::singleShot(0, w, [w]() { w->setGraphicsEffect(nullptr); });
        });
        a->start(QAbstractAnimation::DeleteWhenStopped);
    });
}

// glissement d'un widget depuis un décalage jusqu'à sa position finale
static void diapo(QWidget *w, QPoint decalage, int delai)
{
    QTimer::singleShot(delai, w, [w, decalage]() {
        QPoint fin = w->pos();
        QPropertyAnimation *a = new QPropertyAnimation(w, "pos", w);
        a->setDuration(650);
        a->setStartValue(fin + decalage);
        a->setEndValue(fin);
        a->setEasingCurve(QEasingCurve::OutCubic);
        a->start(QAbstractAnimation::DeleteWhenStopped);
    });
}

// apparition en fondu d'une fenêtre
void VehiculesDetail::fondu(QWidget *w)
{
    w->setWindowOpacity(0.0);
    QPropertyAnimation *a = new QPropertyAnimation(w, "windowOpacity", w);
    a->setDuration(300);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutCubic);
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void vehicules::appliquerStyle()
{
    setStyleSheet(R"QSS(
        QWidget {font-family:'Segoe UI', Arial, sans-serif;font-size:13px;color:#302934;}
        QLabel {background:transparent;border:none;}
        QToolTip{background:#302934;color:white;border:none;padding:6px 10px;border-radius:6px;}
        QMainWindow, QWidget#pageBg{background:#f4f2ef;}
        QScrollArea{background:#f4f2ef;border:none;}
        QFrame#dashCard{background:#FFFFFF;border:1px solid #e4e0da;border-radius:10px;}
        QLabel#pageTitle{font-size:26px;font-weight:700;color:#302934;}
        QLabel#cardTitle{font-size:15px;font-weight:600;color:#302934;}
        QLabel#kpiValue{font-size:26px;font-weight:700;color:#302934;}
        QPushButton#primaryButton{background:#b51c2a;color:white;border:2px solid #8f1420;border-radius:9px;padding:0 18px;font-weight:700;min-height:40px;}
        QPushButton#primaryButton:hover{background:#cf2635;}
        QPushButton#secondaryButton{background:#FFFFFF;color:#981a27;border:2px solid #c94d59;border-radius:8px;padding:0 12px;min-height:36px;}
        QPushButton#secondaryButton:hover{background:#fff1f2;border-color:#dfe2e7;}
        QPushButton#statsButton{background:#FFFFFF;color:#981a27;border:1px solid #e8b4b1;border-radius:8px;padding:0 14px;min-height:34px;font-weight:600;}
        QPushButton#statsButton:hover{background:#fff1f2;border-color:#dfe2e7;}
        QLineEdit,QComboBox,QSpinBox,QDateEdit,QTextEdit{background:#fbfbfc;border:2px solid #dfe2e7;border-radius:9px;padding:7px 10px;min-height:22px;}
        QLineEdit:focus,QComboBox:focus,QSpinBox:focus,QDateEdit:focus,QTextEdit:focus{border:2px solid #bd1e2c;background:white;}
        QLineEdit[erreur="true"],QComboBox[erreur="true"]{border:1px solid #b51c2a;background:#FFF5F5;}
        QComboBox::drop-down,QDateEdit::drop-down{border:none;width:24px;}
        QLineEdit#searchInput{background:#FFFFFF;color:#302934;border:1px solid #e4e0da;border-radius:8px;padding:8px 12px;min-height:22px;}
        QLineEdit#searchInput:hover{border:1px solid #dfe2e7;}
        QLineEdit#searchInput:focus{border:1px solid #b51c2a;}
        QComboBox#toolbarCombo{background:#FFFFFF;color:#302934;border:1px solid #e4e0da;border-radius:8px;padding:8px 12px;min-height:22px;}
        QComboBox#toolbarCombo:hover{border:1px solid #dfe2e7;}
        QComboBox#toolbarCombo:focus{border:1px solid #b51c2a;}
        QComboBox#toolbarCombo::drop-down{border:none;width:26px;}
        QComboBox#toolbarCombo::down-arrow{image:none;border-left:5px solid transparent;border-right:5px solid transparent;border-top:6px solid #302934;width:0;height:0;margin-right:10px;}
        QComboBox#toolbarCombo QAbstractItemView{background:#FFFFFF;color:#302934;border:1px solid #e4e0da;selection-background-color:#ffe5e7;selection-color:#981a27;outline:0;}
        QTableWidget{background:white;border:none;alternate-background-color:#fbf7f8;selection-background-color:#ffe5e7;selection-color:#302934;gridline-color:#eceef1;}
        QHeaderView{background:#5b1722;border:none;}
        QHeaderView::section{background:#5b1722;color:white;font-size:11px;font-weight:700;border:none;border-right:1px solid #762834;padding:12px 5px;}
        QTableWidget::item{border-bottom:1px solid #fbf7f8;padding:4px;}
        QMenu{background:white;border:1px solid #e4e0da;padding:6px;}
        QMenu::item{padding:7px 28px;color:#302934;}
        QMenu::item:selected{background:#ffe5e7;color:#981a27;}
        QStatusBar{background:#FFFFFF;color:#777984;border-top:1px solid #e4e0da;}
        QScrollBar:vertical{background:transparent;width:10px;margin:2px;}
        QScrollBar::handle:vertical{background:#d9bcbc;border-radius:4px;min-height:30px;}
        QScrollBar::handle:vertical:hover{background:#b51c2a;}
        QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}
        QScrollBar:horizontal{background:transparent;height:10px;margin:2px;}
        QScrollBar::handle:horizontal{background:#d9bcbc;border-radius:4px;min-width:30px;}
        QScrollBar::handle:horizontal:hover{background:#b51c2a;}
        QScrollBar::add-line:horizontal,QScrollBar::sub-line:horizontal{width:0;}
        QPushButton:disabled{color:#aaa;background:#f1efec;border-color:#e4e0da;}
        QPushButton#primaryButton:disabled{background:#e3a9af;border-color:#d9959c;color:white;}
        QComboBox QAbstractItemView{background:white;color:#302934;border:1px solid #e4e0da;selection-background-color:#ffe5e7;selection-color:#64131d;outline:0;}
        QCalendarWidget QWidget{background:white;color:#302934;}
        QCalendarWidget QWidget#qt_calendar_navigationbar{background:#5b1722;}
        QCalendarWidget QToolButton{background:transparent;color:white;border:none;padding:4px 8px;}
        QCalendarWidget QAbstractItemView:enabled{selection-background-color:#b51c2a;selection-color:white;}
        QMessageBox{background:#f4f2ef;}
        QMessageBox QPushButton{background:#b51c2a;color:white;border:1px solid #8f1420;border-radius:9px;padding:8px 18px;min-width:70px;font-weight:700;}
        QMessageBox QPushButton:hover{background:#cf2635;}
        QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical,QScrollBar::add-page:horizontal,QScrollBar::sub-page:horizontal{background:transparent;}
    )QSS");
}

// Petits elements visuels reutilises dans la page.
QFrame *VehiculesDetail::creerCarte()
{
    QFrame *carte = new QFrame;
    carte->setObjectName("dashCard");
    ombre(carte);
    return carte;
}

QLabel *VehiculesDetail::creerTitreCarte(const QString &texte)
{
    QLabel *titre = new QLabel(texte);
    titre->setObjectName("cardTitle");
    return titre;
}
