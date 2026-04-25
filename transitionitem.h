#ifndef TRANSITIONITEM_H
#define TRANSITIONITEM_H

#include <QGraphicsLineItem>

class StateItem;
class QGraphicsSceneHoverEvent;
class QPainter;
class QPainterPath;
class QStyleOptionGraphicsItem;
class QWidget;

class TransitionItem : public QGraphicsLineItem {
public:
    TransitionItem(StateItem *startItem, StateItem *endItem);

    void updatePosition();

    StateItem *getStartItem() const { return m_startItem; }
    StateItem *getEndItem() const { return m_endItem; }

protected:
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override;

private:
    StateItem *m_startItem = nullptr;
    StateItem *m_endItem = nullptr;
    bool m_isHovered = false;
};

#endif // TRANSITIONITEM_H
