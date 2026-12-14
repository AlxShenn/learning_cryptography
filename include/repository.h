#pragma once

#include "profile.h"
#include "quiz.h"
#include <QStringList>

// Учётные записи и статистика — accounts.cpp.
namespace AccountStore {
bool canCreateAdministrator(QString &error);
bool create(const Profile &profile, const QString &password, QString &error);
bool signIn(Profile &profile, const QString &password, bool remember, QString &ticket, QString &error);
bool rememberedStudent(const QString &ticket, QString &name, QString &error);
bool signOut(const QString &ticket, QString &error);
bool names(const QString &ticket, QStringList &names, QString &error);
bool statistics(const QString &ticket, const QString &login, Statistics &out, QString &error);
bool record(const QString &ticket, Activity activity, QString &error);
bool finishQuiz(const QString &ticket, const QString &topic, const QVector<int> &answers, int score, QString &error);
}

// Лекции и задания — lectures.cpp.
namespace CourseStore {
bool load(QVector<LectureRecord> &lectures, QString &error);
bool save(LectureRecord &lecture, QString &error, const QString &session);
bool importLegacy(const QString &fileName, int &added, QString &error, const QString &session);
}

namespace TrainerStore {
bool load(const QString &topic, QVector<TrainingQuestion> &bank, QString &error);
bool finish(const QString &ticket, const TrainingRound &round, QString &error);
}
