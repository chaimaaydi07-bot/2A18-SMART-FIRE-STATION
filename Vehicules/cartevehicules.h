#ifndef CARTEVEHICULES_H
#define CARTEVEHICULES_H
#include "vehicules_utils.h"
#include <QWidget>
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkDiskCache>
#include <QStandardPaths>
#include <QCache>
#include <QSet>
#include <QTimer>
#include <QVector>
#include <QToolTip>
#include <cmath>
#include <functional>

// Native Qt map: only visible OpenStreetMap tiles are requested.
class CarteVehicules : public QWidget {
public:
    struct PositionVehicule {
        QString id, matricule;
        double latitude, longitude;
    };
    static bool lireCoordonnees(const QString &texte, double &latitude, double &longitude) {
        const auto parts = texte.split(',');
        bool a = false, b = false;
        latitude = parts.value(0).toDouble(&a);
        longitude = parts.value(1).toDouble(&b);
        return parts.size() == 2 && a && b && VehiculesDetail::coordonneesValides(latitude, longitude);
    }
    void definirVehicules(const QVector<PositionVehicule> &positions) {
        vehicules = positions;
        update();
    }
    int nombreVehicules() const { return vehicules.size(); }
    void afficherTous() {
        if (vehicules.isEmpty()) { tunisie(); return; }
        QRectF limites;
        // Reserve space for marker labels and the map instructions.
        for (zoom = 12; zoom > 5; --zoom) {
            const auto premier = projeter(vehicules.first().latitude, vehicules.first().longitude);
            double gauche = premier.x(), droite = premier.x(), haut = premier.y(), bas = premier.y();
            for (const auto &v : vehicules) {
                const auto p = projeter(v.latitude, v.longitude);
                gauche = qMin(gauche, p.x()); droite = qMax(droite, p.x());
                haut = qMin(haut, p.y()); bas = qMax(bas, p.y());
            }
            limites = QRectF(QPointF(gauche, haut), QPointF(droite, bas));
            if (limites.width() <= qMax(100, width()-240) && limites.height() <= qMax(100, height()-120)) break;
        }
        // Recompute the centre at the final zoom (including the minimum zoom).
        QPointF minimum = projeter(vehicules.first().latitude, vehicules.first().longitude);
        QPointF maximum = minimum;
        for (const auto &v : vehicules) {
            const auto p = projeter(v.latitude, v.longitude);
            minimum.setX(qMin(minimum.x(), p.x())); minimum.setY(qMin(minimum.y(), p.y()));
            maximum.setX(qMax(maximum.x(), p.x())); maximum.setY(qMax(maximum.y(), p.y()));
        }
        centre = (minimum+maximum)/2;
        update();
    }
    std::function<void(double, double)> positionChoisie;
    void definirInstruction(const QString &texte) { instruction = texte; update(); }
    explicit CarteVehicules(QWidget *parent = nullptr) : QWidget(parent), reseau(this) {
        setMinimumHeight(440);
        setMouseTracking(true);
        setCursor(Qt::CrossCursor);
        auto *cache = new QNetworkDiskCache(this);
        cache->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/map-tiles");
        cache->setMaximumCacheSize(64 * 1024 * 1024);
        reseau.setCache(cache);
        centre = projeter(34.0, 9.5);
    }
    void zoomer(int delta) {
        int nouveau = qBound(5, zoom + delta, 16);
        centre *= std::pow(2.0, nouveau - zoom);
        zoom = nouveau;
        update();
    }
    void tunisie() { zoom = 6; centre = projeter(34.0, 9.5); update(); }
    void effacerPosition() { marqueur = false; update(); }
    void afficherPosition(double latitude, double longitude) {
        lat = latitude; lon = longitude; marqueur = true;
        centre = projeter(lat, lon); update();
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#e9eef0"));
        QPointF origine = centre - QPointF(width()/2.0, height()/2.0);
        int n = 1 << zoom;
        for (int x = int(std::floor(origine.x()/256)); x <= int(std::floor((origine.x()+width())/256)); ++x) {
            for (int y = int(std::floor(origine.y()/256)); y <= int(std::floor((origine.y()+height())/256)); ++y) {
                if (x < 0 || y < 0 || x >= n || y >= n) continue;
                QString key = QString("%1/%2/%3").arg(zoom).arg(x).arg(y);
                QPointF point(x*256-origine.x(), y*256-origine.y());
                if (auto *tile = tuiles.object(key)) p.drawPixmap(point, *tile);
                else {
                    p.setPen(QColor("#d3dde1")); p.drawRect(QRectF(point, QSizeF(256,256)));
                    demander(key);
                }
            }
        }
        p.setRenderHint(QPainter::Antialiasing);
        QVector<QRectF> etiquettes;
        for (const auto &v : vehicules) {
            const QPointF point = projeter(v.latitude, v.longitude) - origine;
            if (!rect().adjusted(-180,-30,180,30).contains(point.toPoint())) continue;
            const QColor couleur = v.id == property("selectedId").toString() ? QColor("#1565c0") : QColor("#b51c2a");
            p.setPen(QPen(Qt::white,2)); p.setBrush(couleur);
            p.drawEllipse(point,7,7);
            const QString texte = v.matricule;
            QRectF label(point + QPointF(12,-12), QSizeF(p.fontMetrics().horizontalAdvance(texte)+14,24));
            label.moveLeft(qBound(2.0,label.left(),qMax(2.0,width()-label.width()-2)));
            // Stagger labels for vehicles sharing the same location.
            for (int tentative=0; tentative<vehicules.size(); ++tentative) {
                bool collision=false;
                for (const auto &autre : etiquettes) if (label.intersects(autre)) { collision=true; break; }
                if (!collision) break;
                label.translate(0,26);
            }
            etiquettes.append(label);
            p.setPen(QPen(couleur,1)); p.setBrush(QColor(255,255,255,240));
            p.drawRoundedRect(label,5,5);
            p.drawLine(point,label.topLeft()+QPointF(0,12));
            p.setPen(couleur); p.drawText(label,Qt::AlignCenter,texte);
        }
        if (marqueur) {
            QPointF point = projeter(lat,lon) - origine;
            p.setPen(QPen(Qt::white,3)); p.setBrush(QColor("#ef8b00"));
            p.drawEllipse(point,9,9);
            p.setPen(QPen(QColor("#ef8b00"),2)); p.drawEllipse(point,15,15);
        }
        p.fillRect(QRect(8,8,qMin(width()-16,570),28), QColor(255,255,255,235));
        p.setPen(QColor("#302934"));
        p.drawText(QRect(15,8,width()-30,28), Qt::AlignVCenter,
                   erreurReseau ? "Fond de carte indisponible : vérifiez Internet, puis Réessayer." :
                   instruction);
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button()!=Qt::LeftButton) return;
        depart = dernier = e->position(); deplacement = false;
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (!(e->buttons() & Qt::LeftButton)) {
            QStringList details;
            const QPointF origine = centre-QPointF(width()/2.0,height()/2.0);
            for (const auto &v : vehicules)
                if ((projeter(v.latitude,v.longitude)-origine-e->position()).manhattanLength()<16)
                    details << v.matricule;
            if (!details.isEmpty()) QToolTip::showText(e->globalPosition().toPoint(),details.join('\n'),this);
            else QToolTip::hideText();
            return;
        }
        if ((e->position()-depart).manhattanLength()>5) deplacement=true;
        if (deplacement) { centre -= e->position()-dernier; update(); }
        dernier=e->position();
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button()!=Qt::LeftButton || deplacement || (e->position()-depart).manhattanLength()>5) return;
        QPointF monde = centre + e->position()-QPointF(width()/2.0,height()/2.0);
        double taille = 256.0 * (1 << zoom);
        double longitude = monde.x()/taille*360.0-180.0;
        double latitude = std::atan(std::sinh(3.141592653589793*(1-2*monde.y()/taille)))*180.0/3.141592653589793;
        // Bounding region of Tunisia; this does not assert an administrative border.
        if (!VehiculesDetail::coordonneesValides(latitude, longitude)) {
            setToolTip("Choisissez un point dans la zone de la Tunisie."); return;
        }
        lat=latitude; lon=longitude; marqueur=true; update();
        if(positionChoisie) positionChoisie(lat,lon);
    }
    void wheelEvent(QWheelEvent *e) override { zoomer(e->angleDelta().y()>0?1:-1); e->accept(); }
public:
    void reessayer() { echecs.clear(); erreurReseau=false; update(); }
private:
    QPointF projeter(double latitude, double longitude) const {
        double taille=256.0*(1<<zoom);
        double radians=qBound(-85.0,latitude,85.0)*3.141592653589793/180.0;
        return QPointF((longitude+180.0)/360.0*taille,
                       (1-std::asinh(std::tan(radians))/3.141592653589793)/2*taille);
    }
    void demander(const QString &key) {
        if (enCours.contains(key) || echecs.contains(key)) return;
        enCours.insert(key);
        QNetworkRequest request(QUrl("https://tile.openstreetmap.org/"+key+".png"));
        request.setRawHeader("User-Agent", "SmartFireStation/1.0 (Qt vehicle location map)");
        request.setAttribute(QNetworkRequest::CacheLoadControlAttribute,QNetworkRequest::PreferCache);
        request.setTransferTimeout(12000);
        auto *reply=reseau.get(request);
        connect(reply,&QNetworkReply::finished,this,[this,reply,key] {
            enCours.remove(key);
            QPixmap image;
            if (reply->error()==QNetworkReply::NoError && image.loadFromData(reply->readAll()))
                tuiles.insert(key,new QPixmap(image));
            else { echecs.insert(key); erreurReseau=true; }
            reply->deleteLater(); update();
        });
    }
    QNetworkAccessManager reseau;
    QString instruction = "Cliquez pour placer le véhicule · Glissez pour déplacer · Molette pour zoomer";
    QVector<PositionVehicule> vehicules;
    QCache<QString,QPixmap> tuiles{256};
    QSet<QString> enCours, echecs;
    QPointF centre, depart, dernier;
    int zoom=6;
    bool deplacement=false, marqueur=false, erreurReseau=false;
    double lat=0,lon=0;
};
#endif
