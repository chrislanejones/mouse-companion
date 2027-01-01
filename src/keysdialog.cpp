#include "keysdialog.h"

#include <KKeySequenceRecorder>
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

KeysDialog::KeysDialog(App &app)
    : m_app(app)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Keyboard Manager"));
    resize(600, 560);

    auto *inside = new QWidget;
    auto *lists = new QVBoxLayout(inside);
    lists->setContentsMargins(0, 0, 0, 0);
    auto section = [&](const QString &title, const QString &help) {
        auto *words = new QLabel(QStringLiteral("<b>%1</b><br>%2").arg(title, help));
        words->setWordWrap(true);
        lists->addWidget(words);
        auto *row = new QHBoxLayout;
        lists->addLayout(row);
        return row;
    };
    auto button = [](auto *row, const QString &text, int stretch = 0) {
        auto *made = new QPushButton(text);
        made->setAutoDefault(false);
        row->addWidget(made, stretch);
        return made;
    };

    auto *keys = section(tr("Keys"), tr("Make one key act as another, everywhere."));
    m_keyButton = button(keys, {}, 1);
    keys->addWidget(new QLabel("→"));
    m_keyTo = new QComboBox;
    m_keyTo->setAccessibleName(tr("New key"));
    for (const auto &key : knownKeys())
        m_keyTo->addItem(key.label, key.symbol);
    keys->addWidget(m_keyTo, 1);
    m_keyAdd = button(keys, tr("Add"));
    m_places[0] = new QVBoxLayout;
    lists->addLayout(m_places[0]);
    lists->addSpacing(16);

    auto *shortcuts = section(tr("Shortcuts"), tr("Runs when you let go of the keys."));
    m_fromButton = button(shortcuts, {}, 1);
    m_kind = new QComboBox;
    m_kind->setAccessibleName(tr("What it does"));
    m_kind->addItems({tr("presses"), tr("types"), tr("opens")}); // as in ShortcutRemap::Kind
    shortcuts->addWidget(m_kind);
    m_toButton = button(shortcuts, {}, 1);
    m_toText = new QLineEdit;
    shortcuts->addWidget(m_toText, 1);
    m_shortcutAdd = button(shortcuts, tr("Add"));
    m_places[1] = new QVBoxLayout;
    lists->addLayout(m_places[1]);
    lists->addStretch();

    auto *scroll = new QScrollArea;
    scroll->setWidget(inside);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    m_note = new QLabel;
    m_note->setWordWrap(true);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(scroll, 1);
    layout->addWidget(m_note);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_keyButton, &QPushButton::clicked, this, [this] { listen(ForKey); });
    connect(m_fromButton, &QPushButton::clicked, this, [this] { listen(ForShortcut); });
    connect(m_toButton, &QPushButton::clicked, this, [this] { listen(ForTarget); });
    connect(m_keyAdd, &QPushButton::clicked, this, &KeysDialog::addKey);
    connect(m_shortcutAdd, &QPushButton::clicked, this, &KeysDialog::addShortcut);
    connect(m_kind, &QComboBox::currentIndexChanged, this, &KeysDialog::showButtons);
    connect(m_toText, &QLineEdit::textChanged, this, &KeysDialog::showButtons);
    connect(m_toText, &QLineEdit::returnPressed, m_shortcutAdd, &QPushButton::click);
    showLists();
    showButtons();
    say({});
}

// --- Hearing keys ------------------------------------------------------------

void KeysDialog::listen(Listening what)
{
    if (!m_recorder) {
        m_recorder = new KKeySequenceRecorder(windowHandle(), this);
        m_recorder->setMultiKeyShortcutsAllowed(false);
        connect(m_recorder, &KKeySequenceRecorder::gotKeySequence, this, [this](const QKeySequence &keys) {
            (m_listening == ForShortcut ? m_from : m_to) = keys;
            m_listening = Nothing;
            showButtons();
        });
    }
    const bool again = what == m_listening;
    qApp->removeEventFilter(this);
    m_listening = Nothing;
    m_recorder->cancelRecording();
    if (what != Nothing && !again) {
        m_listening = what;
        // A shortcut without Ctrl, Alt or Win would take a letter away from typing.
        m_recorder->setPatterns(what == ForShortcut ? KKeySequenceRecorder::ModifierAndKey
                                                    : KKeySequenceRecorder::Key | KKeySequenceRecorder::ModifierAndKey);
        // It also stops KDE from acting on the keys meanwhile.
        m_recorder->startRecording();
        if (what == ForKey)
            qApp->installEventFilter(this); // after the recorder's own, so this hears first
    }
    showButtons();
}

bool KeysDialog::eventFilter(QObject *object, QEvent *event)
{
    if (m_listening == ForKey && (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)) {
        if (event->type() == QEvent::KeyPress) {
            const auto key = Remaps::keyAt(static_cast<QKeyEvent *>(event)->nativeScanCode());
            listen(Nothing);
            if (key.from.isEmpty())
                say(tr("KDE does not know that key."));
            else
                m_key = key;
            showButtons();
        }
        event->accept();
        return true;
    }
    return QDialog::eventFilter(object, event);
}

void KeysDialog::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ActivationChange && !isActiveWindow() && m_listening != Nothing)
        listen(Nothing);
    QDialog::changeEvent(event);
}

// --- What is on show ---------------------------------------------------------

static QString words(const QKeySequence &keys)
{
    return keys.toString(QKeySequence::NativeText).replace("Meta", "Win");
}

void KeysDialog::showButtons()
{
    const bool pressing = m_kind->currentIndex() == ShortcutRemap::Press;
    m_keyButton->setText(m_listening == ForKey ? tr("Press a key…") : m_key.from.isEmpty() ? tr("Choose a key") : m_key.label);
    m_fromButton->setText(m_listening == ForShortcut ? tr("Press the keys…") : m_from.isEmpty() ? tr("Choose keys") : words(m_from));
    m_toButton->setText(m_listening == ForTarget ? tr("Press the keys…") : m_to.isEmpty() ? tr("Choose keys") : words(m_to));
    m_toButton->setVisible(pressing);
    m_toText->setVisible(!pressing);
    m_toText->setPlaceholderText(m_kind->currentIndex() == ShortcutRemap::Type ? tr("Words to type")
                                                                               : tr("Web address, file or command"));
    m_keyAdd->setEnabled(!m_key.from.isEmpty());
    m_shortcutAdd->setEnabled(!m_from.isEmpty() && !(pressing ? m_to.isEmpty() : m_toText->text().trimmed().isEmpty()));
}

void KeysDialog::showLists()
{
    for (int i = 0; i < 2; ++i) {
        if (m_lists[i]) { // maybe from a click inside it, so not at once
            m_lists[i]->hide();
            m_lists[i]->deleteLater();
        }
        m_lists[i] = new QWidget;
        (new QVBoxLayout(m_lists[i]))->setContentsMargins(0, 0, 0, 0);
        m_places[i]->addWidget(m_lists[i]);
    }
    auto line = [this](int list, const QString &text, auto remove) {
        auto *row = new QHBoxLayout;
        auto *label = new QLabel(text);
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        auto *button = new QToolButton;
        button->setIcon(QIcon::fromTheme("edit-delete"));
        button->setToolTip(tr("Delete"));
        button->setAccessibleName(tr("Delete: %1").arg(text));
        button->setAutoRaise(true);
        connect(button, &QToolButton::clicked, this, remove);
        row->addWidget(label, 1);
        row->addWidget(button);
        static_cast<QVBoxLayout *>(m_lists[list]->layout())->addLayout(row);
    };
    for (const auto &key : m_app.remaps.keys()) {
        line(0, key.label + "  →  " + Remaps::labelOf(key.to), [this, from = key.from] {
            say(m_app.remaps.removeKey(from));
            showLists();
        });
    }
    for (const auto &shortcut : m_app.remaps.shortcuts()) {
        const auto to = shortcut.kind == ShortcutRemap::Press ? words(QKeySequence(shortcut.to, QKeySequence::PortableText)) : shortcut.to;
        line(1, words(shortcut.from) + ' ' + m_kind->itemText(shortcut.kind) + "  " + to, [this, from = shortcut.from] {
            m_app.remaps.removeShortcut(from);
            say({});
            showLists();
        });
    }
}

void KeysDialog::say(const QString &problem)
{
    auto text = problem;
    if (text.isEmpty() && !m_app.remaps.keys().isEmpty() && Remaps::needsNewLogin())
        text = tr("Log out and in once for changed keys to start working. KDE only looks for them then.");
    m_note->setText(text);
    m_note->setVisible(!text.isEmpty());
}

// --- Adding ------------------------------------------------------------------

void KeysDialog::addKey()
{
    auto key = m_key;
    key.to = m_keyTo->currentData().toString();
    const auto problem = m_app.remaps.setKey(key);
    if (problem.isEmpty())
        m_key = {};
    say(problem);
    showLists();
    showButtons();
}

void KeysDialog::addShortcut()
{
    ShortcutRemap remap{m_from, ShortcutRemap::Kind(m_kind->currentIndex()), m_toText->text()};
    if (remap.kind == ShortcutRemap::Press)
        remap.to = m_to.toString(QKeySequence::PortableText);

    // The keys it presses are heard by KDE too, so one could set off the next for ever.
    auto presses = [](const ShortcutRemap &one, const QKeySequence &keys) {
        return one.kind == ShortcutRemap::Press && QKeySequence(one.to, QKeySequence::PortableText) == keys;
    };
    bool chained = presses(remap, remap.from);
    for (const auto &other : m_app.remaps.shortcuts())
        chained |= other.from != remap.from && (presses(remap, other.from) || presses(other, remap.from));
    if (chained) {
        say(tr("One remapped shortcut cannot press another."));
        return;
    }
    const auto holder = m_app.usedBy(remap.from);
    if (holder.own) {
        say(tr("%1 is already “%2” in Mouse Companion.").arg(words(remap.from), holder.name));
        return;
    }
    if (!holder.name.isEmpty()
        && QMessageBox::question(this, windowTitle(), tr("%1 is used for “%2” now. Take it over?").arg(words(remap.from), holder.name))
            != QMessageBox::Yes)
        return;
    m_app.remaps.setShortcut(remap);
    m_from = m_to = {};
    m_toText->clear();
    say({});
    showLists();
    showButtons();
}
