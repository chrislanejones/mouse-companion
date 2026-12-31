#include "accentspage.h"

static QFont sized(int pixels)
{
    QFont font;
    font.setPixelSize(pixels);
    return font;
}

AccentsPage::AccentsPage(App &app, Popup &popup)
    : GridPage(app, popup,
               {.key = "accents",
                .hint = tr("Type a letter, such as e, then press Enter"),
                .groups = {{Recent, "🕘", tr("Recent")},
                           {0, "é", tr("Letters")},
                           {1, "“”", tr("Punctuation")},
                           {2, "€", tr("Money")},
                           {3, "±", tr("Math")},
                           {4, "→", tr("Arrows and shapes")},
                           {5, "Ω", tr("Greek")}},
                .buttonFont = sized(17),
                .font = sized(23),
                .all = allAccents(),
                .search = searchAccents,
                .canDraw = {}})
{
}
