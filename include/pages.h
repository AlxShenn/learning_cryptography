#pragma once

#include "profile.h"
#include <QStringList>
#include <QWidget>

class Session;
class QHBoxLayout;
class QButtonGroup;
class QPushButton;
class QTabWidget;
class QVBoxLayout;
class QGridLayout;
class QLabel;

// Общие элементы оформления.
QLabel *makeLabel(const QString &text, const QString &style = {}, bool wrap = false);
QPushButton *makeButton(const QString &text, const QString &style = {});

// Выбор ответа в итоговом тесте и в тренажёре.
QButtonGroup *addOptions(QVBoxLayout *layout, int count, QPushButton *action);
void showOptions(QButtonGroup *group, const QStringList &options);

// У всех учебных страниц есть заголовок, возврат в меню и место для сообщения.
class StudentPage : public QWidget {
    Q_OBJECT
signals:
    void backRequested();

protected:
    StudentPage(const Session &session, const QString &title, QWidget *parent);
    QTabWidget *addTabs();
    void record(Activity activity);
    const Session &session;
    QVBoxLayout *contentLayout;
    QGridLayout *header;
private:
    QLabel *notice;
};

class LecturePage : public StudentPage {
    Q_OBJECT
public:
    explicit LecturePage(const Session &session, QWidget *parent);
};

class PracticePage : public StudentPage {
    Q_OBJECT
public:
    explicit PracticePage(const Session &session, QWidget *parent);
private:
    void addEuclidTab(QTabWidget *tabs);
    void addCipherTab(QTabWidget *tabs, Activity cipher, const QString &title, const QString &hint);
};

class PasswordAnalyzerPage : public StudentPage {
    Q_OBJECT
public:
    explicit PasswordAnalyzerPage(const Session &session, QWidget *parent);
};

// Один и тот же отчёт. Только у преподавателя есть список для выбора профиля.
class StatisticsPage : public StudentPage {
    Q_OBJECT
public:
    explicit StatisticsPage(const Session &session, QWidget *parent);
private:
    void showProfile(const QString &login);
    QHBoxLayout *body;
    QWidget *details = nullptr;
};
