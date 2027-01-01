#include "remaps.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusMessage>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <memory>
#include <xkbcommon/xkbcommon.h>

static const auto Option = QStringLiteral("mousecompanion:keys");

const QList<Key> &knownKeys()
{
    static const QList<Key> keys = [] {
        QList<Key> keys{
            {"Escape", "Esc", Qt::Key_Escape},
            {"Return", "Enter", Qt::Key_Return},
            {"BackSpace", "Backspace", Qt::Key_Backspace},
            {"Delete", "Delete", Qt::Key_Delete},
            {"Tab", "Tab", Qt::Key_Tab},
            {"space", "Space", Qt::Key_Space},
            {"Control_L", "Left Ctrl", Qt::Key_Control},
            {"Control_R", "Right Ctrl"},
            {"Shift_L", "Left Shift", Qt::Key_Shift},
            {"Shift_R", "Right Shift"},
            {"Alt_L", "Left Alt", Qt::Key_Alt},
            {"Super_L", "Left Win", Qt::Key_Meta},
            {"Super_R", "Right Win"},
            {"Caps_Lock", "Caps Lock", Qt::Key_CapsLock},
            {"Menu", "Menu", Qt::Key_Menu},
            {"Left", "←", Qt::Key_Left},
            {"Right", "→", Qt::Key_Right},
            {"Up", "↑", Qt::Key_Up},
            {"Down", "↓", Qt::Key_Down},
            {"Home", "Home", Qt::Key_Home},
            {"End", "End", Qt::Key_End},
            {"Prior", "Page Up", Qt::Key_PageUp},
            {"Next", "Page Down", Qt::Key_PageDown},
            {"Insert", "Insert", Qt::Key_Insert},
            {"Print", "Print Screen", Qt::Key_Print},
            {"Pause", "Pause", Qt::Key_Pause},
            {"XF86AudioMute", "Mute", Qt::Key_VolumeMute},
            {"XF86AudioLowerVolume", "Volume down", Qt::Key_VolumeDown},
            {"XF86AudioRaiseVolume", "Volume up", Qt::Key_VolumeUp},
            {"XF86AudioPlay", "Play or pause", Qt::Key_MediaPlay},
            {"XF86AudioPrev", "Previous track", Qt::Key_MediaPrevious},
            {"XF86AudioNext", "Next track", Qt::Key_MediaNext},
            {"XF86MonBrightnessDown", "Screen darker", Qt::Key_MonBrightnessDown},
            {"XF86MonBrightnessUp", "Screen brighter", Qt::Key_MonBrightnessUp},
        };
        for (int i = 1; i <= 24; ++i)
            keys << Key{QStringLiteral("F%1").arg(i), QStringLiteral("F%1").arg(i), Qt::Key(Qt::Key_F1 + i - 1)};
        for (char c = 'a'; c <= 'z'; ++c)
            keys << Key{QString(QChar(c)), QString(QChar(c)).toUpper(), Qt::Key(Qt::Key_A + c - 'a')};
        keys << Key{"VoidSymbol", "Nothing"};
        return keys;
    }();
    return keys;
}

QString Remaps::labelOf(const QString &symbol)
{
    for (const auto &key : knownKeys()) {
        if (key.symbol == symbol)
            return key.label;
    }
    return QString(symbol).replace('_', ' ');
}

uint symbolFor(const QKeySequence &keys)
{
    if (keys.isEmpty())
        return XKB_KEY_NoSymbol;
    auto wanted = keys[keys.count() - 1].key();
    if (wanted == Qt::Key_Backtab)
        wanted = Qt::Key_Tab;
    else if (wanted == Qt::Key_Enter)
        wanted = Qt::Key_Return;
    for (const auto &key : knownKeys()) {
        if (key.qt == wanted)
            return xkb_keysym_from_name(key.symbol.toLatin1(), XKB_KEYSYM_NO_FLAGS);
    }
    return wanted < 0x01000000 ? xkb_utf32_to_keysym(QChar::toLower(char32_t(wanted))) : uint(XKB_KEY_NoSymbol);
}

// --- The keymap --------------------------------------------------------------

using Keymap = std::unique_ptr<xkb_keymap, decltype(&xkb_keymap_unref)>;

static KConfigGroup layoutConfig()
{
    const auto config = KSharedConfig::openConfig("kxkbrc", KConfig::NoGlobals);
    config->reparseConfiguration(); // the layout may have been changed in System Settings
    return KConfigGroup(config, "Layout");
}

// The keyboard as set up in System Settings, with or without the remapped keys.
static Keymap compile(bool remapped)
{
    Keymap keymap(nullptr, &xkb_keymap_unref);
    auto *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    if (!context)
        return keymap;
    const auto config = layoutConfig();
    const auto model = config.readEntry("Model", "pc104").toLatin1();
    const auto layout = config.readEntry("LayoutList").toLatin1();
    const auto variant = config.readEntry("VariantList").toLatin1();
    const auto options = remapped ? config.readEntry("Options").toLatin1() : QByteArray();
    const xkb_rule_names names{nullptr, model.constData(), layout.constData(), variant.constData(), options.constData()};
    keymap.reset(xkb_keymap_new_from_names(context, &names, XKB_KEYMAP_COMPILE_NO_FLAGS));
    xkb_context_unref(context);
    return keymap;
}

static QString symbolOn(xkb_keymap *keymap, xkb_keycode_t code)
{
    const xkb_keysym_t *symbols = nullptr;
    if (xkb_keymap_key_get_syms_by_level(keymap, code, 0, 0, &symbols) < 1)
        return {};
    char name[64] = "";
    xkb_keysym_get_name(symbols[0], name, sizeof name);
    return QString::fromLatin1(name);
}

KeyRemap Remaps::keyAt(uint scanCode)
{
    const auto keymap = compile(false);
    const char *place = keymap ? xkb_keymap_key_get_name(keymap.get(), scanCode) : nullptr;
    if (!place)
        return {};
    const auto symbol = symbolOn(keymap.get(), scanCode);
    const auto code = xkb_keysym_to_utf32(xkb_keysym_from_name(symbol.toLatin1(), XKB_KEYSYM_NO_FLAGS));
    const bool printed = code > ' ' && code != 0x7f;
    return {place, printed ? QString::fromUcs4(reinterpret_cast<const char32_t *>(&code), 1).toUpper() : labelOf(symbol), {}};
}

QString Remaps::symbolsFile(const QList<KeyRemap> &keys)
{
    // A key only works as Ctrl when it is on the keymap's list of Ctrl keys. Naming a new
    // one can push the usual one off that list, so that one is named again as well.
    const struct { QString symbol, usual, modifier; } modifiers[] = {
        {"Control_L", "LCTL", "Control"}, {"Control_R", "RCTL", "Control"}, {"Shift_L", "LFSH", "Shift"},
        {"Shift_R", "RTSH", "Shift"},     {"Alt_L", "LALT", "Mod1"},        {"Super_L", "LWIN", "Mod4"},
        {"Super_R", "RWIN", "Mod4"},      {"Caps_Lock", "CAPS", "Lock"},
    };
    QString text = "// Written by Mouse Companion. Change it there.\npartial xkb_symbols \"keys\" {\n";
    for (const auto &key : keys) {
        const auto symbols = key.to.size() == 1 ? key.to + ", " + key.to.toUpper() : key.to;
        text += QStringLiteral("    replace key <%1> { [ %2 ] };\n").arg(key.from, symbols);
    }
    for (const auto &modifier : modifiers) {
        QStringList places;
        bool usualMoved = false;
        for (const auto &key : keys) {
            if (key.to == modifier.symbol)
                places << '<' + key.from + '>';
            usualMoved |= key.from == modifier.usual;
        }
        if (places.isEmpty())
            continue;
        if (!usualMoved)
            places << '<' + modifier.usual + '>';
        text += QStringLiteral("    modifier_map %1 { %2 };\n").arg(modifier.modifier, places.join(", "));
    }
    return text + "};\n";
}

static QString xkbFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/xkb";
}

static QByteArray contents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// Nothing to write means no file.
static bool replaceFile(const QString &path, const QByteArray &text)
{
    if (text.isEmpty())
        return !QFile::exists(path) || QFile::remove(path);
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(text) == text.size() && file.commit();
}

// Rules you wrote yourself stay; only the marked part is ours.
static QByteArray withRule(QByteArray rules, bool on)
{
    static const QRegularExpression ours("// mouse-companion begin\n.*// mouse-companion end\n",
                                         QRegularExpression::DotMatchesEverythingOption);
    auto text = QString::fromUtf8(rules).remove(ours);
    if (on) {
        const bool alone = text.trimmed().isEmpty();
        if (!alone && !text.endsWith('\n'))
            text += '\n';
        text += QStringLiteral("// mouse-companion begin\n%1! option = symbols\n  %2 = +mousecompanion(keys)\n"
                               "// mouse-companion end\n")
                    .arg(alone ? "! include %S/evdev\n" : "", Option);
    }
    return text.trimmed().isEmpty() ? QByteArray() : text.toUtf8();
}

static void tellKWin()
{
    using Changes = QHash<QString, QByteArrayList>;
    qDBusRegisterMetaType<QByteArrayList>();
    qDBusRegisterMetaType<Changes>();
    // What KConfig sends for a changed setting. By hand, as the setting stays the same
    // when only the files behind it change.
    auto signal = QDBusMessage::createSignal("/kxkbrc", "org.kde.kconfig.notify", "ConfigChanged");
    signal << QVariant::fromValue(Changes{{"Layout", {"Options"}}});
    QDBusConnection::sessionBus().send(signal);
}

static void setOption(bool on)
{
    auto config = layoutConfig();
    // KWin ignores the options while ResetOldOptions is off, so do not wake those up.
    QStringList options;
    if (config.readEntry("ResetOldOptions", false))
        options = config.readEntry("Options").split(',', Qt::SkipEmptyParts);
    const bool had = options.removeAll(Option);
    if (on)
        options << Option;
    else if (!had)
        return;
    if (options.isEmpty()) {
        config.deleteEntry("Options");
        config.deleteEntry("ResetOldOptions");
    } else {
        config.writeEntry("Options", options.join(','));
        config.writeEntry("ResetOldOptions", true);
    }
    config.sync();
}

QString Remaps::apply(const QList<KeyRemap> &keys)
{
    const auto symbols = xkbFolder() + "/symbols/mousecompanion", rules = xkbFolder() + "/rules/evdev";
    const auto oldSymbols = contents(symbols), oldRules = contents(rules);
    const bool on = !keys.isEmpty();
    bool good = replaceFile(symbols, on ? symbolsFile(keys).toUtf8() : QByteArray()) && replaceFile(rules, withRule(oldRules, on));
    setOption(on);
    // Try it here first: KWin would fall back to a plain US keyboard.
    if (good && on) {
        const auto keymap = compile(true);
        good = keymap != nullptr;
        for (const auto &key : keys)
            good = good && symbolOn(keymap.get(), xkb_keymap_key_by_name(keymap.get(), key.from.toLatin1())) == key.to;
    }
    if (!good) {
        replaceFile(symbols, oldSymbols);
        replaceFile(rules, oldRules);
        setOption(!m_keys.isEmpty());
        return tr("That did not work with your keyboard layout, so nothing was changed.");
    }
    tellKWin();
    m_keys = keys;
    save();
    return {};
}

static QString thisKWin()
{
    const auto *bus = QDBusConnection::sessionBus().interface();
    const auto pid = bus ? bus->servicePid("org.kde.KWin").value() : 0;
    const auto stat = contents(QStringLiteral("/proc/%1/stat").arg(pid));
    // After the name, which may hold spaces, the 20th value is when it started.
    return QStringLiteral("%1 %2").arg(pid).arg(QString::fromLatin1(stat.mid(stat.lastIndexOf(')') + 2)).section(' ', 19, 19));
}

bool Remaps::needsNewLogin()
{
    return QSettings().value("keys/madeUnder").toString() == thisKWin();
}

// --- The list ----------------------------------------------------------------

Remaps::Remaps(const QString &folder)
    : m_file(folder + "/keys.json")
{
    if (!QFileInfo::exists(xkbFolder()) && QDir().mkpath(xkbFolder()))
        QSettings().setValue("keys/madeUnder", thisKWin());

    const auto all = QJsonDocument::fromJson(contents(m_file)).object();
    for (const auto &value : all["keys"].toArray()) {
        const auto key = value.toObject();
        m_keys << KeyRemap{key["from"].toString(), key["label"].toString(), key["to"].toString()};
    }
    for (const auto &value : all["shortcuts"].toArray()) {
        const auto shortcut = value.toObject();
        m_shortcuts << ShortcutRemap{QKeySequence(shortcut["from"].toString(), QKeySequence::PortableText),
                                     ShortcutRemap::Kind(shortcut["kind"].toInt()), shortcut["to"].toString()};
    }
}

void Remaps::save() const
{
    QJsonArray keys, shortcuts;
    for (const auto &key : m_keys)
        keys << QJsonObject{{"from", key.from}, {"label", key.label}, {"to", key.to}};
    for (const auto &shortcut : m_shortcuts) {
        shortcuts << QJsonObject{{"from", shortcut.from.toString(QKeySequence::PortableText)},
                                 {"kind", int(shortcut.kind)},
                                 {"to", shortcut.to}};
    }
    if (!replaceFile(m_file, QJsonDocument(QJsonObject{{"keys", keys}, {"shortcuts", shortcuts}}).toJson()))
        qWarning("Could not write %s", qPrintable(m_file));
}

QString Remaps::setKey(const KeyRemap &remap)
{
    auto keys = m_keys;
    keys.removeIf([&](auto &key) { return key.from == remap.from; });
    return apply(keys << remap);
}

QString Remaps::removeKey(const QString &from)
{
    auto keys = m_keys;
    keys.removeIf([&](auto &key) { return key.from == from; });
    return apply(keys);
}

void Remaps::setShortcut(const ShortcutRemap &remap)
{
    m_shortcuts.removeIf([&](auto &shortcut) { return shortcut.from == remap.from; });
    m_shortcuts << remap;
    save();
    Q_EMIT shortcutsChanged();
}

void Remaps::removeShortcut(const QKeySequence &from)
{
    m_shortcuts.removeIf([&](auto &shortcut) { return shortcut.from == from; });
    save();
    Q_EMIT shortcutsChanged();
}
