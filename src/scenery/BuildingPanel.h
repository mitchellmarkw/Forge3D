// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/BuildingSpec.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGroupBox;
class QLabel;
class QListWidget;
class QPushButton;

namespace forge::scenery {

// The building designer's panel (slice 111): the walls (material, sizes), their units
// (bricks, blocks, logs, planks; mortar), the roof, and the doors and windows (added by a
// click on a wall). Real-world sizes; the model's are shown.
class BuildingPanel : public QWidget {
    Q_OBJECT

public:
    explicit BuildingPanel(QWidget* parent = nullptr);
    // `editing`: changing a building already made (Update), or a new one (Add).
    void start(const BuildingSpec& spec, bool editing);
    BuildingSpec spec() const { return m_spec; }
    // From the view: the spec changed there (an opening placed or moved).
    void setSpec(const BuildingSpec& spec);
    int selectedOpening() const { return m_selected; }
    void selectOpening(int index);
    void setPlacing(int kind);  // -1: not placing; else OpeningKind, or kPlaceTower
    static constexpr int kPlaceTower = 100;  // past every OpeningKind
    int selectedTower() const { return m_tower; }
    void selectTower(int index);
    void setNotes(const QStringList& notes);
    // A drawn outline (slice 137): how it's drawn (kCorners, kCurves, kFreehand), whether it's
    // being drawn now, and the corner picked in the view (-1: none).
    enum DrawStyle { kCorners = 0, kCurves = 1, kFreehand = 2 };
    int drawStyle() const;
    void setDrawing(bool on);
    void setPickedCorner(int i);
    void setStatus(const QString& text, bool problem);

protected:
    // The wheel scrolls the panel, not a field it happens to pass over (unless that's being typed in).
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void changed();                    // the building's description changed (in the panel)
    void placeRequested(int kind);     // OpeningKind: the next click on a wall places one
    void selectionChanged(int index);  // the opening picked (-1: none)
    void towerSelectionChanged(int index);  // the tower picked (-1: none)
    void applyRequested();
    void drawRequested(bool on);    // Draw Outline pressed (or let go)
    void removeCornerRequested();   // Remove Corner pressed
    void drawStyleChanged();
    void cancelRequested();

private:
    BuildingSpec m_spec;
    int m_selected = -1;
    int m_tower = -1;
    bool m_loading = false;
    QCheckBox* m_battlements = nullptr;
    QComboBox* m_gallery = nullptr;  // slice 150
    QWidget* m_galleryRow = nullptr;
    QWidget* m_parapetFields = nullptr;
    QDoubleSpinBox* m_parapet = nullptr;
    QDoubleSpinBox* m_merlon = nullptr;
    QDoubleSpinBox* m_crenel = nullptr;
    QPushButton* m_addTower = nullptr;
    QWidget* m_drawFields = nullptr;  // slice 137
    QPushButton* m_draw = nullptr;
    QComboBox* m_drawStyle = nullptr;
    QLabel* m_drawHelp = nullptr;
    QPushButton* m_removeCorner = nullptr;
    QLabel* m_widthLabel = nullptr;
    QLabel* m_depthLabel = nullptr;
    QListWidget* m_towers = nullptr;
    QWidget* m_towerDetails = nullptr;
    QComboBox* m_towerShape = nullptr;
    QDoubleSpinBox* m_towerSize = nullptr;
    QDoubleSpinBox* m_towerHeight = nullptr;
    QComboBox* m_towerTop = nullptr;
    QComboBox* m_towerMaterial = nullptr;
    QCheckBox* m_towerHollow = nullptr;
    QCheckBox* m_towerPlayset = nullptr;
    QWidget* m_towerInside = nullptr;
    QComboBox* m_towerFloors = nullptr;
    QWidget* m_towerStairsRow = nullptr;
    QComboBox* m_towerStairs = nullptr;
    QDoubleSpinBox* m_towerStorey = nullptr;
    void fillTowers();
    void showTower();
    void showParapet();

    QLabel* m_title = nullptr;
    QComboBox* m_shape = nullptr;
    QWidget* m_wingFields = nullptr;
    QLabel* m_wingDepthLabel = nullptr;
    QDoubleSpinBox* m_wingDepth = nullptr;
    QLabel* m_wingWidthLabel = nullptr;
    QDoubleSpinBox* m_wingWidth = nullptr;
    QComboBox* m_material = nullptr;
    QDoubleSpinBox* m_width = nullptr;
    QDoubleSpinBox* m_depth = nullptr;
    QDoubleSpinBox* m_height = nullptr;
    QDoubleSpinBox* m_thickness = nullptr;
    QLabel* m_thicknessLabel = nullptr;
    QGroupBox* m_unitsBox = nullptr;
    // Slice 152: a timber frame's pattern, posts apart, jetty and where.
    QGroupBox* m_timberBox = nullptr;
    // Slice 156: a ruin.
    QGroupBox* m_ruinBox = nullptr;
    QDoubleSpinBox* m_ruin = nullptr;
    QDoubleSpinBox* m_missing = nullptr;
    QDoubleSpinBox* m_shellHoles = nullptr;
    QCheckBox* m_rubble = nullptr;
    QComboBox* m_timberPattern = nullptr;
    QDoubleSpinBox* m_timberSpacing = nullptr;
    QDoubleSpinBox* m_jetty = nullptr;
    QComboBox* m_jettySides = nullptr;
    QWidget* m_jettySidesRow = nullptr;
    QLabel* m_storeysNote = nullptr;
    QLabel* m_playStoreyLabel = nullptr;
    QLabel* m_unitLengthLabel = nullptr;
    QDoubleSpinBox* m_unitLength = nullptr;
    QLabel* m_unitHeightLabel = nullptr;
    QDoubleSpinBox* m_unitHeight = nullptr;
    QCheckBox* m_mortar = nullptr;
    QLabel* m_jointLabel = nullptr;
    QDoubleSpinBox* m_joint = nullptr;
    QComboBox* m_roof = nullptr;
    QDoubleSpinBox* m_pitch = nullptr;
    QDoubleSpinBox* m_overhang = nullptr;
    QCheckBox* m_roofSeparate = nullptr;
    QWidget* m_coveringRow = nullptr;  // slice 131
    QComboBox* m_covering = nullptr;
    QCheckBox* m_playset = nullptr;    // slice 128
    QWidget* m_playFields = nullptr;
    QDoubleSpinBox* m_playStorey = nullptr;
    QCheckBox* m_floor = nullptr;  // slice 130
    QWidget* m_floorRow = nullptr;
    QComboBox* m_floorMaterial = nullptr;
    QWidget* m_roofDetails = nullptr;
    QPushButton* m_addDoor = nullptr;
    QPushButton* m_addWindow = nullptr;
    QPushButton* m_addSlit = nullptr;
    QPushButton* m_addShop = nullptr;     // slice 166
    QPushButton* m_addLoading = nullptr;
    QCheckBox* m_quoins = nullptr;
    QCheckBox* m_bellCote = nullptr;  // slice 167
    QPushButton* m_addDormer = nullptr;  // slice 153
    QComboBox* m_porch = nullptr;
    QWidget* m_porchRow = nullptr;
    QWidget* m_archRow = nullptr;
    QPushButton* m_addGateway = nullptr;
    QCheckBox* m_passage = nullptr;
    QWidget* m_portcullisRow = nullptr;
    QComboBox* m_portcullis = nullptr;
    QWidget* m_drawbridgeRow = nullptr;
    QComboBox* m_drawbridge = nullptr;
    QWidget* m_hingeRow = nullptr;
    QComboBox* m_hinge = nullptr;
    QWidget* m_chainsRow = nullptr;
    QWidget* m_fitRow = nullptr;  // slice 129
    QComboBox* m_fit = nullptr;
    QComboBox* m_chains = nullptr;
    QComboBox* m_openKind = nullptr;
    QComboBox* m_arch = nullptr;
    QCheckBox* m_voussoirs = nullptr;
    QLabel* m_placeHint = nullptr;
    QListWidget* m_openings = nullptr;
    QWidget* m_openingDetails = nullptr;
    QDoubleSpinBox* m_openWidth = nullptr;
    QDoubleSpinBox* m_openHeight = nullptr;
    QLabel* m_sillLabel = nullptr;
    QDoubleSpinBox* m_sill = nullptr;
    QDoubleSpinBox* m_smallest = nullptr;
    QLabel* m_size = nullptr;
    QLabel* m_notes = nullptr;
    QLabel* m_status = nullptr;
    QPushButton* m_apply = nullptr;

    void load();             // the fields from m_spec
    void readFields();       // m_spec from the fields
    void showMaterial();     // which fields the material has
    void fillOpenings();
    void showOpening();
};

}  // namespace forge::scenery
