#ifndef FORMULAEDITORDIALOG_H
#define FORMULAEDITORDIALOG_H

#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QStringList>

class QPushButton;

class FormulaEditorDialog : public QDialog {
    Q_OBJECT
public:
    explicit FormulaEditorDialog(bool isCtl, const QStringList &availableLabels, QWidget *parent = nullptr);
    QString getFormula() const;

private slots:
    void onValidate();

private:
    void applyLabelFilter(const QString &text);
    void setupUi();

    QLineEdit *formulaEdit = nullptr;
    QLineEdit *labelSearchEdit = nullptr;
    QLabel *statusLabel = nullptr;
    QLabel *emptyFilterLabel = nullptr;
    bool m_isCtl = false;
    QStringList m_labels;
    QListWidget *labelsList = nullptr;
    QPushButton *okBtn = nullptr;
};

#endif // FORMULAEDITORDIALOG_H
