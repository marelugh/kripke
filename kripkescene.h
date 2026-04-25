#ifndef KRIPKESCENE_H
#define KRIPKESCENE_H

#include <QGraphicsScene>
#include <QGraphicsSceneMouseEvent>

#include "stateitem.h"

class QGraphicsSceneContextMenuEvent;
class QPainter;

class KripkeScene : public QGraphicsScene {
    Q_OBJECT
public:
    explicit KripkeScene(QObject *parent = nullptr);

    void setDrawingMode(bool enabled);
    bool isDrawingMode() const { return m_drawingMode; }
    void deleteSelection();

signals:
    void transitionRequested(State *from, State *to);
    void transitionRemoved(State *from, State *to);
    void doubleClicked(QPointF pos);
    void editStateRequested(State *state);
    void setInitialRequested(State *state);
    void stateRemoved(State *state);

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent *event) override;
    void drawBackground(QPainter *painter, const QRectF &rect) override;
    void drawForeground(QPainter *painter, const QRectF &rect) override;

private:
    bool hasStateItems() const;
    bool confirmStateDeletion(StateItem *stateItem) const;
    void cleanupTemporaryLine();
    void handleRemoveTransition(TransitionItem *transItem, bool emitModelSignal = true);
    void handleRemoveState(StateItem *stateItem);

    StateItem *tempStartItem = nullptr;
    QGraphicsLineItem *tempLine = nullptr;
    bool m_drawingMode = false;
};

#endif // KRIPKESCENE_H
