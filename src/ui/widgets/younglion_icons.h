#pragma once
#include <QColor>
#include <QFile>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QPixmapCache>
#include <array>
#include <QSvgRenderer>

// Vendored SVGs inherit currentColor in a browser; resolve explicitly in Qt.
inline QIcon youngLionIcon(const QString &id, const QColor &color = QColor("#A78130"))
{
    // Shared, bounded Qt pixmap cache: identical device types/colors reuse
    // SVG rasterizations across nodes and views, including high-DPI variants.
    const QString prefix=QStringLiteral("leoradar:younglion:")+id+QLatin1Char(':')+color.name();
    const auto key=[&prefix](int scale) { return prefix+QLatin1Char(':')+QString::number(scale); };
    std::array<QPixmap,3> cached;
    bool complete=true;
    for(int scale=1;scale<=3;++scale) {
        if(!QPixmapCache::find(key(scale),&cached[scale-1])) complete=false;
    }
    if(complete) {
        QIcon icon;
        for(const auto &pixmap:cached) icon.addPixmap(pixmap);
        return icon;
    }
    QFile file(QStringLiteral(":/younglion/") + id + QStringLiteral(".svg"));
    if (!file.open(QIODevice::ReadOnly)) return {};
    auto svg = file.readAll();
    svg.replace("currentColor", color.name().toUtf8());
    QSvgRenderer renderer(svg);
    if (!renderer.isValid()) return {};
    QIcon icon;
    for (int scale : {1, 2, 3}) {
        if(!cached[scale-1].isNull()) {
            icon.addPixmap(cached[scale-1]);
            continue;
        }
        QPixmap pixmap(24 * scale, 24 * scale);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        renderer.render(&painter);
        painter.end();
        pixmap.setDevicePixelRatio(scale);
        QPixmapCache::insert(key(scale),pixmap);
        icon.addPixmap(pixmap);
    }
    return icon;
}
