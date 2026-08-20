QT += core gui widgets multimedia

TARGET = PureToneAudiometry
TEMPLATE = app

CONFIG += c++17

# Turkish translation: lrelease runs automatically and the .qm file
# is embedded into the resources under :/i18n/ (default prefix).
CONFIG += lrelease embed_translations
TRANSLATIONS = translations/puretoneaudiometry_tr.ts

# Source files contain UTF-8 literals (Türkçe)
msvc: QMAKE_CXXFLAGS += /utf-8

SOURCES += \
    src/main.cpp \
    src/MainWindow.cpp \
    src/ToneGenerator.cpp \
    src/AudiometryEngine.cpp \
    src/AudiogramWidget.cpp \
    src/PatientDialog.cpp \
    src/CalibrationDialog.cpp \
    src/ReportGenerator.cpp

HEADERS += \
    src/MainWindow.h \
    src/Theme.h \
    src/ToneGenerator.h \
    src/AudiometryEngine.h \
    src/AudiogramWidget.h \
    src/PatientDialog.h \
    src/CalibrationDialog.h \
    src/ReportGenerator.h
