#pragma once

#include <QString>

class QApplication;

enum class ThemeId {
    DarkGold,
    LightGold,
    System
};

class ThemeManager final
{
public:
    static ThemeId savedTheme();
    static bool apply(QApplication &application, ThemeId theme);
    static void followSystemChanges(QApplication &application);
    static QString themeName(ThemeId theme);
};
