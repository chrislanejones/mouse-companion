#include "toolspage.h"

#include "pictures.h"

#include <QFileDialog>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

static QLabel *note(const QString &text)
{
    auto *label = new QLabel(text);
    label->setWordWrap(true);
    return label;
}

ToolsPage::ToolsPage(App &app)
    : m_app(app)
{
    auto *all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    auto button = [&](const QString &icon, const QString &text, auto run) {
        auto *made = new QPushButton(QIcon::fromTheme(icon), text);
        connect(made, &QPushButton::clicked, this, run);
        return made;
    };

    all->addWidget(heading(tr("Screen")));
    auto *screen = new QGridLayout;
    screen->addWidget(button("camera-photo", tr("Screenshot"), [this] { m_app.spectacle({"--region"}); }), 0, 0);
    screen->addWidget(button("media-record", tr("Record video"), [this] { m_app.spectacle({"--record", "region"}); }), 0, 1);
    screen->addWidget(button("color-picker", tr("Pick a color"), [this] { m_app.PickColor(); }), 1, 0);
    screen->addWidget(button("measure", tr("Measure"), [this] { m_app.Measure(); }), 1, 1);
    all->addLayout(screen);

    m_colorRow = new QWidget;
    auto *color = new QHBoxLayout(m_colorRow);
    color->setContentsMargins(0, 0, 0, 0);
    m_swatch = new QLabel;
    m_swatch->setFixedSize(28, 28);
    m_swatch->setFrameShape(QFrame::Box);
    color->addWidget(m_swatch);
    for (int i = 0; i < 3; ++i) {
        auto *copy = new QPushButton;
        copy->setFlat(true);
        copy->setToolTip(tr("Copy"));
        connect(copy, &QPushButton::clicked, this, [this, copy] {
            m_app.copyText(copy->text());
            m_app.notify(tr("Copied"), copy->text());
        });
        color->addWidget(copy);
        m_colorTexts << copy;
    }
    color->addStretch();
    all->addWidget(m_colorRow);

    all->addWidget(heading(tr("Windows")));
    all->addWidget(button("window-keep-above", tr("Keep my window on top"), [this] { m_app.KeepOnTop(); }));
    all->addWidget(note(tr("It stays above the others until you do this again.")));

    all->addWidget(heading(tr("Keyboard")));
    all->addWidget(button("input-keyboard", tr("Remap keys and shortcuts…"), [this] { m_app.RemapKeys(); }));

    all->addWidget(heading(tr("Pictures")));
    all->addWidget(button("transform-scale", tr("Resize pictures…"), [this] {
        const auto files = QFileDialog::getOpenFileNames(this, tr("Pictures to resize"), {},
                                                         tr("Pictures (*.png *.jpg *.jpeg *.webp *.bmp *.tif *.tiff)"));
        if (!files.isEmpty())
            m_app.ResizePictures(files);
    }));
    all->addWidget(note(tr("Or right-click some in Dolphin. It makes copies.")));

    all->addWidget(heading(tr("Already in KDE")));
    auto *known = new QGridLayout;
    known->setColumnStretch(0, 1);
    const QStringList rows[] = {
        {tr("Zoom the screen"), tr("Win and + or −")},
        {tr("Find the pointer"), tr("Shake the mouse")},
        {tr("Rename many files"), tr("Select in Dolphin, F2")},
    };
    for (const auto &row : rows) {
        const int at = known->rowCount();
        known->addWidget(new QLabel(row[0]), at, 0);
        known->addWidget(new QLabel(row[1]), at, 1, Qt::AlignRight);
    }
    all->addLayout(known);
    all->addStretch();
}

void ToolsPage::opened()
{
    const QColor color(QSettings().value("color/last").toString());
    m_colorRow->setVisible(color.isValid());
    if (!color.isValid())
        return;
    QPixmap fill(m_swatch->size());
    fill.fill(color);
    m_swatch->setPixmap(fill);
    const auto texts = colorTexts(color);
    for (int i = 0; i < m_colorTexts.size(); ++i)
        m_colorTexts[i]->setText(texts[i]);
}
