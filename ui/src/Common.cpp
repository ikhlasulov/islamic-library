#include "Common.h"

#include <QApplication>
#include <QFontDatabase>
#include <QFontInfo>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLocale>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QStyle>
#include <QTextBrowser>
#include <QTextDocument>
#include <QVBoxLayout>

namespace Ui {

namespace Metrics {

namespace {
int pixelMetric(QStyle::PixelMetric metric) {
    return QApplication::style()->pixelMetric(metric, nullptr, nullptr);
}
} // namespace

int gridUnit() {
    return qMax(18, QFontMetrics(QApplication::font()).height() + 2);
}

int smallSpacing() {
    return qMax(4, mediumSpacing() / 2);
}

int mediumSpacing() {
    return qMax(4, pixelMetric(QStyle::PM_LayoutHorizontalSpacing));
}

int largeSpacing() {
    return qMax(8, mediumSpacing() * 2);
}

int pageMargin() {
    return qMax(10, pixelMetric(QStyle::PM_LayoutTopMargin));
}

QMargins pageMargins() {
    const int margin = pageMargin();
    return {margin, margin, margin, margin};
}

int readingWidth() {
    const int average = qMax(1, QFontMetrics(QApplication::font()).averageCharWidth());
    return qBound(560, average * 85, 900);
}

} // namespace Metrics

namespace Text {

QString stripHtml(const QString &value) {
    if (value.isEmpty()) {
        return {};
    }
    QString text = value;
    // Some legacy translations contain escaped HTML (&lt;span …&gt;).
    // Decode entities first, then strip both real and just-decoded tags.
    text.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    text.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    text.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    text.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    text.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    text.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));

    static const QRegularExpression br(QStringLiteral("<\\s*br\\s*/?>"),
                                       QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression block(QStringLiteral("<\\s*/\\s*(p|div|li)\\s*>"),
                                          QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression tags(QStringLiteral("<[^>]+>"));
    text.replace(br, QStringLiteral("\n"));
    text.replace(block, QStringLiteral("\n"));
    text.remove(tags);
    return text;
}

QString cleanTranslation(const QString &value) {
    QString text = value;
    static const QRegularExpression trailing(QStringLiteral("[\\s▾▼]+$"));
    text.remove(trailing);
    return text;
}

QString escapedMultiline(const QString &value) {
    return value.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
}

QVector<Segment> parseTranslit(const QString &value) {
    QString text = value;
    // Keep <u>…</u>; strip every other inline tag but keep its inner text.
    static const QRegularExpression otherTags(
        QStringLiteral("<(?!\\s*/?\\s*u\\s*>)[^>]+>"),
        QRegularExpression::CaseInsensitiveOption);
    text.remove(otherTags);

    static const QRegularExpression underline(QStringLiteral("<\\s*(/?)\\s*u\\s*>"),
                                              QRegularExpression::CaseInsensitiveOption);
    QVector<Segment> segments;
    int last = 0;
    bool active = false;
    auto matches = underline.globalMatch(text);
    while (matches.hasNext()) {
        const QRegularExpressionMatch match = matches.next();
        if (match.capturedStart() > last) {
            segments.append({text.mid(last, match.capturedStart() - last), active});
        }
        active = match.captured(1) != QLatin1String("/");
        last = match.capturedEnd();
    }
    if (last < text.size()) {
        segments.append({text.mid(last), active});
    }
    return segments;
}

QString translitHtml(const QString &value) {
    QString html;
    for (const Segment &segment : parseTranslit(value)) {
        const QString escaped = segment.text.toHtmlEscaped();
        html += segment.underline ? QStringLiteral("<u>%1</u>").arg(escaped) : escaped;
    }
    return html;
}

QString plural(int count, const QString &one, const QString &few, const QString &many) {
    const int mod10 = count % 10;
    const int mod100 = count % 100;
    if (mod10 == 1 && mod100 != 11) {
        return one;
    }
    if (mod10 >= 2 && mod10 <= 4 && (mod100 < 10 || mod100 >= 20)) {
        return few;
    }
    return many;
}

QString number(int value) {
    return QLocale::system().toString(value);
}

QString i18n(const QJsonObject &dictionary, const QString &key,
             const QString &fallback) {
    QJsonValue current = dictionary;
    for (const QString &part : key.split(QLatin1Char('.'))) {
        if (!current.isObject()) {
            return fallback.isEmpty() ? key : fallback;
        }
        current = current.toObject().value(part);
    }
    if (current.isString()) {
        return current.toString();
    }
    return fallback.isEmpty() ? key : fallback;
}

} // namespace Text

namespace {

qreal resolvedPointSize(const QFont &font) {
    const qreal size = QFontInfo(font).pointSizeF();
    return size > 0.0 ? size : 10.0;
}

QString arabicFamily() {
    static const QString family = [] {
        const QStringList families = QFontDatabase::families();
        for (const QString &candidate : {QStringLiteral("Vazirmatn"),
                                         QStringLiteral("Noto Naskh Arabic"),
                                         QStringLiteral("Amiri"),
                                         QStringLiteral("Noto Sans Arabic"),
                                         QStringLiteral("DejaVu Sans")}) {
            if (families.contains(candidate)) {
                return candidate;
            }
        }
        return QString();
    }();
    return family;
}

} // namespace

QFont arabicFont(qreal scale, bool bold) {
    QFont font = QApplication::font();
    const QString family = arabicFamily();
    if (!family.isEmpty()) {
        font.setFamily(family);
    }
    font.setPointSizeF(qMax(6.5, resolvedPointSize(QApplication::font()) * qMax(0.5, scale)));
    if (bold) {
        font.setWeight(QFont::DemiBold);
    }
    return font;
}

QFont scaledFont(const QFont &base, qreal factor, bool bold) {
    QFont font = base;
    font.setPointSizeF(qMax(6.5, resolvedPointSize(base) * factor));
    if (bold) {
        font.setWeight(QFont::DemiBold);
    }
    return font;
}

QFont headingFont(int level) {
    static const qreal scales[] = {1.8, 1.4, 1.2};
    const int index = qBound(1, level, 3) - 1;
    QFont font = QApplication::font();
    font.setPointSizeF(qMax(7.0, resolvedPointSize(font) * scales[index]));
    font.setWeight(QFont::DemiBold);
    return font;
}

QIcon icon(const QStringList &names, const QIcon &fallback) {
    for (const QString &name : names) {
        if (name.isEmpty()) {
            continue;
        }
        const QString symbolic = name.endsWith(QLatin1String("-symbolic"))
                                     ? name
                                     : name + QStringLiteral("-symbolic");
        if (QIcon::hasThemeIcon(symbolic)) {
            return QIcon::fromTheme(symbolic);
        }
        if (QIcon::hasThemeIcon(name)) {
            return QIcon::fromTheme(name);
        }
    }
    return fallback;
}

QLabel *mutedLabel(const QString &text, QWidget *parent) {
    auto *label = new QLabel(text, parent);
    label->setForegroundRole(QPalette::PlaceholderText);
    label->setWordWrap(true);
    return label;
}

void clearLayout(QLayout *layout) {
    if (!layout) {
        return;
    }
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->deleteLater();
        }
        if (QLayout *child = item->layout()) {
            clearLayout(child);
            child->deleteLater();
        }
        delete item;
    }
}

void setDocumentMargins(QTextBrowser *browser, int margin) {
    if (!browser) {
        return;
    }
    if (QTextDocument *document = browser->document()) {
        document->setDocumentMargin(margin);
    }
}

ScaledImageLabel::ScaledImageLabel(QWidget *parent) : QLabel(parent) {
    setAlignment(Qt::AlignCenter);
    setMinimumSize(180, 180);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void ScaledImageLabel::setImage(const QPixmap &pixmap) {
    m_source = pixmap;
    m_preferred = pixmap.size();
    updatePixmap();
}

void ScaledImageLabel::setImage(const QString &resourcePath) {
    setImage(QPixmap(resourcePath));
}

QSize ScaledImageLabel::minimumSizeHint() const {
    return {160, 160};
}

QSize ScaledImageLabel::sizeHint() const {
    return m_preferred.isValid() ? m_preferred : QSize(320, 320);
}

void ScaledImageLabel::resizeEvent(QResizeEvent *event) {
    QLabel::resizeEvent(event);
    updatePixmap();
}

void ScaledImageLabel::updatePixmap() {
    if (m_source.isNull()) {
        QLabel::clear();
        return;
    }
    const QSize target = size() - QSize(8, 8);
    if (target.width() <= 0 || target.height() <= 0) {
        return;
    }
    QLabel::setPixmap(m_source.scaled(target, Qt::KeepAspectRatio,
                                      Qt::SmoothTransformation));
}

EmptyState::EmptyState(QWidget *parent) : QWidget(parent) {
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(Metrics::pageMargin(), Metrics::pageMargin(),
                               Metrics::pageMargin(), Metrics::pageMargin());
    layout->setSpacing(Metrics::smallSpacing());
    layout->addStretch(1);

    m_icon = new QLabel(this);
    m_icon->setAlignment(Qt::AlignCenter);
    QIcon emptyIcon = QIcon::fromTheme(QStringLiteral("edit-find"));
    if (emptyIcon.isNull()) {
        emptyIcon = icon({QStringLiteral("edit-find")},
                         QApplication::style()->standardIcon(QStyle::SP_FileDialogContentsView));
    }
    m_icon->setPixmap(emptyIcon.pixmap(QSize(32, 32)));
    layout->addWidget(m_icon);

    m_title = new QLabel(this);
    m_title->setFont(headingFont(2));
    m_title->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_title);

    m_text = mutedLabel({}, this);
    m_text->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_text);

    m_action = new QPushButton(this);
    m_action->setIcon(icon({QStringLiteral("edit-clear")}));
    m_action->setVisible(false);
    auto *row = new QHBoxLayout;
    row->addStretch(1);
    row->addWidget(m_action);
    row->addStretch(1);
    layout->addLayout(row);

    layout->addStretch(1);
    connect(m_action, &QPushButton::clicked, this, &EmptyState::actionTriggered);
}

void EmptyState::setMessage(const QString &title, const QString &description) {
    m_title->setText(title);
    m_text->setText(description);
    m_text->setVisible(!description.isEmpty());
}

void EmptyState::setAction(const QString &text, const QIcon &actionIcon) {
    m_action->setText(text);
    if (!actionIcon.isNull()) {
        m_action->setIcon(actionIcon);
    }
    m_action->setVisible(!text.isEmpty());
}

ReadingPane::ReadingPane(QTextBrowser *browser, QWidget *parent)
    : QWidget(parent), m_browser(browser) {
    Q_ASSERT(m_browser);
    m_browser->setParent(this);
    m_browser->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    m_browser->show();
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

QSize ReadingPane::sizeHint() const {
    return {Metrics::readingWidth(), qMax(240, Metrics::gridUnit() * 16)};
}

QSize ReadingPane::minimumSizeHint() const {
    return {0, qMax(120, Metrics::gridUnit() * 6)};
}

void ReadingPane::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    if (!m_browser) {
        return;
    }
    const int width = qMin(Metrics::readingWidth(), this->width());
    m_browser->setGeometry((this->width() - width) / 2, 0, width, height());
}

} // namespace Ui
