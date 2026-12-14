#include "repository.h"
#include "course.h"
#include "db.h"
#include "sha256.h"
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextDocument>
#include <QVariant>

namespace {
QString json(const QJsonArray &items) {
    return QString::fromUtf8(QJsonDocument(items).toJson(QJsonDocument::Compact));
}

bool insertContents(Transaction &tx, const LectureRecord &lecture, QString &error) {
    // Передаём два набора параметров, а не выполняем отдельный запрос для каждого абзаца.
    QJsonArray sections, blocks;
    int section = 0;
    for (const Subtopic &subtopic : lecture.subtopics) {
        if (subtopic.materials.isEmpty()) {
            error = "Добавьте материал в подтему «" + subtopic.title + "».";
            return false;
        }
        ++section;
        sections.append(QJsonObject{{"pos", section}, {"title", subtopic.title}});
        int position = 0;
        for (const LectureMaterial &material : subtopic.materials) {
            ++position;
            QJsonObject block;
            block["section_no"] = section;
            block["pos"] = position;
            block["kind"] = material.kind;
            block["body"] = material.body;
            block["formatting"] = material.formatting;
            blocks.append(block);
        }
    }
    QSqlQuery q(tx.db);
    return tx.execute(q, "INSERT INTO cryptolearn.subtopics (topic_id, position, title) "
                      "SELECT ?, pos, title FROM jsonb_to_recordset(CAST(? AS jsonb)) AS s(pos int, title text)",
                   {lecture.id, json(sections)}, error)
        && tx.execute(q, "INSERT INTO cryptolearn.materials (topic_id, subtopic_position, position, kind, body, formatting) "
                      "SELECT ?, section_no, pos, kind, body, formatting FROM jsonb_to_recordset(CAST(? AS jsonb)) "
                      "AS m(section_no int, pos int, kind text, body text, formatting jsonb)",
                   {lecture.id, json(blocks)}, error);
}
}

bool CourseStore::load(QVector<LectureRecord> &lectures, QString &error) {
    error.clear();
    Transaction tx;
    if (!tx.begin(error)) return false;
    QSqlQuery q(tx.db);
    if (!q.exec("SET TRANSACTION ISOLATION LEVEL REPEATABLE READ, READ ONLY") || !q.exec(
            "SELECT t.id, t.tab_title, t.title, t.is_course, t.revision, s.position, s.title, "
            "       m.kind, m.body, m.formatting::text "
            "FROM cryptolearn.topics t "
            "LEFT JOIN cryptolearn.subtopics s ON s.topic_id = t.id "
            "LEFT JOIN cryptolearn.materials m ON m.topic_id = s.topic_id AND m.subtopic_position = s.position "
            "ORDER BY t.position, s.position, m.position")) return sqlError(q.lastError(), error);

    QVector<LectureRecord> result;
    QHash<QString, int> topicIndex;
    int previousSection = 0;
    while (q.next()) {
        const QString id = q.value(0).toString();
        if (result.isEmpty() || result.last().id != id) {
            topicIndex.insert(id, result.size());
            LectureRecord topic;
            topic.id = id;
            topic.tabTitle = q.value(1).toString();
            topic.title = q.value(2).toString();
            topic.isCourseTopic = q.value(3).toBool();
            topic.revision = q.value(4).toInt();
            result.append(topic);
            previousSection = 0;
        }
        if (q.isNull(5) || q.isNull(7)) {
            error = "В базе отсутствуют подтемы или материалы: " + result.last().title;
            return false;
        }
        QVector<Subtopic> &sections = result.last().subtopics;
        const int section = q.value(5).toInt();
        if (section != previousSection) {
            sections.append(Subtopic{q.value(6).toString(), {}});
            previousSection = section;
        }
        QJsonDocument formatting = QJsonDocument::fromJson(q.value(9).toByteArray());
        if (!formatting.isArray()) {
            error = "Повреждено оформление материала: " + sections.last().title;
            return false;
        }
        // Поддерживаем и уже загруженные из SQL формулы с переносами Windows:
        // CR не должен превращать строку одной формулы в отдельный абзац.
        QString body = q.value(8).toString().replace("\r\n", "\n");
        sections.last().materials.append({q.value(7).toString(), body, formatting.array()});
    }
    if (q.lastError().isValid()) return sqlError(q.lastError(), error);

    if (!q.exec("SELECT topic_id, prompt, choices[1], choices[2], choices[3], correct_choice, explanation "
                "FROM cryptolearn.quiz_questions ORDER BY topic_id, position")) return sqlError(q.lastError(), error);
    while (q.next()) {
        int index = topicIndex.value(q.value(0).toString(), -1);
        if (index < 0) {
            error = "Вопрос теста не привязан к теме.";
            return false;
        }
        QuizQuestion question;
        question.text = q.value(1).toString();
        for (int column = 2; column <= 4; ++column) {
            question.options.append(q.value(column).toString());
        }
        // В PostgreSQL ответы нумеруются с 1, а в списке Qt — с 0.
        question.answer = q.value(5).toInt() - 1;
        question.explanation = q.value(6).toString();
        result[index].questions.append(question);
    }
    if (q.lastError().isValid()) return sqlError(q.lastError(), error);
    if (!tx.commit(error)) return false;
    lectures.swap(result);
    return true;
}

bool CourseStore::save(LectureRecord &lecture, QString &error, const QString &session) {
    error.clear();
    if (lecture.title.trimmed().isEmpty()) {
        error = "Укажите название темы.";
        return false;
    }
    if (lecture.subtopics.isEmpty()) {
        error = "Введите содержание лекции.";
        return false;
    }
    Transaction tx;
    if (!tx.beginEdit(session, error)) return false;
    QSqlQuery q(tx.db);
    if (!tx.execute(q, "UPDATE cryptolearn.topics SET title = ?, revision = revision + 1 WHERE id = ? AND revision = ?",
                 {lecture.title, lecture.id, lecture.revision}, error)) return false;
    if (q.numRowsAffected() != 1) {
        error = "Другой преподаватель изменил или удалил лекцию. Скопируйте свои правки и откройте редактор заново.";
        return false;
    }
    // Удаление подтем каскадно удаляет только их блоки. Тест и другие темы не меняются.
    if (!tx.execute(q, "DELETE FROM cryptolearn.subtopics WHERE topic_id = ?", {lecture.id}, error)
        || !insertContents(tx, lecture, error) || !tx.commit(error)) return false;
    ++lecture.revision;
    return true;
}

bool CourseStore::importLegacy(const QString &fileName, int &added, QString &error, const QString &session) {
    error.clear();
    added = 0;
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) {
        error = "Не удалось открыть файл лекций.";
        return false;
    }
    QJsonDocument data = QJsonDocument::fromJson(file.readAll());
    if (file.error() != QFile::NoError || !data.isArray()) {
        error = "Ожидается массив лекций из файла lectures.json.";
        return false;
    }
    Transaction tx;
    if (!tx.beginEdit(session, error)) return false;
    int count = 0;
    for (QJsonValue item : data.array()) {
        const QJsonObject old = item.toObject();
        const QString id = old["id"].toString();
        const QString tab = old["section"].toString("");
        const QString title = old["title"].toString();
        const QString content = old["content"].toString().replace("\r\n", "\n");
        if (id.isEmpty() || title.trimmed().isEmpty() || content.trimmed().isEmpty()) {
            error = "Некорректная запись в lectures.json. Импорт отменён.";
            return false;
        }
        // В первых двух демонстрационных лекциях ID были случайными. Сверяем
        // раздел, название и текст целиком, чтобы не отбросить правки преподавателя.
        const QByteArray body = QStringList{tab, title, content}.join(QChar::Null).toUtf8();
        if (old["courseVersion"].toInt() == 0) {
            std::string sample = sha256(body.toStdString());
            if (sample == "fc8edbfa2672ef315552b0b85ffd99565c173226fadcd7c7b02c71de15130d68"
                || sample == "50eef6d3bd59c853ab7656d7636ecce74ace48e270348c952b8472108f23e60a") continue;
        }
        QByteArray source = id.toUtf8() + '\0' + body;
        QString digest = QString::fromStdString(sha256(source.toStdString()));
        LectureRecord extra;
        extra.id = "legacy:" + digest;
        extra.title = title;
        QSqlQuery q(tx.db);
        if (!tx.execute(q, "INSERT INTO cryptolearn.topics (id, tab_title, title, is_course, source_digest) "
                        "VALUES (?, ?, ?, false, ?) ON CONFLICT (source_digest) DO NOTHING",
                     {extra.id, tab, title, digest}, error)) return false;
        if (q.numRowsAffected() == 0) continue;

        // Только однократный импорт читает прежний HTML. В таблицы попадают обычные блоки.
        QTextDocument document;
        document.setDefaultStyleSheet("p.formula {margin-left: 10px;}");
        document.setHtml(content);
        if (!LectureDocument::read(document, extra, error) || !insertContents(tx, extra, error)) return false;
        ++count;
    }
    if (!tx.commit(error)) return false;
    added = count;
    return true;
}

bool TrainerStore::load(const QString &topic, QVector<TrainingQuestion> &bank, QString &error) {
    Transaction tx;
    if (!tx.begin(error)) return false;
    QSqlQuery q(tx.db);
    if (!tx.execute(q, "SELECT question_no, section_ref, practice_method, prompt, "
                       "choices[1], choices[2], choices[3], choices[4], correct_answer, explanation "
                       "FROM cryptolearn.trainer_questions WHERE topic_id = ? ORDER BY question_no",
                    {topic}, error)) return false;
    QVector<TrainingQuestion> items;
    while (q.next()) {
        TrainingQuestion item;
        item.number = q.value(0).toInt();
        item.section = q.value(1).toString();
        item.method = q.value(2).toString();
        item.prompt = q.value(3).toString();
        if (!q.isNull(4)) {
            for (int i = 4; i < 8; ++i) item.choices.append(q.value(i).toString());
        }
        item.correctAnswer = q.value(8).toString();
        item.explanation = q.value(9).toString();
        items.append(item);
    }
    if (q.lastError().isValid()) return sqlError(q.lastError(), error);
    if (!tx.commit(error)) return false;
    bank.swap(items);
    return true;
}

bool TrainerStore::finish(const QString &ticket, const TrainingRound &round, QString &error) {
    if (!round.finished()) {
        error = "Сначала ответьте на все вопросы тренажёра.";
        return false;
    }
    QJsonArray answers;
    for (int i = 0; i < round.answers().size(); ++i) {
        answers.append(QJsonObject{{"question_no", round.questions().at(i).number},
                                   {"answer", round.answers().at(i)}});
    }
    QVariant saved;
    if (!queryValue("SELECT cryptolearn_api.finish_training(?, ?, CAST(? AS jsonb), ?)",
                    {ticket, round.topicKey(), json(answers), round.score()}, saved, error)) return false;
    if (saved.toBool()) return true;
    error = "Сеанс завершён или задания изменились. Войдите снова и начните новый вариант.";
    return false;
}
