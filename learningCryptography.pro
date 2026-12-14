QT += widgets sql concurrent
CONFIG += c++17
TARGET = learningCryptography
TEMPLATE = app

INCLUDEPATH += $$PWD/include
HEADERS += $$files($$PWD/include/*.h)
SOURCES += $$files($$PWD/src/*.cpp)
RESOURCES += resources/resources.qrc
DISTFILES += README.md resources/style.qss database/README.md $$files($$PWD/database/*.sql)
