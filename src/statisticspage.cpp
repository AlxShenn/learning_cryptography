#include "pages.h"
#include "session.h"
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {
QLabel *message(const QString &text) {
    QLabel *item = makeLabel(text, "mutedLabel", true);
    item->setAlignment(Qt::AlignCenter);
    return item;
}

QString localDate(const QDateTime &value) {
    return value.isValid() ? value.toLocalTime().toString("dd.MM.yyyy  HH:mm") : QString("—");
}

QFrame *profileCard(const Statistics &s) {
    QFrame *card = new QFrame;
    card->setObjectName("profileCard");
    QGridLayout *grid = new QGridLayout(card);
    grid->setContentsMargins(18, 12, 18, 12);
    grid->setHorizontalSpacing(16);
    grid->addWidget(makeLabel(s.profile.login, "profileName"), 0, 0);
    grid->addWidget(makeLabel(s.profile.administrator ? "Администратор" : "Пользователь"), 0, 1);
    grid->addWidget(makeLabel(QString("Входов: %1").arg(s.signIns)), 0, 2, Qt::AlignRight);
    grid->addWidget(makeLabel("Регистрация", "mutedLabel"), 1, 0);
    grid->addWidget(makeLabel("Последний вход", "mutedLabel"), 1, 1);
    grid->addWidget(makeLabel(localDate(s.registeredAt)), 2, 0);
    grid->addWidget(makeLabel(localDate(s.lastLoginAt)), 2, 1);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    return card;
}

struct Metric {
    QString name;
    QString value;
};

QFrame *metrics(const QString &title, const QVector<Metric> &values) {
    QFrame *box = new QFrame;
    box->setObjectName("metricCard");
    QGridLayout *layout = new QGridLayout(box);
    layout->setContentsMargins(15, 12, 15, 12);
    layout->setHorizontalSpacing(10);
    layout->setVerticalSpacing(6);
    layout->addWidget(makeLabel(title, "metricTitle"), 0, 0, 1, 2);
    int row = 1;
    for (const Metric &entry : values) {
        layout->addWidget(makeLabel(entry.name, "mutedLabel"), row, 0);
        layout->addWidget(makeLabel(entry.value, "metricValue"), row, 1, Qt::AlignRight);
        ++row;
    }
    layout->setRowStretch(row, 1);
    return box;
}

QWidget *history(const Statistics &s) {
    if (s.attempts.isEmpty()) {
        QString hint = "Завершённых попыток пока нет.";
        if (!s.profile.administrator) hint += "\nВыберите тему в «Тренажёре» или пройдите тест в «Лекциях» → «Итоги».";
        return message(hint);
    }
    QTableWidget *table = new QTableWidget(s.attempts.size(), 4);
    table->setObjectName("attemptHistory");
    table->setHorizontalHeaderLabels({"Дата и время", "Тема", "Баллы", "Результат"});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->verticalHeader()->hide();
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setShowGrid(false);
    table->setAlternatingRowColors(true);
    table->setWordWrap(true);
    table->setTextElideMode(Qt::ElideNone);
    table->verticalHeader()->setMinimumSectionSize(34);
    table->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    for (int i = 0; i < s.attempts.size(); ++i) {
        const QuizAttempt &attempt = s.attempts.at(i);
        table->setItem(i, 0, new QTableWidgetItem(attempt.date.toLocalTime().toString("dd.MM.yyyy  HH:mm:ss")));
        table->setItem(i, 1, new QTableWidgetItem(attempt.topic));
        table->setItem(i, 2, new QTableWidgetItem(QString("%1 из %2").arg(attempt.score).arg(attempt.total)));
        table->setItem(i, 3, new QTableWidgetItem(QString::number(qRound(attempt.percentage())) + "%"));
        for (int j = 0; j < table->columnCount(); ++j)
            table->item(i, j)->setTextAlignment(Qt::AlignCenter);
    }
    return table;
}

QWidget *report(const Statistics &s) {
    QWidget *view = new QWidget;
    view->setObjectName("statisticsReport");
    QVBoxLayout *layout = new QVBoxLayout(view);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);
    layout->addWidget(profileCard(s));
    QHBoxLayout *cards = new QHBoxLayout;
    cards->setSpacing(10);
    cards->addWidget(metrics("Занятия", {
        {"Открытия лекций", QString::number(s.lectures)}, {"Практика", QString::number(s.practiceCount())},
        {"Анализ пароля", QString::number(s.analyses)}}), 1);
    cards->addWidget(metrics("Практика", {
        {"Евклид", QString::number(s.euclid)}, {"Виженер", QString::number(s.vigenere)},
        {"Цезарь", QString::number(s.caesar)}, {"Аффинный шифр", QString::number(s.affine)}}), 1);
    cards->addWidget(metrics("Тест и тренажёр", {
        {"Попытки", QString::number(s.attempts.size())},
        {"Лучший балл", s.attempts.isEmpty() ? "—" : QString::number(s.bestScore()) + "%"},
        {"Средний балл", s.attempts.isEmpty() ? "—" : QString::number(s.averageScore()) + "%"}}), 1);
    layout->addLayout(cards);
    layout->addWidget(makeLabel("История результатов", "topicTitle"));
    layout->addWidget(history(s), 1);
    return view;
}
}

StatisticsPage::StatisticsPage(const Session &current, QWidget *parent)
    : StudentPage(current, current.profile().administrator ? "Статистика пользователей" : "Статистика", parent) {
    body = new QHBoxLayout;
    body->setSpacing(16);
    contentLayout->addLayout(body, 1);
    if (!session.profile().administrator) {
        showProfile(session.profile().login);
        return;
    }

    QStringList names;
    QString error;
    if (!session.names(names, error)) {
        body->addWidget(message(error));
        return;
    }
    QVBoxLayout *side = new QVBoxLayout;
    QLineEdit *filter = new QLineEdit;
    filter->setPlaceholderText("Поиск по логину");
    filter->setClearButtonEnabled(true);
    filter->setFixedWidth(190);
    QListWidget *list = new QListWidget;
    list->setObjectName("lectureList");
    list->setFixedWidth(190);
    list->addItems(names);
    side->addWidget(filter);
    side->addWidget(list);
    body->addLayout(side);
    connect(list, &QListWidget::currentTextChanged, this, &StatisticsPage::showProfile);
    connect(filter, &QLineEdit::textChanged, this, [list](const QString &text) {
        QString search = text.trimmed();
        int first = -1;
        for (int row = 0; row < list->count(); ++row) {
            QListWidgetItem *item = list->item(row);
            item->setHidden(!item->text().contains(search, Qt::CaseInsensitive));
            if (first < 0 && !item->isHidden()) first = row;
        }
        list->setCurrentRow(first);
    });
    list->setCurrentRow(0);
}

void StatisticsPage::showProfile(const QString &login) {
    delete details;
    Statistics s;
    QString error;
    if (login.isEmpty()) details = message("Пользователь не найден.");
    else if (!session.statistics(login, s, error)) details = message(error);
    else details = report(s);
    body->addWidget(details, 1);
}
