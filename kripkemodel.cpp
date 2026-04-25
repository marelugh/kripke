#include "kripkemodel.h"

State *KripkeModel::createState(const QString &id, const QPointF &position) {
    State *state = new State(id);
    state->position = position;
    states.append(state);
    return state;
}

Transition *KripkeModel::createTransition(State *from, State *to) {
    if (!from || !to || hasTransition(from, to)) {
        return nullptr;
    }

    Transition *transition = new Transition(from, to);
    transitions.append(transition);
    return transition;
}

bool KripkeModel::hasTransition(State *from, State *to) const {
    for (const Transition *transition : transitions) {
        if (transition->from == from && transition->to == to) {
            return true;
        }
    }

    return false;
}

bool KripkeModel::removeTransitionBetween(State *from, State *to) {
    for (int i = 0; i < transitions.size(); ++i) {
        Transition *transition = transitions.at(i);
        if (transition->from == from && transition->to == to) {
            transitions.removeAt(i);
            delete transition;
            return true;
        }
    }

    return false;
}

void KripkeModel::removeTransition(Transition *transition) {
    if (!transition) {
        return;
    }

    if (transitions.removeOne(transition)) {
        delete transition;
    }
}

void KripkeModel::removeState(State *state) {
    if (!state) {
        return;
    }

    for (int i = transitions.size() - 1; i >= 0; --i) {
        Transition *transition = transitions.at(i);
        if (transition->from == state || transition->to == state) {
            transitions.removeAt(i);
            delete transition;
        }
    }

    if (states.removeOne(state)) {
        delete state;
    }
}

KripkeModel::~KripkeModel() {
    qDeleteAll(transitions);
    transitions.clear();
    qDeleteAll(states);
    states.clear();
}
