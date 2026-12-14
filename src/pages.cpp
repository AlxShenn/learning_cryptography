#include "pages.h"
#include "session.h"
#include <QButtonGroup>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>

QLabel *makeLabel(const QString &text, const QString &style, bool wrap) {
    QLabel *label = new QLabel(text);
    label->setObjectName(style);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(wrap);
    return label;
}

QPushButton *makeButton(const QString &text, const QString &style) {
    QPushButton *button = new QPushButton(text);
    button->setObjectName(style);
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

QButtonGroup *addOptions(QVBoxLayout *layout, int count, QPushButton *action) {
    QButtonGroup *group = new QButtonGroup(layout->parentWidget());
    for (int i = 0; i < count; ++i) {
        QRadioButton *option = new QRadioButton;
        option->setCursor(Qt::PointingHandCursor);
        group->addButton(option, i);
        layout->addWidget(option);
        QObject::connect(option, &QRadioButton::clicked, action, &QPushButton::setEnabled);
    }
    return group;
}

void showOptions(QButtonGroup *group, const QStringList &options) {
    group->setExclusive(false); // Снимаем выделение предыдущего ответа.
    for (QAbstractButton *button : group->buttons()) {
        int i = group->id(button);
        button->setChecked(false);
        button->setEnabled(true);
        button->setVisible(i < options.size());
        button->setText(options.value(i).replace('&', "&&"));
    }
    group->setExclusive(true);
}

StudentPage::StudentPage(const Session &current, const QString &title, QWidget *parent)
    : QWidget(parent), session(current) {
    QHBoxLayout *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    QWidget *body = new QWidget(this);
    body->setObjectName("sectionBody");
    body->setMaximumWidth(1200);
    row->addStretch();
    row->addWidget(body, 1);
    row->addStretch();
    contentLayout = new QVBoxLayout(body);
    contentLayout->setContentsMargins(24, 20, 24, 22);
    contentLayout->setSpacing(16);

    header = new QGridLayout;
    header->setHorizontalSpacing(0);
    QPushButton *back = makeButton("← В меню", "backButton");
    back->setToolTip("Вернуться в главное меню (Esc)");
    back->setShortcut(QKeySequence(Qt::Key_Escape));
    connect(back, &QPushButton::clicked, this, &StudentPage::backRequested);
    header->addWidget(back, 0, 0, Qt::AlignLeft);
    header->addWidget(makeLabel(title, "pageTitle"), 0, 1, Qt::AlignCenter);
    header->setColumnStretch(0, 1);
    header->setColumnStretch(2, 1);
    contentLayout->addLayout(header);
    notice = makeLabel({}, {}, true);
    notice->hide();
    contentLayout->addWidget(notice);
}

void StudentPage::record(Activity activity) {
    QString error;
    const bool saved = session.record(activity, error);
    notice->setVisible(!saved);
    if (!saved) notice->setText("Действие не вошло в статистику. " + error);
}

QTabWidget *StudentPage::addTabs() {
    QTabWidget *tabs = new QTabWidget(contentLayout->parentWidget());
    tabs->setDocumentMode(true);
    tabs->tabBar()->setDrawBase(false);
    tabs->tabBar()->setExpanding(true);
    tabs->tabBar()->setCursor(Qt::PointingHandCursor);
    tabs->setElideMode(Qt::ElideNone);
    contentLayout->addWidget(tabs);
    return tabs;
}
