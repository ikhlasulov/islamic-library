#pragma once

#include <QFont>
#include <QIcon>
#include <QJsonObject>
#include <QLabel>
#include <QMargins>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QLayout;
class QPixmap;
class QPushButton;
class QTextBrowser;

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

QLabel *mutedLabel(const QString &text = {}, QWidget *parent = nullptr);
void clearLayout(QLayout *layout);

/// Consistent page margins for rich-text views.
void setDocumentMargins(QTextBrowser *browser, int margin = Metrics::pageMargin());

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

/// Centers a rich-text view at a readable line length instead of stretching
/// it across the whole window.  The pane owns its child internally.
class ReadingPane : public QWidget {
    Q_OBJECT
public:
    explicit ReadingPane(QTextBrowser *browser, QWidget *parent = nullptr);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    QTextBrowser *m_browser = nullptr;
};

} // namespace Ui
