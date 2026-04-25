#include "formulamanager.h"

#include <QLabel>

FormulaManager::FormulaManager(const QString &title, QWidget *parent)
    : QDockWidget(title, parent) {
    setFeatures(QDockWidget::NoDockWidgetFeatures);
    setAllowedAreas(Qt::RightDockWidgetArea);
    setObjectName("formulaDock");

    QWidget *emptyTitleBar = new QWidget(this);
    emptyTitleBar->setFixedHeight(0);
    setTitleBarWidget(emptyTitleBar);

    QWidget *container = new QWidget();
    container->setObjectName("formulaDockContainer");

    QVBoxLayout *layout = new QVBoxLayout(container);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(8);

    QLabel *headerLabel = new QLabel(title);
    headerLabel->setObjectName("dockHeader");
    layout->addWidget(headerLabel);

    formulaList = new QListWidget();
    layout->addWidget(formulaList);

    btnAddLtl = new QPushButton("Добавить LTL-формулу");
    btnAddCtl = new QPushButton("Добавить CTL-формулу");
    btnRemove = new QPushButton("Удалить формулу");

    layout->addWidget(btnAddLtl);
    layout->addWidget(btnAddCtl);
    layout->addWidget(btnRemove);

    btnRemove->setStyleSheet("color: red;");
    setWidget(container);

    connect(btnAddLtl, &QPushButton::clicked, this, &FormulaManager::addLtlRequested);
    connect(btnAddCtl, &QPushButton::clicked, this, &FormulaManager::addCtlRequested);

    connect(btnRemove, &QPushButton::clicked, this, [this]() {
        const int index = formulaList->currentRow();
        if (index >= 0) {
            emit removeFormulaRequested(index);
        }
    });
}

void FormulaManager::addFormulaToList(const QString &formula, const QString &type) {
    if (formula.isEmpty()) {
        return;
    }

    const QString entry = QString("[%1] %2").arg(type, formula);
    formulaList->addItem(entry);
    formulaList->scrollToBottom();
}

void FormulaManager::removeFormulaAt(int index) {
    if (index < 0 || index >= formulaList->count()) {
        return;
    }

    delete formulaList->takeItem(index);
}

void FormulaManager::setFormulas(const QStringList &formulas) {
    formulaList->clear();
    for (const QString &formula : formulas) {
        formulaList->addItem(formula);
    }
}

QString FormulaManager::getFormulaText(int index) const {
    QListWidgetItem *item = formulaList->item(index);
    return item ? item->text() : QString();
}

QStringList FormulaManager::getAllFormulas() const {
    QStringList formulas;
    formulas.reserve(formulaList->count());

    for (int i = 0; i < formulaList->count(); ++i) {
        formulas.append(formulaList->item(i)->text());
    }

    return formulas;
}
