#include "MainWindow.h"

#include <QApplication>
#include <QIcon>
#include <QStandardPaths>
#include <QLocale>
#include <QTimer>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QStringList iconPaths = QIcon::themeSearchPaths();
    for (const QString &location :
         QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
        iconPaths.append(location + QStringLiteral("/icons"));
    }
    iconPaths.removeDuplicates();
    QIcon::setThemeSearchPaths(iconPaths);

    const QString themeName = QIcon::themeName();
    if (themeName.isEmpty() || themeName == QLatin1String("hicolor")) {
        QIcon::setThemeName(QStringLiteral("breeze"));
    }
    QIcon::setFallbackThemeName(QStringLiteral("breeze"));
    QApplication::setApplicationName(QStringLiteral("Islamic Library"));
    QApplication::setApplicationDisplayName(QStringLiteral("Исламская библиотека"));
    QApplication::setApplicationVersion(QStringLiteral(ISLAMIC_LIBRARY_VERSION));
    QApplication::setOrganizationName(QStringLiteral("io.github.ikhlasulov"));
    QApplication::setOrganizationDomain(QStringLiteral("github.com/ikhlasulov"));
    QApplication::setDesktopFileName(
        QStringLiteral("io.github.ikhlasulov.IslamicLibrary"));

    QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Russia));

    MainWindow window;
    window.show();

    const QString screenshotSection =
        qEnvironmentVariable("ISLAMIC_LIBRARY_SCREENSHOT_SECTION");
    if (screenshotSection == QLatin1String("hadith")) {
        window.openCollection(QStringLiteral("bukhari"));
    } else if (screenshotSection.startsWith(QLatin1String("hadith:"))) {
        window.openCollection(screenshotSection.mid(7));
    } else if (screenshotSection.startsWith(QLatin1String("sura:"))) {
        window.openSura(screenshotSection.mid(5).toInt());
    } else if (screenshotSection == QLatin1String("namaz")) {
        window.openSection(Section::NamazPrayers);
    } else if (screenshotSection == QLatin1String("taharat")) {
        window.openSection(Section::NamazTaharat);
    } else if (screenshotSection == QLatin1String("positions")) {
        window.openSection(Section::NamazPositions);
    } else if (screenshotSection == QLatin1String("about")) {
        window.openSection(Section::NamazAbout);
    } else if (screenshotSection.startsWith(QLatin1String("prayer:"))) {
        window.openPrayer(screenshotSection.mid(7));
    } else if (screenshotSection.startsWith(QLatin1String("chapter:"))) {
        window.openChapter(screenshotSection.mid(8).toInt());
    } else if (screenshotSection.startsWith(QLatin1String("about:"))) {
        window.openAboutSection(screenshotSection.mid(6).toInt());
    }

    // Development aid: render the window to a PNG and exit.  Used by the
    // smoke/screenshot scripts; it is inert in normal runs.
    const QString screenshot =
        qEnvironmentVariable("ISLAMIC_LIBRARY_SCREENSHOT");
    if (!screenshot.isEmpty()) {
        const QStringList size =
            qEnvironmentVariable("ISLAMIC_LIBRARY_SCREENSHOT_SIZE")
                .split(QLatin1Char('x'));
        if (size.size() == 2) {
            bool widthOk = false;
            bool heightOk = false;
            const int width = size.at(0).toInt(&widthOk);
            const int height = size.at(1).toInt(&heightOk);
            if (widthOk && heightOk && width > 0 && height > 0) {
                window.resize(width, height);
            }
        }
        QTimer::singleShot(900, &window, [&window, screenshot] {
            window.grab().save(screenshot);
            QCoreApplication::quit();
        });
    }
    return app.exec();
}
