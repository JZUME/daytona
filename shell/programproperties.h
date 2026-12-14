// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "desktopentry.h"

#include <QDialog>
#include <QIcon>

class QLabel;

namespace Daytona {

// The Properties of a program shortcut in the Start menu or on the Quick
// Launch toolbar, like NT's for a shortcut: its icon and name, then what it
// is, what it runs and where its file is. Nothing here can be changed; the
// files are the applications' own.
class ProgramPropertiesDialog : public QDialog
{
    Q_OBJECT

public:
    struct Info
    {
        QIcon icon;
        QString name;
        QString type; // "Program", "Internet Shortcut", or a file type
        QString comment;
        QString target; // the command line, or the URL a link opens
        QString location; // the shortcut's own file
    };

    // A .desktop file's details: Application entries run their Exec line,
    // Link entries open their URL.
    static Info fromEntry(const DesktopEntry &entry, const QIcon &icon);
    // Reads path (a .desktop file or any other file) for its details.
    static Info fromFile(const QString &path, const QIcon &icon);

    explicit ProgramPropertiesDialog(const Info &info, QWidget *parent = nullptr);

    // Opens a dialog that deletes itself when closed.
    static ProgramPropertiesDialog *open(const Info &info);

    QString targetText() const;
    QString locationText() const;

private:
    QLabel *m_target;
    QLabel *m_location;
};

} // namespace Daytona
