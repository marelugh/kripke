#ifndef FORMULAMANAGER_H
#define FORMULAMANAGER_H

#include <QDockWidget>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

class FormulaManager : public QDockWidget {
    Q_OBJECT
public:
    explicit FormulaManager(const QString &title, QWidget *parent = nullptr);

    void addFormulaToList(const QString &formula, const QString &type);
    void removeFormulaAt(int index);
    void setFormulas(const QStringList &formulas);

    int getCount() const { return formulaList->count(); }
    QString getFormulaText(int index) const;
    QStringList getAllFormulas() const;

signals:
    void addLtlRequested();
    void addCtlRequested();
    void removeFormulaRequested(int index);

private:
    QListWidget *formulaList;
    QPushButton *btnAddLtl;
    QPushButton *btnAddCtl;
    QPushButton *btnRemove;
};

#endif // FORMULAMANAGER_H
