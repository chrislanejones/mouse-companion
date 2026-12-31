#include "pictures.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QSaveFile>

QStringList colorTexts(const QColor &color)
{
    const int hue = qRound(std::max(0.0f, color.hslHueF()) * 360) % 360; // Qt says -1 for a gray
    return {color.name(),
            QStringLiteral("rgb(%1, %2, %3)").arg(color.red()).arg(color.green()).arg(color.blue()),
            QStringLiteral("hsl(%1, %2%, %3%)")
                .arg(hue)
                .arg(qRound(color.hslSaturationF() * 100))
                .arg(qRound(color.lightnessF() * 100))};
}

QString resizeCopy(const QString &file, int longest, QString *why)
{
    auto fail = [&](const QString &reason) {
        if (why)
            *why = reason;
        return QString();
    };
    QImageReader reader(file);
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(true); // a phone photo's "this way up" is lost in the copy, so turn it now
    auto format = reader.format(); // empty once the picture has been read
    auto image = reader.read();
    if (image.isNull())
        return fail(reader.errorString());
    if (std::max(image.width(), image.height()) > longest)
        image = image.scaled(longest, longest, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    const QFileInfo from(file);
    auto ending = from.suffix();
    if (!QImageWriter::supportedImageFormats().contains(format)) {
        format = image.hasAlphaChannel() ? "png" : "jpg";
        ending = format;
    }
    const auto base = QStringLiteral("%1/%2-%3").arg(from.path(), from.completeBaseName()).arg(longest);
    auto name = base + '.' + ending;
    for (int i = 2; QFileInfo::exists(name); ++i)
        name = QStringLiteral("%1-%2.%3").arg(base).arg(i).arg(ending);

    QSaveFile to(name);
    if (!to.open(QIODevice::WriteOnly))
        return fail(to.errorString());
    QImageWriter writer(&to, format);
    if (format != "png") // where this number means effort, not quality
        writer.setQuality(90);
    if (!writer.write(image))
        return fail(writer.errorString());
    if (!to.commit())
        return fail(to.errorString());
    return name;
}
