#pragma once

#include <QJsonObject>
#include <QString>
#include <QTranslator>

// An embedded UTF-8 catalog translator. The original Turkish strings are the fallback.
class LanguageManager final : public QTranslator
{
public:
    static QString savedLanguage();
    static void saveLanguage(const QString &language);
    static QString resolveLanguage(const QString &preference, const QString &systemLocale);

    bool loadLanguage(const QString &language);
    bool isEmpty() const override;
    QString translate(const char *context, const char *sourceText,
                      const char *disambiguation = nullptr, int n = -1) const override;

private:
    QJsonObject m_messages;
};
