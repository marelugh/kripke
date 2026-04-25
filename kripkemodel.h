#ifndef KRIPKEMODEL_H
#define KRIPKEMODEL_H

#include <QList>
#include <QPointF>
#include <QString>
#include <QStringList>
#include "state.h"
#include "transition.h"

class KripkeModel {
public:
    QList<State*> states;
    QList<Transition*> transitions;
    QStringList atoms;

    QString getNextStateId() const {
        return "S" + QString::number(states.size());
    }

    State *createState(const QString &id, const QPointF &position);
    Transition *createTransition(State *from, State *to);
    bool hasTransition(State *from, State *to) const;
    bool removeTransitionBetween(State *from, State *to);
    void removeTransition(Transition *transition);
    void removeState(State *state);

    ~KripkeModel();
};

#endif
