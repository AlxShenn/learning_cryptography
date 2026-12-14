#pragma once

#include <QMainWindow>

class AuthPage;
class QLabel;
class QStackedWidget;
class Session;
class StudentPage;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(Session &session, QWidget *parent = nullptr);

private:
    QWidget *createStudentMenu();
    QWidget *createAdminMenu();
    void handleLogin();
    void handleLogout();
    void openPage(StudentPage *page);
    void showStatistics();
    void importLectures();

    Session &session;
    QStackedWidget *pages;
    AuthPage *auth;
    QWidget *studentMenu, *adminMenu;
    QLabel *welcome;
};
