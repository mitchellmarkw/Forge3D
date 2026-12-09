// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/BoundarySpec.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGroupBox;
class QLabel;
class QListWidget;
class QPushButton;
class QSpinBox;

namespace forge::scenery {

// The wall and fence designer's panel (slice 119): what kind, how high, a wall's material,
// piers, coping and battlements, a fence's post spacing, rails and base, and its line's points
// (put by clicking on the plate).
class BoundaryPanel : public QWidget {
    Q_OBJECT

public:
    explicit BoundaryPanel(QWidget* parent = nullptr);
    void start(const BoundarySpec& spec, bool editing);
    BoundarySpec spec() const { return m_spec; }
    void setSpec(const BoundarySpec& spec);  // from the view (a point put or moved), or the scale
    bool adding() const;                     // clicks on the plate put points
    void setAdding(bool on);
    // Gateways in a wall (slice 126): Add Gateway's down (a click on the wall puts one); the one picked.
    bool placingGate() const;
    void setPlacingGate(bool on);
    void selectGate(int index);
    int selectedGate() const { return m_gate; }
    void setStatus(const QString& text, bool problem);
    void setNotes(const QStringList& notes);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void changed();
    void addingChanged(bool on);
    void placingGateChanged(bool on);
    void applyRequested();
    void cancelRequested();

private:
    BoundarySpec m_spec;
    bool m_loading = false;
    QLabel* m_title = nullptr;
    QComboBox* m_kind = nullptr;
    QDoubleSpinBox* m_height = nullptr;
    QPushButton* m_add = nullptr;
    QCheckBox* m_closed = nullptr;
    QCheckBox* m_curved = nullptr;  // slice 165
    QLabel* m_points = nullptr;
    QWidget* m_wall = nullptr;
    QComboBox* m_material = nullptr;
    QDoubleSpinBox* m_thickness = nullptr;
    QLabel* m_unitLengthLabel = nullptr;
    QDoubleSpinBox* m_unitLength = nullptr;
    QLabel* m_unitHeightLabel = nullptr;
    QDoubleSpinBox* m_unitHeight = nullptr;
    QCheckBox* m_mortar = nullptr;
    QDoubleSpinBox* m_joint = nullptr;
    QCheckBox* m_piers = nullptr;
    QDoubleSpinBox* m_pierSpacing = nullptr;
    QCheckBox* m_coping = nullptr;
    QCheckBox* m_battlements = nullptr;
    QGroupBox* m_castle = nullptr;  // slice 149
    // Slice 157: a ruin.
    QGroupBox* m_ruinBox = nullptr;
    QDoubleSpinBox* m_ruin = nullptr;
    QDoubleSpinBox* m_missing = nullptr;
    QDoubleSpinBox* m_shellHoles = nullptr;
    QCheckBox* m_rubble = nullptr;
    QCheckBox* m_towers = nullptr;
    QWidget* m_towerFields = nullptr;
    QComboBox* m_towerShape = nullptr;
    QComboBox* m_towerTop = nullptr;
    QDoubleSpinBox* m_towerSize = nullptr;
    QDoubleSpinBox* m_towerRise = nullptr;
    QCheckBox* m_stairs = nullptr;
    QCheckBox* m_buttresses = nullptr;
    QDoubleSpinBox* m_buttressSpacing = nullptr;
    QCheckBox* m_outsideLeft = nullptr;
    QComboBox* m_gallery = nullptr;  // slice 150
    QWidget* m_parapetFields = nullptr;
    QDoubleSpinBox* m_parapet = nullptr;
    QDoubleSpinBox* m_merlon = nullptr;
    QDoubleSpinBox* m_crenel = nullptr;
    QWidget* m_fence = nullptr;
    QDoubleSpinBox* m_postSpacing = nullptr;
    QLabel* m_railsLabel = nullptr;
    QSpinBox* m_rails = nullptr;
    QCheckBox* m_base = nullptr;
    QWidget* m_hedge = nullptr;
    QDoubleSpinBox* m_hedgeWidth = nullptr;
    QCheckBox* m_clipped = nullptr;
    QWidget* m_gatesBox = nullptr;
    QPushButton* m_addGate = nullptr;
    QListWidget* m_gateList = nullptr;
    QWidget* m_gateDetails = nullptr;
    QComboBox* m_gateStyle = nullptr;  // slice 164
    QWidget* m_gatewayOnly = nullptr;
    QLabel* m_gatesHint = nullptr;
    QComboBox* m_gateArch = nullptr;
    QCheckBox* m_gateStones = nullptr;
    QCheckBox* m_gateLeft = nullptr;
    QComboBox* m_gatePortcullis = nullptr;
    QComboBox* m_gateBridge = nullptr;
    QWidget* m_gateHingeRow = nullptr;
    QComboBox* m_gateHinge = nullptr;
    QWidget* m_gateChainsRow = nullptr;
    QComboBox* m_gateChains = nullptr;
    QDoubleSpinBox* m_gateWidth = nullptr;
    QDoubleSpinBox* m_gateHeight = nullptr;
    QDoubleSpinBox* m_gateAlong = nullptr;
    int m_gate = -1;
    void fillGates();
    void showGate();
    void readGate();
    QDoubleSpinBox* m_smallest = nullptr;
    QLabel* m_size = nullptr;
    QLabel* m_notes = nullptr;
    QLabel* m_status = nullptr;
    QPushButton* m_apply = nullptr;
    void load();
    void readFields();
    void showKind();
};

}  // namespace forge::scenery
