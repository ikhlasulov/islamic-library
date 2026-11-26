#pragma once

#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QLabel;
class QProgressBar;
class QPushButton;
class QStackedWidget;
class QTextBrowser;
class QVBoxLayout;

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

private:
    void updateView();
    void buildIllustrations();
    void clearIllustrations();
    QString stepHtml(const NamazStep &step) const;

    QVector<NamazStep> m_steps;
    QString m_title;
    QString m_finishText;
    QString m_doneText;
    QString m_imageBase;
    int m_index = 0;
    bool m_finished = false;

    QLabel *m_titleLabel = nullptr;
    QLabel *m_counter = nullptr;
    QProgressBar *m_progress = nullptr;
    QStackedWidget *m_stack = nullptr;
    QWidget *m_stepPage = nullptr;
    QWidget *m_imagePanel = nullptr;
    QVBoxLayout *m_imageHost = nullptr;
    QTextBrowser *m_text = nullptr;
    QLabel *m_finishLabel = nullptr;
    QPushButton *m_back = nullptr;
    QPushButton *m_next = nullptr;
};
