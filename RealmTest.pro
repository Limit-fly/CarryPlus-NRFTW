QT += widgets concurrent
CONFIG += release c++17
TARGET = RealmTest
SOURCES += RealmTest.cpp
RESOURCES += live.qrc
QMAKE_CXXFLAGS_RELEASE = -O2

CONFIG += console
