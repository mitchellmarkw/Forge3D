// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/MegaFigure.h"

#include <QDialog>

#include <utility>
#include <vector>

class QComboBox;
class QDoubleSpinBox;
class QLabel;

namespace forge::app {

// Mega-Style Figure (slice 189): which build, how tall, and the joints' sizes (Mega Construx's by
// default) for a new blank figure of separate pieces.
class MegaFigureDialog : public QDialog {
    Q_OBJECT
public:
    explicit MegaFigureDialog(const megafig::Settings& start, QWidget* parent = nullptr);

    megafig::Settings settings() const;

private:
    void showBuild();
    void setDefaults();

    QComboBox* m_build = nullptr;
    QLabel* m_buildNote = nullptr;
    QDoubleSpinBox* m_height = nullptr;
    // The joints' spin boxes, each with its setting.
    std::vector<std::pair<QDoubleSpinBox*, double megafig::Settings::*>> m_joints;
};

}  // namespace forge::app
