#pragma once

#include <QString>
#include <QStringList>

namespace Learning {
struct GcdResult {
    QStringList steps;
    quint64 divisor = 0;
};
struct Strength {
    double bits = 0.0;
    int percent = 0;
};

bool euclid(const QString &first, const QString &second, GcdResult &result, QString &error);
bool vigenere(const QString &text, const QString &key, bool decrypt, QString &output, QString &error);
bool caesar(const QString &text, const QString &shift, bool decrypt, QString &output, QString &error);
bool affine(const QString &text, const QString &multiplier, const QString &shift, bool decrypt,
            QString &output, QString &error);
bool estimate(const QString &sample, Strength &strength, QString &error);
}
