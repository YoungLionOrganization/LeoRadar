#pragma once

#include <QColor>
#include <QString>

namespace DesignTokens {
enum class Palette { Dark, Light };
QString styleSheet(Palette palette = Palette::Dark);
QColor color(Palette palette, const char *name);
QColor successColor(Palette palette);
}
