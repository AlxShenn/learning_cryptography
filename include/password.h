#pragma once

#include <QString>

QString newSalt();
QString hashPassword(const QString &password, const QString &salt, QString &error);

namespace ProfileFiles {
bool retireLegacyLogin();
bool remember(const QString &ticket, QString &error);
QString remembered();
bool forget();
}
