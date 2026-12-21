#pragma once
#include <QDir>
#include <QFileSystemWatcher>
#include <QJsonArray>
#include <QJsonObject>
#include <QProcess>
#include <QTimer>
#include <QVariantList>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList monitors READ monitors NOTIFY changed)
    Q_PROPERTY(QVariantList wallpapers READ wallpapers NOTIFY changed)
    Q_PROPERTY(QString themeName READ themeName NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool serviceUnavailable READ serviceUnavailable NOTIFY serviceChanged)
    Q_PROPERTY(double ratio READ ratio NOTIFY changed)
  public:
    explicit Backend(const QString &home = QDir::homePath(), const QString &command = "hyprctl");
    QVariantList monitors() const { return m_monitors; }
    QVariantList wallpapers() const { return m_wallpapers; }
    QString themeName() const { return m_theme; }
    QString error() const { return m_error; }
    double ratio() const { return m_ratio; }
    bool serviceUnavailable() const { return m_unavailable; }
    void watchService();
    void refresh();
    void reload();
    Q_INVOKABLE bool choose(const QString &identity, const QString &theme, const QString &path);
    QJsonObject snapshot() const;
    static bool installServiceFiles(const QString &home, QString *error = nullptr, const QString &pluginSource = {});
  signals:
    void changed();
    void queried();
    void serviceChanged();

  private:
    void fail(const QString &message);
    bool readSettings(QJsonObject &settings);
    QString currentTheme() const;
    QString m_home, m_current, m_state, m_command, m_theme, m_error;
    QVariantList m_monitors, m_wallpapers;
    double m_ratio = 1;
    QJsonArray m_outputs;
    QFileSystemWatcher m_watcher;
    QProcess m_query;
    QTimer m_timeout, m_update;
    bool m_again = false;
    bool m_unavailable = false;
};
