#include <QtWidgets>
#include <QSystemTrayIcon>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QSaveFile>
#include <QSqlQuery>
#include <QSqlError>
#include <QPainterPath>
#include <QPdfWriter>
#include <QPageLayout>
#include <QPageSize>
#include <QTextDocument>
#include <QUuid>
#include "arduino.h"
#include <QRegularExpression>
#include <QRegularExpressionValidator>

#include <algorithm>
#include <vector>
#include <cmath>

#include "incidents.h"
#include "incident.h"
#include "incident_arduino_dispatch.h"

namespace incidents {

static constexpr double PI = 3.14159265358979323846;

static QString incidentNumber(const QString &id)
{
    return id;
}

static int gravityRank(const QString &gravity)
{
    if (gravity == "Critique") return 4;
    if (gravity == "Élevée") return 3;
    if (gravity == "Moyenne") return 2;
    return 1;
}

static QString calculatePriority(const Incident &incident)
{
    if (incident.getGravity() == "Critique" || incident.getVictims() >= 5)
        return "Urgente";

    if (incident.getGravity() == "Élevée" || incident.getVictims() >= 2)
        return "Haute";

    if (incident.getGravity() == "Moyenne" || incident.getVictims() >= 1)
        return "Normale";

    return "Faible";
}

static bool isUrgentActive(const Incident &incident)
{
    return !incident.getArchived() && incident.getStatus() != "Terminé"
        && calculatePriority(incident) == "Urgente";
}

class AnimatedTitle : public QLabel {
public:
    explicit AnimatedTitle(
        const QString &title,
        QWidget *parent = nullptr
        ) : QLabel(title, parent)
    {
        QFont f("Segoe UI");
        f.setPixelSize(20);
        f.setBold(true);
        setFont(f);

        setMinimumHeight(36);
        setSizePolicy(
            QSizePolicy::Preferred,
            QSizePolicy::Fixed
            );

        reserveTextSpace();

        auto *timer = new QTimer(this);
        timer->setInterval(55);

        connect(timer, &QTimer::timeout, this, [this] {
            const int total = static_cast<int>(text().size());

            shimmer += 0.018;
            if (shimmer >= 1.0)
                shimmer -= 1.0;

            if (pauseTicks > 0) {
                --pauseTicks;
                update();
                return;
            }

            if (direction > 0) {
                revealed = std::min(revealed + 1, total);

                if (revealed >= total) {
                    direction = -1;
                    pauseTicks = 50;
                }
            } else {
                revealed = std::max(0, revealed - 1);

                if (revealed == 0) {
                    direction = 1;
                    pauseTicks = 10;
                }
            }

            update();
        });

        timer->start();
    }

    QSize sizeHint() const override
    {
        const QFontMetricsF metrics(font());

        return QSize(
            static_cast<int>(
                std::ceil(metrics.horizontalAdvance(text()))
                ) + 30,
            36
            );
    }

protected:
    void changeEvent(QEvent *event) override
    {
        QLabel::changeEvent(event);

        if (event->type() == QEvent::FontChange)
            reserveTextSpace();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const QString visible = text().left(revealed);
        const QFontMetricsF metrics(font());

        const double baseline =
            (height() - metrics.height()) / 2.0
            + metrics.ascent();

        QPainterPath path;
        path.addText(QPointF(8, baseline), font(), visible);

        const double pulse =
            0.5 + 0.5 * std::sin(2.0 * PI * shimmer);

        painter.setBrush(Qt::NoBrush);

        painter.setPen(QPen(
            QColor(
                255, 157, 73,
                static_cast<int>(30 + 30 * pulse)
                ),
            9
            ));
        painter.drawPath(path);

        painter.setPen(QPen(
            QColor(
                213, 51, 65,
                static_cast<int>(45 + 35 * pulse)
                ),
            4
            ));
        painter.drawPath(path);

        const double position =
            -60.0 + (width() + 120.0) * shimmer;

        QLinearGradient light(
            position - 55, 0,
            position + 55, 0
            );

        light.setColorAt(0.00, QColor("#8f1723"));
        light.setColorAt(0.35, QColor("#8f1723"));
        light.setColorAt(0.48, QColor("#da4f38"));
        light.setColorAt(0.52, QColor("#ffbf66"));
        light.setColorAt(0.65, QColor("#8f1723"));
        light.setColorAt(1.00, QColor("#8f1723"));

        painter.setPen(Qt::NoPen);
        painter.setBrush(light);
        painter.drawPath(path);

        if (pauseTicks == 0 || pulse > 0.45) {
            const double cursorX =
                11.0 + metrics.horizontalAdvance(visible);

            painter.setPen(
                QPen(QColor("#ffaf5c"), 2.5)
                );

            painter.drawLine(
                QPointF(
                    cursorX,
                    baseline - metrics.ascent() * 0.85
                    ),
                QPointF(cursorX, baseline + 2)
                );
        }
    }

private:
    int revealed = 0;
    int direction = 1;
    int pauseTicks = 0;
    double shimmer = 0.0;

    void reserveTextSpace()
    {
        const QFontMetricsF metrics(font());

        setMinimumWidth(
            static_cast<int>(
                std::ceil(metrics.horizontalAdvance(text()))
                ) + 30
            );
    }
};

class AnimatedButton : public QPushButton {
public:
    explicit AnimatedButton(
        const QString &text,
        QWidget *parent = nullptr
        ) : QPushButton(text, parent)
    {
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(34);

        auto *animation = new QVariantAnimation(this);
        animation->setStartValue(0.0);
        animation->setEndValue(1.0);
        animation->setDuration(2600);
        animation->setLoopCount(-1);

        connect(
            animation,
            &QVariantAnimation::valueChanged,
            this,
            [this](const QVariant &value) {
                phase = value.toDouble();
                update();
            }
            );

        animation->start();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QStyleOptionButton option;
        initStyleOption(&option);

        QStylePainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const double pulse =
            0.5 + 0.5 * std::sin(2.0 * PI * phase);

        const double zoom =
            isDown() ? 0.93 : 0.94 + 0.05 * pulse;

        painter.translate(
            width() / 2.0,
            height() / 2.0
            );
        painter.scale(zoom, zoom);
        painter.translate(
            -width() / 2.0,
            -height() / 2.0
            );

        option.rect = rect().adjusted(3, 3, -3, -3);

        const QString label = option.text;
        const QIcon icon = option.icon;

        option.text.clear();
        option.icon = QIcon();

        painter.drawControl(
            QStyle::CE_PushButton,
            option
            );

        const QRectF border =
            QRectF(option.rect).adjusted(1, 1, -1, -1);

        if (isEnabled()) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(
                QColor(
                    255, 174, 75,
                    static_cast<int>(110 + 100 * pulse)
                    ),
                2.2
                ));
            painter.drawRoundedRect(border, 9, 9);

            QPainterPath clip;
            clip.addRoundedRect(border, 9, 9);

            painter.save();
            painter.setClipPath(clip);

            const double x =
                -60.0 + (width() + 120.0) * phase;

            QLinearGradient shine(
                x - 35, 0,
                x + 35, height()
                );

            shine.setColorAt(
                0.00, QColor(255, 231, 185, 0)
                );
            shine.setColorAt(
                0.40, QColor(255, 231, 185, 0)
                );
            shine.setColorAt(
                0.50, QColor(255, 231, 185, 120)
                );
            shine.setColorAt(
                0.60, QColor(255, 231, 185, 0)
                );
            shine.setColorAt(
                1.00, QColor(255, 231, 185, 0)
                );

            painter.fillRect(
                border,
                QBrush(shine)
                );
            painter.restore();
        }

        option.text = label;
        option.icon = icon;

        painter.drawControl(
            QStyle::CE_PushButtonLabel,
            option
            );
    }

private:
    double phase = 0.0;
};

class BrightnessOverlay : public QWidget {
public:
    explicit BrightnessOverlay(QWidget *parent)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setAutoFillBackground(false);

        parent->installEventFilter(this);
        setGeometry(parent->rect());

        show();
        raise();
    }

    void setBrightness(int value)
    {
        brightness = qBound(60, value, 100);
        update();
    }

protected:
    bool eventFilter(
        QObject *object,
        QEvent *event
        ) override
    {
        if (
            object == parentWidget() &&
            (
                event->type() == QEvent::Resize ||
                event->type() == QEvent::Show
                )
            ) {
            setGeometry(parentWidget()->rect());
            raise();
        }

        return QWidget::eventFilter(object, event);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);

        painter.fillRect(
            rect(),
            QColor(0, 0, 0, (100 - brightness) * 2)
            );
    }

private:
    int brightness = 100;
};

static QString applicationStyle()
{
    return QString::fromUtf8(R"CSS(
        QWidget {
            font-family: "Segoe UI";
            color: #302934;
        }

        QWidget#root, QWidget#content, QScrollArea {
            background: #f3f5f7;
        }

        QFrame#card {
            background: white;
            border: 1px solid #e6e8ec;
            border-radius: 18px;
        }

        QFrame#priorityCard {
            background: #fff5f4;
            border: 2px solid #f2c7c2;
            border-radius: 14px;
        }

        QFrame#brightnessCard {
            background: white;
            border: 1px solid #ebc5ca;
            border-radius: 10px;
        }

        QLabel#heading {
            font-size: 27px;
            font-weight: 800;
            color: #211e25;
        }

        QLabel#statisticsTitle {
            font-size: 27px;
            font-weight: 800;
            color: #211e25;
        }

        QLabel#subheading {
            font-size: 12px;
            color: #777984;
        }

        QLabel#fieldTitle {
            font-size: 12px;
            font-weight: 700;
        }

        QLabel#count {
            color: white;
            background: #981a27;
            border-radius: 12px;
            padding: 5px 10px;
        }

        QLabel#alertTitle {
            color: #981a27;
            font-size: 15px;
            font-weight: 800;
        }

        QLabel#chartTitle {
            font-size: 15px;
            font-weight: 800;
        }

        QLineEdit, QComboBox, QDateTimeEdit,
        QSpinBox, QTextEdit {
            background: #fbfbfc;
            color: #302934;
            border: 2px solid #dfe2e7;
            border-radius: 8px;
            padding: 4px 6px;
            min-height: 19px;
            font-size: 12px;
        }

        QLineEdit:focus, QComboBox:focus,
        QDateTimeEdit:focus, QSpinBox:focus,
        QTextEdit:focus {
            background: white;
            border-color: #bd1e2c;
        }

        QComboBox QAbstractItemView {
            background: white;
            selection-background-color: #ffe5e7;
            selection-color: #64131d;
        }

        QPushButton#primary, QPushButton#outline,
        QPushButton#archive, QPushButton#danger {
            border-radius: 9px;
            padding: 5px 10px;
            font-weight: 700;
        }

        QPushButton#primary {
            color: white;
            background: #b51c2a;
            border: 2px solid #8f1420;
        }

        QPushButton#primary:hover {
            background: #cf2635;
        }

        QPushButton#outline {
            color: #a61725;
            background: white;
            border: 2px solid #c94d59;
        }

        QPushButton#outline:hover {
            background: #fff1f2;
        }

        QPushButton#archive {
            color: #981a27;
            background: #fff0f1;
            border: 2px solid #e0a3aa;
        }

        QPushButton#archive:hover {
            background: #f9dce0;
        }

        QPushButton#danger {
            color: white;
            background: #8f1420;
            border: 2px solid #74101a;
        }

        QPushButton#danger:hover {
            background: #c1121f;
        }

        QPushButton#compactAction {
            background: white;
            color: #981a27;
            border: 1px solid #d6a6ae;
            border-radius: 6px;
            padding: 0px 8px;
            font-size: 11px;
            font-weight: 600;
        }

        QPushButton#compactAction:hover {
            background: #fff0f2;
            border-color: #b51c2a;
        }

        QPushButton#compactAction:pressed {
            background: #f5dce1;
        }

        QPushButton:disabled {
            color: #999999;
        }

        QTableWidget {
            background: white;
            alternate-background-color: #fbf7f8;
            border: 1px solid #e4e6ea;
            border-radius: 10px;
            gridline-color: #eceef1;
            selection-background-color: #ffe5e7;
            selection-color: #302934;
            font-size: 11px;
        }

        QHeaderView::section {
            color: white;
            background: #5b1722;
            border: none;
            border-right: 1px solid #762834;
            padding: 8px 4px;
            font-size: 10px;
            font-weight: 700;
        }

        QPushButton#tableAction {
            color: #9e1724;
            background: #fff4f5;
            border: 1px solid #efc9cd;
            border-radius: 6px;
            padding: 4px;
            font-size: 10px;
        }

        QPushButton#tableAction:hover {
            background: #f6d6da;
        }

        QPushButton#tableDelete {
            color: white;
            background: #8f1420;
            border: 1px solid #74101a;
            border-radius: 6px;
            padding: 4px;
            font-size: 10px;
        }

        QPushButton#tableDelete:hover {
            background: #c1121f;
        }

        QSlider::groove:horizontal {
            background: #ead7da;
            height: 5px;
            border-radius: 2px;
        }

        QSlider::sub-page:horizontal {
            background: #b51c2a;
        }

        QSlider::handle:horizontal {
            background: #b51c2a;
            border: 2px solid white;
            width: 13px;
            margin: -6px 0;
            border-radius: 7px;
        }

        QProgressBar {
            background: #f3e4e6;
            border: none;
            border-radius: 7px;
            min-height: 14px;
            max-height: 18px;
        }

        QProgressBar::chunk {
            background: #b51c2a;
            border-radius: 7px;
        }
    )CSS");
}

class MainWindow : public QMainWindow {
public:
    MainWindow()
    {
        setWindowTitle(
            "Smart Fire Station — Gestion des incidents"
            );

        resize(1200, 700);
        setMinimumSize(0, 0);
        setStyleSheet(applicationStyle());

        createInterface();

        loadIncidents();
        refreshTable();
    }

private:
    std::vector<Incident> incidents;

    QSystemTrayIcon *priorityTray = nullptr;
    QString selectedId;
    int brightness = 100;

    QComboBox *typeInput = nullptr;
    QComboBox *gravityInput = nullptr;
    QDateTimeEdit *dateInput = nullptr;
    QSpinBox *victimsInput = nullptr;
    QSpinBox *dispatchCountInput = nullptr;
    QLineEdit *addressInput = nullptr;
    QLineEdit *codeInput = nullptr;
    QLabel *addressError = nullptr;
    QLabel *codeError = nullptr;
    QTextEdit *descriptionInput = nullptr;
    QComboBox *statusInput = nullptr;
    QLabel *arduinoTestStatus = nullptr;
    enum class SourceAlerte { Aucune, Arduino };
    SourceAlerte sourceAlerte = SourceAlerte::Aucune;
    Arduino arduino;
    IncidentArduinoDispatch dispatchArduino{arduino};

    QLineEdit *searchInput = nullptr;
    QComboBox *gravityFilter = nullptr;
    QComboBox *sortInput = nullptr;

    QTableWidget *table = nullptr;
    QLabel *countLabel = nullptr;
    QLabel *alertText = nullptr;

    QVBoxLayout *urgentListLayout = nullptr;
    AnimatedButton *alertButton = nullptr;

    QSlider *brightnessSlider = nullptr;
    QLabel *brightnessLabel = nullptr;
    BrightnessOverlay *brightnessOverlay = nullptr;

    QFrame *createCard()
    {
        auto *card = new QFrame;
        card->setObjectName("card");
        return card;
    }

    AnimatedButton *createButton(
        const QString &text,
        const QString &styleName = "outline"
        )
    {
        auto *button = new AnimatedButton(text);
        button->setObjectName(styleName);
        return button;
    }

    QVBoxLayout *createField(
        const QString &title,
        QWidget *input
        )
    {
        auto *layout = new QVBoxLayout;
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(3);

        auto *label = new QLabel(title);
        label->setObjectName("fieldTitle");

        layout->addWidget(label);
        layout->addWidget(input);

        return layout;
    }

    void createInterface()
    {
        auto *root = new QWidget;
        root->setObjectName("root");
        setCentralWidget(root);

        auto *mainLayout = new QHBoxLayout(root);
        mainLayout->setContentsMargins(0, 0, 0, 0);
        mainLayout->setSpacing(0);

        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);

        mainLayout->addWidget(scroll, 1);

        auto *content = new QWidget;
        content->setObjectName("content");
        scroll->setWidget(content);

        auto *page = new QVBoxLayout(content);
        page->setContentsMargins(14, 10, 14, 10);
        page->setSpacing(10);

        auto *header = new QHBoxLayout;
        auto *titles = new QVBoxLayout;
        titles->setSpacing(5);

        auto *heading = new QLabel(
            "Gestion des incidents"
            );
        heading->setObjectName("heading");

        auto *subtitle = new QLabel(
            "Créer, consulter et suivre les incidents en temps réel"
            );
        subtitle->setObjectName("subheading");
        subtitle->setWordWrap(true);

        auto *line = new QFrame;
        line->setFixedSize(82, 4);
        line->setStyleSheet(
            "background:#c51f2e;"
            "border:none;"
            "border-radius:2px;"
            );

        titles->addWidget(heading);
        titles->addWidget(subtitle);
        titles->addWidget(line);

        header->addLayout(titles, 1);

        auto *statisticsButton =
            new QPushButton("Statistiques");

        auto *pdfButton =
            new QPushButton("Fiche de mission (PDF)");

        for (
            QPushButton *button :
            {statisticsButton, pdfButton}
            ) {
            button->setObjectName("compactAction");
            button->setCursor(Qt::PointingHandCursor);
            button->setFixedHeight(32);
            button->setSizePolicy(
                QSizePolicy::Fixed,
                QSizePolicy::Fixed
                );
        }

        statisticsButton->setFixedWidth(112);
        pdfButton->setFixedWidth(138);

        auto *headerRight = new QVBoxLayout;
        headerRight->setSpacing(8);

        auto *brightnessCard = new QFrame;
        brightnessCard->setObjectName("brightnessCard");
        brightnessCard->setFixedWidth(150);

        auto *brightnessLayout =
            new QVBoxLayout(brightnessCard);

        brightnessLayout->setContentsMargins(9, 6, 9, 6);
        brightnessLayout->setSpacing(5);

        brightnessLabel =
            new QLabel("☀ Luminosité : 100 %");

        brightnessLabel->setStyleSheet(
            "font-size:11px;font-weight:600;"
            );

        brightnessSlider = new QSlider(Qt::Horizontal);
        brightnessSlider->setRange(60, 100);
        brightnessSlider->setValue(100);
        brightnessSlider->setFixedWidth(85);

        brightnessLayout->addWidget(brightnessLabel);
        brightnessLayout->addWidget(
            brightnessSlider,
            0,
            Qt::AlignHCenter
            );

        headerRight->addWidget(
            brightnessCard,
            0,
            Qt::AlignRight
            );

        auto *topActions = new QHBoxLayout;
        topActions->setSpacing(8);
        topActions->addStretch();
        topActions->addWidget(statisticsButton);
        topActions->addWidget(pdfButton);

        headerRight->addLayout(topActions);
        header->addLayout(headerRight);
        page->addLayout(header);

        auto *columns = new QHBoxLayout;
        columns->setSpacing(10);
        page->addLayout(columns, 1);

        auto *formCard = createCard();
        columns->addWidget(formCard, 43);

        auto *form = new QVBoxLayout(formCard);
        form->setContentsMargins(12, 10, 12, 10);
        form->setSpacing(7);

        form->addWidget(
            new AnimatedTitle("Nouvel incident")
            );

        auto *formDescription = new QLabel(
            "Saisir les informations de l'incident"
            );
        formDescription->setObjectName("subheading");
        form->addWidget(formDescription);

        typeInput = new QComboBox;
        typeInput->addItems({
            "Incendie",
            "Accident",
            "Fuite de gaz",
            "Sauvetage",
            "Autre"
        });

        gravityInput = new QComboBox;
        gravityInput->addItems({
            "Faible",
            "Moyenne",
            "Élevée",
            "Critique"
        });

        dateInput = new QDateTimeEdit(
            QDateTime::currentDateTime()
            );
        dateInput->setDisplayFormat(
            "dd/MM/yyyy HH:mm"
            );
        dateInput->setCalendarPopup(true);

        victimsInput = new QSpinBox;
        victimsInput->setRange(0, 9999);

        dispatchCountInput = new QSpinBox;
        dispatchCountInput->setRange(0, 9999);
        dispatchCountInput->setSpecialValueText("À saisir");

        addressInput = new QLineEdit;
        codeInput = new QLineEdit;
        codeInput->setMaxLength(20);
        codeInput->setPlaceholderText("Ex. INC-2026-001 (obligatoire)");
        codeInput->setValidator(new QRegularExpressionValidator(
            QRegularExpression("INC-[0-9]{4}-[0-9]{3}"), codeInput));
        addressInput->setValidator(new QRegularExpressionValidator(
            QRegularExpression(Incident::motifAdresse()), addressInput));
        addressError = new QLabel;
        codeError = new QLabel;
        for (QLabel *label : {addressError, codeError}) {
            label->setStyleSheet("color:#b42318;font-size:11px;");
            label->setWordWrap(true);
            label->hide();
        }
        connect(addressInput, &QLineEdit::textChanged, this, [this] {
            addressError->hide();
        });
        connect(codeInput, &QLineEdit::textChanged, this, [this] {
            codeError->hide();
        });
        connect(addressInput, &QLineEdit::inputRejected, this, [this] {
            addressError->setText("Utilisez des lettres, des chiffres et une ponctuation d’adresse usuelle.");
            addressError->show();
        });
        connect(codeInput, &QLineEdit::inputRejected, this, [this] {
            codeError->setText("Format obligatoire : INC-2026-001 (INC-, année, 3 chiffres).");
            codeError->show();
        });
        addressInput->setMaxLength(150);
        addressInput->setPlaceholderText(
            "Ex. Tunis, Centre-ville"
            );

        descriptionInput = new QTextEdit;
        descriptionInput->setFixedHeight(60);
        descriptionInput->setPlaceholderText(
            "Décrivez brièvement la situation et les risques observés..."
            );

        statusInput = new QComboBox;
        statusInput->addItems({
            "Signalé",
            "En cours",
            "Terminé"
        });

        auto *grid = new QGridLayout;
        grid->setHorizontalSpacing(8);
        grid->setVerticalSpacing(7);

        grid->addLayout(
            createField("Type d'incident", typeInput),
            0, 0
            );

        grid->addLayout(
            createField("Niveau de gravité", gravityInput),
            0, 1
            );

        grid->addLayout(
            createField("Date et heure", dateInput),
            1, 0
            );

        grid->addLayout(
            createField("Nombre de victimes", victimsInput),
            1, 1
            );

        auto *addressField = createField("Adresse", addressInput);
        addressField->addWidget(addressError);
        grid->addLayout(addressField, 2, 0, 1, 2);

        grid->addLayout(
            createField("Description", descriptionInput),
            3, 0, 1, 2
            );

        grid->addLayout(
            createField("Statut", statusInput),
            4, 0, 1, 2
            );

        form->addLayout(grid);
        auto *codeField = createField("Code unique (obligatoire)", codeInput);
        codeField->addWidget(codeError);
        grid->addLayout(codeField, 5, 0);
        grid->addLayout(createField("Agents à envoyer", dispatchCountInput), 5, 1);

        auto *formButtons = new QGridLayout;

        auto *addButton =
            createButton("＋ Ajouter", "primary");

        auto *editButton =
            createButton("✎ Modifier");

        auto *archiveButton =
            createButton("▣ Archiver", "archive");

        auto *deleteButton =
            createButton("✕ Supprimer", "danger");

        for (
            QPushButton *button :
            {addButton, editButton, archiveButton, deleteButton}
            ) {
            button->setFixedHeight(36);
            button->setMinimumWidth(0);
            button->setMaximumWidth(16777215);
            button->setSizePolicy(
                QSizePolicy::Expanding,
                QSizePolicy::Fixed
                );
        }

        formButtons->setHorizontalSpacing(8);
        formButtons->setVerticalSpacing(6);
        formButtons->setColumnStretch(0, 1);
        formButtons->setColumnStretch(1, 1);

        formButtons->addWidget(addButton, 0, 0);
        formButtons->addWidget(editButton, 0, 1);
        formButtons->addWidget(archiveButton, 1, 0);
        formButtons->addWidget(deleteButton, 1, 1);

        auto *serialButton = createButton("Connecter Arduino");
        arduinoTestStatus = new QLabel("Arduino : non connecté", formCard);
        arduinoTestStatus->setWordWrap(true);
        form->addWidget(serialButton);
        form->addWidget(arduinoTestStatus);
        auto *lcdStatus = new QLabel(formCard);
        lcdStatus->setWordWrap(true);
        lcdStatus->hide();
        form->addWidget(lcdStatus);
        dispatchArduino.afficherDans(lcdStatus);
        form->addStretch();
        form->addLayout(formButtons);
        connect(serialButton, &QPushButton::clicked, this, [this, serialButton] {
            if (arduino.getserial()->isOpen())
                fermerPortArduino(serialButton);
            else
                connecterArduino(serialButton);
        });
        connect(arduino.getserial(), &QSerialPort::readyRead, this, [this] {
            lireArduino();
        });
        connect(arduino.getserial(), &QSerialPort::errorOccurred, this,
                [this, serialButton](QSerialPort::SerialPortError erreur) {
            if ((erreur != QSerialPort::ResourceError && erreur != QSerialPort::WriteError)
                || !arduino.getserial()->isOpen())
                return;
            const QString detail = arduino.getserial()->errorString();
            fermerPortArduino(serialButton);
            arduinoTestStatus->setText("Arduino : liaison interrompue. " + detail);
        });

        auto *listCard = createCard();
        columns->addWidget(listCard, 57);

        auto *list = new QVBoxLayout(listCard);
        list->setContentsMargins(12, 10, 12, 10);
        list->setSpacing(7);

        auto *listTitleRow = new QHBoxLayout;

        listTitleRow->addWidget(
            new AnimatedTitle("Liste des incidents")
            );
        listTitleRow->addStretch();

        countLabel = new QLabel;
        countLabel->setObjectName("count");

        auto *archivesButton = createButton("Archives");
        connect(archivesButton, &QPushButton::clicked,
                this, [this] { showArchives(); });
        listTitleRow->addWidget(archivesButton);
        listTitleRow->addWidget(countLabel);
        list->addLayout(listTitleRow);

        searchInput = new QLineEdit;
        searchInput->setPlaceholderText(
            "⌕ Rechercher par code, type ou adresse..."
            );

        gravityFilter = new QComboBox;
        gravityFilter->addItems({
            "Toutes gravités",
            "Faible",
            "Moyenne",
            "Élevée",
            "Critique"
        });

        auto *searchRow = new QHBoxLayout;
        searchRow->setSpacing(6);
        searchRow->addWidget(searchInput, 2);
        searchRow->addWidget(gravityFilter, 1);

        list->addLayout(searchRow);

        sortInput = new QComboBox;
        sortInput->addItems({
            "Date : récente d'abord",
            "Date : ancienne d'abord",
            "Gravité : élevée d'abord",
            "Gravité : faible d'abord"
        });

        auto *sortRow = new QHBoxLayout;
        sortRow->addWidget(new QLabel("Trier par :"));
        sortRow->addWidget(sortInput);
        sortRow->addStretch();

        list->addLayout(sortRow);

        table = new QTableWidget(0, 7);
        table->setHorizontalHeaderLabels({
            "ID",
            "TYPE",
            "ADRESSE",
            "GRAVITÉ",
            "STATUT",
            "CODE",
            "ACTION"
        });

        table->horizontalHeader()->setSectionResizeMode(
            QHeaderView::Stretch
            );

        table->horizontalHeader()->setSectionResizeMode(
            0,
            QHeaderView::ResizeToContents
            );

        table->horizontalHeader()->setSectionResizeMode(
            6,
            QHeaderView::ResizeToContents
            );

        table->setColumnHidden(0, true); // ID technique conservé pour les opérations CRUD.
        table->verticalHeader()->hide();
        table->setEditTriggers(
            QAbstractItemView::NoEditTriggers
            );
        table->setSelectionBehavior(
            QAbstractItemView::SelectRows
            );
        table->setSelectionMode(
            QAbstractItemView::SingleSelection
            );
        table->setAlternatingRowColors(true);
        table->setMinimumHeight(160);

        list->addWidget(table, 1);

        auto *priorityCard = new QFrame;
        priorityCard->setObjectName("priorityCard");

        auto *priorityLayout =
            new QHBoxLayout(priorityCard);

        priorityLayout->setContentsMargins(10, 8, 10, 8);

        auto *warning = new QLabel("⚠");
        warning->setStyleSheet(
            "color:#c1121f;"
            "font-size:27px;"
            "font-weight:800;"
            );

        auto *priorityTexts = new QVBoxLayout;
        priorityTexts->setSpacing(4);

        auto *priorityTitle =
            new QLabel("Alerte de priorité");

        priorityTitle->setObjectName("alertTitle");

        alertText = new QLabel;
        alertText->setWordWrap(true);
        alertText->setStyleSheet("font-size:11px;");

        priorityTexts->addWidget(priorityTitle);
        priorityTexts->addWidget(alertText);

        urgentListLayout = new QVBoxLayout;
        urgentListLayout->setContentsMargins(0, 0, 0, 0);
        urgentListLayout->setSpacing(3);

        priorityTexts->addLayout(urgentListLayout);

        alertButton = createButton(
            "Voir la première ›",
            "primary"
            );

        priorityLayout->addWidget(warning);
        priorityLayout->addLayout(priorityTexts, 1);
        priorityLayout->addWidget(alertButton);

        list->addWidget(priorityCard);

        connect(
            addButton, &QPushButton::clicked,
            this, [this] { addIncident(); }
            );

        connect(
            editButton, &QPushButton::clicked,
            this, [this] { editIncident(); }
            );

        connect(
            archiveButton, &QPushButton::clicked,
            this, [this] { archiveIncident(); }
            );

        connect(
            deleteButton, &QPushButton::clicked,
            this, [this] { deleteIncident(); }
            );

        connect(
            statisticsButton, &QPushButton::clicked,
            this, [this] { showStatistics(); }
            );

        connect(
            pdfButton, &QPushButton::clicked,
            this, [this] { exportIncidentsPdf(); }
            );

        connect(
            alertButton, &QPushButton::clicked,
            this, [this] { showUrgentIncident(); }
            );

        connect(
            searchInput, &QLineEdit::textChanged,
            this, [this] { refreshTable(); }
            );

        connect(
            gravityFilter,
            qOverload<int>(
                &QComboBox::currentIndexChanged
                ),
            this,
            [this] { refreshTable(); }
            );

        connect(
            sortInput,
            qOverload<int>(
                &QComboBox::currentIndexChanged
                ),
            this,
            [this] { refreshTable(); }
            );

        connect(
            table,
            &QTableWidget::cellClicked,
            this,
            [this](int row, int) {
                selectTableRow(row);
            }
            );

        brightnessOverlay =
            new BrightnessOverlay(root);

        connect(
            brightnessSlider,
            &QSlider::valueChanged,
            this,
            [this](int value) {
                brightness = value;
                brightnessOverlay->setBrightness(value);

                brightnessLabel->setText(
                    QString("☀ Luminosité : %1 %")
                        .arg(value)
                    );
            }
            );
    }

    Incident *selectedIncident()
    {
        for (Incident &incident : incidents) {
            if (
                incident.getId() == selectedId &&
                !incident.getArchived()
                ) {
                return &incident;
            }
        }

        return nullptr;
    }

    void clearForm()
    {
        selectedId.clear();
        addressError->hide();
        codeError->hide();
        table->clearSelection();

        typeInput->setCurrentIndex(0);
        gravityInput->setCurrentIndex(0);
        dateInput->setDateTime(
            QDateTime::currentDateTime()
            );

        victimsInput->setValue(0);
        dispatchCountInput->setValue(0);
        addressInput->clear();
        codeInput->clear();
        descriptionInput->clear();
        statusInput->setCurrentIndex(0);
    }

    void fillForm(const Incident &incident)
    {
        selectedId = incident.getId();

        if (typeInput->findText(incident.getType()) < 0)
            typeInput->addItem(incident.getType());

        typeInput->setCurrentText(incident.getType());
        gravityInput->setCurrentText(incident.getGravity());
        dateInput->setDateTime(incident.getDate());
        victimsInput->setValue(incident.getVictims());
        dispatchCountInput->setValue(0);
        addressInput->setText(incident.getAddress());
        codeInput->setText(incident.getCode());

        descriptionInput->setPlainText(
            incident.getDescription()
            );

        statusInput->setCurrentText(incident.getStatus());
    }

    void selectTableRow(int row)
    {
        const auto *item = table->item(row, 0);

        if (!item)
            return;

        selectedId = item->data(Qt::UserRole).toString();

        if (Incident *incident = selectedIncident())
            fillForm(*incident);
    }

    bool validateForm()
    {
        addressError->hide();
        codeError->hide();
        const QString adresse = addressInput->text().trimmed();
        const QString code = codeInput->text().trimmed();
        bool valid = true;
        if (!Incident::adresseValide(adresse)) {
            addressError->setText("Saisissez au moins 3 lettres et 150 octets maximum.");
            addressError->show();
            valid = false;
        }
        if (code.isEmpty() || !codeInput->hasAcceptableInput()) {
            codeError->setText("Veuillez saisir un code unique au format INC-2026-001.");
            codeError->show();
            valid = false;
        } else {
            for (const Incident &existing : incidents) {
                if (existing.getCode() == code && existing.getId() != selectedId) {
                    codeError->setText("Ce code est déjà utilisé. Saisissez un autre code unique.");
                    codeError->show();
                    valid = false;
                    break;
                }
            }
        }
        if (!valid) return false;

        const QString description =
            descriptionInput->toPlainText().trimmed();

        if (description.toUtf8().size() > 500) {
            QMessageBox::warning(
                this,
                "Description trop longue",
                "La description dépasse 500 octets. "
                "Veuillez la raccourcir."
                );

            descriptionInput->setFocus();
            return false;
        }

        if (
            typeInput->currentText().toUtf8().size() > 40 ||
            !dateInput->dateTime().isValid()
            ) {
            QMessageBox::warning(
                this,
                "Données invalides",
                "Vérifiez le type et la date de l'incident."
                );

            return false;
        }

        return true;
    }

    void showDatabaseError(
        const QString &action,
        const QString &detail
        )
    {
        if (detail.contains("code", Qt::CaseInsensitive) &&
            detail.contains("déjà", Qt::CaseInsensitive)) {
            codeError->setText(detail);
            codeError->show();
            codeInput->setFocus();
            return;
        }
        QMessageBox::critical(
            this,
            "Erreur Oracle",
            action + "\n\n" + detail +
                "\n\nL'opération n'a pas été confirmée. "
                "Le formulaire est conservé."
            );
    }

    bool loadIncidents()
    {
        QString erreur;

        if (!Incident::afficher(incidents, erreur)) {
            showDatabaseError("Chargement impossible", erreur);
            return false;
        }

        return true;
    }

    bool reloadAfterWrite(const QString &operation)
    {
        QString erreur;
        std::vector<Incident> loaded;

        if (!Incident::afficher(loaded, erreur)) {
            QMessageBox::warning(
                this,
                "Opération enregistrée",
                operation +
                    " a réussi dans Oracle, mais la liste n'a pas pu "
                    "être actualisée.\n\n" + erreur
                );

            return false;
        }

        incidents = std::move(loaded);
        clearForm();
        refreshTable();
        return true;
    }

protected:
    void showEvent(QShowEvent *event) override
    {
        QMainWindow::showEvent(event);

        if (loadIncidents()) {
            clearForm();
            refreshTable();
        }
    }

private:
    void copyFormToIncident(Incident &incident)
    {
        incident.setType(typeInput->currentText());
        incident.setGravity(gravityInput->currentText());
        incident.setDate(dateInput->dateTime());
        incident.setVictims(victimsInput->value());
        incident.setAddress(addressInput->text().trimmed());
        incident.setCode(codeInput->text().trimmed());

        incident.setDescription(descriptionInput->toPlainText().trimmed());

        incident.setStatus(statusInput->currentText());
    }

    void recevoirAlerteArduino(SourceAlerte source)
    {
        if (sourceAlerte != SourceAlerte::Aucune)
            return;

        sourceAlerte = source;
        statusInput->setCurrentText("Signalé");
        arduinoTestStatus->setText(
            "Alerte Arduino reçue : complétez l’adresse et le code, puis cliquez sur Ajouter.");
        addressInput->setFocus();
    }

    void connecterArduino(QPushButton *bouton)
    {
        const QStringList ports = Arduino::ports_disponibles();

        if (ports.isEmpty()) {
            arduinoTestStatus->setText("Aucun port série détecté. Branchez la carte en USB.");
            return;
        }

        bool ok = false;
        const QString nom = QInputDialog::getItem(
            this, "Connexion Arduino", "Port de la carte Arduino :", ports, 0, false, &ok);
        if (!ok)
            return;

        if (!arduino.connect_arduino(nom)) {
            arduinoTestStatus->setText("Connexion impossible : " + arduino.getserial()->errorString());
            return;
        }

        bouton->setText("Déconnecter Arduino");
        arduinoTestStatus->setText("Arduino connecté sur " + nom + " (9600 bauds).");
        dispatchArduino.portOuvert();
    }

    void fermerPortArduino(QPushButton *bouton)
    {
        arduino.close_arduino();
        dispatchArduino.portFerme();
        if (sourceAlerte == SourceAlerte::Arduino)
            sourceAlerte = SourceAlerte::Aucune;
        bouton->setText("Connecter Arduino");
        arduinoTestStatus->setText("Arduino : non connecté.");
    }

    void lireArduino()
    {
        for (const QByteArray &message : arduino.read_from_arduino()) {
            if (dispatchArduino.traiterReponse(message))
                continue;
            if (message != "ALERTE_INCIDENT")
                continue;
            if (sourceAlerte == SourceAlerte::Arduino) {
                arduinoTestStatus->setText("Alerte Arduino en attente. Complétez le formulaire.");
            } else {
                sourceAlerte = SourceAlerte::Aucune;
                recevoirAlerteArduino(SourceAlerte::Arduino);
            }
        }
    }

    void notifyUrgentIncident(const Incident &incident)
    {
        if (!isUrgentActive(incident) || !QSystemTrayIcon::isSystemTrayAvailable()
            || !QSystemTrayIcon::supportsMessages())
            return;

        if (!priorityTray) {
            const QIcon icon = style()->standardIcon(QStyle::SP_MessageBoxWarning);
            priorityTray = new QSystemTrayIcon(icon, this);
            priorityTray->setToolTip("Smart Fire Station");
            priorityTray->show();
        }

        priorityTray->showMessage(
            "Smart Fire Station — Incident urgent",
            QString("%1 — %2 — %3 victime(s) • %4")
                .arg(incident.getType()).arg(incident.getAddress())
                .arg(incident.getVictims()).arg(incident.getCode()),
            QSystemTrayIcon::Warning, 10000);
    }

    void addIncident()
    {
        if (!validateForm())
            return;

        const int dispatchCount = dispatchCountInput->value();
        if (arduino.getserial()->isOpen() && sourceAlerte == SourceAlerte::Aucune
            && dispatchCount == 0) {
            QMessageBox::information(this, "Agents à envoyer", "Saisissez le nombre d’agents à envoyer.");
            dispatchCountInput->setFocus();
            return;
        }

        Incident incident;

        // Identifiant de 15 caractères.
        incident.setId("INC-" + QString::fromLatin1(
                                   QUuid::createUuid()
                                       .toRfc4122()
                                       .toHex()
                                       .left(11)
                                   ).toUpper());

        copyFormToIncident(incident);

        QString erreur;

        if (!incident.ajouter(erreur)) {
            if (sourceAlerte == SourceAlerte::Arduino) {
                arduino.write_to_arduino("INCIDENT_ERREUR");
                sourceAlerte = SourceAlerte::Aucune;
                arduinoTestStatus->setText("Échec de l’ajout. Corrigez puis relancez l’alerte.");
            }
            showDatabaseError("Ajout impossible", erreur);
            return;
        }

        const SourceAlerte source = sourceAlerte;
        sourceAlerte = SourceAlerte::Aucune;
        if (source == SourceAlerte::Arduino) {
            const bool envoiEnFile = arduino.write_to_arduino("INCIDENT_OK");
            arduinoTestStatus->setText(envoiEnFile
                ? "Oracle : incident enregistré. Confirmation mise en file d’envoi série."
                : "Oracle : incident enregistré, mais confirmation Arduino indisponible.");
        }
        dispatchArduino.envoyer(incident.getAddress(), dispatchCount);
        notifyUrgentIncident(incident);
        reloadAfterWrite("L'ajout");
    }

    void editIncident()
    {
        Incident *incident = selectedIncident();

        if (!incident) {
            QMessageBox::information(
                this,
                "Modifier",
                "Sélectionnez un incident dans le tableau."
                );

            return;
        }

        if (!validateForm())
            return;

        const bool wasUrgent = isUrgentActive(*incident);
        Incident updated = *incident;
        copyFormToIncident(updated);

        QString erreur;

        if (!updated.modifier(erreur)) {
            showDatabaseError("Modification impossible", erreur);
            return;
        }

        if (!wasUrgent)
            notifyUrgentIncident(updated);
        reloadAfterWrite("La modification");
    }

    static QString cheminHistoriqueArchives()
    {
        return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
            .filePath("historique_archivage.txt");
    }

    void noterArchivage(QWidget *parent, const QString &action, const QString &id,
                         const QString &code, const QString &statutAvant,
                         const QString &statutApres)
    {
        const QString chemin = cheminHistoriqueArchives();
        QFile fichier(chemin);
        auto nettoyer = [](QString valeur) {
            return valeur.replace('\r', ' ').replace('\n', ' ').replace('\t', ' ');
        };

        const QByteArray ligne = QString("%1 | %2 | Incident : %3 | Code : %4 | %5 → %6\n")
            .arg(QDateTime::currentDateTime().toString(Qt::ISODate), action,
                 nettoyer(id), nettoyer(code), nettoyer(statutAvant), nettoyer(statutApres))
            .toUtf8();

        if (!QDir().mkpath(QFileInfo(chemin).absolutePath())
            || !fichier.open(QIODevice::WriteOnly | QIODevice::Append)
            || fichier.write(ligne) != ligne.size()
            || !fichier.flush()) {
            QMessageBox::warning(parent, "Historique d’archivage",
                "Le statut a été mis à jour dans Oracle, mais le journal n’a pas pu être écrit :\n"
                + QDir::toNativeSeparators(chemin));
        }
    }

    void afficherHistoriqueArchives(QWidget *parent)
    {
        const QString chemin = cheminHistoriqueArchives();
        QFile fichier(chemin);
        QString contenu = "Aucune opération enregistrée dans ce fichier.";
        if (fichier.exists()) {
            if (!fichier.open(QIODevice::ReadOnly)) {
                QMessageBox::warning(parent, "Historique d’archivage", fichier.errorString());
                return;
            }
            const QByteArray octets = fichier.readAll();
            if (fichier.error() != QFileDevice::NoError) {
                QMessageBox::warning(parent, "Historique d’archivage", fichier.errorString());
                return;
            }
            contenu = QString::fromUtf8(octets);
        }

        QDialog journal(parent);
        journal.setWindowTitle("Historique d’archivage");
        journal.resize(780, 350);
        auto *layout = new QVBoxLayout(&journal);
        auto *emplacement = new QLabel(QDir::toNativeSeparators(chemin), &journal);
        emplacement->setTextFormat(Qt::PlainText);
        emplacement->setTextInteractionFlags(Qt::TextSelectableByMouse);
        emplacement->setWordWrap(true);
        layout->addWidget(emplacement);
        auto *texte = new QPlainTextEdit(&journal);
        texte->setReadOnly(true);
        texte->setPlainText(contenu);
        layout->addWidget(texte);
        auto *fermer = new QPushButton("Fermer", &journal);
        layout->addWidget(fermer);
        connect(fermer, &QPushButton::clicked, &journal, &QDialog::accept);
        journal.exec();
    }

    void exporterArchivesCsv(QWidget *parent)
    {
        if (!loadIncidents())
            return;

        // Le BOM UTF-8 conserve les accents lors de l'ouverture dans Excel.
        QByteArray csv("\xEF\xBB\xBF");
        auto ajouterLigne = [&csv](QStringList champs) {
            for (QString &champ : champs) {
                const QString debut = champ.trimmed();
                if (!debut.isEmpty() && QString("=+-@").contains(debut.front()))
                    champ.prepend("'");
                champ.replace("\"", "\"\"");
                champ = "\"" + champ + "\"";
            }
            csv += champs.join(';').toUtf8() + "\r\n";
        };
        ajouterLigne({"ID", "Code", "Type", "Date et heure de l'incident", "Adresse",
                      "Gravité", "Victimes déclarées", "Description", "Statut"});
        int nombre = 0;
        for (const Incident &incident : incidents) {
            if (!incident.getArchived())
                continue;
            ajouterLigne({incident.getId(), incident.getCode(), incident.getType(),
                         incident.getDate().toString("dd/MM/yyyy HH:mm:ss"),
                         incident.getAddress(), incident.getGravity(),
                         QString::number(incident.getVictims()), incident.getDescription(),
                         incident.getStatus()});
            ++nombre;
        }
        if (!nombre) {
            QMessageBox::information(parent, "Archives", "Aucun incident archivé à exporter.");
            return;
        }

        QString chemin = QFileDialog::getSaveFileName(
            parent, "Exporter les incidents archivés",
            QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
                .filePath("incidents_archives.csv"), "CSV (*.csv)");
        if (chemin.isEmpty())
            return;
        if (!chemin.endsWith(".csv", Qt::CaseInsensitive))
            chemin += ".csv";

        QSaveFile fichier(chemin);
        if (!fichier.open(QIODevice::WriteOnly) || fichier.write(csv) != csv.size() || !fichier.commit()) {
            QMessageBox::warning(parent, "Export impossible", fichier.errorString());
            return;
        }
        QMessageBox::information(parent, "Archives exportées",
                                 "Fichier enregistré :\n" + QDir::toNativeSeparators(chemin));
    }

    void showArchives()
    {
        if (!loadIncidents())
            return;

        QDialog dialog(this);
        dialog.setWindowTitle("Archives des incidents");
        dialog.resize(760, 420);

        auto *layout = new QVBoxLayout(&dialog);
        auto *empty = new QLabel("Aucun incident archivé.", &dialog);
        auto *archives = new QTableWidget(0, 6, &dialog);
        archives->setHorizontalHeaderLabels(
            {"Code", "Type", "Adresse", "Gravité", "Victimes", "Action"});
        archives->setEditTriggers(QAbstractItemView::NoEditTriggers);
        archives->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        archives->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
        layout->addWidget(empty);
        layout->addWidget(archives);

        for (const Incident &incident : incidents) {
            if (!incident.getArchived())
                continue;

            const int row = archives->rowCount();
            archives->insertRow(row);
            archives->setItem(row, 0, new QTableWidgetItem(incident.getCode()));
            archives->setItem(row, 1, new QTableWidgetItem(incident.getType()));
            archives->setItem(row, 2, new QTableWidgetItem(incident.getAddress()));
            archives->setItem(row, 3, new QTableWidgetItem(incident.getGravity()));
            archives->setItem(row, 4, new QTableWidgetItem(QString::number(incident.getVictims())));

            auto *restore = new QPushButton("Restaurer", archives);
            archives->setCellWidget(row, 5, restore);
            connect(restore, &QPushButton::clicked, &dialog,
                    [this, &dialog, archives, empty, restore, id = incident.getId(),
                     code = incident.getCode()] {
                bool ok = false;
                const QString statut = QInputDialog::getItem(
                    &dialog, "Restaurer l’incident", "Statut après restauration :",
                    QStringList{"Signalé", "En cours", "Terminé"}, 0, false, &ok);
                if (!ok)
                    return;

                QString erreur;
                if (!Incident::restaurer(id, statut, erreur)) {
                    QMessageBox::warning(&dialog, "Restauration impossible", erreur);
                    return;
                }

                noterArchivage(&dialog, "RESTAURATION", id, code, "Archivé", statut);

                for (int i = 0; i < archives->rowCount(); ++i) {
                    if (archives->cellWidget(i, 5) == restore) {
                        archives->removeRow(i);
                        break;
                    }
                }
                empty->setVisible(archives->rowCount() == 0);
                reloadAfterWrite("La restauration");
            });
        }

        empty->setVisible(archives->rowCount() == 0);
        auto *exportCsv = new QPushButton("Exporter les incidents archivés (CSV)", &dialog);
        layout->addWidget(exportCsv);
        connect(exportCsv, &QPushButton::clicked, &dialog,
                [this, &dialog] { exporterArchivesCsv(&dialog); });
        auto *historique = new QPushButton("Historique d’archivage", &dialog);
        layout->addWidget(historique);
        connect(historique, &QPushButton::clicked, &dialog,
                [this, &dialog] { afficherHistoriqueArchives(&dialog); });
        auto *close = new QPushButton("Fermer", &dialog);
        layout->addWidget(close);
        connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
        dialog.exec();
    }

    void archiveIncident()
    {
        Incident *incident = selectedIncident();

        if (!incident) {
            QMessageBox::information(
                this,
                "Archiver",
                "Sélectionnez un incident dans le tableau."
                );

            return;
        }

        const auto answer = QMessageBox::question(
            this,
            "Confirmer l'archivage",
            QString("Archiver %1 ?")
                .arg(incidentNumber(incident->getId())),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No
            );

        if (answer != QMessageBox::Yes)
            return;

        QString erreur;

        if (!Incident::archiver(incident->getId(), erreur)) {
            showDatabaseError("Archivage impossible", erreur);
            return;
        }

        noterArchivage(this, "ARCHIVAGE", incident->getId(), incident->getCode(),
                       incident->getStatus(), "Archivé");
        reloadAfterWrite("L'archivage");
    }

    void deleteIncident()
    {
        Incident *incident = selectedIncident();

        if (!incident) {
            QMessageBox::information(
                this,
                "Supprimer",
                "Sélectionnez un incident dans le tableau."
                );

            return;
        }

        const QString id = incident->getId();

        const auto answer = QMessageBox::warning(
            this,
            "Confirmer la suppression",
            QString(
                "Supprimer définitivement %1 ?\n"
                "Ses associations aux agents et véhicules "
                "seront aussi supprimées."
                ).arg(incidentNumber(id)),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No
            );

        if (answer != QMessageBox::Yes)
            return;

        QString erreur;

        if (!Incident::supprimer(id, erreur)) {
            showDatabaseError("Suppression impossible", erreur);
            return;
        }

        reloadAfterWrite("La suppression");
    }

    std::vector<const Incident *> filteredIncidents() const
    {
        std::vector<const Incident *> visible;

        const QString search =
            searchInput->text().trimmed();

        for (const Incident &incident : incidents) {
            if (incident.getArchived())
                continue;

            if (
                gravityFilter->currentIndex() > 0 &&
                incident.getGravity() != gravityFilter->currentText()
                ) {
                continue;
            }

            if (
                !search.isEmpty() &&
                !incident.getCode().contains(search, Qt::CaseInsensitive) &&
                !incident.getType().contains(
                    search, Qt::CaseInsensitive
                    ) &&
                !incident.getAddress().contains(
                    search, Qt::CaseInsensitive
                    ) &&
                !incidentNumber(incident.getId()).contains(
                    search, Qt::CaseInsensitive
                    )
                ) {
                continue;
            }

            visible.push_back(&incident);
        }

        const int sorting =
            sortInput->currentIndex();

        std::stable_sort(
            visible.begin(),
            visible.end(),
            [sorting](
                const Incident *a,
                const Incident *b
                ) {
                if (sorting == 1)
                    return a->getDate() < b->getDate();

                if (sorting == 2) {
                    return gravityRank(a->getGravity())
                    > gravityRank(b->getGravity());
                }

                if (sorting == 3) {
                    return gravityRank(a->getGravity())
                    < gravityRank(b->getGravity());
                }

                return a->getDate() > b->getDate();
            }
            );

        return visible;
    }

    void displayIncident(const QString &id)
    {
        selectedId = id;

        if (Incident *entry = selectedIncident())
            fillForm(*entry);

        for (
            int row = 0;
            row < table->rowCount();
            ++row
            ) {
            const auto *item = table->item(row, 0);

            if (
                item &&
                item->data(Qt::UserRole).toString() == id
                ) {
                table->selectRow(row);
                table->scrollToItem(item);
                break;
            }
        }
    }

    void refreshTable()
    {
        const auto visible = filteredIncidents();

        table->setRowCount(
            static_cast<int>(visible.size())
            );

        for (
            int row = 0;
            row < static_cast<int>(visible.size());
            ++row
            ) {
            const Incident &incident =
                *visible[static_cast<std::size_t>(row)];

            const QStringList values = {
                incidentNumber(incident.getId()),
                incident.getType(),
                incident.getAddress(),
                incident.getGravity(),
                incident.getStatus(),
                incident.getCode()
            };

            for (int column = 0; column < 6; ++column) {
                auto *item =
                    new QTableWidgetItem(values.at(column));

                item->setData(
                    Qt::UserRole,
                    incident.getId()
                    );

                table->setItem(row, column, item);

                if (column == 3) {
                    QColor background("#ffe9c3");
                    QColor foreground("#42383c");

                    if (incident.getGravity() == "Critique") {
                        background = QColor("#ffd8dc");
                        foreground = QColor("#9d1020");
                    } else if (
                        incident.getGravity() == "Élevée"
                        ) {
                        background = QColor("#ffe1e4");
                    } else if (
                        incident.getGravity() == "Faible"
                        ) {
                        background = QColor("#d7f4df");
                        foreground = QColor("#176d37");

                        QFont font = item->font();
                        font.setBold(true);
                        item->setFont(font);
                    }

                    item->setBackground(
                        QBrush(background)
                        );
                    item->setForeground(
                        QBrush(foreground)
                        );
                }
            }

            auto *actions = new QWidget;
            auto *layout = new QHBoxLayout(actions);

            layout->setContentsMargins(2, 2, 2, 2);
            layout->setSpacing(3);

            auto *viewButton =
                new QPushButton("Voir");

            auto *editButton =
                new QPushButton("Modifier");

            auto *archiveButton =
                new QPushButton("Archiver");

            auto *deleteButton =
                new QPushButton("Supprimer");

            viewButton->setObjectName("tableAction");
            editButton->setObjectName("tableAction");
            archiveButton->setObjectName("tableAction");
            deleteButton->setObjectName("tableDelete");

            layout->addWidget(viewButton);
            layout->addWidget(editButton);
            layout->addWidget(archiveButton);
            layout->addWidget(deleteButton);

            table->setCellWidget(row, 6, actions);
            table->setRowHeight(row, 36);

            const QString id = incident.getId();

            connect(
                viewButton,
                &QPushButton::clicked,
                this,
                [this, id] {
                    displayIncident(id);
                }
                );

            connect(
                editButton,
                &QPushButton::clicked,
                this,
                [this, id] {
                    displayIncident(id);
                    addressInput->setFocus();
                }
                );

            connect(
                archiveButton,
                &QPushButton::clicked,
                this,
                [this, id] {
                    selectedId = id;
                    archiveIncident();
                }
                );

            connect(
                deleteButton,
                &QPushButton::clicked,
                this,
                [this, id] {
                    selectedId = id;
                    deleteIncident();
                }
                );
        }

        countLabel->setText(
            QString("%1 incident(s)")
                .arg(static_cast<int>(visible.size()))
            );

        std::vector<const Incident *> urgent;

        for (const Incident &incident : incidents) {
            if (
                isUrgentActive(incident)
                ) {
                urgent.push_back(&incident);
            }
        }

        while (
            QLayoutItem *item =
            urgentListLayout->takeAt(0)
            ) {
            if (item->widget())
                item->widget()->deleteLater();

            delete item;
        }

        for (const Incident *incident : urgent) {
            auto *rowWidget = new QWidget;
            auto *layout =
                new QHBoxLayout(rowWidget);

            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(5);

            auto *details = new QLabel(
                QString(
                    "%1 — %2 — %3 — %4 victime(s)"
                    )
                    .arg(incidentNumber(incident->getId()))
                    .arg(incident->getType())
                    .arg(incident->getAddress())
                    .arg(incident->getVictims())
                );

            details->setWordWrap(true);
            details->setStyleSheet("font-size:11px;");

            auto *button = new QPushButton("Voir");
            button->setObjectName("tableAction");

            layout->addWidget(details, 1);
            layout->addWidget(button);

            urgentListLayout->addWidget(rowWidget);

            const QString id = incident->getId();

            connect(
                button,
                &QPushButton::clicked,
                this,
                [this, id] {
                    displayIncident(id);
                }
                );
        }

        const int count =
            static_cast<int>(urgent.size());

        alertText->setText(
            count > 0
                ? QString(
                      "%1 incident(s) urgent(s) nécessitent "
                      "une intervention immédiate."
                      ).arg(count)
                : "Aucun incident urgent en attente."
            );

        alertButton->setEnabled(count > 0);
        alertButton->setVisible(count > 1);
    }

    void showUrgentIncident()
    {
        for (const Incident &incident : incidents) {
            if (
                incident.getArchived() ||
                incident.getStatus() == "Terminé" ||
                calculatePriority(incident) != "Urgente"
                ) {
                continue;
            }

            displayIncident(incident.getId());
            return;
        }
    }

    void showStatistics()
    {
        int total = 0;
        int critical = 0;
        int low = 0;
        int active = 0;
        int finished = 0;

        QMap<QString, int> byType;
        QMap<QString, int> byGravity;
        QMap<QString, int> byStatus;
        QMap<QString, int> byZone;

        for (const Incident &incident : incidents) {
            if (incident.getArchived())
                continue;

            ++total;
            ++byType[incident.getType()];
            ++byGravity[incident.getGravity()];
            ++byStatus[incident.getStatus()];
            ++byZone[incident.getAddress()];

            if (incident.getGravity() == "Critique")
                ++critical;

            if (incident.getGravity() == "Faible")
                ++low;

            if (incident.getStatus() == "En cours")
                ++active;

            if (incident.getStatus() == "Terminé")
                ++finished;
        }

        if (!byGravity.contains("Faible"))
            byGravity.insert("Faible", 0);

        QDialog dialog(this);

        dialog.setWindowTitle(
            "Statistiques — Gestion des incidents"
            );

        dialog.setStyleSheet(applicationStyle());

        dialog.setWindowFlags(
            Qt::Dialog | Qt::FramelessWindowHint
            );

        dialog.setMinimumSize(0, 0);

        dialog.setGeometry(
            QRect(
                mapToGlobal(QPoint(0, 0)),
                size()
                )
            );

        auto *root = new QHBoxLayout(&dialog);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);

        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);

        auto *statisticsPage = new QWidget;
        statisticsPage->setObjectName("content");

        auto *page =
            new QVBoxLayout(statisticsPage);

        page->setContentsMargins(16, 12, 16, 12);
        page->setSpacing(10);

        scroll->setWidget(statisticsPage);
        root->addWidget(scroll, 1);

        auto *heading = new QLabel(
            "Statistiques — Gestion des incidents"
            );
        heading->setObjectName("statisticsTitle");
        heading->setWordWrap(true);

        page->addWidget(heading);

        auto *buttons = new QHBoxLayout;

        auto *backButton =
            createButton("Retour à la liste");

        auto *exportButton =
            createButton("Exporter en PDF");

        buttons->addStretch();
        buttons->addWidget(backButton);
        buttons->addWidget(exportButton);

        page->addLayout(buttons);

        auto createCounter = [](
                                 int value,
                                 const QString &text,
                                 const QString &color
                                 ) {
            auto *card = new QFrame;
            card->setObjectName("card");
            card->setMinimumHeight(75);

            auto *layout = new QVBoxLayout(card);
            layout->setContentsMargins(12, 9, 12, 9);

            auto *number =
                new QLabel(QString::number(value));

            number->setStyleSheet(
                QString(
                    "font-size:26px;"
                    "font-weight:800;"
                    "color:%1;"
                    ).arg(color)
                );

            auto *label = new QLabel(text);
            label->setWordWrap(true);
            label->setObjectName("subheading");

            layout->addWidget(number);
            layout->addWidget(label);

            return card;
        };

        auto *counters = new QHBoxLayout;
        counters->setSpacing(8);

        counters->addWidget(
            createCounter(
                total,
                "Total des incidents",
                "#5b1722"
                )
            );

        counters->addWidget(
            createCounter(
                critical,
                "Critiques",
                "#c1121f"
                )
            );

        counters->addWidget(
            createCounter(
                low,
                "Faibles",
                "#2e9d57"
                )
            );

        counters->addWidget(
            createCounter(
                active,
                "En cours",
                "#b51c2a"
                )
            );

        counters->addWidget(
            createCounter(
                finished,
                "Terminés",
                "#74121e"
                )
            );

        page->addLayout(counters);

        auto createChart = [](
                               const QString &title,
                               const QMap<QString, int> &values
                               ) {
            auto *card = new QFrame;
            card->setObjectName("card");

            auto *layout = new QVBoxLayout(card);
            layout->setContentsMargins(14, 12, 14, 12);
            layout->setSpacing(8);

            auto *titleLabel = new QLabel(title);
            titleLabel->setObjectName("chartTitle");

            layout->addWidget(titleLabel);

            int maximum = 1;

            for (int value : values)
                maximum = std::max(maximum, value);

            if (values.isEmpty()) {
                layout->addWidget(
                    new QLabel("Aucun incident.")
                    );
            }

            int delay = 140;

            for (
                auto it = values.cbegin();
                it != values.cend();
                ++it
                ) {
                auto *row = new QHBoxLayout;

                auto *label = new QLabel(
                    QString("%1 (%2)")
                        .arg(it.key())
                        .arg(it.value())
                    );

                label->setMinimumWidth(115);
                label->setWordWrap(true);

                auto *bar = new QProgressBar;
                bar->setRange(0, maximum);
                bar->setValue(0);
                bar->setTextVisible(false);
                bar->setProperty(
                    "finalValue",
                    it.value()
                    );

                if (it.key() == "Faible") {
                    label->setStyleSheet(
                        "color:#176d37;font-weight:700;"
                        );

                    bar->setStyleSheet(
                        "QProgressBar {"
                        "background:#dff3e5;"
                        "border:none;"
                        "border-radius:7px;"
                        "min-height:14px;"
                        "max-height:18px;"
                        "}"
                        "QProgressBar::chunk {"
                        "background:#2e9d57;"
                        "border-radius:7px;"
                        "}"
                        );
                }

                row->addWidget(label);
                row->addWidget(bar, 1);
                layout->addLayout(row);

                const int finalValue = it.value();

                QTimer::singleShot(
                    delay,
                    bar,
                    [bar, finalValue] {
                        auto *animation =
                            new QPropertyAnimation(
                                bar,
                                "value",
                                bar
                                );

                        animation->setDuration(650);
                        animation->setStartValue(0);
                        animation->setEndValue(finalValue);

                        animation->setEasingCurve(
                            QEasingCurve::OutCubic
                            );

                        animation->start(
                            QAbstractAnimation::DeleteWhenStopped
                            );
                    }
                    );

                delay += 90;
            }

            layout->addStretch();
            return card;
        };

        auto *charts = new QGridLayout;
        charts->setHorizontalSpacing(10);
        charts->setVerticalSpacing(10);

        charts->addWidget(
            createChart(
                "Incidents par type",
                byType
                ),
            0, 0
            );

        charts->addWidget(
            createChart(
                "Incidents par gravité",
                byGravity
                ),
            0, 1
            );

        charts->addWidget(
            createChart(
                "Incidents par zone",
                byZone
                ),
            1, 0
            );

        charts->addWidget(
            createChart(
                "Incidents par statut",
                byStatus
                ),
            1, 1
            );

        page->addLayout(charts, 1);

        connect(
            backButton,
            &QPushButton::clicked,
            &dialog,
            &QDialog::accept
            );

        connect(
            exportButton,
            &QPushButton::clicked,
            &dialog,
            [&dialog, statisticsPage] {
                QString path =
                    QFileDialog::getSaveFileName(
                        &dialog,
                        "Exporter les statistiques",
                        "statistiques.pdf",
                        "PDF (*.pdf)"
                        );

                if (path.isEmpty())
                    return;

                if (!path.endsWith(
                        ".pdf",
                        Qt::CaseInsensitive
                        )) {
                    path += ".pdf";
                }

                const auto bars =
                    statisticsPage
                        ->findChildren<QProgressBar *>();

                for (QProgressBar *bar : bars) {
                    const auto animations =
                        bar->findChildren<
                            QPropertyAnimation *
                            >();

                    for (
                        QPropertyAnimation *animation :
                        animations
                        ) {
                        animation->stop();
                    }

                    bar->setValue(
                        bar->property("finalValue").toInt()
                        );
                }

                bool exported = false;

                {
                    QPdfWriter pdf(path);
                    pdf.setResolution(150);

                    pdf.setPageSize(
                        QPageSize(QPageSize::A4)
                        );

                    pdf.setPageOrientation(
                        QPageLayout::Landscape
                        );

                    pdf.setPageMargins(
                        QMarginsF(12, 12, 12, 12)
                        );

                    QPainter painter(&pdf);

                    if (painter.isActive()) {
                        const QPixmap capture =
                            statisticsPage->grab();

                        const QSize target =
                            capture.size().scaled(
                                QSize(
                                    pdf.width(),
                                    pdf.height()
                                    ),
                                Qt::KeepAspectRatio
                                );

                        painter.drawPixmap(
                            QRect(
                                (pdf.width() - target.width()) / 2,
                                (pdf.height() - target.height()) / 2,
                                target.width(),
                                target.height()
                                ),
                            capture
                            );

                        exported = true;
                    }
                }

                if (exported) {
                    QMessageBox::information(
                        &dialog,
                        "Export terminé",
                        "PDF enregistré :\n" + path
                        );
                } else {
                    QMessageBox::warning(
                        &dialog,
                        "Export impossible",
                        "Impossible de créer le PDF."
                        );
                }
            }
            );

        auto *overlay =
            new BrightnessOverlay(&dialog);

        overlay->setBrightness(brightness);

        connect(
            brightnessSlider,
            &QSlider::valueChanged,
            overlay,
            [overlay](int value) {
                overlay->setBrightness(value);
            }
            );

        dialog.exec();
    }

    void exportIncidentsPdf()
    {
        if (!loadIncidents())
            return;

        QDialog choix(this);
        choix.setWindowTitle("Choisir la mission");
        auto *choixLayout = new QVBoxLayout(&choix);
        choixLayout->addWidget(new QLabel("Sélectionnez un incident en cours."));
        auto *liste = new QComboBox;
        std::vector<Incident> missions;
        for (const Incident &incident : incidents) {
            if (incident.getArchived() || incident.getStatus() != "En cours")
                continue;
            missions.push_back(incident);
            const QString code = incident.getCode().isEmpty() ? incident.getId() : incident.getCode();
            liste->addItem(QString("%1 — %2 — %3")
                               .arg(code, incident.getType(), incident.getAddress()));
            if (incident.getId() == selectedId)
                liste->setCurrentIndex(liste->count() - 1);
        }
        if (missions.empty()) {
            delete liste;
            QMessageBox::information(this, "Fiche de mission", "Aucun incident en cours.");
            return;
        }
        choixLayout->addWidget(liste);
        auto *boutons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        boutons->button(QDialogButtonBox::Ok)->setText("Exporter");
        choixLayout->addWidget(boutons);
        connect(boutons, &QDialogButtonBox::accepted, &choix, &QDialog::accept);
        connect(boutons, &QDialogButtonBox::rejected, &choix, &QDialog::reject);
        if (choix.exec() != QDialog::Accepted || liste->currentIndex() < 0)
            return;

        const Incident incident = missions.at(liste->currentIndex());
        QStringList erreurs;
        auto lireAffectations = [&](const QString &sql, const QString &rubrique) {
            QSqlQuery query;
            if (query.prepare(sql)) {
                query.bindValue(":incident", incident.getId());
                if (query.exec()) {
                    QStringList lignes;
                    while (query.next())
                        lignes.append(query.value(0).toString());
                    if (!query.lastError().isValid())
                        return lignes;
                }
            }
            erreurs.append(rubrique);
            return QStringList{"Indisponible : lecture de la base impossible."};
        };

        const QStringList equipe = lireAffectations(
            "SELECT a.prenom || ' ' || a.nom || ' — ' || a.poste "
            "FROM INTERVENTION i JOIN AGENT a ON a.id_agent = i.id_agent "
            "WHERE i.id_incident = :incident ORDER BY a.nom, a.prenom, a.id_agent",
            "Équipe");
        const QStringList vehicules = lireAffectations(
            "SELECT v.type || ' — ' || v.matricule "
            "FROM MOBILISATION m JOIN VEHICULE v ON v.id_vehicule = m.id_vehicule "
            "WHERE m.id_incident = :incident ORDER BY v.matricule",
            "Véhicules");
        const QStringList equipements = lireAffectations(
            "SELECT e.nom || ' — véhicule ' || v.matricule "
            "FROM MOBILISATION m JOIN VEHICULE v ON v.id_vehicule = m.id_vehicule "
            "JOIN EQUIPEMENT e ON e.id_vehicule = v.id_vehicule "
            "WHERE m.id_incident = :incident ORDER BY v.matricule, e.nom",
            "Matériel");
        if (!erreurs.isEmpty())
            QMessageBox::warning(this, "Fiche de mission",
                "Rubriques indisponibles dans Oracle : " + erreurs.join(", ")
                + ". Le PDF signalera ces informations manquantes.");

        const QString reference = incident.getCode().isEmpty() ? incident.getId() : incident.getCode();
        QString nomFichier = reference;
        nomFichier.replace(QRegularExpression("[^A-Za-z0-9_-]"), "_");
        QString chemin = QFileDialog::getSaveFileName(
            this, "Enregistrer la fiche de mission",
            "fiche_mission_" + nomFichier + ".pdf", "PDF (*.pdf)");
        if (chemin.isEmpty())
            return;
        if (!chemin.endsWith(".pdf", Qt::CaseInsensitive))
            chemin += ".pdf";

        auto valeur = [](const QString &texte) {
            return texte.trimmed().isEmpty() ? QString("Non renseigné")
                                             : texte.toHtmlEscaped().replace("\n", "<br>");
        };
        auto bloc = [&valeur](const QString &titre, const QStringList &lignes) {
            QString html = "<h2>" + titre + "</h2>";
            if (lignes.isEmpty())
                return html + "<p>Non renseigné</p>";
            html += "<ul>";
            for (const QString &ligne : lignes)
                html += "<li>" + valeur(ligne) + "</li>";
            return html + "</ul>";
        };

        QString html = QString::fromUtf8(R"HTML(
<html><head><meta charset="utf-8"><style>
body { font-family: Arial; font-size: 11pt; color: #172435; }
h1 { color: #782624; font-size: 25pt; }
h2 { color: #782624; font-size: 14pt; }
td { padding: 8px; }
</style></head><body>
<p><b>SMART FIRE STATION | OPÉRATIONS</b></p>
<h1>Fiche de mission</h1>
)HTML");
        html += "<p><b>Référence :</b> " + valeur(reference)
             + " &nbsp; | &nbsp; <b>Statut :</b> En cours</p>";
        html += "<h2>Destination</h2><p><b>" + valeur(incident.getAddress()) + "</b></p>";
        html += "<h2>Situation signalée</h2><table width='100%' cellspacing='0' cellpadding='6'>"
             "<tr><td><b>Type</b></td><td>" + valeur(incident.getType()) + "</td></tr>"
             "<tr><td><b>Date et heure de l’incident</b></td><td>"
             + valeur(incident.getDate().toString("dd/MM/yyyy à HH:mm")) + "</td></tr>"
             "<tr><td><b>Gravité / priorité</b></td><td>" + valeur(incident.getGravity())
             + " / " + valeur(calculatePriority(incident)) + "</td></tr>"
             "<tr><td><b>Victimes déclarées</b></td><td>"
             + QString::number(incident.getVictims()) + "</td></tr></table>";
        html += "<p><b>Description :</b><br>" + valeur(incident.getDescription()) + "</p>";
        html += bloc("Équipe affectée", equipe);
        html += bloc("Véhicules mobilisés", vehicules);
        html += bloc("Matériel affecté aux véhicules mobilisés", equipements);
        html += "<hr><p>Fiche générée le "
             + QDateTime::currentDateTime().toString("dd/MM/yyyy à HH:mm")
             + ".</p></body></html>";

        QSaveFile fichier(chemin);
        if (!fichier.open(QIODevice::WriteOnly)) {
            QMessageBox::warning(this, "Export impossible", fichier.errorString());
            return;
        }
        {
            QPdfWriter pdf(&fichier);
            pdf.setTitle("Fiche de mission — " + reference);
            pdf.setCreator("Smart Fire Station");
            pdf.setResolution(150);
            pdf.setPageSize(QPageSize(QPageSize::A4));
            pdf.setPageMargins(QMarginsF(16, 16, 16, 16));
            QTextDocument document;
            document.setHtml(html);
            document.print(&pdf);
        }
        if (fichier.pos() <= 0 || !fichier.commit()) {
            QMessageBox::warning(this, "Export impossible", "Le PDF n’a pas pu être enregistré.");
            return;
        }
        QMessageBox::information(this, "Fiche de mission", "PDF enregistré :\n" + chemin);
    }
};

} // namespace incidents

QMainWindow *creerModuleIncidents()
{
    auto *fenetre = new incidents::MainWindow;

    fenetre->setWindowFlags(Qt::Widget);
    fenetre->setMinimumSize(0, 0);

    return fenetre;
}
