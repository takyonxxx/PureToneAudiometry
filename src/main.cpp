#include <QApplication>
#include <QSettings>
#include <QTranslator>
#include <QDebug>

#include "MainWindow.h"
#include "Theme.h"

#include <QFont>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("PureToneAudiometry"));
    QCoreApplication::setApplicationName(QStringLiteral("PureToneAudiometry"));

    // Corporate design: Roboto Condensed, falls back to the system font
    // if the family is not installed.
    QFont appFont(QStringLiteral("Roboto Condensed"));
    appFont.setPointSize(10);
    app.setFont(appFont);
    app.setStyleSheet(Theme::styleSheet());

    QSettings settings;
    const QString lang = settings.value(QStringLiteral("ui/language"), QStringLiteral("tr")).toString();

    QTranslator translator;
    if (lang == QLatin1String("tr")) {
        if (translator.load(QStringLiteral(":/i18n/puretoneaudiometry_tr"))) {
            app.installTranslator(&translator);
        } else {
            qDebug() << "main: could not load Turkish translation resource";
        }
    }

    MainWindow window;
    window.show();
    return app.exec();
}
