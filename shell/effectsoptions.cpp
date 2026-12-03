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
    const QByteArray wanted = labwcRcWithInput(labwcRcXml(rc, dragFullWindows), input);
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
