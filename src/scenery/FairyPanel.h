// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/FairyHouseSpec.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QPushButton;
class QSpinBox;

namespace forge::scenery {

// The fairy house designer's panel (slice 131): the kind of house, its real size, its roof,
// its doors and windows (placed by clicking on the house), and another of the same (its seed).
class FairyPanel : public QWidget {
    Q_OBJECT

public:
    enum Placing { kNone = 0, kDoor = 1, kWindow = 2 };
    explicit FairyPanel(QWidget* parent = nullptr);
    void start(const FairyHouseSpec& spec, bool editing);
    void setSpec(const FairyHouseSpec& spec);  // the same, changed elsewhere (a click, the scale)
    FairyHouseSpec spec() const { return m_spec; }
    void setStatus(const QString& text, bool problem);
    int placing() const { return m_placing; }
    void stopPlacing();
    int selectedOpening() const { return m_selected; }
    void selectOpening(int i);
    // A drawn plan (slice 138): how it's drawn, whether it's being drawn, the corner picked.
    enum DrawStyle { kCorners = 0, kCurves = 1, kFreehand = 2 };
    int drawStyle() const;
    void setDrawing(bool on);
    void setPickedCorner(int i);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void changed();
    void placingChanged(int what);
    void selectionChanged(int opening);
    void applyRequested();
    void cancelRequested();
    void drawRequested(bool on);
    void removeCornerRequested();
    void drawStyleChanged();

private:
    FairyHouseSpec m_spec;
    bool m_loading = false;
    int m_placing = kNone;
    int m_selected = -1;
    QLabel* m_title = nullptr;
    QComboBox* m_kind = nullptr;
    QDoubleSpinBox* m_diameter = nullptr;
    QLabel* m_heightLabel = nullptr;
    QDoubleSpinBox* m_height = nullptr;
    QWidget* m_cottageBox = nullptr;  // slice 132
    QComboBox* m_plan = nullptr;
    QWidget* m_drawFields = nullptr;  // slice 138
    QComboBox* m_drawStyle = nullptr;
    QPushButton* m_draw = nullptr;
    QLabel* m_drawHelp = nullptr;
    QPushButton* m_removeCorner = nullptr;
    QComboBox* m_walls = nullptr;
    QLabel* m_depthLabel = nullptr;
    QDoubleSpinBox* m_depth = nullptr;
    QCheckBox* m_posts = nullptr;
    QCheckBox* m_chimney = nullptr;
    QWidget* m_extrasBox = nullptr;  // slice 136
    QComboBox* m_chimneyStyle = nullptr;
    QWidget* m_chimneyStyleBox = nullptr;
    QCheckBox* m_ivy = nullptr;
    QLabel* m_ivyLabel = nullptr;
    QSpinBox* m_ivyCover = nullptr;
    QCheckBox* m_turret = nullptr;
    QCheckBox* m_steps = nullptr;
    QCheckBox* m_shutters = nullptr;
    QLabel* m_roofWidthLabel = nullptr;
    QLabel* m_roofHeightLabel = nullptr;
    QLabel* m_overhangLabel = nullptr;
    QDoubleSpinBox* m_overhang = nullptr;
    QWidget* m_roofBox = nullptr;
    QComboBox* m_roof = nullptr;
    QWidget* m_roofDetails = nullptr;
    QDoubleSpinBox* m_roofWidth = nullptr;
    QDoubleSpinBox* m_roofHeight = nullptr;
    QCheckBox* m_spots = nullptr;
    QCheckBox* m_roofSeparate = nullptr;
    QCheckBox* m_moss = nullptr;  // slice 133
    QLabel* m_mossLabel = nullptr;
    QSpinBox* m_mossCover = nullptr;
    QPushButton* m_addDoor = nullptr;
    QPushButton* m_addWindow = nullptr;
    QListWidget* m_openings = nullptr;
    QWidget* m_openingDetails = nullptr;
    QComboBox* m_shape = nullptr;
    QDoubleSpinBox* m_openWidth = nullptr;
    QDoubleSpinBox* m_openHeight = nullptr;
    QLabel* m_bottomLabel = nullptr;
    QDoubleSpinBox* m_bottom = nullptr;
    QCheckBox* m_bars = nullptr;
    QComboBox* m_doorSet = nullptr;  // slice 139
    QWidget* m_doorSetBox = nullptr;
    QSpinBox* m_seed = nullptr;
    QDoubleSpinBox* m_smallest = nullptr;
    QLabel* m_size = nullptr;
    QLabel* m_status = nullptr;
    QPushButton* m_apply = nullptr;
    void load();
    void readFields();
    void showKind();
    void fillOpenings();
    void showOpening();
    void setPlacing(int what);
};

}  // namespace forge::scenery
