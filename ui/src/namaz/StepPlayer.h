#pragma once

#include <QFrame>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QBoxLayout;
class QKeyEvent;
class QLabel;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QVBoxLayout;
class QResizeEvent;

namespace Ui {
class ProgressBar;
}

struct NamazMessage {
    int type = 1;
    QString text;
};

struct NamazStep {
    QString title;
    QString titleInfo;
    QString rakat;
    QStringList images;
    bool vertical = false;
    QVector<NamazMessage> messages;
};

/// Native step-by-step player shared by the prayer lessons and the wudu
/// (taharat) flow: progress bar, illustration pane, text pane and
/// keyboard navigation.
class StepPlayer : public QWidget {
    Q_OBJECT
public:
    explicit StepPlayer(QWidget *parent = nullptr);

    void setSteps(const QVector<NamazStep> &steps, const QString &title,
                  const QString &finishText, const QString &doneText,
                  const QString &imageBase);

signals:
    void done();

protected:
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void updateView();
    void buildIllustrations();
    void clearIllustrations();
    void rebuildText(const NamazStep &step);

    QVector<NamazStep> m_steps;
    QString m_title;
    QString m_finishText;
    QString m_doneText;
    QString m_imageBase;
    int m_index = 0;
    bool m_finished = false;

    QLabel *m_titleLabel = nullptr;
    QLabel *m_counter = nullptr;
    Ui::ProgressBar *m_progress = nullptr;
    QStackedWidget *m_stack = nullptr;
    QWidget *m_stepPage = nullptr;
    QFrame *m_imagePanel = nullptr;
    QBoxLayout *m_stepLayout = nullptr;
    QVBoxLayout *m_imageHost = nullptr;
    QScrollArea *m_textScroll = nullptr;
    QWidget *m_textHost = nullptr;
    QVBoxLayout *m_textLayout = nullptr;
    QLabel *m_finishLabel = nullptr;
    QPushButton *m_back = nullptr;
    QPushButton *m_next = nullptr;
};
