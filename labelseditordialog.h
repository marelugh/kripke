#ifndef LABELSEDITORDIALOG_H
#define LABELSEDITORDIALOG_H

#include <QDialog>
#include <QRegularExpression>
#include <QStringList>

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

class LabelsEditorDialog : public QDialog {
    Q_OBJECT
public:
    explicit LabelsEditorDialog(const QStringList &initialLabels, QWidget *parent = nullptr);
    QStringList labels() const;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onInputChanged(const QString &text);
    void onAddClicked();
    void onRemoveSelected();
    void onRemoveAll();

private:
    void applyFilter(const QString &text);
    bool tryAddLabel(const QString &rawLabel);
    QString normalizeLabel(const QString &rawLabel) const;
    bool isLabelValid(const QString &label) const;
    void updateStatus(const QString &message, bool isError);

    QLineEdit *input = nullptr;
    QLineEdit *searchEdit = nullptr;
    QPushButton *addBtn = nullptr;
    QPushButton *removeSelectedBtn = nullptr;
    QPushButton *removeAllBtn = nullptr;
    QListWidget *labelsList = nullptr;
    QLabel *statusLabel = nullptr;
    QLabel *emptyFilterLabel = nullptr;

    QRegularExpression labelPattern;
};

#endif // LABELSEDITORDIALOG_H
