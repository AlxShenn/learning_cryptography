#pragma once

#include "pages.h"
#include "quiz.h"

class QFrame;
class QLineEdit;
class QProgressBar;
class QScrollArea;
class QStackedWidget;
class QTextBrowser;

class TrainerPage : public StudentPage {
    Q_OBJECT
public:
    explicit TrainerPage(const Session &session, QWidget *parent);
private:
    QWidget *buildPicker();
    QWidget *buildExercise();
    QWidget *buildSummary();
    void begin(int row);
    void showQuestion();
    void advance();
    void showFeedback();
    void readSection();
    void showSummary();
    void chooseTopic();

    QVector<LectureRecord> course;
    int selected = -1;
    TrainingRound round;
    QStackedWidget *pages;
    QWidget *picker, *exercise, *summary;
    QTextBrowser *reader;
    QPushButton *navigation, *action, *reference;
    QLabel *loadError, *topic, *progress, *kind, *prompt, *validation;
    QProgressBar *bar;
    QScrollArea *scroll;
    QButtonGroup *choices;
    QLineEdit *input;
    QFrame *feedback;
    QLabel *verdict, *explanation;
    QLabel *resultTitle, *resultScore, *breakdown, *saved;
};
