#include "keyboard.h"

#include "fake-input-client.h"
#include "remaps.h"
#include <QGuiApplication>
#include <QStringList>
#include <linux/input-event-codes.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>

static void letGo(org_kde_kwin_fake_input *input)
{
    // KWin drops the connection of an app that sends "destroy" to an older version.
    if (org_kde_kwin_fake_input_get_version(input) >= ORG_KDE_KWIN_FAKE_INPUT_DESTROY_SINCE_VERSION)
        org_kde_kwin_fake_input_destroy(input);
    else
        wl_proxy_destroy(reinterpret_cast<wl_proxy *>(input));
}

Keyboard::Keyboard()
{
    auto *wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!wayland)
        return;
    m_display = wayland->display();

    // A queue of our own, so waiting for the answer does not run Qt's events.
    auto *queue = wl_display_create_queue(m_display);
    auto *wrapped = static_cast<wl_display *>(wl_proxy_create_wrapper(m_display));
    wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(wrapped), queue);
    auto *registry = wl_display_get_registry(wrapped);
    wl_proxy_wrapper_destroy(wrapped);

    static const wl_registry_listener listener{
        [](void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
            if (qstrcmp(interface, org_kde_kwin_fake_input_interface.name) == 0) {
                static_cast<Keyboard *>(data)->m_input = static_cast<org_kde_kwin_fake_input *>(
                    wl_registry_bind(registry, name, &org_kde_kwin_fake_input_interface, std::min(version, 6u)));
            }
        },
        [](void *, wl_registry *, uint32_t) {}};
    wl_registry_add_listener(registry, &listener, this);
    wl_display_roundtrip_queue(m_display, queue);
    wl_registry_destroy(registry);

    if (m_input) {
        wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(m_input), nullptr);
        if (org_kde_kwin_fake_input_get_version(m_input) < ORG_KDE_KWIN_FAKE_INPUT_KEYBOARD_KEY_SINCE_VERSION) {
            letGo(m_input);
            m_input = nullptr;
        } else {
            org_kde_kwin_fake_input_authenticate(m_input, "Mouse Companion", "Paste the item you picked, and press remapped shortcuts");
        }
    }
    wl_event_queue_destroy(queue);
}

Keyboard::~Keyboard()
{
    if (m_input)
        letGo(m_input);
}

void Keyboard::key(unsigned code, bool down)
{
    org_kde_kwin_fake_input_keyboard_key(
        m_input, code, down ? WL_KEYBOARD_KEY_STATE_PRESSED : WL_KEYBOARD_KEY_STATE_RELEASED);
}

bool Keyboard::isTerminal(const QString &windowClass)
{
    static const QStringList terminals{"konsole", "yakuake", "alacritty", "kitty", "ghostty", "foot", "wezterm",
                                       "xterm", "terminator", "tilix", "ptyxis", "gnome-terminal", "kgx", "warp",
                                       "rio", "contour", "xfce4-terminal"};
    const auto name = windowClass.toLower();
    // Matches both "konsole" and reverse-domain names such as "org.kde.konsole".
    return std::any_of(terminals.cbegin(), terminals.cend(), [&](auto &terminal) {
        return name == terminal || name.endsWith('.' + terminal);
    });
}

bool Keyboard::canSend() const
{
    return m_input && org_kde_kwin_fake_input_get_version(m_input) >= ORG_KDE_KWIN_FAKE_INPUT_KEYBOARD_KEYSYM_SINCE_VERSION;
}

void Keyboard::symbol(uint symbol, bool down)
{
    org_kde_kwin_fake_input_keyboard_keysym(
        m_input, symbol, down ? WL_KEYBOARD_KEY_STATE_PRESSED : WL_KEYBOARD_KEY_STATE_RELEASED);
}

void Keyboard::press(const QKeySequence &keys)
{
    const auto last = symbolFor(keys);
    if (!canSend() || last == XKB_KEY_NoSymbol)
        return;
    const std::pair<Qt::KeyboardModifier, uint> modifiers[] = {{Qt::ControlModifier, XKB_KEY_Control_L},
                                                               {Qt::ShiftModifier, XKB_KEY_Shift_L},
                                                               {Qt::AltModifier, XKB_KEY_Alt_L},
                                                               {Qt::MetaModifier, XKB_KEY_Super_L}};
    const auto wanted = keys[0].keyboardModifiers();
    for (const auto &[modifier, name] : modifiers) {
        if (wanted & modifier)
            symbol(name, true);
    }
    symbol(last, true);
    symbol(last, false);
    for (const auto &[modifier, name] : modifiers) {
        if (wanted & modifier)
            symbol(name, false);
    }
    wl_display_flush(m_display);
}

void Keyboard::type(const QString &text)
{
    if (!canSend())
        return;
    for (const auto character : text.toUcs4()) {
        const auto name = character == '\n' ? uint(XKB_KEY_Return) : xkb_utf32_to_keysym(character);
        symbol(name, true);
        symbol(name, false);
    }
    wl_display_flush(m_display);
}

void Keyboard::paste(const QString &windowClass, bool bySymbol)
{
    if (!m_input)
        return;
    const bool shift = isTerminal(windowClass);
    if (bySymbol && canSend()) {
        press(QKeySequence(shift ? "Ctrl+Shift+V" : "Ctrl+V"));
        return;
    }
    key(KEY_LEFTCTRL, true);
    if (shift)
        key(KEY_LEFTSHIFT, true);
    key(KEY_V, true);
    key(KEY_V, false);
    if (shift)
        key(KEY_LEFTSHIFT, false);
    key(KEY_LEFTCTRL, false);
    wl_display_flush(m_display);
}
