#pragma once
#include "emoji.h"
#include "popup.h"

#include <QFont>

class GridModel;
class QButtonGroup;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QListView;
class QModelIndex;

// A search box over a grid of symbols, where Enter or a click pastes one.
class GridPage : public Page
{
    Q_OBJECT
public:
    static constexpr int Recent = -1;
    struct Group {
        int id;
        QString icon;
        QString name;
    };
    struct Content {
        QString key; // where its settings are kept
        QString hint;
        QList<Group> groups;
        QFont buttonFont;
        QFont font;
        const QList<Emoji> &all;
        std::function<QList<const Emoji *>(const QString &)> search;
        std::function<bool(const Emoji &)> canDraw; // when the font may lack some
    };

    GridPage(App &app, Popup &popup, const Content &content);
    void opened() override;

protected:
    bool eventFilter(QObject *object, QEvent *event) override;
    void refresh();

    QHBoxLayout *m_bottom;

private:
    void pick(const QModelIndex &index);

    App &m_app;
    Popup &m_popup;
    Content m_content;
    QLineEdit *m_search;
    QButtonGroup *m_groups;
    QListView *m_grid;
    QLabel *m_name;
    GridModel *m_model;
};
