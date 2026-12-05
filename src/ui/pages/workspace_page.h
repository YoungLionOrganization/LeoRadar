#pragma once

#include <QString>
#include <QWidget>

class QCheckBox;
class QLabel;
class QPushButton;
class QSpinBox;

class WorkspacePage final : public QWidget
{
    Q_OBJECT

public:
    explicit WorkspacePage(QWidget *parent = nullptr);

    int intervalSeconds() const;
    bool recordHistory() const;
    void setIntervalSeconds(int seconds);
    void setRecordHistory(bool enabled);

    void setSessionStatus(const QString &status);
    void setScopeSummary(const QString &scope);
    void setSessionMetrics(quint64 completedCycles, const QString &lastCompleted);
    void setSessionActive(bool active);
    void retranslate();
    void setStartEnabled(bool enabled);

signals:
    void startRequested();
    void stopRequested();

private:
    void updateControls();

    QPushButton *m_toggleButton{};
    QSpinBox *m_interval{};
    QCheckBox *m_recordHistory{};
    QLabel *m_status{};
    QLabel *m_scope{};
    QLabel *m_completedCycles{};
    QLabel *m_lastCompleted{};
    bool m_active{false};
    bool m_startEnabled{false};
};
