#include "backend.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QLockFile>
#include <QRectF>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

namespace {
const QStringList images{"jpg", "jpeg", "png", "gif", "bmp", "webp"};
const QStringList videos{"mp4", "m4v", "mov", "webm", "mkv", "avi"};

QVariantMap media(const QString &path) {
    const QFileInfo file(path);
    const bool video = videos.contains(file.suffix().toLower());
    auto title = file.completeBaseName();
    title.remove(QRegularExpression("^\\d+[-_ ]+")).replace('-', ' ').replace('_', ' ');
    for (int i = 0; i < title.size(); ++i)
        if (!i || title[i - 1].isSpace())
            title[i] = title[i].toUpper();
    auto url = QUrl::fromLocalFile(path);
    // Omarchy replaces current/theme, sometimes reusing the previous names.
    if (!path.isEmpty())
        url.setQuery("v=" + QString::number(file.lastModified().toMSecsSinceEpoch()));
    return {{"path", path},
            {"title", title},
            {"video", video},
            {"url", url.toString(QUrl::FullyEncoded)},
            {"preview", video ? "image://frame/" + QString::fromLatin1(path.toUtf8().toHex()) + "/" + url.query()
                              : url.toString(QUrl::FullyEncoded)}};
}
} // namespace

Backend::Backend(const QString &home, const QString &command)
    : m_home(home), m_current(home + "/.local/state/omarchy/current"),
      m_state(home + "/.local/state/monarchy/wallpapers.json"), m_command(command) {
    m_update.setSingleShot(true);
    m_update.setInterval(100);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_update.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_update.start(); });
    connect(&m_update, &QTimer::timeout, this, &Backend::reload);
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, &m_query, &QProcess::kill);
    connect(&m_query, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        m_timeout.stop();
        fail(tr("Could not start hyprctl."));
        emit queried();
    });
    connect(&m_query, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        m_timeout.stop();
        const auto data = QJsonDocument::fromJson(m_query.readAllStandardOutput());
        m_outputs = data.array();
        if (code || status != QProcess::NormalExit || !data.isArray())
            fail(tr("Could not read the Hyprland displays."));
        else
            reload();
        emit queried();
        if (m_again) {
            m_again = false;
            refresh();
        }
    });
}

// Check the renderer once after a change. The shell itself calls "list",
// so only the interactive picker should ever send an IPC request back.
void Backend::watchService() {
    auto *check = new QTimer(this);
    check->setSingleShot(true);
    check->setInterval(1500);
    connect(this, &Backend::changed, check, [check] { check->start(); });
    connect(check, &QTimer::timeout, this, [this, check] {
        auto *probe = new QProcess(this);
        QTimer::singleShot(3500, probe, &QProcess::kill);
        auto finish = [this, probe, check](bool ok) {
            probe->deleteLater();
            if (!check->isActive() && m_unavailable == ok) {
                m_unavailable = !ok;
                emit serviceChanged();
            }
        };
        connect(probe, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart) finish(false);
        });
        connect(probe, &QProcess::finished, this, [this, probe, finish](int code) {
            const auto reply = QJsonDocument::fromJson(probe->readAllStandardOutput()).object();
            const auto screens = reply["screens"].toObject();
            bool ok = code == 0 && !screens.isEmpty() && reply["error"].toString().isEmpty();
            for (const auto &value : std::as_const(m_monitors)) {
                const auto monitor = value.toMap();
                const auto output = screens[monitor["name"].toString()].toString();
                const auto expected = monitor["pinned"].toBool() ? monitor["path"].toString() : QString();
                if (output != expected && output != "loading") ok = false;
            }
            finish(ok);
        });
        probe->start("omarchy-shell", {"monarchy", "status"});
    });
}

void Backend::refresh() {
    if (m_query.state() != QProcess::NotRunning) {
        m_again = true;
        return;
    }
    m_timeout.start(3000);
    m_query.start(m_command, {"-j", "monitors"});
}

void Backend::fail(const QString &message) {
    m_error = message;
    emit changed();
}

QString Backend::currentTheme() const {
    QFile file(m_current + "/theme.name");
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const auto slug = QString::fromUtf8(file.readAll()).trimmed();
    return slug.contains('/') || slug == ".." || slug == "." ? QString() : slug;
}

bool Backend::readSettings(QJsonObject &settings) {
    QFile file(m_state);
    if (!file.exists())
        return true;
    if (file.open(QIODevice::ReadOnly)) {
        auto data = QJsonDocument::fromJson(file.readAll());
        if (data.isObject()) {
            settings = data.object();
            return true;
        }
    }
    fail(tr("Cannot read saved wallpapers."));
    return false;
}

void Backend::reload() {
    m_error.clear();
    m_theme = currentTheme();
    const QString stock = m_current + "/theme/backgrounds";
    const QString user = m_home + "/.config/omarchy/backgrounds/" + m_theme;
    auto paths = m_watcher.directories() + m_watcher.files();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);
    for (const auto &p : {m_current, m_current + "/theme.name", m_current + "/theme", stock, user,
                          QFileInfo(user).absolutePath(), QFileInfo(m_state).absolutePath(), m_state})
        if (QFileInfo::exists(p))
            m_watcher.addPath(p);
    m_wallpapers.clear();
    m_monitors.clear();
    if (m_theme.isEmpty())
        return fail(tr("No active Omarchy theme."));
    QJsonObject settings;
    if (!readSettings(settings))
        return;
    const auto picks = settings.value(m_theme).toObject();
    QSet<QString> available;
    for (const auto &folder : {stock, user}) {
        for (const auto &file : QDir(folder).entryInfoList(QDir::Files | QDir::Readable, QDir::Name)) {
            auto ext = file.suffix().toLower();
            if (!images.contains(ext) && !videos.contains(ext))
                continue;
            available.insert(file.absoluteFilePath());
            m_wallpapers << media(file.absoluteFilePath());
        }
    }
    const auto shared = QFileInfo(m_current + "/background").canonicalFilePath();
    QList<QJsonObject> active;
    QHash<QString, int> copies;
    for (const auto &entry : std::as_const(m_outputs)) {
        const auto obj = entry.toObject();
        if (obj["disabled"].toBool() || obj["name"].toString().isEmpty() || obj["width"].toInt() <= 0 ||
            obj["height"].toInt() <= 0 || (!obj["mirrorOf"].toString().isEmpty() && obj["mirrorOf"] != "none"))
            continue;
        active << obj;
        ++copies[obj["description"].toString()];
    }
    if (active.isEmpty())
        return fail(tr("No active monitors found."));
    std::sort(active.begin(), active.end(), [](const auto &a, const auto &b) {
        if (a["x"] == b["x"])
            return a["y"].toInt() < b["y"].toInt();
        return a["x"].toInt() < b["x"].toInt();
    });
    QRectF bounds;
    QList<QRectF> rects;
    for (const auto &obj : active) {
        int w = obj["width"].toInt(), h = obj["height"].toInt();
        if (obj["transform"].toInt() & 1)
            std::swap(w, h);
        const double scale = qMax(0.1, obj["scale"].toDouble(1));
        rects << QRectF(obj["x"].toInt(), obj["y"].toInt(), qRound(w / scale), qRound(h / scale));
        bounds |= rects.last();
    }
    m_ratio = bounds.width() / bounds.height();
    for (int i = 0; i < active.size(); ++i) {
        const auto &obj = active[i];
        const auto &r = rects[i];
        const auto name = obj["name"].toString(), desc = obj["description"].toString();
        // Only ambiguous identities need a port. A dock can renumber otherwise distinct panels.
        const auto id = desc.isEmpty() || copies[desc] > 1 ? desc + "@" + name : desc;
        const auto pick = picks.value(id).toString();
        const bool pinned = available.contains(pick);
        auto monitor = media(pinned ? pick : shared);
        const bool rotated = obj["transform"].toInt() & 1;
        monitor.insert("identity", id);
        monitor.insert("name", name);
        monitor.insert("model", obj["model"].toString());
        monitor.insert("pinned", pinned);
        monitor.insert("pixelsWide", obj[rotated ? "height" : "width"].toInt());
        monitor.insert("pixelsHigh", obj[rotated ? "width" : "height"].toInt());
        monitor.insert("left", (r.x() - bounds.x()) / bounds.width());
        monitor.insert("top", (r.y() - bounds.y()) / bounds.height());
        monitor.insert("wide", r.width() / bounds.width());
        monitor.insert("high", r.height() / bounds.height());
        m_monitors << monitor;
    }
    emit changed();
}

bool Backend::choose(const QString &identity, const QString &theme, const QString &path) {
    if (theme != m_theme || theme != currentTheme() || theme.isEmpty()) {
        reload();
        return false;
    }
    const auto matches = [](const QVariantList &list, const QString &field, const QString &value) {
        return std::any_of(list.begin(), list.end(), [&](const auto &v) { return v.toMap()[field] == value; });
    };
    if (!matches(m_monitors, "identity", identity) ||
        (!path.isEmpty() && (!matches(m_wallpapers, "path", path) || !QFileInfo(path).isReadable()))) {
        fail(tr("This display or wallpaper is no longer available."));
        return false;
    }
    QDir().mkpath(QFileInfo(m_state).absolutePath());
    QLockFile lock(m_state + ".lock");
    QJsonObject settings;
    if (lock.tryLock()) {
        if (!readSettings(settings))
            return false;
        auto picks = settings.value(theme).toObject();
        if (path.isEmpty())
            picks.remove(identity);
        else
            picks.insert(identity, path);
        if (picks.isEmpty())
            settings.remove(theme);
        else
            settings.insert(theme, picks);
        QSaveFile file(m_state);
        file.setDirectWriteFallback(false);
        auto json = QJsonDocument(settings).toJson();
        if (file.open(QIODevice::WriteOnly) && file.write(json) == json.size() && file.commit()) {
            reload();
            return true;
        }
    }
    fail(tr("Cannot save wallpapers."));
    return false;
}

QJsonObject Backend::snapshot() const {
    return {{"theme", m_theme},
            {"monitors", QJsonArray::fromVariantList(m_monitors)},
            {"wallpapers", QJsonArray::fromVariantList(m_wallpapers)}};
}

bool Backend::installServiceFiles(const QString &home, QString *error, const QString &pluginSource) {
    auto failWith = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    auto writeAtomic = [](const QString &path, const QByteArray &data) {
        QSaveFile dest(path);
        dest.setDirectWriteFallback(false);
        return dest.open(QIODevice::WriteOnly) && dest.write(data) == data.size() && dest.commit();
    };

    QString source = pluginSource;
    if (source.isEmpty())
        source = QStandardPaths::locate(QStandardPaths::GenericDataLocation, "monarchy/plugin",
                                        QStandardPaths::LocateDirectory);
    if (source.isEmpty())
        source = ":/plugin";

    const QString configDir = home + "/.config/omarchy";
    const QString stateDir = home + "/.local/state/monarchy";
    const QString serviceDir = configDir + "/plugins/local.monarchy";
    if (!QDir().mkpath(stateDir) || !QDir().mkpath(serviceDir))
        return failWith("Cannot create Monarchy state or plugin directory.");

    const QString stateFile = stateDir + "/wallpapers.json";
    if (!QFileInfo::exists(stateFile) && !writeAtomic(stateFile, "{}\n"))
        return failWith("Cannot initialize Monarchy state file.");

    const QString shellConfig = configDir + "/shell.json";
    if (QFileInfo::exists(shellConfig)) {
        QFile current(shellConfig);
        if (!current.open(QIODevice::ReadOnly))
            return failWith("Cannot read existing Omarchy shell.json.");
        const QByteArray bytes = current.readAll();
        if (!bytes.contains("\"local.monarchy\"")) {
            const QString backup =
                stateDir + "/shell.json.before-install." + QString::number(QDateTime::currentSecsSinceEpoch());
            if (!writeAtomic(backup, bytes))
                return failWith("Cannot back up Omarchy shell.json.");
        }
    }

    const QStringList pluginFiles{"manifest.json", "Service.qml", "WallpaperVideo.qml"};
    for (const QString &name : pluginFiles) {
        QFile in(source + "/" + name);
        if (!in.open(QIODevice::ReadOnly))
            return failWith("Cannot read plugin file: " + name);
        if (!writeAtomic(serviceDir + "/" + name, in.readAll()))
            return failWith("Cannot write plugin file: " + name);
    }
    return true;
}
