#include "mainwindow.h"
#include "session.h"
#include <QApplication>
#include <QFile>
#include <QThreadPool>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("CryptoLearn");
    QApplication::setOrganizationName("CryptoLearn");

    QFile styleFile(":/styles/style.qss");
    if (styleFile.open(QFile::ReadOnly | QFile::Text))
        app.setStyleSheet(QString::fromUtf8(styleFile.readAll()));

    Session session;
    MainWindow window(session);
    window.show();
    const int status = app.exec();
    // Окно могли закрыть, пока в рабочем потоке проверялся пароль.
    QThreadPool::globalInstance()->waitForDone();
    session.finish();
    return status;
}
