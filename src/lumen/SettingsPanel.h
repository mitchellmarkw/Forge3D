// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/ColourPicture.h"

#include <QWidget>

#include <array>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;

namespace forge::lumen {

// Everything that can be set about the picture being made, remembered between runs.
class SettingsPanel : public QWidget {
    Q_OBJECT

public:
    explicit SettingsPanel(QWidget* parent = nullptr);

    colourpicture::Settings settings() const;
    colourpicture::Filaments filaments() const;
    // The shape picture's file name (empty: none chosen).
    void setShapeName(const QString& name);
    void setHeightText(const QString& text);

signals:
    void changed();
    void shapePictureWanted();

protected:
    // The wheel scrolls the panel, not the field that happens to be under it.
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void restore();
    void save() const;
    void reset();
    void touched();
    void enable();

    QDoubleSpinBox *m_width, *m_detail, *m_frame;
    QLabel* m_height;
    QSpinBox *m_brightness, *m_contrast, *m_saturation;
    QSlider* m_shape;
    QLabel* m_shapeText;
    QComboBox* m_shapeFrom;
    QPushButton* m_shapePicture;
    QDoubleSpinBox *m_shapeHeight, *m_smoothing;
    QDoubleSpinBox *m_layer, *m_first, *m_thinnest, *m_thickest;
    QSpinBox* m_colourLayers;
    std::array<QSpinBox*, 4> m_strength{};  // white, then the colours
    bool m_quiet = false;
};

}  // namespace forge::lumen
