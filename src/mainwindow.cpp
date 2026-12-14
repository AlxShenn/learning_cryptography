#include "mainwindow.h"
#include "authpage.h"
#include "lectureeditor.h"
#include "pages.h"
#include "session.h"
#include "trainerpage.h"
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

MainWindow::MainWindow(Session &current, QWidget *parent)
    : QMainWindow(parent), session(current) {
    setWindowTitle("Обучающая система «Learning Cryptography»");
    resize(900, 600);
    pages = new QStackedWidget(this);
    setCentralWidget(pages);

    auth = new AuthPage(session, pages);
    studentMenu = createStudentMenu();
    adminMenu = createAdminMenu();
    pages->addWidget(auth);
    pages->addWidget(studentMenu);
    pages->addWidget(adminMenu);
    connect(auth, &AuthPage::authenticated, this, &MainWindow::handleLogin);
    connect(auth, &AuthPage::exitRequested, this, &QWidget::close);
    auth->restoreRememberedLogin();
}

void MainWindow::handleLogin() {
    const Profile &user = session.profile();
    welcome->setText("Добро пожаловать, " + user.login);
    pages->setCurrentWidget(user.administrator ? adminMenu : studentMenu);
}

void MainWindow::handleLogout() {
    welcome->clear();
    auth->clearSession();
    pages->setCurrentWidget(auth);
}

// Запоминаем меню, из которого пришли. При выходе удаляем страницу с данными пользователя.
void MainWindow::openPage(StudentPage *page) {
    QWidget *home = pages->currentWidget();
    pages->addWidget(page);
    pages->setCurrentWidget(page);
    connect(page, &StudentPage::backRequested, this, [this, page, home] {
        pages->setCurrentWidget(home);
        pages->removeWidget(page);
        page->deleteLater();
    });
}

void MainWindow::showStatistics() {
    openPage(new StatisticsPage(session, pages));
}

namespace {
QPushButton *addCard(QHBoxLayout *cardsRow, const QString &heading, const QString &description,
                     const QString &buttonText) {
    QFrame *card = new QFrame;
    card->setObjectName("card");
    card->setFrameShape(QFrame::StyledPanel);
    card->setMinimumSize(180, 220);
    QVBoxLayout *layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 20, 14, 16);
    layout->setSpacing(12);

    QLabel *title = makeLabel(heading, "title");
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);

    QLabel *desc = makeLabel(description, {}, true);
    desc->setAlignment(Qt::AlignCenter);
    layout->addWidget(desc, 1);

    QPushButton *btn = makeButton(buttonText);
    layout->addWidget(btn);

    cardsRow->addWidget(card, 1);
    return btn;
}
}

QWidget *MainWindow::createStudentMenu() {
    QWidget *menu = new QWidget(pages);
    menu->setObjectName("homeMenu");
    QVBoxLayout *layout = new QVBoxLayout(menu);
    layout->setContentsMargins(30, 30, 30, 30);
    layout->setSpacing(25);

    QVBoxLayout *heading = new QVBoxLayout;
    heading->setSpacing(6);
    welcome = makeLabel({}, "welcomeLabel");
    heading->addWidget(makeLabel("Главное меню", "header"), 0, Qt::AlignCenter);
    heading->addWidget(welcome, 0, Qt::AlignCenter);
    heading->addWidget(makeLabel("Выберите раздел для продолжения обучения.", "mutedLabel"), 0, Qt::AlignCenter);
    layout->addLayout(heading);

    QHBoxLayout *cardsRow = new QHBoxLayout;
    cardsRow->setSpacing(14);

    QPushButton *lectures = addCard(cardsRow, "Лекции", "Теория, примеры и итоговый тест", "Перейти");
    QPushButton *practice = addCard(cardsRow, "Практика", "Алгоритм Евклида и три шифра", "Перейти");
    QPushButton *trainer = addCard(cardsRow, "Тренажёр", "Семь заданий по выбранной теме", "Выбрать тему");
    QPushButton *analysis = addCard(cardsRow, "Анализ", "Проверка стойкости пароля", "Перейти");
    layout->addStretch();
    layout->addLayout(cardsRow);
    layout->addStretch();

    QHBoxLayout *actions = new QHBoxLayout;
    actions->setSpacing(16);
    QPushButton *statistics = makeButton("Статистика");
    QPushButton *logout = makeButton("Выйти из аккаунта", "ghostButton");
    statistics->setMinimumSize(220, 42);
    logout->setMinimumSize(220, 42);
    actions->addStretch();
    actions->addWidget(statistics);
    actions->addWidget(logout);
    actions->addStretch();
    layout->addLayout(actions);

    connect(lectures, &QPushButton::clicked, this, [this] { openPage(new LecturePage(session, pages)); });
    connect(practice, &QPushButton::clicked, this, [this] { openPage(new PracticePage(session, pages)); });
    connect(trainer, &QPushButton::clicked, this, [this] { openPage(new TrainerPage(session, pages)); });
    connect(analysis, &QPushButton::clicked, this, [this] { openPage(new PasswordAnalyzerPage(session, pages)); });
    connect(statistics, &QPushButton::clicked, this, &MainWindow::showStatistics);
    connect(logout, &QPushButton::clicked, this, &MainWindow::handleLogout);
    return menu;
}

QWidget *MainWindow::createAdminMenu() {
    QWidget *menu = new QWidget(pages);
    menu->setObjectName("homeMenu");
    QVBoxLayout *layout = new QVBoxLayout(menu);
    layout->setContentsMargins(40, 30, 40, 30);
    layout->addWidget(makeLabel("Панель администратора", "header"), 0, Qt::AlignCenter);
    QLabel *hint = makeLabel("Управляйте курсом и следите за результатами обучения.", "mutedLabel");
    layout->addWidget(hint, 0, Qt::AlignCenter);
    layout->addStretch();

    QPushButton *lectures = makeButton("Управление лекциями");
    QPushButton *users = makeButton("Статистика пользователей");
    QPushButton *importButton = makeButton("Импорт лекций из JSON");
    for (QPushButton *button : {lectures, users, importButton}) {
        button->setMinimumSize(400, 46);
        layout->addWidget(button, 0, Qt::AlignHCenter);
        layout->addSpacing(6);
    }
    layout->addStretch();
    QPushButton *logout = makeButton("Завершить сеанс", "ghostButton");
    layout->addWidget(logout, 0, Qt::AlignHCenter);

    connect(importButton, &QPushButton::clicked, this, &MainWindow::importLectures);
    connect(logout, &QPushButton::clicked, this, &MainWindow::handleLogout);
    connect(users, &QPushButton::clicked, this, &MainWindow::showStatistics);
    connect(lectures, &QPushButton::clicked, this, [this] {
        LectureEditorDialog editor(session, this);
        editor.exec();
    });
    return menu;
}

void MainWindow::importLectures() {
    const QDir dir(QDir::home().filePath("CryptoLearn"));
    if (QFileInfo(dir.path()).isSymLink() || !dir.mkpath(".")) {
        QMessageBox::warning(this, "Импорт лекций", "Не удалось открыть папку CryptoLearn.");
        return;
    }
    QString source = QFileDialog::getOpenFileName(this, "Импорт лекций", dir.path(), "Лекции (*.json)");
    if (source.isEmpty()) return;
    const QFileInfo file(source);
    if (!file.isFile() || file.isSymLink() || file.dir().canonicalPath() != dir.canonicalPath()
        || file.suffix().toLower() != "json" || file.size() > 8 * 1024 * 1024) {
        QMessageBox::warning(this, "Импорт лекций", "Выберите файл JSON до 8 МиБ в папке " + dir.path());
        return;
    }
    if (QMessageBox::question(this, "Импорт лекций",
            "Добавить лекции из файла во вкладку «Ещё» общего курса? "
            "Текущий курс не будет заменён.", QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    int added = 0;
    QString error;
    if (!session.importLectures(source, added, error)) {
        QMessageBox::warning(this, "Импорт лекций", error);
        return;
    }
    QMessageBox::information(this, "Импорт лекций", QString("Добавлено лекций: %1. Повторы пропущены.").arg(added));
}
