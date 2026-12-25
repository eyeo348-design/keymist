#include "keymist/ui/Icons.h"

#include "keymist/ui/Theme.h"

#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPolygonF>
#include <QRectF>

#include <utility>

namespace
{

using keymist::ui::IconName;
using keymist::ui::darkThemeColors;

void drawIcon(QPainter &painter, IconName name)
{
    const auto colors = darkThemeColors();
    const QColor surface = colors.lightSurface;
    const QColor lightBlue = colors.lightBlue;
    const QColor cyan = colors.cyan;
    const QColor primary = colors.primaryBlue;

    QPen line(surface, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    QPen accent(cyan, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    QPen blue(lightBlue, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);

    painter.setRenderHint(QPainter::Antialiasing, true);

    switch (name)
    {
    case IconName::Application:
    {
        painter.setPen(QPen(lightBlue, 1.2));
        painter.setBrush(primary);
        painter.drawRoundedRect(QRectF(1.5, 1.5, 21.0, 21.0), 5.0, 5.0);

        painter.setPen(QPen(surface, 2.3, Qt::SolidLine, Qt::RoundCap,
                            Qt::RoundJoin));
        painter.drawLine(QPointF(7.0, 6.0), QPointF(7.0, 18.0));
        painter.drawLine(QPointF(7.0, 12.0), QPointF(15.5, 6.0));
        painter.drawLine(QPointF(7.0, 12.0), QPointF(15.5, 18.0));

        painter.setPen(Qt::NoPen);
        painter.setBrush(cyan);
        painter.drawEllipse(QPointF(17.5, 7.0), 1.8, 1.8);
        break;
    }
    case IconName::NewProject:
    {
        painter.setPen(line);
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(5.0, 3.5, 12.5, 17.0), 2.0, 2.0);
        painter.setPen(QPen(lightBlue, 1.4));
        painter.drawLine(QPointF(8.0, 8.0), QPointF(14.0, 8.0));
        painter.drawLine(QPointF(8.0, 11.0), QPointF(12.0, 11.0));

        painter.setPen(accent);
        painter.drawLine(QPointF(17.0, 15.0), QPointF(17.0, 21.0));
        painter.drawLine(QPointF(14.0, 18.0), QPointF(20.0, 18.0));
        break;
    }
    case IconName::OpenProject:
    {
        painter.setPen(blue);
        painter.setBrush(Qt::NoBrush);
        QPainterPath folder;
        folder.moveTo(3.0, 7.0);
        folder.lineTo(9.0, 7.0);
        folder.lineTo(11.0, 9.0);
        folder.lineTo(21.0, 9.0);
        folder.lineTo(21.0, 19.0);
        folder.lineTo(3.0, 19.0);
        folder.closeSubpath();
        painter.drawPath(folder);

        painter.setPen(accent);
        painter.drawLine(QPointF(7.0, 13.0), QPointF(17.0, 13.0));
        painter.drawLine(QPointF(14.0, 10.0), QPointF(17.0, 13.0));
        painter.drawLine(QPointF(14.0, 16.0), QPointF(17.0, 13.0));
        break;
    }
    case IconName::Save:
    {
        painter.setPen(line);
        painter.setBrush(Qt::NoBrush);
        QPainterPath disk;
        disk.moveTo(4.0, 4.0);
        disk.lineTo(17.0, 4.0);
        disk.lineTo(20.0, 7.0);
        disk.lineTo(20.0, 20.0);
        disk.lineTo(4.0, 20.0);
        disk.closeSubpath();
        painter.drawPath(disk);

        painter.setPen(QPen(lightBlue, 1.5));
        painter.drawRect(QRectF(8.0, 4.0, 7.0, 5.0));
        painter.setPen(accent);
        painter.drawRect(QRectF(7.5, 13.0, 9.0, 7.0));
        break;
    }
    case IconName::Undo:
    {
        painter.setPen(blue);
        painter.setBrush(Qt::NoBrush);
        QPainterPath path;
        path.moveTo(9.0, 6.5);
        path.lineTo(5.0, 10.5);
        path.lineTo(9.0, 14.5);
        path.moveTo(5.0, 10.5);
        path.cubicTo(13.0, 10.5, 19.5, 12.5, 19.5, 19.0);
        painter.drawPath(path);

        painter.setPen(accent);
        painter.drawLine(QPointF(9.0, 6.5), QPointF(5.0, 10.5));
        painter.drawLine(QPointF(5.0, 10.5), QPointF(9.0, 14.5));
        break;
    }
    case IconName::Redo:
    {
        painter.setPen(blue);
        painter.setBrush(Qt::NoBrush);
        QPainterPath path;
        path.moveTo(15.0, 6.5);
        path.lineTo(19.0, 10.5);
        path.lineTo(15.0, 14.5);
        path.moveTo(19.0, 10.5);
        path.cubicTo(11.0, 10.5, 4.5, 12.5, 4.5, 19.0);
        painter.drawPath(path);

        painter.setPen(accent);
        painter.drawLine(QPointF(15.0, 6.5), QPointF(19.0, 10.5));
        painter.drawLine(QPointF(19.0, 10.5), QPointF(15.0, 14.5));
        break;
    }
    case IconName::Selection:
    {
        QPolygonF pointer;
        pointer << QPointF(6.0, 3.0) << QPointF(6.0, 19.0)
                << QPointF(10.2, 15.0) << QPointF(13.2, 21.0)
                << QPointF(15.8, 19.8) << QPointF(12.8, 14.2)
                << QPointF(18.2, 14.0);

        painter.setPen(QPen(surface, 1.4, Qt::SolidLine, Qt::RoundCap,
                            Qt::RoundJoin));
        painter.setBrush(lightBlue);
        painter.drawPolygon(pointer);
        break;
    }
    case IconName::Move:
    {
        painter.setPen(line);
        painter.drawLine(QPointF(12.0, 4.0), QPointF(12.0, 20.0));
        painter.drawLine(QPointF(4.0, 12.0), QPointF(20.0, 12.0));

        painter.setPen(accent);
        painter.drawLine(QPointF(9.0, 7.0), QPointF(12.0, 4.0));
        painter.drawLine(QPointF(15.0, 7.0), QPointF(12.0, 4.0));
        painter.drawLine(QPointF(9.0, 17.0), QPointF(12.0, 20.0));
        painter.drawLine(QPointF(15.0, 17.0), QPointF(12.0, 20.0));
        painter.drawLine(QPointF(7.0, 9.0), QPointF(4.0, 12.0));
        painter.drawLine(QPointF(7.0, 15.0), QPointF(4.0, 12.0));
        painter.drawLine(QPointF(17.0, 9.0), QPointF(20.0, 12.0));
        painter.drawLine(QPointF(17.0, 15.0), QPointF(20.0, 12.0));
        break;
    }
    case IconName::Split:
    {
        painter.setPen(blue);
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(3.5, 5.0, 6.5, 14.0), 1.5, 1.5);
        painter.drawRoundedRect(QRectF(14.0, 5.0, 6.5, 14.0), 1.5, 1.5);

        painter.setPen(QPen(cyan, 1.7, Qt::DashLine, Qt::FlatCap));
        painter.drawLine(QPointF(12.0, 2.5), QPointF(12.0, 21.5));
        break;
    }
    case IconName::MediaLibrary:
    {
        painter.setPen(blue);
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(3.0, 5.0, 18.0, 14.0), 2.0, 2.0);

        painter.setPen(QPen(lightBlue, 1.2));
        painter.drawLine(QPointF(6.5, 5.0), QPointF(6.5, 19.0));
        painter.drawLine(QPointF(17.5, 5.0), QPointF(17.5, 19.0));

        painter.setPen(Qt::NoPen);
        painter.setBrush(cyan);
        QPolygonF play;
        play << QPointF(10.0, 9.0) << QPointF(15.0, 12.0)
             << QPointF(10.0, 15.0);
        painter.drawPolygon(play);
        break;
    }
    case IconName::PreviewMonitor:
    {
        painter.setPen(blue);
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(3.0, 4.0, 18.0, 12.5), 2.0, 2.0);

        painter.setPen(QPen(lightBlue, 1.7));
        painter.drawLine(QPointF(12.0, 16.5), QPointF(12.0, 20.0));
        painter.drawLine(QPointF(8.5, 20.0), QPointF(15.5, 20.0));

        painter.setPen(Qt::NoPen);
        painter.setBrush(cyan);
        QPolygonF play;
        play << QPointF(10.0, 7.5) << QPointF(15.0, 10.25)
             << QPointF(10.0, 13.0);
        painter.drawPolygon(play);
        break;
    }
    case IconName::Properties:
    {
        painter.setPen(QPen(lightBlue, 1.5));
        painter.drawLine(QPointF(4.0, 6.5), QPointF(20.0, 6.5));
        painter.drawLine(QPointF(4.0, 12.0), QPointF(20.0, 12.0));
        painter.drawLine(QPointF(4.0, 17.5), QPointF(20.0, 17.5));

        painter.setPen(Qt::NoPen);
        painter.setBrush(cyan);
        painter.drawEllipse(QPointF(9.0, 6.5), 2.2, 2.2);
        painter.drawEllipse(QPointF(15.0, 12.0), 2.2, 2.2);
        painter.drawEllipse(QPointF(7.5, 17.5), 2.2, 2.2);
        break;
    }
    case IconName::Timeline:
    {
        painter.setPen(QPen(lightBlue, 1.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(3.5, 4.5, 17.0, 4.0), 1.0, 1.0);
        painter.drawRoundedRect(QRectF(3.5, 10.0, 17.0, 4.0), 1.0, 1.0);
        painter.drawRoundedRect(QRectF(3.5, 15.5, 17.0, 4.0), 1.0, 1.0);

        painter.setPen(Qt::NoPen);
        painter.setBrush(cyan);
        painter.drawRoundedRect(QRectF(5.0, 5.6, 6.0, 1.8), 0.9, 0.9);
        painter.drawRoundedRect(QRectF(12.0, 11.1, 7.0, 1.8), 0.9, 0.9);
        painter.drawRoundedRect(QRectF(5.0, 16.6, 10.0, 1.8), 0.9, 0.9);
        break;
    }
    }
}

QPixmap renderIcon(IconName name, int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.scale(static_cast<qreal>(size) / 24.0,
                  static_cast<qreal>(size) / 24.0);
    drawIcon(painter, name);
    painter.end();

    return pixmap;
}

} // namespace

namespace keymist::ui
{

QIcon icon(IconName name)
{
    QIcon result;

    for (const int size : {16, 24, 32, 48, 64})
    {
        result.addPixmap(renderIcon(name, size));
    }

    return result;
}

QIcon iconFromName(std::string_view name)
{
    if (name == "application")
    {
        return icon(IconName::Application);
    }

    if (name == "new-project")
    {
        return icon(IconName::NewProject);
    }

    if (name == "open-project")
    {
        return icon(IconName::OpenProject);
    }

    if (name == "save")
    {
        return icon(IconName::Save);
    }

    if (name == "undo")
    {
        return icon(IconName::Undo);
    }

    if (name == "redo")
    {
        return icon(IconName::Redo);
    }

    if (name == "selection")
    {
        return icon(IconName::Selection);
    }

    if (name == "move")
    {
        return icon(IconName::Move);
    }

    if (name == "split")
    {
        return icon(IconName::Split);
    }

    if (name == "media-library")
    {
        return icon(IconName::MediaLibrary);
    }

    if (name == "preview-monitor")
    {
        return icon(IconName::PreviewMonitor);
    }

    if (name == "properties")
    {
        return icon(IconName::Properties);
    }

    if (name == "timeline")
    {
        return icon(IconName::Timeline);
    }

    return {};
}

} // namespace keymist::ui
