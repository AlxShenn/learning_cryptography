#include "trainerpage.h"
#include "course.h"
#include "session.h"
#include <QButtonGroup>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStyle>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>

namespace {
// Сохраняем выделение ответа ученика, но отличаем ошибку от правильного варианта.
void mark(QWidget *widget, bool correct) {
    widget->setProperty("correct", correct);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}
}

TrainerPage::TrainerPage(const Session &current, QWidget *parent)
    : StudentPage(current, "Тренажёр", parent) {
    QString error;
    if (!session.openCourse(course, error) || course.isEmpty()) {
        QLabel *message = makeLabel(error.isEmpty() ? "Тем для тренировки пока нет." : error, {}, true);
        message->setAlignment(Qt::AlignCenter);
        contentLayout->addWidget(message, 1);
        return;
    }
    navigation = makeButton("Все темы", "backButton");
    header->addWidget(navigation, 0, 2, Qt::AlignRight);
    pages = new QStackedWidget;
    pages->setObjectName("trainingPages");
    contentLayout->addWidget(pages, 1);
    picker = buildPicker();
    exercise = buildExercise();
    summary = buildSummary();
    reader = new QTextBrowser;
    reader->setObjectName("lectureText");
    reader->setOpenLinks(false);
    pages->addWidget(picker);
    pages->addWidget(exercise);
    pages->addWidget(summary);
    pages->addWidget(reader);
    connect(navigation, &QPushButton::clicked, this, [this] {
        if (pages->currentWidget() == reader) {
            pages->setCurrentWidget(exercise);
            navigation->setText("Все темы");
            action->setFocus();
        } else chooseTopic();
    });
    chooseTopic();
}

QWidget *TrainerPage::buildPicker() {
    QWidget *view = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(view);
    layout->setContentsMargins(12, 0, 12, 0);
    layout->setSpacing(10);
    layout->addWidget(makeLabel("Выберите тему", "topicTitle"));
    layout->addWidget(makeLabel("В варианте 7 заданий: 3 по теории и 4 на расчёт или наоборот. "
                            "После каждого ответа доступен разбор.", "mutedLabel", true));
    loadError = makeLabel({}, "trainingWarning", true);
    layout->addWidget(loadError);
    QScrollArea *area = new QScrollArea;
    area->setWidgetResizable(true);
    QWidget *list = new QWidget;
    QVBoxLayout *options = new QVBoxLayout(list);
    options->setContentsMargins(0, 4, 0, 4);
    options->setSpacing(9);
    for (int i = 0; i < course.size(); ++i) {
        const LectureRecord &lecture = course.at(i);
        if (!lecture.isCourseTopic) continue;
        QPushButton *open = makeButton(QString(lecture.title).replace('&', "&&"), "trainerTopic");
        open->setMinimumHeight(46);
        QHBoxLayout *row = new QHBoxLayout(open);
        QLabel *arrow = makeLabel("→", "topicArrow");
        arrow->setAttribute(Qt::WA_TransparentForMouseEvents);
        row->addWidget(arrow, 0, Qt::AlignRight);
        options->addWidget(open);
        connect(open, &QPushButton::clicked, this, [this, i] { begin(i); });
    }
    if (options->count() == 0) options->addWidget(makeLabel("Основных тем пока нет."));
    options->addStretch();
    area->setWidget(list);
    layout->addWidget(area, 1);
    return view;
}

QWidget *TrainerPage::buildExercise() {
    QWidget *view = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(view);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);
    QHBoxLayout *heading = new QHBoxLayout;
    topic = makeLabel({}, "topicTitle", true);
    progress = makeLabel({}, "mutedLabel");
    heading->addWidget(topic, 1);
    heading->addWidget(progress);
    layout->addLayout(heading);
    bar = new QProgressBar;
    bar->setTextVisible(false);
    bar->setFixedHeight(6);
    layout->addWidget(bar);

    scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    QFrame *panel = new QFrame;
    panel->setObjectName("trainingPanel");
    QVBoxLayout *body = new QVBoxLayout(panel);
    body->setContentsMargins(18, 14, 18, 14);
    body->setSpacing(8);
    kind = makeLabel({}, "trainingKind");
    prompt = makeLabel({}, "question", true);
    body->addWidget(kind);
    body->addWidget(prompt);
    action = makeButton("Проверить", "primaryButton");
    choices = addOptions(body, 4, action);
    input = new QLineEdit;
    input->setPlaceholderText("Введите результат — одно целое число");
    body->addWidget(input);
    validation = makeLabel({}, "trainingWarning", true);
    body->addWidget(validation);
    feedback = new QFrame;
    feedback->setObjectName("trainingFeedback");
    QVBoxLayout *review = new QVBoxLayout(feedback);
    review->setContentsMargins(12, 9, 12, 9);
    verdict = makeLabel({}, "trainingVerdict", true);
    explanation = makeLabel({}, {}, true);
    review->addWidget(verdict);
    review->addWidget(explanation);
    body->addWidget(feedback);
    body->addStretch();
    scroll->setWidget(panel);
    layout->addWidget(scroll, 1);

    QHBoxLayout *footer = new QHBoxLayout;
    reference = makeButton({}, "linkButton");
    footer->addWidget(reference);
    footer->addStretch();
    action->setMinimumWidth(215);
    footer->addWidget(action);
    layout->addLayout(footer);
    connect(input, &QLineEdit::textChanged, this, [this](const QString &text) {
        validation->hide();
        action->setEnabled(!text.trimmed().isEmpty());
    });
    connect(input, &QLineEdit::returnPressed, action, &QPushButton::click);
    connect(action, &QPushButton::clicked, this, &TrainerPage::advance);
    connect(reference, &QPushButton::clicked, this, &TrainerPage::readSection);
    return view;
}

QWidget *TrainerPage::buildSummary() {
    QWidget *view = new QWidget;
    QVBoxLayout *layout = new QVBoxLayout(view);
    layout->setSpacing(16);
    layout->addStretch();
    resultTitle = makeLabel({}, "topicTitle", true);
    resultScore = makeLabel({}, "trainingScore");
    breakdown = makeLabel({});
    saved = makeLabel({}, "mutedLabel", true);
    for (QLabel *item : {resultTitle, resultScore, breakdown, saved}) {
        item->setAlignment(Qt::AlignCenter);
        layout->addWidget(item);
    }
    QPushButton *retry = makeButton("Новый вариант", "primaryButton");
    retry->setMinimumWidth(225);
    layout->addWidget(retry, 0, Qt::AlignHCenter);
    connect(retry, &QPushButton::clicked, this, [this] { begin(selected); });
    layout->addStretch();
    return view;
}

void TrainerPage::chooseTopic() {
    navigation->hide();
    loadError->hide();
    pages->setCurrentWidget(picker);
}

void TrainerPage::begin(int row) {
    QString error;
    if (!session.startTraining(course, row, round, error)) {
        chooseTopic();
        loadError->setText(error);
        loadError->show();
        return;
    }
    selected = row;
    bar->setRange(0, round.size());
    topic->setText(course.at(row).title);
    navigation->show();
    pages->setCurrentWidget(exercise);
    showQuestion();
}

void TrainerPage::showQuestion() {
    const TrainingQuestion &question = round.question();
    progress->setText(QString("Вопрос %1 из %2").arg(round.number()).arg(round.size()));
    bar->setValue(round.answers().size());
    const bool numeric = question.choices.isEmpty();
    if (!question.practical()) kind->setText("Теория · выберите один ответ");
    else if (numeric) kind->setText("Практика · введите число");
    else kind->setText("Практика · выберите результат");
    prompt->setText(question.prompt);
    showOptions(choices, question.choices);
    input->clear();
    input->setEnabled(true);
    input->setVisible(numeric);
    validation->hide();
    feedback->hide();
    reference->hide();
    action->setText("Проверить");
    action->setEnabled(false);
    scroll->verticalScrollBar()->setValue(0);
    if (numeric) input->setFocus();
    else choices->button(0)->setFocus();
}

void TrainerPage::advance() {
    if (round.checked()) {
        if (round.next()) showQuestion();
        else showSummary();
        return;
    }
    QString error;
    if (!round.submit(choices->checkedId(), input->text(), error)) {
        validation->setText(error);
        validation->show();
        input->setFocus();
        input->selectAll();
        return;
    }
    showFeedback();
    if (round.finished()) {
        if (session.finishTraining(round, error)) {
            saved->setText("Результат сохранён в статистике.");
        } else {
            saved->setText("Результат не сохранён. " + error);
            validation->setText(saved->text());
            validation->show();
        }
    }
    action->setText(round.finished() ? "К результатам" : "Следующий вопрос");
    action->setFocus();
}

void TrainerPage::showFeedback() {
    const TrainingQuestion &question = round.question();
    if (question.choices.isEmpty()) {
        input->setEnabled(false);
        mark(input, round.correct());
    } else {
        for (QAbstractButton *option : choices->buttons()) {
            option->setEnabled(false);
            mark(option, question.choices.at(choices->id(option)) == question.correctAnswer);
        }
    }
    bar->setValue(round.answers().size());
    verdict->setText(round.correct() ? "Верно!" : "Неверно. Правильный ответ: " + question.correctAnswer);
    mark(verdict, round.correct());
    explanation->setText((question.practical() ? "Решение: " : "Пояснение: ") + question.explanation);
    feedback->show();
    const Subtopic *section = question.source(course);
    reference->setText(section ? "К лекции: " + QString(section->title).replace('&', "&&")
                               : "Раздел " + question.section + " недоступен");
    reference->setEnabled(section != nullptr);
    reference->show();
    // На небольших экранах после перерасчёта разметки прокручиваем до разбора.
    QTimer::singleShot(0, this, [this] {
        if (feedback->isVisible()) scroll->ensureWidgetVisible(feedback, 0, 8);
    });
}

void TrainerPage::readSection() {
    const Subtopic *section = round.question().source(course);
    if (!section) return;
    LectureRecord excerpt;
    excerpt.subtopics.append(*section);
    LectureDocument::render(*reader->document(), excerpt);
    reader->moveCursor(QTextCursor::Start);
    navigation->setText("← К вопросу");
    pages->setCurrentWidget(reader);
}

void TrainerPage::showSummary() {
    resultTitle->setText(course.at(selected).title);
    resultScore->setText(QString("Верно: %1 из %2").arg(round.score()).arg(round.size()));
    breakdown->setText(QString("Теория: %1 из %2    ·    Практика: %3 из %4")
                       .arg(round.theoryScore()).arg(round.theoryCount())
                       .arg(round.practiceScore()).arg(round.practiceCount()));
    pages->setCurrentWidget(summary);
}
