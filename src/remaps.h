#pragma once
#include <QKeySequence>
#include <QList>
#include <QObject>

// A key that can be sent or remapped to.
struct Key {
    QString symbol; // its name in xkbcommon, such as Escape
    QString label;
    Qt::Key qt = Qt::Key_unknown;
};
const QList<Key> &knownKeys();
// The xkbcommon symbol for the last key of a shortcut, without its modifiers.
uint symbolFor(const QKeySequence &keys);

struct KeyRemap {
    QString from; // the key's place on the keyboard, in xkb's words: CAPS, AC01
    QString label;
    QString to; // a Key's symbol
};

struct ShortcutRemap {
    enum Kind { Press, Type, Open };
    QKeySequence from;
    Kind kind = Press;
    QString to; // a shortcut, words to type, or something to open
};

// Like PowerToys' Keyboard Manager. An app cannot stand between the keyboard and the
// others on Wayland, so single keys are changed in the keymap KWin loads from
// ~/.config/xkb. Shortcuts are ordinary KDE ones, which App listens to.
class Remaps : public QObject
{
    Q_OBJECT
public:
    explicit Remaps(const QString &folder);

    const QList<KeyRemap> &keys() const { return m_keys; }
    const QList<ShortcutRemap> &shortcuts() const { return m_shortcuts; }
    // Both replace what was there for the same key. An empty answer is good news.
    QString setKey(const KeyRemap &remap);
    QString removeKey(const QString &from);
    void setShortcut(const ShortcutRemap &remap);
    void removeShortcut(const QKeySequence &from);

    // What is printed on a key, from the code the keyboard sends. Empty `from` if unknown.
    static KeyRemap keyAt(uint scanCode);
    static QString labelOf(const QString &symbol);
    // KWin looks for ~/.config/xkb only when it starts.
    static bool needsNewLogin();
    static QString symbolsFile(const QList<KeyRemap> &keys);

Q_SIGNALS:
    void shortcutsChanged();

private:
    QString apply(const QList<KeyRemap> &keys);
    void save() const;

    QString m_file;
    QList<KeyRemap> m_keys;
    QList<ShortcutRemap> m_shortcuts;
};
