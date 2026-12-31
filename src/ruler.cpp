#include "ruler.h"

#include <KSystemClipboard>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QScreen>

static QList<QPointer<Ruler>> open_;

void Ruler::open()
{
    closeAll();
    for (auto *screen : QGuiApplication::screens())
        open_ << new Ruler(screen);
}

void Ruler::closeAll()
{
    for (const auto &ruler : std::exchange(open_, {})) {
        if (ruler)
            ruler->close();
    }
}

Ruler::Ruler(QScreen *screen)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_TranslucentBackground);
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    setWindowTitle(tr("Ruler"));
    setCursor(Qt::CrossCursor);
    setMouseTracking(true);
    setScreen(screen);
    setGeometry(screen->geometry());
    showFullScreen();
    connect(screen, &QObject::destroyed, this, &QWidget::close);
}

QString Ruler::size() const
{
    // What a screenshot of it would measure, whatever scale the screen is set to.
    return QStringLiteral("%1 × %2")
        .arg(qRound(m_box.width() * devicePixelRatioF()))
        .arg(qRound(m_box.height() * devicePixelRatioF()));
}

void Ruler::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(0, 0, 0, 40));
    const QColor line(255, 64, 64);
    if (m_box.isNull()) {
        painter.setPen(line);
        if (m_pointer.x() >= 0) {
            painter.drawLine(m_pointer.x(), 0, m_pointer.x(), height());
            painter.drawLine(0, m_pointer.y(), width(), m_pointer.y());
        }
    } else {
        // Clear inside, with the line just outside, so the edge you measure to shows.
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.fillRect(m_box, QColor(0, 0, 0, 1));
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
        painter.setPen(line);
        painter.drawRect(m_box.adjusted(-1, -1, 0, 0));
    }

    const auto text = m_box.isNull() ? tr("Drag to measure. Esc closes.") : tr("%1    Enter copies").arg(size());
    auto font = painter.font();
    font.setPointSizeF(font.pointSizeF() * 1.2);
    font.setBold(true);
    painter.setFont(font);
    auto label = painter.fontMetrics().boundingRect(text).adjusted(-10, -6, 10, 6);
    const auto anchor = m_box.isNull() ? m_pointer : m_box.bottomRight();
    if (anchor.x() < 0)
        return; // the pointer is on another screen
    label.moveTopLeft(anchor + QPoint(12, 12));
    if (label.right() > width())
        label.moveRight(anchor.x() - 12);
    if (label.bottom() > height())
        label.moveBottom(anchor.y() - 12);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(20, 20, 20, 230));
    painter.drawRoundedRect(label, 6, 6);
    painter.setPen(Qt::white);
    painter.drawText(label, Qt::AlignCenter, text);
}

void Ruler::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        closeAll();
        return;
    }
    activateWindow();
    m_start = event->position().toPoint();
    m_box = {};
    update();
}

void Ruler::mouseMoveEvent(QMouseEvent *event)
{
    m_pointer = event->position().toPoint();
    if (event->buttons() & Qt::LeftButton) {
        const auto to = m_pointer - m_start;
        m_box = QRect(std::min(m_start.x(), m_pointer.x()), std::min(m_start.y(), m_pointer.y()),
                      std::abs(to.x()), std::abs(to.y()));
    }
    update();
}

void Ruler::leaveEvent(QEvent *)
{
    m_pointer = {-1, -1};
    update();
}

void Ruler::keyPressEvent(QKeyEvent *event)
{
    const bool copy = event->matches(QKeySequence::Copy) || event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter;
    if (copy && !m_box.isNull()) {
        auto *mime = new QMimeData;
        mime->setText(size());
        KSystemClipboard::instance()->setMimeData(mime, QClipboard::Clipboard);
    }
    if (copy || event->key() == Qt::Key_Escape)
        closeAll();
}
