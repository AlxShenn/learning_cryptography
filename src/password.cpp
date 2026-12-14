#include "password.h"
#include "sha256.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QUuid>

QString newSalt() {
    return QString::fromLatin1(QUuid::createUuid().toRfc4122().toHex());
}

QString hashPassword(const QString &password, const QString &salt, QString &error) {
    QString pepper = qEnvironmentVariable("LC_PEPPER");
    if (pepper.isEmpty()) {
        error = "Задайте LC_PEPPER в окружении запуска программы.";
        return {};
    }
    // Один SHA-256: соль + ":" + пароль + ":" + перец. В БД передаём только хеш.
    std::string hash = makePasswordHash(password.toStdString(), salt.toStdString(), pepper.toStdString());
    return QString::fromStdString(hash);
}

namespace {
QString directory() {
    QString root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return root.isEmpty() ? QString() : QDir(root).filePath("private");
}

bool isHexKey(const QByteArray &value) {
    return value.size() == 64 && QByteArray::fromHex(value).toHex() == value;
}
}

bool ProfileFiles::retireLegacyLogin() {
    // Не доверяем локальному списку ролей старой версии. Сами файлы оставляем владельцу.
    QSettings settings;
    if (settings.contains("session/login") || settings.contains("session/token")) settings.remove("session");
    if (settings.value("upgrade/profileNotice").toBool()) return false;
    const QDir appData(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    const QDir oldApp(QCoreApplication::applicationDirPath());
    if (!appData.exists("data/users.json") && !oldApp.exists("data/users.json")) return false;
    settings.setValue("upgrade/profileNotice", true);
    return true;
}

bool ProfileFiles::remember(const QString &ticket, QString &error) {
    QString path = directory();
    error = "Не удалось сохранить сеанс на этом компьютере.";
    if (path.isEmpty() || QFileInfo(path).isSymLink() || !QDir().mkpath(path)) return false;
    QSaveFile file(QDir(path).filePath(".session"));
    if (QFileInfo(file.fileName()).isSymLink() || !file.open(QIODevice::WriteOnly)) return false;
#ifndef Q_OS_WIN
    QFileDevice::Permissions ownerOnly = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
    if (!QFile::setPermissions(path, ownerOnly | QFileDevice::ExeOwner) || !file.setPermissions(ownerOnly)) return false;
#endif
    QByteArray key = ticket.toLatin1();
    if (!isHexKey(key) || file.write(key) != key.size() || !file.commit()) return false;
    error.clear();
    return true;
}

QString ProfileFiles::remembered() {
    QString path = directory();
    if (path.isEmpty() || QFileInfo(path).isSymLink()) return {};
    QFile file(QDir(path).filePath(".session"));
    if (QFileInfo(file).isSymLink() || !file.open(QIODevice::ReadOnly)) return {};
    QByteArray ticket = file.read(65);
    return isHexKey(ticket) ? QString::fromLatin1(ticket) : QString();
}

bool ProfileFiles::forget() {
    QString path = directory();
    if (path.isEmpty() || QFileInfo(path).isSymLink()) return false;
    QFile file(QDir(path).filePath(".session"));
    return !file.exists() || file.remove();
}
