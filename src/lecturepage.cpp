#include "pages.h"
#include "course.h"
#include "quiz.h"
#include "session.h"
#include <QAbstractTextDocumentLayout>
#include <QButtonGroup>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStringList>
#include <QTabWidget>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QVBoxLayout>

namespace {
class SelfCheck : public QWidget {
public:
    SelfCheck(const Session &current, const LectureRecord &lecture, QWidget *parent)
        : QWidget(parent), session(current), quiz(lecture) {
        setObjectName("selfCheck");
        QVBoxLayout *layout = new QVBoxLayout(this);
        layout->setContentsMargins(22, 20, 22, 20);
        layout->setSpacing(12);
        progress = makeLabel({}, "mutedLabel");
        prompt = makeLabel({}, "question", true);
        layout->addWidget(progress);
        layout->addWidget(prompt);
        action = makeButton("Проверить");
        answers = addOptions(layout, quiz.question().options.size(), action);
        feedback = makeLabel({}, {}, true);
        layout->addWidget(feedback);
        layout->addStretch();
        layout->addWidget(action);
        connect(action, &QPushButton::clicked, this, &SelfCheck::advance);
        showQuestion();
    }

private:
    void showQuestion() {
        const QuizQuestion &question = quiz.question();
        progress->setText(QString("Вопрос %1 из %2").arg(quiz.number()).arg(quiz.size()));
        prompt->setText(question.text);
        showOptions(answers, question.options);
        feedback->clear();
        action->setText("Проверить");
        action->setEnabled(false);
    }

    void advance() {
        if (quiz.checked()) {
            quiz.next();
            showQuestion();
            return;
        }
        if (!quiz.submit(answers->checkedId())) return;
        for (QAbstractButton *button : answers->buttons()) {
            button->setEnabled(false);
        }
        QString result = (quiz.correct() ? "Верно. " : "Неверно. ") + quiz.question().explanation;
        if (quiz.finished()) {
            result += QString("\n\nИтог: %1 из %2.").arg(quiz.score()).arg(quiz.size());
            QString error;
            if (session.finishQuiz(quiz, error)) result += " Результат сохранён.";
            else result += " Результат не сохранён. " + error;
        }
        feedback->setText(result);
        action->setText(quiz.finished() ? "Пройти ещё раз" : "Следующий вопрос");
    }

    const Session &session;
    Quiz quiz;
    QLabel *progress, *prompt, *feedback;
    QButtonGroup *answers;
    QPushButton *action;
};

class Reader : public QWidget {
public:
    Reader(const QString &title, QWidget *parent) : QWidget(parent) {
        QVBoxLayout *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 14, 0, 0);
        layout->setSpacing(12);
        layout->addWidget(makeLabel(title, "topicTitle", true));

        QSplitter *split = new QSplitter(this);
        split->setObjectName("lectureSplit");
        split->setHandleWidth(12);
        split->setChildrenCollapsible(false);
        layout->addWidget(split, 1);
        outline = new QListWidget(split);
        outline->setObjectName("lectureList");
        outline->setWordWrap(true);
        outline->setResizeMode(QListView::Adjust);
        outline->setTextElideMode(Qt::ElideNone);
        outline->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        outline->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        outline->setMinimumWidth(170);
        outline->setMaximumWidth(340);
        outline->setCursor(Qt::PointingHandCursor);

        pages = new QStackedWidget(split);
        pages->setObjectName("articleStack");
        browser = new QTextBrowser(pages);
        browser->setObjectName("lectureText");
        browser->setOpenLinks(false);
        pages->addWidget(browser);
        split->setStretchFactor(0, 0);
        split->setStretchFactor(1, 1);
        split->setSizes({260, 580});
    }

    void setTopic(const Session &session, const LectureRecord &topic) {
        headings = LectureDocument::render(*browser->document(), topic);
        browser->moveCursor(QTextCursor::Start);
        for (const Subtopic &section : topic.subtopics) {
            outline->addItem(section.title);
        }
        if (!topic.questions.isEmpty()) {
            pages->addWidget(new SelfCheck(session, topic, pages));
            outline->addItem("Итоговый тест");
        }
        connect(outline, &QListWidget::currentRowChanged, this, &Reader::jumpTo);
        // Повторный щелчок возвращает к началу уже выбранного подраздела.
        connect(outline, &QListWidget::itemClicked, this, [this] { jumpTo(outline->currentRow()); });
        connect(browser->verticalScrollBar(), &QScrollBar::valueChanged, this, &Reader::updateOutline);
        outline->setCurrentRow(0);
    }

    void setAdditionalLectures(const QVector<LectureRecord> &lectures) {
        for (const LectureRecord &lecture : lectures) outline->addItem(lecture.title);
        connect(outline, &QListWidget::currentRowChanged, this, [this, lectures](int row) {
            if (row < 0 || row >= lectures.size()) return;
            LectureDocument::render(*browser->document(), lectures.at(row));
            browser->moveCursor(QTextCursor::Start);
        });
        outline->setCurrentRow(0);
    }

private:
    void updateOutline(int value) {
        if (jumping || pages->currentWidget() != browser) return;
        int row = headings.size() - 1;
        if (value == 0 || value < browser->verticalScrollBar()->maximum()) {
            while (row > 0 && offset(row) > value + 1) --row;
        }
        // Выделяем текущую подтему, не вызывая обратную прокрутку через jumpTo.
        QSignalBlocker blocker(outline);
        outline->setCurrentRow(row);
    }

    void jumpTo(int row) {
        if (row < 0) return;
        if (row == headings.size()) {
            pages->setCurrentIndex(1);
            return;
        }
        // В конце документа несколько заголовков могут помещаться на одном экране.
        // От прокрутки по оглавлению не должна меняться выбранная строка.
        jumping = true;
        pages->setCurrentWidget(browser);
        browser->verticalScrollBar()->setValue(offset(row));
        jumping = false;
    }

    int offset(int row) const {
        if (row == 0) return 0;
        QTextDocument *doc = browser->document();
        return qRound(doc->documentLayout()->blockBoundingRect(headings.at(row)).top() - doc->documentMargin());
    }

    QListWidget *outline;
    QStackedWidget *pages;
    QTextBrowser *browser;
    QVector<QTextBlock> headings;
    bool jumping = false;
};
}

LecturePage::LecturePage(const Session &current, QWidget *parent)
    : StudentPage(current, "Лекции", parent) {
    QVector<LectureRecord> lectures;
    QString error;
    if (!session.openCourse(lectures, error) || lectures.isEmpty()) {
        if (error.isEmpty()) error = "Лекций пока нет.";
        else error += "\n\nДля повторного подключения откройте раздел заново.";
        QLabel *message = makeLabel(error, {}, true);
        message->setAlignment(Qt::AlignCenter);
        contentLayout->addWidget(message, 1);
        return;
    }
    record(Activity::Lectures);
    QTabWidget *tabs = addTabs();
    QVector<LectureRecord> additional;
    for (const LectureRecord &lecture : lectures) {
        if (!lecture.isCourseTopic) {
            additional.append(lecture);
            continue;
        }
        Reader *reader = new Reader(lecture.title, tabs);
        reader->setTopic(session, lecture);
        const int tab = tabs->addTab(reader, lecture.tabTitle.isEmpty() ? lecture.title : lecture.tabTitle);
        tabs->setTabToolTip(tab, lecture.title);
    }
    if (!additional.isEmpty()) {
        Reader *reader = new Reader("Дополнительные лекции", tabs);
        reader->setAdditionalLectures(additional);
        tabs->addTab(reader, "Ещё");
    }
}
