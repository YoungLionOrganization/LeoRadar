#include "design_tokens.h"

#include <QFile>
#include <QRegularExpression>

namespace {
struct ColorToken {
    const char *name;
    const char *dark;
};

constexpr ColorToken Colors[]{
    {"CANVAS",          "#100E0C"},
    {"SIDEBAR",         "#191612"},
    {"SURFACE",         "#211D17"},
    {"RAISED",          "#2B251C"},
    {"HOVER",           "#362E23"},
    {"PRESSED",         "#43382A"},
    {"BORDER",          "#494033"},
    {"CONTROL_BORDER",  "#81715D"},
    {"TEXT",            "#F9F4E8"},
    {"SECONDARY_TEXT",  "#C9BCA8"},
    {"DISABLED_TEXT",   "#9A8C78"},
    {"PRIMARY",         "#D4AF37"},
    {"PRIMARY_HOVER",   "#E6C653"},
    {"PRIMARY_PRESSED", "#C69F31"},
    {"ON_PRIMARY",      "#100E0C"},
    {"ACCENT_TEXT",     "#F4D77E"},
    {"FOCUS",           "#F4D77E"},
    {"SELECTED",        "#3D3019"},
    {"ON_SELECTED",     "#FFF1C7"},
    {"SELECTION_EDGE",  "#AA8541"},
};
}

QString DesignTokens::styleSheet()
{
    const char *const modules[]{
        ":/styles/dark/base.qss",
        ":/styles/dark/navigation.qss",
        ":/styles/dark/controls.qss",
        ":/styles/dark/data-views.qss",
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
        style.replace(marker, QLatin1String(token.dark));
    }

    static const QRegularExpression unresolvedToken(QStringLiteral("@[A-Z_0-9]+@"));
    return style.contains(unresolvedToken) ? QString{} : style;
}

QString DesignTokens::successColor()
{
    return QStringLiteral("#8CCBA4");
}

QString DesignTokens::secondaryTextColor()
{
    return QStringLiteral("#C9BCA8");
}
