#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QTimer>

class KWin;

// A program as the app menu knows it. Empty when nothing on disk matches.
struct Launcher {
    QString id; // the .desktop file's name without its ending
    QString name;
};
// `app` and `windowClass` are what a window says about itself.
Launcher findLauncher(const QString &app, const QString &windowClass);

// Named sets of open windows, like PowerToys' Workspaces. KWin lists and places the
// windows (data/workspaces.js); this keeps the sets and starts what is missing.
class Workspaces : public QObject
{
    Q_OBJECT
public:
    Workspaces(const QString &folder, KWin *kwin);

    QStringList names() const;
    QString apps(const QString &name) const; // "Dolphin, Firefox ×2"
    QString freeName() const;
    void capture(const QString &name);
    void open(const QString &name);
    void remove(const QString &name);

    // KWin's answers
    void captured(const QString &name, const QString &windows);
    void filled(const QString &numbers, bool first);

Q_SIGNALS:
    void changed();
    void message(const QString &title, const QString &text);

private:
    int indexOf(const QString &name) const;
    bool save();
    void startMissing();
    void finish();

    KWin *m_kwin;
    QString m_file;
    QJsonArray m_all; // {name, windows: [{launcher, label, screen, ...}]}

    struct Slot {
        QString launcher;
        QString label;
        bool filled = false;
        bool started = false;
    };
    QString m_opening;
    QList<Slot> m_slots;
    QTimer m_again;
    QTimer m_giveUp;
};
