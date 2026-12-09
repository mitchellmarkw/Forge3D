// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/TerrainSpec.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QPushButton;
class QSlider;
class QSpinBox;

namespace forge::scenery {

// The terrain designer's panel (slice 113): the base (shape, size, edge), the ground's hills,
// and its craters, crags and paths (added by a click, or scattered).
class TerrainPanel : public QWidget {
    Q_OBJECT

public:
    explicit TerrainPanel(QWidget* parent = nullptr);
    void start(const TerrainSpec& spec, bool editing, bool base = false, bool tech = false);
    TerrainSpec spec() const { return m_spec; }
    void setSpec(const TerrainSpec& spec);  // from the view (a feature placed or moved)
    int selectedFeature() const { return m_selected; }
    void selectFeature(int index);
    void setPlacing(int kind);  // -1: not placing; else TerrainFeatureKind
    void setStatus(const QString& text, bool problem);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void changed();
    void placeRequested(int kind);
    void selectionChanged(int index);
    void applyRequested();
    void cancelRequested();
    void makeClipsRequested(int count);  // slice 144

private:
    TerrainSpec m_spec;
    int m_selected = -1;
    bool m_loading = false;

    QLabel* m_title = nullptr;
    QComboBox* m_base = nullptr;
    QDoubleSpinBox* m_width = nullptr;
    QDoubleSpinBox* m_depth = nullptr;
    QDoubleSpinBox* m_printWidth = nullptr;  // slice 146: the size as printed
    QDoubleSpinBox* m_printDepth = nullptr;
    QDoubleSpinBox* m_thickness = nullptr;
    QComboBox* m_edge = nullptr;
    QLabel* m_bevelLabel = nullptr;
    QDoubleSpinBox* m_bevel = nullptr;
    QDoubleSpinBox* m_hillHeight = nullptr;
    QDoubleSpinBox* m_hillSize = nullptr;
    QSlider* m_rough = nullptr;
    QSpinBox* m_roughBox = nullptr;
    QCheckBox* m_levelEdges = nullptr;
    // Slice 145.
    QComboBox* m_preset = nullptr;
    QCheckBox* m_magnetUnder = nullptr;
    QComboBox* m_texture = nullptr;
    QLabel* m_textureSizeLabel = nullptr;
    QDoubleSpinBox* m_textureSize = nullptr;
    QLabel* m_joinSpacingLabel = nullptr;
    // Tiles (slice 144).
    QComboBox* m_tileSize = nullptr;
    QComboBox* m_join = nullptr;
    QWidget* m_joinDetails = nullptr;
    QDoubleSpinBox* m_joinSpacing = nullptr;
    QLabel* m_magnetDiameterLabel = nullptr;
    QDoubleSpinBox* m_magnetDiameter = nullptr;
    QLabel* m_magnetDepthLabel = nullptr;
    QDoubleSpinBox* m_magnetDepth = nullptr;
    QWidget* m_clipRow = nullptr;
    QSpinBox* m_clipCount = nullptr;
    void showTileSize();
    QSpinBox* m_seed = nullptr;
    QPushButton* m_addCrater = nullptr;
    QPushButton* m_addCrag = nullptr;
    QPushButton* m_addPath = nullptr;
    QPushButton* m_addRiver = nullptr;  // slice 147
    QPushButton* m_addTrench = nullptr;
    QPushButton* m_addShellHole = nullptr;
    QCheckBox* m_resin = nullptr;
    QPushButton* m_addCrate = nullptr;  // slice 148
    QPushButton* m_addVent = nullptr;
    QPushButton* m_addHatch = nullptr;
    QPushButton* m_addConsole = nullptr;
    QPushButton* m_addPylon = nullptr;
    QPushButton* m_addPipe = nullptr;
    QPushButton* m_addMoat = nullptr;  // (slice 168)
    QPushButton* m_addWell = nullptr;
    QPushButton* m_addRoad = nullptr;  // (slice 169)
    QPushButton* m_addPad = nullptr;   // (slice 170)
    QWidget* m_featureSurfaceBox = nullptr;
    QLabel* m_featureSurfaceLabel = nullptr;
    QComboBox* m_featureSurface = nullptr;
    QCheckBox* m_featureEdged = nullptr;
    QLabel* m_featureAngleLabel = nullptr;
    QDoubleSpinBox* m_featureAngle = nullptr;
    QSpinBox* m_techParts = nullptr;
    QListWidget* m_features = nullptr;
    QWidget* m_featureDetails = nullptr;
    QLabel* m_featureSizeLabel = nullptr;
    QDoubleSpinBox* m_featureSize = nullptr;
    QLabel* m_featureDepthLabel = nullptr;
    QDoubleSpinBox* m_featureDepth = nullptr;
    QSpinBox* m_craters = nullptr;
    QSpinBox* m_crags = nullptr;
    QSpinBox* m_paths = nullptr;
    QSpinBox* m_shellHoles = nullptr;
    QDoubleSpinBox* m_smallest = nullptr;
    QLabel* m_size = nullptr;
    QLabel* m_status = nullptr;
    QPushButton* m_apply = nullptr;

    void load();
    void readFields();
    void showFields();
    void fillFeatures();
    void showFeature();
};

}  // namespace forge::scenery
