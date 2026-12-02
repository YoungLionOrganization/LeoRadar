#include "language_manager.h"

#include <QFile>
#include <QJsonDocument>
#include <QSettings>
#include <QStringList>
#include <cstring>

namespace {
constexpr auto LanguageKey = "appearance/language";

bool supported(const QString &value)
{
    return value == QStringLiteral("system") || value == QStringLiteral("tr")
        || value == QStringLiteral("en") || value == QStringLiteral("az");
}
}

QString LanguageManager::savedLanguage()
{
    const auto value = QSettings().value(QLatin1String(LanguageKey),
                                          QStringLiteral("tr")).toString();
    return supported(value) ? value : QStringLiteral("tr");
}

void LanguageManager::saveLanguage(const QString &language)
{
    if (supported(language))
        QSettings().setValue(QLatin1String(LanguageKey), language);
}

QString LanguageManager::resolveLanguage(const QString &preference, const QString &systemLocale)
{
    if (preference != QStringLiteral("system"))
        return supported(preference) ? preference : QStringLiteral("tr");

    const auto code = systemLocale.toLower().replace('-', '_').section('_', 0, 0);
    if (code == QStringLiteral("tr") || code == QStringLiteral("az"))
        return code;
    return QStringLiteral("en");
}

bool LanguageManager::loadLanguage(const QString &language)
{
    m_messages = {};
    if (language == QStringLiteral("tr"))
        return true;
    if (language != QStringLiteral("en") && language != QStringLiteral("az"))
        return false;

    QFile file(QStringLiteral(":/i18n/%1.json").arg(language));
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return false;
    m_messages = document.object();
    return !m_messages.isEmpty();
}

bool LanguageManager::isEmpty() const
{
    return m_messages.isEmpty();
}

QString LanguageManager::translate(const char *context, const char *sourceText,
                                   const char *, int) const
{
    if (!context || !sourceText || std::strcmp(context, "LeoRadar") != 0)
        return {};
    return m_messages.value(QString::fromUtf8(sourceText)).toString();
}
