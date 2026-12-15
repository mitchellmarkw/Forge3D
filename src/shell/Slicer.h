// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

class QWidget;

// Opening a 3MF in the slicer the user chose (remembered for every Forge3D app).
namespace forge::app::slicer {

// Asks which slicer to use (the ones found in their usual places, Windows' own choice for
// .3mf files, or any program). What was picked, in words; empty if cancelled.
QString choose(QWidget* parent);
// Makes sure one has been chosen and is still there, asking if not. False if cancelled.
bool ready(QWidget* parent);
// Whether the chosen one is PrusaSlicer or SuperSlicer (not one of OrcaSlicer's relatives).
bool prusaFamily();
// A path in the temporary folder for a 3MF called `name`.
QString temporaryFile(const QString& name);
// Opens the 3MF in the chosen slicer; says so in a message if it can't.
bool open(QWidget* parent, const QString& path);

}  // namespace forge::app::slicer
