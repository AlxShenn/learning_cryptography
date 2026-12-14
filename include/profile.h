#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>

struct Profile {
    QString login;
    bool administrator = false;
};

enum class Activity { Lectures, Euclid, Vigenere, Caesar, Affine, Analysis };

struct QuizAttempt {
    QDateTime date;
    QString topic;
    int score = 0;
    int total = 0;

    double percentage() const {
        if (total == 0) return 0;
        return 100.0 * score / total;
    }
};

// Только данные, которые можно показать. Служебных идентификаторов и секретов здесь нет.
struct Statistics {
    Profile profile;
    QDateTime registeredAt, lastLoginAt;
    qint64 signIns = 0, lectures = 0, analyses = 0;
    qint64 euclid = 0, vigenere = 0, caesar = 0, affine = 0;
    QVector<QuizAttempt> attempts;
    qint64 practiceCount() const { return euclid + vigenere + caesar + affine; }

    int bestScore() const {
        double best = 0;
        for (const QuizAttempt &attempt : attempts) {
            best = qMax(best, attempt.percentage());
        }
        return qRound(best);
    }

    int averageScore() const {
        if (attempts.isEmpty()) return 0;
        double sum = 0;
        for (const QuizAttempt &attempt : attempts) {
            sum += attempt.percentage();
        }
        return qRound(sum / attempts.size());
    }
};
