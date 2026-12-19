QT += widgets concurrent
CONFIG += release c++17
TARGET = CarryPlus
SOURCES += CarryPlus.cpp
RESOURCES += live.qrc
QMAKE_CXXFLAGS_RELEASE = -O2

RC_ICONS = ED.ico
