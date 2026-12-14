#pragma once

#include "course.h"
#include "profile.h"

class Quiz;
class TrainingRound;

// Окна работают с текущим пользователем через Session. Ключ сеанса остаётся здесь.
class Session {
public:
    Session() = default;
    Session(const Session &) = delete;
    Session &operator=(const Session &) = delete;
    const Profile &profile() const { return user; }
    bool canCreateAdministrator(QString &error) const;
    bool registerAccount(const QString &login, const QString &password, bool administrator, QString &error);
    bool signIn(const QString &login, const QString &password, bool administrator, bool remember, QString &error);
    bool resume(QString &error);
    bool signOut(QString &error);
    void finish();

    bool names(QStringList &logins, QString &error) const;
    bool statistics(const QString &login, Statistics &result, QString &error) const;
    bool record(Activity activity, QString &error) const;
    bool finishQuiz(const Quiz &quiz, QString &error) const;
    bool startTraining(const QVector<LectureRecord> &course, int topicIndex,
                       TrainingRound &round, QString &error) const;
    bool finishTraining(const TrainingRound &round, QString &error) const;
    bool openCourse(QVector<LectureRecord> &lectures, QString &error) const;
    bool saveLecture(LectureRecord &lecture, QString &error) const;
    bool importLectures(const QString &file, int &count, QString &error) const;
private:
    bool authorized(bool adminOnly, QString &error) const;
    Profile user;
    QString ticket;
    bool remembered = false;
};
