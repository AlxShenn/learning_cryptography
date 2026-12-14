#include "repository.h"
#include "password.h"
#include "db.h"
#include <QJsonDocument>
#include <QJsonObject>

namespace {
QString activityName(Activity activity) {
    switch (activity) {
    case Activity::Lectures: return "lectures";
    case Activity::Euclid: return "euclid";
    case Activity::Vigenere: return "vigenere";
    case Activity::Caesar: return "caesar";
    case Activity::Affine: return "affine";
    case Activity::Analysis: return "analysis";
    }
    return {};
}

qint64 activityCount(const QJsonObject &counters, Activity activity) {
    QString name = activityName(activity);
    return counters.value(name).toVariant().toLongLong();
}
}

bool AccountStore::canCreateAdministrator(QString &error) {
    QVariant result;
    if (!queryValue("SELECT cryptolearn_api.can_create_administrator()", {}, result, error)) return false;
    return result.toBool();
}

bool AccountStore::create(const Profile &profile, const QString &password, QString &error) {
    QString salt = newSalt();
    QString hash = hashPassword(password, salt, error);
    if (hash.isEmpty()) return false;

    QVariant result;
    if (!queryValue("SELECT cryptolearn_api.register_sha256(?, ?, ?, ?)",
                    {profile.login, salt, hash, profile.administrator}, result, error)) return false;
    if (result == "ok") return true;
    if (result == "duplicate" || result == "reserved") error = "Логин уже занят. Выберите другой.";
    else if (result == "forbidden") error = "Создание администратора недоступно на этом рабочем месте.";
    else error = "Проверьте данные для регистрации.";

    return false;
}

bool AccountStore::signIn(Profile &profile, const QString &password, bool remember, QString &ticket, QString &error) {
    Transaction tx;
    if (!tx.begin(error)) return false;

    QSqlQuery q(tx.db);
    if (!tx.execute(q, "SELECT cryptolearn_api.login_salt(?)", {profile.login}, error)) return false;
    if (!q.next()) return sqlError(q.lastError(), error);

    QString salt = q.value(0).toString();
    QString hash = hashPassword(password, salt, error);
    if (hash.isEmpty()) return false;
    if (!tx.execute(q, "SELECT display_name, session_key FROM cryptolearn_api.sign_in_sha256(?, ?, ?, ?)",
                    {profile.login, hash, profile.administrator, remember}, error)) return false;

    if (!q.next()) {
        error = "Не удалось войти. Проверьте логин, пароль и режим входа.";
        return false;
    }
    QString newTicket = q.value(1).toString();
    if (remember && !ProfileFiles::remember(newTicket, error)) return false;
    if (!remember && !ProfileFiles::forget()) {
        error = "Не удалось удалить предыдущий сохранённый сеанс.";
        return false;
    }
    if (!tx.commit(error)) {
        if (remember) ProfileFiles::forget();
        return false;
    }
    profile.login = q.value(0).toString();
    ticket = newTicket;
    return true;
}

bool AccountStore::rememberedStudent(const QString &ticket, QString &name, QString &error) {
    QVariant result;
    if (!queryValue("SELECT cryptolearn_api.remembered_student(?)", {ticket}, result, error)) return false;
    name = result.toString();
    return true;
}

bool AccountStore::signOut(const QString &ticket, QString &error) {
    QVariant result;
    return queryValue("SELECT cryptolearn_api.sign_out(?)", {ticket}, result, error);
}

bool AccountStore::names(const QString &ticket, QStringList &names, QString &error) {
    Transaction tx;
    if (!tx.begin(error)) return false;
    QSqlQuery q(tx.db);
    if (!tx.execute(q, "SELECT * FROM cryptolearn_api.account_names(?)", {ticket}, error)) return false;
    QStringList result;
    while (q.next()) result.append(q.value(0).toString());
    if (q.lastError().isValid()) return sqlError(q.lastError(), error);
    if (result.isEmpty()) {
        error = "Список недоступен. Войдите заново как администратор.";
        return false;
    }
    if (!tx.commit(error)) return false;
    names.swap(result);
    return true;
}

bool AccountStore::statistics(const QString &ticket, const QString &login, Statistics &out, QString &error) {
    Transaction tx;
    if (!tx.begin(error)) return false;
    QSqlQuery q(tx.db);
    if (!tx.execute(q, "SELECT display_name, admin_mode, registration_date, last_sign_in, sign_ins, "
                       "activity_counts::text, attempt_date, quiz_title, correct, total "
                       "FROM cryptolearn_api.statistics(?, ?)", {ticket, login}, error)) return false;
    if (!q.next()) {
        error = "Статистика недоступна. Проверьте права и войдите заново.";
        return false;
    }
    Statistics result;
    result.profile = {q.value(0).toString(), q.value(1).toBool()};
    result.registeredAt = q.value(2).toDateTime();
    result.lastLoginAt = q.value(3).toDateTime();
    result.signIns = q.value(4).toLongLong();

    QJsonObject counters = QJsonDocument::fromJson(q.value(5).toByteArray()).object();
    result.lectures = activityCount(counters, Activity::Lectures);
    result.analyses = activityCount(counters, Activity::Analysis);
    result.euclid = activityCount(counters, Activity::Euclid);
    result.vigenere = activityCount(counters, Activity::Vigenere);
    result.caesar = activityCount(counters, Activity::Caesar);
    result.affine = activityCount(counters, Activity::Affine);

    // В первой строке уже есть профиль. Дата пуста, если попыток ещё не было.
    do {
        if (q.isNull(6)) continue;
        QuizAttempt attempt;
        attempt.date = q.value(6).toDateTime();
        attempt.topic = q.value(7).toString();
        attempt.score = q.value(8).toInt();
        attempt.total = q.value(9).toInt();
        result.attempts.append(attempt);
    } while (q.next());
    if (q.lastError().isValid()) return sqlError(q.lastError(), error);
    if (!tx.commit(error)) return false;
    out = result;
    return true;
}

bool AccountStore::record(const QString &ticket, Activity activity, QString &error) {
    QVariant result;
    if (!queryValue("SELECT cryptolearn_api.record_activity(?, ?)", {ticket, activityName(activity)}, result, error)) return false;
    if (result.toBool()) return true;
    error = "Сеанс завершён. Войдите снова.";
    return false;
}

bool AccountStore::finishQuiz(const QString &ticket, const QString &topic, const QVector<int> &answers,
                              int score, QString &error) {
    QStringList choices;
    for (int index : answers) choices.append(QString::number(index + 1));
    QVariant result;
    if (!queryValue("SELECT cryptolearn_api.finish_quiz(?, ?, CAST(? AS integer[]), ?)",
                    {ticket, topic, "{" + choices.join(',') + "}", score}, result, error)) return false;
    if (result.toBool()) return true;
    error = "Сеанс завершён или вопросы изменились. Войдите снова и откройте тест заново.";
    return false;
}
