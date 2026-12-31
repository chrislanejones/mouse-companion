#pragma once
#include <QWidget>

// A see-through sheet over one screen. Drag on it to measure in real pixels.
class Ruler : public QWidget
{
    Q_OBJECT
public:
    static void open(); // one on every screen

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    explicit Ruler(QScreen *screen);
    static void closeAll();
    QString size() const;

    QPoint m_pointer{-1, -1};
    QRect m_box;
    QPoint m_start;
};
