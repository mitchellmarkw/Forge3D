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
#include <QListWidget>
#include <QPushButton>
#include <QStandardItemModel>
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

// The same as a widget of its own, to show and hide.
QWidget* labelledRow(const QString& label, QWidget* field)
{
    auto* row = new QWidget;
    auto* column = labelled(label, field);
    column->setContentsMargins(0, 0, 0, 0);
    row->setLayout(column);
    return row;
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
                           BoundaryKind::ChainLink, BoundaryKind::BarbedWire, BoundaryKind::Hedge, BoundaryKind::Palisade,
                           BoundaryKind::Ranch, BoundaryKind::IronRailings, BoundaryKind::Hurdles})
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
    m_curved = new QCheckBox(tr("Curved: smoothly through its points"));
    m_curved->setToolTip(tr("The line bends smoothly through its points instead of going straight between them (a "
                            "fence's posts and a wall's piers follow the curve)"));
    line->addWidget(m_curved);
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

    // A castle's curtain wall (slice 149).
    m_castle = new QGroupBox(tr("Castle"));
    auto* castle = new QVBoxLayout(m_castle);
    m_towers = new QCheckBox(tr("Towers at its corners and ends"));
    m_towers->setToolTip(tr("A tower at each point, in place of a pier, the wall running between them"));
    castle->addWidget(m_towers);
    m_towerFields = new QWidget;
    auto* towerBox = new QVBoxLayout(m_towerFields);
    towerBox->setContentsMargins(0, 0, 0, 0);
    m_towerShape = new QComboBox;
    m_towerShape->addItems({tr("Round"), tr("Square"), tr("Six-sided"), tr("Eight-sided")});  // (six, eight: slice 167)
    towerBox->addLayout(labelled(tr("Towers:"), m_towerShape));
    m_towerTop = new QComboBox;
    m_towerTop->addItems({tr("Flat"), tr("Battlements"), tr("A roof (cone or pyramid)")});
    towerBox->addLayout(labelled(tr("Towers' tops:"), m_towerTop));
    auto* towerForm = new QFormLayout;
    m_towerSize = spin(0, 30000, 0, 100, real, tr("How far across (0: three times the wall's thickness, 3 m at least)"));
    m_towerSize->setSpecialValueText(tr("Automatic"));
    towerForm->addRow(tr("Tower size:"), m_towerSize);
    m_towerRise = spin(0, 30000, 0, 100, real, tr("How far above the wall's top they rise (to their walkway)"));
    towerForm->addRow(tr("Rising above it:"), m_towerRise);
    towerBox->addLayout(towerForm);
    castle->addWidget(m_towerFields);
    m_stairs = new QCheckBox(tr("Stairs up its inside to the walk"));
    m_stairs->setToolTip(tr("A flight of steps against its inside in each run (where there's room), up to its top"));
    castle->addWidget(m_stairs);
    m_buttresses = new QCheckBox(tr("Buttresses on its outside"));
    m_buttresses->setToolTip(tr("Stepped buttresses standing out from its outside, evenly along each run"));
    castle->addWidget(m_buttresses);
    auto* buttressForm = new QFormLayout;
    m_buttressSpacing = spin(1000, 50000, 0, 100, real, tr("How far apart"));
    buttressForm->addRow(tr("Buttresses apart:"), m_buttressSpacing);
    castle->addLayout(buttressForm);
    m_gallery = new QComboBox;
    m_gallery->addItems({tr("Nothing"), tr("Machicolations (a corbelled ledge, slots in its floor)"),
                         tr("Hoardings (a timber gallery, roofed)")});
    m_gallery->setToolTip(tr("Built out round its battlements on its outside, and its towers' (with Battlements)"));
    castle->addLayout(labelled(tr("Over the battlements:"), m_gallery));
    m_outsideLeft = new QCheckBox(tr("Its outside on the left of its line"));
    m_outsideLeft->setToolTip(tr("Which side is the outside, going from point to point: the right (as drawn) or the left. "
                                 "The stairs go inside, the buttresses outside."));
    castle->addWidget(m_outsideLeft);
    layout->addWidget(m_castle);

    // A ruin (slice 157).
    m_ruinBox = new QGroupBox(tr("Ruin"));
    m_ruinBox->setCheckable(true);
    m_ruinBox->setChecked(false);
    m_ruinBox->setToolTip(tr("Make it a ruin: broken down; a wall's bricks or stones missing, shell holes, rubble at its foot"));
    auto* ruinForm = new QFormLayout(m_ruinBox);
    m_ruin = spin(0, 100, 0, 5, tr(" %"), tr("How far it's broken down, at the most (jagged, deeper in some places than "
                                            "others; its towers each broken across)"));
    ruinForm->addRow(tr("Broken down:"), m_ruin);
    m_missing = spin(0, 100, 0, 5, tr(" %"), tr("How many of a wall's bricks or stones are missing (more of them higher up)"));
    ruinForm->addRow(tr("Bricks missing:"), m_missing);
    m_shellHoles = spin(0, 30, 0, 1, QString(), tr("Holes blasted in a wall: some partway in, some right through"));
    ruinForm->addRow(tr("Shell holes:"), m_shellHoles);
    m_rubble = new QCheckBox(tr("Rubble at the wall's foot"));
    m_rubble->setToolTip(tr("Low heaps of fallen bricks or stones either side of a wall"));
    ruinForm->addRow(m_rubble);
    layout->addWidget(m_ruinBox);

    // A wall's gateways (slice 126).
    auto* gatesBox = new QGroupBox(tr("Gateways, gates and gaps"));
    m_gatesBox = gatesBox;
    auto* gates = new QVBoxLayout(gatesBox);
    m_addGate = new QPushButton(tr("Add Gateway"));
    m_addGate->setCheckable(true);
    m_addGate->setToolTip(tr("Then click on the wall where the gateway goes"));
    gates->addWidget(m_addGate);
    m_gatesHint = wrapped({});
    gates->addWidget(m_gatesHint);
    m_gateList = new QListWidget;
    m_gateList->setMaximumHeight(80);
    gates->addWidget(m_gateList);
    m_gateDetails = new QWidget;
    auto* gd = new QVBoxLayout(m_gateDetails);
    gd->setContentsMargins(0, 0, 0, 0);
    // What's in it (slice 164), its label resting on its list.
    m_gateStyle = new QComboBox;
    for (GateStyle g : {GateStyle::Gateway, GateStyle::Gap, GateStyle::Gate})
        m_gateStyle->addItem(tr(boundary::title(g)));
    m_gateStyle->setToolTip(tr("A wall's gateway stands in a block of its own with an arch; a gap is just an opening "
                               "(piers or posts either side); a gate hangs in the opening"));
    gd->addWidget(labelledRow(tr("In the opening:"), m_gateStyle));
    m_gatewayOnly = new QWidget;  // (a gateway's own settings)
    auto* gw = new QVBoxLayout(m_gatewayOnly);
    gw->setContentsMargins(0, 0, 0, 0);
    m_gateArch = new QComboBox;
    for (ArchShape a : {ArchShape::Flat, ArchShape::Round, ArchShape::Pointed, ArchShape::Segmental})
        m_gateArch->addItem(tr(building::title(a)));
    gw->addWidget(labelledRow(tr("Top:"), m_gateArch));
    m_gateStones = new QCheckBox(tr("Arch stones round it (voussoirs, a keystone)"));
    gw->addWidget(m_gateStones);
    m_gateLeft = new QCheckBox(tr("Its front on the line's other side"));
    m_gateLeft->setToolTip(tr("Which side the drawbridge lies out on (and the portcullis is nearer): the right of the "
                              "line as you go from point to point, or ticked, its left"));
    gw->addWidget(m_gateLeft);
    m_gatePortcullis = new QComboBox;
    for (Portcullis p : {Portcullis::None, Portcullis::Raised, Portcullis::Lowered, Portcullis::Separate})
        m_gatePortcullis->addItem(tr(building::title(p)));
    gw->addWidget(labelledRow(tr("Portcullis:"), m_gatePortcullis));
    m_gateBridge = new QComboBox;
    for (Drawbridge d : {Drawbridge::None, Drawbridge::Down, Drawbridge::Up, Drawbridge::Separate})
        m_gateBridge->addItem(tr(building::title(d)));
    gw->addWidget(labelledRow(tr("Drawbridge:"), m_gateBridge));
    m_gateHinge = new QComboBox;
    for (Hinge h : {Hinge::FilamentPin, Hinge::PrintedPin, Hinge::SnapPegs})
        m_gateHinge->addItem(tr(building::title(h)));
    m_gateHingeRow = labelledRow(tr("Hinge:"), m_gateHinge);
    gw->addWidget(m_gateHingeRow);
    m_gateChains = new QComboBox;
    for (Chains c : {Chains::None, Chains::Holes, Chains::Modelled})
        m_gateChains->addItem(tr(building::title(c)));
    m_gateChainsRow = labelledRow(tr("Chains:"), m_gateChains);
    gw->addWidget(m_gateChainsRow);
    gd->addWidget(m_gatewayOnly);
    auto* gateForm = new QFormLayout;
    gateForm->setContentsMargins(0, 0, 0, 0);
    m_gateWidth = spin(300, 20000, 0, 50, real, tr("The gateway's width"));
    gateForm->addRow(tr("Width:"), m_gateWidth);
    m_gateHeight = spin(300, 20000, 0, 50, real, tr("The gateway's height, to the top of its arch"));
    gateForm->addRow(tr("Height:"), m_gateHeight);
    m_gateAlong = spin(0, 1000000, 0, 100, real, tr("Its middle, from the start of the run it's in"));
    gateForm->addRow(tr("Along the run:"), m_gateAlong);
    gd->addLayout(gateForm);
    auto* removeGate = new QPushButton(tr("Remove This Opening"));
    gd->addWidget(removeGate);
    gates->addWidget(m_gateDetails);
    layout->addWidget(gatesBox);
    connect(m_addGate, &QPushButton::toggled, this, [this](bool on) {
        if (on)
            setAdding(false);
        emit placingGateChanged(on);
    });
    connect(m_gateList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_loading)
            return;
        m_gate = row;
        showGate();
    });
    for (QComboBox* c : {m_gateStyle, m_gateArch, m_gatePortcullis, m_gateBridge, m_gateHinge, m_gateChains})
        connect(c, &QComboBox::currentIndexChanged, this, [this] { readGate(); });
    for (QCheckBox* c : {m_gateStones, m_gateLeft})
        connect(c, &QCheckBox::toggled, this, [this] { readGate(); });
    for (QDoubleSpinBox* b : {m_gateWidth, m_gateHeight, m_gateAlong})
        connect(b, &QDoubleSpinBox::valueChanged, this, [this] { readGate(); });
    connect(removeGate, &QPushButton::clicked, this, [this] {
        if (m_gate < 0 || m_gate >= int(m_spec.gates.size()))
            return;
        m_spec.gates.erase(m_spec.gates.begin() + m_gate);
        m_gate = std::min(m_gate, int(m_spec.gates.size()) - 1);
        fillGates();
        emit changed();
    });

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
    for (QDoubleSpinBox* b : {m_towerSize, m_towerRise, m_buttressSpacing, m_ruin, m_missing, m_shellHoles})
        connect(b, &QDoubleSpinBox::valueChanged, this, changedHere);
    connect(m_rubble, &QCheckBox::toggled, this, changedHere);
    connect(m_ruinBox, &QGroupBox::toggled, this, [this, changedHere](bool on) {
        if (m_loading)
            return;
        if (on && m_ruin->value() <= 0 && m_missing->value() <= 0 && m_shellHoles->value() <= 0) {
            const QSignalBlocker a(m_ruin), b(m_missing), c(m_shellHoles);
            m_ruin->setValue(50);
            m_missing->setValue(m_spec.kind == BoundaryKind::Wall ? 10 : 0);
            m_shellHoles->setValue(m_spec.kind == BoundaryKind::Wall ? 2 : 0);
        }
        changedHere();
    });
    for (QComboBox* c : {m_towerShape, m_towerTop, m_gallery})
        connect(c, &QComboBox::currentIndexChanged, this, changedHere);
    for (QCheckBox* c : {m_towers, m_stairs, m_buttresses, m_outsideLeft})
        connect(c, &QCheckBox::toggled, this, changedHere);
    for (QDoubleSpinBox* b : {m_height, m_thickness, m_unitLength, m_unitHeight, m_joint, m_pierSpacing, m_parapet,
                              m_merlon, m_crenel, m_postSpacing, m_smallest})
        connect(b, &QDoubleSpinBox::valueChanged, this, changedHere);
    connect(m_rails, &QSpinBox::valueChanged, this, changedHere);
    connect(m_hedgeWidth, &QDoubleSpinBox::valueChanged, this, changedHere);
    connect(m_clipped, &QCheckBox::toggled, this, changedHere);
    for (QCheckBox* c : {m_closed, m_curved, m_mortar, m_piers, m_coping, m_battlements, m_base})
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
    connect(m_add, &QPushButton::toggled, this, [this](bool on) {
        if (on)
            setPlacingGate(false);
        emit addingChanged(on);
    });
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

bool BoundaryPanel::placingGate() const
{
    return m_addGate->isChecked();
}

void BoundaryPanel::setPlacingGate(bool on)
{
    m_addGate->setChecked(on);
}

void BoundaryPanel::selectGate(int index)
{
    m_gate = index;
    fillGates();
}

void BoundaryPanel::fillGates()
{
    const bool was = m_loading;
    m_loading = true;
    m_gateList->clear();
    for (const BoundaryGate& g : m_spec.gates)
        m_gateList->addItem(g.style == GateStyle::Gap ? tr("Gap, run %1, %2 mm wide").arg(g.segment + 1).arg(g.gate.width, 0, 'f', 0)
                            : tr("%1, run %2, %3 x %4 mm")
                                  .arg(g.style == GateStyle::Gate ? tr("Gate") : tr("Gateway"))
                                  .arg(g.segment + 1)
                                  .arg(g.gate.width, 0, 'f', 0)
                                  .arg(g.gate.height, 0, 'f', 0));
    if (m_gate >= int(m_spec.gates.size()))
        m_gate = -1;
    m_gateList->setCurrentRow(m_gate);
    m_loading = was;
    showGate();
}

void BoundaryPanel::showGate()
{
    const bool any = m_gate >= 0 && m_gate < int(m_spec.gates.size());
    m_gateDetails->setVisible(any);
    if (!any)
        return;
    const BoundaryGate& g = m_spec.gates[std::size_t(m_gate)];
    const bool was = m_loading;
    m_loading = true;
    m_gateStyle->setCurrentIndex(int(g.style));
    m_gatewayOnly->setVisible(g.style == GateStyle::Gateway);
    m_gateHeight->setEnabled(g.style != GateStyle::Gap);
    m_gateArch->setCurrentIndex(int(g.gate.arch));
    m_gateStones->setChecked(g.gate.voussoirs);
    m_gateLeft->setChecked(g.leftSide);
    m_gatePortcullis->setCurrentIndex(int(g.gate.portcullis));
    m_gateBridge->setCurrentIndex(int(g.gate.drawbridge));
    m_gateHinge->setCurrentIndex(int(g.gate.hinge));
    m_gateChains->setCurrentIndex(int(g.gate.chains));
    m_gateWidth->setValue(g.gate.width);
    m_gateHeight->setValue(g.gate.height);
    m_gateAlong->setValue(g.along);
    m_gateHingeRow->setVisible(g.gate.drawbridge == Drawbridge::Separate);
    m_gateChainsRow->setVisible(g.gate.drawbridge != Drawbridge::None);
    m_loading = was;
}

void BoundaryPanel::readGate()
{
    if (m_loading || m_gate < 0 || m_gate >= int(m_spec.gates.size()))
        return;
    BoundaryGate& g = m_spec.gates[std::size_t(m_gate)];
    g.style = GateStyle(m_gateStyle->currentIndex());
    g.gate.arch = ArchShape(m_gateArch->currentIndex());
    g.gate.voussoirs = m_gateStones->isChecked();
    g.leftSide = m_gateLeft->isChecked();
    g.gate.portcullis = Portcullis(m_gatePortcullis->currentIndex());
    g.gate.drawbridge = Drawbridge(m_gateBridge->currentIndex());
    g.gate.hinge = Hinge(m_gateHinge->currentIndex());
    g.gate.chains = Chains(m_gateChains->currentIndex());
    g.gate.width = m_gateWidth->value();
    g.gate.height = m_gateHeight->value();
    g.along = m_gateAlong->value();
    g = boundary::keptIn(m_spec, g);
    fillGates();
    emit changed();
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
    m_curved->setChecked(m_spec.curved);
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
    m_towers->setChecked(m_spec.towers);
    m_towerShape->setCurrentIndex(int(m_spec.towerShape));
    m_towerTop->setCurrentIndex(int(m_spec.towerTop));
    m_towerSize->setValue(m_spec.towerSize);
    m_towerRise->setValue(m_spec.towerRise);
    m_stairs->setChecked(m_spec.stairs);
    m_buttresses->setChecked(m_spec.buttresses);
    m_buttressSpacing->setValue(m_spec.buttressSpacing);
    m_outsideLeft->setChecked(m_spec.outsideLeft);
    m_gallery->setCurrentIndex(int(m_spec.gallery));
    m_ruinBox->setChecked(m_spec.ruin > 0 || m_spec.missing > 0 || m_spec.shellHoles > 0);
    m_ruin->setValue(m_spec.ruin);
    m_missing->setValue(m_spec.missing);
    m_shellHoles->setValue(m_spec.shellHoles);
    m_rubble->setChecked(m_spec.rubble);
    m_parapet->setValue(m_spec.parapetHeight);
    m_merlon->setValue(m_spec.merlonWidth);
    m_crenel->setValue(m_spec.crenelWidth);
    m_postSpacing->setValue(m_spec.postSpacing);
    m_rails->setValue(m_spec.rails);
    m_base->setChecked(m_spec.base);
    m_smallest->setValue(m_spec.smallest);
    // Gates on runs that are gone (a point taken out) go too.
    const int n = int(m_spec.points.size());
    const int runs = std::max(0, n - 1 + (m_spec.closed && n > 2 ? 1 : 0));
    std::erase_if(m_spec.gates, [runs](const BoundaryGate& g) { return g.segment < 0 || g.segment >= runs; });
    m_loading = false;
    fillGates();
    showKind();
}

void BoundaryPanel::readFields()
{
    m_spec.height = m_height->value();
    m_spec.closed = m_closed->isChecked();
    m_spec.curved = m_curved->isChecked();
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
    m_spec.towers = m_towers->isChecked();
    m_spec.towerShape = TowerShape(m_towerShape->currentIndex());
    m_spec.towerTop = TowerTop(m_towerTop->currentIndex());
    m_spec.towerSize = m_towerSize->value();
    m_spec.towerRise = m_towerRise->value();
    m_spec.stairs = m_stairs->isChecked();
    m_spec.buttresses = m_buttresses->isChecked();
    m_spec.buttressSpacing = m_buttressSpacing->value();
    m_spec.outsideLeft = m_outsideLeft->isChecked();
    m_spec.gallery = Gallery(m_gallery->currentIndex());
    const bool ruin = m_ruinBox->isChecked();
    m_spec.ruin = ruin ? m_ruin->value() : 0.0;
    m_spec.missing = ruin && m_spec.kind == BoundaryKind::Wall ? m_missing->value() : 0.0;
    m_spec.shellHoles = ruin && m_spec.kind == BoundaryKind::Wall ? int(std::lround(m_shellHoles->value())) : 0;
    m_spec.rubble = m_rubble->isChecked();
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
    // Openings in anything (slice 164): a wall's gateways or gaps, a fence's gates or gaps, a hedge's gaps.
    m_addGate->setText(wall ? tr("Add Gateway or Gap") : hedgeKind ? tr("Add Gap") : tr("Add Gate or Gap"));
    m_gatesHint->setText(wall ? tr("Click on the wall to put a gateway there (in a block of its own, as high as it needs); "
                                   "make it a gap or a gate below. Click one to pick it.")
                              : tr("Click on it to put an opening there (a fence: a gate; a hedge: a gap); make it a gap "
                                   "or a gate below. Click one to pick it."));
    if (auto* model = qobject_cast<QStandardItemModel*>(m_gateStyle->model()))
        model->item(0)->setEnabled(wall);  // (only a wall has gateways)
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
    m_castle->setVisible(m_spec.kind == BoundaryKind::Wall);
    m_ruinBox->setVisible(m_spec.kind != BoundaryKind::Hedge);
    for (QWidget* w : std::initializer_list<QWidget*>{m_missing, m_shellHoles, m_rubble})
        w->setEnabled(m_ruinBox->isChecked() && m_spec.kind == BoundaryKind::Wall);
    m_towerFields->setVisible(m_spec.towers);
    m_buttressSpacing->setEnabled(m_spec.buttresses);
    m_coping->setEnabled(!m_spec.battlements);
    const bool railed = m_spec.kind == BoundaryKind::PostRail || m_spec.kind == BoundaryKind::BarbedWire ||
                        m_spec.kind == BoundaryKind::Ranch;
    m_railsLabel->setText(m_spec.kind == BoundaryKind::BarbedWire ? tr("Strands:")
                          : m_spec.kind == BoundaryKind::Ranch    ? tr("Boards:")
                                                                  : tr("Rails:"));
    m_railsLabel->setVisible(railed);
    m_rails->setVisible(railed);
    m_postSpacing->setEnabled(m_spec.kind != BoundaryKind::Palisade);  // (a palisade: its logs side by side)
    m_closed->setEnabled(m_spec.points.size() >= 3);
    m_curved->setEnabled(m_spec.points.size() >= 3 || (m_spec.closed && m_spec.points.size() >= 3));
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
