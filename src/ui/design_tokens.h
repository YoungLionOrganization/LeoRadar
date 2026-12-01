#pragma once

#include <QColor>
#include <QString>

namespace DesignTokens {
enum class Palette { Dark, Light };
QString styleSheet(Palette palette = Palette::Dark);
QColor successColor(Palette palette);
}
