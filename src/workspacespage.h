#pragma once
#include "popup.h"

class QLineEdit;
class QPushButton;
class QVBoxLayout;

class WorkspacesPage : public Page
{
    Q_OBJECT
public:
    explicit WorkspacesPage(App &app);
    void opened() override;

private:
    QWidget *cardFor(const QString &name);
    void refresh();

    App &m_app;
    QLineEdit *m_name;
    QPushButton *m_save;
    QWidget *m_cards = nullptr;
    QVBoxLayout *m_layout;
};
