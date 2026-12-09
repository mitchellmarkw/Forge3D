// SPDX-License-Identifier: GPL-3.0-or-later
#include "BuildingPanel.h"

#include "forge/core/Building.h"

#include <QAbstractSpinBox>
#include <QCheckBox>
#include <QEvent>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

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
QWidget* labelled(const QString& text, QWidget* field)
{
    auto* w = new QWidget;
    auto* column = new QVBoxLayout(w);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(new QLabel(text));
    column->addWidget(field);
    return w;
}

}  // namespace

BuildingPanel::BuildingPanel(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    m_title = new QLabel;
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    layout->addWidget(m_title);
    layout->addWidget(wrapped(tr("Sizes are real-world (millimetres); the building is made at the model scale.")));

    const QString real = tr(" mm");
    // The walls.
    auto* wallsBox = new QGroupBox(tr("Walls"));
    auto* walls = new QVBoxLayout(wallsBox);
    m_shape = new QComboBox;
    for (BuildingShape s : {BuildingShape::Rectangle, BuildingShape::L, BuildingShape::T, BuildingShape::U,
                            BuildingShape::Courtyard, BuildingShape::Drawn})
        m_shape->addItem(tr(building::title(s)));
    m_shape->setToolTip(tr("The building's footprint. Drag the orange posts at its corners in the view to size it "
                           "and its wings; or draw your own"));
    walls->addWidget(labelled(tr("Shape:"), m_shape));
    // Drawing its outline (slice 137).
    m_drawFields = new QWidget;
    auto* drawLayout = new QVBoxLayout(m_drawFields);
    drawLayout->setContentsMargins(0, 0, 0, 0);
    m_drawStyle = new QComboBox;
    m_drawStyle->addItems({tr("Corners (straight walls)"), tr("Corners and curves"), tr("Freehand")});
    m_drawStyle->setToolTip(tr("Corners: click each corner. Corners and curves: the same, then drag the round handle "
                               "in a wall's middle to bend it. Freehand: hold the button down and draw round"));
    m_drawStyle->setCurrentIndex(std::clamp(preferences().value(QStringLiteral("building/drawStyle"), 0).toInt(), 0, 2));
    drawLayout->addWidget(labelled(tr("Draw with:"), m_drawStyle));
    m_draw = new QPushButton(tr("Draw Outline"));
    m_draw->setCheckable(true);
    m_draw->setToolTip(tr("Draw a new outline on the plate (it replaces this one)"));
    drawLayout->addWidget(m_draw);
    m_drawHelp = wrapped({});
    drawLayout->addWidget(m_drawHelp);
    m_removeCorner = new QPushButton(tr("Remove Corner"));
    m_removeCorner->setToolTip(tr("Take out the corner picked in the view (Delete does too)"));
    m_removeCorner->setEnabled(false);
    drawLayout->addWidget(m_removeCorner);
    walls->addWidget(m_drawFields);
    m_material = new QComboBox;
    for (WallMaterial m : {WallMaterial::Brick, WallMaterial::Stone, WallMaterial::Logs, WallMaterial::Planks,
                           WallMaterial::RoughStone, WallMaterial::Fieldstone, WallMaterial::Timbered, WallMaterial::Rendered,
                           WallMaterial::ConcreteBlock})
        m_material->addItem(tr(building::title(m)));
    m_material->setToolTip(tr("What the walls are built of. Choosing one sets its usual sizes (a standard brick is "
                              "194 x 92 x 57 mm)"));
    walls->addWidget(labelled(tr("Material:"), m_material));
    auto* wallForm = new QFormLayout;
    m_width = spin(500, 200000, 0, 100, real, tr("The building's width outside, left to right (front wall)"));
    m_widthLabel = new QLabel(tr("Width:"));
    wallForm->addRow(m_widthLabel, m_width);
    m_depth = spin(500, 200000, 0, 100, real, tr("The building's depth outside, front to back"));
    m_depthLabel = new QLabel(tr("Depth:"));
    wallForm->addRow(m_depthLabel, m_depth);
    m_height = spin(300, 100000, 0, 100, real, tr("The walls' height, to where the roof sits"));
    wallForm->addRow(tr("Wall height:"), m_height);
    m_thickness = spin(20, 3000, 0, 10, real, tr("How thick the walls are"));
    m_thicknessLabel = new QLabel(tr("Wall thickness:"));
    wallForm->addRow(m_thicknessLabel, m_thickness);
    walls->addLayout(wallForm);
    m_wingFields = new QWidget;
    auto* wingForm = new QFormLayout(m_wingFields);
    wingForm->setContentsMargins(0, 0, 0, 0);
    m_wingDepth = spin(100, 200000, 0, 100, real, {});
    m_wingDepthLabel = new QLabel;
    wingForm->addRow(m_wingDepthLabel, m_wingDepth);
    m_wingWidth = spin(100, 200000, 0, 100, real, {});
    m_wingWidthLabel = new QLabel;
    wingForm->addRow(m_wingWidthLabel, m_wingWidth);
    wingForm->addRow(wrapped(tr("Or drag the orange posts at the corners in the view.")));
    walls->addWidget(m_wingFields);
    m_playset = new QCheckBox(tr("Open back (playset)"));
    m_playset->setToolTip(tr("The walls at the back left off, to play with it from behind; a floor at each storey, "
                             "each its own piece, slides in from the back onto ledges along the walls"));
    walls->addWidget(m_playset);
    m_playFields = new QWidget;
    auto* playForm = new QFormLayout(m_playFields);
    playForm->setContentsMargins(0, 0, 0, 0);
    m_playStorey = spin(1500, 20000, 0, 100, real, tr("Floor to floor. A floor needs the walls at least one and a half "
                                                       "storeys high"));
    m_playStoreyLabel = new QLabel(tr("Storey height:"));
    playForm->addRow(m_playStoreyLabel, m_playStorey);
    walls->addWidget(m_playFields);
    m_floor = new QCheckBox(tr("Floor"));
    m_floor->setToolTip(tr("A floor inside at the foot, part of the walls (out to the open back, on a playset)"));
    walls->addWidget(m_floor);
    m_floorMaterial = new QComboBox;
    for (FloorMaterial f : {FloorMaterial::Planks, FloorMaterial::Stone, FloorMaterial::RoughStone, FloorMaterial::Fieldstone,
                            FloorMaterial::Brick, FloorMaterial::Smooth})
        m_floorMaterial->addItem(tr(building::title(f)));
    m_floorMaterial->setToolTip(tr("What the floor's laid as: its joints engraved in its top"));
    m_floorRow = labelled(tr("Floor material:"), m_floorMaterial);
    walls->addWidget(m_floorRow);
    connect(m_floorMaterial, &QComboBox::currentIndexChanged, this, [this] {
        if (m_loading)
            return;
        readFields();
        emit changed();
    });
    layout->addWidget(wallsBox);

    // Their units.
    m_unitsBox = new QGroupBox(tr("Bricks"));
    auto* unitForm = new QFormLayout(m_unitsBox);
    m_unitLength = spin(20, 5000, 0, 5, real, {});
    m_unitLengthLabel = new QLabel;
    unitForm->addRow(m_unitLengthLabel, m_unitLength);
    m_unitHeight = spin(10, 2000, 0, 5, real, {});
    m_unitHeightLabel = new QLabel;
    unitForm->addRow(m_unitHeightLabel, m_unitHeight);
    m_mortar = new QCheckBox(tr("Mortar between them (set back from the face)"));
    m_mortar->setToolTip(tr("With mortar: the units are spaced by the joint, the mortar set back. Without: laid tight, "
                            "the joints shown as fine lines"));
    unitForm->addRow(m_mortar);
    m_joint = spin(1, 100, 0, 1, real, tr("The mortar joint's width (widened if it's too fine to print)"));
    m_jointLabel = new QLabel(tr("Joint:"));
    unitForm->addRow(m_jointLabel, m_joint);
    m_quoins = new QCheckBox(tr("Stone quoins at the corners"));  // slice 166
    m_quoins->setToolTip(tr("Dressed stones up the outside corners, long and short in turn, standing out of the render"));
    unitForm->addRow(m_quoins);
    layout->addWidget(m_unitsBox);

    // A timber frame (slice 152).
    m_timberBox = new QGroupBox(tr("Timber frame"));
    auto* timber = new QVBoxLayout(m_timberBox);
    m_timberPattern = new QComboBox;
    for (TimberPattern t : {TimberPattern::Square, TimberPattern::Close, TimberPattern::Braced, TimberPattern::Crossed})
        m_timberPattern->addItem(tr(building::title(t)));
    m_timberPattern->setToolTip(tr("Square panels: posts and a middle rail. Close studding: upright studs close together. "
                                   "Braced: a brace in each end panel. Crossed: a St Andrew's cross in each lower panel"));
    timber->addWidget(labelled(tr("Pattern:"), m_timberPattern));
    auto* timberForm = new QFormLayout;
    timberForm->setContentsMargins(0, 0, 0, 0);
    m_timberSpacing = spin(300, 6000, 0, 100, real, tr("How far apart the posts are (evened out along each wall)"));
    timberForm->addRow(tr("Posts apart:"), m_timberSpacing);
    m_jetty = spin(0, 1500, 0, 50, real, tr("How far each storey above the first stands out past the one below (0: none)"));
    timberForm->addRow(tr("Jetty (each storey out):"), m_jetty);
    timber->addLayout(timberForm);
    m_jettySides = new QComboBox;
    for (JettySides j : {JettySides::Front, JettySides::FrontAndBack, JettySides::AllRound})
        m_jettySides->addItem(tr(building::title(j)));
    m_jettySides->setToolTip(tr("Which outside walls' upper storeys jetty out"));
    m_jettySidesRow = labelled(tr("Jettied on:"), m_jettySides);
    timber->addWidget(m_jettySidesRow);
    m_storeysNote = wrapped({});
    timber->addWidget(m_storeysNote);
    for (QComboBox* c : {m_timberPattern, m_jettySides})
        connect(c, &QComboBox::currentIndexChanged, this, [this] {
            if (m_loading)
                return;
            readFields();
            showMaterial();
            emit changed();
        });
    layout->addWidget(m_timberBox);

    // A ruin (slice 156).
    m_ruinBox = new QGroupBox(tr("Ruin"));
    m_ruinBox->setCheckable(true);
    m_ruinBox->setChecked(false);
    m_ruinBox->setToolTip(tr("Make it a ruin: its walls broken down, bricks or stones missing, shell holes, rubble at its foot"));
    auto* ruinForm = new QFormLayout(m_ruinBox);
    m_ruin = spin(0, 100, 0, 5, tr(" %"), tr("How far the walls' tops are broken down, at the most (jagged, deeper in some places "
                                            "than others); a broken-down ruin has no roof"));
    ruinForm->addRow(tr("Broken down:"), m_ruin);
    m_missing = spin(0, 100, 0, 5, tr(" %"), tr("How many bricks or stones are missing (more of them higher up): brick or "
                                               "stone walls"));
    ruinForm->addRow(tr("Bricks missing:"), m_missing);
    m_shellHoles = spin(0, 30, 0, 1, QString(), tr("Holes blasted in the walls: some partway in, some right through"));
    ruinForm->addRow(tr("Shell holes:"), m_shellHoles);
    m_rubble = new QCheckBox(tr("Rubble at the foot of the walls"));
    m_rubble->setToolTip(tr("Low heaps of fallen bricks or stones against the walls, outside and in"));
    ruinForm->addRow(m_rubble);
    layout->addWidget(m_ruinBox);
    connect(m_ruinBox, &QGroupBox::toggled, this, [this](bool on) {
        if (m_loading)
            return;
        if (on && m_ruin->value() <= 0 && m_missing->value() <= 0 && m_shellHoles->value() <= 0) {
            const QSignalBlocker a(m_ruin), b(m_missing), c(m_shellHoles);
            m_ruin->setValue(50);
            m_missing->setValue(10);
            m_shellHoles->setValue(2);
        }
        readFields();
        showMaterial();
        emit changed();
    });
    connect(m_rubble, &QCheckBox::toggled, this, [this] {
        if (m_loading)
            return;
        readFields();
        emit changed();
    });

    // The roof.
    auto* roofBox = new QGroupBox(tr("Roof"));
    auto* roofLayout = new QVBoxLayout(roofBox);
    m_roof = new QComboBox;
    for (RoofKind r : {RoofKind::None, RoofKind::Flat, RoofKind::Gable, RoofKind::Hip, RoofKind::LeanTo, RoofKind::Sawtooth,
                       RoofKind::Dome})
        m_roof->addItem(tr(building::title(r)));
    m_roof->setToolTip(tr("Gable: two slopes, the ridge along the longer side. Hip: four slopes. Lean-to: one slope, "
                          "falling to the front. Sawtooth: a row of lean-tos across the depth, each glazed in its upright "
                          "back. Dome: on a flat roof, its shape set by the pitch (45°: a half sphere)"));
    roofLayout->addWidget(labelled(tr("Roof:"), m_roof));
    m_covering = new QComboBox;
    for (RoofCovering c : {RoofCovering::Plain, RoofCovering::Thatch, RoofCovering::Tiles, RoofCovering::Slates, RoofCovering::Metal})
        m_covering->addItem(tr(building::title(c)));
    m_covering->setToolTip(tr("What the sloping roof, and the towers' cones, are covered in. Thatch: thick, laid in "
                              "courses, rounded at the eaves and ridge, the straw running down the slope. Clay tiles "
                              "and slates: in courses, each lapping the one below, the joints staggered, a capping along "
                              "the ridge. Corrugated metal: sheets of waves running down the slope"));
    m_coveringRow = labelled(tr("Covering:"), m_covering);
    roofLayout->addWidget(m_coveringRow);
    connect(m_covering, &QComboBox::currentIndexChanged, this, [this] {
        if (m_loading)
            return;
        readFields();
        emit changed();
    });
    m_roofDetails = new QWidget;
    auto* roofForm = new QFormLayout(m_roofDetails);
    roofForm->setContentsMargins(0, 0, 0, 0);
    m_pitch = spin(5, 75, 0, 5, tr("°"), tr("How steep the slopes are"));
    roofForm->addRow(tr("Pitch:"), m_pitch);
    m_overhang = spin(0, 3000, 0, 50, real, tr("How far the roof reaches past the walls, all round"));
    roofForm->addRow(tr("Overhang:"), m_overhang);
    m_roofSeparate = new QCheckBox(tr("The roof its own shape (it lifts off)"));
    m_roofSeparate->setToolTip(tr("Printed apart and set on; lift it off to see or furnish inside"));
    roofForm->addRow(m_roofSeparate);
    m_bellCote = new QCheckBox(tr("A bell cote on the front gable"));  // slice 167
    m_bellCote->setToolTip(tr("A stone bell cote standing up out of the gable, a bell hung in its pointed opening (a gable "
                              "roof on a rectangular building)"));
    roofForm->addRow(m_bellCote);
    roofLayout->addWidget(m_roofDetails);
    layout->addWidget(roofBox);

    // Battlements and towers (slice 117).
    auto* castleBox = new QGroupBox(tr("Battlements and towers"));
    auto* castle = new QVBoxLayout(castleBox);
    m_battlements = new QCheckBox(tr("Battlements along the wall tops"));
    m_battlements->setToolTip(tr("The walls carried up past the roof as a notched parapet; the roof sits inside it"));
    castle->addWidget(m_battlements);
    m_parapetFields = new QWidget;
    auto* parapetForm = new QFormLayout(m_parapetFields);
    parapetForm->setContentsMargins(0, 0, 0, 0);
    m_parapet = spin(300, 5000, 0, 50, real, tr("How high the parapet stands above the roof (the walkway)"));
    parapetForm->addRow(tr("Parapet height:"), m_parapet);
    m_merlon = spin(100, 10000, 0, 50, real, tr("The raised parts' width"));
    parapetForm->addRow(tr("Merlon width:"), m_merlon);
    m_crenel = spin(100, 10000, 0, 50, real, tr("The gaps' width (stretched a little to fit each wall)"));
    parapetForm->addRow(tr("Crenel width:"), m_crenel);
    castle->addWidget(m_parapetFields);
    // Slice 150.
    m_gallery = new QComboBox;
    m_gallery->addItems({tr("Nothing"), tr("Machicolations (a corbelled ledge, slots in its floor)"),
                         tr("Hoardings (a timber gallery, roofed)")});
    m_gallery->setToolTip(tr("Built out round the battlements, the walls' and the battlemented towers'"));
    m_galleryRow = labelled(tr("Over the battlements:"), m_gallery);
    castle->addWidget(m_galleryRow);
    connect(m_gallery, &QComboBox::currentIndexChanged, this, [this] {
        if (m_loading)
            return;
        readFields();
        emit changed();
    });
    m_addTower = new QPushButton(tr("Add Tower"));
    m_addTower->setCheckable(true);
    m_addTower->setToolTip(tr("Then click a corner's post or a wall: the tower goes there"));
    castle->addWidget(m_addTower);
    castle->addWidget(wrapped(tr("Click a corner's post or a wall to put it there (or near: it snaps). Drag a tower "
                                 "to move it.")));
    m_towers = new QListWidget;
    m_towers->setMaximumHeight(90);
    castle->addWidget(m_towers);
    m_towerDetails = new QWidget;
    auto* towerLayout = new QVBoxLayout(m_towerDetails);
    towerLayout->setContentsMargins(0, 0, 0, 0);
    m_towerShape = new QComboBox;
    for (TowerShape t : {TowerShape::Round, TowerShape::Square, TowerShape::Hexagonal, TowerShape::Octagonal})
        m_towerShape->addItem(tr(building::title(t)));
    towerLayout->addWidget(labelled(tr("Tower shape:"), m_towerShape));
    auto* towerForm = new QFormLayout;
    m_towerSize = spin(100, 50000, 0, 100, real, tr("Across the tower"));
    towerForm->addRow(tr("Across:"), m_towerSize);
    m_towerHeight = spin(1000, 200000, 0, 100, real, tr("To its top (its walkway, under battlements)"));
    towerForm->addRow(tr("Height:"), m_towerHeight);
    towerLayout->addLayout(towerForm);
    m_towerTop = new QComboBox;
    for (TowerTop t : {TowerTop::Flat, TowerTop::Battlements, TowerTop::Roof})
        m_towerTop->addItem(tr(building::title(t)));
    m_towerTop->setToolTip(tr("A round tower's roof is a cone, a square one's a pyramid"));
    towerLayout->addWidget(labelled(tr("Top:"), m_towerTop));
    m_towerMaterial = new QComboBox;
    m_towerMaterial->addItem(tr("Same as the building"));
    for (WallMaterial m : {WallMaterial::Brick, WallMaterial::Stone, WallMaterial::Logs, WallMaterial::Planks,
                           WallMaterial::RoughStone, WallMaterial::Fieldstone})
        m_towerMaterial->addItem(tr(building::title(m)));
    m_towerMaterial->setToolTip(tr("The tower's own wall material, in that material's usual sizes (logs and planks: "
                                   "plain)"));
    towerLayout->addWidget(labelled(tr("Tower material:"), m_towerMaterial));
    m_towerHollow = new QCheckBox(tr("Hollow (to see inside)"));
    m_towerHollow->setToolTip(tr("Its doors, windows and slits go right through; its roof or walkway lifts off"));
    towerLayout->addWidget(m_towerHollow);
    m_towerInside = new QWidget;
    auto* inside = new QVBoxLayout(m_towerInside);
    inside->setContentsMargins(0, 0, 0, 0);
    m_towerPlayset = new QCheckBox(tr("Open back (playset)"));
    m_towerPlayset->setToolTip(tr("Its back half cut away down the middle, to play with it from behind. Floors slide "
                                  "in from the back onto ledges; a spiral stair goes back and forth along the front half"));
    inside->addWidget(m_towerPlayset);
    m_towerFloors = new QComboBox;
    for (TowerFloors f : {TowerFloors::Open, TowerFloors::DropIn})
        m_towerFloors->addItem(tr(building::title(f)));
    m_towerFloors->setToolTip(tr("Open to the top, or a floor at each storey (and the walkway): each its own piece, "
                                 "standing on legs on the one below, dropped in from the top in turn"));
    inside->addWidget(labelled(tr("Floors:"), m_towerFloors));
    m_towerStairs = new QComboBox;
    for (TowerStairs st : {TowerStairs::Spiral, TowerStairs::Ladders, TowerStairs::Hatches})
        m_towerStairs->addItem(tr(building::title(st)));
    m_towerStairs->setToolTip(tr("A spiral stair up the inside wall (the floors fill its middle), ladders up through "
                                 "hatches (each on the floor below), or just the hatches"));
    m_towerStairsRow = labelled(tr("Between floors:"), m_towerStairs);
    inside->addWidget(m_towerStairsRow);
    auto* storeyForm = new QFormLayout;
    storeyForm->setContentsMargins(0, 0, 0, 0);
    m_towerStorey = spin(1500, 20000, 0, 100, real, tr("Floor to floor"));
    storeyForm->addRow(tr("Storey height:"), m_towerStorey);
    inside->addLayout(storeyForm);
    towerLayout->addWidget(m_towerInside);
    auto* removeTower = new QPushButton(tr("Remove Tower"));
    towerLayout->addWidget(removeTower);
    castle->addWidget(m_towerDetails);
    layout->addWidget(castleBox);

    // Doors and windows.
    auto* openBox = new QGroupBox(tr("Doors and windows"));
    auto* open = new QVBoxLayout(openBox);
    auto* buttons = new QHBoxLayout;
    m_addDoor = new QPushButton(tr("Add Door"));
    m_addDoor->setCheckable(true);
    m_addDoor->setToolTip(tr("Then click on a wall or a tower where the door goes"));
    m_addWindow = new QPushButton(tr("Add Window"));
    m_addWindow->setCheckable(true);
    m_addWindow->setToolTip(tr("Then click on a wall or a tower where the window goes"));
    buttons->addWidget(m_addDoor);
    buttons->addWidget(m_addWindow);
    m_addSlit = new QPushButton(tr("Add Slit"));
    m_addSlit->setCheckable(true);
    m_addSlit->setToolTip(tr("An arrow slit: then click on a wall or a tower where it goes"));
    buttons->addWidget(m_addSlit);
    open->addLayout(buttons);
    auto* trade = new QHBoxLayout;  // slice 166
    m_addShop = new QPushButton(tr("Add Shop Front"));
    m_addShop->setCheckable(true);
    m_addShop->setToolTip(tr("A wide shop window from the ground, a stall riser under it, pilasters either side and a "
                             "fascia (sign board) over it: then click on a wall where it goes"));
    m_addLoading = new QPushButton(tr("Add Loading Door"));
    m_addLoading->setCheckable(true);
    m_addLoading->setToolTip(tr("Double doors up on an upper floor with a hoist beam over them, as on a warehouse or mill: "
                                "then click on a wall where it goes"));
    trade->addWidget(m_addShop);
    trade->addWidget(m_addLoading);
    open->addLayout(trade);
    auto* gates = new QHBoxLayout;
    m_addGateway = new QPushButton(tr("Add Gateway"));
    m_addGateway->setCheckable(true);
    m_addGateway->setToolTip(tr("A big arched way in, from the ground: then click on a wall where it goes"));
    gates->addWidget(m_addGateway);
    auto* gatehouse = new QPushButton(tr("Make a Gatehouse"));
    gatehouse->setToolTip(tr("Start again as a gatehouse: a tall stone block with a gateway right through it "
                             "(portcullis down) and round towers at its front corners. Change any of it after"));
    gates->addWidget(gatehouse);
    open->addLayout(gates);
    auto* chapelButton = new QPushButton(tr("Make a Chapel"));  // slice 167
    chapelButton->setToolTip(tr("Start again as a chapel: a stone nave with its gable to the front, a pointed doorway, "
                                "tall pointed windows down its sides, a big one at the back, and a bell cote. Change "
                                "any of it after"));
    open->addWidget(chapelButton);
    m_addDormer = new QPushButton(tr("Add Dormer"));
    m_addDormer->setCheckable(true);
    m_addDormer->setToolTip(tr("A gabled dormer with a window, standing out of the roof's slope: then click on the "
                               "wall the roof slopes up from, where it goes (a gable or hip roof)"));
    open->addWidget(m_addDormer);
    m_placeHint = wrapped(tr("Click on a wall or a tower to put it there (a dormer: on the wall below it). Click one to "
                             "pick it; drag it to move it."));
    open->addWidget(m_placeHint);
    m_openings = new QListWidget;
    m_openings->setMaximumHeight(110);
    open->addWidget(m_openings);
    m_openingDetails = new QWidget;
    auto* openForm = new QFormLayout(m_openingDetails);
    openForm->setContentsMargins(0, 0, 0, 0);
    m_openKind = new QComboBox;
    for (OpeningKind k : {OpeningKind::Door, OpeningKind::Window, OpeningKind::ArrowSlit, OpeningKind::CrossSlit, OpeningKind::Gateway,
                          OpeningKind::Dormer, OpeningKind::ShopFront, OpeningKind::LoadingDoor})
        m_openKind->addItem(tr(building::title(k)));
    m_openKind->setToolTip(tr("What it is: a door (from the floor), a window (frame, sill and bars), a slit "
                              "(narrow outside, splayed wide inside; a cross slit has a bar across) or a gateway "
                              "(a big arch from the ground, maybe right through, maybe with a portcullis)"));
    openForm->addRow(labelled(tr("Kind:"), m_openKind));
    m_arch = new QComboBox;
    for (ArchShape a : {ArchShape::Flat, ArchShape::Round, ArchShape::Pointed, ArchShape::Segmental})
        m_arch->addItem(tr(building::title(a)));
    m_arch->setToolTip(tr("Its top: flat under a lintel, or an arch. Its height is to the top of the arch"));
    m_archRow = labelled(tr("Top:"), m_arch);
    openForm->addRow(m_archRow);
    m_fit = new QComboBox;
    for (WindowFit f : {WindowFit::FrameAndBars, WindowFit::FrameOnly, WindowFit::Opening})
        m_fit->addItem(tr(building::title(f)));
    m_fit->setToolTip(tr("Its frame with the bars across it (the stiles and rails), the frame and sill without the "
                         "bars, or just the hole in the wall"));
    m_fitRow = labelled(tr("Window:"), m_fit);
    openForm->addRow(m_fitRow);
    m_porch = new QComboBox;
    for (PorchKind p : {PorchKind::None, PorchKind::Hood, PorchKind::Gabled})
        m_porch->addItem(tr(building::title(p)));
    m_porch->setToolTip(tr("Over the door: nothing; a lean-to hood on two brackets; or a gabled porch on two posts"));
    m_porchRow = labelled(tr("Porch:"), m_porch);
    openForm->addRow(m_porchRow);
    m_voussoirs = new QCheckBox(tr("Arch stones round it (voussoirs, a keystone)"));
    m_voussoirs->setToolTip(tr("Wedge stones fanned round its top, standing a little proud of the wall"));
    openForm->addRow(m_voussoirs);
    m_passage = new QCheckBox(tr("Passage right through to the far wall"));
    m_passage->setToolTip(tr("A vaulted passage from this wall straight through to the wall opposite, which it "
                             "opens too (a gatehouse's)"));
    openForm->addRow(m_passage);
    m_portcullis = new QComboBox;
    for (Portcullis p : {Portcullis::None, Portcullis::Raised, Portcullis::Lowered, Portcullis::Separate})
        m_portcullis->addItem(tr(building::title(p)));
    m_portcullis->setToolTip(tr("A spiked grid of bars across the gateway: fixed raised or lowered, or its own "
                                "piece in a slot up through the wall's top, to slide up and down after printing"));
    m_portcullisRow = labelled(tr("Portcullis:"), m_portcullis);
    openForm->addRow(m_portcullisRow);
    m_drawbridge = new QComboBox;
    for (Drawbridge d : {Drawbridge::None, Drawbridge::Down, Drawbridge::Up, Drawbridge::Separate})
        m_drawbridge->addItem(tr(building::title(d)));
    m_drawbridge->setToolTip(tr("A planked bridge as long as the gateway's tall, hinged at its foot: fixed down "
                                "(lying out in front) or up (closing the gateway), or its own piece, to raise and "
                                "lower after printing"));
    m_drawbridgeRow = labelled(tr("Drawbridge:"), m_drawbridge);
    openForm->addRow(m_drawbridgeRow);
    m_hinge = new QComboBox;
    for (Hinge h : {Hinge::FilamentPin, Hinge::PrintedPin, Hinge::SnapPegs})
        m_hinge->addItem(tr(building::title(h)));
    m_hinge->setToolTip(tr("What its hinge turns on: a length of 1.75 mm filament or wire pushed through; a "
                           "printed pin (its own piece); or pegs on the bridge snapped into the wall's sockets"));
    m_hingeRow = labelled(tr("Hinge:"), m_hinge);
    openForm->addRow(m_hingeRow);
    m_chains = new QComboBox;
    for (Chains c : {Chains::None, Chains::Holes, Chains::Modelled})
        m_chains->addItem(tr(building::title(c)));
    m_chains->setToolTip(tr("Chains to raise it by: holes through the bridge's far end and the wall above the "
                            "gateway, for real chain or thread; or modelled links (a fixed bridge's only)"));
    m_chainsRow = labelled(tr("Chains:"), m_chains);
    openForm->addRow(m_chainsRow);
    m_openWidth = spin(100, 20000, 0, 50, real, tr("The opening's width"));
    openForm->addRow(tr("Width:"), m_openWidth);
    m_openHeight = spin(100, 20000, 0, 50, real, tr("The opening's height"));
    openForm->addRow(tr("Height:"), m_openHeight);
    m_sill = spin(0, 20000, 0, 50, real, tr("How high the window's bottom is off the floor"));
    m_sillLabel = new QLabel(tr("Sill height:"));
    openForm->addRow(m_sillLabel, m_sill);
    auto* remove = new QPushButton(tr("Remove"));
    remove->setToolTip(tr("Take the picked door or window out (Delete)"));
    openForm->addRow(remove);
    open->addWidget(m_openingDetails);
    layout->addWidget(openBox);

    auto* printForm = new QFormLayout;
    m_smallest = spin(0.05, 2.0, 2, 0.05, tr(" mm"),
                      tr("The finest detail your printer makes (a nozzle's width, or about 0.1 mm on a resin "
                         "printer): mortar lines finer than this are widened, units too small are left plain"));
    printForm->addRow(tr("Smallest detail:"), m_smallest);
    layout->addLayout(printForm);

    m_size = wrapped({});
    layout->addWidget(m_size);
    m_notes = wrapped({});
    m_notes->setStyleSheet(QStringLiteral("color: #a06000;"));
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

    // Any field: the description again.
    for (QDoubleSpinBox* b : {m_width, m_depth, m_height, m_thickness, m_unitLength, m_unitHeight, m_joint, m_pitch,
                              m_overhang, m_smallest, m_wingDepth, m_wingWidth, m_parapet, m_merlon, m_crenel,
                              m_playStorey, m_timberSpacing, m_jetty, m_ruin, m_missing, m_shellHoles})
        connect(b, &QDoubleSpinBox::valueChanged, this, [this] {
            if (m_loading)
                return;
            readFields();
            emit changed();
        });
    for (QDoubleSpinBox* b : {m_jetty, m_playStorey, m_height})  // (the storeys and jetty note)
        connect(b, &QDoubleSpinBox::valueChanged, this, [this] {
            if (!m_loading)
                showMaterial();
        });
    for (QCheckBox* c : {m_mortar, m_quoins, m_roofSeparate, m_bellCote, m_playset, m_floor})
        connect(c, &QCheckBox::toggled, this, [this] {
            if (m_loading)
                return;
            readFields();
            showMaterial();
            emit changed();
        });
    connect(m_roof, &QComboBox::currentIndexChanged, this, [this] {
        if (m_loading)
            return;
        // (slice 155) A pitch that suits the new shape: lean-tos and sawtooths shallow; a dome a
        // half sphere.
        const auto kind = RoofKind(m_roof->currentIndex());
        const QSignalBlocker quiet(m_pitch);
        if (kind == RoofKind::LeanTo && m_pitch->value() > 30)
            m_pitch->setValue(20);
        else if (kind == RoofKind::Sawtooth && m_pitch->value() > 35)
            m_pitch->setValue(25);
        else if (kind == RoofKind::Dome && m_spec.roof != RoofKind::Dome)
            m_pitch->setValue(45);
        readFields();
        showMaterial();
        emit changed();
    });
    connect(m_draw, &QPushButton::toggled, this, [this](bool on) {
        showMaterial();
        if (!m_loading)
            emit drawRequested(on);
    });
    connect(m_removeCorner, &QPushButton::clicked, this, [this] { emit removeCornerRequested(); });
    connect(m_drawStyle, &QComboBox::currentIndexChanged, this, [this](int i) {
        preferences().setValue(QStringLiteral("building/drawStyle"), i);
        showMaterial();
        emit drawStyleChanged();
    });
    connect(m_shape, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_loading)
            return;
        readFields();
        m_spec = building::withShape(m_spec, BuildingShape(i));  // its usual wings; doors and windows go
        m_selected = -1;
        load();
        emit changed();
        emit selectionChanged(-1);
    });
    connect(m_material, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_loading)
            return;
        readFields();
        m_spec = building::defaults(WallMaterial(i), m_spec);  // its usual sizes
        load();
        emit changed();
    });
    connect(m_battlements, &QCheckBox::toggled, this, [this] {
        if (m_loading)
            return;
        readFields();
        showParapet();
        emit changed();
    });
    connect(m_addTower, &QPushButton::clicked, this, [this](bool on) {
        setPlacing(on ? kPlaceTower : -1);
        emit placeRequested(on ? kPlaceTower : -1);
    });
    connect(m_towers, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_loading)
            return;
        m_tower = row;
        showTower();
        emit towerSelectionChanged(row);
    });
    const auto towerEdited = [this] {
        if (m_loading || m_tower < 0 || m_tower >= int(m_spec.towers.size()))
            return;
        BuildingTower& t = m_spec.towers[std::size_t(m_tower)];
        t.shape = TowerShape(m_towerShape->currentIndex());
        t.size = std::max(m_towerSize->value(), 2.5 * (m_spec.material == WallMaterial::Logs ? m_spec.unitHeight : m_spec.wallThickness));
        t.height = m_towerHeight->value();
        t.top = TowerTop(m_towerTop->currentIndex());
        const int mi = m_towerMaterial->currentIndex();
        t.material = mi <= 0 ? std::nullopt : std::optional<WallMaterial>(WallMaterial(mi - 1));
        t.hollow = m_towerHollow->isChecked();
        t.floors = TowerFloors(m_towerFloors->currentIndex());
        t.stairs = TowerStairs(m_towerStairs->currentIndex());
        t.storey = m_towerStorey->value();
        t.playset = m_towerPlayset->isChecked();
        fillTowers();
        showParapet();
        emit changed();
    };
    for (QDoubleSpinBox* b : {m_towerSize, m_towerHeight, m_towerStorey})
        connect(b, &QDoubleSpinBox::valueChanged, this, towerEdited);
    for (QComboBox* c : {m_towerShape, m_towerTop, m_towerMaterial, m_towerFloors, m_towerStairs})
        connect(c, &QComboBox::currentIndexChanged, this, towerEdited);
    connect(m_towerHollow, &QCheckBox::toggled, this, towerEdited);
    connect(m_towerPlayset, &QCheckBox::toggled, this, towerEdited);
    connect(removeTower, &QPushButton::clicked, this, [this] {
        if (m_tower < 0 || m_tower >= int(m_spec.towers.size()))
            return;
        m_spec = building::withoutTower(m_spec, std::size_t(m_tower));  // its doors and windows too
        m_tower = std::min(m_tower, int(m_spec.towers.size()) - 1);
        m_selected = -1;
        fillTowers();
        fillOpenings();
        showParapet();
        emit changed();
        emit towerSelectionChanged(m_tower);
    });
    connect(m_addDoor, &QPushButton::clicked, this, [this](bool on) {
        setPlacing(on ? int(OpeningKind::Door) : -1);
        emit placeRequested(on ? int(OpeningKind::Door) : -1);
    });
    connect(m_addWindow, &QPushButton::clicked, this, [this](bool on) {
        setPlacing(on ? int(OpeningKind::Window) : -1);
        emit placeRequested(on ? int(OpeningKind::Window) : -1);
    });
    connect(m_addGateway, &QPushButton::clicked, this, [this](bool on) {
        setPlacing(on ? int(OpeningKind::Gateway) : -1);
        emit placeRequested(on ? int(OpeningKind::Gateway) : -1);
    });
    connect(gatehouse, &QPushButton::clicked, this, [this] {
        if (!m_spec.openings.empty() || !m_spec.towers.empty()) {
            if (QMessageBox::question(this, tr("Make a Gatehouse"),
                                      tr("Start this building again as a gatehouse? Its doors, windows and towers go.")) !=
                QMessageBox::Yes)
                return;
        }
        m_selected = -1;
        m_tower = -1;
        setSpec(building::gatehouse(m_spec));
        emit changed();
        emit selectionChanged(-1);
        emit towerSelectionChanged(-1);
    });
    connect(chapelButton, &QPushButton::clicked, this, [this] {
        if (!m_spec.openings.empty() || !m_spec.towers.empty()) {
            if (QMessageBox::question(this, tr("Make a Chapel"),
                                      tr("Start this building again as a chapel? Its doors, windows and towers go.")) !=
                QMessageBox::Yes)
                return;
        }
        m_selected = -1;
        m_tower = -1;
        setSpec(building::chapel(m_spec.scale));
        emit changed();
        emit selectionChanged(-1);
        emit towerSelectionChanged(-1);
    });
    connect(m_addSlit, &QPushButton::clicked, this, [this](bool on) {
        setPlacing(on ? int(OpeningKind::ArrowSlit) : -1);
        emit placeRequested(on ? int(OpeningKind::ArrowSlit) : -1);
    });
    connect(m_addDormer, &QPushButton::clicked, this, [this](bool on) {
        setPlacing(on ? int(OpeningKind::Dormer) : -1);
        emit placeRequested(on ? int(OpeningKind::Dormer) : -1);
    });
    connect(m_addShop, &QPushButton::clicked, this, [this](bool on) {
        setPlacing(on ? int(OpeningKind::ShopFront) : -1);
        emit placeRequested(on ? int(OpeningKind::ShopFront) : -1);
    });
    connect(m_addLoading, &QPushButton::clicked, this, [this](bool on) {
        setPlacing(on ? int(OpeningKind::LoadingDoor) : -1);
        emit placeRequested(on ? int(OpeningKind::LoadingDoor) : -1);
    });
    const auto openingChanged = [this] {
        if (m_loading || m_selected < 0 || m_selected >= int(m_spec.openings.size()))
            return;
        BuildingOpening& o = m_spec.openings[std::size_t(m_selected)];
        const OpeningKind kind = OpeningKind(m_openKind->currentIndex());
        if (kind != o.kind) {
            // Another kind: its usual size (a door down on the floor), where it was.
            const bool slitNow = kind == OpeningKind::ArrowSlit || kind == OpeningKind::CrossSlit;
            const bool slitWas = o.kind == OpeningKind::ArrowSlit || o.kind == OpeningKind::CrossSlit;
            const double middle = o.bottom + o.height / 2;
            if (slitNow != slitWas || kind == OpeningKind::Door || o.kind == OpeningKind::Door || kind == OpeningKind::Gateway ||
                o.kind == OpeningKind::Gateway || kind == OpeningKind::Dormer || o.kind == OpeningKind::Dormer) {
                BuildingOpening fresh = building::openingAt(m_spec, kind, {o.wall, o.along, middle});
                if (kind != OpeningKind::Gateway) {  // a gateway's own: round-arched, with stones
                    fresh.arch = o.arch;
                    fresh.voussoirs = o.voussoirs;
                }
                o = fresh;
            }
            o.kind = kind;
        }
        if (o.kind == kind) {
            o.arch = ArchShape(m_arch->currentIndex());
            o.voussoirs = m_voussoirs->isChecked();
            o.passage = m_passage->isChecked();
            o.portcullis = Portcullis(m_portcullis->currentIndex());
            o.drawbridge = Drawbridge(m_drawbridge->currentIndex());
            o.hinge = Hinge(m_hinge->currentIndex());
            o.chains = Chains(m_chains->currentIndex());
            o.fit = WindowFit(m_fit->currentIndex());
            o.porch = PorchKind(m_porch->currentIndex());
        }
        if (o.kind != OpeningKind::Door)
            o.porch = PorchKind::None;
        if (o.kind != OpeningKind::Gateway) {
            o.passage = false;
            o.portcullis = Portcullis::None;
            o.drawbridge = Drawbridge::None;
        }
        o = building::keptIn(m_spec, o);
        fillOpenings();
        emit changed();
    };
    connect(m_openKind, &QComboBox::currentIndexChanged, this, openingChanged);
    connect(m_arch, &QComboBox::currentIndexChanged, this, openingChanged);
    connect(m_voussoirs, &QCheckBox::toggled, this, openingChanged);
    connect(m_passage, &QCheckBox::toggled, this, openingChanged);
    connect(m_portcullis, &QComboBox::currentIndexChanged, this, openingChanged);
    for (QComboBox* c : {m_drawbridge, m_hinge, m_chains, m_fit, m_porch})
        connect(c, &QComboBox::currentIndexChanged, this, openingChanged);
    connect(m_openings, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_loading)
            return;
        m_selected = row;
        showOpening();
        emit selectionChanged(row);
    });
    for (QDoubleSpinBox* b : {m_openWidth, m_openHeight, m_sill})
        connect(b, &QDoubleSpinBox::valueChanged, this, [this] {
            if (m_loading || m_selected < 0 || m_selected >= int(m_spec.openings.size()))
                return;
            BuildingOpening& o = m_spec.openings[std::size_t(m_selected)];
            o.width = m_openWidth->value();
            o.height = m_openHeight->value();
            if (!building::fromFloor(o.kind))
                o.bottom = m_sill->value();
            o = building::keptIn(m_spec, o);
            fillOpenings();
            emit changed();
        });
    connect(remove, &QPushButton::clicked, this, [this] {
        if (m_selected < 0 || m_selected >= int(m_spec.openings.size()))
            return;
        m_spec.openings.erase(m_spec.openings.begin() + m_selected);
        m_selected = std::min(m_selected, int(m_spec.openings.size()) - 1);
        fillOpenings();
        emit changed();
        emit selectionChanged(m_selected);
    });
    for (QWidget* w : findChildren<QAbstractSpinBox*>()) {
        w->setFocusPolicy(Qt::StrongFocus);
        w->installEventFilter(this);
    }
    for (QWidget* w : findChildren<QComboBox*>()) {
        w->setFocusPolicy(Qt::StrongFocus);
        w->installEventFilter(this);
    }
    connect(m_apply, &QPushButton::clicked, this, &BuildingPanel::applyRequested);
    connect(cancel, &QPushButton::clicked, this, &BuildingPanel::cancelRequested);
}

bool BuildingPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Wheel) {
        if (auto* w = qobject_cast<QWidget*>(watched); w && !w->hasFocus()) {
            event->ignore();
            return true;  // to the scroll area
        }
    }
    return QWidget::eventFilter(watched, event);
}

void BuildingPanel::start(const BuildingSpec& spec, bool editing)
{
    m_spec = spec;
    if (!editing)
        m_spec.smallest = preferences().value(QStringLiteral("building/smallest"), 0.4).toDouble();
    m_selected = -1;
    m_tower = -1;
    m_title->setText(editing ? tr("Change the building") : tr("New building"));
    m_apply->setText(editing ? tr("Update Building") : tr("Add Building"));
    setPlacing(-1);
    load();
    setStatus({}, false);
}

void BuildingPanel::setSpec(const BuildingSpec& spec)
{
    m_spec = spec;
    load();
}

void BuildingPanel::selectOpening(int index)
{
    m_selected = index;
    const QSignalBlocker block(m_openings);
    m_openings->setCurrentRow(index);
    showOpening();
}

void BuildingPanel::setPlacing(int kind)
{
    const QSignalBlocker a(m_addDoor), b(m_addWindow), c(m_addTower), d(m_addSlit), e(m_addGateway), f(m_addDormer),
        g(m_addShop), h(m_addLoading);
    m_addShop->setChecked(kind == int(OpeningKind::ShopFront));
    m_addLoading->setChecked(kind == int(OpeningKind::LoadingDoor));
    m_addDormer->setChecked(kind == int(OpeningKind::Dormer));
    m_addGateway->setChecked(kind == int(OpeningKind::Gateway));
    m_addDoor->setChecked(kind == int(OpeningKind::Door));
    m_addWindow->setChecked(kind == int(OpeningKind::Window));
    m_addSlit->setChecked(kind == int(OpeningKind::ArrowSlit));
    m_addTower->setChecked(kind == kPlaceTower);
}

void BuildingPanel::selectTower(int index)
{
    m_tower = index;
    const QSignalBlocker block(m_towers);
    m_towers->setCurrentRow(index);
    showTower();
}

void BuildingPanel::fillTowers()
{
    const bool was = m_loading;
    m_loading = true;
    m_towers->clear();
    for (const auto& t : m_spec.towers)
        m_towers->addItem(tr("%1 tower, %2 mm across, %3 mm high, %4%5%6")
                              .arg(tr(building::title(t.shape)))
                              .arg(t.size, 0, 'f', 0)
                              .arg(t.height, 0, 'f', 0)
                              .arg(tr(building::title(t.top)).toLower())
                              .arg(t.material ? tr(", %1").arg(tr(building::title(*t.material)).toLower()) : QString())
                              .arg(t.hollow ? (t.playset ? tr(", hollow, open back") : tr(", hollow")) : QString()));
    if (m_tower >= int(m_spec.towers.size()))
        m_tower = -1;
    m_towers->setCurrentRow(m_tower);
    m_loading = was;
    showTower();
}

void BuildingPanel::showTower()
{
    const bool any = m_tower >= 0 && m_tower < int(m_spec.towers.size());
    m_towerDetails->setVisible(any);
    if (!any)
        return;
    const BuildingTower& t = m_spec.towers[std::size_t(m_tower)];
    const bool was = m_loading;
    m_loading = true;
    m_towerShape->setCurrentIndex(int(t.shape));
    m_towerSize->setValue(t.size);
    m_towerHeight->setValue(t.height);
    m_towerTop->setCurrentIndex(int(t.top));
    m_towerMaterial->setCurrentIndex(t.material ? int(*t.material) + 1 : 0);
    m_towerHollow->setChecked(t.hollow);
    m_towerFloors->setCurrentIndex(int(t.floors));
    m_towerStairs->setCurrentIndex(int(t.stairs));
    m_towerStorey->setValue(t.storey);
    m_towerPlayset->setChecked(t.playset);
    m_towerInside->setVisible(t.hollow);
    m_loading = was;
}

// The parapet's sizes: shown when the walls or a tower have battlements.
void BuildingPanel::showParapet()
{
    bool any = m_spec.battlements;
    for (const auto& t : m_spec.towers)
        any = any || t.top == TowerTop::Battlements;
    m_parapetFields->setVisible(any);
    m_galleryRow->setVisible(any);
    // Thatch: for sloping roofs and the towers' cones.
    bool slopes = m_spec.roof != RoofKind::None && m_spec.roof != RoofKind::Flat;
    for (const auto& t : m_spec.towers)
        slopes = slopes || t.top == TowerTop::Roof;
    m_coveringRow->setVisible(slopes);
}

void BuildingPanel::setNotes(const QStringList& notes)
{
    m_notes->setText(notes.join(QLatin1Char('\n')));
    m_notes->setVisible(!notes.isEmpty());
}

void BuildingPanel::setStatus(const QString& text, bool problem)
{
    m_status->setText(text);
    m_status->setStyleSheet(problem ? QStringLiteral("color: #d04020;") : QString());
    m_status->setVisible(!text.isEmpty());
}

void BuildingPanel::load()
{
    m_loading = true;
    m_material->setCurrentIndex(int(m_spec.material));
    m_shape->setCurrentIndex(int(m_spec.shape));
    m_wingDepth->setValue(m_spec.wingDepth);
    m_wingWidth->setValue(m_spec.wingWidth);
    m_width->setValue(m_spec.width);
    m_depth->setValue(m_spec.depth);
    m_height->setValue(m_spec.height);
    m_thickness->setValue(m_spec.wallThickness);
    m_unitLength->setValue(std::max(20.0, m_spec.unitLength));
    m_unitHeight->setValue(m_spec.unitHeight);
    m_mortar->setChecked(m_spec.mortar);
    m_quoins->setChecked(m_spec.quoins);
    m_joint->setValue(std::max(1.0, m_spec.joint));
    m_roof->setCurrentIndex(int(m_spec.roof));
    m_pitch->setValue(m_spec.pitch);
    m_overhang->setValue(m_spec.overhang);
    m_roofSeparate->setChecked(m_spec.roofSeparate);
    m_bellCote->setChecked(m_spec.bellCote);
    m_covering->setCurrentIndex(int(m_spec.roofCovering));
    m_smallest->setValue(m_spec.smallest);
    m_battlements->setChecked(m_spec.battlements);
    m_gallery->setCurrentIndex(int(m_spec.gallery));
    m_parapet->setValue(m_spec.parapetHeight);
    m_merlon->setValue(m_spec.merlonWidth);
    m_crenel->setValue(m_spec.crenelWidth);
    m_playset->setChecked(m_spec.playset);
    m_playStorey->setValue(m_spec.storey);
    m_timberPattern->setCurrentIndex(int(m_spec.timberPattern));
    m_timberSpacing->setValue(m_spec.timberSpacing);
    m_jetty->setValue(m_spec.jetty);
    m_jettySides->setCurrentIndex(int(m_spec.jettySides));
    m_ruinBox->setChecked(building::ruined(m_spec));
    m_ruin->setValue(m_spec.ruin);
    m_missing->setValue(m_spec.missing);
    m_shellHoles->setValue(m_spec.shellHoles);
    m_rubble->setChecked(m_spec.rubble);
    m_floor->setChecked(m_spec.floor);
    m_floorMaterial->setCurrentIndex(int(m_spec.floorMaterial));
    m_loading = false;
    showMaterial();
    fillOpenings();
    fillTowers();
    showParapet();
}

void BuildingPanel::readFields()
{
    m_spec.material = WallMaterial(m_material->currentIndex());
    m_spec.shape = BuildingShape(m_shape->currentIndex());
    m_spec.wingDepth = m_wingDepth->value();
    m_spec.wingWidth = m_wingWidth->value();
    if (m_spec.shape == BuildingShape::Drawn && m_spec.outline.size() >= 3 &&
        (std::abs(m_width->value() - m_spec.width) > 0.5 || std::abs(m_depth->value() - m_spec.depth) > 0.5)) {
        // A drawn outline's width or depth typed in: the outline stretched to it, about its middle.
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        for (const auto& p : std::vector<std::array<double, 2>>(building::outlines(m_spec).front()))
            x0 = std::min(x0, p[0]), y0 = std::min(y0, p[1]), x1 = std::max(x1, p[0]), y1 = std::max(y1, p[1]);
        const double sx = m_width->value() / std::max(1.0, x1 - x0), sy = m_depth->value() / std::max(1.0, y1 - y0);
        const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
        std::vector<OutlinePoint> o = m_spec.outline;
        for (OutlinePoint& p : o)
            p.x = std::round(cx + (p.x - cx) * sx), p.y = std::round(cy + (p.y - cy) * sy);
        m_spec = building::withOutline(m_spec, o);
    } else if (m_spec.shape != BuildingShape::Drawn) {
        m_spec.width = m_width->value();
        m_spec.depth = m_depth->value();
    }
    m_spec.height = m_height->value();
    m_spec.wallThickness = m_thickness->value();
    const WallMaterial mat = m_spec.material;
    if (mat == WallMaterial::Brick || mat == WallMaterial::Stone || mat == WallMaterial::RoughStone ||
        mat == WallMaterial::Fieldstone || mat == WallMaterial::Rendered || mat == WallMaterial::ConcreteBlock)
        m_spec.unitLength = m_unitLength->value();
    m_spec.quoins = m_quoins->isChecked();
    m_spec.unitHeight = mat == WallMaterial::Fieldstone ? m_spec.unitLength : m_unitHeight->value();
    m_spec.mortar = m_mortar->isChecked();
    m_spec.joint = m_joint->value();
    m_spec.roof = RoofKind(m_roof->currentIndex());
    m_spec.pitch = m_pitch->value();
    m_spec.overhang = m_overhang->value();
    m_spec.roofSeparate = m_roofSeparate->isChecked();
    m_spec.bellCote = m_bellCote->isChecked();
    m_spec.roofCovering = RoofCovering(m_covering->currentIndex());
    m_spec.smallest = m_smallest->value();
    m_spec.battlements = m_battlements->isChecked();
    m_spec.gallery = Gallery(m_gallery->currentIndex());
    m_spec.parapetHeight = m_parapet->value();
    m_spec.merlonWidth = m_merlon->value();
    m_spec.crenelWidth = m_crenel->value();
    m_spec.playset = m_playset->isChecked();
    m_spec.storey = m_playStorey->value();
    m_spec.timberPattern = TimberPattern(m_timberPattern->currentIndex());
    m_spec.timberSpacing = m_timberSpacing->value();
    m_spec.jetty = m_jetty->value();
    m_spec.jettySides = JettySides(m_jettySides->currentIndex());
    const bool ruin = m_ruinBox->isChecked();
    m_spec.ruin = ruin ? m_ruin->value() : 0.0;
    m_spec.missing = ruin ? m_missing->value() : 0.0;
    m_spec.shellHoles = ruin ? int(std::lround(m_shellHoles->value())) : 0;
    m_spec.rubble = m_rubble->isChecked();
    m_spec.floor = m_floor->isChecked();
    m_spec.floorMaterial = FloorMaterial(m_floorMaterial->currentIndex());
    preferences().setValue(QStringLiteral("building/smallest"), m_spec.smallest);
    // The wings kept buildable (a smaller building, thicker walls): shown as they are.
    m_spec = building::kept(m_spec);
    {
        const QSignalBlocker a(m_wingDepth), b(m_wingWidth);
        m_wingDepth->setValue(m_spec.wingDepth);
        m_wingWidth->setValue(m_spec.wingWidth);
    }
    for (auto& o : m_spec.openings)
        o = building::keptIn(m_spec, o);
}

void BuildingPanel::showMaterial()
{
    const bool timbered = m_spec.material == WallMaterial::Timbered;
    m_playFields->setVisible(m_spec.playset || timbered);  // (a timber frame's storeys, slice 152)
    m_timberBox->setVisible(timbered);
    m_missing->setEnabled(m_ruinBox->isChecked() &&
                          (m_spec.material == WallMaterial::Brick || m_spec.material == WallMaterial::Stone ||
                           m_spec.material == WallMaterial::RoughStone || m_spec.material == WallMaterial::Fieldstone || m_spec.material == WallMaterial::ConcreteBlock));  // (laid ones)
    m_jettySidesRow->setVisible(m_spec.jetty > 0);
    if (timbered) {
        const int n = building::storeys(m_spec);
        QString note = n == 1 ? tr("One storey (the walls are under two storeys high).") : tr("%1 storeys.").arg(n);
        if (m_spec.jetty > 0 && !building::jettied(m_spec))
            note += QLatin1Char(' ') + (n < 2 ? tr("A jetty needs two storeys or more.")
                                              : tr("No jetty with battlements or an open back."));
        m_storeysNote->setText(note);
    }
    showParapet();
    m_floorRow->setVisible(m_spec.floor);
    m_floor->setEnabled(!m_spec.solid);
    const WallMaterial m = m_spec.material;
    const bool field = m == WallMaterial::Fieldstone;
    const bool concrete = m == WallMaterial::ConcreteBlock, rendered = m == WallMaterial::Rendered;
    const bool laid = m == WallMaterial::Brick || m == WallMaterial::Stone || m == WallMaterial::RoughStone || field || concrete;
    m_quoins->setVisible(rendered);
    m_unitsBox->setTitle(rendered ? tr("Render: its quoins") : concrete ? tr("Concrete blocks") : m == WallMaterial::Timbered ? tr("Timbers")
                         : m == WallMaterial::Brick        ? tr("Bricks")
                         : m == WallMaterial::Stone      ? tr("Stone blocks")
                         : m == WallMaterial::RoughStone ? tr("Rough-hewn stones")
                         : field                         ? tr("Fieldstones")
                         : m == WallMaterial::Logs  ? tr("Logs")
                                                    : tr("Planks"));
    m_unitLengthLabel->setText(rendered                       ? tr("Quoin length (the long one):")
                               : concrete                     ? tr("Block length:")
                               : m == WallMaterial::Stone        ? tr("Block length (average):")
                               : m == WallMaterial::RoughStone ? tr("Stone length (average):")
                               : field                         ? tr("Stone size (average):")
                                                               : tr("Brick length:"));
    m_unitHeightLabel->setText(rendered ? tr("Quoin height:") : concrete ? tr("Block height:") : m == WallMaterial::Brick   ? tr("Brick height:")
                               : m == WallMaterial::Stone || m == WallMaterial::RoughStone ? tr("Course height (average):")
                               : m == WallMaterial::Logs  ? tr("Log diameter:")
                               : m == WallMaterial::Timbered ? tr("Timber width:")
                                                          : tr("Plank width (showing):"));
    m_unitHeight->setToolTip(m == WallMaterial::Logs       ? tr("The logs' thickness: the walls are this thick")
                             : m == WallMaterial::Timbered ? tr("How wide the posts, rails and braces are")
                                                           : tr("How tall each course is"));
    m_unitHeightLabel->setVisible(!field);
    m_unitHeight->setVisible(!field);
    m_unitLengthLabel->setVisible(laid || rendered);
    m_unitLength->setVisible(laid || rendered);
    m_mortar->setVisible(laid);
    m_jointLabel->setVisible(laid && m_spec.mortar);
    m_joint->setVisible(laid && m_spec.mortar);
    m_thicknessLabel->setVisible(m != WallMaterial::Logs);
    m_thickness->setVisible(m != WallMaterial::Logs);
    m_roofDetails->setVisible(m_spec.roof != RoofKind::None);
    m_wingFields->setVisible(m_spec.shape != BuildingShape::Rectangle && m_spec.shape != BuildingShape::Drawn);
    m_drawFields->setVisible(m_spec.shape == BuildingShape::Drawn);
    m_widthLabel->setText(m_spec.shape == BuildingShape::Drawn ? tr("Width (all of it):") : tr("Width:"));
    m_depthLabel->setText(m_spec.shape == BuildingShape::Drawn ? tr("Depth (all of it):") : tr("Depth:"));
    switch (m_drawStyle->currentIndex()) {
    case kCorners:
        m_drawHelp->setText(m_draw->isChecked()
                                ? tr("Click each corner on the plate (they snap square and to a 100 mm grid; hold Shift "
                                     "to place freely). Click the first corner again, or press Enter, to close it. Esc stops.")
                                : tr("Drag the orange posts to move corners. Double-click a wall to put a corner in; pick a "
                                     "corner and press Delete (or Remove Corner) to take it out."));
        break;
    case kCurves:
        m_drawHelp->setText(m_draw->isChecked()
                                ? tr("Click each corner on the plate (they snap square and to a 100 mm grid; hold Shift "
                                     "to place freely). Click the first corner again, or press Enter, to close it. Then "
                                     "drag a wall's round handle to bend it.")
                                : tr("Drag the round handle in a wall's middle to bend it (back to the middle: straight), "
                                     "the orange posts to move corners. Double-click a wall to put a corner in; Delete "
                                     "takes the picked corner out."));
        break;
    default:
        m_drawHelp->setText(m_draw->isChecked()
                                ? tr("Hold the left button down and draw round the outline on the plate; let go to "
                                     "finish (it closes itself). It's tidied into corners and straight walls.")
                                : tr("Drag the orange posts to move corners. Double-click a wall to put a corner in; "
                                     "Delete takes the picked corner out."));
        break;
    }
    switch (m_spec.shape) {
    case BuildingShape::Rectangle:
    case BuildingShape::Drawn: break;
    case BuildingShape::L:
        m_wingDepthLabel->setText(tr("Front wing depth:"));
        m_wingWidthLabel->setText(tr("Side wing width:"));
        break;
    case BuildingShape::T:
        m_wingDepthLabel->setText(tr("Back bar depth:"));
        m_wingWidthLabel->setText(tr("Stem width:"));
        break;
    case BuildingShape::U:
        m_wingDepthLabel->setText(tr("Back bar depth:"));
        m_wingWidthLabel->setText(tr("Arm width:"));
        break;
    case BuildingShape::Courtyard:
        m_wingDepthLabel->setText(tr("Front and back wings:"));
        m_wingWidthLabel->setText(tr("Side wings:"));
        break;
    }
    m_wingDepth->setToolTip(tr("How deep the wing is, front to back"));
    m_wingWidth->setToolTip(tr("How wide the wing is, side to side"));
    const double k = 1.0 / m_spec.scale;
    m_size->setText(tr("On the plate: %1 x %2 x %3 mm walls, at 1:%4")
                        .arg(m_spec.width * k, 0, 'f', 1)
                        .arg(m_spec.depth * k, 0, 'f', 1)
                        .arg(m_spec.height * k, 0, 'f', 1)
                        .arg(m_spec.scale));
}

void BuildingPanel::fillOpenings()
{
    const bool was = m_loading;
    m_loading = true;
    m_openings->clear();
    for (const auto& o : m_spec.openings)
        m_openings->addItem(tr("%1, %2, %3 x %4 mm")
                                .arg(o.arch == ArchShape::Flat ? tr(building::title(o.kind))
                                                               : tr("%1 (%2)").arg(tr(building::title(o.kind)),
                                                                                   tr(building::title(o.arch)).section(' ', 0, 0).toLower()),
                                     QString::fromStdString(building::placeName(m_spec, o.wall)))
                                .arg(o.width, 0, 'f', 0)
                                .arg(o.height, 0, 'f', 0));
    if (m_selected >= int(m_spec.openings.size()))
        m_selected = -1;
    m_openings->setCurrentRow(m_selected);
    m_loading = was;
    showOpening();
}

void BuildingPanel::showOpening()
{
    const bool any = m_selected >= 0 && m_selected < int(m_spec.openings.size());
    m_openingDetails->setVisible(any);
    if (!any)
        return;
    const BuildingOpening& o = m_spec.openings[std::size_t(m_selected)];
    const bool was = m_loading;
    m_loading = true;
    m_openWidth->setValue(o.width);
    m_openHeight->setValue(o.height);
    m_sill->setValue(o.bottom);
    m_sillLabel->setVisible(!building::fromFloor(o.kind));
    m_sill->setVisible(!building::fromFloor(o.kind));
    m_sillLabel->setText(o.kind == OpeningKind::Window   ? tr("Sill height:")
                         : o.kind == OpeningKind::Dormer ? tr("Back from the wall:")
                                                         : tr("Bottom's height:"));
    m_sill->setToolTip(o.kind == OpeningKind::Dormer ? tr("How far back from the wall's face the dormer's front stands (0: on "
                                                          "the wall's line)")
                                                     : tr("How high the window's bottom is off the floor"));
    m_porch->setCurrentIndex(int(o.porch));
    m_porchRow->setVisible(o.kind == OpeningKind::Door && !building::onTower(o));
    m_archRow->setVisible(o.kind != OpeningKind::Dormer);
    m_voussoirs->setVisible(o.kind != OpeningKind::Dormer);
    m_openKind->setCurrentIndex(int(o.kind));
    m_arch->setCurrentIndex(int(o.arch));
    m_voussoirs->setChecked(o.voussoirs);
    m_passage->setChecked(o.passage);
    m_portcullis->setCurrentIndex(int(o.portcullis));
    m_passage->setVisible(o.kind == OpeningKind::Gateway && !building::onTower(o));
    m_portcullisRow->setVisible(o.kind == OpeningKind::Gateway);
    m_drawbridge->setCurrentIndex(int(o.drawbridge));
    m_hinge->setCurrentIndex(int(o.hinge));
    m_chains->setCurrentIndex(int(o.chains));
    m_fit->setCurrentIndex(int(o.fit));
    m_fitRow->setVisible(o.kind == OpeningKind::Window);
    const bool bridgeable = o.kind == OpeningKind::Gateway && !building::onTower(o);
    m_drawbridgeRow->setVisible(bridgeable);
    m_hingeRow->setVisible(bridgeable && o.drawbridge == Drawbridge::Separate);
    m_chainsRow->setVisible(bridgeable && o.drawbridge != Drawbridge::None);
    m_loading = was;
}

int BuildingPanel::drawStyle() const
{
    return m_drawStyle->currentIndex();
}

void BuildingPanel::setDrawing(bool on)
{
    m_loading = true;
    m_draw->setChecked(on);
    m_loading = false;
    showMaterial();
}

void BuildingPanel::setPickedCorner(int i)
{
    m_removeCorner->setEnabled(i >= 0 && m_spec.shape == BuildingShape::Drawn && m_spec.outline.size() > 3);
}

}  // namespace forge::scenery
