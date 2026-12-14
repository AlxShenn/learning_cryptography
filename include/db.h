#pragma once

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

bool sqlError(const QSqlError &cause, QString &error);
bool queryValue(const QString &sql, const QVariantList &fields, QVariant &result, QString &error);

// Одно короткое соединение на операцию. Незавершённая запись откатывается.
class Transaction {
public:
    Transaction() = default;
    Transaction(const Transaction &) = delete;
    Transaction &operator=(const Transaction &) = delete;
    ~Transaction();
    bool begin(QString &error);
    bool execute(QSqlQuery &query, const QString &sql,
                 const QVariantList &parameters, QString &error);
    bool beginEdit(const QString &session, QString &error);
    bool commit(QString &error);
    QSqlDatabase db;
private:
    bool active = false;
};
