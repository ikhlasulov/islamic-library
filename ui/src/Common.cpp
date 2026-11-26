#include "Common.h"

#include <QApplication>
#include <QFontDatabase>
#include <QFontInfo>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QLocale>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QTextDocument>
#include <QVBoxLayout>

#include <utility>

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
    return QLocale().toString(value);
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

QFont monoFont(qreal scale, bool bold) {
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font.setPointSizeF(qMax(6.5, resolvedPointSize(font) * qMax(0.5, scale)));
    if (bold) {
        font.setWeight(QFont::DemiBold);
    }
    return font;
}

QFont italicFont(qreal scale) {
    QFont font = QApplication::font();
    font.setPointSizeF(qMax(6.5, resolvedPointSize(font) * qMax(0.5, scale)));
    font.setItalic(true);
    return font;
}

QLabel *mutedLabel(const QString &text, QWidget *parent) {
    auto *label = new QLabel(text, parent);
    label->setForegroundRole(QPalette::PlaceholderText);
    label->setWordWrap(true);
    return label;
}

QLabel *bodyLabel(const QString &text, QWidget *parent) {
    auto *label = new QLabel(text, parent);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    return label;
}

QLabel *captionLabel(const QString &text, QWidget *parent) {
    auto *label = new QLabel(text.toUpper(), parent);
    label->setFont(scaledFont(label->font(), 0.85, true));
    label->setForegroundRole(QPalette::PlaceholderText);
    label->setTextInteractionFlags(Qt::NoTextInteraction);
    return label;
}

QLabel *referenceLabel(const QString &text, QWidget *parent) {
    auto *label = new QLabel(text, parent);
    label->setFont(monoFont(0.85, true));
    label->setForegroundRole(QPalette::PlaceholderText);
    label->setFrameShape(QFrame::StyledPanel);
    label->setFrameShadow(QFrame::Plain);
    label->setBackgroundRole(QPalette::Button);
    label->setAutoFillBackground(true);
    label->setMargin(1);
    label->setContentsMargins(4, 2, 4, 2);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

QLabel *arabicLabel(QWidget *parent) {
    auto *label = new QLabel(parent);
    label->setFont(arabicFont(1.55));
    label->setLayoutDirection(Qt::RightToLeft);
    label->setAlignment(Qt::AlignRight | Qt::AlignTop);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    return label;
}

Card::Card(QWidget *parent) : QFrame(parent) {
    setFrameShape(QFrame::StyledPanel);
    setFrameShadow(QFrame::Plain);
    setBackgroundRole(QPalette::AlternateBase);
    setAutoFillBackground(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_body = new QVBoxLayout(this);
    m_body->setContentsMargins(Metrics::mediumSpacing(), Metrics::mediumSpacing(),
                               Metrics::mediumSpacing(), Metrics::mediumSpacing());
    m_body->setSpacing(Metrics::smallSpacing());
}

CardButton::CardButton(QWidget *parent) : QPushButton(parent) {
    QPalette cardPalette = palette();
    cardPalette.setColor(QPalette::Button,
                         cardPalette.color(QPalette::AlternateBase));
    setPalette(cardPalette);
    setText({});
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    setCursor(Qt::PointingHandCursor);
    m_body = new QVBoxLayout(this);
    m_body->setContentsMargins(Metrics::mediumSpacing(), Metrics::mediumSpacing(),
                               Metrics::mediumSpacing(), Metrics::mediumSpacing());
    m_body->setSpacing(Metrics::smallSpacing());
}

ProgressBar::ProgressBar(QWidget *parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(qMax(6, Metrics::smallSpacing()));
    setAccessibleName(QObject::tr("Прогресс"));
}

void ProgressBar::setRange(int minimum, int maximum) {
    m_minimum = minimum;
    m_maximum = qMax(minimum + 1, maximum);
    update();
}

void ProgressBar::setValue(int value) {
    m_value = qBound(m_minimum, value, m_maximum);
    update();
}

void ProgressBar::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);

    const qreal radius = height() / 2.0;
    const QRectF track(0, 0, width(), height());
    QColor trackColor = palette().color(QPalette::Mid);
    trackColor.setAlpha(120);
    painter.setBrush(trackColor);
    painter.drawRoundedRect(track, radius, radius);

    const qreal fraction =
        qreal(m_value - m_minimum) / qreal(qMax(1, m_maximum - m_minimum));
    if (fraction > 0.0) {
        const QRectF fill(0, 0, width() * qBound<qreal>(0.0, fraction, 1.0), height());
        painter.setBrush(palette().color(QPalette::Highlight));
        painter.drawRoundedRect(fill, radius, radius);
    }
}

CardGrid::CardGrid(QWidget *parent) : QWidget(parent) {
    m_grid = new QGridLayout(this);
    m_grid->setContentsMargins(0, 0, 0, 0);
    m_grid->setSpacing(Metrics::mediumSpacing());
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void CardGrid::setMinimumCardWidth(int width) {
    m_minimumCardWidth = qMax(80, width);
    scheduleRelayout();
}

void CardGrid::setMaximumColumns(int columns) {
    m_maximumColumns = qMax(0, columns);
    scheduleRelayout();
}

void CardGrid::addWidget(QWidget *widget) {
    if (!widget) {
        return;
    }
    widget->setParent(this);
    m_items.append(widget);
    widget->show();
    scheduleRelayout();
}

void CardGrid::clearWidgets() {
    for (QWidget *widget : std::as_const(m_items)) {
        m_grid->removeWidget(widget);
        widget->hide();
        widget->deleteLater();
    }
    m_items.clear();
    scheduleRelayout();
}

void CardGrid::scheduleRelayout() {
    if (m_relayoutPending) {
        return;
    }
    m_relayoutPending = true;
    QMetaObject::invokeMethod(this, [this] {
        m_relayoutPending = false;
        relayout();
    }, Qt::QueuedConnection);
}

void CardGrid::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    relayout();
}

void CardGrid::relayout() {
    if (!m_grid) {
        return;
    }
    while (QLayoutItem *item = m_grid->takeAt(0)) {
        delete item;
    }
    for (int column = 0; column < 24; ++column) {
        m_grid->setColumnStretch(column, 0);
    }
    if (m_items.isEmpty()) {
        return;
    }

    const int spacing = m_grid->spacing();
    const int available = qMax(1, width());
    int columns = qMax(1, (available + spacing) / qMax(1, m_minimumCardWidth + spacing));
    columns = qMin(columns, m_items.size());
    if (m_maximumColumns > 0) {
        columns = qMin(columns, m_maximumColumns);
    }

    for (int index = 0; index < m_items.size(); ++index) {
        m_grid->addWidget(m_items.at(index), index / columns, index % columns);
    }
    for (int column = 0; column < columns; ++column) {
        m_grid->setColumnStretch(column, 1);
    }
}

ScrollPage::ScrollPage(QWidget *parent) : QScrollArea(parent) {
    setWidgetResizable(true);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setBackgroundRole(QPalette::Base);
    viewport()->setBackgroundRole(QPalette::Base);
    viewport()->setAutoFillBackground(true);

    auto *body = new QWidget(this);
    body->setBackgroundRole(QPalette::Base);
    body->setAutoFillBackground(true);
    auto *outer = new QHBoxLayout(body);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    m_maximumWidth = qBound(900, Metrics::readingWidth() * 2, 1280);
    m_content = new QWidget(body);
    m_content->setBackgroundRole(QPalette::Base);
    m_content->setAutoFillBackground(true);
    m_content->setMaximumWidth(m_maximumWidth);
    m_content->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    m_layout = new QVBoxLayout(m_content);
    const int sideMargin = qMax(16, Metrics::pageMargin() * 2);
    m_layout->setContentsMargins(sideMargin, Metrics::pageMargin() + 4,
                                 sideMargin, sideMargin);
    m_layout->setSpacing(Metrics::mediumSpacing());

    outer->addStretch(1);
    outer->addWidget(m_content, 0);
    outer->addStretch(1);
    setWidget(body);
}

void ScrollPage::resizeEvent(QResizeEvent *event) {
    QScrollArea::resizeEvent(event);
    updateContentWidth();
}

void ScrollPage::updateContentWidth() {
    if (!m_content) {
        return;
    }
    const int width = qMin(m_maximumWidth, viewport()->width());
    m_content->setFixedWidth(qMax(320, width));
}

void clearLayout(QLayout *layout) {
    if (!layout) {
        return;
    }
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        if (QLayout *child = item->layout()) {
            clearLayout(child);
            child->deleteLater();
        }
        delete item;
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

Overlay::Overlay(QWidget *parent) : QWidget(parent), m_host(parent) {
    QPalette overlayPalette = palette();
    overlayPalette.setColor(QPalette::Window,
                            overlayPalette.color(QPalette::Window).darker(180));
    setPalette(overlayPalette);
    setAutoFillBackground(true);
    setFocusPolicy(Qt::StrongFocus);
    setVisible(false);

    m_panel = new QFrame(this);
    m_panel->setObjectName(QStringLiteral("overlayPanel"));
    m_panel->setFrameShape(QFrame::StyledPanel);
    m_panel->setFrameShadow(QFrame::Raised);
    m_panel->setBackgroundRole(QPalette::Base);
    m_panel->setAutoFillBackground(true);

    m_layout = new QVBoxLayout(m_panel);
    m_layout->setContentsMargins(Metrics::pageMargin(), Metrics::pageMargin(),
                                 Metrics::pageMargin(), Metrics::pageMargin());
    m_layout->setSpacing(Metrics::mediumSpacing());

    if (m_host) {
        m_host->installEventFilter(this);
    }
}

void Overlay::setPreferredPanelSize(const QSize &size) {
    m_preferred = size;
    updatePanelGeometry();
}

void Overlay::openOverlay() {
    if (!m_host) {
        return;
    }
    const QPixmap original = m_host->grab();
    if (!original.isNull()) {
        m_backdrop = QPixmap(original.size());
        m_backdrop.setDevicePixelRatio(original.devicePixelRatio());
        QPainter painter(&m_backdrop);
        painter.fillRect(m_backdrop.rect(), QColor(0, 0, 0));
        painter.setOpacity(0.55);
        painter.drawPixmap(0, 0, original);
    }
    setGeometry(m_host->rect());
    updatePanelGeometry();
    show();
    raise();
    update();
    setFocus(Qt::PopupFocusReason);
}

void Overlay::closeOverlay() {
    if (m_closing) {
        return;
    }
    m_closing = true;
    hide();
    emit closed();
    deleteLater();
}

void Overlay::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);
    QPainter painter(this);
    if (!m_backdrop.isNull()) {
        painter.drawPixmap(rect(), m_backdrop);
    }
}

void Overlay::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    updatePanelGeometry();
}

void Overlay::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape) {
        closeOverlay();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void Overlay::mousePressEvent(QMouseEvent *event) {
    if (m_panel && !m_panel->geometry().contains(event->position().toPoint())) {
        closeOverlay();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

bool Overlay::eventFilter(QObject *watched, QEvent *event) {
    if (watched == m_host && event->type() == QEvent::Resize) {
        setGeometry(m_host->rect());
        updatePanelGeometry();
    }
    return QWidget::eventFilter(watched, event);
}

void Overlay::updatePanelGeometry() {
    if (!m_panel) {
        return;
    }
    const int margin = qMax(24, Metrics::gridUnit());
    const int width = qMin(m_preferred.width(), qMax(320, this->width() - 2 * margin));
    const int height = qMin(m_preferred.height(), qMax(240, this->height() - 2 * margin));
    m_panel->setGeometry((this->width() - width) / 2,
                         (this->height() - height) / 2, width, height);
}

} // namespace Ui
