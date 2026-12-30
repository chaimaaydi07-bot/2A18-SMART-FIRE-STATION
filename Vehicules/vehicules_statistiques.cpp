#include "vehicules.h"
#include "vehicules_utils.h"
#include <QDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMap>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QTableWidget>
#include <QToolTip>
#include <QVariantAnimation>
#include <cmath>

using namespace VehiculesDetail;

// =====================================================================
//  Widgets de graphiques (dessinés avec QPainter, sans module Charts)
// =====================================================================
namespace {

// ---------- base : widget animé ----------
class AnimWidget : public QWidget {
public:
    explicit AnimWidget(QWidget *parent = nullptr) : QWidget(parent) {}
    void animer() {
        progress = 0.0;
        QVariantAnimation *a = new QVariantAnimation(this);
        a->setDuration(900);
        a->setStartValue(0.0);
        a->setEndValue(1.0);
        a->setEasingCurve(QEasingCurve::OutCubic);
        connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            progress = v.toDouble();
            update();
        });
        a->start(QAbstractAnimation::DeleteWhenStopped);
    }
protected:
    qreal progress = 1.0;
};

// ---------- Donut + légende ----------
class DonutWidget : public AnimWidget {
public:
    explicit DonutWidget(QWidget *parent = nullptr) : AnimWidget(parent) {
        setMinimumSize(380, 200);
        setMouseTracking(true);
    }
    void setData(const QVector<QString> &l, const QVector<int> &v, const QVector<QColor> &c) {
        labels = l; values = v; colors = c; update();
    }
protected:
    bool event(QEvent *e) override {
        if (e->type() == QEvent::Leave) {
            if (hover != -1) { hover = -1; update(); }
            QToolTip::hideText();
        }
        return AnimWidget::event(e);
    }

    void mouseMoveEvent(QMouseEvent *e) override {
        int i = segmentAt(e->position());
        if (i != hover) { hover = i; update(); }
        if (i >= 0) {
            int total = 0;
            for (int v : values) total += v;
            double pct = total ? 100.0 * values[i] / total : 0.0;
            QToolTip::showText(e->globalPosition().toPoint(),
                               QString("<b>%1</b><br>%2 véhicule(s)  —  %3 %")
                                   .arg(labels[i]).arg(values[i]).arg(pct, 0, 'f', 1), this);
        } else {
            QToolTip::hideText();
        }
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        int total = 0;
        for (int v : values) total += v;

        int size = qMin(height() - 20, 180);
        QRectF rect(10, (height() - size) / 2.0, size, size);
        qreal th = 28;
        QRectF ring = rect.adjusted(th / 2, th / 2, -th / 2, -th / 2);

        if (total == 0) {
            p.setPen(QPen(QColor("#f1f1f1"), th));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(ring);
        } else {
            int start = 90 * 16;
            for (int i = 0; i < values.size(); i++) {
                if (values[i] <= 0) continue;
                int span = -int(values[i] * 360.0 * 16 / total * progress);
                bool hv = (i == hover);
                p.setPen(QPen(hv ? colors[i].lighter(112) : colors[i], hv ? th + 8 : th,
                              Qt::SolidLine, Qt::FlatCap));
                p.drawArc(ring, start, span);
                start += span;
            }
        }

        // total au centre
        QFont big = font();
        big.setPointSize(22);
        big.setBold(true);
        p.setFont(big);
        p.setPen(QColor("#222222"));
        p.drawText(QRectF(rect.x(), rect.y() + rect.height() / 2 - 26, rect.width(), 34),
                   Qt::AlignCenter, QString::number(total));
        QFont small = font();
        small.setPointSize(9);
        p.setFont(small);
        p.setPen(QColor("#888888"));
        p.drawText(QRectF(rect.x(), rect.y() + rect.height() / 2 + 6, rect.width(), 20),
                   Qt::AlignCenter, "véhicules");

        // légende
        QFont lf = font();
        lf.setPointSize(10);
        p.setFont(lf);
        int x = size + 40;
        int y0 = (height() - int(labels.size()) * 30) / 2;
        for (int i = 0; i < labels.size(); i++) {
            int y = y0 + i * 30;
            p.setPen(Qt::NoPen);
            p.setBrush(colors[i]);
            p.drawEllipse(QRect(x, y + 6, 12, 12));
            double pct = total ? 100.0 * values[i] / total : 0.0;
            p.setPen(QColor("#444444"));
            p.drawText(QRect(x + 22, y, 260, 24), Qt::AlignVCenter | Qt::AlignLeft,
                       QString("%1 : %2  (%3 %)").arg(labels[i]).arg(values[i]).arg(pct, 0, 'f', 0));
        }
    }
private:
    // quelle part du donut se trouve sous la souris ? (-1 si aucune)
    int segmentAt(const QPointF &pos) const {
        int total = 0;
        for (int v : values) total += v;
        if (total <= 0) return -1;

        int size = qMin(height() - 20, 180);
        QPointF c(10 + size / 2.0, height() / 2.0);
        double dx = pos.x() - c.x();
        double dy = c.y() - pos.y();
        double d = std::sqrt(dx * dx + dy * dy);
        if (d < size / 2.0 - 30 || d > size / 2.0 + 4) return -1;

        double deg = std::atan2(dy, dx) * 180.0 / 3.14159265358979;   // sens trigonométrique
        double a = std::fmod(90.0 - deg + 720.0, 360.0);               // sens horaire depuis le haut
        double cum = 0;
        for (int i = 0; i < values.size(); i++) {
            double span = 360.0 * values[i] / total;
            if (values[i] > 0 && a >= cum && a < cum + span) return i;
            cum += span;
        }
        return -1;
    }

    QVector<QString> labels;
    QVector<int> values;
    QVector<QColor> colors;
    int hover = -1;
};

// ---------- Barres horizontales (dégradé + bulle au survol) ----------
class BarsWidget : public AnimWidget {
public:
    struct Row { QString label; int value; QColor color; };

    explicit BarsWidget(QWidget *parent = nullptr) : AnimWidget(parent) {
        setMinimumHeight(60);
        setMouseTracking(true);
    }
    void setRows(const QVector<Row> &r) {
        rows = r;
        setMinimumHeight(qMax(60, int(rows.size()) * 30 + 10));
        update();
    }
protected:
    bool event(QEvent *e) override {
        if (e->type() == QEvent::Leave) {
            if (hover != -1) { hover = -1; update(); }
            QToolTip::hideText();
        }
        return AnimWidget::event(e);
    }

    void mouseMoveEvent(QMouseEvent *e) override {
        int y = int(e->position().y()) - 5;
        int i = (y >= 0 && (y % 30) < 24) ? y / 30 : -1;
        if (i >= rows.size()) i = -1;
        if (i != hover) { hover = i; update(); }
        if (i >= 0) {
            int tot = 0;
            for (const Row &r : rows) tot += r.value;
            double pct = tot ? 100.0 * rows[i].value / tot : 0.0;
            QToolTip::showText(e->globalPosition().toPoint(),
                               QString("<b>%1</b><br>%2  —  %3 %")
                                   .arg(rows[i].label).arg(rows[i].value).arg(pct, 0, 'f', 1), this);
        } else {
            QToolTip::hideText();
        }
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (rows.isEmpty()) {
            p.setPen(QColor("#888888"));
            p.drawText(rect(), Qt::AlignCenter, "Aucune donnée");
            return;
        }
        int mx = 1;
        for (const Row &r : rows) mx = qMax(mx, r.value);
        const int labelW = 130, valueW = 40;
        int barW = qMax(20, width() - labelW - valueW - 10);
        QFontMetrics fm(font());
        for (int i = 0; i < rows.size(); i++) {
            bool hv = (i == hover);
            int y = i * 30 + 5;
            p.setPen(hv ? QColor("#222222") : QColor("#444444"));
            p.drawText(QRect(0, y, labelW - 8, 22), Qt::AlignVCenter | Qt::AlignLeft,
                       fm.elidedText(rows[i].label, Qt::ElideRight, labelW - 8));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#f1f1f1"));
            p.drawRoundedRect(QRectF(labelW, y + (hv ? 3 : 4), barW, hv ? 16 : 14), 7, 7);
            double w = barW * double(rows[i].value) / mx * progress;
            if (w > 0) {
                double lw = qMax(14.0, w);
                QColor c = hv ? rows[i].color.lighter(112) : rows[i].color;
                QLinearGradient g(QPointF(labelW, 0), QPointF(labelW + lw, 0));
                g.setColorAt(0.0, c.lighter(140));
                g.setColorAt(1.0, c);
                p.setBrush(g);
                p.drawRoundedRect(QRectF(labelW, y + (hv ? 3 : 4), lw, hv ? 16 : 14), 7, 7);
            }
            p.setPen(QColor("#222222"));
            p.drawText(QRect(labelW + barW + 8, y, valueW, 22), Qt::AlignVCenter | Qt::AlignLeft,
                       QString::number(rows[i].value));
        }
    }
private:
    QVector<Row> rows;
    int hover = -1;
};

} // namespace
void vehicules::afficherStatistiques()
{
    QDate today = QDate::currentDate();

    int total = 0, dispo = 0, hs = 0, sommeSante = 0;
    int nbEtat[4]  = {0, 0, 0, 0};   // Disponible, En mission, En maintenance, Hors service
    int nbSante[3] = {0, 0, 0};      // Bon, À surveiller, Critique
    QMap<QString, int> parType;

    for (int r = 0; r < tableauVehicules->rowCount(); r++) {
        if (!tableauVehicules->item(r, ColEtat)
            || !tableauVehicules->item(r, ColDateAchat) || !tableauVehicules->item(r, ColDernierEntretien) || !tableauVehicules->item(r, ColProchainEntretien))
            continue;
        total++;
        QString typ = tableauVehicules->item(r, ColType)->text();
        QString e = tableauVehicules->item(r, ColEtat)->text();
        QDate da = QDate::fromString(tableauVehicules->item(r, ColDateAchat)->text(), FMT);
        QDate dm = QDate::fromString(tableauVehicules->item(r, ColDernierEntretien)->text(), FMT);
        QDate pm = QDate::fromString(tableauVehicules->item(r, ColProchainEntretien)->text(), FMT);

        parType[typ]++;
        if (e == "Disponible")           { nbEtat[0]++; dispo++; }
        else if (e == "En mission")      nbEtat[1]++;
        else if (e == "En maintenance")  nbEtat[2]++;
        else if (e == "Hors service")    { nbEtat[3]++; hs++; }

        int sc = scoreSante(e, da, dm, pm);
        sommeSante += sc;
        if (sc >= 70)      nbSante[0]++;
        else if (sc >= 40) nbSante[1]++;
        else               nbSante[2]++;
    }

    double tauxDispo = total > 0 ? 100.0 * dispo / total : 0.0;
    double tauxHs    = total > 0 ? 100.0 * hs / total : 0.0;
    int santeMoy     = total > 0 ? int(sommeSante / double(total) + 0.5) : 0;

    QDialog *dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle("Statistiques - Véhicules");
    dlg->resize(1120, 760);
    dlg->setStyleSheet(R"QSS(
        QDialog{background:#f4f2ef;}
        QScrollArea{background:#f4f2ef;border:none;}
        QWidget#statInner{background:#f4f2ef;}
        QFrame#statCard{background:#FFFFFF;border:1px solid #e4e0da;border-radius:10px;}
        QLabel{border:none;background:transparent;color:#302934;}
        QLabel#statTitle{font-size:26px;font-weight:700;color:#302934;}
        QLabel#statSubtitle{font-size:13px;color:#777984;}
        QLabel#cardTitle{font-size:15px;font-weight:600;color:#302934;}
        QLabel#kpiValue{font-size:24px;font-weight:700;color:#302934;}
        QLabel#kpiCaption{font-size:12px;color:#777984;}
    )QSS");

    QVBoxLayout *root = new QVBoxLayout(dlg);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    QScrollArea *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    QWidget *inner = new QWidget;
    inner->setObjectName("statInner");
    QVBoxLayout *iv = new QVBoxLayout(inner);
    iv->setContentsMargins(24, 22, 24, 18);
    iv->setSpacing(16);

    QLabel *title = new QLabel("Statistiques des véhicules");
    title->setObjectName("statTitle");
    QLabel *subtitle = new QLabel("Vue d'ensemble des performances de votre parc automobile  •  " + today.toString(FMT));
    subtitle->setObjectName("statSubtitle");
    iv->addWidget(title);
    iv->addWidget(subtitle);

    auto circle = [](const QString &txt, const QString &fg, const QString &bg) -> QLabel * {
        QLabel *l = new QLabel(txt);
        l->setAlignment(Qt::AlignCenter);
        l->setFixedSize(40, 40);
        l->setStyleSheet(QString("background:%1;color:%2;border-radius:20px;font-family:'Segoe UI Emoji';font-size:24px;font-weight:400;").arg(bg, fg));
        return l;
    };

    auto kpi = [&](const QString &val, const QString &cap, const QString &icon, const QString &fg, const QString &bg) -> QFrame * {
        QFrame *f = new QFrame;
        f->setObjectName("statCard");
        f->setMinimumHeight(96);
        QHBoxLayout *l = new QHBoxLayout(f);
        l->setContentsMargins(16, 12, 16, 12);
        l->setSpacing(12);
        l->addWidget(circle(icon, fg, bg));
        QVBoxLayout *texts = new QVBoxLayout;
        texts->setSpacing(0);
        QLabel *v = new QLabel(val);
        v->setObjectName("kpiValue");
        QLabel *c = new QLabel(cap);
        c->setObjectName("kpiCaption");
        c->setWordWrap(true);
        texts->addWidget(v);
        texts->addWidget(c);
        l->addLayout(texts, 1);
        ombre(f);
        return f;
    };

    auto carte = [](const QString &titre, QWidget *contenu) -> QFrame * {
        QFrame *f = new QFrame;
        f->setObjectName("statCard");
        f->setMinimumHeight(230);
        QVBoxLayout *l = new QVBoxLayout(f);
        l->setContentsMargins(18, 16, 18, 16);
        l->setSpacing(10);
        QLabel *t = new QLabel(titre);
        t->setObjectName("cardTitle");
        l->addWidget(t);
        l->addWidget(contenu, 1);
        ombre(f);
        return f;
    };

    QHBoxLayout *kpis = new QHBoxLayout;
    kpis->setSpacing(14);
    kpis->addWidget(kpi(QString::number(total), "Véhicules", "🚒", "#b51c2a", "#ffe5e7"), 1);
    kpis->addWidget(kpi(QString::number(tauxDispo, 'f', 1) + " %", "Taux de disponibilité", "✅", "#22A559", "#DCFCE7"), 1);
    kpis->addWidget(kpi(QString::number(tauxHs, 'f', 1) + " %", "Taux hors service", "❌", "#777984", "#fbf7f8"), 1);
    kpis->addWidget(kpi(QString::number(santeMoy) + " %", "Santé moyenne du parc", "❤️", "#b51c2a", "#ffe5e7"), 1);
    iv->addLayout(kpis);

    DonutWidget *donut = new DonutWidget;
    donut->setData({"Disponible", "En mission", "En maintenance", "Hors service"},
                   {nbEtat[0], nbEtat[1], nbEtat[2], nbEtat[3]},
                   {QColor("#22A559"), QColor("#777984"), QColor("#F59E0B"), QColor("#b51c2a")});

    BarsWidget *types = new BarsWidget;
    QVector<BarsWidget::Row> rowsType;
    QStringList typePalette = {"#b51c2a", "#777984", "#981a27", "#8b8490", "#dfe2e7", "#F59E0B"};
    int ci = 0;
    for (auto it = parType.constBegin(); it != parType.constEnd(); ++it, ++ci)
        rowsType.push_back({it.key(), it.value(), QColor(typePalette[ci % typePalette.size()])});
    types->setRows(rowsType);

    QHBoxLayout *row1 = new QHBoxLayout;
    row1->setSpacing(14);
    row1->addWidget(carte("Répartition par état", donut), 1);
    row1->addWidget(carte("Véhicules par type", types), 1);
    iv->addLayout(row1);

    BarsWidget *santeBars = new BarsWidget;
    QVector<BarsWidget::Row> rowsSante;
    rowsSante.push_back({"Bon", nbSante[0], QColor("#22A559")});
    rowsSante.push_back({"À surveiller", nbSante[1], QColor("#F59E0B")});
    rowsSante.push_back({"Critique", nbSante[2], QColor("#b51c2a")});
    santeBars->setRows(rowsSante);

    QWidget *santeBox = new QWidget;
    QVBoxLayout *sbx = new QVBoxLayout(santeBox);
    sbx->setContentsMargins(0, 0, 0, 0);
    sbx->setSpacing(6);
    sbx->addWidget(santeBars);
    QLabel *santeNote = new QLabel("Score calculé automatiquement : cycle de maintenance, âge et état du véhicule.");
    santeNote->setWordWrap(true);
    santeNote->setStyleSheet("color:#777984;font-size:11px;");
    sbx->addWidget(santeNote);

    QHBoxLayout *row2 = new QHBoxLayout;
    row2->setSpacing(14);
    row2->addWidget(carte("Santé du parc (maintenance prédictive)", santeBox), 1);
    iv->addLayout(row2);

    iv->addStretch();
    scroll->setWidget(inner);
    root->addWidget(scroll, 1);

    donut->animer();
    types->animer();
    santeBars->animer();

    fondu(dlg);
    dlg->exec();
}
