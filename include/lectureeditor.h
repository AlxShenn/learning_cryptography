#pragma once

#include "course.h"
#include <QDialog>

class Session;
class QTextEdit;
class QLineEdit;
class QListWidget;
class QPushButton;

class LectureEditorDialog : public QDialog {
    Q_OBJECT
public:
    explicit LectureEditorDialog(const Session &session, QWidget *parent = nullptr);
    void reject() override;

private:
    void selectLecture(int row);
    void updateSaveButton();
    bool hasChanges() const;
    bool saveCurrent();
    void exportLecture();
    bool confirmChanges();
    const Session &session;
    QVector<LectureRecord> lectures;
    QListWidget *list;
    QLineEdit *title;
    QTextEdit *editor;
    QPushButton *save;
    int currentRow = -1;
};
