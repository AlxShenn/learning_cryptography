#include "quiz.h"
#include <QRandomGenerator>
#include <QSet>
#include <algorithm>

Quiz::Quiz(const LectureRecord &topic) : key(topic.id), items(topic.questions) {}

bool Quiz::submit(int selection) {
    if (items.isEmpty() || checked() || selection < 0 || selection >= question().options.size()) return false;
    selections.append(selection);
    if (correct()) ++points;
    return true;
}

bool Quiz::correct() const {
    return checked() && selections.last() == question().answer;
}

void Quiz::next() {
    if (!checked()) return;
    if (finished()) {
        current = 0;
        points = 0;
        selections.clear();
    } else {
        ++current;
    }
}

namespace {
// Сначала берём разные подтемы и способы вычисления. Если групп мало,
// добираем другие задания из уже выбранных групп без повторения вопроса.
QVector<TrainingQuestion> sample(QVector<TrainingQuestion> &pool, int count) {
    std::shuffle(pool.begin(), pool.end(), *QRandomGenerator::global());
    QVector<TrainingQuestion> result, rest;
    QSet<QString> groups;
    for (const TrainingQuestion &item : pool) {
        const QString &group = item.practical() ? item.method : item.section;
        if (groups.contains(group)) rest.append(item);
        else {
            groups.insert(group);
            result.append(item);
            if (result.size() == count) return result;
        }
    }
    return result + rest.mid(0, count - result.size());
}
}

bool TrainingRound::start(const QString &topic, const QVector<TrainingQuestion> &bank, QString &error) {
    const int questionCount = 7;
    error.clear();
    responses.clear();
    index = 0;
    points = 0;
    theoryPoints = 0;

    QVector<TrainingQuestion> concepts, problems;
    for (const TrainingQuestion &item : bank) {
        if (item.practical()) problems.append(item);
        else concepts.append(item);
    }
    if (concepts.size() < 3 || problems.size() < 3 || bank.size() < questionCount) {
        topicId.clear();
        items.clear();
        theory = 0;
        error = "По этой теме пока недостаточно заданий для тренировки.";
        return false;
    }

    // В каждом варианте 3 вопроса по теории и 4 по практике или наоборот.
    QRandomGenerator *random = QRandomGenerator::global();
    if (concepts.size() == 3) theory = 3;
    else if (problems.size() == 3) theory = 4;
    else theory = 3 + random->bounded(2);
    items = sample(concepts, theory);
    items += sample(problems, questionCount - theory);
    std::shuffle(items.begin(), items.end(), *random);
    for (TrainingQuestion &item : items) {
        std::shuffle(item.choices.begin(), item.choices.end(), *random);
    }
    topicId = topic;
    return true;
}

bool TrainingRound::submit(int option, const QString &input, QString &error) {
    error.clear();
    if (items.isEmpty() || checked()) return false;
    const TrainingQuestion &item = question();
    QString answer;
    if (item.choices.isEmpty()) {
        // Только итог вычисления, не выражение. Сравниваем числа, а не оформление строки.
        bool ok;
        qint64 value = input.trimmed().replace(QChar(0x2212), '-').toLongLong(&ok);
        if (!ok) {
            error = "Введите одно целое число без формулы и единиц измерения.";
            return false;
        }
        answer = QString::number(value);
    } else {
        if (option < 0 || option >= item.choices.size()) {
            error = "Выберите один ответ.";
            return false;
        }
        answer = item.choices.at(option);
    }
    responses.append(answer);
    if (correct()) {
        ++points;
        if (!item.practical()) ++theoryPoints;
    }
    return true;
}

bool TrainingRound::next() {
    if (!checked() || finished()) return false;
    ++index;
    return true;
}

const Subtopic *TrainingQuestion::source(const QVector<LectureRecord> &course) const {
    // У итоговой темы есть ссылки и на ранние разделы. Перемещение подтемы в
    // редакторе не меняет ссылку, пока у заголовка сохраняется номер из лекции.
    const QString prefix = section + ". ";
    for (const LectureRecord &lecture : course) {
        if (!lecture.isCourseTopic) continue;
        for (const Subtopic &subtopic : lecture.subtopics) {
            if (subtopic.title.startsWith(prefix)) return &subtopic;
        }
    }
    return nullptr;
}
