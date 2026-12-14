#include "course.h"
#include <QColor>
#include <QJsonObject>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>

namespace {
const int FormulaBlock = QTextFormat::UserProperty + 1;

void applyFormatting(const QTextBlock &block, const QJsonArray &spans) {
    for (QJsonValue span : spans) {
        const QJsonObject style = span.toObject();
        const int start = style["start"].toInt(-1);
        const int length = style["length"].toInt();
        // Не выходим за границы абзаца даже после ручной правки текста в БД.
        if (start < 0 || length <= 0 || start > block.length() - 1 - length) continue;
        QTextCharFormat format;
        if (style["bold"].toBool()) format.setFontWeight(QFont::Bold);
        if (style["italic"].toBool()) format.setFontItalic(true);
        if (style["underline"].toBool()) format.setFontUnderline(true);
        const QString script = style["script"].toString();
        if (script == "sub") format.setVerticalAlignment(QTextCharFormat::AlignSubScript);
        if (script == "sup") format.setVerticalAlignment(QTextCharFormat::AlignSuperScript);
        QTextCursor cursor(block);
        cursor.setPosition(block.position() + start);
        cursor.setPosition(cursor.position() + length, QTextCursor::KeepAnchor);
        cursor.mergeCharFormat(format);
    }
}

QJsonArray formattingOf(const QTextBlock &block) {
    QJsonArray spans;
    for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
        QTextFragment part = it.fragment();
        QTextCharFormat format = part.charFormat();
        QJsonObject style;
        if (format.fontWeight() >= QFont::Bold && !block.blockFormat().headingLevel()) style["bold"] = true;
        if (format.fontItalic()) style["italic"] = true;
        if (format.fontUnderline()) style["underline"] = true;
        if (format.verticalAlignment() == QTextCharFormat::AlignSubScript) style["script"] = "sub";
        if (format.verticalAlignment() == QTextCharFormat::AlignSuperScript) style["script"] = "sup";
        if (style.isEmpty()) continue;
        style["start"] = part.position() - block.position();
        style["length"] = part.length();
        spans.append(style);
    }
    return spans;
}

void appendBlock(QTextCursor &cursor, const LectureMaterial &material) {
    QTextList *list = cursor.currentList();
    const QString &kind = material.kind;
    QTextBlockFormat block;
    QTextCharFormat text;
    block.setLineHeight(135, QTextBlockFormat::ProportionalHeight);
    block.setTopMargin(6);
    block.setBottomMargin(6);
    if (kind == "subtopic" || kind == "heading") {
        const bool main = kind == "subtopic";
        block.setHeadingLevel(main ? 2 : 3);
        block.setTopMargin(main ? 20 : 16);
        block.setBottomMargin(main ? 10 : 6);
        text.setProperty(QTextFormat::FontPixelSize, main ? 20 : 17);
        text.setFontWeight(QFont::Bold);
        text.setForeground(QColor(main ? "#00e5c0" : "#96ebd9"));
    } else if (kind == "formula") {
        block.setProperty(FormulaBlock, true);
        block.setLeftMargin(10);
        block.setRightMargin(10);
        text.setProperty(QTextFormat::FontPixelSize, 16);
        text.setForeground(QColor("#aff5e5"));
    }
    if (cursor.atStart()) {
        cursor.setBlockFormat(block);
        cursor.setBlockCharFormat(text);
    } else {
        cursor.insertBlock(block, text);
    }
    if (kind == "number" || kind == "bullet") {
        QTextListFormat::Style style = QTextListFormat::ListDisc;
        if (kind == "number") style = QTextListFormat::ListDecimal;
        if (!list || list->format().style() != style) cursor.createList(style);
        else list->add(cursor.block());
    }
    // Переносы внутри формулы не создают новые материалы.
    QString body = material.body;
    cursor.insertText(body.replace('\n', QChar::LineSeparator), text);
    applyFormatting(cursor.block(), material.formatting);
}
}

QVector<QTextBlock> LectureDocument::render(QTextDocument &document, const LectureRecord &lecture) {
    document.clear();
    QVector<QTextBlock> headings;
    QTextCursor cursor(&document);
    cursor.beginEditBlock();
    for (const Subtopic &section : lecture.subtopics) {
        appendBlock(cursor, {"subtopic", section.title, {}});
        headings.append(cursor.block());
        for (const LectureMaterial &material : section.materials) {
            appendBlock(cursor, material);
        }
    }
    cursor.endEditBlock();
    document.clearUndoRedoStacks();
    document.setModified(false);
    return headings;
}

bool LectureDocument::read(const QTextDocument &document, LectureRecord &lecture, QString &error) {
    QVector<Subtopic> sections;
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        QTextBlockFormat format = block.blockFormat();
        const QString body = block.text().replace(QChar::LineSeparator, '\n');
        if (format.headingLevel() == 2) {
            if (body.trimmed().isEmpty()) {
                error = "Укажите название подтемы.";
                return false;
            }
            sections.append(Subtopic{body.trimmed(), {}});
            continue;
        }
        // У старых дополнительных лекций могло не быть оглавления.
        if (sections.isEmpty()) {
            if (body.trimmed().isEmpty()) continue;
            sections.append(Subtopic{lecture.title, {}});
        }
        QString kind = "paragraph";
        if (block.textList()) {
            kind = block.textList()->format().style() == QTextListFormat::ListDecimal ? "number" : "bullet";
        } else if (format.headingLevel()) {
            kind = "heading";
        } else if (format.boolProperty(FormulaBlock) || format.leftMargin() == 10) {
            kind = "formula";
        }
        sections.last().materials.append({kind, body, formattingOf(block)});
    }
    if (sections.isEmpty()) {
        error = "Введите содержание лекции.";
        return false;
    }
    lecture.subtopics.swap(sections);
    return true;
}
