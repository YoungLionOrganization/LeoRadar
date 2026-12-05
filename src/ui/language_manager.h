#pragma once

#include <QHash>
#include <QString>
#include <QTranslator>
#include <QReadWriteLock>
#include <functional>
#include <vector>

class QWidget;

// An embedded UTF-8 catalog translator. The original Turkish strings are the fallback.
class LanguageManager final : public QTranslator
{
public:
    static QString savedLanguage();
    static void saveLanguage(const QString &language);
    static QString resolveLanguage(const QString &preference, const QString &systemLocale);

    // Capture the Turkish source strings before installing a translator.
    void captureUi(QWidget *root);
    bool applyPreference(const QString &preference);
    bool loadLanguage(const QString &language);
    bool isEmpty() const override;
    QString translate(const char *context, const char *sourceText,
                      const char *disambiguation = nullptr, int n = -1) const override;

private:
    QHash<QString, QString> m_messages;
    mutable QReadWriteLock m_lock;
    std::vector<std::function<void()>> m_bindings;
};
