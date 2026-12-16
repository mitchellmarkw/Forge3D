// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/MegaFigure.h"

#include <QDialog>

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
    QDoubleSpinBox* m_ball = nullptr;
    QDoubleSpinBox* m_socket = nullptr;
    QDoubleSpinBox* m_mouth = nullptr;
    QDoubleSpinBox* m_waistPeg = nullptr;
    QDoubleSpinBox* m_waistRib = nullptr;
    QDoubleSpinBox* m_waistHole = nullptr;
    QDoubleSpinBox* m_pin = nullptr;
    QDoubleSpinBox* m_pinRib = nullptr;
    QDoubleSpinBox* m_pinHole = nullptr;
    QDoubleSpinBox* m_grip = nullptr;
    QDoubleSpinBox* m_stud = nullptr;
    QDoubleSpinBox* m_fit = nullptr;
};

}  // namespace forge::app
