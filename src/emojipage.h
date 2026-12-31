#pragma once
#include "gridpage.h"

class QPushButton;

class EmojiPage : public GridPage
{
    Q_OBJECT
public:
    EmojiPage(App &app, Popup &popup);

private:
    void setTone(int tone);

    QPushButton *m_tone;
};
