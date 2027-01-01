#include "workspaces.h"

#include "kwin.h"

#include <QDirIterator>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QProcess>
#include <QSaveFile>
#include <QScreen>
#include <QStandardPaths>

static QHash<QString, QString> readEntry(const QString &path)
{
    QHash<QString, QString> entry;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return entry;
    bool inside = false;
    while (!file.atEnd()) {
        const auto line = QString::fromUtf8(file.readLine()).trimmed();
        if (line.startsWith('['))
            inside = line == "[Desktop Entry]";
        else if (const auto at = line.indexOf('='); inside && at > 0)
            entry.insert(line.left(at).trimmed(), line.mid(at + 1).trimmed());
    }
    return entry;
}

Launcher findLauncher(const QString &app, const QString &windowClass)
{
    for (const auto &id : {app, windowClass, windowClass.toLower()}) {
        if (id.isEmpty() || id.contains('/'))
            continue;
        const auto path = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, id + ".desktop");
        if (!path.isEmpty())
            return {id, readEntry(path).value("Name", id)};
    }
    // Some name their window differently and say so in the launcher.
    for (const auto &folder : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
        QDirIterator files(folder, {"*.desktop"}, QDir::Files);
        while (files.hasNext()) {
            const auto path = files.next();
            const auto entry = readEntry(path);
            const auto says = entry.value("StartupWMClass");
            if (!says.isEmpty() && (says.compare(windowClass, Qt::CaseInsensitive) == 0 || says.compare(app, Qt::CaseInsensitive) == 0))
                return {files.fileInfo().completeBaseName(), entry.value("Name")};
        }
    }
    return {};
}

Workspaces::Workspaces(const QString &folder, KWin *kwin)
    : m_kwin(kwin), m_file(folder + "/workspaces.json")
{
    QFile file(m_file);
    if (file.open(QIODevice::ReadOnly))
        m_all = QJsonDocument::fromJson(file.readAll()).array();

    m_again.setSingleShot(true);
    connect(&m_again, &QTimer::timeout, this, &Workspaces::startMissing);
    m_giveUp.setSingleShot(true);
    connect(&m_giveUp, &QTimer::timeout, this, &Workspaces::finish);
}

int Workspaces::indexOf(const QString &name) const
{
    for (int i = 0; i < m_all.size(); ++i) {
        if (m_all[i].toObject()["name"].toString() == name)
            return i;
    }
    return -1;
}

QStringList Workspaces::names() const
{
    QStringList names;
    for (const auto &workspace : m_all)
        names << workspace.toObject()["name"].toString();
    return names;
}

QString Workspaces::freeName() const
{
    int number = 1;
    while (indexOf(tr("Workspace %1").arg(number)) >= 0)
        ++number;
    return tr("Workspace %1").arg(number);
}

QString Workspaces::apps(const QString &name) const
{
    QStringList labels, seen;
    for (const auto &window : m_all[indexOf(name)].toObject()["windows"].toArray())
        labels << window.toObject()["label"].toString();
    labels.sort(Qt::CaseInsensitive);
    for (const auto &label : std::as_const(labels)) {
        const auto count = labels.count(label);
        const auto text = count > 1 ? tr("%1 ×%2").arg(label).arg(count) : label;
        if (!seen.contains(text))
            seen << text;
    }
    return seen.join(", ");
}

bool Workspaces::save()
{
    QDir().mkpath(QFileInfo(m_file).path());
    QSaveFile file(m_file);
    const bool saved = file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(m_all).toJson()) > 0 && file.commit();
    if (!saved)
        Q_EMIT message(tr("Could not save the workspace"), file.errorString());
    Q_EMIT changed();
    return saved;
}

void Workspaces::capture(const QString &name)
{
    m_kwin->captureWorkspace(name);
}

void Workspaces::captured(const QString &name, const QString &json)
{
    QJsonArray windows;
    for (const auto &value : QJsonDocument::fromJson(json.toUtf8()).array()) {
        auto window = value.toObject();
        const auto app = window["app"].toString(), windowClass = window["class"].toString();
        const auto launcher = findLauncher(app, windowClass);
        window["launcher"] = launcher.id;
        window["label"] = launcher.name.isEmpty() ? (windowClass.isEmpty() ? app : windowClass) : launcher.name;
        for (const auto *screen : QGuiApplication::screens()) {
            if (screen->name() == window["output"].toString())
                window["screen"] = KWin::screenKey(screen);
        }
        windows << window;
    }
    if (windows.isEmpty()) {
        Q_EMIT message(tr("Nothing to save"), tr("No windows are open on this desktop."));
        return;
    }
    const QJsonObject workspace{{"name", name}, {"windows", windows}};
    if (const int at = indexOf(name); at >= 0)
        m_all[at] = workspace;
    else
        m_all << workspace;
    save();
}

void Workspaces::remove(const QString &name)
{
    if (const int at = indexOf(name); at >= 0) {
        m_all.removeAt(at);
        save();
    }
}

void Workspaces::open(const QString &name)
{
    const int at = indexOf(name);
    if (at < 0) {
        Q_EMIT message(tr("No such workspace"), name);
        return;
    }
    auto windows = m_all[at].toObject()["windows"].toArray();
    m_opening = name;
    m_slots.clear();
    for (auto value : windows) {
        auto window = value.toObject();
        auto launcher = window["launcher"].toString();
        if (QStandardPaths::locate(QStandardPaths::ApplicationsLocation, launcher + ".desktop").isEmpty())
            launcher.clear(); // not installed any more
        m_slots << Slot{launcher, window["label"].toString()};
        // The same monitor may be on another port now. Two alike are told apart by port.
        QString output;
        for (const auto *screen : QGuiApplication::screens()) {
            if (KWin::screenKey(screen) == window["screen"].toString()
                && (output.isEmpty() || screen->name() == window["output"].toString()))
                output = screen->name();
        }
        window["output"] = output;
        value = window;
    }
    m_again.stop();
    m_giveUp.start(60 * 1000);
    m_kwin->openWorkspace(windows);
}

void Workspaces::filled(const QString &numbers, bool first)
{
    if (m_opening.isEmpty())
        return;
    for (const auto &number : numbers.split(' ', Qt::SkipEmptyParts)) {
        if (const int i = number.toInt(); i >= 0 && i < m_slots.size())
            m_slots[i].filled = true;
    }
    if (std::all_of(m_slots.cbegin(), m_slots.cend(), [](auto &slot) { return slot.filled; }))
        finish();
    else
        // A browser may bring back several windows from one start, so give it a moment.
        m_again.start(first ? 0 : 1500);
}

void Workspaces::startMissing()
{
    for (auto &slot : m_slots) {
        // One at a time of each app: some refuse a second start while still loading.
        const bool busy = std::any_of(m_slots.cbegin(), m_slots.cend(), [&](auto &other) {
            return other.launcher == slot.launcher && other.started && !other.filled;
        });
        if (slot.filled || slot.started || slot.launcher.isEmpty() || busy)
            continue;
        slot.started = QProcess::startDetached("kstart", {"--application", slot.launcher});
    }
    // Nothing left that could still appear.
    if (std::none_of(m_slots.cbegin(), m_slots.cend(), [](auto &slot) { return slot.started && !slot.filled; }))
        finish();
}

void Workspaces::finish()
{
    m_again.stop();
    m_giveUp.stop();
    if (m_kwin)
        m_kwin->closeWorkspaceScript();
    QStringList missing;
    for (const auto &slot : std::as_const(m_slots)) {
        if (!slot.filled && !missing.contains(slot.label))
            missing << slot.label;
    }
    m_slots.clear();
    const auto name = std::exchange(m_opening, {});
    if (!missing.isEmpty())
        Q_EMIT message(tr("%1: not everything opened").arg(name), missing.join(", "));
}
