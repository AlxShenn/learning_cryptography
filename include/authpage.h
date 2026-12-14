#pragma once

#include <QWidget>

class Session;
class QDialog;
class QLineEdit;
class QComboBox;
class QCheckBox;
class QPushButton;
class QLabel;

class AuthPage : public QWidget {
    Q_OBJECT
public:
    explicit AuthPage(Session &session, QWidget *parent = nullptr);
    void restoreRememberedLogin();
    void clearSession();

signals:
    void authenticated();
    void exitRequested();

private slots:
    void clearFields();
    void changeRole();
    void performLogin();
    void openRegistration();

private:
    void submit(const QString &login, const QString &password, QPushButton *button, QDialog *dialog = nullptr);

    Session &session;
    QLabel *subtitle;
    QPushButton *loginButton;
    QPushButton *registerLink;
    QLineEdit *loginEdit;
    QLineEdit *passwordEdit;
    QComboBox *roleCombo;
    QCheckBox *rememberCheck;
};
