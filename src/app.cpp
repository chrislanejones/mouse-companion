#include "app.h"

#include "keysdialog.h"
#include "ocr.h"
#include "popup.h"
#include "pictures.h"
#include "resizedialog.h"
#include "ruler.h"

#include <KGlobalAccel>
#include <KGlobalShortcutInfo>
#include <KSystemClipboard>
#include <QAction>
#include <QApplication>
#include <QDesktopServices>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFileInfo>
#include <QMenu>
#include <QProcess>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QSystemTrayIcon>
#include <QTemporaryFile>

static QString dataFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/mouse-companion";
}

App::App()
    : history(dataFolder()), workspaces(dataFolder(), &kwin), remaps(dataFolder())
{
    QSettings settings;
    history.setLimit(settings.value("history/limit", 200).toInt());
    history.setKeepAfterRestart(settings.value("history/keep", true).toBool());
    m_paused = settings.value("history/paused", false).toBool();

    if (!kwin.start())
        qWarning("KWin did not answer, so the popup cannot follow the pointer and zones will not work.");

    connect(KSystemClipboard::instance(), &KSystemClipboard::changed, this, [this](QClipboard::Mode mode) {
        if (mode == QClipboard::Clipboard)
            clipboardChanged();
    });

    addShortcut("clipboard", tr("Clipboard history"), QKeySequence("Meta+V"), [this] { Show(int(Tab::Clipboard)); });
    addShortcut("emoji", tr("Emoji picker"), QKeySequence("Meta+."), [this] { Show(int(Tab::Emoji)); });
    addShortcut("accents", tr("Accents and symbols"), QKeySequence("Meta+;"), [this] { Show(int(Tab::Accents)); });
    addShortcut("snip", tr("Copy text from the screen"), QKeySequence("Meta+Shift+T"), [this] { Snip(); });
    addShortcut("zone-left", tr("Move window one zone left"), QKeySequence("Meta+Left"),
                [this] { kwin.moveToZone(-1, zonedScreens()); });
    addShortcut("zone-right", tr("Move window one zone right"), QKeySequence("Meta+Right"),
                [this] { kwin.moveToZone(1, zonedScreens()); });

    // The same keys as PowerToys.
    addShortcut("color", tr("Pick a color"), QKeySequence("Meta+Shift+C"), [this] { PickColor(); });
    addShortcut("on-top", tr("Keep window on top"), QKeySequence("Meta+Ctrl+T"), [this] { KeepOnTop(); });
    addShortcut("workspaces", tr("Workspaces"), QKeySequence("Meta+Ctrl+`"), [this] { Show(int(Tab::Workspaces)); });
    connect(&workspaces, &Workspaces::message, this, &App::notify);
    addShortcut("measure", tr("Measure the screen"), QKeySequence("Meta+Ctrl+Shift+M"), [this] { Measure(); });

    connect(&remaps, &Remaps::shortcutsChanged, this, &App::listenForRemaps);
    listenForRemaps();
    m_releaseTooLate.setSingleShot(true);
    m_releaseTooLate.setInterval(5000);
    connect(&m_releaseTooLate, &QTimer::timeout, this, [this] { m_onRelease = {}; });
    connect(&m_modifiers, &KModifierKeyInfo::keyPressed, this, [this] {
        if (!m_onRelease || modifierHeld())
            return;
        m_releaseTooLate.stop();
        std::exchange(m_onRelease, {})();
    });

    // Normally KWin says when focus is back. This covers it never saying so.
    m_pasteFallback.setSingleShot(true);
    m_pasteFallback.setInterval(500);
    connect(&m_pasteFallback, &QTimer::timeout, this, [this] { pressPaste({}); });

    m_popup = new Popup(*this);
    makeTray();

    applyAllZones();
    connect(qApp, &QGuiApplication::screenAdded, this, [this](QScreen *screen) {
        // Give KWin a moment to finish setting up a monitor that was just plugged in.
        QTimer::singleShot(1500, screen, [this, screen] { applyZones(screen); });
    });

    if (!settings.contains("startup/chosen"))
        setStartsAtLogin(true);
}

App::~App()
{
    delete m_popup;
}

// --- Clipboard ---------------------------------------------------------------

void App::clipboardChanged()
{
    const auto *mime = KSystemClipboard::instance()->mimeData(QClipboard::Clipboard);
    if (!mime || mime->formats().isEmpty() || mime->hasFormat(History::OwnMark))
        return;
    m_current = m_paused ? QString() : history.record(mime);
}

void App::pasteClip(const QString &id, bool plainText)
{
    const auto *clip = history.find(id);
    if (!clip)
        return;
    auto *mime = history.mimeFor(*clip, plainText);
    history.touch(id);
    m_current = id;
    m_restore.clear();
    paste(mime);
}

void App::pasteEmoji(const QString &symbol)
{
    auto *mime = new QMimeData;
    mime->setText(symbol);
    mime->setData(History::OwnMark, "1");
    if (m_keyboard.available()) {
        // Pasting an emoji should not cost you what you had copied. Klipper is
        // asked to skip it too, with the mark it honours.
        mime->setData("x-kde-passwordManagerHint", "secret");
        m_restore = m_current;
    }
    paste(mime);
}

void App::paste(QMimeData *mime)
{
    KSystemClipboard::instance()->setMimeData(mime, QClipboard::Clipboard);
    if (!m_keyboard.available()) {
        m_popup->hide();
        notify(tr("Copied"), tr("Press Ctrl+V to paste it."));
        return;
    }
    m_pastePending = true;
    m_pasteFallback.start();
    if (m_popup->pinned())
        kwin.focusPrevious();
    else
        m_popup->hide();
}

void App::FocusReturned(const QString &windowClass)
{
    if (m_pastePending) // a short wait, so the window has taken the keyboard
        QTimer::singleShot(40, this, [this, windowClass] { pressPaste(windowClass); });
}

void App::pressPaste(const QString &windowClass)
{
    if (!m_pastePending)
        return;
    m_pastePending = false;
    m_pasteFallback.stop();
    const auto &moved = remaps.keys();
    m_keyboard.paste(windowClass, std::any_of(moved.cbegin(), moved.cend(), [](auto &key) {
                         return key.from == "LCTL" || key.from == "LFSH" || key.from == "AB04"; // where V is
                     }));
    if (m_restore.isEmpty())
        return;
    QTimer::singleShot(800, this, [this, id = std::exchange(m_restore, {})] {
        // Only if nothing else was copied or pasted in the meantime.
        if (const auto *clip = history.find(id); clip && id == m_current && !m_pastePending)
            KSystemClipboard::instance()->setMimeData(history.mimeFor(*clip), QClipboard::Clipboard);
    });
}

void App::copyText(const QString &text)
{
    auto *mime = new QMimeData;
    mime->setText(text);
    if (!m_paused)
        m_current = history.record(mime);
    mime->setData(History::OwnMark, "1");
    KSystemClipboard::instance()->setMimeData(mime, QClipboard::Clipboard);
}

void App::setRecordingPaused(bool paused)
{
    m_paused = paused;
    QSettings().setValue("history/paused", paused);
}

// --- Text from the screen and from files -------------------------------------

void App::Snip()
{
    if (m_snipping)
        return;
    m_popup->hide();
    const auto file = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/mouse-companion-snip.png";
    QFile::remove(file);

    m_snipping = true;
    auto *spectacle = new QProcess(this);
    connect(spectacle, &QProcess::errorOccurred, this, [this, spectacle](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_snipping = false;
            spectacle->deleteLater();
            notify(tr("Cannot take a snip"), tr("Install Spectacle, KDE's screenshot tool."));
        }
    });
    connect(spectacle, &QProcess::finished, this, [this, spectacle, file] {
        m_snipping = false;
        spectacle->deleteLater();
        const QImage image(file);
        QFile::remove(file);
        if (image.isNull()) // Esc was pressed
            return;
        auto *ocr = new Ocr(this);
        connect(ocr, &Ocr::finished, this, [this](const QString &text) {
            if (text.isEmpty()) {
                notify(tr("No text found"), tr("Try a tighter box around the words."));
                return;
            }
            copyText(text);
            notify(tr("Text copied"), text.left(200));
        });
        connect(ocr, &Ocr::failed, this, [this](const QString &why) { notify(tr("Could not read that"), why); });
        ocr->readImage(image);
    });
    spectacle->start("spectacle", {"--background", "--nonotify", "--region", "--output", file});
}

void App::ReadFiles(const QStringList &files)
{
    m_popup->open(Tab::Text);
    m_popup->readFiles(files);
}

// --- Tools -------------------------------------------------------------------

void App::spectacle(const QStringList &arguments)
{
    m_popup->hide();
    if (!QProcess::startDetached("spectacle", arguments))
        notify(tr("Cannot open Spectacle"), tr("Install Spectacle, KDE's screenshot tool."));
}

void App::PickColor()
{
    m_popup->hide();
    // Only KWin can see the whole screen. It answers once you have clicked somewhere.
    const auto call = QDBusMessage::createMethodCall("org.kde.KWin", "/ColorPicker", "org.kde.kwin.ColorPicker", "pick");
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 5 * 60 * 1000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        if (watcher->isError()) {
            if (!watcher->error().name().endsWith("Cancelled")) // Esc was pressed
                notify(tr("Could not pick a color"), watcher->error().message());
            return;
        }
        uint rgb = 0;
        const auto answer = watcher->reply().arguments().value(0).value<QDBusArgument>();
        answer.beginStructure();
        answer >> rgb;
        answer.endStructure();
        const QColor color = QColor::fromRgb(rgb);
        QSettings().setValue("color/last", color.name());
        copyText(color.name());
        notify(tr("%1 copied").arg(color.name()), tr("The Tools tab has it as RGB and HSL too."));
    });
}

void App::Measure()
{
    m_popup->hide();
    Ruler::open();
}

void App::KeepOnTop()
{
    m_popup->hide();
    kwin.toggleOnTop();
}

void App::OnTopChanged(const QString &window, bool onTop)
{
    notify(onTop ? tr("Stays on top") : tr("No longer on top"), window);
}

void App::OpenWorkspace(const QString &name)
{
    if (!m_popup->pinned())
        m_popup->hide();
    workspaces.open(name);
}

void App::WorkspaceCaptured(const QString &name, const QString &windows)
{
    workspaces.captured(name, windows);
}

void App::WorkspaceFilled(const QString &numbers, bool first)
{
    workspaces.filled(numbers, first);
}

void App::ResizePictures(const QStringList &files)
{
    if (files.isEmpty())
        return;
    m_popup->hide();
    auto *dialog = new ResizeDialog(files);
    dialog->show();
    dialog->activateWindow();
}

// --- Zones -------------------------------------------------------------------

static QString zoneKey(const QScreen *screen)
{
    return "zones/" + KWin::screenKey(screen);
}

QString App::layoutOf(const QScreen *screen) const
{
    const auto saved = QSettings().value(zoneKey(screen) + "/layout");
    if (saved.isValid())
        return saved.toString();
    // A super-wide monitor starts in thirds; anything else is left alone.
    const auto size = screen->size();
    return size.width() >= 2.2 * size.height() ? "1 1 1" : "";
}

void App::setLayout(QScreen *screen, const QString &layout)
{
    QSettings settings;
    settings.setValue(zoneKey(screen) + "/layout", layout);
    settings.remove(zoneKey(screen) + "/done");
    applyZones(screen);
}

void App::applyZones(QScreen *screen)
{
    const auto widths = KWin::parseWidths(layoutOf(screen));
    if (widths.isEmpty())
        return;
    // Each desktop is set once. After that KWin keeps it, with any change you
    // make by hand, and windows stay in their zones when the monitor comes back.
    const auto done = zoneKey(screen) + "/done/" + screen->name();
    kwin.applyLayout(screen->name(), done, widths, QSettings().value(done).toStringList());
}

void App::applyAllZones()
{
    for (auto *screen : QGuiApplication::screens())
        applyZones(screen);
}

void App::LayoutApplied(const QString &screenKey, const QString &desktops)
{
    if (desktops.isEmpty() || !screenKey.startsWith("zones/"))
        return;
    QSettings settings;
    settings.setValue(screenKey, settings.value(screenKey).toStringList() + desktops.split(' '));
}

void App::DesktopsChanged()
{
    applyAllZones();
}

QStringList App::zonedScreens() const
{
    QStringList names;
    for (const auto *screen : QGuiApplication::screens()) {
        if (!layoutOf(screen).isEmpty())
            names << screen->name();
    }
    return names;
}

// --- Shortcuts ---------------------------------------------------------------

// What else in KDE answers to these keys. KDE lets two apps register the same
// ones without complaint, and then only one of them hears the key.
static bool usedElsewhere(const QKeySequence &keys)
{
    const auto holders = KGlobalAccel::globalShortcutsByKey(keys);
    return std::any_of(holders.cbegin(), holders.cend(), [](auto &holder) {
        return holder.componentUniqueName() != QCoreApplication::applicationName();
    });
}

void App::addShortcut(const QString &id, const QString &text, const QKeySequence &keys, std::function<void()> run)
{
    auto *action = new QAction(text, this);
    action->setObjectName(id);
    connect(action, &QAction::triggered, this, run);
    m_shortcuts << Shortcut{action, keys};

    auto *accel = KGlobalAccel::self();
    accel->setDefaultShortcut(action, {keys});
    QSettings settings;
    if (!settings.value("shortcuts/known").toStringList().contains(id)) {
        settings.setValue("shortcuts/known", settings.value("shortcuts/known").toStringList() << id);
        if (usedElsewhere(keys)) { // leave it alone until takeShortcuts()
            accel->setShortcut(action, {}, KGlobalAccel::NoAutoloading);
            return;
        }
    }
    accel->setShortcut(action, {keys}); // or whatever was chosen in System Settings
}

QKeySequence App::keysFor(const Shortcut &shortcut) const
{
    const auto keys = KGlobalAccel::self()->shortcut(shortcut.action).value(0);
    return keys.isEmpty() || usedElsewhere(keys) ? QKeySequence() : keys;
}

bool App::ownsAllShortcuts() const
{
    return std::none_of(m_shortcuts.cbegin(), m_shortcuts.cend(), [this](auto &s) { return keysFor(s).isEmpty(); });
}

void App::takeShortcuts()
{
    auto *accel = KGlobalAccel::self();
    for (const auto &shortcut : std::as_const(m_shortcuts)) {
        if (!keysFor(shortcut).isEmpty())
            continue; // including one you changed in System Settings
        // Let go first, so that what gets taken away is never our own.
        accel->setShortcut(shortcut.action, {}, KGlobalAccel::NoAutoloading);
        for (int i = 0; i < 5 && usedElsewhere(shortcut.wanted); ++i)
            KGlobalAccel::stealShortcutSystemwide(shortcut.wanted);
        accel->setShortcut(shortcut.action, {shortcut.wanted}, KGlobalAccel::NoAutoloading);
    }
}

App::Holder App::usedBy(const QKeySequence &keys) const
{
    for (const auto &shortcut : m_shortcuts) {
        if (KGlobalAccel::self()->shortcut(shortcut.action).contains(keys))
            return {shortcut.action->text(), true};
    }
    for (const auto &holder : KGlobalAccel::globalShortcutsByKey(keys)) {
        if (holder.componentUniqueName() != QCoreApplication::applicationName())
            return {holder.friendlyName(), false};
    }
    return {};
}

// --- Remapped shortcuts ------------------------------------------------------

void App::RemapKeys()
{
    m_popup->hide();
    if (!m_keysDialog)
        m_keysDialog = new KeysDialog(*this);
    m_keysDialog->show();
    m_keysDialog->raise();
    m_keysDialog->activateWindow();
}

void App::listenForRemaps()
{
    auto *accel = KGlobalAccel::self();
    for (auto *action : std::as_const(m_remapActions)) {
        const auto keys = action->data().value<QKeySequence>();
        const auto &now = remaps.shortcuts();
        if (std::none_of(now.cbegin(), now.cend(), [&](auto &remap) { return remap.from == keys; }))
            accel->removeAllShortcuts(action);
        action->deleteLater();
    }
    m_remapActions.clear();
    for (const auto &remap : remaps.shortcuts()) {
        const auto keys = remap.from.toString(QKeySequence::PortableText);
        auto *action = new QAction(tr("Remapped: %1").arg(remap.to.simplified().left(40)), this);
        action->setObjectName("remap " + keys);
        action->setData(QVariant::fromValue(remap.from));
        connect(action, &QAction::triggered, this, [this, remap] { runRemap(remap); });
        for (int i = 0; i < 5 && usedElsewhere(remap.from); ++i) // you said yes to this when adding it
            KGlobalAccel::stealShortcutSystemwide(remap.from);
        accel->setShortcut(action, {remap.from}, KGlobalAccel::NoAutoloading);
        m_remapActions << action;
    }
}

bool App::modifierHeld() const
{
    return m_modifiers.isKeyPressed(Qt::Key_Control) || m_modifiers.isKeyPressed(Qt::Key_Shift)
        || m_modifiers.isKeyPressed(Qt::Key_Alt) || m_modifiers.isKeyPressed(Qt::Key_Meta);
}

void App::runRemap(const ShortcutRemap &remap)
{
    if (remap.kind == ShortcutRemap::Open) {
        const auto target = remap.to.trimmed();
        const auto url = QUrl::fromUserInput(target, QDir::homePath(), QUrl::AssumeLocalFile);
        auto words = QProcess::splitCommand(target);
        const bool command = !words.isEmpty() && !QStandardPaths::findExecutable(words[0]).isEmpty();
        if (command ? !QProcess::startDetached(words.takeFirst(), words) : !QDesktopServices::openUrl(url))
            notify(tr("Could not open that"), target);
        return;
    }
    if (!m_keyboard.canSend()) {
        notify(tr("Cannot press keys"), tr("This needs a newer KDE Plasma."));
        return;
    }
    // Your fingers are still on the old keys, which would mix with the new ones.
    m_onRelease = [this, remap] {
        if (remap.kind == ShortcutRemap::Type)
            m_keyboard.type(remap.to);
        else
            m_keyboard.press(QKeySequence(remap.to, QKeySequence::PortableText));
    };
    if (modifierHeld())
        m_releaseTooLate.start();
    else
        std::exchange(m_onRelease, {})();
}

// --- Startup, tray, notifications --------------------------------------------

static QString autostartFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/autostart/mouse-companion.desktop";
}

bool App::startsAtLogin() const
{
    QFile file(autostartFile());
    return file.open(QIODevice::ReadOnly) && !file.readAll().contains("Hidden=true");
}

void App::setStartsAtLogin(bool on)
{
    QSettings().setValue("startup/chosen", true);
    QFile file(autostartFile());
    if (!on) {
        file.remove();
        return;
    }
    QDir().mkpath(QFileInfo(file).path());
    if (file.open(QIODevice::WriteOnly)) {
        file.write("[Desktop Entry]\nType=Application\nName=Mouse Companion\nIcon=mouse-companion\nExec="
                   + QCoreApplication::applicationFilePath().toUtf8() + " --hidden\n");
    }
}

void App::makeTray()
{
    m_tray = new QSystemTrayIcon(QIcon::fromTheme("mouse-companion", QIcon(":/mouse-companion.svg")), this);
    auto *menu = new QMenu(m_popup);
    menu->addAction(QIcon::fromTheme("edit-paste"), tr("Clipboard history"), this, [this] { Show(int(Tab::Clipboard)); });
    menu->addAction(QIcon::fromTheme("smiley"), tr("Emoji picker"), this, [this] { Show(int(Tab::Emoji)); });
    menu->addAction(QIcon::fromTheme("accessories-character-map"), tr("Accents and symbols"), this,
                    [this] { Show(int(Tab::Accents)); });
    menu->addAction(QIcon::fromTheme("document-scan"), tr("Copy text from the screen"), this, &App::Snip);
    menu->addAction(QIcon::fromTheme("tools"), tr("Tools"), this, [this] { Show(int(Tab::Tools)); });
    menu->addSeparator();
    auto *keepAwake = menu->addAction(tr("Keep awake"));
    keepAwake->setCheckable(true);
    connect(keepAwake, &QAction::triggered, this, [this](bool on) { awake.set(on ? Awake::Forever : 0); });
    menu->addAction(QIcon::fromTheme("configure"), tr("Settings"), this, [this] { Show(int(Tab::Settings)); });
    menu->addSeparator();
    menu->addAction(QIcon::fromTheme("application-exit"), tr("Quit"), qApp, &QApplication::quit);
    m_tray->setContextMenu(menu);

    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger)
            Show(int(Tab::Clipboard));
    });
    auto showAwake = [this, keepAwake] {
        keepAwake->setChecked(awake.active());
        m_tray->setToolTip(tr("Mouse Companion") + '\n' + awake.summary());
    };
    connect(&awake, &Awake::changed, this, showAwake);
    showAwake();
    m_tray->show();
}

void App::notify(const QString &title, const QString &text)
{
    m_tray->showMessage(title, text, QIcon::fromTheme("mouse-companion", QIcon(":/mouse-companion.svg")), 4000);
}

void App::Show(int tab)
{
    const auto wanted = Tab(std::clamp(tab, 0, int(Tab::Settings)));
    // The same key again closes it.
    if (m_popup->isActiveWindow() && m_popup->tab() == wanted)
        m_popup->hide();
    else
        m_popup->open(wanted);
}
