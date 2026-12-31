#pragma once
#include "popup.h"

class QLabel;
class QPushButton;

// Small helpers known from PowerToys that KDE has no button for.
class ToolsPage : public Page
{
    Q_OBJECT
public:
    explicit ToolsPage(App &app);
    void opened() override;

private:
    App &m_app;
    QWidget *m_colorRow;
    QLabel *m_swatch;
    QList<QPushButton *> m_colorTexts;
};
