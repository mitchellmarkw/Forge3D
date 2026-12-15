// SPDX-License-Identifier: GPL-3.0-or-later
#include "Slicer.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QMessageBox>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QtDebug>

#include <vector>

namespace forge::app::slicer {

namespace {

QString tr(const char* text) { return QCoreApplication::translate("Slicer", text); }

// (The same place Forge3D keeps its preferences.)
QSettings preferences()
{
    return QSettings(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("Forge3D"),
                     QStringLiteral("Forge3D"));
}

struct SlicerChoice {
    QString label;
    QString path;  // empty: the default app for .3mf files
};

// Slicers installed in their usual places on Windows.
std::vector<SlicerChoice> findSlicers()
{
    std::vector<SlicerChoice> found;
    const QStringList roots{qEnvironmentVariable("ProgramFiles", QStringLiteral("C:/Program Files")),
                            qEnvironmentVariable("ProgramFiles(x86)"),
                            QDir(qEnvironmentVariable("LOCALAPPDATA")).filePath(QStringLiteral("Programs"))};
    struct Known {
        const char* name;
        const char* folderPattern;  // a folder under Program Files (may contain *)
        const char* exe;
    };
    const Known known[] = {
        {"PrusaSlicer", "Prusa3D/PrusaSlicer", "prusa-slicer.exe"},
        {"Bambu Studio", "Bambu Studio", "bambu-studio.exe"},
        {"OrcaSlicer", "OrcaSlicer", "orca-slicer.exe"},
        {"UltiMaker Cura", "UltiMaker Cura*", "UltiMaker-Cura.exe"},
        {"Ultimaker Cura", "Ultimaker Cura*", "Ultimaker-Cura.exe"},
        {"Creality Print", "Creality Print*", "CrealityPrint.exe"},
        {"SuperSlicer", "SuperSlicer", "superslicer.exe"},
    };
    for (const QString& root : roots) {
        if (root.isEmpty() || !QDir(root).exists())
            continue;
        for (const Known& k : known) {
            const QString pattern = QString::fromLatin1(k.folderPattern);
            const int slash = pattern.lastIndexOf(QLatin1Char('/'));
            const QDir parent(QDir(root).filePath(slash < 0 ? QString() : pattern.left(slash)));
            const QString leaf = slash < 0 ? pattern : pattern.mid(slash + 1);
            for (const QString& folder : parent.entryList({leaf}, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
                const QString exe = QDir(parent.filePath(folder)).filePath(QString::fromLatin1(k.exe));
                if (QFileInfo::exists(exe))
                    found.push_back({QString::fromLatin1(k.name) + QStringLiteral(" (") + folder + QLatin1Char(')'),
                                     QDir::cleanPath(exe)});
            }
        }
    }
    return found;
}

}  // namespace

QString choose(QWidget* parent)
{
    std::vector<SlicerChoice> choices = findSlicers();
    choices.push_back({tr("The program Windows opens .3mf files with"), QString()});
    const QString browse = tr("Browse for a slicer program...");
    QStringList labels;
    for (const auto& c : choices)
        labels << c.label;
    labels << browse;

    QSettings settings = preferences();
    const QString current = settings.value(QStringLiteral("slicer/path")).toString();
    int start = 0;
    for (int i = 0; i < static_cast<int>(choices.size()); ++i)
        if (choices[static_cast<std::size_t>(i)].path == current && settings.contains(QStringLiteral("slicer/path")))
            start = i;
    bool ok = false;
    const QString picked = QInputDialog::getItem(parent, tr("Choose Slicer"),
                                                 tr("Send to Slicer opens your shapes in:"), labels, start, false, &ok);
    if (!ok)
        return {};
    QString path;
    if (picked == browse) {
        path = QFileDialog::getOpenFileName(parent, tr("Choose your slicer program"),
                                            qEnvironmentVariable("ProgramFiles", QStringLiteral("C:/Program Files")),
                                            tr("Programs (*.exe);;All files (*)"));
        if (path.isEmpty())
            return {};
    } else {
        path = choices[static_cast<std::size_t>(labels.indexOf(picked))].path;
    }
    settings.setValue(QStringLiteral("slicer/path"), path);
    qInfo().noquote() << "Slicer:" << (path.isEmpty() ? QStringLiteral("default app for .3mf") : path);
    return path.isEmpty() ? picked : QDir::toNativeSeparators(path);
}

bool ready(QWidget* parent)
{
    const QSettings settings = preferences();
    if (!settings.contains(QStringLiteral("slicer/path")))
        return !choose(parent).isEmpty();
    const QString path = settings.value(QStringLiteral("slicer/path")).toString();
    if (path.isEmpty() || QFileInfo::exists(path))
        return true;
    QMessageBox::information(parent, QCoreApplication::applicationName(),
                             tr("The slicer chosen before can't be found:\n%1\nPlease choose it again.")
                                 .arg(QDir::toNativeSeparators(path)));
    return !choose(parent).isEmpty();
}

bool prusaFamily()
{
    const QString program =
        QFileInfo(preferences().value(QStringLiteral("slicer/path")).toString()).fileName().toLower();
    return program.startsWith(QLatin1String("prusa")) || program.startsWith(QLatin1String("superslicer"));
}

QString temporaryFile(const QString& name)
{
    const QString folder =
        QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)).filePath(QStringLiteral("Forge3D"));
    QDir().mkpath(folder);
    return QDir(folder).filePath(name + QStringLiteral(".3mf"));
}

bool open(QWidget* parent, const QString& path)
{
    const QString program = preferences().value(QStringLiteral("slicer/path")).toString();
    const bool started = program.isEmpty() ? QDesktopServices::openUrl(QUrl::fromLocalFile(path))
                                           : QProcess::startDetached(program, {QDir::toNativeSeparators(path)});
    qInfo().noquote() << "Send to slicer:" << path << (started ? "opened" : "FAILED to open");
    if (!started)
        QMessageBox::warning(parent, QCoreApplication::applicationName(),
                             tr("Could not start the slicer. The file is ready at:\n%1\n\nUse File > Choose Slicer to "
                                "pick another program.")
                                 .arg(QDir::toNativeSeparators(path)));
    return started;
}

}  // namespace forge::app::slicer
