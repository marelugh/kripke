#ifndef TRANSITION_H
#define TRANSITION_H

#include "state.h"

class Transition {
public:
    State *from;
    State *to;

    Transition(State *from, State *to)
        : from(from), to(to) {}
};

#endif
