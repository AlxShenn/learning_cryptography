#include "lectureeditor.h"
#include "course.h"
#include "session.h"
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QVBoxLayout>

namespace {
QString displayTitle(const LectureRecord &lecture) {
    return lecture.isCourseTopic ? lecture.title : "Дополнительно: " + lecture.title;
}
}

LectureEditorDialog::LectureEditorDialog(const Session &current, QWidget *parent)
    : QDialog(parent), session(current) {
    setWindowTitle("Редактор лекций");
    resize(800, 600);
    QHBoxLayout *layout = new QHBoxLayout(this);
    list = new QListWidget(this);
    list->setObjectName("lectureList");
    list->setWordWrap(true);
    list->setResizeMode(QListView::Adjust);
    list->setMinimumWidth(245);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    title = new QLineEdit(this);
    title->setPlaceholderText("Название темы");
    title->setEnabled(false);
    editor = new QTextEdit(this);
    editor->setAcceptRichText(false);
    editor->setEnabled(false);
    save = new QPushButton("Сохранить", this);
    save->setEnabled(false);
    QVBoxLayout *body = new QVBoxLayout;
    body->addWidget(new QLabel("Название темы", this));
    body->addWidget(title);
    body->addWidget(editor);
    QPushButton *share = new QPushButton("Экспорт лекции в JSON", this);
    share->setEnabled(false);
    QHBoxLayout *actions = new QHBoxLayout;
    actions->addWidget(share);
    actions->addWidget(save);
    body->addLayout(actions);
    layout->addWidget(list, 1);
    layout->addLayout(body, 3);

    QString error;
    if (!session.openCourse(lectures, error) || lectures.isEmpty()) {
        editor->setEnabled(true);
        editor->setReadOnly(true);
        editor->setPlainText(error.isEmpty() ? "Лекций пока нет." : error);
        return;
    }
    for (const LectureRecord &lecture : lectures) {
        list->addItem(displayTitle(lecture));
    }
    share->setEnabled(true);
    connect(share, &QPushButton::clicked, this, &LectureEditorDialog::exportLecture);
    connect(save, &QPushButton::clicked, this, &LectureEditorDialog::saveCurrent);
    connect(editor->document(), &QTextDocument::modificationChanged, this, &LectureEditorDialog::updateSaveButton);
    connect(title, &QLineEdit::textChanged, this, &LectureEditorDialog::updateSaveButton);
    connect(list, &QListWidget::currentRowChanged, this, &LectureEditorDialog::selectLecture);
    list->setCurrentRow(0);
}

void LectureEditorDialog::selectLecture(int row) {
    if (!confirmChanges()) {
        const QSignalBlocker blocker(list);
        list->setCurrentRow(currentRow);
        return;
    }
    currentRow = row;
    const bool selected = row >= 0 && row < lectures.size();
    title->setEnabled(selected);
    title->setText(selected ? lectures.at(row).title : QString());
    editor->setEnabled(selected);
    if (selected) LectureDocument::render(*editor->document(), lectures.at(row));
    else editor->clear();
    editor->moveCursor(QTextCursor::Start);
    editor->document()->setModified(false);
    updateSaveButton();
}

void LectureEditorDialog::updateSaveButton() {
    save->setEnabled(hasChanges());
}

bool LectureEditorDialog::hasChanges() const {
    return currentRow >= 0 && currentRow < lectures.size()
        && (editor->document()->isModified() || title->text() != lectures.at(currentRow).title);
}

bool LectureEditorDialog::saveCurrent() {
    if (currentRow < 0 || currentRow >= lectures.size()) return false;
    if (editor->toPlainText().trimmed().isEmpty()) {
        QMessageBox::warning(this, "Редактор лекций", "Введите содержание лекции.");
        return false;
    }
    LectureRecord lecture = lectures.at(currentRow);
    lecture.title = title->text().trimmed();
    QString error;
    if (!LectureDocument::read(*editor->document(), lecture, error) || !session.saveLecture(lecture, error)) {
        QMessageBox::warning(this, "Редактор лекций", error);
        return false;
    }
    lectures[currentRow] = lecture;
    title->setText(lecture.title);
    list->item(currentRow)->setText(displayTitle(lecture));
    save->setEnabled(false);
    editor->document()->setModified(false);
    return true;
}

void LectureEditorDialog::exportLecture() {
    if (currentRow < 0 || currentRow >= lectures.size()) return;
    if (hasChanges()) {
        QMessageBox::warning(this, "Экспорт лекции", "Сначала сохраните изменения лекции.");
        return;
    }

    // Сохраняем только материал лекции, без ответов теста и данных пользователей.
    const LectureRecord &lecture = lectures.at(currentRow);
    QJsonObject item;
    item["id"] = lecture.id;
    item["section"] = lecture.tabTitle;
    item["title"] = lecture.title;
    item["content"] = editor->toHtml();
    QByteArray data = QJsonDocument(QJsonArray{item}).toJson();
    if (data.size() > 8 * 1024 * 1024) {
        QMessageBox::warning(this, "Экспорт лекции", "Размер лекции превышает 8 МиБ.");
        return;
    }

    QDir dir(QDir::home().filePath("CryptoLearn"));
    QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss-zzz");
    QSaveFile file(dir.filePath("lecture-" + stamp + ".json"));
    if (QFileInfo(dir.path()).isSymLink() || !dir.mkpath(".") || !file.open(QIODevice::WriteOnly)
        || file.write(data) != data.size() || !file.commit()) {
        QMessageBox::warning(this, "Экспорт лекции", "Не удалось записать файл в папку CryptoLearn.");
        return;
    }
    QString path = QDir::toNativeSeparators(file.fileName());
    QMessageBox::information(this, "Экспорт лекции", "Лекция сохранена: " + path);
}

bool LectureEditorDialog::confirmChanges() {
    if (!hasChanges()) return true;
    QMessageBox::StandardButton choice = QMessageBox::question(
        this, "Редактор лекций", "Сохранить изменения лекции?",
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (choice == QMessageBox::Save) return saveCurrent();
    return choice == QMessageBox::Discard;
}

void LectureEditorDialog::reject() {
    if (confirmChanges()) QDialog::reject();
}
