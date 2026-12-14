#include "pages.h"
#include "learning.h"
#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QTabWidget>
#include <QTextBrowser>
#include <QVBoxLayout>

PracticePage::PracticePage(const Session &current, QWidget *parent)
    : StudentPage(current, "Практика", parent) {
    QTabWidget *tabs = addTabs();
    addEuclidTab(tabs);
    addCipherTab(tabs, Activity::Vigenere, "Шифр Виженера",
                 "Пример: ATTACK, ключ LEMON. Пробелы и знаки не расходуют буквы ключа.");
    addCipherTab(tabs, Activity::Caesar, "Шифр Цезаря",
                 "Пример: ZOO, сдвиг 3. После Z счёт продолжается с A.");
    addCipherTab(tabs, Activity::Affine, "Аффинный шифр",
                 "Пример: ADZ, множитель 5, сдвиг 8. Сначала умножаем номер буквы, затем прибавляем сдвиг.");
}

void PracticePage::addEuclidTab(QTabWidget *tabs) {
    QWidget *euclid = new QWidget(tabs);
    QVBoxLayout *layout = new QVBoxLayout(euclid);
    layout->setContentsMargins(0, 14, 0, 0);
    layout->setSpacing(10);
    QLineEdit *a = new QLineEdit(euclid);
    a->setPlaceholderText("Первое целое число (a)");
    QLineEdit *b = new QLineEdit(euclid);
    b->setPlaceholderText("Второе целое число (b)");
    layout->addWidget(a);
    layout->addWidget(b);
    QPushButton *calc = makeButton("Вычислить НОД");
    layout->addWidget(calc);
    QTextBrowser *res = new QTextBrowser(euclid);
    res->setPlaceholderText("Здесь появятся шаги вычисления НОД.");
    layout->addWidget(res);
    connect(calc, &QPushButton::clicked, this, [=] {
        Learning::GcdResult result;
        QString error;
        if (!Learning::euclid(a->text(), b->text(), result, error)) {
            res->setPlainText(error);
            return;
        }
        QString steps = result.steps.join("<br>");
        if (!steps.isEmpty()) steps += "<br>";
        res->setHtml(steps + "<b>НОД = " + QString::number(result.divisor) + "</b>");
        record(Activity::Euclid);
    });
    tabs->addTab(euclid, "Алгоритм Евклида");
}

void PracticePage::addCipherTab(QTabWidget *tabs, Activity cipher, const QString &title, const QString &hint) {
    QWidget *page = new QWidget(tabs);
    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 14, 0, 0);
    layout->setSpacing(10);
    layout->addWidget(makeLabel(hint, "mutedLabel", true));
    QLineEdit *text = new QLineEdit(page);
    text->setPlaceholderText("Текст (латиница)");
    layout->addWidget(text);
    QLineEdit *multiplier = nullptr;
    if (cipher == Activity::Affine) {
        multiplier = new QLineEdit(page);
        multiplier->setPlaceholderText("Множитель a (взаимно прост с 26)");
        layout->addWidget(multiplier);
    }
    QLineEdit *key = new QLineEdit(page);
    key->setPlaceholderText(cipher == Activity::Vigenere ? "Ключ (A–Z)" : "Сдвиг (целое число)");
    layout->addWidget(key);
    QHBoxLayout *buttons = new QHBoxLayout;
    QPushButton *encryptButton = makeButton("Зашифровать");
    QPushButton *decryptButton = makeButton("Расшифровать");
    buttons->addWidget(encryptButton);
    buttons->addWidget(decryptButton);
    layout->addLayout(buttons);
    QTextBrowser *result = new QTextBrowser(page);
    result->setPlaceholderText("Здесь появится результат преобразования.");
    layout->addWidget(result);

    // У обеих кнопок одна форма. Отличается только направление преобразования.
    QButtonGroup *actions = new QButtonGroup(page);
    actions->addButton(encryptButton);
    actions->addButton(decryptButton);
    connect(actions, &QButtonGroup::idClicked, this, [=](int id) {
        bool decrypt = actions->button(id) == decryptButton;
        QString output, error;
        bool ok;
        if (cipher == Activity::Vigenere) {
            ok = Learning::vigenere(text->text(), key->text(), decrypt, output, error);
        } else if (cipher == Activity::Caesar) {
            ok = Learning::caesar(text->text(), key->text(), decrypt, output, error);
        } else {
            ok = Learning::affine(text->text(), multiplier->text(), key->text(), decrypt, output, error);
        }
        result->setPlainText(ok ? output : error);
        if (ok) record(cipher);
    });
    tabs->addTab(page, title);
}

PasswordAnalyzerPage::PasswordAnalyzerPage(const Session &current, QWidget *parent)
    : StudentPage(current, "Анализ пароля", parent) {
    QFrame *panel = new QFrame;
    panel->setObjectName("analysisPanel");
    panel->setMaximumWidth(560);
    QVBoxLayout *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(28, 28, 28, 28);
    layout->setSpacing(16);
    QLineEdit *pass = new QLineEdit(panel);
    pass->setEchoMode(QLineEdit::Password);
    pass->setPlaceholderText("Введите учебный пример пароля");
    layout->addWidget(pass);
    QPushButton *analyze = makeButton("Анализировать");
    layout->addWidget(analyze);
    QProgressBar *bar = new QProgressBar(panel);
    bar->setRange(0, 100);
    bar->setValue(0);
    bar->setTextVisible(false);
    layout->addWidget(bar);
    QLabel *res = makeLabel("Результат", {}, true);
    layout->addWidget(res);
    layout->addWidget(makeLabel("В статистику попадает только число проверок. Для анализа используйте вымышленный пароль.",
                                "mutedLabel", true));
    QHBoxLayout *row = new QHBoxLayout;
    row->addStretch();
    row->addWidget(panel, 1);
    row->addStretch();
    contentLayout->addStretch();
    contentLayout->addLayout(row);
    contentLayout->addStretch();

    connect(pass, &QLineEdit::returnPressed, analyze, &QPushButton::click);
    connect(analyze, &QPushButton::clicked, this, [=] {
        Learning::Strength strength;
        QString error;
        if (!Learning::estimate(pass->text(), strength, error)) {
            bar->setValue(0);
            res->setText(error);
            return;
        }
        bar->setValue(strength.percent);
        res->setText(QString("Оценка при равновероятном выборе символов: %1 бит\n%2% от 128 бит")
                     .arg(strength.bits, 0, 'f', 1).arg(strength.percent));
        record(Activity::Analysis);
    });
}
