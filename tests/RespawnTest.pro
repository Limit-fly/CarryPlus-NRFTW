QT += widgets concurrent
CONFIG += release c++17
TARGET = RespawnTest
SOURCES += RespawnTest.cpp
RESOURCES += ../live.qrc
QMAKE_CXXFLAGS_RELEASE = -O2
