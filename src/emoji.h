#pragma once
#include <QList>
#include <QString>
#include <QStringList>

// An emoji, an accented letter or another symbol.
struct Emoji {
    QString symbol;
    int group = 0;
    QString name;
    QStringList words; // lower case, for searching
    // The five skin tones from light to dark, or for an accent the plain letters
    // you type to find it. Often empty.
    QStringList variants;

    QString toned(int tone) const { return tone > 0 && variants.size() == 5 ? variants[tone - 1] : symbol; }
};

const QList<Emoji> &allEmoji();
// Best match first. Every typed word has to match the start of one of the emoji's words.
QList<const Emoji *> searchEmoji(const QString &query);

const QList<Emoji> &allAccents();
// One letter gives its accents, capitals for a capital. Anything longer searches the names.
QList<const Emoji *> searchAccents(const QString &query);
