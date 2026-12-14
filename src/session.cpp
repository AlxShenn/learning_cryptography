#include "session.h"
#include "password.h"
#include "quiz.h"
#include "repository.h"

namespace {
bool validLogin(const QString &login, QString &error) {
    bool valid = login.size() >= 3 && login.size() <= 20;
    for (QChar c : login) {
        bool letter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        bool digit = c >= '0' && c <= '9';
        if (!letter && !digit && c != '_') {
            valid = false;
            break;
        }
    }
    if (!valid) {
        error = "Логин: от 3 до 20 символов. Допустимы латинские буквы, цифры и знак подчёркивания.";
    }
    return valid;
}
}

bool Session::canCreateAdministrator(QString &error) const {
    return ticket.isEmpty() && AccountStore::canCreateAdministrator(error);
}

bool Session::registerAccount(const QString &login, const QString &password, bool administrator, QString &error) {
    QString name = login.trimmed();
    if (!validLogin(name, error)) return false;
    if (password.size() < 8) {
        error = "Пароль должен содержать не менее 8 символов.";
        return false;
    }
    if (administrator && !canCreateAdministrator(error)) {
        if (error.isEmpty()) error = "Создание администратора недоступно.";
        return false;
    }
    return AccountStore::create({name, administrator}, password, error);
}

bool Session::signIn(const QString &login, const QString &password, bool administrator, bool remember, QString &error) {
    if (!ticket.isEmpty()) {
        error = "Сначала завершите текущий сеанс.";
        return false;
    }
    Profile profile{login.trimmed(), administrator};
    if (profile.login.isEmpty() || password.isEmpty()) {
        error = "Заполните логин и пароль.";
        return false;
    }
    if (!validLogin(profile.login, error)) return false;
    remember = remember && !administrator;
    if (!AccountStore::signIn(profile, password, remember, ticket, error)) return false;
    user = profile;
    remembered = remember;
    return true;
}

bool Session::resume(QString &error) {
    error.clear();
    if (!ticket.isEmpty()) return false;
    const bool upgrading = ProfileFiles::retireLegacyLogin();
    QString saved = ProfileFiles::remembered();
    if (saved.isEmpty()) {
        if (upgrading) error = "После обновления создайте аккаунт заново. Старые локальные данные сохранены.";
        return false;
    }
    QString login;
    if (!AccountStore::rememberedStudent(saved, login, error)) return false;
    if (login.isEmpty()) {
        ProfileFiles::forget();
        return false;
    }
    user = {login, false};
    ticket = saved;
    remembered = true;
    return true;
}

bool Session::signOut(QString &error) {
    const bool removed = ProfileFiles::forget();
    const bool ended = ticket.isEmpty() || AccountStore::signOut(ticket, error);
    ticket.clear();
    user = {};
    remembered = false;
    if (!removed) error = "Не удалось удалить файл сохранённого сеанса. Проверьте права на запись.";
    return removed && ended;
}

void Session::finish() {
    if (!remembered && !ticket.isEmpty()) {
        QString error;
        signOut(error);
    }
}

bool Session::authorized(bool adminOnly, QString &error) const {
    if (ticket.isEmpty()) error = "Войдите в систему.";
    else if (adminOnly && !user.administrator) error = "Требуется вход администратора.";
    else return true;
    return false;
}

bool Session::names(QStringList &logins, QString &error) const {
    return authorized(true, error) && AccountStore::names(ticket, logins, error);
}

bool Session::statistics(const QString &login, Statistics &result, QString &error) const {
    if (!authorized(login.compare(user.login, Qt::CaseInsensitive) != 0, error)) return false;
    return AccountStore::statistics(ticket, login, result, error);
}

bool Session::record(Activity activity, QString &error) const {
    return authorized(false, error) && AccountStore::record(ticket, activity, error);
}

bool Session::finishQuiz(const Quiz &quiz, QString &error) const {
    if (!quiz.finished()) {
        error = "Ответьте на все вопросы теста.";
        return false;
    }
    return authorized(false, error) && AccountStore::finishQuiz(ticket, quiz.topicKey(), quiz.answers(), quiz.score(), error);
}

bool Session::startTraining(const QVector<LectureRecord> &course, int topicIndex,
                            TrainingRound &round, QString &error) const {
    if (!authorized(false, error)) return false;
    if (user.administrator || topicIndex < 0 || topicIndex >= course.size() || !course.at(topicIndex).isCourseTopic) {
        error = "Выберите основную тему в режиме пользователя.";
        return false;
    }
    const LectureRecord &topic = course.at(topicIndex);
    QVector<TrainingQuestion> bank, available;
    if (!TrainerStore::load(topic.id, bank, error)) return false;
    // Не спрашиваем по удалённым преподавателем разделам, в том числе в «Итогах».
    for (const TrainingQuestion &question : bank) {
        if (question.source(course)) available.append(question);
    }
    return round.start(topic.id, available, error);
}

bool Session::finishTraining(const TrainingRound &round, QString &error) const {
    return authorized(false, error) && TrainerStore::finish(ticket, round, error);
}

bool Session::openCourse(QVector<LectureRecord> &lectures, QString &error) const {
    return authorized(false, error) && CourseStore::load(lectures, error);
}

bool Session::saveLecture(LectureRecord &lecture, QString &error) const {
    return authorized(true, error) && CourseStore::save(lecture, error, ticket);
}

bool Session::importLectures(const QString &file, int &count, QString &error) const {
    return authorized(true, error) && CourseStore::importLegacy(file, count, error, ticket);
}
