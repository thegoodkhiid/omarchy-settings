// settings — native desktop settings app for Omarchy.

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>
#include <unistd.h>

#include "avatarprovider.h"
#include "backend.h"
#include "qrprovider.h"
#include "theme.h"
#include "translator.h"

namespace {

QString parseInitialPage(const QGuiApplication &app) {
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Omarchy desktop settings"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption pageOpt({QStringLiteral("p"), QStringLiteral("page")},
                               QStringLiteral("Open a specific settings page (e.g. display, network, clock)."),
                               QStringLiteral("page"));
    parser.addOption(pageOpt);
    parser.addPositionalArgument(QStringLiteral("page"), QStringLiteral("Optional settings page to open."),
                                 QStringLiteral("[page]"));
    parser.process(app);

    if (parser.isSet(pageOpt))
        return parser.value(pageOpt).trimmed().toLower();
    const QStringList pos = parser.positionalArguments();
    if (!pos.isEmpty())
        return pos.first().trimmed().toLower();
    return {};
}

} // namespace

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("settings");
    app.setApplicationVersion(QStringLiteral(SETTINGS_VERSION));

    // Matches the window to settings.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("settings");
    app.setWindowIcon(QIcon::fromTheme("settings", QIcon(":/settings.svg")));

    const QString requestedPage = parseInitialPage(app);
    const bool lookMode = !qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT").isEmpty();
    const QString socketName = QStringLiteral("omarchy-settings-%1").arg(static_cast<qulonglong>(::getuid()));

    // Single-instance activation: if Settings is already running, focus it and
    // jump to the requested page rather than opening a duplicate window.
    QLocalServer instanceServer;
    if (!lookMode) {
        QLocalSocket probe;
        probe.connectToServer(socketName, QIODevice::WriteOnly);
        if (probe.waitForConnected(150)) {
            const QByteArray msg = (requestedPage.isEmpty() ? QStringLiteral("focus") : requestedPage).toUtf8() + '\n';
            probe.write(msg);
            probe.waitForBytesWritten(300);
            probe.disconnectFromServer();
            return 0;
        }
        QLocalServer::removeServer(socketName);
        instanceServer.listen(socketName);
    }

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;

    QQmlApplicationEngine engine;
    auto *avatarProvider = new AvatarImageProvider();
    backend.setAvatarProvider(avatarProvider);
    engine.addImageProvider(QStringLiteral("avatar"), avatarProvider);
    auto *qrProvider = new QrImageProvider();
    backend.setQrProvider(qrProvider);
    engine.addImageProvider(QStringLiteral("qr"), qrProvider);
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    auto *rootObj = engine.rootObjects().constFirst();
    if (!requestedPage.isEmpty())
        QMetaObject::invokeMethod(rootObj, "navigateTo", Q_ARG(QVariant, requestedPage));

    if (!lookMode && instanceServer.isListening()) {
        QObject::connect(&instanceServer, &QLocalServer::newConnection, &app, [&instanceServer, rootObj]() {
            while (auto *client = instanceServer.nextPendingConnection()) {
                QObject::connect(client, &QLocalSocket::readyRead, client, [client, rootObj]() {
                    const QString target = QString::fromUtf8(client->readAll()).trimmed().toLower();
                    if (!target.isEmpty() && target != "focus")
                        QMetaObject::invokeMethod(rootObj, "navigateTo", Q_ARG(QVariant, target));
                    if (auto *window = qobject_cast<QQuickWindow *>(rootObj)) {
                        window->show();
                        window->raise();
                        window->requestActivate();
                    }
                    client->disconnectFromServer();
                });
                QObject::connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
            }
        });
    }

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(rootObj); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
