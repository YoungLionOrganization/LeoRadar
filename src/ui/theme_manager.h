#pragma once

#include <QString>

class QApplication;

enum class ThemeId {
    DarkGold
};

class ThemeManager final
{
public:
    static ThemeId savedTheme();
    static bool apply(QApplication &application, ThemeId theme);
    static QString themeName(ThemeId theme);
};
