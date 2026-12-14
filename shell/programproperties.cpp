// SPDX-License-Identifier: GPL-3.0-or-later

#include "programproperties.h"

#include "applicationindex.h"

#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMimeDatabase>
#include <QPushButton>
#include <QSettings>
#include <QTabWidget>
#include <QVBoxLayout>

namespace Daytona {

namespace {

    constexpr int IconSize = 32;

    // A Type=Link entry's URL. QSettings splits values at commas; join them
    // back.
    QString linkUrl(const QString &path)
    {
        QSettings file(path, QSettings::IniFormat);
        return file.value(QStringLiteral("Desktop Entry/URL"))
            .toStringList()
            .join(QLatin1Char(','));
    }

} // namespace

ProgramPropertiesDialog::Info ProgramPropertiesDialog::fromEntry(
    const DesktopEntry &entry, const QIcon &icon)
{
    Info info;
    info.icon = icon;
    info.name = entry.name;
    info.comment = entry.comment;
    info.location = entry.filePath;
    if (entry.type == QLatin1String("Link")) {
        info.type = tr("Internet Shortcut");
        info.target = linkUrl(entry.filePath);
    } else {
        info.type = tr("Program");
        info.target = entry.exec;
    }
    return info;
}

ProgramPropertiesDialog::Info ProgramPropertiesDialog::fromFile(
    const QString &path, const QIcon &icon)
{
    const QFileInfo file(path);
    if (file.suffix() == QLatin1String("desktop")) {
        const std::optional<DesktopEntry> entry
            = DesktopEntry::parse(path, file.fileName(), messagesLocale());
        if (entry) {
            Info info = fromEntry(*entry, icon);
            if (info.name.isEmpty())
                info.name = file.completeBaseName();
            return info;
        }
    }
    static const QMimeDatabase mimeDatabase;
    Info info;
    info.icon = icon;
    info.name = file.fileName();
    info.type = mimeDatabase.mimeTypeForFile(file).comment();
    info.target = path;
    info.location = path;
    return info;
}

ProgramPropertiesDialog::ProgramPropertiesDialog(const Info &info, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("%1 Properties").arg(info.name));
    setWindowIcon(info.icon);

    auto *page = new QWidget;
    auto *grid = new QGridLayout(page);
    grid->setContentsMargins(12, 12, 12, 12);
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(8);
    grid->setColumnStretch(1, 1);

    auto *icon = new QLabel(page);
    icon->setPixmap(info.icon.pixmap(IconSize, IconSize));
    grid->addWidget(icon, 0, 0);
    auto *name = new QLabel(info.name, page);
    name->setObjectName(QStringLiteral("name"));
    name->setTextInteractionFlags(Qt::TextSelectableByMouse);
    grid->addWidget(name, 0, 1);

    auto *line = new QFrame(page);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    grid->addWidget(line, 1, 0, 1, 2);

    int row = 2;
    const auto addRow = [grid, page, &row](const QString &heading, const QString &text) {
        grid->addWidget(new QLabel(heading, page), row, 0, Qt::AlignTop);
        auto *value = new QLabel(text, page);
        value->setTextFormat(Qt::PlainText);
        value->setWordWrap(true);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        grid->addWidget(value, row, 1);
        ++row;
        return value;
    };
    addRow(tr("Type:"), info.type);
    if (!info.comment.isEmpty())
        addRow(tr("Description:"), info.comment);
    m_target = addRow(tr("Target:"), info.target);
    m_location = addRow(tr("Location:"), info.location);
    grid->setRowStretch(row, 1);

    auto *tabs = new QTabWidget(this);
    tabs->addTab(page, tr("General"));

    auto *ok = new QPushButton(tr("OK"), this);
    ok->setDefault(true);
    auto *cancel = new QPushButton(tr("Cancel"), this);
    for (QPushButton *b : { ok, cancel })
        b->setMinimumSize(75, 23);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    auto *buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(ok);
    buttons->addWidget(cancel);

    auto *main = new QVBoxLayout(this);
    main->setContentsMargins(6, 6, 6, 6);
    main->addWidget(tabs);
    main->addLayout(buttons);
    setMinimumWidth(360);
}

ProgramPropertiesDialog *ProgramPropertiesDialog::open(const Info &info)
{
    auto *dialog = new ProgramPropertiesDialog(info);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
    return dialog;
}

QString ProgramPropertiesDialog::targetText() const
{
    return m_target->text();
}

QString ProgramPropertiesDialog::locationText() const
{
    return m_location->text();
}

} // namespace Daytona
