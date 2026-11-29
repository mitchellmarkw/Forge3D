// SPDX-License-Identifier: GPL-3.0-or-later
#include "BoundaryPanel.h"

#include "forge/core/Boundary.h"
#include "forge/core/Building.h"

#include <QAbstractSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

namespace forge::scenery {
namespace {

QSettings preferences()
{
    return QSettings(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("Forge3D"),
                     QStringLiteral("Forge3D Scenery"));
}

QLabel* wrapped(const QString& text)
{
    auto* l = new QLabel(text);
    l->setWordWrap(true);
    return l;
}

QDoubleSpinBox* spin(double lo, double hi, int decimals, double step, const QString& suffix, const QString& tip)
{
    auto* b = new QDoubleSpinBox;
    b->setRange(lo, hi);
    b->setDecimals(decimals);
    b->setSingleStep(step);
    b->setSuffix(suffix);
    b->setKeyboardTracking(false);
    b->setToolTip(tip);
    return b;
}

// A list with its label resting on it.
QVBoxLayout* labelled(const QString& label, QWidget* field)
{
    auto* column = new QVBoxLayout;
    column->setSpacing(0);
    column->addWidget(new QLabel(label));
    column->addWidget(field);
    return column;
}

const WallMaterial kMaterials[] = {WallMaterial::Brick, WallMaterial::Stone, WallMaterial::RoughStone,
                                   WallMaterial::Fieldstone};

}  // namespace

BoundaryPanel::BoundaryPanel(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    m_title = new QLabel;
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    layout->addWidget(m_title);
    layout->addWidget(wrapped(tr("Sizes are real-world (millimetres), made at the model scale.")));
    const QString real = tr(" mm");

    m_kind = new QComboBox;
    for (BoundaryKind k : {BoundaryKind::Wall, BoundaryKind::Picket, BoundaryKind::PostRail, BoundaryKind::Wattle,
                           BoundaryKind::ChainLink, BoundaryKind::BarbedWire, BoundaryKind::Hedge})
        m_kind->addItem(tr(boundary::title(k)));
    m_kind->setToolTip(tr("A wall in brick or stone, a fence, or a hedge"));
    layout->addLayout(labelled(tr("Kind:"), m_kind));
    auto* top = new QFormLayout;
    m_height = spin(200, 30000, 0, 100, real, tr("How high it stands (a wall: to its top, under any coping or battlements)"));
    top->addRow(tr("Height:"), m_height);
    layout->addLayout(top);

    // Its line.
    auto* lineBox = new QGroupBox(tr("Its line"));
    auto* line = new QVBoxLayout(lineBox);
    line->addWidget(wrapped(tr("Click on the plate to put its corners, one after another. Drag a corner's post to "
                               "move it; click one and press Delete to take it out.")));
    m_add = new QPushButton(tr("Adding Points"));
    m_add->setCheckable(true);
    m_add->setToolTip(tr("While it's down, clicks on the plate put points at the end of the line"));
    line->addWidget(m_add);
    m_closed = new QCheckBox(tr("Join the last point back to the first (a loop)"));
    line->addWidget(m_closed);
    auto* lineButtons = new QHBoxLayout;
    auto* removeLast = new QPushButton(tr("Remove Last Point"));
    auto* clear = new QPushButton(tr("Clear Points"));
    lineButtons->addWidget(removeLast);
    lineButtons->addWidget(clear);
    line->addLayout(lineButtons);
    m_points = wrapped({});
    line->addWidget(m_points);
    layout->addWidget(lineBox);

    // A wall's.
    m_wall = new QGroupBox(tr("Wall"));
    auto* wall = new QVBoxLayout(m_wall);
    m_material = new QComboBox;
    for (WallMaterial m : kMaterials)
        m_material->addItem(tr(building::title(m)));
    wall->addLayout(labelled(tr("Material:"), m_material));
    auto* wallForm = new QFormLayout;
    m_thickness = spin(60, 5000, 0, 10, real, tr("How thick the wall is"));
    wallForm->addRow(tr("Thickness:"), m_thickness);
    m_unitLength = spin(20, 5000, 0, 10, real, {});
    m_unitLengthLabel = new QLabel;
    wallForm->addRow(m_unitLengthLabel, m_unitLength);
    m_unitHeight = spin(10, 3000, 0, 5, real, {});
    m_unitHeightLabel = new QLabel;
    wallForm->addRow(m_unitHeightLabel, m_unitHeight);
    wall->addLayout(wallForm);
    m_mortar = new QCheckBox(tr("Mortar between them (set back from the face)"));
    wall->addWidget(m_mortar);
    auto* jointForm = new QFormLayout;
    m_joint = spin(0, 200, 0, 1, real, tr("How wide the mortar joints are"));
    jointForm->addRow(tr("Joint:"), m_joint);
    wall->addLayout(jointForm);
    m_piers = new QCheckBox(tr("Piers at the corners and ends, and along it"));
    wall->addWidget(m_piers);
    auto* pierForm = new QFormLayout;
    m_pierSpacing = spin(500, 50000, 0, 100, real, tr("No further apart than this"));
    pierForm->addRow(tr("Piers apart:"), m_pierSpacing);
    wall->addLayout(pierForm);
    m_coping = new QCheckBox(tr("Coping (a cap along its top)"));
    wall->addWidget(m_coping);
    m_battlements = new QCheckBox(tr("Battlements (a castle's curtain wall)"));
    wall->addWidget(m_battlements);
    m_parapetFields = new QWidget;
    auto* parapetForm = new QFormLayout(m_parapetFields);
    parapetForm->setContentsMargins(0, 0, 0, 0);
    m_parapet = spin(300, 5000, 0, 50, real, tr("How high the merlons stand above the wall's top"));
    parapetForm->addRow(tr("Parapet height:"), m_parapet);
    m_merlon = spin(100, 10000, 0, 50, real, {});
    parapetForm->addRow(tr("Merlon width:"), m_merlon);
    m_crenel = spin(100, 10000, 0, 50, real, {});
    parapetForm->addRow(tr("Crenel width:"), m_crenel);
    wall->addWidget(m_parapetFields);
    layout->addWidget(m_wall);

    // A fence's.
    m_fence = new QGroupBox(tr("Fence"));
    auto* fence = new QVBoxLayout(m_fence);
    auto* fenceForm = new QFormLayout;
    m_postSpacing = spin(100, 10000, 0, 100, real, tr("Posts (a wattle's stakes) no further apart than this"));
    fenceForm->addRow(tr("Posts apart:"), m_postSpacing);
    m_rails = new QSpinBox;
    m_rails->setRange(1, 8);
    m_rails->setKeyboardTracking(false);
    m_railsLabel = new QLabel;
    fenceForm->addRow(m_railsLabel, m_rails);
    fence->addLayout(fenceForm);
    m_base = new QCheckBox(tr("A thin strip under it (stands it up; prints flat)"));
    fence->addWidget(m_base);
    layout->addWidget(m_fence);

    // A hedge's.
    m_hedge = new QGroupBox(tr("Hedge"));
    auto* hedge = new QVBoxLayout(m_hedge);
    auto* hedgeForm = new QFormLayout;
    m_hedgeWidth = spin(150, 10000, 0, 50, real, tr("How thick the hedge is"));
    hedgeForm->addRow(tr("Width:"), m_hedgeWidth);
    hedge->addLayout(hedgeForm);
    m_clipped = new QCheckBox(tr("Clipped neat (untick: grown wild)"));
    hedge->addWidget(m_clipped);
    layout->addWidget(m_hedge);

    auto* printForm = new QFormLayout;
    m_smallest = spin(0.05, 2.0, 2, 0.05, tr(" mm"), tr("The finest detail your printer makes: thinner parts are thickened"));
    printForm->addRow(tr("Smallest detail:"), m_smallest);
    layout->addLayout(printForm);
    m_size = wrapped({});
    layout->addWidget(m_size);
    m_notes = wrapped({});
    m_notes->hide();
    layout->addWidget(m_notes);
    m_status = wrapped({});
    m_status->hide();
    layout->addWidget(m_status);
    auto* actions = new QHBoxLayout;
    auto* cancel = new QPushButton(tr("Cancel"));
    m_apply = new QPushButton;
    m_apply->setDefault(true);
    actions->addStretch(1);
    actions->addWidget(cancel);
    actions->addWidget(m_apply);
    layout->addLayout(actions);
    layout->addStretch(1);

    const auto changedHere = [this] {
        if (m_loading)
            return;
        readFields();
        showKind();
        emit changed();
    };
    for (QDoubleSpinBox* b : {m_height, m_thickness, m_unitLength, m_unitHeight, m_joint, m_pierSpacing, m_parapet,
                              m_merlon, m_crenel, m_postSpacing, m_smallest})
        connect(b, &QDoubleSpinBox::valueChanged, this, changedHere);
    connect(m_rails, &QSpinBox::valueChanged, this, changedHere);
    connect(m_hedgeWidth, &QDoubleSpinBox::valueChanged, this, changedHere);
    connect(m_clipped, &QCheckBox::toggled, this, changedHere);
    for (QCheckBox* c : {m_closed, m_mortar, m_piers, m_coping, m_battlements, m_base})
        connect(c, &QCheckBox::toggled, this, changedHere);
    connect(m_kind, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_loading)
            return;
        readFields();
        m_spec = boundary::defaults(BoundaryKind(i), m_spec);
        load();
        emit changed();
    });
    connect(m_material, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_loading)
            return;
        readFields();
        // That material's usual sizes.
        const BuildingSpec d = building::defaults(kMaterials[i]);
        m_spec.material = kMaterials[i];
        m_spec.unitLength = d.unitLength;
        m_spec.unitHeight = d.unitHeight;
        m_spec.joint = d.joint;
        m_spec.mortar = d.mortar;
        load();
        emit changed();
    });
    connect(m_add, &QPushButton::toggled, this, [this](bool on) { emit addingChanged(on); });
    connect(removeLast, &QPushButton::clicked, this, [this] {
        if (m_spec.points.empty())
            return;
        m_spec.points.pop_back();
        load();
        emit changed();
    });
    connect(clear, &QPushButton::clicked, this, [this] {
        m_spec.points.clear();
        load();
        setAdding(true);
        emit changed();
    });
    for (QWidget* w : findChildren<QAbstractSpinBox*>()) {
        w->setFocusPolicy(Qt::StrongFocus);
        w->installEventFilter(this);
    }
    for (QWidget* w : findChildren<QComboBox*>()) {
        w->setFocusPolicy(Qt::StrongFocus);
        w->installEventFilter(this);
    }
    connect(m_apply, &QPushButton::clicked, this, &BoundaryPanel::applyRequested);
    connect(cancel, &QPushButton::clicked, this, &BoundaryPanel::cancelRequested);
}

bool BoundaryPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Wheel) {
        if (auto* w = qobject_cast<QWidget*>(watched); w && !w->hasFocus()) {
            event->ignore();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void BoundaryPanel::start(const BoundarySpec& spec, bool editing)
{
    m_spec = spec;
    if (!editing) {
        m_spec.smallest = preferences().value(QStringLiteral("building/smallest"), 0.4).toDouble();
        m_spec.seed = std::uint32_t(QRandomGenerator::global()->bounded(1, 999999));
    }
    m_title->setText(editing ? tr("Change the wall or fence") : tr("New wall or fence"));
    m_apply->setText(editing ? tr("Update") : tr("Add"));
    load();
    setAdding(!editing);
    setStatus({}, false);
    setNotes({});
}

void BoundaryPanel::setSpec(const BoundarySpec& spec)
{
    m_spec = spec;
    load();
}

bool BoundaryPanel::adding() const
{
    return m_add->isChecked();
}

void BoundaryPanel::setAdding(bool on)
{
    m_add->setChecked(on);
}

void BoundaryPanel::setStatus(const QString& text, bool problem)
{
    m_status->setText(text);
    m_status->setStyleSheet(problem ? QStringLiteral("color: #d04020;") : QString());
    m_status->setVisible(!text.isEmpty());
}

void BoundaryPanel::setNotes(const QStringList& notes)
{
    m_notes->setText(notes.join(QLatin1Char('\n')));
    m_notes->setVisible(!notes.isEmpty());
}

void BoundaryPanel::load()
{
    m_loading = true;
    m_kind->setCurrentIndex(int(m_spec.kind));
    m_height->setValue(m_spec.height);
    m_closed->setChecked(m_spec.closed);
    int mi = 1;
    for (int i = 0; i < 4; ++i)
        if (kMaterials[i] == m_spec.material)
            mi = i;
    m_material->setCurrentIndex(mi);
    m_thickness->setValue(m_spec.thickness);
    m_hedgeWidth->setValue(m_spec.thickness);
    m_clipped->setChecked(m_spec.clipped);
    m_unitLength->setValue(m_spec.unitLength);
    m_unitHeight->setValue(m_spec.unitHeight);
    m_mortar->setChecked(m_spec.mortar);
    m_joint->setValue(m_spec.joint);
    m_piers->setChecked(m_spec.piers);
    m_pierSpacing->setValue(m_spec.pierSpacing);
    m_coping->setChecked(m_spec.coping);
    m_battlements->setChecked(m_spec.battlements);
    m_parapet->setValue(m_spec.parapetHeight);
    m_merlon->setValue(m_spec.merlonWidth);
    m_crenel->setValue(m_spec.crenelWidth);
    m_postSpacing->setValue(m_spec.postSpacing);
    m_rails->setValue(m_spec.rails);
    m_base->setChecked(m_spec.base);
    m_smallest->setValue(m_spec.smallest);
    m_loading = false;
    showKind();
}

void BoundaryPanel::readFields()
{
    m_spec.height = m_height->value();
    m_spec.closed = m_closed->isChecked();
    m_spec.material = kMaterials[std::clamp(m_material->currentIndex(), 0, 3)];
    m_spec.thickness = m_spec.kind == BoundaryKind::Hedge ? m_hedgeWidth->value() : m_thickness->value();
    m_spec.clipped = m_clipped->isChecked();
    m_spec.unitLength = m_unitLength->value();
    m_spec.unitHeight = m_spec.material == WallMaterial::Fieldstone ? m_spec.unitLength : m_unitHeight->value();
    m_spec.mortar = m_mortar->isChecked();
    m_spec.joint = m_joint->value();
    m_spec.piers = m_piers->isChecked();
    m_spec.pierSpacing = m_pierSpacing->value();
    m_spec.coping = m_coping->isChecked();
    m_spec.battlements = m_battlements->isChecked();
    m_spec.parapetHeight = m_parapet->value();
    m_spec.merlonWidth = m_merlon->value();
    m_spec.crenelWidth = m_crenel->value();
    m_spec.postSpacing = m_postSpacing->value();
    m_spec.rails = m_rails->value();
    m_spec.base = m_base->isChecked();
    m_spec.smallest = m_smallest->value();
    preferences().setValue(QStringLiteral("building/smallest"), m_spec.smallest);
}

void BoundaryPanel::showKind()
{
    const bool wall = m_spec.kind == BoundaryKind::Wall;
    const bool hedgeKind = m_spec.kind == BoundaryKind::Hedge;
    m_wall->setVisible(wall);
    m_fence->setVisible(!wall && !hedgeKind);
    m_hedge->setVisible(hedgeKind);
    const bool field = m_spec.material == WallMaterial::Fieldstone;
    m_unitLengthLabel->setText(m_spec.material == WallMaterial::Brick ? tr("Brick length:")
                               : field                                  ? tr("Stone size (average):")
                                                                        : tr("Stone length (average):"));
    m_unitHeightLabel->setText(m_spec.material == WallMaterial::Brick ? tr("Brick height:") : tr("Course height:"));
    m_unitHeightLabel->setVisible(!field);
    m_unitHeight->setVisible(!field);
    m_pierSpacing->setEnabled(m_spec.piers);
    m_parapetFields->setVisible(m_spec.battlements);
    m_coping->setEnabled(!m_spec.battlements);
    const bool railed = m_spec.kind == BoundaryKind::PostRail || m_spec.kind == BoundaryKind::BarbedWire;
    m_railsLabel->setText(m_spec.kind == BoundaryKind::BarbedWire ? tr("Strands:") : tr("Rails:"));
    m_railsLabel->setVisible(railed);
    m_rails->setVisible(railed);
    m_closed->setEnabled(m_spec.points.size() >= 3);
    const double len = boundary::length(m_spec);
    m_points->setText(m_spec.points.empty() ? tr("No points yet.")
                                            : (m_spec.points.size() == 1 ? tr("1 point.")
                                                                         : tr("%1 points, %2 m long.")
                                                                               .arg(m_spec.points.size())
                                                                               .arg(len / 1000.0, 0, 'f', 2)));
    const double k = 1.0 / m_spec.scale;
    m_size->setText(tr("On the plate: %1 mm long, %2 mm high, at 1:%3")
                        .arg(len * k, 0, 'f', 1)
                        .arg(m_spec.height * k, 0, 'f', 1)
                        .arg(m_spec.scale));
}

}  // namespace forge::scenery
