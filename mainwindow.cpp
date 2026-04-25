#include "mainwindow.h"

#include "./ui_mainwindow.h"
#include "formulaeditordialog.h"
#include "labelseditordialog.h"
#include "smvimporter.h"
#include "stateitem.h"
#include "transitionitem.h"

#include <QAction>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QGraphicsView>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QStatusBar>
#include <QTextStream>
#include <QUndoCommand>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QWheelEvent>

namespace {

bool hasAnyInitialState(const QList<State *> &states) {
    for (const State *state : states) {
        if (state && state->isInitial) {
            return true;
        }
    }

    return false;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , scene(nullptr)
    , formulaManager(nullptr)
    , undoStack(new QUndoStack(this)) {
    ui->setupUi(this);

    btnImport = new QPushButton("Импорт из nuXmv", ui->controlsPanel);
    btnImport->setObjectName("btnImport");
    btnImport->setToolTip("Открыть модель из файла nuXmv (Ctrl+O)");
    const int exportButtonIndex = ui->controlsLayout->indexOf(ui->btnExport);
    if (exportButtonIndex >= 0) {
        ui->controlsLayout->insertWidget(exportButtonIndex, btnImport);
    } else {
        ui->controlsLayout->addWidget(btnImport);
    }

    applyVisualTheme();

    scene = new KripkeScene(this);
    ui->graphicsView->setScene(scene);
    ui->graphicsView->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    ui->graphicsView->setRubberBandSelectionMode(Qt::IntersectsItemShape);
    ui->graphicsView->setDragMode(QGraphicsView::RubberBandDrag);
    ui->graphicsView->setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    ui->graphicsView->viewport()->installEventFilter(this);

    formulaManager = new FormulaManager("Формулы", this);
    addDockWidget(Qt::RightDockWidgetArea, formulaManager);

    connect(formulaManager, &FormulaManager::addLtlRequested, this, &MainWindow::onOpenLtlEditor);
    connect(formulaManager, &FormulaManager::addCtlRequested, this, &MainWindow::onOpenCtlEditor);
    connect(formulaManager, &FormulaManager::removeFormulaRequested, this, &MainWindow::onRemoveFormulaRequested);

    connect(btnImport, &QPushButton::clicked, this, &MainWindow::onImportFromNuXmv);
    connect(ui->btnExport, &QPushButton::clicked, this, &MainWindow::onExportToNuXmv);
    connect(ui->btnManageLabels, &QPushButton::clicked, this, &MainWindow::onEditGlobalLabels);
    connect(ui->btnDrawMode, &QPushButton::toggled, this, [this](bool checked) {
        scene->setDrawingMode(checked);
        ui->graphicsView->setDragMode(checked ? QGraphicsView::NoDrag
                                              : QGraphicsView::RubberBandDrag);
    });

    connect(ui->btnZoomIn, &QPushButton::clicked, this, &MainWindow::onZoomIn);
    connect(ui->btnZoomOut, &QPushButton::clicked, this, &MainWindow::onZoomOut);
    connect(ui->btnZoomReset, &QPushButton::clicked, this, &MainWindow::onZoomReset);
    connect(ui->btnZoomFit, &QPushButton::clicked, this, &MainWindow::onFitToView);

    connect(scene, &KripkeScene::doubleClicked, this, &MainWindow::onSceneDoubleClicked);
    connect(scene, &KripkeScene::editStateRequested, this, &MainWindow::onEditState);
    connect(scene, &KripkeScene::transitionRequested, this, &MainWindow::onTransitionRequested);
    connect(scene, &KripkeScene::transitionRemoved, this, &MainWindow::onTransitionRemoved);
    connect(scene, &KripkeScene::setInitialRequested, this, &MainWindow::onSetInitial);
    connect(scene, &KripkeScene::stateRemoved, this, &MainWindow::onStateRemoved);

    createShortcuts();
    updateZoomStatusMessage();

    statusBar()->showMessage("Дважды щёлкните по пустому месту, чтобы добавить состояние.");
}

MainWindow::~MainWindow() {
    delete ui;
}

void MainWindow::applyVisualTheme() {
    setWindowTitle("Редактор модели Крипке");

    setStyleSheet(R"(
QWidget {
    color: #30403f;
    font-family: "Segoe UI", "Noto Sans", "Arial";
    font-size: 10pt;
}

QMainWindow {
    background-color: #f1f5f2;
}

QWidget#centralwidget {
    background: qlineargradient(
        x1:0, y1:0, x2:1, y2:1,
        stop:0 #f8fbf9,
        stop:1 #eef4f1
    );
}

QFrame#controlsPanel {
    background-color: #fffefb;
    border: 1px solid #d3dfdb;
    border-radius: 12px;
}

QPushButton {
    background-color: #ecf3f0;
    border: 1px solid #ccdad6;
    border-radius: 10px;
    padding: 8px 14px;
    font-weight: 600;
}

QPushButton#btnZoomOut,
QPushButton#btnZoomIn,
QPushButton#btnZoomReset,
QPushButton#btnZoomFit {
    min-width: 50px;
    padding: 6px 10px;
}

QPushButton:hover {
    background-color: #deece7;
    border-color: #b7c9c3;
}

QPushButton:checked {
    background-color: #d2e5df;
    border-color: #9ebdb4;
}

QGraphicsView#graphicsView {
    background-color: #fcfdfb;
    border: 1px solid #d3dfdb;
    border-radius: 14px;
}

QDockWidget {
    background-color: #f6faf7;
    border: 1px solid #d3dfdb;
    border-radius: 12px;
}

QDockWidget::title {
    background-color: #f2f8f5;
    border-bottom: 1px solid #d3dfdb;
    padding: 6px 10px;
    text-align: left;
}

QWidget#formulaDockContainer {
    background-color: #f6faf7;
}

QLabel#dockHeader {
    background-color: #eef5f2;
    border: 1px solid #d4e0dc;
    border-radius: 10px;
    color: #3f5552;
    font-weight: 600;
    padding: 8px 10px;
}

QListWidget,
QLineEdit {
    background-color: #ffffff;
    border: 1px solid #d0ddd9;
    border-radius: 8px;
    padding: 6px;
    selection-background-color: #dfede8;
    selection-color: #2d3c3b;
}

QGroupBox {
    background-color: #fbfdfb;
    border: 1px solid #d3dfdb;
    border-radius: 10px;
    margin-top: 12px;
    padding-top: 8px;
    font-weight: 600;
}

QGroupBox::title {
    subcontrol-origin: margin;
    left: 10px;
    padding: 0 4px;
    color: #526563;
}

QMenu {
    background-color: #ffffff;
    border: 1px solid #d3dfdb;
    padding: 4px;
}

QMenu::item {
    padding: 6px 14px;
    border-radius: 6px;
}

QMenu::item:selected {
    background-color: #e5f1ec;
}

QRubberBand {
    border: 1px solid #7a8eb8;
    background-color: rgba(122, 142, 184, 44);
}

QStatusBar {
    background-color: #f5faf7;
    border-top: 1px solid #d3dfdb;
}
)");

    ui->graphicsView->setRenderHint(QPainter::Antialiasing, true);
    ui->graphicsView->setRenderHint(QPainter::TextAntialiasing, true);

    ui->btnManageLabels->setCursor(Qt::PointingHandCursor);
    ui->btnDrawMode->setCursor(Qt::PointingHandCursor);
    if (btnImport) {
        btnImport->setCursor(Qt::PointingHandCursor);
    }
    ui->btnExport->setCursor(Qt::PointingHandCursor);
    ui->btnZoomIn->setCursor(Qt::PointingHandCursor);
    ui->btnZoomOut->setCursor(Qt::PointingHandCursor);
    ui->btnZoomReset->setCursor(Qt::PointingHandCursor);
    ui->btnZoomFit->setCursor(Qt::PointingHandCursor);

    ui->btnManageLabels->setToolTip("Открыть список предикатов");
    ui->btnDrawMode->setToolTip("Включить или выключить режим добавления связей");
    ui->btnExport->setToolTip("Сохранить модель в формате nuXmv (Ctrl+S)");
    ui->btnZoomOut->setToolTip("Уменьшить масштаб");
    ui->btnZoomIn->setToolTip("Увеличить масштаб");
    ui->btnZoomReset->setToolTip("Сбросить масштаб до 100%");
    ui->btnZoomFit->setToolTip("Вписать схему в окно (F)");
    ui->graphicsView->setToolTip(
        "Колесо мыши: изменить масштаб\n"
        "Левая кнопка мыши: выделение рамкой\n"
        "Del: удалить выделенное\n"
        "Ctrl+Z / Ctrl+Y: отмена / повтор");
}

void MainWindow::createShortcuts() {
    QAction *undoAction = undoStack->createUndoAction(this, "Отменить");
    undoAction->setShortcuts(QKeySequence::Undo);
    addAction(undoAction);

    QAction *redoAction = undoStack->createRedoAction(this, "Повторить");
    redoAction->setShortcuts(QKeySequence::Redo);
    addAction(redoAction);

    QAction *deleteAction = new QAction(this);
    deleteAction->setShortcut(QKeySequence(Qt::Key_Delete));
    deleteAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    connect(deleteAction, &QAction::triggered, this, &MainWindow::onDeleteSelectionRequested);
    addAction(deleteAction);

    QAction *saveAction = new QAction(this);
    saveAction->setShortcuts(QKeySequence::Save);
    saveAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    connect(saveAction, &QAction::triggered, this, &MainWindow::onExportToNuXmv);
    addAction(saveAction);

    QAction *openAction = new QAction(this);
    openAction->setShortcuts(QKeySequence::Open);
    openAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    connect(openAction, &QAction::triggered, this, &MainWindow::onImportFromNuXmv);
    addAction(openAction);

    QAction *fitAction = new QAction(this);
    fitAction->setShortcut(QKeySequence(Qt::Key_F));
    fitAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    connect(fitAction, &QAction::triggered, this, &MainWindow::onFitToView);
    addAction(fitAction);
}

int MainWindow::getNextAvailableStateIndex() {
    int index = 0;
    while (true) {
        const QString targetId = QString("S%1").arg(index);
        bool found = false;

        for (const State *state : model.states) {
            if (state && state->id == targetId) {
                found = true;
                break;
            }
        }

        if (!found) {
            return index;
        }

        ++index;
    }
}

QStringList MainWindow::collectAllLabels() const {
    QSet<QString> labels;

    for (const State *state : model.states) {
        if (!state) {
            continue;
        }

        for (const QString &label : state->labels) {
            const QString trimmedLabel = label.trimmed();
            if (!trimmedLabel.isEmpty()) {
                labels.insert(trimmedLabel);
            }
        }
    }

    QStringList result = labels.values();
    result.sort();
    return result;
}

MainWindow::Snapshot MainWindow::buildImportedSnapshot(const ImportedSmvModel &importedModel) const {
    Snapshot snapshot;

    const int totalStates = importedModel.stateIds.size();
    int columns = 1;
    while (columns * columns < totalStates) {
        ++columns;
    }

    const qreal startX = 120.0;
    const qreal startY = 100.0;
    const qreal horizontalSpacing = 190.0;
    const qreal verticalSpacing = 150.0;

    snapshot.states.reserve(totalStates);
    for (int i = 0; i < totalStates; ++i) {
        const QString &stateId = importedModel.stateIds.at(i);

        StateSnapshot stateSnapshot;
        stateSnapshot.id = stateId;
        stateSnapshot.position =
            QPointF(startX + (i % columns) * horizontalSpacing, startY + (i / columns) * verticalSpacing);
        stateSnapshot.labels = importedModel.labelsByState.value(stateId);
        stateSnapshot.isInitial = (stateId == importedModel.initialStateId);
        snapshot.states.append(stateSnapshot);
    }

    for (const QString &fromId : importedModel.stateIds) {
        const QStringList targets = importedModel.transitionTargets.value(fromId);
        for (const QString &toId : targets) {
            TransitionSnapshot transitionSnapshot;
            transitionSnapshot.fromId = fromId;
            transitionSnapshot.toId = toId;
            snapshot.transitions.append(transitionSnapshot);
        }
    }

    snapshot.atoms = importedModel.atoms;
    snapshot.formulas = importedModel.formulas;
    return snapshot;
}

void MainWindow::addState(const QString &id, const QPointF &pos) {
    State *newState = model.createState(id, pos);
    if (!newState) {
        return;
    }

    if (model.states.size() == 1) {
        newState->isInitial = true;
    }

    StateItem *item = new StateItem(newState);
    scene->addItem(item);
    stateToItem.insert(newState, item);
}

bool MainWindow::addTransition(State *from, State *to) {
    if (!from || !to) {
        return false;
    }

    StateItem *startItem = stateToItem.value(from, nullptr);
    StateItem *endItem = stateToItem.value(to, nullptr);
    if (!startItem || !endItem) {
        return false;
    }

    if (!model.createTransition(from, to)) {
        return false;
    }

    TransitionItem *item = new TransitionItem(startItem, endItem);
    scene->addItem(item);

    startItem->addTransition(item);
    endItem->addTransition(item);
    return true;
}

MainWindow::Snapshot MainWindow::captureSnapshot() const {
    Snapshot snapshot;

    snapshot.states.reserve(model.states.size());
    for (State *state : model.states) {
        if (!state) {
            continue;
        }

        StateSnapshot stateSnapshot;
        stateSnapshot.id = state->id;
        stateSnapshot.position = state->position;
        stateSnapshot.labels = state->labels;
        stateSnapshot.isInitial = state->isInitial;
        snapshot.states.append(stateSnapshot);
    }

    snapshot.transitions.reserve(model.transitions.size());
    for (Transition *transition : model.transitions) {
        if (!transition || !transition->from || !transition->to) {
            continue;
        }

        TransitionSnapshot transitionSnapshot;
        transitionSnapshot.fromId = transition->from->id;
        transitionSnapshot.toId = transition->to->id;
        snapshot.transitions.append(transitionSnapshot);
    }

    snapshot.atoms = model.atoms;
    snapshot.formulas = formulaManager->getAllFormulas();
    return snapshot;
}

void MainWindow::restoreSnapshot(const Snapshot &snapshot) {
    m_isApplyingSnapshot = true;

    scene->clear();
    stateToItem.clear();

    qDeleteAll(model.transitions);
    model.transitions.clear();
    qDeleteAll(model.states);
    model.states.clear();
    model.atoms.clear();

    model.atoms = snapshot.atoms;

    QMap<QString, State *> idToState;
    for (const StateSnapshot &stateSnapshot : snapshot.states) {
        State *state = model.createState(stateSnapshot.id, stateSnapshot.position);
        if (!state) {
            continue;
        }

        state->labels = stateSnapshot.labels;
        state->isInitial = stateSnapshot.isInitial;
        idToState.insert(state->id, state);

        StateItem *item = new StateItem(state);
        scene->addItem(item);
        stateToItem.insert(state, item);
    }

    for (const TransitionSnapshot &transitionSnapshot : snapshot.transitions) {
        State *from = idToState.value(transitionSnapshot.fromId, nullptr);
        State *to = idToState.value(transitionSnapshot.toId, nullptr);
        if (!from || !to || !model.createTransition(from, to)) {
            continue;
        }

        StateItem *startItem = stateToItem.value(from, nullptr);
        StateItem *endItem = stateToItem.value(to, nullptr);
        if (!startItem || !endItem) {
            continue;
        }

        TransitionItem *item = new TransitionItem(startItem, endItem);
        scene->addItem(item);
        startItem->addTransition(item);
        endItem->addTransition(item);
    }

    formulaManager->setFormulas(snapshot.formulas);

    scene->update();
    m_isApplyingSnapshot = false;
    updateZoomStatusMessage();
}

bool MainWindow::snapshotsEqual(const Snapshot &lhs, const Snapshot &rhs) const {
    if (lhs.atoms != rhs.atoms || lhs.formulas != rhs.formulas) {
        return false;
    }

    if (lhs.states.size() != rhs.states.size() || lhs.transitions.size() != rhs.transitions.size()) {
        return false;
    }

    for (int i = 0; i < lhs.states.size(); ++i) {
        const StateSnapshot &a = lhs.states.at(i);
        const StateSnapshot &b = rhs.states.at(i);
        if (a.id != b.id || a.position != b.position || a.labels != b.labels || a.isInitial != b.isInitial) {
            return false;
        }
    }

    for (int i = 0; i < lhs.transitions.size(); ++i) {
        const TransitionSnapshot &a = lhs.transitions.at(i);
        const TransitionSnapshot &b = rhs.transitions.at(i);
        if (a.fromId != b.fromId || a.toId != b.toId) {
            return false;
        }
    }

    return true;
}

void MainWindow::performUndoableAction(const QString &description, const std::function<void()> &action) {
    if (!action) {
        return;
    }

    if (m_isApplyingSnapshot) {
        action();
        return;
    }

    const Snapshot before = captureSnapshot();
    action();
    const Snapshot after = captureSnapshot();

    if (snapshotsEqual(before, after)) {
        return;
    }

    class SnapshotUndoCommand final : public QUndoCommand {
    public:
        SnapshotUndoCommand(MainWindow *window,
                            const Snapshot &beforeSnapshot,
                            const Snapshot &afterSnapshot,
                            const QString &label)
            : QUndoCommand(label)
            , m_window(window)
            , m_before(beforeSnapshot)
            , m_after(afterSnapshot) {
        }

        void undo() override {
            if (m_window) {
                m_window->restoreSnapshot(m_before);
            }
        }

        void redo() override {
            if (m_firstRedo) {
                m_firstRedo = false;
                return;
            }

            if (m_window) {
                m_window->restoreSnapshot(m_after);
            }
        }

    private:
        MainWindow *m_window = nullptr;
        Snapshot m_before;
        Snapshot m_after;
        bool m_firstRedo = true;
    };

    undoStack->push(new SnapshotUndoCommand(this, before, after, description));
}

void MainWindow::onSceneDoubleClicked(QPointF pos) {
    const int nextIdx = getNextAvailableStateIndex();
    const QString newId = QString("S%1").arg(nextIdx);

    performUndoableAction(QString("Добавить состояние %1").arg(newId), [this, newId, pos]() {
        addState(newId, pos);
    });
}

void MainWindow::onTransitionRequested(State *from, State *to) {
    if (!from || !to) {
        return;
    }

    const QString fromId = from->id;
    const QString toId = to->id;
    performUndoableAction(QString("Добавить связь %1 -> %2").arg(fromId, toId), [this, from, to]() {
        addTransition(from, to);
    });
}

void MainWindow::onOpenLtlEditor() {
    FormulaEditorDialog dialog(false, collectAllLabels(), this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const QString formula = dialog.getFormula();
    if (formula.isEmpty()) {
        return;
    }

    performUndoableAction("Добавить формулу LTL", [this, formula]() {
        formulaManager->addFormulaToList(formula, "LTL");
    });
}

void MainWindow::onOpenCtlEditor() {
    FormulaEditorDialog dialog(true, collectAllLabels(), this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const QString formula = dialog.getFormula();
    if (formula.isEmpty()) {
        return;
    }

    performUndoableAction("Добавить формулу CTL", [this, formula]() {
        formulaManager->addFormulaToList(formula, "CTL");
    });
}

void MainWindow::onRemoveFormulaRequested(int index) {
    if (index < 0) {
        return;
    }

    performUndoableAction("Удалить формулу", [this, index]() {
        formulaManager->removeFormulaAt(index);
    });
}

void MainWindow::onStateRemoved(State *state) {
    if (!state) {
        return;
    }

    const QString stateId = state->id;
    performUndoableAction(QString("Удалить состояние %1").arg(stateId), [this, state]() {
        const bool wasInitial = state->isInitial;

        stateToItem.remove(state);
        model.removeState(state);

        if (!model.states.isEmpty() && (wasInitial || !hasAnyInitialState(model.states))) {
            model.states.first()->isInitial = true;
        }

        scene->update();
    });
}

void MainWindow::onTransitionRemoved(State *from, State *to) {
    if (!from || !to) {
        return;
    }

    const QString fromId = from->id;
    const QString toId = to->id;
    performUndoableAction(QString("Удалить связь %1 -> %2").arg(fromId, toId), [this, from, to]() {
        model.removeTransitionBetween(from, to);
    });
}

void MainWindow::onSetInitial(State *state) {
    if (!state) {
        return;
    }

    const QString stateId = state->id;
    performUndoableAction(QString("Сделать начальным состояние %1").arg(stateId), [this, state]() {
        for (State *current : model.states) {
            if (current) {
                current->isInitial = (current == state);
            }
        }

        scene->update();
    });
}

void MainWindow::onEditGlobalLabels() {
    LabelsEditorDialog dialog(model.atoms, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const QStringList newAtoms = dialog.labels();
    int removedLabelsFromStates = 0;

    performUndoableAction("Изменить предиккаты", [this, newAtoms, &removedLabelsFromStates]() {
        model.atoms = newAtoms;

        QSet<QString> allowedAtoms;
        for (const QString &atom : model.atoms) {
            allowedAtoms.insert(atom);
        }

        for (State *state : model.states) {
            if (!state) {
                continue;
            }

            QStringList filteredLabels;
            for (const QString &label : state->labels) {
                if (allowedAtoms.contains(label)) {
                    filteredLabels.append(label);
                } else {
                    ++removedLabelsFromStates;
                }
            }

            state->labels = filteredLabels;

            if (StateItem *item = stateToItem.value(state, nullptr)) {
                item->update();
            }
        }

        scene->update();
    });

    if (removedLabelsFromStates > 0) {
        statusBar()->showMessage(
            QString("Список предикатов обновлён. Удалено лишних предикатов у состояний: %1.")
                .arg(removedLabelsFromStates),
            6000);
    } else {
        statusBar()->showMessage(
            QString("Список предикатов обновлён. Всего предикатов: %1.").arg(model.atoms.size()),
            4000);
    }
}

void MainWindow::onEditState(State *state) {
    if (!state) {
        return;
    }

    if (model.atoms.isEmpty()) {
        QMessageBox::information(this,
                                 "Нет предикатов",
                                 "Сначала добавьте предикаты через кнопку «Предикаты».");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Предикаты " + state->id);
    QVBoxLayout *layout = new QVBoxLayout(&dialog);

    QLabel *searchLabel = new QLabel("Поиск:", &dialog);
    QLineEdit *searchEdit = new QLineEdit(&dialog);
    searchEdit->setPlaceholderText("Начните вводить...");
    layout->addWidget(searchLabel);
    layout->addWidget(searchEdit);

    QScrollArea *scrollArea = new QScrollArea(&dialog);
    scrollArea->setWidgetResizable(true);
    QWidget *labelsContainer = new QWidget(scrollArea);
    QVBoxLayout *labelsLayout = new QVBoxLayout(labelsContainer);
    labelsLayout->setContentsMargins(6, 6, 6, 6);
    labelsLayout->setSpacing(4);

    QList<QCheckBox *> checkBoxes;
    checkBoxes.reserve(model.atoms.size());

    for (const QString &atom : model.atoms) {
        QCheckBox *box = new QCheckBox(atom, labelsContainer);
        box->setChecked(state->labels.contains(atom));
        labelsLayout->addWidget(box);
        checkBoxes.append(box);
    }

    labelsLayout->addStretch();
    labelsContainer->setLayout(labelsLayout);
    scrollArea->setWidget(labelsContainer);

    QLabel *emptyFilterLabel = new QLabel("По вашему запросу ничего не найдено.", &dialog);
    emptyFilterLabel->setVisible(false);
    emptyFilterLabel->setStyleSheet("color: #6b7c79;");

    layout->addWidget(scrollArea);
    layout->addWidget(emptyFilterLabel);

    connect(searchEdit, &QLineEdit::textChanged, &dialog, [checkBoxes, emptyFilterLabel](const QString &text) {
        const QString needle = text.trimmed().toLower();
        int visibleCount = 0;

        for (QCheckBox *box : checkBoxes) {
            const bool visible = needle.isEmpty() || box->text().toLower().contains(needle);
            box->setVisible(visible);
            if (visible) {
                ++visibleCount;
            }
        }

        emptyFilterLabel->setVisible(visibleCount == 0);
    });

    QDialogButtonBox *buttons =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    QStringList newLabels;
    for (QCheckBox *box : checkBoxes) {
        if (box && box->isChecked()) {
            newLabels.append(box->text());
        }
    }

    const QString stateId = state->id;
    performUndoableAction(QString("Изменить предикаты для %1").arg(stateId), [this, state, newLabels]() {
        state->labels = newLabels;
        if (stateToItem.contains(state)) {
            stateToItem[state]->update();
        }
    });
}

void MainWindow::onImportFromNuXmv() {
    const QString fileName =
        QFileDialog::getOpenFileName(this, "Импорт из nuXmv", "", "Файлы SMV (*.smv);;Все файлы (*)");
    if (fileName.isEmpty()) {
        return;
    }

    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Импорт", "Не удалось открыть выбранный файл.");
        return;
    }

    const QString smvText = QString::fromUtf8(file.readAll());
    file.close();

    ImportedSmvModel importedModel;
    QString errorMessage;
    if (!SmvImporter::parse(smvText, &importedModel, &errorMessage)) {
        QMessageBox::warning(this, "Импорт", errorMessage);
        return;
    }

    const bool hasExistingContent = !model.states.isEmpty() || !model.transitions.isEmpty() || !model.atoms.isEmpty()
                                    || formulaManager->getCount() > 0;
    if (hasExistingContent) {
        const QMessageBox::StandardButton answer =
            QMessageBox::question(this,
                                  "Импорт",
                                  "Импорт заменит текущую модель, предикаты и формулы. Продолжить?",
                                  QMessageBox::Yes | QMessageBox::No,
                                  QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            return;
        }
    }

    const Snapshot importedSnapshot = buildImportedSnapshot(importedModel);
    performUndoableAction("Импортировать модель из nuXmv", [this, importedSnapshot]() {
        restoreSnapshot(importedSnapshot);
    });

    int transitionCount = 0;
    for (auto it = importedModel.transitionTargets.cbegin(); it != importedModel.transitionTargets.cend(); ++it) {
        transitionCount += it.value().size();
    }

    QString message = QString("Импорт завершён.\n\nСостояний: %1\nПереходов: %2\nПредикатов: %3\nФормул: %4")
                          .arg(importedModel.stateIds.size())
                          .arg(transitionCount)
                          .arg(importedModel.atoms.size())
                          .arg(importedModel.formulas.size());
    if (!importedModel.warnings.isEmpty()) {
        message += "\n\nЧто стоит проверить:\n- " + importedModel.warnings.join("\n- ");
    }

    QMessageBox::information(this, "Импорт из nuXmv", message);
    statusBar()->showMessage(
        QString("Импортировано: %1 состояний, %2 переходов.").arg(importedModel.stateIds.size()).arg(transitionCount),
        5000);
}

void MainWindow::onExportToNuXmv() {
    if (model.states.isEmpty()) {
        QMessageBox::warning(this, "Экспорт", "Модель пуста.");
        return;
    }

    QString smv;
    smv += "MODULE main\n";

    smv += "VAR\n";
    smv += "  state : {";

    QStringList stateIds;
    State *initialState = nullptr;
    for (State *state : model.states) {
        if (!state) {
            continue;
        }

        stateIds << state->id;
        if (state->isInitial) {
            initialState = state;
        }
    }

    if (stateIds.isEmpty()) {
        QMessageBox::warning(this, "Экспорт", "Модель пуста.");
        return;
    }

    smv += stateIds.join(", ") + "};\n\n";

    smv += "ASSIGN\n";
    if (initialState) {
        smv += QString("  init(state) := %1;\n").arg(initialState->id);
    } else {
        smv += QString("  init(state) := %1;\n").arg(model.states.first()->id);
    }

    smv += "  next(state) := case\n";

    QSet<State *> stateSet;
    for (State *state : model.states) {
        if (state) {
            stateSet.insert(state);
        }
    }

    for (State *state : model.states) {
        if (!state) {
            continue;
        }

        QSet<QString> targets;
        for (Transition *transition : model.transitions) {
            if (!transition || transition->from != state || !stateSet.contains(transition->to)) {
                continue;
            }

            targets.insert(transition->to->id);
        }

        if (targets.isEmpty()) {
            smv += QString("    state = %1 : %1;\n").arg(state->id);
            continue;
        }

        QStringList targetList = targets.values();
        targetList.sort();

        if (targetList.size() == 1) {
            smv += QString("    state = %1 : %2;\n").arg(state->id, targetList.first());
        } else {
            smv += QString("    state = %1 : {%2};\n").arg(state->id, targetList.join(", "));
        }
    }

    smv += "    TRUE : state;\n";
    smv += "  esac;\n\n";

    smv += "DEFINE\n";
    for (const QString &atom : model.atoms) {
        QStringList statesWithAtom;
        for (State *state : model.states) {
            if (state && state->labels.contains(atom)) {
                statesWithAtom << QString("state = %1").arg(state->id);
            }
        }

        smv += QString("  %1 := ").arg(atom);
        smv += statesWithAtom.isEmpty() ? "FALSE;\n" : statesWithAtom.join(" | ") + ";\n";
    }
    smv += "\n";

    for (int i = 0; i < formulaManager->getCount(); ++i) {
        const QString entry = formulaManager->getFormulaText(i).trimmed();
        if (entry.startsWith("[CTL]")) {
            const QString formula = entry.mid(QString("[CTL]").size()).trimmed();
            if (!formula.isEmpty()) {
                smv += "CTLSPEC " + formula + "\n";
            }
        } else if (entry.startsWith("[LTL]")) {
            const QString formula = entry.mid(QString("[LTL]").size()).trimmed();
            if (!formula.isEmpty()) {
                smv += "LTLSPEC " + formula + "\n";
            }
        }
    }

    const QString fileName =
        QFileDialog::getSaveFileName(this, "Экспорт в nuXmv", "", "Файлы SMV (*.smv);;Все файлы (*)");

    if (fileName.isEmpty()) {
        return;
    }

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Экспорт", "Не удалось записать файл.");
        return;
    }

    QTextStream out(&file);
    out << smv;
    file.close();

    QMessageBox::information(this, "Экспорт", "Файл успешно экспортирован.");
}

void MainWindow::scaleView(qreal factor) {
    const qreal currentScale = ui->graphicsView->transform().m11();
    const qreal nextScale = currentScale * factor;

    if (nextScale < 0.2 || nextScale > 5.0) {
        return;
    }

    ui->graphicsView->scale(factor, factor);
    updateZoomStatusMessage();
}

void MainWindow::updateZoomStatusMessage() {
    const int zoomPercent = qRound(ui->graphicsView->transform().m11() * 100.0);
    statusBar()->showMessage(QString("Масштаб: %1%").arg(zoomPercent), 2000);
}

void MainWindow::onZoomIn() {
    scaleView(1.15);
}

void MainWindow::onZoomOut() {
    scaleView(1.0 / 1.15);
}

void MainWindow::onZoomReset() {
    ui->graphicsView->resetTransform();
    updateZoomStatusMessage();
}

void MainWindow::onFitToView() {
    if (scene->items().isEmpty()) {
        onZoomReset();
        return;
    }

    QRectF bounds = scene->itemsBoundingRect();
    if (!bounds.isValid() || bounds.isEmpty()) {
        onZoomReset();
        return;
    }

    bounds = bounds.adjusted(-40, -40, 40, 40);
    ui->graphicsView->fitInView(bounds, Qt::KeepAspectRatio);
    updateZoomStatusMessage();
}

void MainWindow::onDeleteSelectionRequested() {
    scene->deleteSelection();
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event) {
    if (watched == ui->graphicsView->viewport()) {
        if (event->type() == QEvent::MouseButtonPress) {
            QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::MiddleButton) {
                m_isMiddlePanning = true;
                m_lastPanPos = mouseEvent->pos();
                ui->graphicsView->viewport()->grabMouse(Qt::ClosedHandCursor);
                mouseEvent->accept();
                return true;
            }
        } else if (event->type() == QEvent::MouseMove) {
            QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
            if (m_isMiddlePanning) {
                if (!(mouseEvent->buttons() & Qt::MiddleButton)) {
                    m_isMiddlePanning = false;
                    ui->graphicsView->viewport()->releaseMouse();
                    ui->graphicsView->viewport()->unsetCursor();
                    mouseEvent->accept();
                    return true;
                }

                const QPointF previousScenePos = ui->graphicsView->mapToScene(m_lastPanPos);
                const QPointF currentScenePos = ui->graphicsView->mapToScene(mouseEvent->pos());
                const QPointF delta = previousScenePos - currentScenePos;
                const QRectF visibleSceneRect =
                    ui->graphicsView->mapToScene(ui->graphicsView->viewport()->rect()).boundingRect();
                const QRectF sceneBounds = scene->sceneRect();

                QPointF targetCenter = visibleSceneRect.center() + delta;

                if (sceneBounds.isValid()) {
                    if (visibleSceneRect.width() >= sceneBounds.width()) {
                        targetCenter.setX(sceneBounds.center().x());
                    } else {
                        const qreal halfWidth = visibleSceneRect.width() * 0.5;
                        const qreal minX = sceneBounds.left() + halfWidth;
                        const qreal maxX = sceneBounds.right() - halfWidth;
                        targetCenter.setX(qBound(minX, targetCenter.x(), maxX));
                    }

                    if (visibleSceneRect.height() >= sceneBounds.height()) {
                        targetCenter.setY(sceneBounds.center().y());
                    } else {
                        const qreal halfHeight = visibleSceneRect.height() * 0.5;
                        const qreal minY = sceneBounds.top() + halfHeight;
                        const qreal maxY = sceneBounds.bottom() - halfHeight;
                        targetCenter.setY(qBound(minY, targetCenter.y(), maxY));
                    }
                }

                ui->graphicsView->centerOn(targetCenter);
                m_lastPanPos = mouseEvent->pos();
                mouseEvent->accept();
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::MiddleButton) {
                m_isMiddlePanning = false;
                ui->graphicsView->viewport()->releaseMouse();
                ui->graphicsView->viewport()->unsetCursor();
                mouseEvent->accept();
                return true;
            }
        } else if (event->type() == QEvent::Wheel) {
            QWheelEvent *wheelEvent = static_cast<QWheelEvent *>(event);
            const int delta = wheelEvent->angleDelta().y();
            if (delta != 0) {
                scaleView(delta > 0 ? 1.12 : (1.0 / 1.12));
                wheelEvent->accept();
                return true;
            }
        }
    }

    return QMainWindow::eventFilter(watched, event);
}
