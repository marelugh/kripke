#include "formulaeditordialog.h"

#include <QFontMetrics>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QPushButton>
#include <QSet>
#include <QVBoxLayout>

namespace {

QStringList tokenizeFormula(const QString &rawText, QString *error) {
    QString text = rawText;
    text.replace("&&", "&");
    text.replace("||", "|");

    QStringList tokens;

    for (int i = 0; i < text.size();) {
        const QChar ch = text.at(i);

        if (ch.isSpace()) {
            ++i;
            continue;
        }

        if (ch == '-' && i + 1 < text.size() && text.at(i + 1) == '>') {
            tokens << "->";
            i += 2;
            continue;
        }

        if (QStringLiteral("()!&|").contains(ch)) {
            tokens << QString(ch);
            ++i;
            continue;
        }

        if (ch.isLetterOrNumber() || ch == '_') {
            int j = i + 1;
            while (j < text.size() && (text.at(j).isLetterOrNumber() || text.at(j) == '_')) {
                ++j;
            }
            tokens << text.mid(i, j - i);
            i = j;
            continue;
        }

        if (error) {
            *error = QString("Неожиданный символ '%1'").arg(ch);
        }
        return {};
    }

    return tokens;
}

} // namespace

FormulaEditorDialog::FormulaEditorDialog(bool isCtl, const QStringList &availableLabels, QWidget *parent)
    : QDialog(parent)
    , m_isCtl(isCtl)
    , m_labels(availableLabels) {
    setWindowTitle(m_isCtl ? "CTL-формула" : "LTL-формула");
    setupUi();
}

void FormulaEditorDialog::setupUi() {
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);

    formulaEdit = new QLineEdit();
    formulaEdit->setReadOnly(true);
    formulaEdit->setPlaceholderText("Соберите формулу из операторов и предикатов");
    formulaEdit->setMinimumHeight(35);

    mainLayout->addWidget(new QLabel("Формула:"));
    mainLayout->addWidget(formulaEdit);

    QGroupBox *opBox = new QGroupBox("Операторы");
    QGridLayout *opLayout = new QGridLayout(opBox);

    QStringList ops;
    if (m_isCtl) {
        ops << "AG" << "AF" << "AX" << "AU" << "EG" << "EF" << "EX" << "EU";
    } else {
        ops << "G" << "F" << "X" << "U";
    }
    ops << "!" << "&" << "|" << "->" << "(" << ")";

    int row = 0;
    int col = 0;
    for (const QString &op : ops) {
        QPushButton *btn = new QPushButton();
        btn->setText(op == "&" ? "&&" : op);
        btn->setMinimumSize(40, 30);

        connect(btn, &QPushButton::clicked, this, [this, op]() {
            formulaEdit->insert(op + " ");
            formulaEdit->setFocus();
        });

        opLayout->addWidget(btn, row, col++);
        if (col > 3) {
            col = 0;
            ++row;
        }
    }

    QPushButton *btnBack = new QPushButton("Удалить символ");
    QPushButton *btnClear = new QPushButton("Очистить");

    opLayout->addWidget(btnBack, row, 2);
    opLayout->addWidget(btnClear, row, 3);

    mainLayout->addWidget(opBox);

    QGroupBox *labelBox = new QGroupBox("Предикаты (двойной щелчок вставляет в формулу)");
    QVBoxLayout *labelLayout = new QVBoxLayout(labelBox);
    labelBox->setMinimumWidth(fontMetrics().horizontalAdvance(labelBox->title()) + 48);

    QHBoxLayout *searchLayout = new QHBoxLayout();
    QLabel *searchLabel = new QLabel("Поиск:");
    labelSearchEdit = new QLineEdit();
    labelSearchEdit->setPlaceholderText("Начните вводить...");
    labelSearchEdit->setClearButtonEnabled(true);
    searchLayout->addWidget(searchLabel);
    searchLayout->addWidget(labelSearchEdit, 1);
    labelLayout->addLayout(searchLayout);

    labelsList = new QListWidget();
    labelsList->addItems(m_labels);
    labelsList->setMaximumHeight(150);

    labelLayout->addWidget(labelsList);
    emptyFilterLabel = new QLabel("По вашему запросу ничего не найдено.");
    emptyFilterLabel->setVisible(false);
    emptyFilterLabel->setStyleSheet("color: #6b7c79;");
    labelLayout->addWidget(emptyFilterLabel);
    mainLayout->addWidget(labelBox);

    statusLabel = new QLabel("Соберите формулу");
    statusLabel->setStyleSheet("color: gray; font-weight: bold;");
    mainLayout->addWidget(statusLabel);

    QHBoxLayout *btnLayout = new QHBoxLayout();
    okBtn = new QPushButton("Добавить в список");
    okBtn->setEnabled(false);
    QPushButton *cancelBtn = new QPushButton("Отмена");

    okBtn->setAutoDefault(false);
    okBtn->setDefault(false);
    cancelBtn->setAutoDefault(false);
    cancelBtn->setDefault(false);
    btnLayout->addStretch();
    btnLayout->addWidget(okBtn);
    btnLayout->addWidget(cancelBtn);
    mainLayout->addLayout(btnLayout);

    connect(labelsList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        formulaEdit->insert(item->text() + " ");
        formulaEdit->setFocus();
    });

    connect(btnBack, &QPushButton::clicked, this, [this]() {
        QString text = formulaEdit->text();
        if (!text.isEmpty()) {
            text.chop(1);
            formulaEdit->setText(text);
        }
    });

    connect(btnClear, &QPushButton::clicked, this, [this]() {
        formulaEdit->clear();
    });

    connect(okBtn, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(formulaEdit, &QLineEdit::textChanged, this, &FormulaEditorDialog::onValidate);
    connect(labelSearchEdit, &QLineEdit::textChanged, this, &FormulaEditorDialog::applyLabelFilter);

    const int preferredWidth = m_isCtl ? 740 : 700;
    const int dialogWidth = qMax(sizeHint().width() + 24, preferredWidth);
    resize(dialogWidth, qMax(sizeHint().height(), 470));
}

QString FormulaEditorDialog::getFormula() const {
    QString formula = formulaEdit->text().trimmed();
    formula.replace("&&", "&");
    formula.replace("||", "|");
    return formula;
}

void FormulaEditorDialog::applyLabelFilter(const QString &text) {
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

    emptyFilterLabel->setVisible(labelsList->count() > 0 && visibleCount == 0);
}

void FormulaEditorDialog::onValidate() {
    const QString text = formulaEdit->text().trimmed();
    if (text.isEmpty()) {
        statusLabel->setText("Соберите формулу");
        statusLabel->setStyleSheet("color: gray; font-weight: bold;");
        okBtn->setEnabled(false);
        return;
    }

    QString error;
    const QStringList tokens = tokenizeFormula(text, &error);
    if (!error.isEmpty()) {
        statusLabel->setText("Ошибка: " + error);
        statusLabel->setStyleSheet("color: #dc3545; font-weight: bold;");
        okBtn->setEnabled(false);
        return;
    }

    QSet<QString> labels;
    for (const QString &label : m_labels) {
        labels.insert(label);
    }
    const QSet<QString> unaryOps = m_isCtl
        ? QSet<QString>{"!", "AG", "AF", "AX", "EG", "EF", "EX"}
        : QSet<QString>{"!", "G", "F", "X"};
    const QSet<QString> binaryOps = m_isCtl
        ? QSet<QString>{"&", "|", "->", "AU", "EU"}
        : QSet<QString>{"&", "|", "->", "U"};

    const QSet<QString> forbiddenForCtl{"G", "F", "X", "U"};
    const QSet<QString> forbiddenForLtl{"AG", "AF", "AX", "AU", "EG", "EF", "EX", "EU"};

    enum class ExpectedToken {
        Operand,
        Operator
    };

    int openBrackets = 0;
    ExpectedToken expected = ExpectedToken::Operand;
    bool isValid = true;

    for (const QString &token : tokens) {
        const bool isLabel = labels.contains(token);
        const bool isUnary = unaryOps.contains(token);
        const bool isBinary = binaryOps.contains(token);
        const bool isOpenBracket = token == "(";
        const bool isCloseBracket = token == ")";

        if (m_isCtl && forbiddenForCtl.contains(token)) {
            error = "Для CTL нужны операторы с квантором пути: AG, AF, AX, AU, EG, EF, EX, EU.";
            isValid = false;
            break;
        }

        if (!m_isCtl && forbiddenForLtl.contains(token)) {
            error = "Для LTL используйте только операторы G, F, X и U, без CTL-кванторов.";
            isValid = false;
            break;
        }

        if (!isLabel && !isUnary && !isBinary && !isOpenBracket && !isCloseBracket) {
            error = QString("Неизвестный токен '%1'").arg(token);
            isValid = false;
            break;
        }

        if (expected == ExpectedToken::Operand) {
            if (isOpenBracket) {
                ++openBrackets;
                continue;
            }

            if (isUnary) {
                continue;
            }

            if (isLabel) {
                expected = ExpectedToken::Operator;
                continue;
            }

            error = QString("Здесь ожидался предикат, унарный оператор или '(', а получено '%1'").arg(token);
            isValid = false;
            break;
        }

        if (isCloseBracket) {
            if (openBrackets == 0) {
                error = "Лишняя закрывающая скобка";
                isValid = false;
                break;
            }
            --openBrackets;
            continue;
        }

        if (isBinary) {
            expected = ExpectedToken::Operand;
            continue;
        }

        error = QString("Здесь ожидался бинарный оператор или ')', а получено '%1'").arg(token);
        isValid = false;
        break;
    }

    if (isValid && expected == ExpectedToken::Operand) {
        error = "Формула не завершена";
        isValid = false;
    }

    if (isValid && openBrackets != 0) {
        error = "Не все скобки закрыты";
        isValid = false;
    }

    if (isValid) {
        statusLabel->setText("Формула выглядит корректно");
        statusLabel->setStyleSheet("color: #28a745; font-weight: bold;");
        okBtn->setEnabled(true);
    } else {
        statusLabel->setText("Ошибка: " + error);
        statusLabel->setStyleSheet("color: #dc3545; font-weight: bold;");
        okBtn->setEnabled(false);
    }
}
