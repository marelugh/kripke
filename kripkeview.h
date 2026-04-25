#ifndef KRIPKEVIEW_H
#define KRIPKEVIEW_H

#include <QGraphicsView>
#include <QWheelEvent>

class KripkeView : public QGraphicsView {
    Q_OBJECT
public:
    explicit KripkeView(QWidget *parent = nullptr) : QGraphicsView(parent) {
        // Чтобы зум шел в точку, где находится мышка, а не в центр экрана
        setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    }

protected:
    void wheelEvent(QWheelEvent *event) override {
        // Если зажат Ctrl — зумим. Если нет — можно оставить стандартный скролл
        // Но обычно в редакторах графов зумят просто колесиком
        const double scaleFactor = 1.15; // Скорость зума

        if (event->angleDelta().y() > 0) {
            // Крутим вверх — увеличиваем
            scale(scaleFactor, scaleFactor);
        } else {
            // Крутим вниз — уменьшаем
            scale(1.0 / scaleFactor, 1.0 / scaleFactor);
        }
    }
};

#endif
