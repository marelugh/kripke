#include "smvimporter.h"

#include <algorithm>
#include <QRegularExpression>
#include <QSet>

namespace {

struct ParsedTargetExpression {
    bool useCurrentState = false;
    QStringList targets;
};

QString stripLineComments(const QString &text) {
    QStringList cleanedLines;
    cleanedLines.reserve(text.count('\n') + 1);

    const QStringList lines = text.split('\n');
    for (QString line : lines) {
        const int commentPos = line.indexOf("--");
        if (commentPos >= 0) {
            line = line.left(commentPos);
        }
        cleanedLines.append(line);
    }

    return cleanedLines.join('\n');
}

QString normalizeWhitespace(const QString &text) {
    QString normalized = text;
    normalized.replace(QRegularExpression("\\s+"), " ");
    return normalized.trimmed();
}

bool isValidIdentifier(const QString &value) {
    static const QRegularExpression re(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
    return re.match(value).hasMatch();
}

QStringList parseIdentifierList(const QString &text) {
    QStringList values;
    const QStringList parts = text.split(',', Qt::SkipEmptyParts);
    values.reserve(parts.size());

    for (const QString &part : parts) {
        const QString trimmed = part.trimmed();
        if (!trimmed.isEmpty()) {
            values.append(trimmed);
        }
    }

    return values;
}

void uniquePreserveOrder(QStringList *values) {
    if (!values) {
        return;
    }

    QSet<QString> seen;
    QStringList uniqueValues;
    uniqueValues.reserve(values->size());

    for (const QString &value : *values) {
        if (seen.contains(value)) {
            continue;
        }

        seen.insert(value);
        uniqueValues.append(value);
    }

    *values = uniqueValues;
}

bool extractMainModuleBody(const QString &text, QString *body, QString *errorMessage) {
    if (!body) {
        return false;
    }

    const QRegularExpression moduleRe(
        QStringLiteral("\\bMODULE\\s+main\\b(.*?)(?=\\bMODULE\\b|$)"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch match = moduleRe.match(text);
    if (!match.hasMatch()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral(
                "Не удалось найти модуль main. Сейчас поддерживается импорт моделей из основного модуля nuXmv.");
        }
        return false;
    }

    *body = match.captured(1);
    return true;
}

bool parseTargetExpression(const QString &expression,
                           const QSet<QString> &knownStates,
                           ParsedTargetExpression *result,
                           QString *errorMessage) {
    if (!result) {
        return false;
    }

    ParsedTargetExpression parsed;
    const QString trimmed = expression.trimmed();
    if (trimmed.compare(QStringLiteral("state"), Qt::CaseInsensitive) == 0) {
        parsed.useCurrentState = true;
        *result = parsed;
        return true;
    }

    QStringList targets;
    if (trimmed.startsWith('{') && trimmed.endsWith('}')) {
        targets = parseIdentifierList(trimmed.mid(1, trimmed.size() - 2));
    } else {
        targets << trimmed;
    }

    if (targets.isEmpty()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Найдена пустая правая часть в переходе next(state).");
        }
        return false;
    }

    uniquePreserveOrder(&targets);
    for (const QString &target : targets) {
        if (!knownStates.contains(target)) {
            if (errorMessage) {
                *errorMessage =
                    QStringLiteral("В переходе встречено неизвестное состояние '%1'.").arg(target);
            }
            return false;
        }
    }

    parsed.targets = targets;
    *result = parsed;
    return true;
}

bool parseTransitionSection(const QString &moduleBody,
                            const QStringList &stateIds,
                            ImportedSmvModel *result,
                            QString *errorMessage) {
    if (!result) {
        return false;
    }

    const QRegularExpression nextRe(
        QStringLiteral("\\bnext\\s*\\(\\s*state\\s*\\)\\s*:=\\s*case(.*?)esac\\s*;"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch nextMatch = nextRe.match(moduleBody);
    if (!nextMatch.hasMatch()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral(
                "Не удалось найти блок next(state) := case ... esac; для восстановления переходов.");
        }
        return false;
    }

    const QString caseBody = nextMatch.captured(1);
    QSet<QString> knownStates;
    for (const QString &stateId : stateIds) {
        knownStates.insert(stateId);
    }
    const QRegularExpression entryRe(QStringLiteral("(.*?)\\s*:\\s*(.*?)\\s*;"),
                                     QRegularExpression::DotMatchesEverythingOption);
    QRegularExpressionMatchIterator it = entryRe.globalMatch(caseBody);

    QMap<QString, ParsedTargetExpression> explicitRules;
    bool hasDefaultRule = false;
    ParsedTargetExpression defaultRule;

    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        const QString condition = normalizeWhitespace(match.captured(1));
        const QString value = normalizeWhitespace(match.captured(2));
        if (condition.isEmpty() || value.isEmpty()) {
            continue;
        }

        ParsedTargetExpression parsedValue;
        if (!parseTargetExpression(value, knownStates, &parsedValue, errorMessage)) {
            return false;
        }

        if (condition.compare(QStringLiteral("TRUE"), Qt::CaseInsensitive) == 0) {
            hasDefaultRule = true;
            defaultRule = parsedValue;
            continue;
        }

        static const QRegularExpression stateRuleRe(
            QStringLiteral("^state\\s*=\\s*([A-Za-z_][A-Za-z0-9_]*)$"),
            QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch stateMatch = stateRuleRe.match(condition);
        if (!stateMatch.hasMatch()) {
            if (errorMessage) {
                *errorMessage = QStringLiteral(
                                    "Пока поддерживаются только правила вида 'state = S0 : ...;' "
                                    "или 'TRUE : ...;' в next(state). Проблемное условие: %1")
                                    .arg(condition);
            }
            return false;
        }

        const QString sourceState = stateMatch.captured(1);
        if (!knownStates.contains(sourceState)) {
            if (errorMessage) {
                *errorMessage =
                    QStringLiteral("В блоке next(state) найдено неизвестное состояние '%1'.").arg(sourceState);
            }
            return false;
        }

        if (explicitRules.contains(sourceState)) {
            if (errorMessage) {
                *errorMessage =
                    QStringLiteral("Для состояния '%1' найдено несколько правил в next(state).").arg(sourceState);
            }
            return false;
        }

        explicitRules.insert(sourceState, parsedValue);
    }

    if (explicitRules.isEmpty() && !hasDefaultRule) {
        if (errorMessage) {
            *errorMessage = QStringLiteral(
                "Не удалось восстановить переходы: блок next(state) не содержит ни одного правила.");
        }
        return false;
    }

    for (const QString &stateId : stateIds) {
        ParsedTargetExpression rule;
        if (explicitRules.contains(stateId)) {
            rule = explicitRules.value(stateId);
        } else if (hasDefaultRule) {
            rule = defaultRule;
        } else {
            result->warnings.append(
                QStringLiteral("Для состояния '%1' не найдено правило next(state), добавлен self-loop.")
                    .arg(stateId));
            rule.useCurrentState = true;
        }

        QStringList targets = rule.useCurrentState ? QStringList{stateId} : rule.targets;
        uniquePreserveOrder(&targets);
        result->transitionTargets.insert(stateId, targets);
    }

    return true;
}

bool parseDefineExpression(const QString &atom,
                           const QString &expression,
                           const QSet<QString> &knownStates,
                           QStringList *statesWithAtom,
                           QString *errorMessage) {
    if (!statesWithAtom) {
        return false;
    }

    QString normalized = normalizeWhitespace(expression);
    if (normalized.compare(QStringLiteral("FALSE"), Qt::CaseInsensitive) == 0) {
        statesWithAtom->clear();
        return true;
    }

    if (normalized.compare(QStringLiteral("TRUE"), Qt::CaseInsensitive) == 0) {
        *statesWithAtom = knownStates.values();
        std::sort(statesWithAtom->begin(), statesWithAtom->end());
        return true;
    }

    static const QRegularExpression stateEqualsRe(
        QStringLiteral("state\\s*=\\s*([A-Za-z_][A-Za-z0-9_]*)"),
        QRegularExpression::CaseInsensitiveOption);

    QStringList matchedStates;
    QRegularExpressionMatchIterator it = stateEqualsRe.globalMatch(normalized);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        const QString stateId = match.captured(1);
        if (!knownStates.contains(stateId)) {
            if (errorMessage) {
                *errorMessage = QStringLiteral(
                                    "Предикат '%1' ссылается на неизвестное состояние '%2'.")
                                    .arg(atom, stateId);
            }
            return false;
        }
        matchedStates.append(stateId);
    }

    if (matchedStates.isEmpty()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral(
                                "Предикат '%1' имеет выражение, которое нельзя перевести в метки состояний: %2")
                                .arg(atom, expression.trimmed());
        }
        return false;
    }

    QString remainder = normalized;
    remainder.remove(stateEqualsRe);
    remainder.remove(QRegularExpression(QStringLiteral("\\s+")));
    remainder.remove('(');
    remainder.remove(')');
    remainder.replace(QStringLiteral("||"), QStringLiteral("|"));
    remainder.replace(QStringLiteral("|"), QString());

    if (!remainder.isEmpty()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral(
                                "Предикат '%1' использует выражение, которое пока не поддерживается при импорте: %2")
                                .arg(atom, expression.trimmed());
        }
        return false;
    }

    uniquePreserveOrder(&matchedStates);
    *statesWithAtom = matchedStates;
    return true;
}

bool parseDefineSection(const QString &moduleBody,
                        ImportedSmvModel *result,
                        QString *errorMessage) {
    if (!result) {
        return false;
    }

    const QRegularExpression defineRe(
        QStringLiteral("\\bDEFINE\\b(.*?)(?=\\b(?:LTLSPEC|CTLSPEC|INVARSPEC|FAIRNESS|MODULE)\\b|$)"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch defineMatch = defineRe.match(moduleBody);
    if (!defineMatch.hasMatch()) {
        return true;
    }

    const QString defineBody = defineMatch.captured(1);
    QSet<QString> knownStates;
    for (const QString &stateId : result->stateIds) {
        knownStates.insert(stateId);
    }
    const QRegularExpression entryRe(QStringLiteral("([A-Za-z_][A-Za-z0-9_]*)\\s*:=\\s*(.*?)\\s*;"),
                                     QRegularExpression::DotMatchesEverythingOption);
    QRegularExpressionMatchIterator it = entryRe.globalMatch(defineBody);

    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        const QString atom = match.captured(1);
        const QString expression = match.captured(2);
        if (!isValidIdentifier(atom)) {
            if (errorMessage) {
                *errorMessage = QStringLiteral("Некорректное имя предиката '%1' в блоке DEFINE.").arg(atom);
            }
            return false;
        }

        QStringList statesWithAtom;
        if (!parseDefineExpression(atom, expression, knownStates, &statesWithAtom, errorMessage)) {
            return false;
        }

        result->atoms.append(atom);
        for (const QString &stateId : statesWithAtom) {
            result->labelsByState[stateId].append(atom);
        }
    }

    uniquePreserveOrder(&result->atoms);
    for (auto itLabels = result->labelsByState.begin(); itLabels != result->labelsByState.end(); ++itLabels) {
        uniquePreserveOrder(&itLabels.value());
    }

    return true;
}

void parseFormulaSection(const QString &moduleBody, ImportedSmvModel *result) {
    if (!result) {
        return;
    }

    const QRegularExpression formulaRe(
        QStringLiteral("(^|\\n)\\s*(CTL|LTL)SPEC\\s+(.+?)(?=(\\n\\s*(?:CTL|LTL)SPEC\\b)|$)"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption
            | QRegularExpression::MultilineOption);
    QRegularExpressionMatchIterator it = formulaRe.globalMatch(moduleBody);

    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        const QString type = match.captured(2).trimmed().toUpper();
        QString formula = normalizeWhitespace(match.captured(3));
        if (formula.endsWith(';')) {
            formula.chop(1);
            formula = formula.trimmed();
        }

        if (!formula.isEmpty()) {
            result->formulas.append(QStringLiteral("[%1] %2").arg(type, formula));
        }
    }
}

} // namespace

bool SmvImporter::parse(const QString &text, ImportedSmvModel *result, QString *errorMessage) {
    if (!result) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Внутренняя ошибка импорта: отсутствует структура результата.");
        }
        return false;
    }

    result->stateIds.clear();
    result->initialStateId.clear();
    result->transitionTargets.clear();
    result->atoms.clear();
    result->labelsByState.clear();
    result->formulas.clear();
    result->warnings.clear();

    const QString strippedText = stripLineComments(text);

    QString moduleBody;
    if (!extractMainModuleBody(strippedText, &moduleBody, errorMessage)) {
        return false;
    }

    const QRegularExpression stateListRe(
        QStringLiteral("\\bstate\\s*:\\s*\\{([^}]*)\\}\\s*;"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch stateMatch = stateListRe.match(moduleBody);
    if (!stateMatch.hasMatch()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral(
                "Не удалось найти перечисление состояний в виде 'state : {S0, S1, ...};'.");
        }
        return false;
    }

    result->stateIds = parseIdentifierList(stateMatch.captured(1));
    if (result->stateIds.isEmpty()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Список состояний пуст.");
        }
        return false;
    }

    QSet<QString> seenStates;
    for (const QString &stateId : result->stateIds) {
        if (!isValidIdentifier(stateId)) {
            if (errorMessage) {
                *errorMessage =
                    QStringLiteral("Имя состояния '%1' не подходит для импорта в текущую модель.").arg(stateId);
            }
            return false;
        }

        if (seenStates.contains(stateId)) {
            if (errorMessage) {
                *errorMessage =
                    QStringLiteral("Состояние '%1' встречается в файле больше одного раза.").arg(stateId);
            }
            return false;
        }

        seenStates.insert(stateId);
        result->labelsByState.insert(stateId, {});
    }

    const QRegularExpression initRe(
        QStringLiteral("\\binit\\s*\\(\\s*state\\s*\\)\\s*:=\\s*([A-Za-z_][A-Za-z0-9_]*)\\s*;"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch initMatch = initRe.match(moduleBody);
    if (initMatch.hasMatch()) {
        result->initialStateId = initMatch.captured(1);
        if (!seenStates.contains(result->initialStateId)) {
            if (errorMessage) {
                *errorMessage = QStringLiteral(
                                    "Начальное состояние '%1' не найдено в списке состояний.")
                                    .arg(result->initialStateId);
            }
            return false;
        }
    } else {
        result->initialStateId = result->stateIds.first();
        result->warnings.append(QStringLiteral(
            "В файле не найдено init(state). Начальным выбрано первое состояние из списка."));
    }

    if (!parseTransitionSection(moduleBody, result->stateIds, result, errorMessage)) {
        return false;
    }

    if (!parseDefineSection(moduleBody, result, errorMessage)) {
        return false;
    }

    parseFormulaSection(moduleBody, result);
    return true;
}
