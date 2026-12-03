#include "theme_manager.h"
#include <QCoreApplication>

#include "design_tokens.h"

#include <QApplication>
#include <QPalette>
#include <QSettings>
#include <QStyleHints>

namespace {
constexpr auto ThemeSettingsKey = "appearance/theme";

QString settingsValue(ThemeId theme)
{
    switch (theme) {
    case ThemeId::DarkGold: return QStringLiteral("dark-gold");
    case ThemeId::LightGold: return QStringLiteral("light-gold");
    case ThemeId::System: return QStringLiteral("system");
    }
    return QStringLiteral("dark-gold");
}

DesignTokens::Palette resolvedPalette(ThemeId theme)
{
    using Palette = DesignTokens::Palette;
    if (theme == ThemeId::DarkGold)
        return Palette::Dark;
    if (theme == ThemeId::LightGold)
        return Palette::Light;

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const auto system = QApplication::styleHints()->colorScheme();
    if (system != Qt::ColorScheme::Unknown)
        return system == Qt::ColorScheme::Light ? Palette::Light : Palette::Dark;
#endif
    return QApplication::palette().color(QPalette::Window).lightness() >= 128
        ? Palette::Light : Palette::Dark;
}

bool applyPalette(QApplication &application, ThemeId theme)
{
    const QString style = DesignTokens::styleSheet(resolvedPalette(theme));
    if (style.isEmpty())
        return false;
    if (application.styleSheet() != style)
        application.setStyleSheet(style);
    return true;
}
}

ThemeId ThemeManager::savedTheme()
{
    const QString stored = QSettings().value(QLatin1String(ThemeSettingsKey)).toString();
    if (stored == settingsValue(ThemeId::LightGold))
        return ThemeId::LightGold;
    if (stored == settingsValue(ThemeId::System))
        return ThemeId::System;
    return ThemeId::DarkGold;
}

bool ThemeManager::apply(QApplication &application, ThemeId theme)
{
    if (!applyPalette(application, theme))
        return false;

    QSettings().setValue(QLatin1String(ThemeSettingsKey), settingsValue(theme));
    return true;
}

void ThemeManager::followSystemChanges(QApplication &application)
{
    // Qt 6.4 and platforms with an unknown color scheme use the native palette.
    const auto refreshSystemTheme = [&application] {
        if (savedTheme() == ThemeId::System)
            applyPalette(application, ThemeId::System);
    };
    QT_WARNING_PUSH
    QT_WARNING_DISABLE_DEPRECATED
    QObject::connect(&application, &QGuiApplication::paletteChanged, &application, refreshSystemTheme);
    QT_WARNING_POP
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    QObject::connect(application.styleHints(), &QStyleHints::colorSchemeChanged,
                     &application, refreshSystemTheme);
#endif
}

QString ThemeManager::themeName(ThemeId theme)
{
    switch (theme) {
    case ThemeId::DarkGold: return QStringLiteral("Dark Gold");
    case ThemeId::LightGold: return QStringLiteral("Light Gold");
    case ThemeId::System: return QCoreApplication::translate("LeoRadar", "Sistem");
    }
    return {};
}

DesignTokens::Palette ThemeManager::currentPalette()
{
    return resolvedPalette(savedTheme());
}
