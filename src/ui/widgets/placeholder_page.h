#pragma once

#include <QString>

class QWidget;

QWidget *createPlaceholderPage(const QString &title,
                               const QString &description,
                               QWidget *parent = nullptr);
