#ifndef STATE_H
#define STATE_H

#include <QString>
#include <QStringList>
#include <QPointF>

class State
{
public:
    QString id;
    QStringList labels;
    QPointF position;
    bool isInitial = false;
    explicit State(const QString &name) : id(name) {}
};

#endif // STATE_H
