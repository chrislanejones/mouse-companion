#include "app.h"

#include <KColorSchemeManager>
#include <QApplication>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QFileInfo>
#include <QIcon>
#include <QSocketNotifier>
#include <QTimer>

#include <csignal>
#include <sys/socket.h>
#include <unistd.h>

// Logging out ends the app with a signal. Quit normally instead, so the last copy
// is saved and temporary scans are deleted. A signal handler may only do very
// little, so it writes a byte that the event loop then sees.
static int signalPipe[2];

static void quitOnSignals()
{
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, signalPipe) != 0)
        return;
    auto *notifier = new QSocketNotifier(signalPipe[1], QSocketNotifier::Read, qApp);
    QObject::connect(notifier, &QSocketNotifier::activated, qApp, &QCoreApplication::quit);
    for (int number : {SIGTERM, SIGINT, SIGHUP}) {
        std::signal(number, [](int) {
            const char byte = 1;
            [[maybe_unused]] const auto sent = write(signalPipe[0], &byte, 1);
        });
    }
}

static const auto Name = QStringLiteral("org.mousecompanion");

int main(int argc, char *argv[])
{
    QApplication qt(argc, argv);
    QApplication::setApplicationName("mouse-companion");
    QApplication::setOrganizationName("mouse-companion");
    QApplication::setApplicationDisplayName("Mouse Companion");
    QApplication::setApplicationVersion("0.6.0");
    QApplication::setDesktopFileName("mouse-companion"); // KWin's scripts know the app by this
    QApplication::setQuitOnLastWindowClosed(false);
    QApplication::setWindowIcon(QIcon::fromTheme("mouse-companion", QIcon(":/mouse-companion.svg")));

    QCommandLineParser parser;
    parser.setApplicationDescription("Clipboard history, emoji, screen zones, text from images, small tools, and keep awake.");
    parser.addHelpOption();
    parser.addVersionOption();
    const QStringList tabs{"clipboard", "emoji", "accents", "zones", "workspaces", "text", "tools", "settings"}; // as in enum Tab
    for (const auto &tab : tabs)
        parser.addOption({tab, "Open the " + tab + " tab."});
    const struct { QString option, method, help; bool files; } commands[] = {
        {"snip", "Snip", "Copy text from a part of the screen.", false},
        {"color", "PickColor", "Pick a color from the screen.", false},
        {"measure", "Measure", "Measure something on the screen.", false},
        {"on-top", "KeepOnTop", "Keep the current window on top, or stop.", false},
        {"keys", "RemapKeys", "Remap keys and shortcuts.", false},
        {"ocr", "ReadFiles", "Read the text in these PDFs or pictures.", true},
        {"resize", "ResizePictures", "Make smaller copies of these pictures.", true},
    };
    for (const auto &command : commands)
        parser.addOption({command.option, command.help});
    parser.addOption({"open-workspace", "Open the saved workspace with this name.", "name"});
    parser.addOption({"hidden", "Start in the background."});
    parser.addPositionalArgument("files", "Files for --ocr and --resize.", "[files...]");
    parser.process(qt);

    QString method = "Show";
    QVariantList arguments{0};
    for (int i = 0; i < tabs.size(); ++i) {
        if (parser.isSet(tabs[i]))
            arguments = {i};
    }
    for (const auto &command : commands) {
        if (!parser.isSet(command.option))
            continue;
        method = command.method;
        arguments.clear();
        if (command.files) {
            QStringList files;
            for (const auto &file : parser.positionalArguments())
                files << QFileInfo(file).absoluteFilePath();
            arguments << files;
        }
    }
    if (parser.isSet("open-workspace")) {
        method = "OpenWorkspace";
        arguments = {parser.value("open-workspace")};
    }
    auto call = QDBusMessage::createMethodCall(Name, "/Companion", "org.mousecompanion.Companion", method);
    call.setArguments(arguments);

    auto bus = QDBusConnection::sessionBus();
    const bool first = bus.registerService(Name);
    if (first) {
        quitOnSignals();
        KColorSchemeManager::instance(); // puts back the light or dark choice from last time
        App app;
        bus.registerObject("/Companion", &app, QDBusConnection::ExportScriptableSlots);
        // Runs once the event loop is going, the same way as for a second command.
        if (!parser.isSet("hidden"))
            QTimer::singleShot(0, &app, [&bus, &call] { bus.send(call); });
        return qt.exec();
    }
    if (parser.isSet("hidden"))
        return 0;
    const auto reply = bus.call(call);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        qWarning("%s", qPrintable(reply.errorMessage()));
        return 1;
    }
    return 0;
}
