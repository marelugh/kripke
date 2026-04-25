#ifndef STATEITEM_H
#define STATEITEM_H

#include <QGraphicsEllipseItem>

#include "state.h"

class TransitionItem;
class QGraphicsSceneHoverEvent;
class QPainter;
class QStyleOptionGraphicsItem;
class QWidget;

class StateItem : public QGraphicsEllipseItem {
public:
    explicit StateItem(State *stateData);

    State *getData() const { return m_data; }

    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
    void addTransition(TransitionItem *transition);
    void removeTransition(TransitionItem *transition);
    QList<TransitionItem *> getTransitions() const { return m_transitions; }

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override;

private:
    State *m_data = nullptr;
    QList<TransitionItem *> m_transitions;
    bool m_isHovered = false;
};

#endif // STATEITEM_H
