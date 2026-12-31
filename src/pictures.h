#pragma once
#include <QColor>
#include <QString>
#include <QStringList>

// A color the ways people paste it: #1e90ff, rgb(30, 144, 255), hsl(210, 100%, 56%).
QStringList colorTexts(const QColor &color);

// Saves a copy next to the original, no more than `longest` pixels on its longest
// side. Never makes a picture bigger and never touches the original. Gives the new
// file's name, or an empty string and the reason in `why`.
QString resizeCopy(const QString &file, int longest, QString *why = nullptr);
