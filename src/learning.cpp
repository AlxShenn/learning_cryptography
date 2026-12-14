#include "learning.h"
#include <QRegularExpression>
#include <cmath>

namespace {
quint64 magnitude(qint64 number) {
    // Даже модуль минимального qint64 представим в беззнаковом типе.
    return number < 0 ? -quint64(number) : quint64(number);
}

// Буквы нумеруются от 0 (A) до 25 (Z). Поправка нужна для отрицательных сдвигов.
QChar letter(int number) {
    int index = number % 26;
    if (index < 0) index += 26;
    return QChar('A' + index);
}

bool isLatinLetter(QChar c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

bool validKey(const QString &key) {
    if (key.isEmpty()) return false;
    for (QChar c : key) {
        if (!isLatinLetter(c)) return false;
    }
    return true;
}

bool prepareText(const QString &text, QString &output, QString &error) {
    bool hasLetters = false;
    QString result = text;
    for (int i = 0; i < text.size(); ++i) {
        QChar c = text.at(i);
        if (!c.isLetter()) continue;
        if (!isLatinLetter(c)) {
            error = "Для текста используйте латинские буквы A–Z.";
            return false;
        }
        result[i] = c.toUpper();
        hasLetters = true;
    }
    if (!hasLetters) {
        error = "Введите текст с латинскими буквами A–Z.";
        return false;
    }
    output = result;
    return true;
}
}

bool Learning::euclid(const QString &first, const QString &second, GcdResult &result, QString &error) {
    bool firstOk, secondOk;
    quint64 a = magnitude(first.toLongLong(&firstOk));
    quint64 b = magnitude(second.toLongLong(&secondOk));
    if (!firstOk || !secondOk) {
        error = "Введите два целых 64-битных числа.";
        return false;
    }
    result.steps.clear();
    while (b != 0) {
        quint64 remainder = a % b;
        result.steps.append(QString("%1 = %2 * %3 + %4").arg(a).arg(b).arg(a / b).arg(remainder));
        a = b;
        b = remainder;
    }
    result.divisor = a;
    return true;
}

bool Learning::vigenere(const QString &text, const QString &key, bool decrypt, QString &output, QString &error) {
    if (!validKey(key)) {
        error = "Введите ключ из латинских букв A–Z.";
        return false;
    }
    const QString keyword = key.toUpper();
    if (!prepareText(text, output, error)) return false;

    int j = 0;
    for (int i = 0; i < output.size(); ++i) {
        if (!output.at(i).isLetter()) continue; // Пробелы и знаки не расходуют ключ.
        int x = output.at(i).unicode() - 'A';
        int shift = keyword.at(j % keyword.size()).unicode() - 'A';
        output[i] = letter(decrypt ? x - shift : x + shift);
        ++j;
    }
    return true;
}

bool Learning::caesar(const QString &text, const QString &shift, bool decrypt, QString &output, QString &error) {
    // Шифр Цезаря — частный случай аффинного шифра: a = 1.
    return affine(text, "1", shift, decrypt, output, error);
}

bool Learning::affine(const QString &text, const QString &multiplier, const QString &shift,
                      bool decrypt, QString &output, QString &error) {
    bool ok;
    int a = multiplier.toInt(&ok);
    int inverse = 0;
    if (ok && a > 0 && a < 26) {
        // Ищем обратное число: a * inverse ≡ 1 (mod 26).
        for (int i = 1; i < 26; ++i) {
            if (a * i % 26 == 1) {
                inverse = i;
                break;
            }
        }
    }
    if (!inverse) {
        error = "Множитель a должен быть от 1 до 25 и взаимно прост с 26. Например, 5.";
        return false;
    }
    int b = int(shift.toLongLong(&ok) % 26);
    if (!ok) {
        error = "Введите целый сдвиг.";
        return false;
    }
    if (!prepareText(text, output, error)) return false;

    for (int i = 0; i < output.size(); ++i) {
        if (!output.at(i).isLetter()) continue;
        int x = output.at(i).unicode() - 'A';
        output[i] = letter(decrypt ? inverse * (x - b) : a * x + b);
    }
    return true;
}

bool Learning::estimate(const QString &sample, Strength &strength, QString &error) {
    if (sample.isEmpty()) {
        error = "Введите пароль.";
        return false;
    }
    int alphabet = 0;
    if (sample.contains(QRegularExpression("[a-z]"))) alphabet += 26;
    if (sample.contains(QRegularExpression("[A-Z]"))) alphabet += 26;
    if (sample.contains(QRegularExpression("[0-9]"))) alphabet += 10;
    if (sample.contains(QRegularExpression("[а-яё]"))) alphabet += 33;
    if (sample.contains(QRegularExpression("[А-ЯЁ]"))) alphabet += 33;
    if (sample.contains(QRegularExpression("[^A-Za-zА-ЯЁа-яё0-9]"))) alphabet += 33;
    strength.bits = sample.toUcs4().size() * std::log2(double(alphabet));
    strength.percent = int(qBound(0.0, strength.bits / 128.0 * 100, 100.0));
    return true;
}
