#pragma once

#include <QFont>
#include <QFrame>
#include <QIcon>
#include <QJsonObject>
#include <QLabel>
#include <QList>
#include <QMargins>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QGridLayout;
class QLayout;
class QVBoxLayout;

/// Shared, deliberately small presentation helpers.  Everything here uses
/// stock Qt widgets and the system palette; no stylesheets and no bundled
/// fonts, so the application follows the active KDE Plasma theme.
namespace Ui {

/// Sizes taken from the active Qt style and the user's font.  Breeze
/// exposes its margins through QStyle; using them keeps the UI in sync with
/// Breeze today and with Union-based themes tomorrow.
namespace Metrics {
int gridUnit();
int smallSpacing();
int mediumSpacing();
int largeSpacing();
int pageMargin();
QMargins pageMargins();
int readingWidth();
} // namespace Metrics

/// Text clean-up for the legacy dataset quirks (inline HTML, trailing hints).
namespace Text {
QString stripHtml(const QString &value);
QString cleanTranslation(const QString &value);
QString escapedMultiline(const QString &value);

struct Segment {
    QString text;
    bool underline = false;
};
QVector<Segment> parseTranslit(const QString &value);
QString translitHtml(const QString &value);

QString plural(int count, const QString &one, const QString &few, const QString &many);
QString number(int value);

/// Dotted-key lookup for the namaz i18n drop ("namaz.fajr_name").
QString i18n(const QJsonObject &dictionary, const QString &key,
             const QString &fallback = {});
} // namespace Text

/// Arabic content font scaled from the user's UI font.  `scale` is a
/// multiplier (1.0 = body size), never an absolute point size.
QFont arabicFont(qreal scale = 1.0, bool bold = false);
QFont scaledFont(const QFont &base, qreal factor, bool bold = false);

/// Heading font levels 1..3, relative to the user's UI font.  Safe when the
/// system font was configured in pixels instead of points.
QFont headingFont(int level);

/// Theme icon lookup.  Prefers symbolic variants (16/22 px contexts) and
/// never treats an empty size list as a missing icon.
QIcon icon(const QStringList &names, const QIcon &fallback = {});

QFont monoFont(qreal scale = 0.85, bool bold = false);
QFont italicFont(qreal scale = 1.0);

QLabel *mutedLabel(const QString &text = {}, QWidget *parent = nullptr);
QLabel *bodyLabel(const QString &text = {}, QWidget *parent = nullptr);
QLabel *captionLabel(const QString &text, QWidget *parent = nullptr);
QLabel *referenceLabel(const QString &text, QWidget *parent = nullptr);
QLabel *arabicLabel(QWidget *parent = nullptr);
void clearLayout(QLayout *layout);

/// A native framed card.  Uses the system palette and QStyle frame so the
/// Breeze/Union look stays in charge of borders and colours.
class Card : public QFrame {
    Q_OBJECT
public:
    explicit Card(QWidget *parent = nullptr);
    QVBoxLayout *body() const { return m_body; }

private:
    QVBoxLayout *m_body = nullptr;
};

/// A push button that hosts rich card content (title, subtitle, badges).
/// Uses QPushButton for native painting, focus and keyboard activation; the
/// child labels are transparent to the mouse so the whole card is clickable.
class CardButton : public QPushButton {
public:
    explicit CardButton(QWidget *parent = nullptr);
    QVBoxLayout *body() const { return m_body; }

private:
    QVBoxLayout *m_body = nullptr;
};

/// Thin progress line with a visible system-coloured track.  QProgressBar's
/// groove is invisible on some styles (white on white); this keeps the web
/// version's clear "track + filled part" look using palette roles only.
class ProgressBar : public QWidget {
public:
    explicit ProgressBar(QWidget *parent = nullptr);

    void setRange(int minimum, int maximum);
    void setValue(int value);
    int value() const { return m_value; }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_minimum = 0;
    int m_maximum = 1;
    int m_value = 0;
};

/// Responsive grid of cards/buttons: recomputes the column count from its
/// own width, keeping the same native widgets as the rest of the window.
class CardGrid : public QWidget {
    Q_OBJECT
public:
    explicit CardGrid(QWidget *parent = nullptr);

    void setMinimumCardWidth(int width);
    void setMaximumColumns(int columns);
    void addWidget(QWidget *widget);
    void clearWidgets();
    int count() const { return m_items.size(); }

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void relayout();
    void scheduleRelayout();

    QGridLayout *m_grid = nullptr;
    QList<QWidget *> m_items;
    int m_minimumCardWidth = 240;
    int m_maximumColumns = 0;
    bool m_relayoutPending = false;
};

/// Vertically scrolling page with the same generous margins and centred
/// readable width as the web version.  Content goes into contentLayout().
class ScrollPage : public QScrollArea {
    Q_OBJECT
public:
    explicit ScrollPage(QWidget *parent = nullptr);

    QVBoxLayout *contentLayout() const { return m_layout; }
    QWidget *content() const { return m_content; }

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void updateContentWidth();

    QWidget *m_content = nullptr;
    QVBoxLayout *m_layout = nullptr;
    int m_maximumWidth = 1120;
};


/// In-window modal overlay.  Covers the host window with a dimmed layer and
/// a centred card, so details behave like the web dialogs instead of opening
/// a separate top-level window.  Esc or a click outside the card closes it.
class Overlay : public QWidget {
    Q_OBJECT
public:
    explicit Overlay(QWidget *parent);

    QVBoxLayout *panelLayout() const { return m_layout; }
    QFrame *panel() const { return m_panel; }
    void setPreferredPanelSize(const QSize &size);

    void openOverlay();
    void closeOverlay();

signals:
    void closed();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void updatePanelGeometry();

    QWidget *m_host = nullptr;
    QFrame *m_panel = nullptr;
    QVBoxLayout *m_layout = nullptr;
    QSize m_preferred{760, 680};
    QPixmap m_backdrop;
    bool m_closing = false;
};


/// A label that keeps a pixmap scaled to its own size, preserving aspect.
class ScaledImageLabel : public QLabel {
    Q_OBJECT
public:
    explicit ScaledImageLabel(QWidget *parent = nullptr);
    void setImage(const QPixmap &pixmap);
    void setImage(const QString &resourcePath);
    QSize minimumSizeHint() const override;
    QSize sizeHint() const override;

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void updatePixmap();

    QPixmap m_source;
    QSize m_preferred{320, 320};
};

/// Icon + explanation + optional action, used instead of a bare
/// "Nothing found" label.  Mirrors Kirigami.PlaceholderMessage.
class EmptyState : public QWidget {
    Q_OBJECT
public:
    explicit EmptyState(QWidget *parent = nullptr);

    void setMessage(const QString &title, const QString &description);
    void setAction(const QString &text, const QIcon &icon = {});

signals:
    void actionTriggered();

private:
    QLabel *m_icon = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_text = nullptr;
    QPushButton *m_action = nullptr;
};

} // namespace Ui
