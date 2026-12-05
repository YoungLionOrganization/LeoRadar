#include "language_manager.h"

#include <QApplication>
#include <QComboBox>
#include <QFile>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QStandardItemModel>
#include <QTemporaryDir>
#include <QWidget>
#include <QtTest>

class LanguageManagerTests final : public QObject
{
    Q_OBJECT
private slots:
    void switchesExistingWidgetsAndPreservesData()
    {
        QTemporaryDir settings;
        QVERIFY(settings.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        QCoreApplication::setOrganizationName("LeoRadarTests");
        QCoreApplication::setApplicationName("LanguageManagerTests");
        LanguageManager manager;
        QWidget root;
        QLabel label("Ayarlar", &root);
        QPushButton button("Taramayı başlat", &root);
        QLineEdit edit(&root);
        edit.setPlaceholderText("IP, ana makine adı, MAC veya üretici ara…");
        edit.setText("Ayarlar"); // User-entered data is not a translation key.
        QComboBox combo(&root);
        combo.addItem("Tüm durumlar", "");
        combo.addItem("Çevrimiçi", "online");
        combo.setCurrentIndex(1);
        QStandardItemModel model(0, 1, &root);
        model.setHorizontalHeaderLabels({"DURUM"});

        manager.captureUi(&root);
        QVERIFY(manager.applyPreference("en"));
        QCOMPARE(label.text(), QStringLiteral("Settings"));
        QCOMPARE(button.text(), QStringLiteral("Start scan"));
        QCOMPARE(combo.itemText(1), QStringLiteral("Online"));
        QCOMPARE(combo.currentData().toString(), QStringLiteral("online"));
        QCOMPARE(combo.currentIndex(), 1);
        QCOMPARE(model.headerData(0, Qt::Horizontal).toString(), QStringLiteral("STATUS"));
        QCOMPARE(edit.text(), QStringLiteral("Ayarlar"));
        QVERIFY(manager.applyPreference("de"));
        QCOMPARE(label.text(), QStringLiteral("Einstellungen"));
        QVERIFY(manager.applyPreference("ru"));
        QCOMPARE(label.text(), QStringLiteral("Настройки"));
        QVERIFY(manager.applyPreference("az"));
        QVERIFY(manager.applyPreference("tr"));
        QCOMPARE(label.text(), QStringLiteral("Ayarlar"));
        QCOMPARE(button.text(), QStringLiteral("Taramayı başlat"));
        QCOMPARE(edit.text(), QStringLiteral("Ayarlar"));
        QCOMPARE(LanguageManager::savedLanguage(), QStringLiteral("tr"));
        QVERIFY(!manager.applyPreference("invalid"));
        QCOMPARE(label.text(), QStringLiteral("Ayarlar"));
    }

    void catalogsCoverEveryEnglishKey()
    {
        QFile english(":/leoradar/i18n/en.json");
        QVERIFY(english.open(QIODevice::ReadOnly));
        const auto reference = QJsonDocument::fromJson(english.readAll()).object();
        QVERIFY(!reference.isEmpty());
        for (const auto &locale : {"az", "de", "ru"}) {
            const QString localeName = QString::fromLatin1(locale);
            QFile file(QString(":/leoradar/i18n/%1.json").arg(localeName));
            QVERIFY2(file.open(QIODevice::ReadOnly),
                     qPrintable(QString("Cannot open embedded %1 catalog").arg(localeName)));

            QJsonParseError parseError;
            const auto translatedDocument = QJsonDocument::fromJson(file.readAll(), &parseError);
            QVERIFY2(parseError.error == QJsonParseError::NoError,
                     qPrintable(QString("%1 catalog JSON error: %2")
                                    .arg(localeName, parseError.errorString())));
            QVERIFY2(translatedDocument.isObject(),
                     qPrintable(QString("%1 catalog is not a JSON object").arg(localeName)));

            const auto translated = translatedDocument.object();
            QCOMPARE(translated.keys(), reference.keys());
            for (auto it = translated.constBegin(); it != translated.constEnd(); ++it) {
                const auto value = it.value();
                QVERIFY2(value.isString(),
                         qPrintable(QString("%1 translation is not a string: %2 (type %3)")
                                        .arg(localeName, it.key())
                                        .arg(static_cast<int>(value.type()))));
                QVERIFY2(!value.toString().trimmed().isEmpty(),
                         qPrintable(QString("%1 translation is empty: %2")
                                        .arg(localeName, it.key())));
            }
        }
        LanguageManager manager;
        QVERIFY(manager.loadLanguage("az"));
        QCOMPARE(manager.translate("LeoRadar",
                                   "%1 kayıt · Geçmişi görmek için zaman çizelgesini kullanın."),
                 QStringLiteral("%1 qeyd · Tarixçəni görmək üçün zaman xəttindən istifadə edin."));
        QCOMPARE(LanguageManager::resolveLanguage("system", "de_DE"), QStringLiteral("de"));
        QCOMPARE(LanguageManager::resolveLanguage("system", "ru_RU"), QStringLiteral("ru"));
        QCOMPARE(LanguageManager::resolveLanguage("system", "ja_JP"), QStringLiteral("en"));
    }
};

QTEST_MAIN(LanguageManagerTests)
#include "test_language_manager.moc"
