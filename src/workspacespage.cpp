#include "workspacespage.h"

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

WorkspacesPage::WorkspacesPage(App &app)
    : m_app(app)
{
    auto *help = new QLabel(tr("Saves which apps are open on this desktop and where, to open them again later. "
                               "Apps start fresh, without the files that were open."));
    help->setWordWrap(true);
    m_name = new QLineEdit;
    m_save = new QPushButton;
    auto *top = new QHBoxLayout;
    top->addWidget(m_name, 1);
    top->addWidget(m_save);

    auto *inside = new QWidget;
    m_layout = new QVBoxLayout(inside);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->addStretch();
    auto *scroll = new QScrollArea;
    scroll->setWidget(inside);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    inside->setAutoFillBackground(false);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(help);
    layout->addLayout(top);
    layout->addWidget(scroll, 1);

    auto showSave = [this] {
        const bool known = m_app.workspaces.names().contains(m_name->text().trimmed());
        m_save->setText(known ? tr("Replace") : tr("Save windows"));
    };
    connect(m_name, &QLineEdit::textChanged, this, showSave);
    connect(m_name, &QLineEdit::returnPressed, m_save, &QPushButton::click);
    connect(m_save, &QPushButton::clicked, this, [this] {
        const auto name = m_name->text().trimmed();
        m_app.workspaces.capture(name.isEmpty() ? m_app.workspaces.freeName() : name);
        m_name->clear();
    });
    connect(&app.workspaces, &Workspaces::changed, this, &WorkspacesPage::refresh);
    showSave();
}

void WorkspacesPage::opened()
{
    refresh();
    m_name->setFocus();
}

void WorkspacesPage::refresh()
{
    m_name->setPlaceholderText(tr("Name, such as %1").arg(m_app.workspaces.freeName()));
    if (m_cards) { // maybe from a click on one of them, so not at once
        m_cards->hide();
        m_cards->deleteLater();
    }
    m_cards = new QWidget;
    auto *cards = new QVBoxLayout(m_cards);
    cards->setContentsMargins(0, 0, 0, 0);
    for (const auto &name : m_app.workspaces.names())
        cards->addWidget(cardFor(name));
    m_layout->insertWidget(0, m_cards);
}

QWidget *WorkspacesPage::cardFor(const QString &name)
{
    auto *card = new QFrame;
    card->setFrameShape(QFrame::StyledPanel);
    auto *words = new QLabel(QStringLiteral("<b>%1</b><br>%2")
                                 .arg(name.toHtmlEscaped(), m_app.workspaces.apps(name).toHtmlEscaped()));
    words->setWordWrap(true);
    auto *open = new QPushButton(tr("Open"));
    open->setAccessibleName(tr("Open %1").arg(name));
    connect(open, &QPushButton::clicked, this, [this, name] { m_app.OpenWorkspace(name); });
    auto small = [&](const QString &icon, const QString &text, auto run) {
        auto *button = new QToolButton;
        button->setIcon(QIcon::fromTheme(icon));
        button->setToolTip(text);
        button->setAccessibleName(text + ": " + name);
        button->setAutoRaise(true);
        connect(button, &QToolButton::clicked, this, run);
        return button;
    };
    auto *row = new QHBoxLayout(card);
    row->addWidget(words, 1);
    row->addWidget(small("view-refresh", tr("Replace with the windows open now"), [this, name] { m_app.workspaces.capture(name); }));
    row->addWidget(small("edit-delete", tr("Delete"), [this, name] { m_app.workspaces.remove(name); }));
    row->addWidget(open);
    return card;
}
