#pragma once
#include <QDialog>
#include <QStringList>

class QButtonGroup;
class QLabel;
class QProgressBar;
class QPushButton;
class QSpinBox;

// Asks how big, then makes smaller copies of some pictures.
class ResizeDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ResizeDialog(const QStringList &files);

private:
    void next();
    int longest() const;

    QStringList m_files;
    QStringList m_problems;
    int m_done = 0;
    QButtonGroup *m_sizes;
    QSpinBox *m_own;
    QLabel *m_status;
    QProgressBar *m_progress;
    QPushButton *m_start;
};
