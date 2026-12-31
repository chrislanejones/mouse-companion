#include "emojipage.h"

#include <QHBoxLayout>
#include <QMenu>
#include <QPushButton>
#include <QSettings>

static QFont emojiFont(int pixels)
{
    QFont font;
    font.setFamilies({"Noto Color Emoji", "Twemoji", font.family()});
    font.setPixelSize(pixels);
    return font;
}

// The list is often newer than the installed font, which would draw a blank box.
static bool canDraw(const Emoji &emoji)
{
    static const QFontMetrics metrics(emojiFont(27));
    return metrics.inFontUcs4(emoji.symbol.toUcs4().value(0));
}

EmojiPage::EmojiPage(App &app, Popup &popup)
    : GridPage(app, popup,
               {.key = "emoji",
                .hint = tr("Type a word, then press Enter"),
                .groups = {{Recent, "🕘", tr("Recent")},
                           {0, "😀", tr("Smileys")},
                           {1, "👋", tr("People")},
                           {3, "🐻", tr("Animals and nature")},
                           {4, "🍔", tr("Food")},
                           {6, "⚽", tr("Activities")},
                           {5, "🚗", tr("Travel")},
                           {7, "💡", tr("Objects")},
                           {8, "❤️", tr("Symbols")},
                           {9, "🏁", tr("Flags")}},
                .buttonFont = emojiFont(18),
                .font = emojiFont(27),
                .all = allEmoji(),
                .search = searchEmoji,
                .canDraw = canDraw})
{
    m_tone = new QPushButton;
    m_tone->setFont(emojiFont(18));
    m_tone->setToolTip(tr("Skin tone"));
    m_tone->setAccessibleName(tr("Skin tone"));
    m_tone->setFocusPolicy(Qt::NoFocus);
    auto *tones = new QMenu(m_tone);
    const QStringList hands{"✋", "✋🏻", "✋🏼", "✋🏽", "✋🏾", "✋🏿"};
    for (int tone = 0; tone < hands.size(); ++tone) {
        auto *action = tones->addAction(hands[tone], this, [this, tone] { setTone(tone); });
        action->setFont(emojiFont(20));
    }
    m_tone->setMenu(tones);
    m_tone->setText(hands[QSettings().value("emoji/tone", 0).toInt()]);
    m_bottom->addWidget(m_tone);
}

void EmojiPage::setTone(int tone)
{
    QSettings().setValue("emoji/tone", tone);
    m_tone->setText(m_tone->menu()->actions().at(tone)->text());
    refresh();
}
