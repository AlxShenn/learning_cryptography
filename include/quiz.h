#pragma once

#include "course.h"

// Итоговый тест по лекциям.
class Quiz {
public:
    explicit Quiz(const LectureRecord &topic);
    const QString &topicKey() const { return key; }
    int number() const { return current + 1; }
    int size() const { return items.size(); }
    int score() const { return points; }
    bool checked() const { return selections.size() > current; }
    bool finished() const { return checked() && number() == size(); }
    const QuizQuestion &question() const { return items.at(current); }
    const QVector<int> &answers() const { return selections; }
    bool submit(int selection);
    bool correct() const;
    void next();
private:
    QString key;
    QVector<QuizQuestion> items;
    QVector<int> selections;
    int current = 0, points = 0;
};

// Случайные задания для тренажёра.
struct TrainingQuestion {
    int number = 0;        // Номер записи внутри банка темы, не номер на экране.
    QString section;       // Обозначение в конспекте, например «3.10».
    QString method;        // Для теории пусто, для практики объединяет варианты одного расчёта.
    QString prompt;
    QStringList choices;   // Пусто, если нужен ввод целого числа.
    QString correctAnswer;
    QString explanation;
    bool practical() const { return !method.isEmpty(); }
    const Subtopic *source(const QVector<LectureRecord> &course) const;
};

class TrainingRound {
public:
    bool start(const QString &topic, const QVector<TrainingQuestion> &bank, QString &error);
    bool submit(int option, const QString &input, QString &error);
    bool next();
    int number() const { return index + 1; }
    int size() const { return items.size(); }
    int score() const { return points; }
    int theoryCount() const { return theory; }
    int theoryScore() const { return theoryPoints; }
    int practiceCount() const { return items.size() - theory; }
    int practiceScore() const { return points - theoryPoints; }
    bool checked() const { return responses.size() > index; }
    bool correct() const { return checked() && responses.last() == question().correctAnswer; }
    bool finished() const { return checked() && number() == size(); }
    const TrainingQuestion &question() const { return items.at(index); }
    const QString &topicKey() const { return topicId; }
    const QVector<TrainingQuestion> &questions() const { return items; }
    const QStringList &answers() const { return responses; }
private:
    QString topicId;
    QVector<TrainingQuestion> items;
    QStringList responses;
    int index = 0, points = 0, theory = 0, theoryPoints = 0;
};
