#include "firestation.h"
#include "formationswindow.h"
#include "logoanime.h"
#include "smart.h"
#if __has_include("vehicules.h")   // module Véhicules présent dans cette branche ?
#include "vehicules.h"
#define AVEC_VEHICULES
#endif

#include <QApplication>
#include <QSqlQueryModel>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFontMetrics>
#include <QFormLayout>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QTableView>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QListWidget>
#include <QMessageBox>
#include <QMovie>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPainterPath>
#include <QRegion>
#include <QEvent>
#include <QPdfWriter>
#include <QPointer>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableWidget>
#include <QTextDocument>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <algorithm>
#include <functional>

namespace {

// ----------------------------------------------------------------------------
//  Paramètres généraux
// ----------------------------------------------------------------------------
const QString UNITE    = "Unité Spéciale de la Protection Civile (USPC)";


const int ALERTE_JOURS        = 30;  // SMS + alerte : X jours avant l'échéance
const int RENOUVELLEMENT_JOURS = 90; // une formation est proposée X jours avant l'échéance

// ----------------------------------------------------------------------------
//  Listes de valeurs adaptées à l'USPC
// ----------------------------------------------------------------------------
const QStringList POSTES = {"Pompier", "Chauffeur", "Maître-chien", "Secouriste",
                            "Mécanicien", "Administratif", "Dispatcher",
                            "Responsable des équipements", "Responsable RH", "Chef de caserne"};
const QStringList POSTES_OPERATIONNELS = {"Pompier", "Chauffeur", "Maître-chien",
                                          "Secouriste", "Chef de caserne"};
const QStringList GRADES = {"Agent", "Caporal", "Sergent", "Adjudant", "Lieutenant", "Capitaine"};
const QStringList SPECIALITES = {"Sauvetage-déblaiement", "Recherche cynophile",
                                 "Risques chimiques (NRBC)", "Secourisme",
                                 "Lutte contre l'incendie"};
const QStringList DISPOS = {"Disponible", "En intervention", "En formation", "En repos", "En congé"};
// Critères différents pour la recherche et pour le tri
const QStringList CRITERES_RECHERCHE = {"CIN", "Nom", "Téléphone", "Certification"};
const QStringList CRITERES_TRI       = {"Disponibilité", "Grade", "Spécialité"};

// Noms des certifications (identiques dans les fiches agents et le catalogue)
const QString C_PSE1  = "PSE1 — Premiers secours";
const QString C_PSE2  = "PSE2 — Secours en équipe";
const QString C_SD1   = "Sauvetage-déblaiement (SD1)";
const QString C_SD2   = "Sauvetage-déblaiement (SD2)";
const QString C_CYNO  = "Recherche cynophile";
const QString C_NRBC  = "Risques chimiques (NRBC)";
const QString C_COND  = "Conduite d'engins d'intervention";
const QString C_MAINT = "Maintenance des véhicules d'intervention";
const QString C_FDF   = "Lutte contre l'incendie (FDF)";
const QString C_GOC   = "Gestion opérationnelle et commandement (GOC)";

// ----------------------------------------------------------------------------
//  Droits d'accès : modules autorisés pour chaque rôle (= poste)
//  Pour ajouter un module validé plus tard, il suffit de l'ajouter ici.
// ----------------------------------------------------------------------------
const QStringList MODULES = {"Incidents", "Véhicules", "Équipements", "Personnel", "Formations"};
const QMap<QString, QStringList> ACCES = {
    {"Chef de caserne",             {"Incidents", "Véhicules", "Équipements", "Personnel", "Formations"}},
    {"Dispatcher",                  {"Incidents"}},
    {"Mécanicien",                  {"Véhicules"}},
    {"Responsable des équipements", {"Équipements"}},
    {"Responsable RH",              {"Personnel", "Formations"}},
    };

bool estOperationnel(const QString &poste) { return POSTES_OPERATIONNELS.contains(poste); }
// Heure d'un passage de carte : « 14:05 » si c'est aujourd'hui, sinon « 10/12 14:05 »
QString heurePassage(const QDateTime &t)
{
    if (!t.isValid()) return "—";
    return t.date() == QDate::currentDate() ? t.toString("HH:mm") : t.toString("dd/MM HH:mm");
}

bool aUnGrade(const QString &poste)        { return poste != "Administratif"; }

int ordreDispo(const QString &d)
{
    const int i = int(DISPOS.indexOf(d));
    return i < 0 ? 99 : i;
}

QColor couleurDispo(const QString &d)
{
    if (d == "Disponible")      return QColor("#1e8e5a");
    if (d == "En intervention") return QColor("#c46a00");
    if (d == "En formation")    return QColor("#2f6fb3");
    if (d == "En repos")        return QColor("#8a8a8a");
    return QColor("#c62828");   // En congé (indisponible)
}

QColor fondDispo(const QString &d)
{
    if (d == "Disponible")      return QColor("#d7f4df");   // même vert que le module Incidents
    if (d == "En intervention") return QColor("#fdebd0");
    if (d == "En formation")    return QColor("#e3eefa");
    if (d == "En congé")        return QColor("#ffd8dc");   // même rouge que « Hors service » (Équipements)
    return QColor("#eeeeee");   // En repos
}

// Couleur du texte de la case Disponibilité (mêmes couleurs que les modules Incidents et Équipements)
QColor texteDispo(const QString &d)
{
    if (d == "Disponible")      return QColor("#176d37");
    if (d == "En intervention") return QColor("#9d5500");
    if (d == "En formation")    return QColor("#26598f");
    if (d == "En congé")        return QColor("#9d1020");
    return QColor("#6e6e6e");   // En repos
}

// ----------------------------------------------------------------------------
//  Animations
// ----------------------------------------------------------------------------
// Apparition en fondu d'un widget (avec un délai optionnel pour les effets en cascade)
// Coins arrondis d'un tableau : le widget est découpé selon un rectangle arrondi
class CoinsArrondis : public QObject {
public:
    CoinsArrondis(QWidget *w, int rayon) : QObject(w), m_rayon(rayon) { w->installEventFilter(this); }
protected:
    bool eventFilter(QObject *o, QEvent *e) override {
        if (e->type() == QEvent::Resize) {
            auto *w = static_cast<QWidget *>(o);
            QPainterPath chemin;
            chemin.addRoundedRect(QRectF(w->rect()), m_rayon, m_rayon);
            w->setMask(QRegion(chemin.toFillPolygon().toPolygon()));
        }
        return false;
    }
private:
    int m_rayon;
};

void fondu(QWidget *w, int ms = 400, int delai = 0)
{
    auto *eff = new QGraphicsOpacityEffect(w);
    eff->setOpacity(0.0);
    w->setGraphicsEffect(eff);
    auto *anim = new QPropertyAnimation(eff, "opacity", w);
    anim->setDuration(ms);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    // l'effet est retiré à la fin pour garder un rendu net
    QObject::connect(anim, &QPropertyAnimation::finished, w, [w, eff] {
        if (w->graphicsEffect() == eff) w->setGraphicsEffect(nullptr);
    });
    QTimer::singleShot(delai, anim, [anim] { anim->start(QAbstractAnimation::DeleteWhenStopped); });
}

// Animation de progression 0 → 1 (barres qui « poussent »)
void animerProgression(QWidget *w, double *prog, int ms, int delai = 0)
{
    auto *a = new QVariantAnimation(w);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setDuration(ms);
    a->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(a, &QVariantAnimation::valueChanged, w, [w, prog](const QVariant &v) {
        *prog = v.toDouble();
        w->update();
    });
    QTimer::singleShot(delai, a, [a] { a->start(QAbstractAnimation::DeleteWhenStopped); });
}

// Transition entre les pages : fondu enchaîné.
// On photographie l'ancienne page, on affiche la nouvelle, puis la photo de
// l'ancienne s'efface par-dessus. Dessiner une image avec une opacité est très
// léger pour Qt : l'animation reste fluide (et sans rectangle noir).
class CalqueFondu : public QWidget
{
public:
    CalqueFondu(const QPixmap &image, QWidget *parent) : QWidget(parent), m_image(image)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(parent->rect());
    }
    void setOpacite(qreal o) { m_opacite = o; update(); }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setOpacity(m_opacite);
        p.drawPixmap(rect(), m_image);
    }
private:
    QPixmap m_image;
    qreal   m_opacite = 1.0;
};

void changerPageEnFondu(QStackedWidget *pages, const std::function<void()> &changer, int ms = 260)
{
    QWidget *avant = pages->currentWidget();
    if (!avant || !pages->isVisible()) { changer(); return; }
    const QPixmap photo = avant->grab();
    changer();
    if (pages->currentWidget() == avant) return;      // même page : pas de transition
    auto *calque = new CalqueFondu(photo, pages);
    calque->show();
    calque->raise();
    auto *a = new QVariantAnimation(calque);
    a->setDuration(ms);
    a->setStartValue(1.0);
    a->setEndValue(0.0);
    a->setEasingCurve(QEasingCurve::InOutQuad);
    QObject::connect(a, &QVariantAnimation::valueChanged, calque,
                     [calque](const QVariant &v) { calque->setOpacite(v.toDouble()); });
    QObject::connect(a, &QVariantAnimation::finished, calque, &QObject::deleteLater);
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

// Confirmation visuelle : la ligne de l'agent ajouté ou modifié s'allume en
// orange clair, puis revient doucement à sa couleur normale.
// Icônes des actions du tableau, dessinées en vectoriel (nettes sur tous les écrans)
QIcon iconeAction(const QString &type, const QColor &couleur)
{
    QPixmap pm(40, 40);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QPen pen(couleur, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    if (type == "voir") {                       // œil
        QPainterPath oeil;
        oeil.moveTo(2, 10);
        oeil.quadTo(10, 2, 18, 10);
        oeil.quadTo(10, 18, 2, 10);
        p.drawPath(oeil);
        p.setBrush(couleur);
        p.drawEllipse(QPointF(10, 10), 2.6, 2.6);
    } else if (type == "modifier") {            // crayon
        p.save();
        p.translate(10, 10);
        p.rotate(-45);
        p.drawRect(QRectF(-6.5, -2.4, 11, 4.8));
        QPainterPath pointe;
        pointe.moveTo(4.5, -2.4);
        pointe.lineTo(8.5, 0);
        pointe.lineTo(4.5, 2.4);
        p.drawPath(pointe);
        p.restore();
        p.drawLine(QPointF(3, 17.5), QPointF(17, 17.5));
    } else {                                    // corbeille
        p.drawLine(QPointF(3.5, 5), QPointF(16.5, 5));
        p.drawLine(QPointF(8, 5), QPointF(8.5, 2.8));
        p.drawLine(QPointF(8.5, 2.8), QPointF(11.5, 2.8));
        p.drawLine(QPointF(11.5, 2.8), QPointF(12, 5));
        QPainterPath bac;
        bac.moveTo(5, 5);
        bac.lineTo(6, 17.5);
        bac.lineTo(14, 17.5);
        bac.lineTo(15, 5);
        p.drawPath(bac);
        p.drawLine(QPointF(8.5, 8), QPointF(8.8, 14.5));
        p.drawLine(QPointF(11.5, 8), QPointF(11.2, 14.5));
    }
    return QIcon(pm);
}

void surlignerLigne(QTableWidget *t, const QString &id)
{
    int ligne = -1;
    for (int r = 0; r < t->rowCount(); ++r)
        if (t->item(r, 0) && t->item(r, 0)->text() == id) { ligne = r; break; }
    if (ligne < 0) return;
    t->scrollToItem(t->item(ligne, 0));

    const int nbCol = t->columnCount() - 1;   // colonnes texte (la dernière contient les icônes)
    QList<QColor> origine;
    for (int c = 0; c < nbCol; ++c) {
        const QBrush b = t->item(ligne, c)->background();
        origine << (b.style() == Qt::NoBrush ? t->palette().base().color() : b.color());
    }
    const QColor surbrillance("#fde7b0");

    QPointer<QTableWidget> tp(t);
    auto *a = new QVariantAnimation(t);
    a->setDuration(1600);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::InQuad);
    auto appliquer = [tp, ligne, id, origine, surbrillance, nbCol](double v, bool fin) {
        if (!tp || ligne >= tp->rowCount() || !tp->item(ligne, 0)
            || tp->item(ligne, 0)->text() != id) return;   // le tableau a changé entre-temps
        for (int c = 0; c < nbCol; ++c) {
            const QColor o = origine[c];
            const QColor m(int(surbrillance.red()   + (o.red()   - surbrillance.red())   * v),
                           int(surbrillance.green() + (o.green() - surbrillance.green()) * v),
                           int(surbrillance.blue()  + (o.blue()  - surbrillance.blue())  * v));
            if (fin && c < 5) tp->item(ligne, c)->setBackground(QBrush());   // fond d'origine
            else              tp->item(ligne, c)->setBackground(fin ? o : m);
        }
    };
    QObject::connect(a, &QVariantAnimation::valueChanged, t,
                     [appliquer](const QVariant &v) { appliquer(v.toDouble(), false); });
    QObject::connect(a, &QVariantAnimation::finished, t, [appliquer] { appliquer(1.0, true); });
    appliquer(0.0, false);
    QTimer::singleShot(250, a, [a] { a->start(QAbstractAnimation::DeleteWhenStopped); });
}

// ----------------------------------------------------------------------------
//  Graphiques
// ----------------------------------------------------------------------------
struct Seg {
    QString label;
    int     n;
    QColor  color;
};

// Graphique en barres verticales, animé.
// Chaque barre = un libellé, une valeur et une couleur
// (ex. charge de travail par agent, ou nombre d'agents par disponibilité).
struct Barre {
    QString libelle;
    int     valeur;
    QColor  couleur;
};

class BarChart : public QWidget
{
public:
    explicit BarChart(const QList<Barre> &barres, QWidget *parent = nullptr)
        : QWidget(parent), m_barres(barres)
    {
        setMinimumHeight(250);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        animerProgression(this, &m_prog, 900, 250);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const int n = int(m_barres.size());
        if (n == 0) { p.drawText(rect(), Qt::AlignCenter, "Aucune donnée"); return; }

        int max = 1;
        for (const Barre &b : m_barres) max = std::max(max, b.valeur);

        const int top = 26, bottom = 30;
        const int baseY = height() - bottom;
        const int hMax  = baseY - top;
        const double slot = double(width()) / n;
        const int barW = int(std::min(40.0, slot * 0.55));
        const QFont base = font();
        const double ps = base.pointSizeF() > 0 ? base.pointSizeF() : 9.0;

        for (int i = 0; i < n; ++i) {
            const Barre &b = m_barres[i];
            const int h = std::max(2, int(hMax * b.valeur / max * m_prog));
            const int x = int(slot * i + (slot - barW) / 2.0);

            QLinearGradient g(0, baseY - h, 0, baseY);
            g.setColorAt(0, b.couleur.lighter(115));
            g.setColorAt(1, b.couleur.darker(140));
            p.setPen(Qt::NoPen);
            p.setBrush(g);
            p.drawRoundedRect(QRect(x, baseY - h, barW, h), 3, 3);

            QFont bf = base; bf.setBold(true);
            p.setFont(bf);
            p.setPen(QColor("#222222"));
            p.drawText(QRect(int(slot * i), baseY - h - 20, int(slot), 18),
                       Qt::AlignCenter, QString::number(qRound(b.valeur * m_prog)));

            QFont sf = base; sf.setPointSizeF(std::max(7.0, ps - 1.5));
            p.setFont(sf);
            p.setPen(QColor("#777777"));
            const QString nm = QFontMetrics(sf).elidedText(b.libelle, Qt::ElideRight, int(slot) - 4);
            p.drawText(QRect(int(slot * i), baseY + 6, int(slot), 18), Qt::AlignCenter, nm);
        }
        p.setPen(QColor("#e4e0da"));
        p.drawLine(0, baseY, width(), baseY);
    }

private:
    QList<Barre> m_barres;
    double m_prog = 0.0;
};

// Barre horizontale segmentée (répartitions), animée
class StackBar : public QWidget
{
public:
    explicit StackBar(const QList<Seg> &segs, QWidget *parent = nullptr)
        : QWidget(parent), m_segs(segs)
    {
        setFixedHeight(26);
        setMinimumWidth(100);
        animerProgression(this, &m_prog, 800, 300);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath path;
        path.addRoundedRect(QRectF(rect()), 6, 6);
        p.setClipPath(path);
        p.fillRect(rect(), QColor("#f1efec"));
        int total = 0;
        for (const Seg &s : m_segs) total += s.n;
        if (total <= 0) return;
        const double W = width() * m_prog;
        double x = 0;
        for (const Seg &s : m_segs) {
            const double w = W * double(s.n) / total;
            p.fillRect(QRectF(x, 0, w + 1, height()), s.color);
            x += w;
        }
    }

private:
    QList<Seg> m_segs;
    double m_prog = 0.0;
};

QFrame *nouvelleCarte(QVBoxLayout **out)
{
    auto *f = new QFrame;
    f->setObjectName("card");
    auto *l = new QVBoxLayout(f);
    l->setContentsMargins(22, 18, 22, 18);
    l->setSpacing(4);
    *out = l;
    return f;
}

QLabel *etiquette(const QString &txt, const QString &objName)
{
    auto *l = new QLabel(txt);
    l->setObjectName(objName);
    return l;
}

// Carte de chiffre clé avec compteur animé
QFrame *carteKpi(int n, const QString &txt, const QString &couleur, int delai = 0)
{
    QVBoxLayout *l = nullptr;
    QFrame *f = nouvelleCarte(&l);
    auto *num = new QLabel("0");
    num->setStyleSheet(QString("font-size:26px;font-weight:bold;color:%1;").arg(couleur));
    l->addWidget(num);
    l->addWidget(etiquette(txt, "sous"));

    auto *a = new QVariantAnimation(num);
    a->setStartValue(0);
    a->setEndValue(n);
    a->setDuration(700);
    a->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(a, &QVariantAnimation::valueChanged, num,
                     [num](const QVariant &v) { num->setText(QString::number(v.toInt())); });
    QTimer::singleShot(delai, a, [a] { a->start(QAbstractAnimation::DeleteWhenStopped); });
    return f;
}

QString legendeHtml(const QList<Seg> &segs)
{
    QStringList parts;
    for (const Seg &s : segs)
        parts << QString("<span style='color:%1;font-size:15px'>&#9679;</span>&nbsp;%2&nbsp;(%3)")
                     .arg(s.color.name(), s.label).arg(s.n);
    return parts.join("&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;");
}

void ajouterDistribution(QVBoxLayout *l, const QString &titre, const QString &sous,
                         const QList<Seg> &segs, const QString &vide)
{
    l->addWidget(etiquette(titre, "h3"));
    l->addWidget(etiquette(sous, "sous"));
    l->addSpacing(8);
    if (segs.isEmpty()) {
        l->addWidget(etiquette(vide, "sous"));
        return;
    }
    l->addWidget(new StackBar(segs));
    l->addSpacing(6);
    auto *lg = new QLabel(legendeHtml(segs));
    lg->setWordWrap(true);
    l->addWidget(lg);
}

// En-tête commun des pages secondaires (fil d'Ariane + titre + sous-titre)
QVBoxLayout *enTetePage(const QString &page, const QString &titre, const QString &sous)
{
    auto *left = new QVBoxLayout;
    left->setSpacing(2);
    left->addWidget(new QLabel(QString("<span style='color:#777'>Personnel&nbsp;&nbsp;›&nbsp;&nbsp;</span>"
                                       "<b style='color:#b3211c'>%1</b>").arg(page)));
    left->addWidget(etiquette(titre, "titre"));
    left->addWidget(etiquette(sous, "sous"));
    return left;
}

const char *STYLE = R"(
QWidget { color: #222; }
QComboBox QFrame { background: white; }
QComboBox QAbstractItemView { background: white; color: #222;
    selection-background-color: #ffe5e7; selection-color: #64131d; }
QTableWidget { color: #222; }
QCalendarWidget QWidget { color: #222; background: white; }
QMainWindow, #main { background: #f4f2ef; }
#statsRoot { background: #f4f2ef; }
#sidebar { background: qlineargradient(x1:0, y1:0, x2:0, y2:1,
    stop:0 #27050c, stop:0.32 #59101a, stop:0.68 #a71928, stop:1 #d53d39); }
#sidebar QPushButton { color: white; background: transparent; border: 1px solid transparent;
    border-radius: 10px; text-align: left; padding: 10px 16px; margin: 0 12px; font-size: 14px; }
#sidebar QPushButton:hover { background: rgba(255,255,255,0.14); border: 1px solid #cf7780; }
#sidebar QPushButton:checked { background: white; color: #981a27; font-weight: bold;
    border: 2px solid #f1bec4; }
#sidebar QLabel#acteur { color: rgba(255,255,255,0.85); font-size: 12px; padding: 0 22px; }
#sidebar QPushButton#deco { color: white; border: 1px solid rgba(255,255,255,0.6); border-radius: 6px;
    margin: 10px 22px 0 22px; padding: 7px; text-align: center; font-size: 13px; }
#sidebar QPushButton#deco:hover { background: rgba(255,255,255,0.18); }
#aVenir { font-size: 18px; color: #777; }
#logo { background: white; border-radius: 75px; }
#titre { font-size: 26px; font-weight: bold; color: #222; }
#sous { color: #777; }
#card { background: white; border: 1px solid #e4e0da; border-radius: 10px; }
#card QLabel { background: transparent; }
#h3 { font-size: 16px; font-weight: bold; }
QLabel[champ="true"] { color: #302934; font-size: 12px; font-weight: 700; }
QLineEdit, QComboBox, QDateEdit { background: #fbfbfc; color: #302934; border: 2px solid #dfe2e7;
    border-radius: 9px; padding: 5px 8px; min-height: 20px; }
QLineEdit:focus, QComboBox:focus, QDateEdit:focus { border: 2px solid #bd1e2c; background: white; }
#titreForm { color: #981a27; font-size: 20px; font-weight: 800; }
#sousForm { color: #777984; font-size: 12px; }
QPushButton#primaire, QPushButton#contourForm, QPushButton#reinit {
    border-radius: 10px; padding: 9px 14px; font-weight: 700; }
QPushButton#primaire { color: white; background: #b51c2a; border: 2px solid #8f1420; }
QPushButton#primaire:hover { background: #cf2635; }
QPushButton#primaire:disabled { background: #e3a9af; border: 2px solid #d9959c; color: white; }
QPushButton#contourForm { color: #a61725; background: white; border: 2px solid #c94d59; }
QPushButton#contourForm:hover { background: #fff1f2; }
QPushButton#contourForm:disabled { color: #c9a3a7; border: 2px solid #ead0d3; }
QPushButton#reinit { color: #981a27; background: #fff0f1; border: 2px solid #e0a3aa; }
QPushButton#reinit:hover { background: #f9dce0; }
QHeaderView { background: #5b1722; border: none; }
QComboBox:disabled { color: #aaa; }
#certRow { background: #faf9f7; border: 1px solid #e4e0da; border-radius: 8px; }
#certRow QLabel { background: transparent; }
#certRow QLineEdit, #certRow QDateEdit { background: white; }
QPushButton { background: white; border: 1px solid #e4e0da; border-radius: 6px; padding: 8px 14px; }
QPushButton:hover { background: #fbf7f1; border: 1px solid #f2a10c; }
QPushButton:pressed { background: #f3ece2; }
QPushButton:disabled { color: #aaa; }
QPushButton#orange { background: #f2a10c; border: none; font-weight: bold; color: #222; }
QPushButton#orange:hover { background: #ffb52e; }
QPushButton#orange:pressed { background: #d98e00; }
QPushButton#rouge  { background: #b3211c; border: none; font-weight: bold; color: white; }
QPushButton#rouge:hover { background: #d02a24; }
QPushButton#rouge:disabled { background: #d9a09d; }
QPushButton#retour { color: #b3211c; font-weight: bold; border: 1px solid #e8b4b1; }
QPushButton#secondaire { background: white; color: #b3211c; font-weight: bold;
    border: 1px solid #e8b4b1; border-radius: 6px; padding: 8px 14px; }
QPushButton#secondaire:hover { background: #fbe4e2; }
QPushButton#contour { background: white; color: #b3211c; font-weight: bold;
    border: 1px solid #e8b4b1; border-radius: 6px; padding: 6px 14px; }
QPushButton#contour:hover { background: #b3211c; color: white; border: 1px solid #b3211c; }
QPushButton#lienAjout { background: transparent; border: none; color: #b3211c;
    font-weight: bold; padding: 2px 0; text-align: right; }
QPushButton#lienAjout:hover { color: #7a1512; text-decoration: underline; }
QToolButton#danger { color: #b3211c; }
QToolButton#danger:hover { background: #fbe4e2; border: 1px solid #b3211c; }
#zoneCerts { background: transparent; border: 1px dashed #e0d6d3; border-radius: 8px; }
QStatusBar { background: white; color: #6b645d; border-top: 1px solid #e8e2dc; }
QPushButton#retour:hover { background: #fbe4e2; }
QToolButton { background: white; border: 1px solid #e4e0da; border-radius: 6px; padding: 4px 8px; }
QToolButton:hover { background: #fdf3e1; border: 1px solid #f2a10c; }
QTableWidget { background: white; alternate-background-color: #fbf7f8;
    border: 1px solid #e4e6ea; border-radius: 10px; gridline-color: #eceef1;
    selection-background-color: #ffe5e7; selection-color: #302934; }
QTableWidget::item:hover { background: #fff1f2; }
QHeaderView::section { color: white; background: #5b1722; border: none;
    border-right: 1px solid #762834; padding: 12px 5px; font-size: 11px; font-weight: 700; }
QToolButton#tableAction { color: #9e1724; background: #fff4f5; border: 1px solid #efc9cd;
    border-radius: 7px; padding: 3px; }
QToolButton#tableAction:hover { background: #f6d6da; }
QToolButton#tableDelete { color: white; background: #8f1420; border: 1px solid #74101a;
    border-radius: 7px; padding: 3px; }
QToolButton#tableDelete:hover { background: #c1121f; }
#alerte { background: #fff5f4; border: 2px solid #f2c7c2; border-radius: 14px; }
#alerteInfo { background: #f3f8fd; border: 2px solid #c9dcf2; border-radius: 14px; }
#alerte QLabel, #alerteInfo QLabel { background: transparent; }
#alerte QLabel#pastille { color: #f2a10c; font-size: 26px; }
#alerteInfo QLabel#pastilleInfo { background: #2f6fb3; color: white; border-radius: 12px; font-weight: bold; }
#alerte QPushButton { color: white; background: #b51c2a; border: 2px solid #8f1420;
    border-radius: 10px; padding: 8px 14px; font-weight: 700; }
#alerte QPushButton:hover { background: #cf2635; }
#alerteInfo QPushButton { color: #1f4f8a; background: white; border: 2px solid #9dbde3;
    border-radius: 10px; padding: 8px 14px; font-weight: 700; }
#alerteInfo QPushButton:hover { background: #e8f1fb; }
#erreur { color: #b3211c; font-size: 12px; }
QLabel#erreurChamp { color: #c62828; font-size: 11px; font-weight: 600; padding: 0 2px; }
QLineEdit[invalide="true"], QComboBox[invalide="true"], QDateEdit[invalide="true"] {
    border: 2px solid #c62828; background: #fff5f5; }
#badgeUrgent { background: #fbe4e2; color: #b3211c; border-radius: 6px; padding: 2px 8px; font-weight: bold; }
#badgeNormal { background: #fdebd0; color: #a86200; border-radius: 6px; padding: 2px 8px; font-weight: bold; }
#badgeOk { background: #dff3e5; color: #1e7a3c; border-radius: 6px; padding: 2px 8px; font-weight: bold; }
QStatusBar { background: white; color: #555; border-top: 1px solid #e4e0da; }
)";

} // namespace

// ============================================================================
//  Construction
// ============================================================================
FireStation::FireStation(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("USPC — Gestion du personnel");
    setWindowIcon(QIcon(":/logo_USPC.png"));
    setStyleSheet(STYLE);
    chargerDonnees();
    chargerSessions();

    auto *central = new QWidget;
    central->setObjectName("main");
    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(creerSidebar());

    pages = new QStackedWidget;

    // Page 0 : formulaire + liste
    auto *page0 = new QWidget;
    auto *content = new QVBoxLayout(page0);
    content->setContentsMargins(22, 20, 22, 20);
    content->setSpacing(10);

    // En-tête : titre + sous-titre à gauche, actions secondaires à droite
    auto *bar = new QHBoxLayout;
    auto *blocTitre = new QVBoxLayout;
    blocTitre->setSpacing(2);
    blocTitre->addWidget(etiquette("Gestion du personnel", "titre"));
    blocTitre->addWidget(etiquette("Effectif de l'unité, disponibilités, certifications et planning de garde", "sous"));
    bar->addLayout(blocTitre, 1);
    cbTri = new QComboBox;   // placé dans la barre du tableau (creerListe)
    cbTri->addItems(CRITERES_TRI);
    auto *btnPdf = new QPushButton("Planning de garde (PDF)");
    auto *btnStats = new QPushButton("Statistiques");
    auto *btnForm = new QPushButton("Formations recommandées");
    auto *btnSms = new QPushButton("Journal SMS");
    // Scénario Arduino : le pointage se fait directement sur cette page
    btnLecteur = new QPushButton("Lecteur de cartes : désactivé");
    btnLecteur->setToolTip("Activer le lecteur RFID : chaque carte passée enregistre "
                           "l'entrée ou la sortie de l'agent");
    for (QPushButton *b : {btnStats, btnForm, btnSms, btnPdf, btnLecteur}) {
        b->setObjectName("secondaire");
        b->setCursor(Qt::PointingHandCursor);
        bar->addWidget(b, 0, Qt::AlignBottom);
    }
    content->addLayout(bar);
    content->addSpacing(6);

    auto *corps = new QHBoxLayout;
    corps->setSpacing(16);
    corps->addWidget(creerFormulaire(), 0);   // le formulaire occupe toute la hauteur
    corps->addWidget(creerListe(), 1);
    content->addLayout(corps, 1);
    pages->addWidget(page0);

    // Page 1 : statistiques (reconstruite à chaque ouverture)
    statsScroll = new QScrollArea;
    statsScroll->setWidgetResizable(true);
    statsScroll->setFrameShape(QFrame::NoFrame);
    pages->addWidget(statsScroll);

    // Page 2 : formations recommandées (reconstruite à chaque ouverture)
    formScroll = new QScrollArea;
    formScroll->setWidgetResizable(true);
    formScroll->setFrameShape(QFrame::NoFrame);
    pages->addWidget(formScroll);

    // Page 3 : module d'un coéquipier (affiché après l'intégration)
    lblAVenir = new QLabel;
    lblAVenir->setObjectName("aVenir");
    lblAVenir->setAlignment(Qt::AlignCenter);
    pages->addWidget(lblAVenir);

    // Page 4 : module Incidents (coequipiere)
    pageIncidents = creerModuleIncidents();
    pages->addWidget(pageIncidents);

    root->addWidget(pages, 1);
    setCentralWidget(central);
    statusBar()->setSizeGripEnabled(false);

    connect(btnPdf,   &QPushButton::clicked, this, &FireStation::exporterPdf);
    connect(btnStats, &QPushButton::clicked, this, &FireStation::afficherStats);
    connect(btnForm,  &QPushButton::clicked, this, &FireStation::afficherFormations);
    connect(btnSms,   &QPushButton::clicked, this, &FireStation::afficherJournalSms);
    connect(btnLecteur, &QPushButton::clicked, this, &FireStation::basculerLecteur);
    // Message de l'Arduino ("BADGE:<numéro>") -> pointage ou affectation de la carte
    connect(m_arduinoEntree.getserial(), &QSerialPort::readyRead, this, &FireStation::lireCarte);
    connect(navPersonnel, &QPushButton::clicked, this, [this] { allerPage(0); });
    connect(cbTri, &QComboBox::currentTextChanged, this, [this] { rafraichir(); });

    reinitialiser();
    // Résultat de chaque envoi réel de SMS, ajouté au Journal SMS
    connect(&m_sms, &SmsGateway::termine, this,
            [this](bool ok, const QString &numero, const QString &detail) {
                const QString h = QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm");
                m_journalSms.prepend(ok ? QString("[%1] ✔ SMS réellement envoyé à %2 (%3)").arg(h, numero, detail)
                                        : QString("[%1] ✖ SMS non envoyé à %2 : %3").arg(h, numero, detail));
                statusBar()->showMessage(ok ? "✔  SMS envoyé à " + numero
                                            : "✖  SMS non envoyé : " + detail, 8000);
            });
    verifierEcheancesSms();     // Innovation 1 : SMS automatiques au démarrage
    rafraichir();
}

QWidget *FireStation::creerSidebar()
{
    auto *side = new QWidget;
    side->setObjectName("sidebar");
    side->setFixedWidth(210);
    auto *l = new QVBoxLayout(side);
    l->setContentsMargins(0, 18, 0, 18);
    l->setSpacing(0);

    // Logo animé (flamme + gyrophares en boucle)
    auto *logo = new LogoAnime(":/logo_USPC.png", false, true);   // net, dessiné par Qt
    logo->setFixedSize(150, 150);
    l->addWidget(logo, 0, Qt::AlignHCenter);
    l->addSpacing(20);

    // Un bouton par module validé ; ils sont affichés ou masqués selon le rôle
    for (const QString &t : MODULES) {
        auto *b = new QPushButton(t);
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setChecked(t == "Personnel");
        b->setCursor(Qt::PointingHandCursor);
        if (t == "Personnel") navPersonnel = b;
        else if (t == "Incidents")
            connect(b, &QPushButton::clicked, this, [this] { allerPage(4); });
#ifdef AVEC_VEHICULES
        else if (t == "Véhicules")
            connect(b, &QPushButton::clicked, this, [this] {
                if (!pageVehicules) {                    // cree a la premiere ouverture
                    pageVehicules = new vehicules;
                    pageVehicules->setWindowFlags(Qt::Widget);
                    pages->addWidget(pageVehicules);
                }
                pageVehicules->setUtilisateur(m_nomConnecte, m_roleConnecte);
                changerPageEnFondu(pages, [this] { pages->setCurrentWidget(pageVehicules); });
            });
#endif
        else if (t == "Formations")
            connect(b, &QPushButton::clicked, this, [this] {
                if (!pageFormations) {
                    pageFormations = new FormationsWindow;
                    pageFormations->setWindowFlags(Qt::Widget);
                    pages->addWidget(pageFormations);
                }
                changerPageEnFondu(pages, [this] { pages->setCurrentWidget(pageFormations); });
            });
        else if (t == "Équipements")
            connect(b, &QPushButton::clicked, this, [this] {
                if (!pageEquipements) {                    // cree a la premiere ouverture
                    pageEquipements = new smart;
                    pageEquipements->setWindowFlags(Qt::Widget);
                    pages->addWidget(pageEquipements);
                }
                pageEquipements->setUtilisateur(m_nomConnecte, m_roleConnecte);
                changerPageEnFondu(pages, [this] { pages->setCurrentWidget(pageEquipements); });
            });
        else connect(b, &QPushButton::clicked, this, [this, t] {
                lblAVenir->setText(QString("Module %1\n\n(ajouté lors de l'intégration)").arg(t));
                allerPage(3);
            });
        m_boutonsModules.insert(t, b);
        l->addWidget(b);
    }
    l->addStretch();

    // Utilisateur connecté + déconnexion
    lblActeur = new QLabel;
    lblActeur->setObjectName("acteur");
    l->addWidget(lblActeur);
    auto *btnDeco = new QPushButton("Se déconnecter");
    btnDeco->setObjectName("deco");
    btnDeco->setCursor(Qt::PointingHandCursor);
    connect(btnDeco, &QPushButton::clicked, this, &FireStation::deconnexion);
    l->addWidget(btnDeco);
    return side;
}

QWidget *FireStation::creerFormulaire()
{
    auto *card = new QFrame;
    m_carteFormulaire = card;
    card->setObjectName("card");
    card->setFixedWidth(350);
    auto *externe = new QVBoxLayout(card);
    externe->setContentsMargins(0, 0, 0, 0);
    externe->setSpacing(0);
    // Le formulaire prend toute la hauteur de la page ; la barre de défilement
    // n'apparaît que sur un très petit écran.
    auto *defil = new QScrollArea;
    defil->setWidgetResizable(true);
    defil->setFrameShape(QFrame::NoFrame);
    defil->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    defil->viewport()->setObjectName("vpForm");
    auto *interieur = new QWidget;
    interieur->setObjectName("formInterieur");
    defil->viewport()->setStyleSheet("QWidget#vpForm, QWidget#formInterieur { background: transparent; }");
    auto *l = new QVBoxLayout(interieur);
    l->setContentsMargins(16, 14, 16, 14);
    l->setSpacing(4);
    defil->setWidget(interieur);
    externe->addWidget(defil, 1);

    // Message d'erreur sous un champ (caché tant qu'il n'y a pas d'erreur)
    auto sousErreur = [this](QVBoxLayout *col, QWidget *champ) {
        auto *e = new QLabel;
        e->setObjectName("erreurChamp");
        e->setWordWrap(true);
        e->hide();
        col->addWidget(e);
        m_erreursChamps.insert(champ, e);
    };

    lblFormTitle = new QLabel("＋ Nouvel agent");
    lblFormTitle->setObjectName("titreForm");
    // Un nom long passe à la ligne au lieu d'élargir le formulaire
    // (sinon la liste du personnel à droite est coupée).
    lblFormTitle->setWordWrap(true);
    l->addWidget(lblFormTitle);
    l->addWidget(etiquette("Saisir les informations de l'agent", "sousForm"));
    l->addSpacing(6);

    auto champ = [&](const QString &t) {
        auto *lb = new QLabel(t);
        lb->setProperty("champ", "true");
        l->addWidget(lb);
    };

    champ("Poste");
    cbPoste = new QComboBox;
    cbPoste->addItems(POSTES);
    l->addWidget(cbPoste);
    sousErreur(l, cbPoste);

    auto *rNom = new QHBoxLayout;
    auto *cNom = new QVBoxLayout, *cPre = new QVBoxLayout;
    edNom = new QLineEdit;    edPrenom = new QLineEdit;
    auto *lN = new QLabel("Nom");    lN->setProperty("champ", "true");
    auto *lP = new QLabel("Prénom"); lP->setProperty("champ", "true");
    cNom->addWidget(lN); cNom->addWidget(edNom);
    cPre->addWidget(lP); cPre->addWidget(edPrenom);
    sousErreur(cNom, edNom);
    sousErreur(cPre, edPrenom);
    cNom->addStretch(); cPre->addStretch();
    rNom->addLayout(cNom); rNom->addLayout(cPre);
    l->addLayout(rNom);
    // Contrôle de saisie : lettres seulement, 50 caractères au plus (VARCHAR2(50))
    const QRegularExpression lettres("[A-Za-zÀ-ÖØ-öø-ÿ' -]{0,50}");
    edNom->setValidator(new QRegularExpressionValidator(lettres, edNom));
    edPrenom->setValidator(new QRegularExpressionValidator(lettres, edPrenom));

    auto *rGr = new QHBoxLayout;
    auto *cG = new QVBoxLayout, *cS = new QVBoxLayout;
    cbGrade = new QComboBox;
    cbGrade->addItems(GRADES);
    cbSpec = new QComboBox;
    cbSpec->addItems(SPECIALITES);
    cbSpec->setMinimumContentsLength(10);
    cbSpec->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto *lG = new QLabel("Grade");      lG->setProperty("champ", "true");
    auto *lS = new QLabel("Spécialité"); lS->setProperty("champ", "true");
    cG->addWidget(lG); cG->addWidget(cbGrade);
    cS->addWidget(lS); cS->addWidget(cbSpec);
    rGr->addLayout(cG, 1); rGr->addLayout(cS, 1);
    l->addLayout(rGr);

    // CIN et téléphone sur la même ligne (le formulaire reste visible en entier)
    auto *rCin = new QHBoxLayout;
    auto *cCin = new QVBoxLayout, *cTel = new QVBoxLayout;
    edCin = new QLineEdit;
    edCin->setPlaceholderText("8 chiffres (ex. 12345678)");
    // Contrôle de saisie : uniquement des chiffres, 8 au plus
    edCin->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,8}"), edCin));
    edTel = new QLineEdit;
    edTel->setPlaceholderText("+216 20 123 456");
    // Contrôle de saisie : chiffres, « + » et espaces seulement
    edTel->setValidator(new QRegularExpressionValidator(QRegularExpression("[+0-9 ]{0,16}"), edTel));
    auto *lC = new QLabel("CIN");             lC->setProperty("champ", "true");
    auto *lT = new QLabel("Téléphone (SMS)"); lT->setProperty("champ", "true");
    cCin->addWidget(lC); cCin->addWidget(edCin);
    cTel->addWidget(lT); cTel->addWidget(edTel);
    sousErreur(cCin, edCin);
    sousErreur(cTel, edTel);
    cCin->addStretch(); cTel->addStretch();
    rCin->addLayout(cCin, 1); rCin->addLayout(cTel, 1);
    l->addLayout(rCin);

    // Carte RFID affectée à l'agent (scénario Arduino : contrôle d'entrée)
    auto *lB = new QLabel("Carte RFID (badge)");
    lB->setProperty("champ", "true");
    l->addWidget(lB);
    auto *rBadge = new QHBoxLayout;
    edBadge = new QLineEdit;
    edBadge->setPlaceholderText("Ex. DB8B1207 — vide = pas de carte");
    // Contrôle de saisie : chiffres hexadécimaux seulement
    edBadge->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9A-Fa-f]{0,20}"), edBadge));
    btnLireBadge = new QPushButton("Lire la carte");
    btnLireBadge->setObjectName("secondaire");
    btnLireBadge->setCursor(Qt::PointingHandCursor);
    btnLireBadge->setToolTip("Passez la carte devant le lecteur pour remplir ce champ");
    rBadge->addWidget(edBadge, 1);
    rBadge->addWidget(btnLireBadge);
    l->addLayout(rBadge);
    sousErreur(l, edBadge);

    // Mot de passe : affiché seulement si le poste a accès à l'application (voir ACCES)
    auto *lblMdp = new QLabel("Mot de passe de connexion");
    lblMdp->setWordWrap(true);   // la liste des accès peut être longue
    lblMdp->setObjectName("lblMdp");
    lblMdp->setProperty("champ", "true");
    l->addWidget(lblMdp);
    edMdp = new QLineEdit;
    edMdp->setEchoMode(QLineEdit::Password);
    edMdp->setPlaceholderText("Laisser vide pour ne pas changer");
    l->addWidget(edMdp);
    sousErreur(l, edMdp);

    champ("Disponibilité");
    cbDispo = new QComboBox;
    cbDispo->addItems(DISPOS);
    l->addWidget(cbDispo);

    // Titre de la zone + lien « Ajouter » sur la même ligne
    auto *teteCerts = new QHBoxLayout;
    auto *lblCerts = new QLabel("Certification");
    lblCerts->setProperty("champ", "true");
    teteCerts->addWidget(lblCerts);
    teteCerts->addStretch();
    auto *bAddC = new QPushButton("+ Ajouter une certification");
    bAddC->setObjectName("lienAjout");
    bAddC->setCursor(Qt::PointingHandCursor);
    bAddC->hide();                 // une seule certification par agent (table AGENT)
    teteCerts->addWidget(bAddC);
    l->addLayout(teteCerts);
    auto *scroll = new QScrollArea;
    scroll->setObjectName("zoneCerts");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setFixedHeight(150);    // une seule certification (+ son message d'erreur)
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // Fond transparent pour la zone seulement (un style sans sélecteur s'appliquerait
    // aussi aux listes déroulantes des certifications, qui deviendraient noires)
    scroll->viewport()->setObjectName("vpCerts");
    scroll->viewport()->setStyleSheet("QWidget#vpCerts, QWidget#boiteCerts { background: transparent; }");
    auto *box = new QWidget;
    box->setObjectName("boiteCerts");
    certsLayout = new QVBoxLayout(box);
    certsLayout->setContentsMargins(6, 6, 6, 6);
    certsLayout->setSpacing(6);
    certsLayout->addStretch();
    scroll->setWidget(box);
    l->addWidget(scroll);

    auto *bas = new QVBoxLayout;               // message général + boutons, sous les champs
    bas->setContentsMargins(0, 6, 0, 0);
    bas->setSpacing(6);
    l->addLayout(bas);

    lblErreur = new QLabel;
    lblErreur->setObjectName("erreur");
    lblErreur->setWordWrap(true);
    bas->addWidget(lblErreur);

    auto *rb = new QHBoxLayout;
    btnAjouter = new QPushButton("＋ Ajouter");
    btnAjouter->setObjectName("primaire");
    btnModifier = new QPushButton("✎ Modifier");
    btnModifier->setObjectName("contourForm");
    auto *btnReset = new QPushButton("↺ Réinitialiser");
    btnReset->setObjectName("reinit");
    for (QPushButton *b : {btnAjouter, btnModifier, btnReset}) b->setCursor(Qt::PointingHandCursor);
    rb->addWidget(btnAjouter); rb->addWidget(btnModifier); rb->addWidget(btnReset);
    bas->addLayout(rb);
    l->addStretch();                           // l'espace libre reste sous les boutons

    connect(cbPoste, &QComboBox::currentTextChanged, this, [this] { onPosteChanged(); });

    // Contrôle de saisie : message quand le validateur refuse un caractère
    auto signaler = [this](QLineEdit *ed, const QString &message) {
        // le message s'affiche sous le champ et disparaît dès qu'on corrige
        connect(ed, &QLineEdit::inputRejected, this, [this, ed, message] { erreurChamp(ed, message); });
        connect(ed, &QLineEdit::textEdited, this, [this, ed] { effacerErreurChamp(ed); });
    };
    signaler(edNom,    "Le nom ne doit contenir que des lettres (50 caractères au plus).");
    signaler(edPrenom, "Le prénom ne doit contenir que des lettres (50 caractères au plus).");
    signaler(edCin,    "Le CIN ne contient que des chiffres (8 au plus).");
    signaler(edTel,    "Le téléphone ne contient que des chiffres, « + » et des espaces.");
    signaler(edBadge,  "Le numéro de carte ne contient que des chiffres et les lettres A à F.");
    // « Lire la carte » : la prochaine carte passée devant le lecteur remplit le champ
    connect(btnLireBadge, &QPushButton::clicked, this, [this] {
        if (!m_arduinoEntree.getserial()->isOpen()) {
            erreurChamp(edBadge, "Activez d'abord le lecteur de cartes (bouton en haut de la page).");
            return;
        }
        effacerErreurChamp(edBadge);
        m_attenteBadge = true;
        btnLireBadge->setText("Passez la carte…");
    });
    connect(edMdp, &QLineEdit::textEdited, this, [this] { effacerErreurChamp(edMdp); });
    connect(cbPoste, &QComboBox::currentTextChanged, this, [this] { effacerErreurChamp(cbPoste); });
    connect(bAddC, &QPushButton::clicked, this, [this] { ajouterCertLigne(); });
    connect(btnAjouter,  &QPushButton::clicked, this, &FireStation::ajouter);
    connect(btnModifier, &QPushButton::clicked, this, &FireStation::modifier);
    connect(btnReset,    &QPushButton::clicked, this, &FireStation::reinitialiser);
    return card;
}

QWidget *FireStation::creerListe()
{
    auto *wrap = new QWidget;
    auto *lw = new QVBoxLayout(wrap);
    lw->setContentsMargins(0, 0, 0, 0);
    lw->setSpacing(10);

    auto *card = new QFrame;
    card->setObjectName("card");
    auto *l = new QVBoxLayout(card);
    l->setContentsMargins(16, 14, 16, 14);

    l->addWidget(etiquette("☰ Liste du personnel", "h3"));
    // Dernier passage de carte devant le lecteur (pointage)
    lblPassage = new QLabel;
    lblPassage->setWordWrap(true);
    lblPassage->hide();
    l->addWidget(lblPassage);

    auto *rf = new QHBoxLayout;
    rf->addWidget(new QLabel("Rechercher par"));
    cbCritere = new QComboBox;
    cbCritere->addItems(CRITERES_RECHERCHE);
    rf->addWidget(cbCritere);
    edRecherche = new QLineEdit;
    edRecherche->setPlaceholderText("Saisir le CIN…");
    cbFiltrePoste = new QComboBox;
    cbFiltrePoste->addItem("Tous les postes");
    cbFiltrePoste->addItems(POSTES);
    rf->addWidget(edRecherche, 1);
    rf->addWidget(cbFiltrePoste);
    rf->addSpacing(8);
    rf->addWidget(new QLabel("Trier par"));
    rf->addWidget(cbTri);
    l->addLayout(rf);

    // id_agent (clé primaire) n'est pas affiché : l'utilisateur identifie l'agent par son CIN
    // Toutes les informations sont affichées, regroupées sur deux lignes par case
    tblAgents = new QTableWidget(0, 7);
    tblAgents->setHorizontalHeaderLabels({"CIN", "AGENT", "POSTE · GRADE · SPÉCIALITÉ",
                                          "CERTIFICATION", "DISPONIBILITÉ", "PRÉSENCE", "ACTIONS"});
    tblAgents->verticalHeader()->hide();
    tblAgents->setShowGrid(true);
    new CoinsArrondis(tblAgents, 10);
    tblAgents->setAlternatingRowColors(true);
    tblAgents->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
    tblAgents->horizontalHeader()->setHighlightSections(false);
    tblAgents->setMouseTracking(true);
    tblAgents->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tblAgents->setSelectionBehavior(QAbstractItemView::SelectRows);
    tblAgents->setWordWrap(true);
    tblAgents->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    for (int c : {0, 4, 6})   // colonnes courtes : largeur du contenu
        tblAgents->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    l->addWidget(tblAgents, 1);
    lw->addWidget(card, 1);

    auto *zone = new QWidget;
    alertesLayout = new QVBoxLayout(zone);
    alertesLayout->setContentsMargins(0, 0, 0, 0);
    alertesLayout->setSpacing(8);
    lw->addWidget(zone);

    connect(edRecherche, &QLineEdit::textChanged, this, [this] { rafraichir(); });
    connect(cbFiltrePoste, &QComboBox::currentTextChanged, this, [this] { rafraichir(); });
    connect(cbCritere, &QComboBox::currentTextChanged, this, [this](const QString &c) {
        edRecherche->setPlaceholderText(c == "CIN"       ? "Saisir le CIN…"
                                        : c == "Nom"       ? "Saisir le nom…"
                                        : c == "Téléphone" ? "Saisir le numéro de téléphone…"
                                                           : "Saisir la certification (ex. PSE1)…");
        rafraichir();
    });
    return wrap;
}

void FireStation::allerPage(int index)
{
    changerPageEnFondu(pages, [this, index] {   // fondu enchaîné entre les pages
        pages->setCurrentIndex(index);
        pages->currentWidget()->update();
    });
}

// ============================================================================
//  Page Statistiques
// ============================================================================
QWidget *FireStation::creerStatsWidget()
{
    auto *root = new QWidget;
    root->setObjectName("statsRoot");
    auto *v = new QVBoxLayout(root);
    v->setContentsMargins(24, 20, 24, 20);
    v->setSpacing(14);

    // --- en-tête
    auto *head = new QHBoxLayout;
    head->addLayout(enTetePage("Statistiques", "Statistiques — Gestion du personnel",
                               "Charge de travail, disponibilité et répartition de l'effectif"), 1);
    m_btnStatsRetour = new QPushButton("‹ Retour à la liste");
    m_btnStatsRetour->setObjectName("retour");
    m_btnStatsExport = new QPushButton("↓ Exporter en PDF");
    head->addWidget(m_btnStatsRetour, 0, Qt::AlignTop);
    head->addWidget(m_btnStatsExport, 0, Qt::AlignTop);
    v->addLayout(head);
    connect(m_btnStatsRetour, &QPushButton::clicked, this, [this] { allerPage(0); });
    connect(m_btnStatsExport, &QPushButton::clicked, this, &FireStation::exporterStatsPdf);

    // --- calculs à partir des données
    const int total = int(m_agents.size());
    int nDispo = 0, nInterv = 0, nIndispo = 0, nOp = 0;
    for (const FicheAgent &a : m_agents) {
        if (a.dispo == "Disponible") ++nDispo;
        else if (a.dispo == "En intervention") ++nInterv;
        else ++nIndispo;
        if (estOperationnel(a.poste)) ++nOp;
    }
    QList<FicheAgent> tri = m_agents;
    std::stable_sort(tri.begin(), tri.end(),
                     [](const FicheAgent &x, const FicheAgent &y) { return x.mois > y.mois; });

    // --- cartes de chiffres (compteurs animés, apparition en cascade)
    auto *kp = new QHBoxLayout;
    kp->setSpacing(12);
    QList<QFrame *> kpis = {
                             carteKpi(total,    "Effectif total",                       "#b3211c", 100),
                             carteKpi(nDispo,   "Disponibles",                          "#1e8e5a", 180),
                             carteKpi(nInterv,  "En intervention",                      "#c46a00", 260),
                             carteKpi(nIndispo, "Indisponibles (repos, congé, formation)", "#777777", 340)};
    for (int i = 0; i < kpis.size(); ++i) {
        kp->addWidget(kpis[i], 1);
        fondu(kpis[i], 400, 80 * i);
    }
    v->addLayout(kp);

    // --- ligne du milieu : graphique + répartitions
    auto *mid = new QHBoxLayout;
    mid->setSpacing(14);

    QVBoxLayout *lc = nullptr;
    QFrame *cChart = nouvelleCarte(&lc);

    // Choix de ce que montre le graphique
    auto *ligneChoix = new QHBoxLayout;
    auto *titreGraph = etiquette("Charge de travail par agent", "h3");
    auto *sousGraph  = etiquette("Nombre d'interventions enregistrées (table INTERVENTION)", "sous");
    auto *cbGraph = new QComboBox;
    cbGraph->addItems({"Charge de travail par agent", "Agents par disponibilité"});
    ligneChoix->addWidget(titreGraph, 1);
    ligneChoix->addWidget(new QLabel("Afficher :"));
    ligneChoix->addWidget(cbGraph);
    lc->addLayout(ligneChoix);
    lc->addWidget(sousGraph);

    // Données des deux graphiques (calculées à partir des agents chargés depuis la base)
    QList<Barre> barresCharge;                 // 1) interventions par agent
    for (const FicheAgent &a : tri)
        barresCharge.append({a.nom + " " + a.prenom.left(1) + ".", a.mois, QColor("#b00000")});
    QList<Barre> barresDispo;                  // 2) nombre d'agents par disponibilité
    for (const QString &d : DISPOS) {
        int nb = 0;
        for (const FicheAgent &a : m_agents) if (a.dispo == d) ++nb;
        barresDispo.append({d, nb, couleurDispo(d)});
    }

    auto *graphes = new QStackedWidget;
    graphes->addWidget(new BarChart(barresCharge));
    graphes->addWidget(new BarChart(barresDispo));
    lc->addWidget(graphes, 1);
    connect(cbGraph, &QComboBox::currentIndexChanged, graphes,
            [graphes, titreGraph, sousGraph](int i) {
                graphes->setCurrentIndex(i);
                titreGraph->setText(i == 0 ? "Charge de travail par agent" : "Agents par disponibilité");
                sousGraph->setText(i == 0 ? "Nombre d'interventions enregistrées (table INTERVENTION)"
                                          : "Disponible, en intervention, en repos, en congé, en formation (table AGENT)");
            });
    mid->addWidget(cChart, 11);

    QList<Seg> gr = {{"Capitaine", 0, QColor("#8b0000")}, {"Lieutenant", 0, QColor("#b00000")},
                     {"Adjudant", 0, QColor("#d43a3a")},  {"Sergent", 0, QColor("#e57373")},
                     {"Caporal", 0, QColor("#f0b0b0")},   {"Agent", 0, QColor("#f8dada")}};
    QList<Seg> sp = {{"Sauvetage-déblaiement", 0, QColor("#1e5fb3")},
                     {"Recherche cynophile", 0, QColor("#3d7fd0")},
                     {"Risques chimiques (NRBC)", 0, QColor("#6fa3e3")},
                     {"Secourisme", 0, QColor("#9fc2ee")},
                     {"Lutte contre l'incendie", 0, QColor("#cfe0f7")}};
    for (const FicheAgent &a : m_agents) {
        if (!estOperationnel(a.poste)) continue;
        for (Seg &s : gr) if (s.label == a.grade)      ++s.n;
        for (Seg &s : sp) if (s.label == a.specialite) ++s.n;
    }
    QList<Seg> grV, spV;
    for (const Seg &s : gr) if (s.n > 0) grV.append(s);
    for (const Seg &s : sp) if (s.n > 0) spV.append(s);
    const QString sur = QString("Sur les %1 agents opérationnels").arg(nOp);

    QVBoxLayout *lr = nullptr;
    QFrame *cRight = nouvelleCarte(&lr);
    ajouterDistribution(lr, "Répartition par grade", sur, grV, "Aucun agent opérationnel.");
    lr->addSpacing(18);
    ajouterDistribution(lr, "Répartition par spécialité", sur, spV, "Aucun agent opérationnel.");
    lr->addStretch();
    mid->addWidget(cRight, 10);
    v->addLayout(mid);
    fondu(cChart, 450, 250);
    fondu(cRight, 450, 330);

    // --- disponibilité de l'effectif
    QList<Seg> dvV;
    for (const QString &d : DISPOS) {
        int n = 0;
        for (const FicheAgent &a : m_agents) if (a.dispo == d) ++n;
        if (n > 0) dvV.append({d, n, couleurDispo(d)});
    }
    QVBoxLayout *ld = nullptr;
    QFrame *cDispo = nouvelleCarte(&ld);
    ajouterDistribution(ld, "Disponibilité de l'effectif", "Répartition actuelle des statuts",
                        dvV, "Aucun agent.");
    v->addWidget(cDispo);
    fondu(cDispo, 450, 420);
    v->addStretch();
    return root;
}

void FireStation::afficherStats()
{
    QWidget *w = creerStatsWidget();
    statsScroll->setWidget(w);   // remplace (et supprime) l'ancienne page
    m_statsContent = w;
    allerPage(1);
}

void FireStation::exporterStatsPdf()
{
    if (!m_statsContent) return;
    const QString path = QFileDialog::getSaveFileName(this, "Exporter les statistiques",
                                                      "statistiques_personnel.pdf", "PDF (*.pdf)");
    if (path.isEmpty()) return;

    // les boutons de navigation ne doivent pas apparaître dans le PDF
    m_btnStatsRetour->hide();
    m_btnStatsExport->hide();

    QWidget *w = m_statsContent;
    QPdfWriter writer(path);
    writer.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Landscape,
                                     QMarginsF(10, 10, 10, 10)));
    QPainter p(&writer);
    const QRect vp = p.viewport();
    const double sc = std::min(double(vp.width()) / w->width(), double(vp.height()) / w->height());
    p.scale(sc, sc);
    w->render(&p);
    p.end();

    m_btnStatsRetour->show();
    m_btnStatsExport->show();
    QMessageBox::information(this, "Export", "Statistiques exportées :\n" + path);
}

// ============================================================================
//  Étape 1 : AFFICHER — les agents sont lus dans la table AGENT (Oracle)
// ============================================================================
void FireStation::chargerAgents()
{
    m_agents.clear();
    QSqlQueryModel *model = m_agentTmp.afficher();      // requête SELECT dans la classe Agent
    if (!m_agentTmp.derniereErreur().isEmpty())
        erreurBase("Affichage", m_agentTmp.derniereErreur());
    for (int r = 0; r < model->rowCount(); ++r) {
        auto v = [&](int c) { return model->data(model->index(r, c)).toString(); };
        FicheAgent a;
        a.id = v(0); a.nom = v(1); a.prenom = v(2); a.poste = v(3); a.grade = v(4);
        a.specialite = v(5); a.tel = v(6); a.dispo = v(7);
        if (!v(8).isEmpty())
            a.certs.append({v(8), QDate::fromString(v(9), "yyyy-MM-dd"),
                            QDate::fromString(v(10), "yyyy-MM-dd")});
        a.mdpHash = v(11);
        a.mois = model->data(model->index(r, 12)).toInt();
        a.cin = v(13);
        a.badge  = v(14);
        a.entree = QDateTime::fromString(v(15), "yyyy-MM-dd HH:mm:ss");
        a.sortie = QDateTime::fromString(v(16), "yyyy-MM-dd HH:mm:ss");
        m_agents.append(a);
    }
    delete model;
}

void FireStation::erreurBase(const QString &action, const QString &detail)
{
    QMessageBox::critical(this, "Base de données",
                          QString("%1 impossible.\n\n%2").arg(action, detail));
}

void FireStation::chargerDonnees()
{
    chargerAgents();
}

// Fiche de l'interface → objet Agent (une certification par agent, comme dans la table)
Agent FireStation::versAgent(const FicheAgent &f) const
{
    Certification c;                      // la certification la plus proche de l'échéance
    for (const Certification &x : f.certs)
        if (c.nom.isEmpty() || x.echeance < c.echeance) c = x;
    Agent agent(f.id, f.nom, f.prenom, f.poste, f.grade, f.specialite, f.tel, f.cin, f.dispo,
                c.nom, c.obtention, c.echeance, f.mdpHash);
    agent.setBadge(f.badge);
    return agent;
}

// ============================================================================
//  Authentification : comptes et droits d'accès
// ============================================================================
QList<Compte> FireStation::comptes() const
{
    QList<Compte> liste;
    for (const FicheAgent &a : m_agents)
        if (!a.mdpHash.isEmpty() && ACCES.contains(a.poste))   // compte actif seulement
            liste.append({a.cin, a.nom + " " + a.prenom, a.poste, a.mdpHash, a.tel});   // identifiant = CIN
    return liste;
}

void FireStation::majUtilisateurConnecte()
{
    // Le nom est relu dans la liste des agents : s'il est modifié, le menu suit
    const int i = indexParId(m_idConnecte);
    if (i < 0) return;
    const FicheAgent &a = m_agents[i];
    lblActeur->setText(QString("Connecté :<br><b>%1</b><br>%2")
                           .arg((a.nom + " " + a.prenom).toHtmlEscaped(), m_roleConnecte));
}

void FireStation::appliquerRole(const QString &identifiant, const QString &nom, const QString &role)
{
    m_idConnecte.clear();                 // identifiant = CIN → id_agent interne
    for (const FicheAgent &a : m_agents)
        if (a.cin == identifiant) m_idConnecte = a.id;
    m_roleConnecte = role;
    m_nomConnecte = nom;
    lblActeur->setText(QString("Connecté :<br><b>%1</b><br>%2").arg(nom.toHtmlEscaped(), role));

    // Menu : seuls les modules autorisés pour ce rôle sont visibles
    const QStringList autorises = ACCES.value(role);
    QPushButton *premier = nullptr;
    for (const QString &m : MODULES) {
        QPushButton *b = m_boutonsModules.value(m);
        b->setVisible(autorises.contains(m));
        if (!premier && autorises.contains(m)) premier = b;
    }

    // Module Personnel : le Responsable RH gère, les autres rôles consultent seulement
    m_lectureSeule = role != "Responsable RH";
    m_carteFormulaire->setVisible(!m_lectureSeule);
    reinitialiser();
    rafraichir();

    if (premier) { premier->setChecked(true); premier->click(); }
    else {
        lblAVenir->setText("Aucun module n'est autorisé pour ce rôle.");
        allerPage(3);
    }
}

// Catalogue des sessions de formation (Innovation 2)
void FireStation::chargerSessions()
{
    const QDate t = QDate::currentDate();
    // ENPC = École Nationale de la Protection Civile
    const QString ENPC  = "ENPC — Jbel Jloud, Tunis";
    const QString ZRIBA = "Centre de formation de Zriba";
    const QString BASE  = "Base de l'USPC — Naassen";
    auto s = [&](QString id, QString cert, QString lieu, int jours, int places) {
        SessionFormation f;
        f.id = id; f.certification = cert; f.lieu = lieu;
        f.date = t.addDays(jours); f.places = places;
        m_sessions.append(f);
    };
    s("SES-01", C_PSE1,  ENPC,  10,  6);
    s("SES-02", C_PSE1,  ZRIBA, 35, 10);
    s("SES-03", C_PSE2,  ENPC,  21,  8);
    s("SES-04", C_SD1,   ZRIBA, 28, 12);
    s("SES-05", C_SD2,   ZRIBA, 45,  6);
    s("SES-06", C_CYNO,  BASE,  18,  4);
    s("SES-07", C_NRBC,  ENPC,  14,  5);
    s("SES-08", C_COND,  ENPC,  30,  6);
    s("SES-09", C_MAINT, ENPC,  40,  4);
    s("SES-10", C_FDF,   ZRIBA, 25, 10);
    s("SES-11", C_GOC,   ENPC,  60,  8);
}

int FireStation::indexParId(const QString &id) const
{
    for (int i = 0; i < m_agents.size(); ++i)
        if (m_agents[i].id == id) return i;
    return -1;
}

// ============================================================================
//  Formulaire
// ============================================================================
void FireStation::onPosteChanged()
{
    const QString poste = cbPoste->currentText();
    cbGrade->setEnabled(aUnGrade(poste));
    cbSpec->setEnabled(estOperationnel(poste));

    // Seuls les postes qui ont des modules dans ACCES utilisent l'application
    const bool acces = ACCES.contains(poste);
    if (auto *lbl = findChild<QLabel *>("lblMdp")) {
        lbl->setVisible(acces);
        lbl->setText(acces ? QString("Mot de passe de connexion — accès : %1")
                                 .arg(ACCES.value(poste).join(", "))
                           : QString("Mot de passe de connexion"));
    }
    edMdp->setVisible(acces);
    if (!acces) { edMdp->clear(); return; }
    const int i = indexParId(m_editingId);
    const bool aDejaUnCompte = i >= 0 && !m_agents[i].mdpHash.isEmpty();
    edMdp->setPlaceholderText(aDejaUnCompte ? "Laisser vide pour garder le mot de passe actuel"
                                            : "Obligatoire — au moins 6 caractères");
}

void FireStation::ajouterCertLigne(const Certification &c)
{
    auto *frame = new QFrame;
    frame->setObjectName("certRow");
    auto *g = new QGridLayout(frame);
    g->setContentsMargins(8, 8, 8, 8);
    g->setHorizontalSpacing(6);
    g->setVerticalSpacing(3);

    auto *nom = new QComboBox;
    nom->setEditable(true);      // liste des certifications connues + saisie libre
    nom->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    nom->setMinimumContentsLength(12);
    QStringList connues;
    for (const SessionFormation &s : m_sessions)
        if (!connues.contains(s.certification)) connues << s.certification;
    nom->addItems(connues);
    nom->setCurrentText(c.nom);
    nom->lineEdit()->setPlaceholderText("Nom de la certification");
    nom->lineEdit()->setMaxLength(80);   // VARCHAR2(80) dans la table AGENT
    g->addWidget(nom, 0, 0, 1, 3);

    auto *l1 = new QLabel("Obtention");
    l1->setProperty("champ", "true");
    auto *l2 = new QLabel("Échéance");
    l2->setProperty("champ", "true");
    g->addWidget(l1, 1, 0);
    g->addWidget(l2, 1, 1);

    auto mk = [](const QDate &d) {
        auto *de = new QDateEdit(d);
        de->setCalendarPopup(true);
        de->setDisplayFormat("dd/MM/yyyy");
        return de;
    };
    auto *obt = mk(c.obtention.isValid() ? c.obtention : QDate::currentDate());
    auto *ech = mk(c.echeance.isValid()  ? c.echeance  : QDate::currentDate().addYears(1));
    g->addWidget(obt, 2, 0);
    g->addWidget(ech, 2, 1);

    auto *del = new QToolButton;
    del->setText("✕");
    del->setToolTip("Retirer cette certification");
    g->addWidget(del, 2, 2);
    g->setColumnStretch(0, 1);
    g->setColumnStretch(1, 1);

    auto *err = new QLabel;                    // message d'erreur des dates
    err->setObjectName("erreurChamp");
    err->setWordWrap(true);
    err->hide();
    g->addWidget(err, 3, 0, 1, 3);
    m_erreursChamps.insert(ech, err);

    connect(del, &QToolButton::clicked, this, [this, frame] { retirerCert(frame); });

    certsLayout->insertWidget(certsLayout->count() - 1, frame);
    fondu(frame, 300);
    CertRow r;
    r.frame = frame; r.nom = nom->lineEdit(); r.obt = obt; r.ech = ech; r.err = err;
    m_certRows.append(r);
    // Contrôle immédiat : l'échéance doit être après la date d'obtention
    connect(obt, &QDateEdit::dateChanged, this, [this, r] { verifierDatesCert(r); });
    connect(ech, &QDateEdit::dateChanged, this, [this, r] { verifierDatesCert(r); });
}

void FireStation::verifierDatesCert(const CertRow &r)
{
    if (r.ech->date() <= r.obt->date())
        erreurChamp(r.ech, "L'échéance doit être après la date d'obtention.");
    else
        effacerErreurChamp(r.ech);
}

void FireStation::erreurChamp(QWidget *champ, const QString &message)
{
    QLabel *e = m_erreursChamps.value(champ);
    if (e) { e->setText(message); e->show(); }
    champ->setProperty("invalide", true);      // bordure rouge (voir le style)
    champ->style()->unpolish(champ);
    champ->style()->polish(champ);
}

void FireStation::effacerErreurChamp(QWidget *champ)
{
    if (QLabel *e = m_erreursChamps.value(champ)) { e->clear(); e->hide(); }
    champ->setProperty("invalide", false);
    champ->style()->unpolish(champ);
    champ->style()->polish(champ);
    // plus aucun champ en erreur : le message général disparaît aussi
    bool reste = false;
    for (QLabel *e : std::as_const(m_erreursChamps)) if (!e->isHidden()) { reste = true; break; }
    if (!reste && lblErreur) lblErreur->clear();
}

void FireStation::effacerErreursChamps()
{
    const QList<QWidget *> champs = m_erreursChamps.keys();
    for (QWidget *c : champs) effacerErreurChamp(c);
    if (lblErreur) lblErreur->clear();
}

void FireStation::retirerCert(QFrame *frame)
{
    for (int i = 0; i < m_certRows.size(); ++i) {
        if (m_certRows[i].frame == frame) {
            m_erreursChamps.remove(m_certRows[i].ech);
            m_certRows.removeAt(i);
            break;
        }
    }
    certsLayout->removeWidget(frame);
    frame->hide();
    frame->deleteLater();
    if (m_certRows.isEmpty()) ajouterCertLigne();   // garder une ligne de saisie vide
}

void FireStation::viderCerts()
{
    for (const CertRow &r : m_certRows) {
        m_erreursChamps.remove(r.ech);        // la ligne va être détruite
        certsLayout->removeWidget(r.frame);
        r.frame->hide();
        r.frame->deleteLater();
    }
    m_certRows.clear();
}

bool FireStation::lireFormulaire(FicheAgent &a, QString &erreur)
{
    effacerErreursChamps();
    bool ok = true;
    // Chaque erreur s'affiche sous son champ ; on vérifie tous les champs
    // pour que l'utilisateur voie toutes les corrections à faire d'un coup.
    auto faute = [&](QWidget *champ, const QString &message) {
        erreurChamp(champ, message);
        if (ok) champ->setFocus();                // curseur sur la première erreur
        ok = false;
    };

    a.nom    = edNom->text().trimmed();
    a.prenom = edPrenom->text().trimmed();
    a.poste  = cbPoste->currentText();
    a.grade      = aUnGrade(a.poste)       ? cbGrade->currentText() : QString();
    a.specialite = estOperationnel(a.poste) ? cbSpec->currentText()  : QString();
    a.tel        = edTel->text().trimmed();
    a.cin        = edCin->text().trimmed();
    a.dispo      = cbDispo->currentText();
    a.badge      = edBadge->text().trimmed().toUpper();

    // Contrôle de saisie : numéro de carte (UID) de 4, 7 ou 10 octets, unique
    if (!a.badge.isEmpty()) {
        if (!QRegularExpression("^([0-9A-F]{8}|[0-9A-F]{14}|[0-9A-F]{20})$").match(a.badge).hasMatch())
            faute(edBadge, "Numéro de carte invalide : 8 caractères (ex. DB8B1207).");
        else if (m_agentTmp.badgeExiste(a.badge, m_editingId))    // contrôle dans la classe Agent
            faute(edBadge, "Cette carte est déjà affectée à un autre agent.");
    }

    if (a.nom.isEmpty())    faute(edNom, "Le nom est obligatoire.");
    if (a.prenom.isEmpty()) faute(edPrenom, "Le prénom est obligatoire.");

    // Contrôle de saisie : CIN de 8 chiffres, unique
    if (!QRegularExpression("^[0-9]{8}$").match(a.cin).hasMatch())
        faute(edCin, "Le CIN doit avoir 8 chiffres.");
    else if (m_agentTmp.cinExiste(a.cin, m_editingId))           // contrôle dans la classe Agent
        faute(edCin, "CIN déjà utilisé.");

    // Contrôle de saisie : numéro tunisien, 8 chiffres, avec ou sans +216.
    // Il est toujours enregistré au même format : +216 XX XXX XXX
    QString chiffres = a.tel;
    chiffres.remove(' ');
    if (chiffres.startsWith("+216")) chiffres = chiffres.mid(4);
    else if (chiffres.startsWith("00216")) chiffres = chiffres.mid(5);
    if (!QRegularExpression("^[0-9]{8}$").match(chiffres).hasMatch()) {
        faute(edTel, "8 chiffres (ex. 20 123 456).");
    } else {
        a.tel = QString("+216 %1 %2 %3").arg(chiffres.left(2), chiffres.mid(2, 3), chiffres.mid(5, 3));
        if (m_agentTmp.telephoneExiste(a.tel, m_editingId))     // contrôle dans la classe Agent
            faute(edTel, "Numéro déjà utilisé.");
    }

    // Contrôle de cohérence : une caserne n'a qu'un seul chef
    if (a.poste == "Chef de caserne" && m_agentTmp.posteExiste(a.poste, m_editingId))
        faute(cbPoste, "Il y a déjà un chef de caserne : une caserne n'a qu'un seul chef.");

    const QString mdp = edMdp->text();
    if (ACCES.contains(a.poste) && mdp.isEmpty()) {
        const int i = indexParId(m_editingId);
        if (i < 0 || m_agents[i].mdpHash.isEmpty())
            faute(edMdp, "Ce poste a accès à l'application : mot de passe obligatoire (6 caractères minimum).");
    }
    if (!mdp.isEmpty() && mdp.size() < 6)
        faute(edMdp, "Le mot de passe doit contenir au moins 6 caractères.");
    a.mdpHash = mdp.isEmpty() ? QString() : PageConnexion::hacher(mdp);   // jamais stocké en clair

    a.certs.clear();
    for (const CertRow &r : m_certRows) {
        Certification c;
        c.nom = r.nom->text().trimmed();
        c.obtention = r.obt->date();
        c.echeance  = r.ech->date();
        if (c.echeance <= c.obtention) {
            faute(r.ech, "L'échéance doit être après la date d'obtention.");
            continue;
        }
        if (c.nom.isEmpty()) continue;          // ligne vide = pas de certification
        a.certs.append(c);
    }

    if (!ok) erreur = "Corrigez les champs signalés en rouge.";
    return ok;
}

void FireStation::ajouter()
{
    FicheAgent a; QString err;
    if (!lireFormulaire(a, err)) { lblErreur->setText(err); return; }
    // a.id reste vide : id_agent est donné par la base (auto-incrément)
    Agent agent = versAgent(a);                                     // Étape 2 : AJOUTER
    if (!agent.ajouter()) { erreurBase("Ajout", agent.derniereErreur()); return; }
    chargerAgents();                       // actualiser l'affichage après l'ajout
    reinitialiser();
    verifierEcheancesSms();
    rafraichir();
    surlignerLigne(tblAgents, a.cin);  // confirmation visuelle (ligne retrouvée par son CIN)
}

void FireStation::modifier()
{
    const int i = indexParId(m_editingId);
    if (i < 0) return;
    FicheAgent a; QString err;
    if (!lireFormulaire(a, err)) { lblErreur->setText(err); return; }
    a.id = m_agents[i].id;
    if (a.mdpHash.isEmpty()) a.mdpHash = m_agents[i].mdpHash;   // mot de passe vide = inchangé
    if (!ACCES.contains(a.poste)) a.mdpHash.clear();            // poste sans accès : compte désactivé
    const bool partEnIntervention = a.dispo == "En intervention"
                                    && m_agents[i].dispo != "En intervention";
    Agent agent = versAgent(a);                                     // Étape 3 : MODIFIER
    if (!agent.modifier()) { erreurBase("Modification", agent.derniereErreur()); return; }
    // Départ en intervention : l'agent est affecté à l'incident le plus récent
    // (table INTERVENTION) -> sa charge de travail augmente dans les statistiques
    if (partEnIntervention && !agent.enregistrerIntervention(a.id))
        erreurBase("Intervention", agent.derniereErreur());
    const QString cinModifie = a.cin;
    chargerAgents();                       // actualiser l'affichage après la modification
    reinitialiser();
    verifierEcheancesSms();
    rafraichir();
    surlignerLigne(tblAgents, cinModifie);  // confirmation visuelle
}

void FireStation::reinitialiser()
{
    m_editingId.clear();
    lblFormTitle->setText("＋ Nouvel agent");
    edNom->clear(); edPrenom->clear(); edTel->clear(); edCin->clear(); edMdp->clear();
    edBadge->clear();
    m_attenteBadge = false;
    btnLireBadge->setText("Lire la carte");
    cbPoste->setCurrentIndex(0);
    cbGrade->setCurrentIndex(0);
    cbSpec->setCurrentIndex(0);
    cbDispo->setCurrentIndex(0);
    viderCerts();
    ajouterCertLigne();          // une ligne de saisie toujours visible
    effacerErreursChamps();
    onPosteChanged();
    btnAjouter->setEnabled(true);
    btnModifier->setEnabled(false);
}

void FireStation::chargerDansFormulaire(const QString &id)
{
    const int i = indexParId(id);
    if (i < 0) return;
    const FicheAgent &a = m_agents[i];
    m_editingId = id;
    lblFormTitle->setText("✎ Modifier " + a.nom + " " + a.prenom);
    edNom->setText(a.nom); edPrenom->setText(a.prenom); edTel->setText(a.tel); edCin->setText(a.cin);
    edBadge->setText(a.badge);
    m_attenteBadge = false;
    btnLireBadge->setText("Lire la carte");
    cbPoste->setCurrentText(a.poste);
    onPosteChanged();
    if (!a.grade.isEmpty())      cbGrade->setCurrentText(a.grade);
    if (!a.specialite.isEmpty()) cbSpec->setCurrentText(a.specialite);
    cbDispo->setCurrentText(a.dispo);
    viderCerts();
    for (const Certification &c : a.certs) ajouterCertLigne(c);
    if (a.certs.isEmpty()) ajouterCertLigne();
    effacerErreursChamps();
    btnAjouter->setEnabled(false);
    btnModifier->setEnabled(true);
}

void FireStation::consulter(const QString &id)
{
    const int i = indexParId(id);
    if (i < 0) return;
    const FicheAgent a = m_agents[i];

    QDialog dlg(this);
    dlg.setWindowTitle("Fiche agent");
    dlg.setObjectName("fiche");
    dlg.setMinimumWidth(640);
    dlg.setStyleSheet(R"(
#fiche { background: #f4f2ef; }
#ficheHaut { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #5b1722, stop:1 #b3211c);
    border-radius: 14px; }
#ficheHaut QLabel { color: white; background: transparent; }
QLabel#avatar { background: white; color: #9e1724; border-radius: 30px;
    font-size: 22px; font-weight: 800; }
#carte { background: white; border: 1px solid #e8e2dc; border-radius: 12px; }
#carte QLabel { background: transparent; }
QLabel#cle { color: #8a8580; font-size: 11px; font-weight: 700; }
QLabel#val { color: #222; font-size: 13px; font-weight: 600; }
QLabel#titreSec { color: #5b1722; font-size: 14px; font-weight: 800; }
QLabel#gris { color: #7a7a7a; }
QProgressBar { background: #f0ebe7; border: none; border-radius: 4px; max-height: 8px; }
QProgressBar::chunk { border-radius: 4px; }
QPushButton#ficheBtn { background: #9e1724; color: white; border: none; border-radius: 8px;
    padding: 9px 22px; font-weight: 700; }
QPushButton#ficheBtn:hover { background: #b3211c; }
QPushButton#ficheBtn2 { background: white; color: #9e1724; border: 1px solid #e3b9bf;
    border-radius: 8px; padding: 9px 22px; font-weight: 700; }
QPushButton#ficheBtn2:hover { background: #fff1f2; }
)");

    // Petite étiquette colorée (statut, disponibilité…)
    auto pastille = [](const QString &texte, const QString &fond, const QString &encre) {
        auto *l = new QLabel(texte);
        l->setStyleSheet(QString("QLabel { background: %1; color: %2; border-radius: 10px;"
                                 " padding: 3px 10px; font-size: 11px; font-weight: 700; }")
                             .arg(fond, encre));
        l->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        return l;
    };
    auto carte = [] {
        auto *f = new QFrame;
        f->setObjectName("carte");
        return f;
    };
    auto titre = [](const QString &t) {
        auto *l = new QLabel(t);
        l->setObjectName("titreSec");
        return l;
    };

    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(18, 18, 18, 18);
    v->setSpacing(12);

    // ---------------------------------------------------------- en-tête
    auto *haut = new QFrame;
    haut->setObjectName("ficheHaut");
    auto *hh = new QHBoxLayout(haut);
    hh->setContentsMargins(18, 16, 18, 16);
    hh->setSpacing(14);
    auto *avatar = new QLabel((a.prenom.left(1) + a.nom.left(1)).toUpper());
    avatar->setObjectName("avatar");
    avatar->setFixedSize(60, 60);
    avatar->setAlignment(Qt::AlignCenter);
    hh->addWidget(avatar);
    auto *idt = new QVBoxLayout;
    idt->setSpacing(2);
    auto *nom = new QLabel(a.prenom + " " + a.nom);
    nom->setStyleSheet("font-size: 20px; font-weight: 800;");
    auto *sousTitre = new QLabel(a.grade.isEmpty() ? a.poste : a.poste + "  ·  " + a.grade);
    sousTitre->setStyleSheet("font-size: 13px; color: #f6dfe2;");
    idt->addWidget(nom);
    idt->addWidget(sousTitre);
    hh->addLayout(idt, 1);
    hh->addWidget(pastille(a.dispo, fondDispo(a.dispo).name(), texteDispo(a.dispo).name()));
    v->addWidget(haut);

    // ---------------------------------------------------------- informations
    auto *ci = carte();
    auto *g = new QGridLayout(ci);
    g->setContentsMargins(18, 14, 18, 14);
    g->setHorizontalSpacing(24);
    g->setVerticalSpacing(12);
    const bool acces = ACCES.contains(a.poste) && !a.mdpHash.isEmpty();
    const QList<QPair<QString, QString>> infos = {
                                                   {"CIN", a.cin},
                                                   {"TÉLÉPHONE", a.tel.isEmpty() ? "—" : a.tel},
                                                   {"GRADE", a.grade.isEmpty() ? "—" : a.grade},
                                                   {"SPÉCIALITÉ", a.specialite.isEmpty() ? "—" : a.specialite},
                                                   {"INTERVENTIONS", QString::number(a.mois)},
                                                   {"ACCÈS À L'APPLICATION", acces ? "Oui — " + ACCES.value(a.poste).join(", ") : "Non"},
                                                   {"CARTE RFID", a.badge.isEmpty() ? "Aucune" : a.badge},
                                                   {"DERNIÈRE ENTRÉE", a.entree.isValid() ? a.entree.toString("dd/MM/yyyy HH:mm:ss") : "—"},
                                                   {"DERNIÈRE SORTIE", a.sortie.isValid() ? a.sortie.toString("dd/MM/yyyy HH:mm:ss")
                                                                                          : (a.entree.isValid() ? "Dans la caserne" : "—")}};
    for (int k = 0; k < infos.size(); ++k) {
        auto *bloc = new QVBoxLayout;
        bloc->setSpacing(3);
        auto *c = new QLabel(infos[k].first);
        c->setObjectName("cle");
        auto *val = new QLabel(infos[k].second);
        val->setObjectName("val");
        val->setWordWrap(true);
        if (k == 5 && acces) val->setStyleSheet("color: #1e7a3c;");
        bloc->addWidget(c);
        bloc->addWidget(val);
        g->addLayout(bloc, k / 3, k % 3);
    }
    for (int c = 0; c < 3; ++c) g->setColumnStretch(c, 1);
    v->addWidget(ci);

    // ---------------------------------------------------------- certification
    auto *cc = carte();
    auto *vc = new QVBoxLayout(cc);
    vc->setContentsMargins(18, 14, 18, 14);
    vc->setSpacing(8);
    vc->addWidget(titre("Certification"));
    if (a.certs.isEmpty()) {
        auto *aucune = new QLabel("Aucune certification enregistrée.");
        aucune->setObjectName("gris");
        vc->addWidget(aucune);
    }
    for (const Certification &c : a.certs) {
        const QDate today = QDate::currentDate();
        const int reste = int(today.daysTo(c.echeance));
        QString fond = "#dff3e4", encre = "#1e7a3c", etat = "Valide";
        if (reste < 0) { fond = "#fde2e1"; encre = "#b3211c"; etat = "Expirée"; }
        else if (reste <= ALERTE_JOURS) { fond = "#fff1d6"; encre = "#9a5b00";
            etat = QString("Expire dans %1 j").arg(reste); }
        auto *ligne = new QHBoxLayout;
        auto *n = new QLabel(c.nom);
        n->setObjectName("val");
        ligne->addWidget(n, 1);
        ligne->addWidget(pastille(etat, fond, encre));
        vc->addLayout(ligne);
        auto *dates = new QLabel(QString("Obtenue le %1  ·  Échéance le %2")
                                     .arg(c.obtention.toString("dd/MM/yyyy"),
                                          c.echeance.toString("dd/MM/yyyy")));
        dates->setObjectName("gris");
        vc->addWidget(dates);
        // barre : part de la validité déjà écoulée
        auto *barre = new QProgressBar;
        barre->setTextVisible(false);
        barre->setRange(0, std::max<qint64>(1, c.obtention.daysTo(c.echeance)));
        barre->setValue(int(std::clamp<qint64>(c.obtention.daysTo(today), 0, barre->maximum())));
        barre->setStyleSheet(QString("QProgressBar::chunk { background: %1; }").arg(encre));
        vc->addWidget(barre);
    }
    v->addWidget(cc);

    // ---------------------------------------------------------- formations recommandées
    auto *cf = carte();
    auto *vf = new QVBoxLayout(cf);
    vf->setContentsMargins(18, 14, 18, 14);
    vf->setSpacing(10);
    vf->addWidget(titre("Formations recommandées"));
    const QList<Recommandation> recos = recommandationsPour(a);
    if (recos.isEmpty()) {
        auto *ok = new QLabel("Aucune : le profil de l'agent est à jour.");
        ok->setObjectName("gris");
        vf->addWidget(ok);
    }
    for (int k = 0; k < recos.size(); ++k) {
        const Recommandation &r = recos[k];
        if (k > 0) {
            auto *sep = new QFrame;
            sep->setFixedHeight(1);
            sep->setStyleSheet("background: #efe9e4;");
            vf->addWidget(sep);
        }
        auto *ligne = new QHBoxLayout;
        auto *n = new QLabel(r.certification);
        n->setObjectName("val");
        n->setWordWrap(true);
        ligne->addWidget(n, 1);
        if (r.inscrit) ligne->addWidget(pastille("Inscrit", "#dff3e4", "#1e7a3c"));
        ligne->addWidget(r.urgente ? pastille(r.statut, "#fde2e1", "#b3211c")
                                   : pastille(r.statut, "#fff1d6", "#9a5b00"));
        vf->addLayout(ligne);
        QString ou = "Aucune session programmée";
        if (r.sessionIndex >= 0) {
            const SessionFormation &s = m_sessions[r.sessionIndex];
            ou = QString("Session : %1, le %2").arg(s.lieu, s.date.toString("dd/MM/yyyy"));
        }
        auto *det = new QLabel(r.motif.isEmpty() ? ou : r.motif + "\n" + ou);
        det->setObjectName("gris");
        det->setWordWrap(true);
        vf->addWidget(det);
    }
    v->addWidget(cf);

    // ---------------------------------------------------------- boutons
    auto *bas = new QHBoxLayout;
    bas->addStretch();
    if (!m_lectureSeule) {
        auto *bMod = new QPushButton("Modifier cet agent");
        bMod->setObjectName("ficheBtn2");
        bMod->setCursor(Qt::PointingHandCursor);
        connect(bMod, &QPushButton::clicked, &dlg, [&dlg, this, id] {
            dlg.accept();
            chargerDansFormulaire(id);
        });
        bas->addWidget(bMod);
    }
    auto *bFermer = new QPushButton("Fermer");
    bFermer->setObjectName("ficheBtn");
    bFermer->setCursor(Qt::PointingHandCursor);
    bFermer->setDefault(true);
    connect(bFermer, &QPushButton::clicked, &dlg, &QDialog::accept);
    bas->addWidget(bFermer);
    v->addLayout(bas);

    dlg.exec();
}

void FireStation::supprimer(const QString &id)
{
    if (id == m_idConnecte) {
        QMessageBox::warning(this, "Supprimer",
                             "Vous ne pouvez pas supprimer votre propre compte pendant que vous êtes connecté.");
        return;
    }
    const int k = indexParId(id);
    const QString qui = k < 0 ? QString() : m_agents[k].nom + " " + m_agents[k].prenom
                                                + " (CIN " + m_agents[k].cin + ")";
    if (QMessageBox::question(this, "Supprimer", "Supprimer l'agent " + qui + " ?")
        != QMessageBox::Yes) return;
    if (!m_agentTmp.supprimer(id)) {                                // Étape 4 : SUPPRIMER
        erreurBase("Suppression", m_agentTmp.derniereErreur());
        return;
    }
    chargerAgents();                       // actualiser l'affichage après la suppression
    for (SessionFormation &s : m_sessions)
        if (s.inscrits.removeAll(id) > 0) ++s.places;
    if (m_editingId == id) reinitialiser();
    rafraichir();
}

// ============================================================================
//  Liste, tri, recherche, alertes
// ============================================================================
void FireStation::rafraichir()
{
    const QString q = edRecherche->text().trimmed().toLower();
    const QString f = cbFiltrePoste->currentIndex() == 0 ? QString() : cbFiltrePoste->currentText();

    // Recherche : sur le critère choisi (Nom, Téléphone ou Certification)
    const QString critere = cbCritere->currentText();
    const QString saisie  = critere == "Téléphone" ? QString(q).remove(' ') : q;
    QList<const FicheAgent *> L;
    for (const FicheAgent &a : m_agents) {
        if (!f.isEmpty() && a.poste != f) continue;
        QString valeur;
        if (critere == "CIN") {
            valeur = a.cin;                       // recherche par attribut unique
        } else if (critere == "Téléphone") {
            valeur = QString(a.tel).remove(' ');
        } else if (critere == "Certification") {
            QStringList noms;
            for (const Certification &c : a.certs) noms << c.nom;
            valeur = noms.join(" ");
        } else {
            valeur = a.nom + " " + a.prenom;
        }
        if (!saisie.isEmpty() && !valeur.toLower().contains(saisie)) continue;
        L << &a;
    }

    // Tri : sur le critère choisi (Disponibilité, Grade ou Spécialité)
    const QString tri = cbTri->currentText();
    std::stable_sort(L.begin(), L.end(), [&](const FicheAgent *x, const FicheAgent *y) {
        if (tri == "Grade")      return GRADES.indexOf(x->grade) > GRADES.indexOf(y->grade);
        if (tri == "Spécialité") return QString::localeAwareCompare(x->specialite, y->specialite) < 0;
        return ordreDispo(x->dispo) < ordreDispo(y->dispo);
    });

    tblAgents->setRowCount(0);
    for (const FicheAgent *a : L) {
        const int r = tblAgents->rowCount();
        tblAgents->insertRow(r);
        tblAgents->setRowHeight(r, 58);
        Certification cert;                    // une certification par agent (table AGENT)
        if (!a->certs.isEmpty()) cert = a->certs.first();

        // Case sur deux lignes : valeur principale en gras, détail en gris dessous
        auto deuxLignes = [&](int c, const QString &haut, const QString &bas,
                              const QString &couleurBas = "#7a7a7a") {
            tblAgents->setItem(r, c, new QTableWidgetItem);   // fond (survol, surlignage)
            auto *lb = new QLabel(QString("<b>%1</b>%2")
                                      .arg(haut.toHtmlEscaped(),
                                           bas.isEmpty() ? QString()
                                                         : QString("<br><span style='color:%1'>%2</span>")
                                                               .arg(couleurBas, bas.toHtmlEscaped())));
            lb->setWordWrap(true);
            lb->setStyleSheet("QLabel { background: transparent; padding: 0 8px; }");
            tblAgents->setCellWidget(r, c, lb);
        };

        auto *ic = new QTableWidgetItem(a->cin);          // le CIN identifie l'agent à l'écran
        ic->setTextAlignment(Qt::AlignCenter);
        tblAgents->setItem(r, 0, ic);
        deuxLignes(1, a->nom + " " + a->prenom, a->tel);
        QStringList detail;                                // grade · spécialité
        if (!a->grade.isEmpty()) detail << a->grade;
        if (!a->specialite.isEmpty()) detail << a->specialite;
        deuxLignes(2, a->poste, detail.join("  ·  "));
        if (cert.nom.isEmpty()) {
            deuxLignes(3, "—", QString());
        } else {
            // échéance dépassée ou proche : en rouge, comme dans les alertes
            const bool proche = cert.echeance.isValid()
                                && QDate::currentDate().daysTo(cert.echeance) <= ALERTE_JOURS;
            deuxLignes(3, cert.nom,
                       cert.obtention.toString("dd/MM/yyyy") + "  →  "
                           + cert.echeance.toString("dd/MM/yyyy"),
                       proche ? "#b3211c" : "#7a7a7a");
        }

        // Disponibilité : case entière colorée (même style que le module Incidents)
        auto *disp = new QTableWidgetItem(a->dispo);
        disp->setTextAlignment(Qt::AlignCenter);
        disp->setBackground(fondDispo(a->dispo));
        disp->setForeground(texteDispo(a->dispo));
        QFont fd = disp->font();
        fd.setBold(true);
        disp->setFont(fd);
        tblAgents->setItem(r, 4, disp);

        // Présence : dernier passage de carte (colonnes derniere_entree / derniere_sortie)
        if (!a->entree.isValid())
            deuxLignes(5, "—", a->badge.isEmpty() ? "pas de carte" : "jamais pointé");
        else if (!a->sortie.isValid())
            deuxLignes(5, "Dans la caserne", "Entrée " + heurePassage(a->entree), "#1e7a3c");
        else
            deuxLignes(5, "Sorti", "Entrée " + heurePassage(a->entree)
                                       + "  ·  Sortie " + heurePassage(a->sortie));

        auto *w = new QWidget;
        auto *hl = new QHBoxLayout(w);
        hl->setContentsMargins(2, 2, 2, 2);
        hl->setSpacing(4);
        const QString id = a->id;
        // Boutons sous forme d'icônes : le texte est dans l'info-bulle
        auto mk = [&](const QString &type, const QString &tip, bool danger) {
            auto *b = new QToolButton;
            b->setIcon(iconeAction(type, danger ? QColor("white") : QColor("#9e1724")));
            b->setIconSize(QSize(18, 18));
            b->setFixedSize(32, 32);
            b->setToolTip(tip);
            b->setCursor(Qt::PointingHandCursor);
            b->setObjectName(danger ? "tableDelete" : "tableAction");
            hl->addWidget(b);
            return b;
        };
        connect(mk("voir", "Consulter la fiche", false), &QToolButton::clicked, this,
                [this, id] { consulter(id); });
        if (!m_lectureSeule) {   // modification réservée au Responsable RH
            connect(mk("modifier", "Modifier", false), &QToolButton::clicked, this,
                    [this, id] { chargerDansFormulaire(id); });
            connect(mk("supprimer", "Supprimer cet agent", true), &QToolButton::clicked, this,
                    [this, id] { supprimer(id); });
        }
        tblAgents->setCellWidget(r, 6, w);
    }
    majUtilisateurConnecte();
    mettreAJourAlertes();
}

void FireStation::ajouterAlerte(const QString &titre, const QString &detail, bool info,
                                const QString &idAgent, const QString &actionTxt,
                                std::function<void()> action)
{
    auto *f = new QFrame;
    f->setObjectName(info ? "alerteInfo" : "alerte");
    auto *h = new QHBoxLayout(f);
    h->setContentsMargins(12, 10, 12, 10);

    auto *p = new QLabel(info ? "i" : "⚠");
    p->setObjectName(info ? "pastilleInfo" : "pastille");
    p->setFixedSize(info ? 24 : 34, info ? 24 : 34);
    p->setAlignment(Qt::AlignCenter);
    h->addWidget(p);

    auto *t = new QLabel(QString("<span style='font-size:14px; font-weight:700; color:%3'>%1</span>"
                                 "<br><span style='color:#5a5560'>%2</span>")
                             .arg(titre.toHtmlEscaped(), detail.toHtmlEscaped(),
                                  info ? "#1f4f8a" : "#981a27"));
    t->setWordWrap(true);
    h->addWidget(t, 1);

    if (action) {
        auto *b = new QPushButton(actionTxt);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, this, action);
        h->addWidget(b);
    }
    if (!idAgent.isEmpty()) {
        auto *b = new QPushButton("Voir ›");
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, this, [this, idAgent] { consulter(idAgent); });
        h->addWidget(b);
    }
    // apparition en cascade
    fondu(f, 350, 70 * alertesLayout->count());
    alertesLayout->addWidget(f);
}

void FireStation::mettreAJourAlertes()
{
    while (QLayoutItem *it = alertesLayout->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }
    const QDate today = QDate::currentDate();
    int n = 0;
    int nRecos = 0;
    QSet<QString> agentsRecos;
    for (const FicheAgent &a : m_agents) {
        const QString who = QString("%1 %2 (CIN %3)").arg(a.nom, a.prenom, a.cin);

        // Innovation 1 : renouvellement des certifications (SMS envoyé à l'agent)
        for (const Certification &c : a.certs) {
            const int d = int(today.daysTo(c.echeance));
            if (d > ALERTE_JOURS) continue;
            const QString etat = d < 0 ? QString("expirée depuis %1 jour(s)").arg(-d)
                                       : QString("expire dans %1 jour(s)").arg(d);
            const QString sms = m_smsEnvoyes.contains(cleSms(a, c))
                                    ? " — SMS de rappel envoyé à l'agent" : "";
            const FicheAgent copie = a;
            const Certification cert = c;
            ajouterAlerte("Certification à renouveler",
                          QString("%1 — %2 %3%4").arg(who, c.nom, etat, sms), false, a.id,
                          "Renvoyer le SMS", [this, copie, cert] {
                              const int j = int(QDate::currentDate().daysTo(cert.echeance));
                              envoyerSms(copie.tel,
                                         QString("USPC - Rappel : votre certification \"%1\" %2 "
                                                 "(échéance %3). Contactez le service RH.")
                                             .arg(cert.nom,
                                                  j < 0 ? "est expirée" : QString("expire dans %1 jours").arg(j),
                                                  cert.echeance.toString("dd/MM/yyyy")),
                                         copie.nom + " " + copie.prenom);
                          });
            ++n;
        }
        // Innovation 2 : formations recommandées (résumé)
        for (const Recommandation &r : recommandationsPour(a)) {
            if (r.inscrit) continue;
            ++nRecos;
            agentsRecos.insert(a.id);
        }
    }
    if (nRecos > 0) {
        ajouterAlerte("Formations recommandées",
                      QString("%1 certification(s) à planifier pour %2 agent(s), avec lieu et date de session.")
                          .arg(nRecos).arg(agentsRecos.size()),
                      true, QString(), "Voir les formations ›", [this] { afficherFormations(); });
        ++n;
    }
    if (n == 0) ajouterAlerte("Aucune alerte", "Tout est en ordre.", true, QString());
}

// ============================================================================
//  Innovation 1 : SMS de renouvellement des certifications
// ============================================================================
QString FireStation::cleSms(const FicheAgent &a, const Certification &c) const
{
    return a.id + "|" + c.nom + "|" + c.echeance.toString(Qt::ISODate);
}

// Envoie automatiquement un SMS pour chaque certification qui arrive à échéance
// (une seule fois par certification et par échéance).
void FireStation::verifierEcheancesSms()
{
    // Rappels automatiques : simulés sauf si rappels_reels=true (quota de SMS)
    m_smsAutomatique = true;

    const QDate today = QDate::currentDate();
    for (const FicheAgent &a : m_agents) {
        for (const Certification &c : a.certs) {
            const int d = int(today.daysTo(c.echeance));
            if (d > ALERTE_JOURS) continue;
            const QString cle = cleSms(a, c);
            if (m_smsEnvoyes.contains(cle)) continue;
            const QString msg = d < 0
                                    ? QString("USPC - Rappel : votre certification \"%1\" est expirée depuis le %2. "
                                              "Contactez le service RH pour la renouveler.")
                                          .arg(c.nom, c.echeance.toString("dd/MM/yyyy"))
                                    : QString("USPC - Rappel : votre certification \"%1\" expire le %2 (dans %3 jours). "
                                              "Contactez le service RH pour la renouveler.")
                                          .arg(c.nom, c.echeance.toString("dd/MM/yyyy")).arg(d);
            envoyerSms(a.tel, msg, a.nom + " " + a.prenom);
            m_smsEnvoyes.insert(cle);
        }
    }
    m_smsAutomatique = false;
}

// Envoi d'un SMS à un agent (numéro pris dans la table AGENT).
//  - Le message est toujours enregistré dans le Journal SMS.
//  - Si une clé API est configurée (sms_config.ini), le SMS est envoyé RÉELLEMENT
//    par la classe SmsGateway (API Brevo, TextBee ou Textbelt) ; le résultat est ajouté au journal.
//  - Les rappels automatiques (certifications) restent simulés, sauf si
//    rappels_reels=true, pour ne pas épuiser le quota de SMS.
void FireStation::envoyerSms(const QString &tel, const QString &message, const QString &destinataire)
{
    const QString numero = SmsGateway::formatInternational(tel);
    const QString horodatage = QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm");
    m_journalSms.prepend(QString("[%1] → %2 (%3) : %4").arg(horodatage, destinataire, numero, message));

    const bool reel = m_sms.estConfigure() && (!m_smsAutomatique || m_sms.rappelsReels());
    if (reel) {
        m_sms.envoyer(numero, message);
        statusBar()->showMessage(QString("…  Envoi du SMS à %1 (%2)").arg(destinataire, numero), 5000);
    } else {
        statusBar()->showMessage(QString("✓  SMS enregistré pour %1 (%2) — mode simulation").arg(destinataire, numero), 5000);
    }
}

// Réinitialisation du mot de passe depuis la page de connexion (code reçu par SMS)
void FireStation::changerMotDePasse(const QString &identifiant, const QString &mdpHash)
{
    QString id;                           // identifiant = CIN → id_agent interne
    for (const FicheAgent &a : m_agents)
        if (a.cin == identifiant) id = a.id;
    if (!m_agentTmp.modifierMotDePasse(id, mdpHash)) {
        erreurBase("Changement du mot de passe", m_agentTmp.derniereErreur());
        return;
    }
    chargerAgents();
}

void FireStation::afficherJournalSms()
{
    QDialog dlg(this);
    dlg.setWindowTitle("Journal des SMS");
    dlg.resize(720, 400);
    auto *l = new QVBoxLayout(&dlg);
    l->addWidget(etiquette(m_sms.estConfigure()
                               ? "Envoi réel des SMS par API (clé API dans sms_config.ini). "
                                 "Chaque envoi et son résultat sont enregistrés dans ce journal."
                               : "Mode simulation : les SMS sont enregistrés dans ce journal "
                                 "(fichier sms_config.ini absent).", "sous"));
    auto *liste = new QListWidget;
    liste->setWordWrap(true);
    liste->setAlternatingRowColors(true);
    if (m_journalSms.isEmpty()) liste->addItem("Aucun SMS envoyé pour le moment.");
    else liste->addItems(m_journalSms);
    l->addWidget(liste, 1);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    l->addWidget(bb);
    dlg.exec();
}
//fonction d'envoi SMS pour authentifications

// ============================================================================
//  Scénario Arduino (demi-scénario Personnel) : contrôle d'entrée du personnel
//
//  Arduino -> Qt : "BADGE:<numéro>"  (l'agent passe sa carte RFID à l'entrée)
//  Qt      -> Arduino : "OUVRIR" ou "REFUS"  (la porte d'entrée s'ouvre ou non)
//
//  Ma partie : identifier l'agent dans la table AGENT, refuser une carte inconnue
//  ou un agent en congé, et enregistrer sa prise de service
//  (« En repos » -> « Disponible »).
// ============================================================================
bool FireStation::traiterBadge(const QString &badge, QString &message)
{
    Agent agent;
    if (!agent.chargerParBadge(badge)) {
        message = agent.derniereErreur().isEmpty()
        ? QString("Carte %1 inconnue : passage refusé.").arg(badge)
        : "Erreur de la base : " + agent.derniereErreur();
        return false;
    }
    const QString nomComplet = agent.getPrenom() + " " + agent.getNom()
                               + " (" + agent.getPoste() + ")";
    const QString heure = QTime::currentTime().toString("HH:mm:ss");

    // 1) L'agent est déjà dans la caserne (entré, pas encore sorti) : ce passage est sa SORTIE
    if (agent.estPresent()) {
        if (!agent.enregistrerSortie(agent.getId())) {
            message = "Erreur de la base : " + agent.derniereErreur();
            return false;
        }
        message = nomComplet + " : sortie enregistrée à " + heure + ".";
        return true;
    }

    // 2) Sinon c'est une ENTRÉE : contrôles avant d'ouvrir la porte
    if (agent.getDisponibilite() == "En congé") {
        message = nomComplet + " est en congé : entrée refusée.";
        return false;
    }
    QString detail;
    if (agent.getDisponibilite() == "En repos") {     // prise de service
        if (!agent.changerDisponibilite(agent.getId(), "Disponible")) {
            message = "Erreur de la base : " + agent.derniereErreur();
            return false;
        }
        detail = ", prise de service (« En repos » → « Disponible »)";
    }
    if (!agent.enregistrerEntree(agent.getId())) {
        message = "Erreur de la base : " + agent.derniereErreur();
        return false;
    }
    message = nomComplet + " : entrée enregistrée à " + heure + detail + ".";
    return true;
}

// Bouton « Lecteur de cartes » : ouvre ou ferme la liaison série avec l'Arduino
// (premier port trouvé, ex. COM3). Le pointage se fait ensuite sur cette page.
void FireStation::basculerLecteur()
{
    if (m_arduinoEntree.getserial()->isOpen()) {
        m_arduinoEntree.close_arduino();
        m_attenteBadge = false;
        btnLireBadge->setText("Lire la carte");
        btnLecteur->setText("Lecteur de cartes : désactivé");
        statusBar()->showMessage("Lecteur de cartes désactivé.", 5000);
        return;
    }
    const QStringList ports = Arduino::ports_disponibles();
    if (ports.isEmpty()) {
        QMessageBox::warning(this, "Lecteur de cartes",
                             "Aucune carte Arduino détectée : branchez-la avec le câble USB.");
        return;
    }
    if (!m_arduinoEntree.connect_arduino(ports.first())) {
        QMessageBox::warning(this, "Lecteur de cartes",
                             "Connexion impossible sur " + ports.first() + " :\n"
                                 + m_arduinoEntree.getserial()->errorString()
                                 + "\n\nFermez le moniteur série de l'Arduino IDE puis réessayez.");
        return;
    }
    btnLecteur->setText("Lecteur de cartes : actif (" + ports.first() + ")");
    statusBar()->showMessage("✔  Lecteur de cartes actif : passez une carte.", 5000);
}

// Message reçu de l'Arduino : "BADGE:<numéro>" quand une carte passe devant le lecteur
void FireStation::lireCarte()
{
    for (const QByteArray &msg : m_arduinoEntree.read_from_arduino()) {
        if (!msg.startsWith("BADGE:")) continue;          // ex. "LECTEUR:OK" au démarrage
        const QString badge = QString::fromLatin1(msg.mid(6)).trimmed().toUpper();

        // a) « Lire la carte » dans le formulaire : on affecte la carte à l'agent
        if (m_attenteBadge) {
            m_attenteBadge = false;
            btnLireBadge->setText("Lire la carte");
            edBadge->setText(badge);
            effacerErreurChamp(edBadge);
            statusBar()->showMessage("Carte " + badge + " lue : cliquez sur Modifier (ou Ajouter) "
                                                        "pour l'enregistrer.", 8000);
            continue;
        }

        // b) Pointage : base de données (AGENT), puis réponse à l'Arduino (porte)
        QString message;
        const bool ok = traiterBadge(badge, message);
        m_arduinoEntree.write_to_arduino(ok ? "OUVRIR" : "REFUS");
        lblPassage->setText((ok ? "✔ " : "✖ ") + message);
        lblPassage->setStyleSheet(ok ? "color:#1e7a3c; font-weight:bold;"
                                     : "color:#b3211c; font-weight:bold;");
        lblPassage->show();

        chargerAgents();          // relire AGENT : la colonne PRÉSENCE se met à jour
        rafraichir();
        for (const FicheAgent &a : m_agents)
            if (a.badge == badge) { surlignerLigne(tblAgents, a.cin); break; }
    }
}
// ============================================================================
//  Innovation 2 : recommandation de certifications
// ============================================================================
// Pour un agent, détermine les certifications requises par son poste, sa
// spécialité et son grade, puis propose la prochaine session disponible
// (nom, lieu, date) pour celles qui manquent ou qui arrivent à échéance.
QList<Recommandation> FireStation::recommandationsPour(const FicheAgent &a) const
{
    const QDate today = QDate::currentDate();
    const int g = int(GRADES.indexOf(a.grade));
    const bool op = estOperationnel(a.poste);

    // dernière certification connue portant ce nom
    auto trouver = [&](const QString &nom) -> const Certification * {
        const Certification *best = nullptr;
        for (const Certification &c : a.certs)
            if (c.nom.compare(nom, Qt::CaseInsensitive) == 0 && (!best || c.echeance > best->echeance))
                best = &c;
        return best;
    };

    // 1) certifications requises (nom, motif)
    QList<QPair<QString, QString>> requises;
    auto requiert = [&](const QString &cert, const QString &motif) {
        for (const auto &r : requises) if (r.first == cert) return;
        requises.append({cert, motif});
    };
    if (op)                            requiert(C_PSE1,  "obligatoire pour tout agent opérationnel");
    if (a.poste == "Responsable RH")     requiert(C_PSE1,  "premiers secours pour tout le personnel");
    if (a.poste == "Chauffeur")          requiert(C_COND,  "requise pour le poste Chauffeur");
    if (a.poste == "Maître-chien")       requiert(C_CYNO,  "requise pour le poste Maître-chien");
    if (a.poste == "Mécanicien")         requiert(C_MAINT, "requise pour le poste Mécanicien");
    if (op) {
        if (a.specialite == "Sauvetage-déblaiement") {
            requiert(C_SD1, "spécialité Sauvetage-déblaiement");
            if (trouver(C_SD1) && g >= GRADES.indexOf("Sergent"))
                requiert(C_SD2, "évolution de carrière (grade " + a.grade + ")");
        }
        if (a.specialite == "Recherche cynophile")      requiert(C_CYNO, "spécialité Recherche cynophile");
        if (a.specialite == "Risques chimiques (NRBC)") requiert(C_NRBC, "spécialité Risques chimiques");
        if (a.specialite == "Secourisme")               requiert(C_PSE2, "spécialité Secourisme");
        if (a.specialite == "Lutte contre l'incendie")  requiert(C_FDF,  "spécialité Lutte contre l'incendie");
        if (g >= GRADES.indexOf("Adjudant"))
            requiert(C_GOC, "requise à partir du grade Adjudant");
    }

    // 2) comparaison avec les certifications de l'agent + recherche de session
    QList<Recommandation> out;
    for (const auto &req : requises) {
        Recommandation r;
        r.agentId = a.id;
        r.certification = req.first;
        r.motif = req.second;

        if (const Certification *c = trouver(req.first)) {
            const int d = int(today.daysTo(c->echeance));
            if (d > RENOUVELLEMENT_JOURS) continue;           // encore valable : rien à proposer
            r.statut  = d < 0 ? QString("Expirée depuis %1 j").arg(-d) : QString("Expire dans %1 j").arg(d);
            r.urgente = d <= ALERTE_JOURS;
        } else {
            r.statut  = "Manquante";
            r.urgente = false;
        }

        // prochaine session à venir pour cette certification
        for (int i = 0; i < m_sessions.size(); ++i) {
            const SessionFormation &s = m_sessions[i];
            if (s.certification != req.first || s.date < today) continue;
            if (s.inscrits.contains(a.id)) { r.sessionIndex = i; r.inscrit = true; break; }
            if (s.places <= 0) continue;
            if (r.sessionIndex < 0 || s.date < m_sessions[r.sessionIndex].date) r.sessionIndex = i;
        }
        out.append(r);
    }
    return out;
}

void FireStation::inscrire(const QString &agentId, int sessionIndex)
{
    const int i = indexParId(agentId);
    if (i < 0 || sessionIndex < 0 || sessionIndex >= m_sessions.size()) return;
    SessionFormation &s = m_sessions[sessionIndex];
    const FicheAgent &a = m_agents[i];
    if (s.places <= 0 || s.inscrits.contains(agentId)) return;

    if (QMessageBox::question(this, "Inscription",
                              QString("Inscrire %1 %2 à la formation :\n\n%3\n%4\nle %5 ?\n\n"
                                      "Une convocation sera envoyée par SMS.")
                                  .arg(a.nom, a.prenom, s.certification, s.lieu,
                                       s.date.toString("dd/MM/yyyy")))
        != QMessageBox::Yes) return;

    s.inscrits << agentId;
    --s.places;
    envoyerSms(a.tel,
               QString("USPC - Convocation : vous êtes inscrit(e) à la formation \"%1\" le %2, lieu : %3.")
                   .arg(s.certification, s.date.toString("dd/MM/yyyy"), s.lieu),
               a.nom + " " + a.prenom);
    afficherFormations();       // rafraîchit la page
    mettreAJourAlertes();
}

QWidget *FireStation::creerFormationsWidget()
{
    auto *root = new QWidget;
    root->setObjectName("statsRoot");
    auto *v = new QVBoxLayout(root);
    v->setContentsMargins(24, 20, 24, 20);
    v->setSpacing(14);

    // --- en-tête
    auto *head = new QHBoxLayout;
    head->addLayout(enTetePage("Formations", "Formations et certifications recommandées",
                               "Certifications à passer selon le poste, la spécialité et le grade de chaque agent"), 1);
    auto *retour = new QPushButton("‹ Retour à la liste");
    retour->setObjectName("retour");
    head->addWidget(retour, 0, Qt::AlignTop);
    v->addLayout(head);
    connect(retour, &QPushButton::clicked, this, [this] { allerPage(0); });

    // --- filtre par agent
    auto *rf = new QHBoxLayout;
    rf->addWidget(new QLabel("Agent :"));
    auto *cb = new QComboBox;
    cb->addItem("Tous les agents", QString());
    for (const FicheAgent &a : m_agents)
        cb->addItem(QString("%1 %2 — CIN %3").arg(a.nom, a.prenom, a.cin), a.id);
    const int sel = cb->findData(m_formFiltre);
    cb->setCurrentIndex(sel < 0 ? 0 : sel);
    rf->addWidget(cb);
    rf->addStretch();
    v->addLayout(rf);
    connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, cb](int) {
        m_formFiltre = cb->currentData().toString();
        QTimer::singleShot(0, this, [this] { afficherFormations(); });
    });

    // --- calcul des recommandations
    QList<Recommandation> recos;
    for (const FicheAgent &a : m_agents) {
        if (!m_formFiltre.isEmpty() && a.id != m_formFiltre) continue;
        recos += recommandationsPour(a);
    }
    std::stable_sort(recos.begin(), recos.end(), [](const Recommandation &x, const Recommandation &y) {
        if (x.inscrit != y.inscrit) return !x.inscrit;
        return x.urgente && !y.urgente;
    });
    int nUrg = 0, nIns = 0, nAVenir = 0;
    for (const Recommandation &r : recos) { if (r.urgente && !r.inscrit) ++nUrg; if (r.inscrit) ++nIns; }
    for (const SessionFormation &s : m_sessions) if (s.date >= QDate::currentDate()) ++nAVenir;

    auto *kp = new QHBoxLayout;
    kp->setSpacing(12);
    QList<QFrame *> kpis = {carteKpi(int(recos.size()) - nIns, "Certifications à planifier", "#b3211c", 100),
                            carteKpi(nUrg, "Urgentes (échéance proche ou dépassée)", "#c46a00", 180),
                            carteKpi(nIns, "Inscriptions effectuées", "#1e8e5a", 260),
                            carteKpi(nAVenir, "Sessions à venir", "#2f6fb3", 340)};
    for (int i = 0; i < kpis.size(); ++i) { kp->addWidget(kpis[i], 1); fondu(kpis[i], 400, 80 * i); }
    v->addLayout(kp);

    // --- tableau des recommandations
    QVBoxLayout *lt = nullptr;
    QFrame *cT = nouvelleCarte(&lt);
    lt->addWidget(etiquette("Certifications proposées", "h3"));
    lt->addWidget(etiquette("Pour chaque certification : nom, lieu et date de la prochaine session", "sous"));
    lt->addSpacing(6);

    auto *t = new QTableWidget(int(recos.size()), 7);
    t->setHorizontalHeaderLabels({"AGENT", "CERTIFICATION", "MOTIF", "ÉTAT", "LIEU", "DATE", "ACTION"});
    t->verticalHeader()->hide();
    t->setShowGrid(true);
    t->setAlternatingRowColors(true);
    new CoinsArrondis(t, 10);
    t->setMouseTracking(true);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    t->setWordWrap(true);

    for (int r = 0; r < recos.size(); ++r) {
        const Recommandation &rc = recos[r];
        const FicheAgent &a = m_agents[indexParId(rc.agentId)];
        t->setRowHeight(r, 46);
        t->setItem(r, 0, new QTableWidgetItem(a.nom + " " + a.prenom));
        auto *ic = new QTableWidgetItem(rc.certification);
        QFont bf = ic->font(); bf.setBold(true); ic->setFont(bf);
        t->setItem(r, 1, ic);
        auto *im = new QTableWidgetItem(rc.motif);
        im->setForeground(QColor("#777777"));
        t->setItem(r, 2, im);

        auto *badge = new QLabel(rc.inscrit ? "Inscrit ✓" : rc.statut);
        badge->setObjectName(rc.inscrit ? "badgeOk" : (rc.urgente ? "badgeUrgent" : "badgeNormal"));
        auto *bw = new QWidget;
        auto *bl = new QHBoxLayout(bw);
        bl->setContentsMargins(4, 0, 4, 0);
        bl->addWidget(badge);
        bl->addStretch();
        t->setCellWidget(r, 3, bw);

        if (rc.sessionIndex >= 0) {
            const SessionFormation &s = m_sessions[rc.sessionIndex];
            t->setItem(r, 4, new QTableWidgetItem(s.lieu));
            t->setItem(r, 5, new QTableWidgetItem(QString("%1  (%2 pl.)")
                                                      .arg(s.date.toString("dd/MM/yyyy")).arg(s.places)));
        } else {
            auto *it = new QTableWidgetItem("Aucune session programmée");
            it->setForeground(QColor("#999999"));
            t->setItem(r, 4, it);
            t->setItem(r, 5, new QTableWidgetItem("—"));
        }

        if (!rc.inscrit && rc.sessionIndex >= 0 && !m_lectureSeule) {
            auto *b = new QPushButton("Inscrire");
            b->setObjectName("contour");
            b->setCursor(Qt::PointingHandCursor);
            const QString id = rc.agentId;
            const int si = rc.sessionIndex;
            connect(b, &QPushButton::clicked, this, [this, id, si] { inscrire(id, si); });
            auto *aw = new QWidget;
            auto *al = new QHBoxLayout(aw);
            al->setContentsMargins(4, 4, 4, 4);
            al->addWidget(b);
            t->setCellWidget(r, 6, aw);
        }
    }
    if (recos.isEmpty())
        lt->addWidget(etiquette("Aucune certification à proposer : les profils sont à jour.", "sous"));
    else {
        t->setMinimumHeight(std::min(560, 46 * int(recos.size()) + 40));
        lt->addWidget(t);
    }
    v->addWidget(cT);

    // --- catalogue des sessions
    QVBoxLayout *lc = nullptr;
    QFrame *cC = nouvelleCarte(&lc);
    lc->addWidget(etiquette("Catalogue des sessions de formation", "h3"));
    lc->addWidget(etiquette("Sessions programmées par les centres de formation de la Protection civile", "sous"));
    lc->addSpacing(6);
    QList<int> idx;
    for (int i = 0; i < m_sessions.size(); ++i) idx << i;
    std::sort(idx.begin(), idx.end(), [this](int x, int y) { return m_sessions[x].date < m_sessions[y].date; });
    auto *tc = new QTableWidget(int(idx.size()), 5);
    tc->setHorizontalHeaderLabels({"DATE", "CERTIFICATION", "LIEU", "PLACES RESTANTES", "INSCRITS"});
    tc->verticalHeader()->hide();
    tc->setShowGrid(true);
    tc->setAlternatingRowColors(true);
    new CoinsArrondis(tc, 10);
    tc->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tc->setSelectionMode(QAbstractItemView::NoSelection);
    tc->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    tc->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    for (int r = 0; r < idx.size(); ++r) {
        const SessionFormation &s = m_sessions[idx[r]];
        tc->setRowHeight(r, 36);
        tc->setItem(r, 0, new QTableWidgetItem(s.date.toString("dd/MM/yyyy")));
        tc->setItem(r, 1, new QTableWidgetItem(s.certification));
        tc->setItem(r, 2, new QTableWidgetItem(s.lieu));
        tc->setItem(r, 3, new QTableWidgetItem(QString::number(s.places)));
        QStringList noms;
        for (const QString &id : s.inscrits) {
            const int k = indexParId(id);
            if (k >= 0) noms << m_agents[k].nom;
        }
        tc->setItem(r, 4, new QTableWidgetItem(noms.isEmpty() ? "—" : noms.join(", ")));
    }
    tc->setMinimumHeight(36 * int(idx.size()) + 40);
    lc->addWidget(tc);
    v->addWidget(cC);
    v->addStretch();
    return root;
}

void FireStation::afficherFormations()
{
    const bool dejaOuverte = pages->currentIndex() == 2;
    formScroll->setWidget(creerFormationsWidget());
    if (!dejaOuverte) allerPage(2);
}

// ============================================================================
//  Export PDF du planning de garde
// ============================================================================
void FireStation::exporterPdf()
{
    // 1) Choix de la semaine et du nombre d'agents par garde
    QDialog dlg(this);
    dlg.setWindowTitle("Planning de garde hebdomadaire");
    auto *form = new QFormLayout(&dlg);
    const QDate auj = QDate::currentDate();
    auto *deSemaine = new QDateEdit(auj.addDays(8 - auj.dayOfWeek()));   // lundi prochain
    deSemaine->setCalendarPopup(true);
    deSemaine->setDisplayFormat("dd/MM/yyyy");
    auto *sbNombre = new QSpinBox;
    sbNombre->setRange(3, 8);   // minimum 3 : 1 chef + 1 chauffeur + 1 agent de terrain
    sbNombre->setValue(3);
    form->addRow("Semaine du :", deSemaine);
    form->addRow("Agents par garde :", sbNombre);
    auto *aide = new QLabel("Le planning commence le lundi de la semaine choisie.\n"
                            "Chaque jour : garde de jour (08h-20h) et garde de nuit (20h-08h).\n"
                            "Chaque garde : 1 chef, 1 chauffeur et au moins 1 agent de terrain (minimum 3).");
    aide->setStyleSheet("color:#777;");
    form->addRow(aide);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(bb);
    if (dlg.exec() != QDialog::Accepted) return;

    const QDate lundi = deSemaine->date().addDays(1 - deSemaine->date().dayOfWeek());
    const QString path = QFileDialog::getSaveFileName(
        this, "Exporter le planning de garde",
        QString("planning_garde_%1.pdf").arg(lundi.toString("yyyy-MM-dd")), "PDF (*.pdf)");
    if (path.isEmpty()) return;

    if (genererPlanningPdf(path, lundi, sbNombre->value()))
        QMessageBox::information(this, "Export", "Planning exporté :\n" + path);
}

// Construit le planning de la semaine par rotation et l'exporte en PDF.
// Règles : un gradé (Sergent ou plus) par garde, un chauffeur si possible,
// pas deux gardes consécutives, agents en congé ou en formation exclus,
// et répartition équitable (on choisit d'abord ceux qui ont le moins de gardes).
bool FireStation::genererPlanningPdf(const QString &chemin, QDate debut, int agentsParGarde)
{
    // --- Agents pouvant être planifiés
    QList<const FicheAgent *> equipe, exclus;
    for (const FicheAgent &a : m_agents) {
        if (!estOperationnel(a.poste)) continue;
        if (a.dispo == "En congé" || a.dispo == "En formation") exclus << &a;
        else equipe << &a;
    }
    // Il faut deux équipes complètes de 3 qui se relaient (pas deux gardes de suite)
    if (equipe.size() < 6) {
        QMessageBox::warning(this, "Planning",
                             QString("Il faut au moins 6 agents opérationnels disponibles "
                                     "(deux équipes de 3 qui se relaient).\nDisponibles actuellement : %1.")
                                 .arg(equipe.size()));
        return false;
    }
    // Rotation d'une semaine à l'autre : l'ordre de départ des agents est décalé selon
    // le numéro de la semaine, pour que les équipes changent chaque semaine
    // (la même semaine redonne toujours le même planning, ce qui permet de le réimprimer).
    int annee = 0;
    const int semaine = debut.weekNumber(&annee);
    const int decalage = (semaine * 3 + annee) % int(equipe.size());
    std::rotate(equipe.begin(), equipe.begin() + decalage, equipe.end());
    // Une semaine sur deux, les chauffeurs commencent par une garde de nuit
    // (sinon un chauffeur seul ferait toujours les gardes de jour)
    const bool chauffeursDeNuit = semaine % 2 == 1;

    // Pour éviter deux gardes de suite, il faut au moins 2 équipes complètes
    const int parGarde = std::max(3, std::min(agentsParGarde, int(equipe.size()) / 2));

    // --- Construction des 14 gardes (7 jours x jour/nuit) par rotation
    const int sergent = int(GRADES.indexOf("Sergent"));
    // Plafond de gardes par agent sur la semaine (répartition équitable)
    const int plafond = (14 * parGarde + int(equipe.size()) - 1) / int(equipe.size());
    QMap<const FicheAgent *, int> nbJour, nbNuit;
    QList<const FicheAgent *> precedente;
    QVector<QList<const FicheAgent *>> gardes(14);

    for (int g = 0; g < 14; ++g) {
        QList<const FicheAgent *> choisis;
        auto nbTotal = [&](const FicheAgent *a) { return nbJour.value(a) + nbNuit.value(a); };
        // candidats libres, triés : le moins de gardes d'abord
        auto candidats = [&](auto filtre) {
            QList<const FicheAgent *> c;
            for (const FicheAgent *a : equipe)
                if (!choisis.contains(a) && !precedente.contains(a) && nbTotal(a) < plafond && filtre(a))
                    c << a;
            std::stable_sort(c.begin(), c.end(), [&](const FicheAgent *x, const FicheAgent *y) {
                return nbTotal(x) < nbTotal(y);
            });
            return c;
        };
        // 1) un gradé, qui sera chef de garde
        const auto grades = candidats([&](const FicheAgent *a) { return GRADES.indexOf(a->grade) >= sergent; });
        if (!grades.isEmpty()) choisis << grades.first();
        const bool sansChauffeur = (g == 0 && chauffeursDeNuit);
        // 2) un chauffeur pour conduire l'engin
        if (choisis.size() < parGarde && !sansChauffeur) {
            const auto chauffeurs = candidats([](const FicheAgent *a) { return a->poste == "Chauffeur"; });
            if (!chauffeurs.isEmpty()) choisis << chauffeurs.first();
        }
        // 3) compléter l'équipe
        auto autres = candidats([&](const FicheAgent *a) { return !(sansChauffeur && a->poste == "Chauffeur"); });
        while (choisis.size() < parGarde && !autres.isEmpty()) choisis << autres.takeFirst();
        // 4) en dernier recours (effectif trop faible), lever les contraintes
        for (const FicheAgent *a : equipe)
            if (choisis.size() < parGarde && !choisis.contains(a)) choisis << a;

        for (const FicheAgent *a : choisis) (g % 2 == 0 ? nbJour : nbNuit)[a]++;
        std::stable_sort(choisis.begin(), choisis.end(), [](const FicheAgent *x, const FicheAgent *y) {
            return GRADES.indexOf(x->grade) > GRADES.indexOf(y->grade);   // chef de garde en premier
        });
        gardes[g] = choisis;
        precedente = choisis;
    }

    // --- Mise en page HTML
    QString chef = "—", rh = "—";
    for (const FicheAgent &ag : m_agents) {
        if (ag.poste == "Chef de caserne" && chef == "—") chef = ag.nom + " " + ag.prenom;
        if (ag.poste == "Responsable RH" && rh == "—")   rh   = ag.nom + " " + ag.prenom;
    }
    const QStringList jours = {"Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi", "Dimanche"};
    auto cellule = [](const QList<const FicheAgent *> &l) {
        QStringList lignes;
        for (int i = 0; i < l.size(); ++i) {
            const FicheAgent *a = l[i];
            lignes << QString("%1%2 %3 %4 <span style='color:#777777'>(%5)</span>")
                          .arg(i == 0 ? "&#9733; " : "", a->grade, a->nom.toHtmlEscaped(),
                               a->prenom.toHtmlEscaped(), a->poste);
        }
        return lignes.join("<br>");
    };

    QString lignesPlanning;
    for (int j = 0; j < 7; ++j) {
        const QDate d = debut.addDays(j);
        const QString fond = j >= 5 ? "#fdf3e1" : "#ffffff";   // week-end en couleur
        lignesPlanning += QString("<tr bgcolor='%1'><td><b>%2</b><br>%3</td><td>%4</td><td>%5</td></tr>")
                              .arg(fond, jours[j], d.toString("dd/MM/yyyy"),
                                   cellule(gardes[2 * j]), cellule(gardes[2 * j + 1]));
    }

    QString lignesBilan;
    QList<const FicheAgent *> tries = equipe;
    std::stable_sort(tries.begin(), tries.end(), [](const FicheAgent *x, const FicheAgent *y) {
        return GRADES.indexOf(x->grade) > GRADES.indexOf(y->grade);
    });
    for (const FicheAgent *a : tries)
        lignesBilan += QString("<tr><td>%1 %2</td><td>%3</td><td>%4</td><td>%5</td>"
                               "<td align='center'>%6</td><td align='center'>%7</td><td align='center'><b>%8</b></td></tr>")
                           .arg(a->nom.toHtmlEscaped(), a->prenom.toHtmlEscaped(), a->poste, a->grade, a->tel)
                           .arg(nbJour.value(a)).arg(nbNuit.value(a)).arg(nbJour.value(a) + nbNuit.value(a));

    QStringList nomsExclus;
    for (const FicheAgent *a : exclus) nomsExclus << QString("%1 %2 (%3)").arg(a->nom, a->prenom, a->dispo);
    const QString remarque = parGarde < agentsParGarde
                                 ? QString("<p style='color:#b3211c'>Effectif insuffisant : %1 agent(s) par garde au lieu de %2.</p>")
                                       .arg(parGarde).arg(agentsParGarde)
                                 : QString();

    const QString html = QString(
                             "<table width='100%'><tr>"
                             "<td width='80'><img src='logo' width='70' height='70'></td>"
                             "<td><h2 style='color:#b3211c'>Planning de garde — semaine du %1 au %2</h2>"
                             "%3<br>Chef de caserne : %4 — Responsable RH : %5 — Édité le %6</td>"
                             "</tr></table><br>%7"
                             "<table border='1' cellspacing='0' cellpadding='5' width='100%'>"
                             "<tr bgcolor='#b3211c'><th><font color='white'>Jour</font></th>"
                             "<th><font color='white'>Garde de jour (08h – 20h)</font></th>"
                             "<th><font color='white'>Garde de nuit (20h – 08h)</font></th></tr>%8</table>"
                             "<p style='font-size:9pt;color:#555555'>&#9733; Chef de garde (agent le plus gradé). "
                             "Règles : un gradé (Sergent ou plus) par garde, un chauffeur si disponible, "
                             "pas deux gardes consécutives, répartition équitable.<br>"
                             "Agents non planifiés : %9</p>")
                             .arg(debut.toString("dd/MM/yyyy"), debut.addDays(6).toString("dd/MM/yyyy"), UNITE, chef, rh,
                                  QDate::currentDate().toString("dd/MM/yyyy"), remarque, lignesPlanning,
                                  nomsExclus.isEmpty() ? "aucun" : nomsExclus.join(", "))
                         + QString("<h3 style='page-break-before:always'>Récapitulatif des gardes par agent</h3>"
                                   "<table border='1' cellspacing='0' cellpadding='4' width='100%'>"
                                   "<tr bgcolor='#dddddd'><th>Agent</th><th>Poste</th><th>Grade</th><th>Téléphone</th>"
                                   "<th>Jour</th><th>Nuit</th><th>Total</th></tr>%1</table>")
                               .arg(lignesBilan);

    QPdfWriter writer(chemin);
    writer.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Landscape,
                                     QMarginsF(12, 12, 12, 12)));
    QTextDocument doc;
    QFont police("Arial");
    police.setPointSize(9);
    doc.setDefaultFont(police);
    doc.addResource(QTextDocument::ImageResource, QUrl("logo"),
                    QImage(":/logo_USPC.png").scaled(240, 240, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    doc.setHtml(html);
    doc.print(&writer);
    return true;
}