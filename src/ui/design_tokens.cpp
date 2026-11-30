#include "design_tokens.h"

#include <QFile>
#include <QHash>

QString DesignTokens::styleSheet()
{
    QFile file(QStringLiteral(":/styles/dark.qss"));
    if (!file.open(QIODevice::ReadOnly))
        return {};

    QString style = QString::fromUtf8(file.readAll());
    const QHash<QString, QString> tokens{
        {QStringLiteral("@FONT_FAMILY@"), QStringLiteral("\\"Inter\\", \\"Noto Sans\\", sans-serif")},
        {QStringLiteral("@COLOR_00@"), QStringLiteral("#0D1520")},
        {QStringLiteral("@COLOR_01@"), QStringLiteral("#0F1925")},
        {QStringLiteral("@COLOR_02@"), QStringLiteral("#105D91")},
        {QStringLiteral("@COLOR_03@"), QStringLiteral("#111C2B")},
        {QStringLiteral("@COLOR_04@"), QStringLiteral("#121E2B")},
        {QStringLiteral("@COLOR_05@"), QStringLiteral("#141F2D")},
        {QStringLiteral("@COLOR_06@"), QStringLiteral("#142536")},
        {QStringLiteral("@COLOR_07@"), QStringLiteral("#152638")},
        {QStringLiteral("@COLOR_08@"), QStringLiteral("#162433")},
        {QStringLiteral("@COLOR_09@"), QStringLiteral("#1678B7")},
        {QStringLiteral("@COLOR_10@"), QStringLiteral("#172331")},
        {QStringLiteral("@COLOR_11@"), QStringLiteral("#172535")},
        {QStringLiteral("@COLOR_12@"), QStringLiteral("#173B5B")},
        {QStringLiteral("@COLOR_13@"), QStringLiteral("#17466B")},
        {QStringLiteral("@COLOR_14@"), QStringLiteral("#176FA8")},
        {QStringLiteral("@COLOR_15@"), QStringLiteral("#1B2B3B")},
        {QStringLiteral("@COLOR_16@"), QStringLiteral("#1C2C3C")},
        {QStringLiteral("@COLOR_17@"), QStringLiteral("#1C3042")},
        {QStringLiteral("@COLOR_18@"), QStringLiteral("#218ACB")},
        {QStringLiteral("@COLOR_19@"), QStringLiteral("#243548")},
        {QStringLiteral("@COLOR_20@"), QStringLiteral("#24577D")},
        {QStringLiteral("@COLOR_21@"), QStringLiteral("#263748")},
        {QStringLiteral("@COLOR_22@"), QStringLiteral("#263B50")},
        {QStringLiteral("@COLOR_23@"), QStringLiteral("#2796DC")},
        {QStringLiteral("@COLOR_24@"), QStringLiteral("#293849")},
        {QStringLiteral("@COLOR_25@"), QStringLiteral("#293B4D")},
        {QStringLiteral("@COLOR_26@"), QStringLiteral("#29465E")},
        {QStringLiteral("@COLOR_27@"), QStringLiteral("#2A3C4E")},
        {QStringLiteral("@COLOR_28@"), QStringLiteral("#34495D")},
        {QStringLiteral("@COLOR_29@"), QStringLiteral("#36536D")},
        {QStringLiteral("@COLOR_30@"), QStringLiteral("#36A5EA")},
        {QStringLiteral("@COLOR_31@"), QStringLiteral("#3A6687")},
        {QStringLiteral("@COLOR_32@"), QStringLiteral("#405970")},
        {QStringLiteral("@COLOR_33@"), QStringLiteral("#45627B")},
        {QStringLiteral("@COLOR_34@"), QStringLiteral("#49647D")},
        {QStringLiteral("@COLOR_35@"), QStringLiteral("#53B9FF")},
        {QStringLiteral("@COLOR_36@"), QStringLiteral("#65798D")},
        {QStringLiteral("@COLOR_37@"), QStringLiteral("#71869A")},
        {QStringLiteral("@COLOR_38@"), QStringLiteral("#7F93A7")},
        {QStringLiteral("@COLOR_39@"), QStringLiteral("#8298AD")},
        {QStringLiteral("@COLOR_40@"), QStringLiteral("#91A6BA")},
        {QStringLiteral("@COLOR_41@"), QStringLiteral("#9FB1C3")},
        {QStringLiteral("@COLOR_42@"), QStringLiteral("#A7B8C9")},
        {QStringLiteral("@COLOR_43@"), QStringLiteral("#D6E3EF")},
        {QStringLiteral("@COLOR_44@"), QStringLiteral("#DCE7F1")},
        {QStringLiteral("@COLOR_45@"), QStringLiteral("#E6EDF5")},
        {QStringLiteral("@COLOR_46@"), QStringLiteral("#F3F7FC")},
        {QStringLiteral("@COLOR_47@"), QStringLiteral("#F4F8FC")},
        {QStringLiteral("@COLOR_48@"), QStringLiteral("#FFFFFF")},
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
