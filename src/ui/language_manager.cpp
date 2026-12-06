#include "language_manager.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStringList>
#include <cstring>
#include <QApplication>
#include <QAction>
#include <QComboBox>
#include <QLabel>
#include <QListWidget>
#include <QLineEdit>
#include <QLocale>
#include <QPointer>
#include <QStandardItemModel>
#include <QTabWidget>
#include <QVariant>
#include <utility>

namespace {
constexpr auto LanguageKey = "appearance/language";

bool supported(const QString &value)
{
    return value == QStringLiteral("system") || value == QStringLiteral("tr")
        || value == QStringLiteral("en") || value == QStringLiteral("az")
        || value == QStringLiteral("de") || value == QStringLiteral("ru");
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
    if (code == QStringLiteral("tr") || code == QStringLiteral("az")
        || code == QStringLiteral("de") || code == QStringLiteral("ru"))
        return code;
    return QStringLiteral("en");
}

bool LanguageManager::loadLanguage(const QString &language)
{
    if (language == QStringLiteral("tr")) {
        QWriteLocker lock(&m_lock);
        m_messages = {};
        return true;
    }
    if (!supported(language) || language == QStringLiteral("system"))
        return false;

    QFile file(QStringLiteral(":/leoradar/i18n/%1.json").arg(language));
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return false;
    if (document.object().isEmpty())
        return false;
    QHash<QString, QString> messages;
    const auto object = document.object();
    for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
        if (!it.value().isString() || it.value().toString().trimmed().isEmpty())
            return false;
        messages.insert(it.key(), it.value().toString());
    }
    if (messages.isEmpty())
        return false;

    QWriteLocker lock(&m_lock);
    m_messages = std::move(messages);
    return true;
}

bool LanguageManager::isEmpty() const
{
    QReadLocker lock(&m_lock);
    return m_messages.isEmpty();
}

QString LanguageManager::translate(const char *context, const char *sourceText,
                                   const char *, int) const
{
    if (!context || !sourceText || std::strcmp(context, "LeoRadar") != 0)
        return {};
    QReadLocker lock(&m_lock);
    return m_messages.value(QString::fromUtf8(sourceText));
}

void LanguageManager::captureUi(QWidget *root)
{
    m_bindings.clear();
    // Only known source strings are captured, never user-entered data.
    QFile catalog(QStringLiteral(":/leoradar/i18n/en.json"));
    if (!catalog.open(QIODevice::ReadOnly))
        return;
    const auto keys = QJsonDocument::fromJson(catalog.readAll()).object();
    const auto bind = [this, &keys](QObject *owner,
                                  std::function<QString()> read,
                                  std::function<void(const QString &)> write) {
        const QString source = read();
        if (source.isEmpty() || !keys.contains(source))
            return;
        const QPointer<QObject> guard(owner);
        m_bindings.emplace_back([guard, source, read, write, last = source]() mutable {
            if (!guard)
                return;
            const QString translated = QCoreApplication::translate(
                "LeoRadar", source.toUtf8().constData());
            // Dynamic values are handled by their owning page, not overwritten.
            if (read() == last)
                write(translated);
            last = translated;
        });
    };

    QList<QObject *> objects = root->findChildren<QObject *>();
    objects.prepend(root);
    for (auto *object : objects) {
        if (qobject_cast<QWidget *>(object) || qobject_cast<QAction *>(object)) {
            for (const char *property : {"text", "title", "toolTip", "statusTip",
                                          "whatsThis", "accessibleName",
                                          "accessibleDescription", "placeholderText"}) {
                // A line edit's text is user data, not interface copy.
                if (qobject_cast<QLineEdit *>(object) && qstrcmp(property, "text") == 0)
                    continue;
                bind(object, [object, property] { return object->property(property).toString(); },
                     [object, property](const QString &text) { object->setProperty(property, text); });
            }
        }
        if (auto *combo = qobject_cast<QComboBox *>(object)) {
            for (int i = 0; i < combo->count(); ++i)
                bind(combo, [combo, i] { return combo->itemText(i); },
                     [combo, i](const QString &text) { combo->setItemText(i, text); });
        }
        if (auto *list = qobject_cast<QListWidget *>(object)) {
            for (int i = 0; i < list->count(); ++i) {
                bind(list, [list, i] { return list->item(i)->text(); },
                     [list, i](const QString &text) { list->item(i)->setText(text); });
                bind(list, [list, i] { return list->item(i)->toolTip(); },
                     [list, i](const QString &text) { list->item(i)->setToolTip(text); });
            }
        }
        if (auto *tabs = qobject_cast<QTabWidget *>(object)) {
            for (int i = 0; i < tabs->count(); ++i)
                bind(tabs, [tabs, i] { return tabs->tabText(i); },
                     [tabs, i](const QString &text) { tabs->setTabText(i, text); });
        }
        if (auto *model = qobject_cast<QStandardItemModel *>(object)) {
            for (int i = 0; i < model->columnCount(); ++i)
                bind(model, [model, i] { return model->headerData(i, Qt::Horizontal).toString(); },
                     [model, i](const QString &text) { model->setHeaderData(i, Qt::Horizontal, text); });
        }
    }
}

bool LanguageManager::applyPreference(const QString &preference)
{
    if (!supported(preference))
        return false;
    const QString language = resolveLanguage(preference, QLocale::system().name());
    // Load atomically: a failed catalog leaves the current language intact.
    if (!loadLanguage(language))
        return false;
    qApp->removeTranslator(this);
    if (!isEmpty())
        qApp->installTranslator(this);
    saveLanguage(preference);
    QLocale::setDefault(QLocale(language));
    for (const auto &binding : m_bindings)
        binding();
    return true;
}
