#include "resizedialog.h"

#include "pictures.h"

#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

ResizeDialog::ResizeDialog(const QStringList &files)
    : m_files(files)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Resize pictures"));
    setMinimumWidth(380); // room for the title
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(files.size() == 1 ? tr("Make a smaller copy of %1").arg(QFileInfo(files[0]).fileName())
                                                   : tr("Make smaller copies of %1 pictures").arg(files.size())));

    m_sizes = new QButtonGroup(this);
    const struct { QString text; int pixels; } sizes[] = {
        {tr("Small, for email (800)"), 800},
        {tr("Medium (1280)"), 1280},
        {tr("Large, fills a normal screen (1920)"), 1920},
        {tr("Own size"), 0},
    };
    const int last = QSettings().value("resize/longest", 1280).toInt();
    for (const auto &size : sizes) {
        auto *button = new QRadioButton(size.text);
        m_sizes->addButton(button, size.pixels);
        layout->addWidget(button);
    }
    m_own = new QSpinBox;
    m_own->setRange(16, 20000);
    m_own->setSuffix(tr(" pixels on the longest side"));
    m_own->setValue(last);
    layout->addWidget(m_own);
    auto *chosen = m_sizes->button(last);
    (chosen ? chosen : m_sizes->button(0))->setChecked(true);
    m_own->setEnabled(m_sizes->checkedId() == 0);
    connect(m_sizes, &QButtonGroup::idToggled, this, [this] { m_own->setEnabled(m_sizes->checkedId() == 0); });

    m_status = new QLabel(tr("The originals are not changed."));
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_progress = new QProgressBar;
    m_progress->setRange(0, files.size());
    m_progress->hide();
    layout->addWidget(m_status);
    layout->addWidget(m_progress);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    m_start = buttons->addButton(tr("Resize"), QDialogButtonBox::ActionRole);
    m_start->setDefault(true);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_start, &QPushButton::clicked, this, [this] {
        QSettings().setValue("resize/longest", longest());
        m_start->setEnabled(false);
        for (auto *button : m_sizes->buttons())
            button->setEnabled(false);
        m_own->setEnabled(false);
        m_progress->show();
        next();
    });
}

int ResizeDialog::longest() const
{
    return m_sizes->checkedId() > 0 ? m_sizes->checkedId() : m_own->value();
}

// One picture per turn of the event loop, so Close works in between.
void ResizeDialog::next()
{
    if (m_done < m_files.size()) {
        QString why;
        if (resizeCopy(m_files[m_done], longest(), &why).isEmpty())
            m_problems << QFileInfo(m_files[m_done]).fileName() + ": " + why;
        m_progress->setValue(++m_done);
        QTimer::singleShot(0, this, &ResizeDialog::next);
        return;
    }
    m_progress->hide();
    const auto made = m_files.size() - m_problems.size();
    auto text = made == 1 ? tr("Saved 1 copy next to the original.")
                          : tr("Saved %1 copies next to the originals.").arg(made);
    if (!m_problems.isEmpty())
        text += "\n\n" + tr("Could not do:") + '\n' + m_problems.mid(0, 8).join('\n');
    m_status->setText(text);
    adjustSize();
}
