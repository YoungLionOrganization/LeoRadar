#include "design_tokens.h"

#include <QFile>
#include <QHash>
#include <QStringList>

QString DesignTokens::styleSheet()
{
    // Keep module order deterministic: base -> navigation -> controls -> data views.
    const QStringList modules{
        QStringLiteral(":/styles/dark/base.qss"),
        QStringLiteral(":/styles/dark/navigation.qss"),
        QStringLiteral(":/styles/dark/controls.qss"),
        QStringLiteral(":/styles/dark/data-views.qss")
    };

    QString style;
    for (const QString &resourcePath : modules) {
        QFile file(resourcePath);
        if (!file.open(QIODevice::ReadOnly))
            return {};
        style += QString::fromUtf8(file.readAll());
        style += QLatin1Char('\n');
    }

    const QHash<QString, QString> tokens{
        {QStringLiteral("@COLOR_00@"), QStringLiteral("#0B0C0A")},
        {QStringLiteral("@COLOR_01@"), QStringLiteral("#15140F")},
        {QStringLiteral("@COLOR_02@"), QStringLiteral("#8A641F")},
        {QStringLiteral("@COLOR_03@"), QStringLiteral("#11110D")},
        {QStringLiteral("@COLOR_04@"), QStringLiteral("#14140F")},
        {QStringLiteral("@COLOR_05@"), QStringLiteral("#17160F")},
        {QStringLiteral("@COLOR_06@"), QStringLiteral("#29200F")},
        {QStringLiteral("@COLOR_07@"), QStringLiteral("#1D190F")},
        {QStringLiteral("@COLOR_08@"), QStringLiteral("#19180F")},
        {QStringLiteral("@COLOR_09@"), QStringLiteral("#A87922")},
        {QStringLiteral("@COLOR_10@"), QStringLiteral("#1B1A14")},
        {QStringLiteral("@COLOR_11@"), QStringLiteral("#1D1A12")},
        {QStringLiteral("@COLOR_12@"), QStringLiteral("#3A2B12")},
        {QStringLiteral("@COLOR_13@"), QStringLiteral("#493510")},
        {QStringLiteral("@COLOR_14@"), QStringLiteral("#6F4D16")},
        {QStringLiteral("@COLOR_15@"), QStringLiteral("#252014")},
        {QStringLiteral("@COLOR_16@"), QStringLiteral("#282216")},
        {QStringLiteral("@COLOR_17@"), QStringLiteral("#302716")},
        {QStringLiteral("@COLOR_18@"), QStringLiteral("#C18B2C")},
        {QStringLiteral("@COLOR_19@"), QStringLiteral("#332A18")},
        {QStringLiteral("@COLOR_20@"), QStringLiteral("#70521D")},
        {QStringLiteral("@COLOR_21@"), QStringLiteral("#302A1C")},
        {QStringLiteral("@COLOR_22@"), QStringLiteral("#3A2F1B")},
        {QStringLiteral("@COLOR_23@"), QStringLiteral("#D6A84B")},
        {QStringLiteral("@COLOR_24@"), QStringLiteral("#393020")},
        {QStringLiteral("@COLOR_25@"), QStringLiteral("#3B321F")},
        {QStringLiteral("@COLOR_26@"), QStringLiteral("#4D3C1F")},
        {QStringLiteral("@COLOR_27@"), QStringLiteral("#4A3B20")},
        {QStringLiteral("@COLOR_28@"), QStringLiteral("#514329")},
        {QStringLiteral("@COLOR_29@"), QStringLiteral("#665127")},
        {QStringLiteral("@COLOR_30@"), QStringLiteral("#E0B653")},
        {QStringLiteral("@COLOR_31@"), QStringLiteral("#80652E")},
        {QStringLiteral("@COLOR_32@"), QStringLiteral("#79602A")},
        {QStringLiteral("@COLOR_33@"), QStringLiteral("#8A6D31")},
        {QStringLiteral("@COLOR_34@"), QStringLiteral("#92753A")},
        {QStringLiteral("@COLOR_35@"), QStringLiteral("#F0C96A")},
        {QStringLiteral("@COLOR_36@"), QStringLiteral("#8C8067")},
        {QStringLiteral("@COLOR_37@"), QStringLiteral("#A39478")},
        {QStringLiteral("@COLOR_38@"), QStringLiteral("#B3A27E")},
        {QStringLiteral("@COLOR_39@"), QStringLiteral("#C1A96F")},
        {QStringLiteral("@COLOR_40@"), QStringLiteral("#C8B98F")},
        {QStringLiteral("@COLOR_41@"), QStringLiteral("#D0C4A6")},
        {QStringLiteral("@COLOR_42@"), QStringLiteral("#D8C79D")},
        {QStringLiteral("@COLOR_43@"), QStringLiteral("#E4D4AE")},
        {QStringLiteral("@COLOR_44@"), QStringLiteral("#E8DFC8")},
        {QStringLiteral("@COLOR_45@"), QStringLiteral("#E9E1CF")},
        {QStringLiteral("@COLOR_46@"), QStringLiteral("#F4EAD2")},
        {QStringLiteral("@COLOR_47@"), QStringLiteral("#F7EFD9")},
        {QStringLiteral("@COLOR_48@"), QStringLiteral("#FFF8E8")},
        {QStringLiteral("@PX_00@"), QStringLiteral("13px")},
        {QStringLiteral("@PX_01@"), QStringLiteral("21px")},
        {QStringLiteral("@PX_02@"), QStringLiteral("2px")},
        {QStringLiteral("@PX_03@"), QStringLiteral("1px")},
        {QStringLiteral("@PX_04@"), QStringLiteral("9px")},
        {QStringLiteral("@PX_05@"), QStringLiteral("12px")},
        {QStringLiteral("@PX_06@"), QStringLiteral("34px")},
        {QStringLiteral("@PX_07@"), QStringLiteral("10px")},
        {QStringLiteral("@PX_08@"), QStringLiteral("1.25px")},
        {QStringLiteral("@PX_09@"), QStringLiteral("25px")},
        {QStringLiteral("@PX_10@"), QStringLiteral("30px")},
        {QStringLiteral("@PX_11@"), QStringLiteral("11px")},
        {QStringLiteral("@PX_12@"), QStringLiteral("8px")},
        {QStringLiteral("@PX_13@"), QStringLiteral("1.4px")},
        {QStringLiteral("@PX_14@"), QStringLiteral("19px")},
        {QStringLiteral("@PX_15@"), QStringLiteral("20px")},
        {QStringLiteral("@PX_16@"), QStringLiteral("14px")},
        {QStringLiteral("@PX_17@"), QStringLiteral("5px")},
        {QStringLiteral("@PX_18@"), QStringLiteral("3px")},
        {QStringLiteral("@PX_19@"), QStringLiteral("22px")},
        {QStringLiteral("@PX_20@"), QStringLiteral("28px")},
        {QStringLiteral("@PX_21@"), QStringLiteral("4px")},
        {QStringLiteral("@PX_22@"), QStringLiteral("17px")},
        {QStringLiteral("@PX_23@"), QStringLiteral("7px")},
        {QStringLiteral("@PX_24@"), QStringLiteral("6px")}
    };
    for (auto it = tokens.cbegin(); it != tokens.cend(); ++it)
        style.replace(it.key(), it.value());
    return style;
}

QString DesignTokens::successColor()
{
    return QStringLiteral("#79B98B");
}

QString DesignTokens::secondaryTextColor()
{
    return QStringLiteral("#D0C4A6");
}
