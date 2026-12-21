// Monarchy shows a live Hyprland map and the current theme's wallpapers.
#include <QJsonDocument>
#include <QQuickImageProvider>
#include <QSaveFile>
#include <QScreen>
#include <QTextStream>
#include <QThread>

#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "theme.h"
#include "translator.h"

// Qt runs this provider on its image loading thread. Extract just one
// frame, without starting a video player in every gallery cell.
class Frames final : public QQuickImageProvider {
  public:
    Frames() : QQuickImageProvider(Image, ForceAsynchronousImageLoading) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &) override {
        auto path = QString::fromUtf8(QByteArray::fromHex(id.section('/', 0, 0).toLatin1()));
        QProcess ffmpeg;
        ffmpeg.start("ffmpeg", {"-v", "error", "-nostdin", "-protocol_whitelist", "file", "-i", path, "-frames:v",
                                "1", "-vf", "scale=800:-2", "-f", "image2pipe", "-c:v", "mjpeg", "-"});
        if (!ffmpeg.waitForFinished(6000)) {
            ffmpeg.kill();
            return {};
        }
        auto frame = QImage::fromData(ffmpeg.readAllStandardOutput());
        if (size)
            *size = frame.size();
        return frame;
    }
};

static int commandLine(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QStringList args = app.arguments().mid(1);
    const bool json = args.removeAll("--json");
    auto output = [json](QString text, QJsonObject data, bool failed = false) {
        QTextStream stream(failed ? stderr : stdout);
        if (failed)
            data.insert("error", text);
        stream << (json ? QString::fromUtf8(QJsonDocument(data).toJson(QJsonDocument::Compact)) : text) << '\n';
        return failed ? 1 : 0;
    };
    const auto cmd = args.value(0);
    if (cmd == "--help" || cmd == "-h") {
        QString help =
            "monarchy [open | list | set OUTPUT PATH | reset OUTPUT | service install | skill install | --version] [--json]";
        return output(help, {{"usage", help}});
    }
    if (cmd == "--version")
        return output("1.0.0", {{"version", "1.0.0"}});
    if (args == QStringList{"service", "install"}) {
        const QString home = QDir::homePath();
        const QString serviceDir = home + "/.config/omarchy/plugins/local.monarchy";
        QString err;
        if (!Backend::installServiceFiles(home, &err))
            return output(err, {}, true);

        auto runStep = [](const QString &program, const QStringList &arguments, QByteArray *stdoutOut = nullptr,
                          QString *stderrOut = nullptr) {
            QProcess proc;
            proc.start(program, arguments);
            if (!proc.waitForStarted(3000) || !proc.waitForFinished(10000)) {
                proc.kill();
                return false;
            }
            if (stdoutOut)
                *stdoutOut = proc.readAllStandardOutput();
            if (stderrOut)
                *stderrOut = QString::fromUtf8(proc.readAllStandardError()).trimmed();
            return proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0;
        };

        QString stepErr;
        if (!runStep("omarchy", {"plugin", "validate", serviceDir}, nullptr, &stepErr))
            return output(stepErr.isEmpty() ? "Plugin validation failed" : stepErr, {}, true);
        if (!runStep("omarchy-shell", {"shell", "rescanPlugins"}, nullptr, &stepErr))
            return output(stepErr.isEmpty() ? "Could not rescan Omarchy plugins" : stepErr, {}, true);

        bool enabledInConfig = false;
        QFile shellJson(home + "/.config/omarchy/shell.json");
        if (shellJson.open(QIODevice::ReadOnly))
            enabledInConfig = shellJson.readAll().contains("\"local.monarchy\"");

        if (!enabledInConfig) {
            for (int attempt = 0; attempt < 40; ++attempt) {
                QByteArray listed;
                if (runStep("omarchy", {"plugin", "list", "--json"}, &listed) && listed.contains("\"local.monarchy\""))
                    break;
                QThread::msleep(50);
            }
            if (!runStep("omarchy", {"plugin", "enable", "local.monarchy"}, nullptr, &stepErr))
                return output(stepErr.isEmpty() ? "Could not enable local.monarchy plugin" : stepErr, {}, true);
        }
        return output(serviceDir, {{"id", "local.monarchy"}, {"path", serviceDir}});
    }
    if (args == QStringList{"skill", "install"}) {
        QString dir = QDir::homePath() + "/.agents/skills/monarchy";
        QFile skill(":/SKILL.md");
        QSaveFile dest(dir + "/SKILL.md");
        dest.setDirectWriteFallback(false);
        if (!QDir().mkpath(dir) || !skill.open(QIODevice::ReadOnly) || !dest.open(QIODevice::WriteOnly) ||
            dest.write(skill.readAll()) != skill.size() || !dest.commit())
            return output("Cannot install skill", {}, true);
        return output(dir, {{"path", dir}});
    }
    if (!(cmd == "list" && args.size() == 1) && !(cmd == "set" && args.size() == 3) &&
        !(cmd == "reset" && args.size() == 2))
        return output("Invalid arguments. See monarchy --help", {}, true);
    Backend backend;
    QObject::connect(&backend, &Backend::queried, &app, &QCoreApplication::quit);
    QTimer::singleShot(0, &backend, &Backend::refresh);
    app.exec();
    if (!backend.error().isEmpty())
        return output(backend.error(), {}, true);
    if (cmd != "list") {
        QString id;
        for (const auto &m : backend.monitors())
            if (m.toMap()["name"] == args[1])
                id = m.toMap()["identity"].toString();
        if (id.isEmpty())
            return output("Unknown monitor", {}, true);
        if (!backend.choose(id, backend.themeName(),
                            cmd == "set" ? QFileInfo(args[2]).absoluteFilePath() : QString()))
            return output(backend.error(), {}, true);
    }
    QStringList lines{backend.themeName()};
    for (const auto &m : backend.monitors())
        lines << m.toMap()["name"].toString() + "\t" + m.toMap()["path"].toString();
    for (const auto &w : backend.wallpapers())
        lines << w.toMap()["path"].toString();
    return output(lines.join('\n'), backend.snapshot());
}

int main(int argc, char *argv[]) {
    if (argc > 1 && QByteArray(argv[1]) != "open")
        return commandLine(argc, argv);
    QGuiApplication app(argc, argv);
    app.setApplicationName("monarchy");
    app.setApplicationVersion("1.0.0");

    // Matches the window to monarchy.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("monarchy");
    app.setWindowIcon(QIcon::fromTheme("monarchy", QIcon(":/monarchy.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    const bool preview = qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT");
    Backend backend(preview ? qEnvironmentVariable("MONARCHY_PREVIEW_HOME", QDir::homePath()) : QDir::homePath());
    if (!preview)
        backend.watchService();
    QTimer rescan;
    rescan.setSingleShot(true);
    rescan.setInterval(120);
    QObject::connect(&rescan, &QTimer::timeout, &backend, &Backend::refresh);
    auto watchScreen = [&](QScreen *screen) {
        QObject::connect(screen, &QScreen::geometryChanged, &rescan, [&] { rescan.start(); });
    };
    for (auto *screen : app.screens())
        watchScreen(screen);
    QObject::connect(&app, &QGuiApplication::screenAdded, &rescan, [&](QScreen *s) {
        watchScreen(s);
        rescan.start();
    });
    QObject::connect(&app, &QGuiApplication::screenRemoved, &rescan, [&] { rescan.start(); });
    QObject::connect(&theme, &Theme::layoutChanged, &rescan, [&] { rescan.start(); });
    backend.refresh();

    QQmlApplicationEngine engine;
    engine.addImageProvider("frame", new Frames);
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
            window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0 &&
                        shortcut->property("enabled").toBool() &&
                        QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS")
                              ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS")
                              : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
