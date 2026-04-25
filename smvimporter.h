#ifndef SMVIMPORTER_H
#define SMVIMPORTER_H

#include <QMap>
#include <QString>
#include <QStringList>

struct ImportedSmvModel {
    QStringList stateIds;
    QString initialStateId;
    QMap<QString, QStringList> transitionTargets;
    QStringList atoms;
    QMap<QString, QStringList> labelsByState;
    QStringList formulas;
    QStringList warnings;
};

class SmvImporter {
public:
    static bool parse(const QString &text, ImportedSmvModel *result, QString *errorMessage);
};

#endif // SMVIMPORTER_H
