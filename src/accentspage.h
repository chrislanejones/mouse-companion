#pragma once
#include "gridpage.h"

// Letters and symbols a US keyboard has no key for, like PowerToys' Quick Accent.
class AccentsPage : public GridPage
{
    Q_OBJECT
public:
    AccentsPage(App &app, Popup &popup);
};
