#pragma once
#include "app.h"

#include <QDialog>

class KKeySequenceRecorder;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

// Where keys and shortcuts are remapped.
class KeysDialog : public QDialog
{
    Q_OBJECT
public:
    explicit KeysDialog(App &app);

protected:
    bool eventFilter(QObject *object, QEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    enum Listening { Nothing, ForKey, ForShortcut, ForTarget };
    void listen(Listening what);
    void showButtons();
    void showLists();
    void addKey();
    void addShortcut();
    void say(const QString &problem);

    App &m_app;
    KKeySequenceRecorder *m_recorder = nullptr;
    Listening m_listening = Nothing;

    KeyRemap m_key;
    QPushButton *m_keyButton;
    QComboBox *m_keyTo;
    QPushButton *m_keyAdd;

    QKeySequence m_from, m_to;
    QPushButton *m_fromButton;
    QComboBox *m_kind;
    QPushButton *m_toButton;
    QLineEdit *m_toText;
    QPushButton *m_shortcutAdd;

    QWidget *m_lists[2]{};
    QVBoxLayout *m_places[2];
    QLabel *m_note;
};
