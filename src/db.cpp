#include "db.h"
#include <QUuid>

bool sqlError(const QSqlError &cause, QString &error) {
    // Показываем причину, но не передаём в окно служебные сведения PostgreSQL.
    QString code = cause.nativeErrorCode();
    if (code == "42P01" || code == "3F000" || code == "42883")
        error = "База приложения не настроена. Обратитесь к администратору.";
    else if (code == "42501")
        error = "Недостаточно прав для этой операции. Проверьте режим входа.";
    else if (code == "55P03" || code == "57014")
        error = "Сервер не ответил вовремя. Повторите операцию позже.";
    else if (code == "23505")
        error = "Такая запись уже существует.";
    else
        error = "Не удалось выполнить операцию с базой. Проверьте подключение и повторите попытку.";
    return false;
}

bool Transaction::begin(QString &error) {
    error.clear();

    if (QSqlDatabase::isDriverAvailable("QPSQL"))
        db = QSqlDatabase::addDatabase("QPSQL", QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (!db.isValid()) {
        error = "Не установлен драйвер базы данных. Обратитесь к преподавателю.";
        return false;
    }
    // Учётные данные подключения берёт libpq; паролей в проекте нет.
    db.setDatabaseName(qEnvironmentVariable("PGDATABASE", "cryptolearn"));
    db.setConnectOptions("connect_timeout=5;application_name=LearningCryptography");
    if (!db.open()) {
        error = "Не удалось подключиться к серверу. Проверьте соединение и повторите попытку.";
        return false;
    }
    if (!db.transaction()) return sqlError(db.lastError(), error);
    active = true;
    QSqlQuery q(db);

    if (!q.exec("SET LOCAL statement_timeout = '5s'")) return sqlError(q.lastError(), error);
    return true;
}

bool Transaction::execute(QSqlQuery &query, const QString &sql,
                          const QVariantList &parameters, QString &error) {
    if (query.prepare(sql)) {
        for (const QVariant &value : parameters) {
            query.addBindValue(value);
        }
        if (query.exec()) return true;
    }
    QSqlError cause = query.lastError();
    db.rollback();
    active = false;
    return sqlError(cause, error);
}

bool Transaction::beginEdit(const QString &session, QString &error) {
    if (!begin(error)) return false;

    QSqlQuery query(db);
    if (!execute(query, "SELECT set_config('cryptolearn.session_key', ?, true)", {session}, error)
        || !execute(query, "SELECT cryptolearn_api.may_edit_course()", {}, error)) return false;
    if (query.next() && query.value(0).toBool()) return true;

    error = "Сеанс администратора завершён. Скопируйте изменения и войдите заново.";
    return false;
}

bool Transaction::commit(QString &error) {
    if (!db.commit()) return sqlError(db.lastError(), error);
    active = false;
    return true;
}

Transaction::~Transaction() {
    const QString name = db.connectionName();
    if (name.isEmpty()) return;
    if (active) db.rollback();
    db.close();
    db = QSqlDatabase();
    QSqlDatabase::removeDatabase(name);
}

bool queryValue(const QString &sql, const QVariantList &fields, QVariant &result, QString &error) {
    Transaction tx;
    if (!tx.begin(error)) return false;
    QSqlQuery query(tx.db);
    if (!tx.execute(query, sql, fields, error)) return false;
    if (!query.next()) return sqlError(query.lastError(), error);
    result = query.value(0);
    return tx.commit(error);
}
