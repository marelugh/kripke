#include "kripkescene.h"

#include <cmath>
#include <QAction>
#include <QFontMetrics>
#include <QGraphicsSceneContextMenuEvent>
#include <QGraphicsView>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPen>
#include <QSet>

#include "transitionitem.h"

KripkeScene::KripkeScene(QObject *parent)
    : QGraphicsScene(parent) {
}

void KripkeScene::setDrawingMode(bool enabled) {
    m_drawingMode = enabled;

    if (!m_drawingMode) {
        cleanupTemporaryLine();
    }
}

bool KripkeScene::hasStateItems() const {
    for (QGraphicsItem *item : items()) {
        if (dynamic_cast<StateItem *>(item)) {
            return true;
        }
    }

    return false;
}

bool KripkeScene::confirmStateDeletion(StateItem *stateItem) const {
    if (!stateItem) {
        return false;
    }

    // getTransitions() returns a temporary QList by value. Store it first to avoid
    // iterators referencing different temporaries (can cause sporadic crashes).
    const QList<TransitionItem *> transitions = stateItem->getTransitions();
    const QSet<TransitionItem *> transitionSet(transitions.begin(), transitions.end());
    const int transitionCount = transitionSet.size();
    if (transitionCount <= 0) {
        return true;
    }

    QWidget *parentWidget = views().isEmpty() ? nullptr : views().first();
    const QString message =
        QString("У состояния '%1' есть %2 связанных переходов.\nУдалить его вместе с ними?")
            .arg(stateItem->getData() ? stateItem->getData()->id : "?")
            .arg(transitionCount);

    const QMessageBox::StandardButton answer = QMessageBox::question(
        parentWidget,
        "Удалить состояние",
        message,
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);

    return answer == QMessageBox::Yes;
}

void KripkeScene::cleanupTemporaryLine() {
    if (tempLine) {
        removeItem(tempLine);
        delete tempLine;
        tempLine = nullptr;
    }

    tempStartItem = nullptr;
}

void KripkeScene::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) {
    if (event->button() == Qt::LeftButton && !itemAt(event->scenePos(), QTransform())) {
        emit doubleClicked(event->scenePos());
    }

    QGraphicsScene::mouseDoubleClickEvent(event);
}

void KripkeScene::mousePressEvent(QGraphicsSceneMouseEvent *event) {
    if (!m_drawingMode
        && event->button() == Qt::LeftButton
        && (event->modifiers() & Qt::ShiftModifier)) {
        QGraphicsItem *item = itemAt(event->scenePos(), QTransform());
        if (item && (item->flags() & QGraphicsItem::ItemIsSelectable)) {
            item->setSelected(!item->isSelected());
            event->accept();
            return;
        }
    }

    if (m_drawingMode && event->button() == Qt::LeftButton) {
        QGraphicsItem *item = itemAt(event->scenePos(), QTransform());
        StateItem *clickedState = dynamic_cast<StateItem *>(item);

        if (clickedState) {
            tempStartItem = clickedState;

            const QPointF center = clickedState->sceneBoundingRect().center();
            tempLine = new QGraphicsLineItem(QLineF(center, center));
            tempLine->setAcceptedMouseButtons(Qt::NoButton);
            tempLine->setPen(QPen(Qt::gray, 2, Qt::DashLine));
            addItem(tempLine);
            return;
        }
    }

    QGraphicsScene::mousePressEvent(event);
}

void KripkeScene::mouseMoveEvent(QGraphicsSceneMouseEvent *event) {
    if (m_drawingMode && tempLine) {
        QLineF newLine = tempLine->line();
        newLine.setP2(event->scenePos());
        tempLine->setLine(newLine);
        return;
    }

    QGraphicsScene::mouseMoveEvent(event);
}

void KripkeScene::mouseReleaseEvent(QGraphicsSceneMouseEvent *event) {
    if (!tempLine) {
        QGraphicsScene::mouseReleaseEvent(event);
        return;
    }

    if (event->button() == Qt::LeftButton && tempStartItem) {
        StateItem *endState = nullptr;
        const QList<QGraphicsItem *> itemsUnderCursor = items(event->scenePos());

        for (QGraphicsItem *item : itemsUnderCursor) {
            endState = dynamic_cast<StateItem *>(item);
            if (endState) {
                break;
            }
        }

        if (endState) {
            emit transitionRequested(tempStartItem->getData(), endState->getData());
        }
    }

    cleanupTemporaryLine();
    QGraphicsScene::mouseReleaseEvent(event);
}

void KripkeScene::handleRemoveTransition(TransitionItem *transItem, bool emitModelSignal) {
    if (!transItem) {
        return;
    }

    State *from = nullptr;
    State *to = nullptr;

    if (transItem->getStartItem()) {
        from = transItem->getStartItem()->getData();
        transItem->getStartItem()->removeTransition(transItem);
    }

    if (transItem->getEndItem()) {
        to = transItem->getEndItem()->getData();
        transItem->getEndItem()->removeTransition(transItem);
    }

    if (emitModelSignal && from && to) {
        emit transitionRemoved(from, to);
    }

    removeItem(transItem);
    delete transItem;
}

void KripkeScene::handleRemoveState(StateItem *stateItem) {
    if (!stateItem) {
        return;
    }

    const QList<TransitionItem *> transitions = stateItem->getTransitions();
    const QSet<TransitionItem *> uniqueTransitions(transitions.begin(), transitions.end());
    for (TransitionItem *transition : uniqueTransitions) {
        handleRemoveTransition(transition, false);
    }

    emit stateRemoved(stateItem->getData());

    removeItem(stateItem);
    delete stateItem;
}

void KripkeScene::deleteSelection() {
    QList<QGraphicsItem *> selected = selectedItems();
    if (selected.isEmpty()) {
        return;
    }

    QList<StateItem *> statesToRemove;
    for (QGraphicsItem *item : selected) {
        if (StateItem *stateItem = dynamic_cast<StateItem *>(item)) {
            statesToRemove.append(stateItem);
        }
    }

    for (StateItem *stateItem : statesToRemove) {
        if (stateItem->scene() != this) {
            continue;
        }

        if (!confirmStateDeletion(stateItem)) {
            continue;
        }

        handleRemoveState(stateItem);
    }

    selected = selectedItems();
    QList<TransitionItem *> transitionsToRemove;
    for (QGraphicsItem *item : selected) {
        if (TransitionItem *transitionItem = dynamic_cast<TransitionItem *>(item)) {
            transitionsToRemove.append(transitionItem);
        }
    }

    for (TransitionItem *transitionItem : transitionsToRemove) {
        if (transitionItem->scene() == this) {
            handleRemoveTransition(transitionItem, true);
        }
    }
}

void KripkeScene::contextMenuEvent(QGraphicsSceneContextMenuEvent *event) {
    QGraphicsItem *item = itemAt(event->scenePos(), QTransform());
    if (!item) {
        QGraphicsScene::contextMenuEvent(event);
        return;
    }

    QMenu menu;
    QAction *removeAction = menu.addAction("Удалить");
    QAction *editLabelsAction = nullptr;
    QAction *setInitialAction = nullptr;

    StateItem *stateItem = dynamic_cast<StateItem *>(item);
    if (stateItem) {
        editLabelsAction = menu.addAction("Редактировать предикаты");
        setInitialAction = menu.addAction("Сделать начальным");
    }

    QAction *selectedAction = menu.exec(event->screenPos());

    if (selectedAction == removeAction) {
        if (stateItem) {
            if (confirmStateDeletion(stateItem)) {
                handleRemoveState(stateItem);
            }
        } else if (TransitionItem *transItem = dynamic_cast<TransitionItem *>(item)) {
            handleRemoveTransition(transItem, true);
        }
        return;
    }

    if (editLabelsAction && selectedAction == editLabelsAction) {
        emit editStateRequested(stateItem->getData());
        return;
    }

    if (setInitialAction && selectedAction == setInitialAction) {
        emit setInitialRequested(stateItem->getData());
    }
}

void KripkeScene::drawBackground(QPainter *painter, const QRectF &rect) {
    painter->save();
    painter->fillRect(rect, QColor("#fbfdfc"));

    constexpr int minorStep = 24;
    constexpr int majorStep = minorStep * 5;

    QPen minorPen(QColor(146, 166, 177, 35));
    minorPen.setWidth(0);
    painter->setPen(minorPen);

    const qreal minorLeft = std::floor(rect.left() / minorStep) * minorStep;
    const qreal minorTop = std::floor(rect.top() / minorStep) * minorStep;

    for (qreal x = minorLeft; x <= rect.right(); x += minorStep) {
        painter->drawLine(QLineF(x, rect.top(), x, rect.bottom()));
    }

    for (qreal y = minorTop; y <= rect.bottom(); y += minorStep) {
        painter->drawLine(QLineF(rect.left(), y, rect.right(), y));
    }

    QPen majorPen(QColor(128, 148, 160, 58));
    majorPen.setWidth(0);
    painter->setPen(majorPen);

    const qreal majorLeft = std::floor(rect.left() / majorStep) * majorStep;
    const qreal majorTop = std::floor(rect.top() / majorStep) * majorStep;

    for (qreal x = majorLeft; x <= rect.right(); x += majorStep) {
        painter->drawLine(QLineF(x, rect.top(), x, rect.bottom()));
    }

    for (qreal y = majorTop; y <= rect.bottom(); y += majorStep) {
        painter->drawLine(QLineF(rect.left(), y, rect.right(), y));
    }

    painter->restore();
}

void KripkeScene::drawForeground(QPainter *painter, const QRectF &rect) {
    QGraphicsScene::drawForeground(painter, rect);

    if (hasStateItems()) {
        return;
    }

    painter->save();

    const QString hintText =
        "Дважды щёлкните по пустому месту,\nчтобы добавить состояние.\n\n"
        "Чтобы добавить связи,\nвключите режим «Добавление связей».";

    QFont font = painter->font();
    font.setPointSize(10);
    painter->setFont(font);

    const int textFlags = Qt::AlignHCenter | Qt::AlignVCenter | Qt::TextWordWrap;
    const int maxWidth = static_cast<int>(qMin(420.0, qMax(280.0, rect.width() - 56.0)));
    const QRect textBounds = QFontMetrics(font).boundingRect(QRect(0, 0, maxWidth, 220),
                                                             textFlags,
                                                             hintText);
    const QRectF hintRect(rect.center().x() - (textBounds.width() + 36) / 2.0,
                          rect.center().y() - (textBounds.height() + 28) / 2.0,
                          textBounds.width() + 36,
                          textBounds.height() + 28);

    painter->setPen(QPen(QColor("#cadad5"), 1));
    painter->setBrush(QColor(248, 252, 250, 220));
    painter->drawRoundedRect(hintRect, 12, 12);
    painter->setPen(QColor("#6d807c"));

    painter->drawText(hintRect.adjusted(14, 10, -14, -10), textFlags, hintText);

    painter->restore();
}
