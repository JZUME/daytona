// SPDX-License-Identifier: GPL-3.0-or-later

#include "effectsoptions.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

namespace Daytona {

namespace {

    const QByteArray BlockStart = "  <!-- Display Properties, Effects: begin -->\n";
    const QByteArray BlockEnd = "  <!-- Display Properties, Effects: end -->\n";
    const QByteArray ConfigEnd = "</labwc_config>";
    const QByteArray FontsStart = "  <!-- Display Properties, Appearance fonts: begin -->\n";
    const QByteArray FontsEnd = "  <!-- Display Properties, Appearance fonts: end -->\n";

    QByteArray xmlEscaped(const QString &text)
    {
        return text.toHtmlEscaped().toUtf8();
    }

    QByteArray fontXml(const char *place, const ItemFont &font)
    {
        return QByteArray("    <font place=\"") + place + "\">\n      <name>"
            + xmlEscaped(font.family) + "</name>\n      <size>" + QByteArray::number(font.pointSize)
            + "</size>\n      <slant>" + (font.italic ? "italic" : "normal")
            + "</slant>\n      <weight>" + (font.bold ? "bold" : "normal")
            + "</weight>\n    </font>\n";
    }

    bool writeFile(const QString &path, const QByteArray &data, QString *error)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        // QSaveFile writes through a link, into the installed file; replace
        // the link itself instead.
        if (QFileInfo(path).isSymLink() && !QFile::remove(path)) {
            if (error)
                *error = QStringLiteral("Cannot replace %1").arg(path);
            return false;
        }
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(data) < 0 || !file.commit()) {
            if (error)
                *error = file.errorString();
            return false;
        }
        return true;
    }

} // namespace

QByteArray labwcRcXml(const QByteArray &rc, bool dragFullWindows)
{
    QByteArray result = rc;
    const qsizetype start = result.indexOf(BlockStart);
    const qsizetype end = start < 0 ? -1 : result.indexOf(BlockEnd, start);
    if (end >= 0)
        result.remove(start, end + BlockEnd.size() - start);
    if (dragFullWindows)
        return result;
    const qsizetype close = result.lastIndexOf(ConfigEnd);
    if (close < 0)
        return result;
    result.insert(close,
        BlockStart + "  <resize>\n    <drawContents>no</drawContents>\n  </resize>\n" + BlockEnd);
    return result;
}

QByteArray labwcRcWithFonts(const QByteArray &rc, const SchemeFonts &fonts)
{
    QByteArray result = rc;
    const qsizetype start = result.indexOf(FontsStart);
    const qsizetype end = start < 0 ? -1 : result.indexOf(FontsEnd, start);
    if (end >= 0)
        result.remove(start, end + FontsEnd.size() - start);
    QByteArray theme;
    if (fonts.contains(QStringLiteral("CaptionFont"))) {
        const ItemFont caption = fonts.value(QStringLiteral("CaptionFont"));
        theme += fontXml("ActiveWindow", caption) + fontXml("InactiveWindow", caption);
    }
    if (fonts.contains(QStringLiteral("MenuFont"))) {
        const ItemFont menu = fonts.value(QStringLiteral("MenuFont"));
        theme += fontXml("MenuItem", menu) + fontXml("MenuHeader", menu);
    }
    const qsizetype close = result.lastIndexOf(ConfigEnd);
    if (theme.isEmpty() || close < 0)
        return result;
    result.insert(close, FontsStart + "  <theme>\n" + theme + "  </theme>\n" + FontsEnd);
    return result;
}

bool writeLabwcRc(
    const QString &dir, bool dragFullWindows, const InputOptions &input, QString *error)
{
    if (dir.isEmpty()) {
        if (error)
            *error = QStringLiteral("not running in a Daytona session");
        return false;
    }
    const QString path = QDir(dir).filePath(QStringLiteral("rc.xml"));
    QFile current(path);
    if (!current.open(QIODevice::ReadOnly)) {
        if (error)
            *error = current.errorString();
        return false;
    }
    const QByteArray rc = current.readAll();
    current.close();
    const std::optional<ColourFile> scheme = readColourFile(colourFilePath());
    const QByteArray wanted
        = labwcRcWithFonts(labwcRcWithInput(labwcRcXml(rc, dragFullWindows), input),
            scheme ? scheme->fonts : SchemeFonts());
    if (wanted == rc)
        return true;
    return writeFile(path, wanted, error);
}

QString fontconfigFilePath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
        .filePath(QStringLiteral("daytona/fonts.conf"));
}

QByteArray fontconfigFile()
{
    // The system's configuration first (which reads the user's own too),
    // then antialiasing off for every font, after anything it set.
    return "<?xml version=\"1.0\"?>\n"
           "<!DOCTYPE fontconfig SYSTEM \"urn:fontconfig:fonts.dtd\">\n"
           "<!-- Written by Display Properties (Effects: Smooth edges of screen fonts off).\n"
           "     daytona-session sets FONTCONFIG_FILE to this file. -->\n"
           "<fontconfig>\n"
           "  <include ignore_missing=\"yes\">/etc/fonts/fonts.conf</include>\n"
           "  <match target=\"font\">\n"
           "    <edit name=\"antialias\" mode=\"assign\"><bool>false</bool></edit>\n"
           "  </match>\n"
           "</fontconfig>\n";
}

bool writeFontSmoothing(bool smooth, QString *error)
{
    const QString path = fontconfigFilePath();
    if (smooth) {
        if (!QFile::exists(path) || QFile::remove(path))
            return true;
        if (error)
            *error = QStringLiteral("Cannot remove %1").arg(path);
        return false;
    }
    return writeFile(path, fontconfigFile(), error);
}

} // namespace Daytona
