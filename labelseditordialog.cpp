#include "labelseditordialog.h"

#include <QDialogButtonBox>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

LabelsEditorDialog::LabelsEditorDialog(const QStringList &initialLabels, QWidget *parent)
    : QDialog(parent)
    , labelPattern(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$")) {
    setWindowTitle("Предикаты");
    resize(500, 700);

    QVBoxLayout *rootLayout = new QVBoxLayout(this);
    rootLayout->setSpacing(10);

    QLabel *intro = new QLabel(
        "Здесь задаются предикаты, которые потом можно назначать состояниям. "
        "Разрешены латинские буквы, цифры и знак подчёркивания. "
        "Первый символ должен быть буквой или знаком подчёркивания."
    );
    intro->setWordWrap(true);
    rootLayout->addWidget(intro);

    QLabel *addSectionLabel = new QLabel("Добавление нового предиката");
    addSectionLabel->setStyleSheet("color: #37413f; font-weight: 600;");
    rootLayout->addWidget(addSectionLabel);

    QLabel *addSectionHint = new QLabel(
        "Сюда вводится новый предикат. Можно вставить сразу несколько значений через пробел или запятую.");
    addSectionHint->setWordWrap(true);
    addSectionHint->setStyleSheet("color: #6b7c79;");
    rootLayout->addWidget(addSectionHint);

    QHBoxLayout *inputLayout = new QHBoxLayout();
    input = new QLineEdit();
    input->setPlaceholderText("Введите новый предикат, например ready");
    input->setPlaceholderText("Введите предикат, например ready, и нажмите Enter");
    input->installEventFilter(this);
    input->setPlaceholderText("Введите новый предикат, например ready");
    addBtn = new QPushButton("Добавить");
    addBtn->setEnabled(false);
    inputLayout->addWidget(input, 1);
    inputLayout->addWidget(addBtn);
    rootLayout->addLayout(inputLayout);

    rootLayout->addSpacing(4);
    QFrame *sectionsDivider = new QFrame();
    sectionsDivider->setFrameShape(QFrame::HLine);
    sectionsDivider->setFrameShadow(QFrame::Plain);
    sectionsDivider->setStyleSheet("color: #d6dddb;");
    rootLayout->addWidget(sectionsDivider);

    QLabel *searchSectionLabel = new QLabel("Список предикатов");
    searchSectionLabel->setStyleSheet("color: #37413f; font-weight: 600;");
    rootLayout->addWidget(searchSectionLabel);

    QLabel *searchSectionHint = new QLabel(
        "Это поле фильтрует текущий список предикатjd.");
    searchSectionHint->setWordWrap(true);
    searchSectionHint->setStyleSheet("color: #6b7c79;");
    rootLayout->addWidget(searchSectionHint);

    QHBoxLayout *searchLayout = new QHBoxLayout();
    QLabel *searchLabel = new QLabel("Поиск по списку:");
    searchEdit = new QLineEdit();
    searchEdit->setPlaceholderText("Найти предикат...");
    searchEdit->setPlaceholderText("Начните вводить...");
    searchEdit->setClearButtonEnabled(true);
    searchEdit->setPlaceholderText("Найти предикат...");
    searchLayout->addWidget(searchLabel);
    searchLayout->addWidget(searchEdit, 1);
    rootLayout->addLayout(searchLayout);

    labelsList = new QListWidget();
    labelsList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    labelsList->setAlternatingRowColors(true);
    rootLayout->addWidget(labelsList, 1);

    emptyFilterLabel = new QLabel("По вашему запросу ничего не найдено.");
    emptyFilterLabel->setVisible(false);
    emptyFilterLabel->setStyleSheet("color: #6b7c79;");
    rootLayout->addWidget(emptyFilterLabel);

    QHBoxLayout *actionsLayout = new QHBoxLayout();
    removeSelectedBtn = new QPushButton("Удалить выделенные");
    removeAllBtn = new QPushButton("Очистить список");
    actionsLayout->addWidget(removeSelectedBtn);
    actionsLayout->addWidget(removeAllBtn);
    actionsLayout->addStretch();
    rootLayout->addLayout(actionsLayout);

    statusLabel = new QLabel();
    statusLabel->setWordWrap(true);
    updateStatus("Можно вставить сразу несколько предикатов, разделив их запятыми или пробелами.", false);
    rootLayout->addWidget(statusLabel);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    if (QPushButton *okButton = buttons->button(QDialogButtonBox::Ok)) {
        okButton->setAutoDefault(false);
        okButton->setDefault(false);
    }
    if (QPushButton *cancelButton = buttons->button(QDialogButtonBox::Cancel)) {
        cancelButton->setAutoDefault(false);
        cancelButton->setDefault(false);
    }
    rootLayout->addWidget(buttons);

    for (const QString &label : initialLabels) {
        tryAddLabel(label);
    }

    labelsList->sortItems(Qt::AscendingOrder);
    removeSelectedBtn->setEnabled(false);
    removeAllBtn->setEnabled(labelsList->count() > 0);

    connect(input, &QLineEdit::textChanged, this, &LabelsEditorDialog::onInputChanged);
    connect(searchEdit, &QLineEdit::textChanged, this, &LabelsEditorDialog::applyFilter);
    connect(addBtn, &QPushButton::clicked, this, &LabelsEditorDialog::onAddClicked);
    connect(removeSelectedBtn, &QPushButton::clicked, this, &LabelsEditorDialog::onRemoveSelected);
    connect(removeAllBtn, &QPushButton::clicked, this, &LabelsEditorDialog::onRemoveAll);
    connect(labelsList, &QListWidget::itemSelectionChanged, this, [this]() {
        removeSelectedBtn->setEnabled(!labelsList->selectedItems().isEmpty());
    });

    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

bool LabelsEditorDialog::eventFilter(QObject *watched, QEvent *event) {
    if (watched == input) {
        if (event->type() == QEvent::ShortcutOverride) {
            QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
            if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
                keyEvent->accept();
                return true;
            }
        }

        if (event->type() == QEvent::KeyPress) {
            QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
            if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
                onAddClicked();
                keyEvent->accept();
                return true;
            }
        }

        if (event->type() == QEvent::KeyRelease) {
            QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
            if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
                keyEvent->accept();
                return true;
            }
        }
    }

    return QDialog::eventFilter(watched, event);
}

QStringList LabelsEditorDialog::labels() const {
    QStringList result;
    result.reserve(labelsList->count());

    for (int i = 0; i < labelsList->count(); ++i) {
        result.append(labelsList->item(i)->text());
    }

    return result;
}

void LabelsEditorDialog::applyFilter(const QString &text) {
    const QString needle = text.trimmed().toLower();
    int visibleCount = 0;

    for (int i = 0; i < labelsList->count(); ++i) {
        QListWidgetItem *item = labelsList->item(i);
        if (!item) {
            continue;
        }

        const bool visible = needle.isEmpty() || item->text().toLower().contains(needle);
        item->setHidden(!visible);
        if (!visible && item->isSelected()) {
            item->setSelected(false);
        }
        if (visible) {
            ++visibleCount;
        }
    }

    removeSelectedBtn->setEnabled(!labelsList->selectedItems().isEmpty());
    emptyFilterLabel->setVisible(labelsList->count() > 0 && visibleCount == 0);
}

void LabelsEditorDialog::onInputChanged(const QString &text) {
    const bool hasContent = !text.trimmed().isEmpty();
    addBtn->setEnabled(hasContent);
}

void LabelsEditorDialog::onAddClicked() {
    const QString rawInput = input->text().trimmed();
    if (rawInput.isEmpty()) {
        return;
    }

    const QStringList parts = rawInput.split(QRegularExpression(QStringLiteral("[,;\\n\\r\\t ]+")),
                                             Qt::SkipEmptyParts);

    int added = 0;
    int duplicates = 0;
    QStringList invalidLabels;

    for (const QString &part : parts) {
        const QString normalized = normalizeLabel(part);
        if (normalized.isEmpty() || !isLabelValid(normalized)) {
            invalidLabels.append(part.trimmed());
            continue;
        }

        if (tryAddLabel(normalized)) {
            ++added;
        } else {
            ++duplicates;
        }
    }

    labelsList->sortItems(Qt::AscendingOrder);
    removeAllBtn->setEnabled(labelsList->count() > 0);
    applyFilter(searchEdit->text());

    QStringList statusParts;
    if (added > 0) {
        statusParts << QString("Добавлено: %1.").arg(added);
    }
    if (duplicates > 0) {
        statusParts << QString("Дубликатов пропущено: %1.").arg(duplicates);
    }
    if (!invalidLabels.isEmpty()) {
        statusParts << QString("Некорректные предикакты: %1").arg(invalidLabels.join(", "));
    }

    if (statusParts.isEmpty()) {
        updateStatus("Ничего не добавлено.", true);
    } else {
        updateStatus(statusParts.join(" "), !invalidLabels.isEmpty());
    }

    input->clear();
    input->setFocus();
}

void LabelsEditorDialog::onRemoveSelected() {
    const QList<QListWidgetItem *> selectedItems = labelsList->selectedItems();
    for (QListWidgetItem *item : selectedItems) {
        delete item;
    }

    removeSelectedBtn->setEnabled(false);
    removeAllBtn->setEnabled(labelsList->count() > 0);
    applyFilter(searchEdit->text());
    updateStatus("Выбранные предикаты удалены.", false);
}

void LabelsEditorDialog::onRemoveAll() {
    labelsList->clear();
    removeSelectedBtn->setEnabled(false);
    removeAllBtn->setEnabled(false);
    applyFilter(searchEdit->text());
    updateStatus("Список предикатов очищен.", false);
}

bool LabelsEditorDialog::tryAddLabel(const QString &rawLabel) {
    const QString label = normalizeLabel(rawLabel);
    if (label.isEmpty()) {
        return false;
    }

    if (!isLabelValid(label)) {
        return false;
    }

    const QList<QListWidgetItem *> existing = labelsList->findItems(label, Qt::MatchExactly);
    if (!existing.isEmpty()) {
        return false;
    }

    labelsList->addItem(label);
    return true;
}

QString LabelsEditorDialog::normalizeLabel(const QString &rawLabel) const {
    return rawLabel.trimmed();
}

bool LabelsEditorDialog::isLabelValid(const QString &label) const {
    return labelPattern.match(label).hasMatch();
}

void LabelsEditorDialog::updateStatus(const QString &message, bool isError) {
    statusLabel->setText(message);
    statusLabel->setStyleSheet(isError
                                   ? "color: #b44949; font-weight: 600;"
                                   : "color: #50605e;");
}
