#include "authpage.h"
#include "pages.h"
#include "session.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <QtConcurrentRun>

namespace {
class RegistrationDialog : public QDialog {
public:
    RegistrationDialog(QWidget *parent) : QDialog(parent) {}

    // Не закрывать форму во время записи, в том числе клавишей Esc.
    void reject() override {
        if (isEnabled()) QDialog::reject();
    }
};

void addField(QVBoxLayout *layout, const QString &name, QWidget *input) {
    QVBoxLayout *field = new QVBoxLayout;
    field->setSpacing(6);
    QLabel *label = makeLabel(name, "fieldLabel");
    label->setBuddy(input);
    field->addWidget(label);
    field->addWidget(input);
    layout->addLayout(field);
}

QPushButton *addButton(QVBoxLayout *layout, const QString &text, const QString &style, int height) {
    QPushButton *button = makeButton(text, style);
    button->setMinimumHeight(height);
    button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    layout->addWidget(button);
    return button;
}
}

AuthPage::AuthPage(Session &current, QWidget *parent)
    : QWidget(parent), session(current) {
    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(40, 16, 40, 16);
    outer->addStretch();

    QFrame *card = new QFrame(this);
    card->setObjectName("authCard");
    card->setMaximumWidth(560);
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    QVBoxLayout *layout = new QVBoxLayout(card);
    layout->setContentsMargins(40, 24, 40, 22);
    layout->setSpacing(10);

    QVBoxLayout *heading = new QVBoxLayout;
    heading->setSpacing(4);
    QLabel *title = makeLabel("Learning Cryptography", "authTitle");
    title->setAlignment(Qt::AlignCenter);
    heading->addWidget(title);

    subtitle = makeLabel("Вход в обучающую систему", "authSubtitle", true);
    subtitle->setAlignment(Qt::AlignCenter);
    heading->addWidget(subtitle);
    layout->addLayout(heading);
    layout->addSpacing(8);

    roleCombo = new QComboBox(card);
    roleCombo->setObjectName("modeCombo");
    roleCombo->addItems({"Пользователь", "Администратор"});
    roleCombo->setMinimumHeight(40);
    roleCombo->setCursor(Qt::PointingHandCursor);
    addField(layout, "Режим входа", roleCombo);

    loginEdit = new QLineEdit(card);
    loginEdit->setObjectName("roundedEdit");
    loginEdit->setPlaceholderText("Введите логин");
    loginEdit->setMinimumHeight(42);
    addField(layout, "Логин", loginEdit);

    passwordEdit = new QLineEdit(card);
    passwordEdit->setObjectName("roundedEdit");
    passwordEdit->setEchoMode(QLineEdit::Password);
    passwordEdit->setPlaceholderText("Введите пароль");
    passwordEdit->setMinimumHeight(42);
    addField(layout, "Пароль", passwordEdit);

    rememberCheck = new QCheckBox("Запомнить меня", card);
    rememberCheck->setCursor(Qt::PointingHandCursor);
    layout->addWidget(rememberCheck, 0, Qt::AlignLeft);
    layout->addSpacing(4);

    loginButton = addButton(layout, "Войти", "primaryButton", 48);
    loginButton->setDefault(true);
    QPushButton *cancelBtn = addButton(layout, "Отмена", "ghostButton", 42);
    QPushButton *exitBtn = addButton(layout, "Выйти", "ghostButton", 42);

    registerLink = makeButton("Создать аккаунт", "linkButton");
    registerLink->setFlat(true);
    layout->addWidget(registerLink, 0, Qt::AlignHCenter);

    QHBoxLayout *centerRow = new QHBoxLayout;
    centerRow->addStretch();
    centerRow->addWidget(card, 1);
    centerRow->addStretch();
    outer->addLayout(centerRow);
    outer->addStretch();

    connect(loginButton, &QPushButton::clicked, this, &AuthPage::performLogin);
    connect(passwordEdit, &QLineEdit::returnPressed, loginButton, &QPushButton::click);
    connect(cancelBtn, &QPushButton::clicked, this, &AuthPage::clearFields);
    connect(exitBtn, &QPushButton::clicked, this, &AuthPage::exitRequested);
    connect(registerLink, &QPushButton::clicked, this, &AuthPage::openRegistration);
    connect(roleCombo, &QComboBox::currentTextChanged, this, &AuthPage::changeRole);
}

void AuthPage::changeRole() {
    bool administrator = roleCombo->currentIndex() == 1;
    rememberCheck->setVisible(!administrator);
    rememberCheck->setChecked(false);
    passwordEdit->clear();
    QString error;
    const bool available = !administrator || session.canCreateAdministrator(error);
    registerLink->setVisible(available);
    registerLink->setText(administrator ? "Создать администратора" : "Создать аккаунт");
    if (!error.isEmpty()) subtitle->setText(error);
    else if (administrator) subtitle->setText("Вход с рабочего места преподавателя");
    else subtitle->setText("Вход в обучающую систему");
}

void AuthPage::restoreRememberedLogin() {
    QString error;
    if (session.resume(error)) emit authenticated();
    else if (!error.isEmpty()) subtitle->setText(error);
}

void AuthPage::clearFields() {
    loginEdit->clear();
    passwordEdit->clear();
    roleCombo->setCurrentIndex(0);
    rememberCheck->setChecked(false);
    subtitle->setText("Вход в обучающую систему");
    loginEdit->setFocus();
}

void AuthPage::clearSession() {
    QString error;
    if (!session.signOut(error)) QMessageBox::warning(this, "Завершение сеанса", error);
    clearFields();
}

void AuthPage::performLogin() {
    const QString password = passwordEdit->text();
    passwordEdit->clear();
    submit(loginEdit->text(), password, loginButton);
}

// Если передан диалог, создаём аккаунт. На основной форме выполняем вход.
void AuthPage::submit(const QString &login, const QString &password, QPushButton *button, QDialog *dialog) {
    const bool registration = dialog != nullptr;
    const bool administrator = roleCombo->currentIndex() == 1;
    const bool remember = rememberCheck->isChecked();
    QWidget *form = this;
    if (dialog) form = dialog;
    const QString text = button->text();
    button->setText(registration ? "Создаём…" : "Проверяем данные…");
    form->setEnabled(false);

    // Когда ответ придёт, снова включаем форму и показываем результат.
    QFutureWatcher<QString> *watcher = new QFutureWatcher<QString>(form);
    connect(watcher, &QFutureWatcher<QString>::finished, form, [=] {
        const QString error = watcher->result();
        watcher->deleteLater();
        button->setText(text);
        form->setEnabled(true);
        if (!error.isEmpty()) {
            QMessageBox::warning(form, text, error);
        } else if (dialog) {
            dialog->accept();
        } else {
            clearFields();
            emit authenticated();
        }
    });

    // Пароль проверяется в фоне. Окно не зависает, виджеты здесь не нужны.
    Session *account = &session;
    watcher->setFuture(QtConcurrent::run([=] {
        QString error;
        bool ok;
        if (registration) ok = account->registerAccount(login, password, administrator, error);
        else ok = account->signIn(login, password, administrator, remember, error);
        if (!ok && error.isEmpty()) error = "Не удалось выполнить операцию.";
        return error;
    }));
}

void AuthPage::openRegistration() {
    const bool administrator = roleCombo->currentIndex() == 1;
    RegistrationDialog dialog(this);
    dialog.setWindowTitle(administrator ? "Создать администратора" : "Создать аккаунт пользователя");
    dialog.setMinimumWidth(480);
    QFormLayout form(&dialog);
    form.setContentsMargins(22, 20, 22, 20);
    form.setSpacing(12);
    form.addRow(new QLabel(administrator ? "Первый администратор курса" : "Новый пользователь", &dialog));
    QLineEdit login(loginEdit->text().trimmed()), password, confirmation;
    login.setPlaceholderText("3–20 символов: A–Z, a–z, 0–9, _");
    password.setEchoMode(QLineEdit::Password);
    password.setPlaceholderText("Не менее 8 символов");
    confirmation.setEchoMode(QLineEdit::Password);
    form.addRow("Логин", &login);
    form.addRow("Пароль", &password);
    form.addRow("Повторите пароль", &confirmation);
    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QPushButton *create = buttons.button(QDialogButtonBox::Ok);
    create->setText("Создать");
    buttons.button(QDialogButtonBox::Cancel)->setText("Отмена");
    form.addRow(&buttons);
    connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (password.text() != confirmation.text()) {
            QMessageBox::warning(&dialog, "Регистрация", "Пароли не совпадают.");
            return;
        }
        submit(login.text(), password.text(), create, &dialog);
    });
    if (dialog.exec() == QDialog::Accepted) {
        loginEdit->setText(login.text().trimmed());
        passwordEdit->clear();
        passwordEdit->setFocus();
        if (administrator) registerLink->hide();
        subtitle->setText("Аккаунт создан. Введите пароль для входа.");
    }
}
