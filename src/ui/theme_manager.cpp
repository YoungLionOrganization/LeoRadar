#include "theme_manager.h"

#include "design_tokens.h"

#include <QApplication>
#include <QSettings>

namespace {
constexpr auto ThemeSettingsKey = "appearance/theme";
constexpr auto DarkGoldThemeKey = "dark-gold";
}

ThemeId ThemeManager::savedTheme()
{
    QSettings settings;
    const QString storedTheme = settings.value(
        QString::fromLatin1(ThemeSettingsKey),
        QString::fromLatin1(DarkGoldThemeKey)).toString();

    if (storedTheme == QString::fromLatin1(DarkGoldThemeKey))
        return ThemeId::DarkGold;

    // Unknown or removed theme IDs always fall back to the supported theme.
    return ThemeId::DarkGold;
}

bool ThemeManager::apply(QApplication &application, ThemeId theme)
{
    Q_UNUSED(theme);

    const QString style = DesignTokens::styleSheet();
    if (style.isEmpty()) {
        application.setStyleSheet({});
        return false;
    }

    application.setStyleSheet(style);

    QSettings settings;
    settings.setValue(QString::fromLatin1(ThemeSettingsKey),
                      QString::fromLatin1(DarkGoldThemeKey));
    settings.sync();

    return true;
}

QString ThemeManager::themeName(ThemeId theme)
{
    Q_UNUSED(theme);
    return QStringLiteral("Dark Gold");
}
