#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMap>
#include <QStringList>
#include <QEvent>
#include <QPoint>

#include <functional>

#include "formulamanager.h"
#include "kripkemodel.h"
#include "kripkescene.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

struct ImportedSmvModel;
class QUndoStack;
class QPushButton;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    struct StateSnapshot {
        QString id;
        QPointF position;
        QStringList labels;
        bool isInitial = false;
    };

    struct TransitionSnapshot {
        QString fromId;
        QString toId;
    };

    struct Snapshot {
        QList<StateSnapshot> states;
        QList<TransitionSnapshot> transitions;
        QStringList atoms;
        QStringList formulas;
    };

    Ui::MainWindow *ui;
    KripkeScene *scene;
    KripkeModel model;
    QMap<State *, StateItem *> stateToItem;
    FormulaManager *formulaManager;
    QUndoStack *undoStack;
    QPushButton *btnImport = nullptr;
    bool m_isApplyingSnapshot = false;
    bool m_isMiddlePanning = false;
    QPoint m_lastPanPos;

    void applyVisualTheme();
    void createShortcuts();
    void addState(const QString &id, const QPointF &pos);
    bool addTransition(State *from, State *to);
    int getNextAvailableStateIndex();
    QStringList collectAllLabels() const;
    void scaleView(qreal factor);
    void updateZoomStatusMessage();
    Snapshot buildImportedSnapshot(const ImportedSmvModel &importedModel) const;

    Snapshot captureSnapshot() const;
    void restoreSnapshot(const Snapshot &snapshot);
    bool snapshotsEqual(const Snapshot &lhs, const Snapshot &rhs) const;
    void performUndoableAction(const QString &description, const std::function<void()> &action);

private slots:
    void onImportFromNuXmv();
    void onExportToNuXmv();
    void onOpenLtlEditor();
    void onOpenCtlEditor();
    void onRemoveFormulaRequested(int index);
    void onEditGlobalLabels();
    void onEditState(State *state);
    void onSetInitial(State *state);
    void onStateRemoved(State *state);
    void onTransitionRequested(State *from, State *to);
    void onTransitionRemoved(State *from, State *to);
    void onSceneDoubleClicked(QPointF pos);
    void onZoomIn();
    void onZoomOut();
    void onZoomReset();
    void onFitToView();
    void onDeleteSelectionRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
};

#endif // MAINWINDOW_H
