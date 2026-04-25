#include "stateitem.h"

#include <QGraphicsSceneHoverEvent>
#include <QPainter>
#include <QStyle>
#include <QStyleOptionGraphicsItem>

#include "transitionitem.h"

StateItem::StateItem(State *stateData)
    : m_data(stateData) {
    setRect(0, 0, 50, 50);
    setFlags(QGraphicsItem::ItemIsMovable | QGraphicsItem::ItemIsSelectable);
    setFlag(QGraphicsItem::ItemSendsScenePositionChanges);
    setAcceptHoverEvents(true);

    if (m_data) {
        setPos(m_data->position);
    }
}

void StateItem::addTransition(TransitionItem *transition) {
    if (transition && !m_transitions.contains(transition)) {
        m_transitions.append(transition);
    }
}

void StateItem::removeTransition(TransitionItem *transition) {
    m_transitions.removeAll(transition);
}

void StateItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) {
    Q_UNUSED(widget)

    if (!m_data) {
        painter->setPen(QPen(Qt::red, 2));
        painter->setBrush(Qt::NoBrush);
        painter->drawEllipse(rect());
        return;
    }

    const bool isSelectedNow = (option && (option->state & QStyle::State_Selected)) || isSelected();
    if (isSelectedNow) {
        painter->setBrush(QColor("#f3f6fc"));
    } else if (m_isHovered) {
        painter->setBrush(QColor("#f5fbf8"));
    } else {
        painter->setBrush(QColor("#fffefb"));
    }

    QPen pen(QColor("#5b6865"), 2);
    if (m_data->isInitial) {
        pen.setColor(QColor("#6d9a95"));
        pen.setWidth(4);
    }
    if (isSelectedNow) {
        pen.setColor(QColor("#6c7fa8"));
        pen.setWidth(pen.width() + 2);
    } else if (m_isHovered) {
        pen.setWidth(pen.width() + 1);
    }
    painter->setPen(pen);
    painter->drawEllipse(rect());

    if (isSelectedNow && m_data->isInitial) {
        QPen initialAccent(QColor("#6d9a95"), 2);
        painter->setPen(initialAccent);
        painter->setBrush(Qt::NoBrush);
        painter->drawEllipse(rect().adjusted(5, 5, -5, -5));
    }

    painter->setPen(QColor("#2f3e3d"));
    QFont font = painter->font();
    font.setBold(true);
    font.setPointSize(10);
    painter->setFont(font);

    QRectF idRect = rect();
    idRect.setBottom(idRect.center().y());
    painter->drawText(idRect, Qt::AlignCenter | Qt::AlignBottom, m_data->id);

    if (!m_data->labels.isEmpty()) {
        font.setBold(false);
        font.setPointSize(8);
        painter->setFont(font);

        const QString labelText = m_data->labels.join(", ");
        const int availableWidth = static_cast<int>(rect().width() * 0.7);
        const QFontMetrics metrics(font);
        const QString elidedText = metrics.elidedText(labelText, Qt::ElideRight, availableWidth);

        QRectF labelRect = rect();
        labelRect.setTop(labelRect.center().y());
        labelRect.adjust(0, 2, 0, 0);

        painter->drawText(labelRect, Qt::AlignHCenter | Qt::AlignTop, elidedText);
    }
}

void StateItem::hoverEnterEvent(QGraphicsSceneHoverEvent *event) {
    m_isHovered = true;
    update();
    QGraphicsEllipseItem::hoverEnterEvent(event);
}

void StateItem::hoverLeaveEvent(QGraphicsSceneHoverEvent *event) {
    m_isHovered = false;
    update();
    QGraphicsEllipseItem::hoverLeaveEvent(event);
}

QVariant StateItem::itemChange(GraphicsItemChange change, const QVariant &value) {
    if (change == ItemPositionHasChanged) {
        if (m_data) {
            m_data->position = value.toPointF();
        }

        for (TransitionItem *line : m_transitions) {
            if (line) {
                line->updatePosition();
            }
        }
    }

    return QGraphicsEllipseItem::itemChange(change, value);
}
