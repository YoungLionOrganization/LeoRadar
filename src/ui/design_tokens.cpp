#include "design_tokens.h"

#include <QFile>
#include <cstring>
#include <QRegularExpression>

namespace {
struct ColorToken {
    const char *name;
    const char *dark;
    const char *light;
};

constexpr ColorToken Colors[]{
    {"CANVAS",            "#100E0C", "#F9F4E8"},
    {"SIDEBAR",           "#191612", "#F1EADD"},
    {"SURFACE",           "#211D17", "#FFFEFA"},
    {"RAISED",            "#2B251C", "#FFFEFA"},
    {"HOVER",             "#362E23", "#F3EBDD"},
    {"PRESSED",           "#43382A", "#E9DDC9"},
    {"BORDER",            "#494033", "#DBD0BE"},
    {"CONTROL_BORDER",    "#81715D", "#8E7C64"},
    {"TEXT",              "#F9F4E8", "#252019"},
    {"SECONDARY_TEXT",    "#C9BCA8", "#625444"},
    {"DISABLED_TEXT",     "#9A8C78", "#756858"},
    {"PRIMARY",           "#D4AF37", "#765313"},
    {"PRIMARY_HOVER",     "#E6C653", "#66460F"},
    {"PRIMARY_PRESSED",   "#C69F31", "#55390B"},
    {"ON_PRIMARY",        "#100E0C", "#FFFEFA"},
    {"ACCENT_TEXT",       "#F4D77E", "#68470D"},
    {"FOCUS",             "#F4D77E", "#765313"},
    {"SELECTED",          "#3D3019", "#F2E4C3"},
    {"ON_SELECTED",       "#FFF1C7", "#4D340B"},
    {"SELECTION_EDGE",    "#AA8541", "#9A7739"},
};
}

QString DesignTokens::styleSheet(Palette palette)
{
    const char *const modules[]{
        ":/styles/shared/base.qss",
        ":/styles/shared/navigation.qss",
        ":/styles/shared/controls.qss",
        ":/styles/shared/data-views.qss",
    };

    QString style;
    for (const char *resourcePath : modules) {
        QFile file(QString::fromLatin1(resourcePath));
        if (!file.open(QIODevice::ReadOnly))
            return {};
        style += QString::fromUtf8(file.readAll());
        style += QLatin1Char('\n');
    }

    for (const auto &token : Colors) {
        const QString marker = QStringLiteral("@%1@").arg(QLatin1String(token.name));
        style.replace(marker, QLatin1String(palette == Palette::Light ? token.light : token.dark));
    }

    static const QRegularExpression unresolvedToken(QStringLiteral("@[A-Z_0-9]+@"));
    return style.contains(unresolvedToken) ? QString{} : style;
}

QColor DesignTokens::successColor(Palette palette)
{
    return QColor(palette == Palette::Light ? "#286344" : "#8CCBA4");
}

QColor DesignTokens::color(Palette palette, const char *name)
{
    for (const auto &token : Colors)
        if (std::strcmp(token.name, name) == 0)
            return QColor(palette == Palette::Light ? token.light : token.dark);
    return {};
}
