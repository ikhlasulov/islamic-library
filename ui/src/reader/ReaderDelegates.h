#pragma once

#include "reader/ReaderModel.h"

#include <QHash>
#include <QListView>
#include <QStyledItemDelegate>

#include <functional>

namespace Reader {

enum class Action {
    None,
    Copy,
    Detail,
    ToggleTafsir,
    ToggleHints,
};

class Delegate : public QStyledItemDelegate {
public:
    explicit Delegate(QObject *parent = nullptr);

    virtual Action actionAt(const QStyleOptionViewItem &option,
                            const QModelIndex &index,
                            const QPoint &position) const = 0;
    virtual void setOptions(const ReaderOptions &options);
    const ReaderOptions &options() const { return m_options; }
    void clearCache();

protected:
    ReaderOptions m_options;
    mutable QHash<QString, QSize> m_sizeCache;
};

class AyatCardDelegate : public Delegate {
public:
    explicit AyatCardDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;
    Action actionAt(const QStyleOptionViewItem &option,
                    const QModelIndex &index,
                    const QPoint &position) const override;
};

class HadithCardDelegate : public Delegate {
public:
    explicit HadithCardDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;
    Action actionAt(const QStyleOptionViewItem &option,
                    const QModelIndex &index,
                    const QPoint &position) const override;
};

class ChapterDelegate : public QStyledItemDelegate {
public:
    explicit ChapterDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;
};

/// QListView with card-click handling.  Painting stays virtualised, and the
/// delegate reports which header action (copy, details, toggle) was pressed.
class CardListView : public QListView {
public:
    explicit CardListView(QWidget *parent = nullptr);

    void setCardDelegate(Delegate *delegate);
    void relayoutItems();

    std::function<void(const QModelIndex &)> copyRequested;
    std::function<void(const QModelIndex &)> detailRequested;
    std::function<void(const QModelIndex &, Action)> actionRequested;

protected:
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    Delegate *m_cardDelegate = nullptr;
};

} // namespace Reader
