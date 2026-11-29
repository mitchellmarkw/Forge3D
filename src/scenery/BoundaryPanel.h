// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/BoundarySpec.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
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
    void setStatus(const QString& text, bool problem);
    void setNotes(const QStringList& notes);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void changed();
    void addingChanged(bool on);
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
