// SPDX-License-Identifier: GPL-3.0-or-later

// A plain window for smoke tests: opens maximised (or, with --normal, as a
// 400x300 window) and fills its client area with a colour that does not
// occur in the Daytona theme, so a screenshot can tell whether the window is
// mapped and where. With --dialog it also opens a dialog owned by the
// window, as an application's Save As dialog is. --title NAME sets the
// window's title ("Smoke" by default), so tests can tell windows apart.
// With --drag, pressing the left button in the window starts a drag of the
// text "smoke"; with --drop FILE, text dropped on the window is written to
// FILE.

#include <QApplication>
#include <QDialog>
#include <QDrag>
#include <QDropEvent>
#include <QFile>
#include <QMimeData>
#include <QMouseEvent>
#include <QPalette>
#include <QTimer>
#include <QWidget>
#include <cstdio>

namespace {

class Window : public QWidget
{
public:
    bool dragSource = false;
    QString dropFile;

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (!dragSource || event->button() != Qt::LeftButton)
            return;
        auto *drag = new QDrag(this);
        auto *data = new QMimeData;
        data->setText(QStringLiteral("smoke"));
        drag->setMimeData(data);
        std::fprintf(stderr, "testwindow: drag started\n");
        const Qt::DropAction action = drag->exec(Qt::CopyAction);
        std::fprintf(stderr, "testwindow: drag ended, action %d\n", int(action));
    }

    void dragEnterEvent(QDragEnterEvent *event) override
    {
        std::fprintf(stderr, "testwindow: drag entered %s\n", qPrintable(windowTitle()));
        if (!dropFile.isEmpty() && event->mimeData()->hasText())
            event->acceptProposedAction();
    }

    void dropEvent(QDropEvent *event) override
    {
        QFile file(dropFile);
        if (file.open(QIODevice::WriteOnly))
            file.write(event->mimeData()->text().toUtf8());
        event->acceptProposedAction();
    }
};

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    Window window;
    const QStringList arguments = app.arguments();
    const qsizetype title = arguments.indexOf(QStringLiteral("--title"));
    window.setWindowTitle(title > 0 && title + 1 < arguments.size() ? arguments.at(title + 1)
                                                                    : QStringLiteral("Smoke"));
    window.dragSource = arguments.contains(QStringLiteral("--drag"));
    const qsizetype drop = arguments.indexOf(QStringLiteral("--drop"));
    if (drop > 0 && drop + 1 < arguments.size()) {
        window.dropFile = arguments.at(drop + 1);
        window.setAcceptDrops(true);
    }
    QPalette palette = window.palette();
    palette.setColor(QPalette::Window, QColor(0xff, 0x00, 0xff));
    window.setPalette(palette);
    window.setAutoFillBackground(true);
    if (arguments.contains(QStringLiteral("--normal"))) {
        window.resize(400, 300);
        window.show();
    } else {
        window.showMaximized();
    }

    QDialog dialog(&window);
    if (arguments.contains(QStringLiteral("--dialog"))) {
        dialog.setWindowTitle(QStringLiteral("Smoke Dialog"));
        dialog.resize(200, 100);
        // Open it once the window is up, as an application opens Save As.
        QTimer::singleShot(1000, &dialog, &QDialog::show);
    }

    return app.exec();
}
