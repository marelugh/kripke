#include "transitionitem.h"

#include <QGraphicsSceneHoverEvent>
#include <QPainter>
#include <QPainterPathStroker>
#include <QPen>
#include <QStyle>
#include <QStyleOptionGraphicsItem>
#include <QtMath>

#include "stateitem.h"

TransitionItem::TransitionItem(StateItem *startItem, StateItem *endItem)
    : m_startItem(startItem)
    , m_endItem(endItem) {
    setPen(QPen(QColor("#788a86"), 2));
    // Regular edges stay below states, self-loops must stay above to remain visible.
    setZValue((m_startItem && m_startItem == m_endItem) ? 2.0 : -1.0);
    setFlag(QGraphicsItem::ItemIsSelectable, true);
    setAcceptHoverEvents(true);
    updatePosition();
}

void TransitionItem::updatePosition() {
    prepareGeometryChange();

    if (!m_startItem || !m_endItem) {
        setLine(QLineF());
        return;
    }

    const QLineF centerLine(m_startItem->sceneBoundingRect().center(),
                            m_endItem->sceneBoundingRect().center());

    if (m_startItem == m_endItem) {
        setLine(centerLine);
        return;
    }

    const qreal radius = 25.0;
    const qreal length = centerLine.length();

    if (length <= radius * 2) {
        setLine(QLineF(centerLine.p1(), centerLine.p1()));
        return;
    }

    const qreal dx = (centerLine.dx() * radius) / length;
    const qreal dy = (centerLine.dy() * radius) / length;

    const QPointF startPoint(centerLine.p1().x() + dx, centerLine.p1().y() + dy);
    const QPointF endPoint(centerLine.p2().x() - dx, centerLine.p2().y() - dy);

    setLine(QLineF(startPoint, endPoint));
}

QRectF TransitionItem::boundingRect() const {
    if (!m_startItem || !m_endItem) {
        return QGraphicsLineItem::boundingRect().adjusted(-10, -10, 10, 10);
    }

    if (m_startItem == m_endItem) {
        const QRectF rect = m_startItem->sceneBoundingRect();
        return rect.adjusted(-20, -60, 20, 20);
    }

    return QGraphicsLineItem::boundingRect().adjusted(-10, -10, 10, 10);
}

QPainterPath TransitionItem::shape() const {
    QPainterPath path;

    if (!m_startItem || !m_endItem) {
        return path;
    }

    if (m_startItem == m_endItem) {
        const QRectF rect = m_startItem->sceneBoundingRect();
        path.addEllipse(rect.center().x() - 15, rect.top() - 30, 30, 30);
        return path;
    }

    QPainterPath linePath;
    linePath.moveTo(line().p1());
    linePath.lineTo(line().p2());

    QPainterPathStroker stroker;
    stroker.setWidth(10.0);
    return stroker.createStroke(linePath);
}

void TransitionItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) {
    Q_UNUSED(widget)

    if (!m_startItem || !m_endItem) {
        return;
    }

    const bool isSelectedNow = (option && (option->state & QStyle::State_Selected)) || isSelected();
    QColor edgeColor = QColor("#788a86");
    if (isSelectedNow) {
        edgeColor = QColor("#6c7fa8");
    } else if (m_isHovered) {
        edgeColor = QColor("#5f7873");
    }

    QPen myPen = pen();
    myPen.setColor(edgeColor);
    myPen.setWidth(isSelectedNow ? 4 : (m_isHovered ? 3 : 2));
    painter->setPen(myPen);

    if (m_startItem == m_endItem) {
        const QRectF rect = m_startItem->sceneBoundingRect();

        // Place loop anchor points on the top edge instead of inside the state.
        const QPointF startPoint = rect.topLeft() + QPointF(rect.width() * 0.28, 1.0);
        const QPointF endPoint = rect.topRight() + QPointF(-rect.width() * 0.28, 1.0);
        const QPointF control1 = startPoint + QPointF(-18, -46);
        const QPointF control2 = endPoint + QPointF(18, -46);

        QPainterPath path;
        path.moveTo(startPoint);
        path.cubicTo(control1, control2, endPoint);
        painter->drawPath(path);

        const QLineF tangent(control2, endPoint);
        const double angle = std::atan2(-tangent.dy(), tangent.dx());
        const double arrowSize = 10.0;
        const double arrowAngle = M_PI / 6.0;

        const QPointF arrowP1 = endPoint - QPointF(std::cos(angle + arrowAngle) * arrowSize,
                                                    -std::sin(angle + arrowAngle) * arrowSize);
        const QPointF arrowP2 = endPoint - QPointF(std::cos(angle - arrowAngle) * arrowSize,
                                                    -std::sin(angle - arrowAngle) * arrowSize);

        painter->setBrush(edgeColor);
        painter->drawPolygon(QPolygonF() << endPoint << arrowP1 << arrowP2);
        return;
    }

    const QLineF currentLine = line();
    if (currentLine.length() <= 0.001) {
        return;
    }

    painter->drawLine(currentLine);

    const double angle = std::atan2(-currentLine.dy(), currentLine.dx());
    const double arrowSize = 12.0;
    const double arrowAngle = M_PI / 7.0;

    const QPointF arrowP1 = currentLine.p2() - QPointF(std::cos(angle + arrowAngle) * arrowSize,
                                                        -std::sin(angle + arrowAngle) * arrowSize);
    const QPointF arrowP2 = currentLine.p2() - QPointF(std::cos(angle - arrowAngle) * arrowSize,
                                                        -std::sin(angle - arrowAngle) * arrowSize);

    painter->setBrush(edgeColor);
    painter->drawPolygon(QPolygonF() << currentLine.p2() << arrowP1 << arrowP2);
}

void TransitionItem::hoverEnterEvent(QGraphicsSceneHoverEvent *event) {
    m_isHovered = true;
    update();
    QGraphicsLineItem::hoverEnterEvent(event);
}

void TransitionItem::hoverLeaveEvent(QGraphicsSceneHoverEvent *event) {
    m_isHovered = false;
    update();
    QGraphicsLineItem::hoverLeaveEvent(event);
}
