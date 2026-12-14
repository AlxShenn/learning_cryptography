#pragma once

#include <QJsonArray>
#include <QStringList>
#include <QTextBlock>
#include <QVector>

struct LectureMaterial {
    QString kind;
    QString body;
    QJsonArray formatting;
};

struct Subtopic {
    QString title;
    QVector<LectureMaterial> materials;
};

struct QuizQuestion {
    QString text;
    QStringList options;
    int answer; // Индекс правильного варианта, начиная с нуля.
    QString explanation;
};

struct LectureRecord {
    QString id;
    QString tabTitle;
    QString title;
    bool isCourseTopic = true;
    int revision = 0;
    QVector<Subtopic> subtopics;
    QVector<QuizQuestion> questions;
};

class QTextDocument;

namespace LectureDocument {
// Возвращает заголовки в порядке подтем для синхронизации с оглавлением.
QVector<QTextBlock> render(QTextDocument &document, const LectureRecord &lecture);
bool read(const QTextDocument &document, LectureRecord &lecture, QString &error);
}
