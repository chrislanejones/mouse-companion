#pragma once
#include <QKeySequence>
#include <QString>

struct org_kde_kwin_fake_input;
struct wl_display;

// Presses keys for you, through the input protocol KWin gives to apps
// whose launcher asks for it (see data/mouse-companion.desktop.in).
class Keyboard
{
public:
    Keyboard();
    ~Keyboard();
    bool available() const { return m_input; }
    // With `bySymbol` it finds Ctrl and V wherever they are now, in case they were remapped.
    void paste(const QString &windowClass, bool bySymbol = false);
    // Sending any key needs version 6 of the protocol, so a recent Plasma.
    bool canSend() const;
    void press(const QKeySequence &keys);
    void type(const QString &text);
    // Terminals use Ctrl+Shift+V.
    static bool isTerminal(const QString &windowClass);

private:
    void key(unsigned code, bool down);
    void symbol(uint symbol, bool down);
    org_kde_kwin_fake_input *m_input = nullptr;
    wl_display *m_display = nullptr;
};
