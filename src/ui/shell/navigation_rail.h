#pragma once

#include <QWidget>

class QListWidget;

class NavigationRail final : public QWidget
{
    Q_OBJECT

public:
    explicit NavigationRail(QWidget *parent = nullptr);

    int currentPage() const;
    void setCurrentPage(int page);

signals:
    void pageSelected(int page);

private:
    QListWidget *m_navigation{};
};
