// SPDX-License-Identifier: GPL-3.0-or-later
#include "TerrainPanel.h"

#include "forge/core/Terrain.h"

#include <cmath>

#include <QAbstractSpinBox>
#include <QVariant>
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
#include <QRandomGenerator>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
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

QSpinBox* count(int hi, const QString& tip)
{
    auto* b = new QSpinBox;
    b->setRange(0, hi);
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

}  // namespace

TerrainPanel::TerrainPanel(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    m_title = new QLabel;
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    layout->addWidget(m_title);
    layout->addWidget(wrapped(tr("Width, depth and the ground's sizes are real-world (millimetres), made at the model "
                                 "scale; or set its size as printed (Printed width and depth). The base's thickness "
                                 "and bevel are as printed.")));
    const QString real = tr(" mm");

    // The base.
    auto* baseBox = new QGroupBox(tr("Base"));
    auto* base = new QVBoxLayout(baseBox);
    m_base = new QComboBox;
    m_base->addItem(tr("Rectangle"));
    m_base->addItem(tr("Round or oval"));
    m_base->addItem(tr("Hexagon (points left and right)"));
    m_base->setToolTip(tr("A rectangle, or a round or oval base (a circle when width and depth are the same)"));
    base->addLayout(labelled(tr("Shape:"), m_base));
    // A figure's base at a usual size (slice 145): (shape, across, deep) on the model.
    m_preset = new QComboBox;
    m_preset->addItem(tr("Your own size"));
    const auto preset = [this](const QString& name, TerrainBase shape, double w, double d) {
        m_preset->addItem(name, QVariantList{int(shape), w, d});
    };
    for (double r : {25.0, 28.0, 32.0, 40.0, 50.0, 60.0})
        preset(tr("Round %1 mm").arg(r), TerrainBase::Round, r, r);
    for (auto [w, d] : {std::pair{60.0, 35.0}, {75.0, 42.0}, {90.0, 52.0}, {105.0, 70.0}, {120.0, 92.0}, {170.0, 105.0}})
        preset(tr("Oval %1 x %2 mm").arg(w).arg(d), TerrainBase::Round, w, d);
    for (double a : {20.0, 25.0, 40.0, 50.0})
        preset(tr("Square %1 mm").arg(a), TerrainBase::Rectangle, a, a);
    for (auto [w, d] : {std::pair{25.0, 50.0}, {50.0, 100.0}})
        preset(tr("Rectangle %1 x %2 mm").arg(w).arg(d), TerrainBase::Rectangle, w, d);
    for (double f : {25.0, 30.0, 40.0, 50.0, 60.0})
        preset(tr("Hexagon %1 mm (across its flats)").arg(f), TerrainBase::Hexagon, f * 2 / std::sqrt(3.0), f);
    m_preset->setToolTip(tr("A figure's or diorama's base at a usual size (on the model, whatever the scale)"));
    base->addLayout(labelled(tr("Figure base size:"), m_preset));
    connect(m_preset, &QComboBox::currentIndexChanged, this, [this](int i) {
        const QVariantList v = m_preset->itemData(i).toList();
        if (m_loading || v.size() != 3)
            return;
        m_loading = true;
        m_base->setCurrentIndex(v[0].toInt());
        m_width->setValue(v[1].toDouble() * m_spec.scale);
        m_depth->setValue(v[2].toDouble() * m_spec.scale);
        m_loading = false;
        readFields();
        showFields();
        emit changed();
    });
    auto* baseForm = new QFormLayout;
    m_width = spin(100, 1000000, 0, 500, real, tr("Its width, left to right (real-world)"));
    baseForm->addRow(tr("Width:"), m_width);
    m_depth = spin(100, 1000000, 0, 500, real, tr("Its depth, front to back (real-world)"));
    baseForm->addRow(tr("Depth:"), m_depth);
    // Its size as printed (slice 146): the same, on the plate.
    m_printWidth = spin(2, 1000, 1, 1, tr(" mm"), tr("Its width as printed, on the plate (sets the real-world width)"));
    baseForm->addRow(tr("Printed width:"), m_printWidth);
    m_printDepth = spin(2, 1000, 1, 1, tr(" mm"), tr("Its depth as printed, on the plate (sets the real-world depth)"));
    baseForm->addRow(tr("Printed depth:"), m_printDepth);
    const auto printed = [this] {
        if (m_loading)
            return;
        m_loading = true;
        m_width->setValue(m_printWidth->value() * m_spec.scale);
        m_depth->setValue(m_printDepth->value() * m_spec.scale);
        m_loading = false;
        readFields();
        showFields();
        emit changed();
    };
    connect(m_printWidth, &QDoubleSpinBox::valueChanged, this, printed);
    connect(m_printDepth, &QDoubleSpinBox::valueChanged, this, printed);
    m_thickness = spin(0.5, 50, 1, 0.5, tr(" mm"), tr("How thick the flat slab under the ground is, on the model"));
    baseForm->addRow(tr("Base thickness:"), m_thickness);
    base->addLayout(baseForm);
    m_edge = new QComboBox;
    m_edge->addItem(tr("Plain (straight sides)"));
    m_edge->addItem(tr("Bevelled (a sloped plinth)"));
    m_edge->setToolTip(tr("Straight sides, or sides sloping in, like a display plinth"));
    base->addLayout(labelled(tr("Edge:"), m_edge));
    auto* bevelForm = new QFormLayout;
    m_bevel = spin(0.5, 30, 1, 0.5, tr(" mm"), tr("How far the bevelled edge slopes in, on the model"));
    m_bevelLabel = new QLabel(tr("Bevel:"));
    bevelForm->addRow(m_bevelLabel, m_bevel);
    base->addLayout(bevelForm);
    m_magnetUnder = new QCheckBox(tr("Magnet hole underneath, in the middle"));
    m_magnetUnder->setToolTip(tr("A hole under the middle for a magnet (its size under Tiles), to hold the base to a "
                                 "steel sheet or a figure's case"));
    base->addWidget(m_magnetUnder);
    layout->addWidget(baseBox);

    // Tiles that join (slice 144).
    auto* tileBox = new QGroupBox(tr("Tiles"));
    auto* tile = new QVBoxLayout(tileBox);
    m_tileSize = new QComboBox;
    m_tileSize->addItem(tr("Your own size"), 0.0);
    for (int inches : {4, 6, 8, 10, 12})
        m_tileSize->addItem(tr("%1 inch square (%2 mm)").arg(inches).arg(inches * 25.4, 0, 'f', 1), inches * 25.4);
    m_tileSize->setToolTip(tr("A square tile this size on the plate (its width and depth set to match at the model "
                              "scale)"));
    tile->addLayout(labelled(tr("Tile size:"), m_tileSize));
    m_join = new QComboBox;
    m_join->addItem(tr("Not joined"));
    m_join->addItem(tr("Dog-bone clips (slots under the edges)"));
    m_join->addItem(tr("Magnet holes underneath"));
    m_join->setToolTip(tr("How tiles hold together: a slot under each edge, half in each tile, for a clip printed "
                          "apart; or holes underneath for magnets, to hold them to a steel sheet"));
    tile->addLayout(labelled(tr("Join:"), m_join));
    m_joinDetails = new QWidget;
    auto* joinForm = new QFormLayout(m_joinDetails);
    joinForm->setContentsMargins(0, 0, 0, 0);
    m_joinSpacing = spin(20, 500, 1, 2.54, tr(" mm"),
                         tr("How far apart along each edge (on the model), about its middle: tiles whose sides are "
                            "whole numbers of this line up whichever way round"));
    m_joinSpacingLabel = new QLabel(tr("Join every:"));
    joinForm->addRow(m_joinSpacingLabel, m_joinSpacing);
    m_magnetDiameter = spin(2, 20, 1, 0.5, tr(" mm"), tr("Your magnets' diameter (the holes are a little bigger)"));
    m_magnetDiameterLabel = new QLabel(tr("Magnet across:"));
    joinForm->addRow(m_magnetDiameterLabel, m_magnetDiameter);
    m_magnetDepth = spin(0.5, 10, 1, 0.5, tr(" mm"), tr("Your magnets' thickness (the holes are a little deeper)"));
    m_magnetDepthLabel = new QLabel(tr("Magnet thick:"));
    joinForm->addRow(m_magnetDepthLabel, m_magnetDepth);
    tile->addWidget(m_joinDetails);
    m_clipRow = new QWidget;
    auto* clipRow = new QHBoxLayout(m_clipRow);
    clipRow->setContentsMargins(0, 0, 0, 0);
    auto* makeClips = new QPushButton(tr("Make Clips"));
    makeClips->setToolTip(tr("Add a shape of dog-bone clips to print: one for each join between two tiles"));
    m_clipCount = new QSpinBox;
    m_clipCount->setRange(1, 100);
    m_clipCount->setValue(12);
    m_clipCount->setKeyboardTracking(false);
    m_clipCount->setToolTip(tr("How many clips"));
    clipRow->addWidget(makeClips);
    clipRow->addWidget(new QLabel(tr("How many:")));
    clipRow->addWidget(m_clipCount);
    tile->addWidget(m_clipRow);
    tile->addWidget(wrapped(tr("Tiles and bases that join need straight, plain sides (a rectangle or a hexagon), level "
                               "at the edges.")));
    layout->addWidget(tileBox);
    connect(makeClips, &QPushButton::clicked, this, [this] { emit makeClipsRequested(m_clipCount->value()); });
    connect(m_tileSize, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_loading)
            return;
        const double mm = m_tileSize->itemData(i).toDouble();
        if (mm <= 0)
            return;
        m_loading = true;
        m_width->setValue(mm * m_spec.scale);
        m_depth->setValue(mm * m_spec.scale);
        m_base->setCurrentIndex(int(TerrainBase::Rectangle));
        m_loading = false;
        readFields();
        showFields();
        emit changed();
    });

    // The ground.
    auto* groundBox = new QGroupBox(tr("Ground"));
    auto* ground = new QVBoxLayout(groundBox);
    auto* groundForm = new QFormLayout;
    m_hillHeight = spin(0, 100000, 0, 100, real, tr("How high the hills rise (0: flat ground)"));
    groundForm->addRow(tr("Hill height:"), m_hillHeight);
    m_hillSize = spin(100, 1000000, 0, 500, real, tr("About how far across a hill is"));
    groundForm->addRow(tr("Hill size:"), m_hillSize);
    auto* roughRow = new QHBoxLayout;
    m_rough = new QSlider(Qt::Horizontal);
    m_rough->setRange(0, 100);
    m_roughBox = new QSpinBox;
    m_roughBox->setRange(0, 100);
    m_roughBox->setSuffix(tr(" %"));
    m_roughBox->setKeyboardTracking(false);
    m_roughBox->setToolTip(tr("How bumpy the ground's surface is"));
    roughRow->addWidget(m_rough, 1);
    roughRow->addWidget(m_roughBox);
    groundForm->addRow(tr("Roughness:"), roughRow);
    ground->addLayout(groundForm);
    // Its surface (slice 145).
    m_texture = new QComboBox;
    for (GroundTexture t : {GroundTexture::None, GroundTexture::Grass, GroundTexture::Gravel, GroundTexture::Cobbles,
                            GroundTexture::Flagstones, GroundTexture::Mud, GroundTexture::DeckPlates,
                            GroundTexture::TreadPlate, GroundTexture::Grating})
        m_texture->addItem(tr(terrain::title(t)));
    m_texture->setToolTip(tr("What the ground's covered with: short grass, gravel, cobbles, flagstones or mud"));
    ground->addLayout(labelled(tr("Surface:"), m_texture));
    auto* textureForm = new QFormLayout;
    m_textureSize = spin(5, 10000, 0, 10, real, tr("How big each tuft, pebble, cobble, slab or lump is (real-world)"));
    m_textureSizeLabel = new QLabel;
    textureForm->addRow(m_textureSizeLabel, m_textureSize);
    ground->addLayout(textureForm);
    connect(m_texture, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_loading)
            return;
        // Its usual size, or as small as prints at this scale.
        const GroundTexture t = GroundTexture(i);
        m_loading = true;
        m_textureSize->setValue(std::max(terrain::textureSize(t), std::ceil(3.5 * m_spec.smallest * m_spec.scale)));
        m_loading = false;
    });
    m_levelEdges = new QCheckBox(tr("Level at the edges (pieces line up)"));
    m_levelEdges->setToolTip(tr("The hills fade out at the edge, so terrain pieces put side by side meet at the "
                                "same height"));
    ground->addWidget(m_levelEdges);
    auto* seedRow = new QHBoxLayout;
    auto* another = new QPushButton(tr("New Hills"));
    another->setToolTip(tr("Other hills of the same height and size"));
    m_seed = new QSpinBox;
    m_seed->setRange(1, 999999);
    m_seed->setKeyboardTracking(false);
    m_seed->setToolTip(tr("Its number: the same number makes the same hills again"));
    seedRow->addWidget(another);
    seedRow->addWidget(new QLabel(tr("Number:")));
    seedRow->addWidget(m_seed);
    ground->addLayout(seedRow);
    layout->addWidget(groundBox);

    // Craters, crags and paths; rivers, trenches and shell holes (slice 147).
    auto* featBox = new QGroupBox(tr("Craters, crags, rivers, paths and roads"));
    auto* feat = new QVBoxLayout(featBox);
    auto* buttons = new QHBoxLayout;
    m_addCrater = new QPushButton(tr("Add Crater"));
    m_addCrag = new QPushButton(tr("Add Crag"));
    m_addPath = new QPushButton(tr("Add Path"));
    m_addCrater->setToolTip(tr("Then click on the ground where the crater goes"));
    m_addCrag->setToolTip(tr("Then click on the ground where the rock outcrop goes"));
    m_addPath->setToolTip(tr("Then click where the path starts, and where it ends (chain them to wind it; pick one to "
                             "give it a surface of its own or edging stones)"));
    m_addPad = new QPushButton(tr("Add Level Pad"));
    m_addPad->setToolTip(tr("Then click where it goes: a level platform cut into the ground or built up, for a building "
                            "to stand on (Set on Terrain puts one under a building for you)"));
    m_addRoad = new QPushButton(tr("Add Road"));
    m_addRoad->setToolTip(tr("Then click where the road starts, and where it ends: level across, cut into or built up "
                             "on the ground, kerbs and pavements each side, tarmac with a centre line (or cobbles...)"));
    m_addRiver = new QPushButton(tr("Add River"));
    m_addTrench = new QPushButton(tr("Add Trench"));
    m_addShellHole = new QPushButton(tr("Add Shell Hole"));
    m_addRiver->setToolTip(tr("Then click where the river starts, and where it ends: a channel with water in it, level "
                              "along it"));
    m_addTrench->setToolTip(tr("Then click where the trench starts, and where it ends: deep, steep-sided, earth thrown "
                               "up each side (chain them for a zig-zag)"));
    m_addShellHole->setToolTip(tr("Then click on the ground where the shell landed: a sharp crater, its rim thrown up "
                                  "ragged"));
    // Tech parts (slice 148).
    m_addCrate = new QPushButton(tr("Crate"));
    m_addVent = new QPushButton(tr("Vent"));
    m_addHatch = new QPushButton(tr("Hatch"));
    m_addConsole = new QPushButton(tr("Console"));
    m_addPylon = new QPushButton(tr("Pylon"));
    m_addPipe = new QPushButton(tr("Pipe"));
    m_addCrate->setToolTip(tr("Then click where it goes: a crate, its panels set in"));
    m_addVent->setToolTip(tr("Then click where it goes: a low vent, slots across its top"));
    m_addHatch->setToolTip(tr("Then click where it goes: a round hatch in the deck"));
    m_addConsole->setToolTip(tr("Then click where it goes: a control desk, its top sloping up to the back"));
    m_addPylon->setToolTip(tr("Then click where it goes: a banded column"));
    m_addPipe->setToolTip(tr("Then click where the pipe starts, and where it ends: on supports, a flange at each end"));
    // Castle (slice 168).
    m_addMoat = new QPushButton(tr("Add Moat"));
    m_addWell = new QPushButton(tr("Add Well"));
    m_addMoat->setToolTip(tr("Then click where the moat starts, and where it ends: flat-bedded, water in it, its sides "
                             "lined with stone under a coping (chain them round a castle; the base must be thick enough, or hills high "
                             "enough, to take its depth)"));
    m_addWell->setToolTip(tr("Then click where it goes: a stone well, a roof on two posts, a winch, a bucket"));
    for (QPushButton* b : {m_addCrater, m_addCrag, m_addShellHole}) {
        b->setCheckable(true);
        buttons->addWidget(b);
    }
    feat->addLayout(buttons);
    auto* buttons2 = new QHBoxLayout;
    for (QPushButton* b : {m_addRiver, m_addTrench}) {
        b->setCheckable(true);
        buttons2->addWidget(b);
    }
    feat->addLayout(buttons2);
    feat->addWidget(new QLabel(tr("Paths and roads:")));
    auto* ways = new QHBoxLayout;
    for (QPushButton* b : {m_addPath, m_addRoad, m_addPad}) {
        b->setCheckable(true);
        ways->addWidget(b);
    }
    feat->addLayout(ways);
    feat->addWidget(new QLabel(tr("Castle:")));
    auto* castle = new QHBoxLayout;
    for (QPushButton* b : {m_addMoat, m_addWell}) {
        b->setCheckable(true);
        castle->addWidget(b);
    }
    feat->addLayout(castle);
    feat->addWidget(new QLabel(tr("Tech parts:")));
    auto* tech1 = new QHBoxLayout;
    auto* tech2 = new QHBoxLayout;
    int n = 0;
    for (QPushButton* b : {m_addCrate, m_addVent, m_addHatch, m_addConsole, m_addPylon, m_addPipe}) {
        b->setCheckable(true);
        (n++ < 3 ? tech1 : tech2)->addWidget(b);
    }
    feat->addLayout(tech1);
    feat->addLayout(tech2);
    m_resin = new QCheckBox(tr("Rivers' water left out, for resin"));
    m_resin->setToolTip(tr("Leave rivers' channels open to pour resin in (dammed where they leave the piece), rather than "
                           "a level surface with ripples to paint"));
    feat->addWidget(m_resin);
    feat->addWidget(wrapped(tr("Click one on the ground to pick it; drag it to move it (a path's end, near it).")));
    m_features = new QListWidget;
    m_features->setMaximumHeight(120);
    feat->addWidget(m_features);
    m_featureDetails = new QWidget;
    auto* featForm = new QFormLayout(m_featureDetails);
    featForm->setContentsMargins(0, 0, 0, 0);
    m_featureSize = spin(20, 100000, 0, 100, real, {});
    m_featureSizeLabel = new QLabel;
    featForm->addRow(m_featureSizeLabel, m_featureSize);
    m_featureDepth = spin(0, 100000, 0, 50, real, {});
    m_featureDepthLabel = new QLabel;
    featForm->addRow(m_featureDepthLabel, m_featureDepth);
    // A path's or road's surface and edges (slice 169): the label resting on its combo.
    m_featureSurface = new QComboBox;
    for (GroundTexture t : {GroundTexture::None, GroundTexture::Grass, GroundTexture::Gravel, GroundTexture::Cobbles,
                            GroundTexture::Flagstones, GroundTexture::Mud, GroundTexture::DeckPlates,
                            GroundTexture::TreadPlate, GroundTexture::Grating})
        m_featureSurface->addItem(tr(terrain::title(t)));
    m_featureSurface->setToolTip(tr("What it's laid with, its rows and ruts along it"));
    m_featureSurfaceBox = new QWidget;
    {
        auto* box = new QVBoxLayout(m_featureSurfaceBox);
        box->setContentsMargins(0, 0, 0, 0);
        box->setSpacing(0);
        m_featureSurfaceLabel = new QLabel(tr("Surface:"));
        box->addWidget(m_featureSurfaceLabel);
        box->addWidget(m_featureSurface);
    }
    featForm->addRow(m_featureSurfaceBox);
    m_featureEdged = new QCheckBox;
    featForm->addRow(m_featureEdged);
    m_featureAngle = spin(-360, 360, 0, 15, tr("°"), tr("Its turn (a pipe follows its line)"));
    m_featureAngleLabel = new QLabel(tr("Turn:"));
    featForm->addRow(m_featureAngleLabel, m_featureAngle);
    auto* remove = new QPushButton(tr("Remove"));
    remove->setToolTip(tr("Take the picked one out (Delete)"));
    featForm->addRow(remove);
    feat->addWidget(m_featureDetails);
    feat->addWidget(wrapped(tr("<b>Scatter</b> puts these at random (again for other places); the ones you placed "
                               "stay.")));
    auto* scatterForm = new QFormLayout;
    m_craters = count(40, tr("How many craters Scatter puts"));
    scatterForm->addRow(tr("Craters:"), m_craters);
    m_crags = count(40, tr("How many crags Scatter puts"));
    scatterForm->addRow(tr("Crags:"), m_crags);
    m_paths = count(6, tr("How many paths Scatter puts across"));
    scatterForm->addRow(tr("Paths:"), m_paths);
    m_shellHoles = count(80, tr("How many shell holes Scatter puts (a battlefield)"));
    scatterForm->addRow(tr("Shell holes:"), m_shellHoles);
    m_techParts = count(40, tr("How many tech parts Scatter puts: crates, vents, hatches, consoles and pylons"));
    scatterForm->addRow(tr("Tech parts:"), m_techParts);
    feat->addLayout(scatterForm);
    auto* scatterRow = new QHBoxLayout;
    auto* scatter = new QPushButton(tr("Scatter"));
    scatter->setToolTip(tr("Put the craters, crags and paths at random"));
    auto* clear = new QPushButton(tr("Clear Scattered"));
    clear->setToolTip(tr("Take out the scattered ones (the ones you placed stay)"));
    scatterRow->addWidget(scatter);
    scatterRow->addWidget(clear);
    feat->addLayout(scatterRow);
    layout->addWidget(featBox);

    auto* printForm = new QFormLayout;
    m_smallest = spin(0.05, 2.0, 2, 0.05, tr(" mm"), tr("The finest detail your printer makes"));
    printForm->addRow(tr("Smallest detail:"), m_smallest);
    layout->addLayout(printForm);
    m_size = wrapped({});
    layout->addWidget(m_size);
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
        showFields();
        emit changed();
    };
    for (QDoubleSpinBox* b : {m_width, m_depth, m_thickness, m_bevel, m_hillHeight, m_hillSize, m_smallest, m_joinSpacing,
                              m_magnetDiameter, m_magnetDepth, m_textureSize})
        connect(b, &QDoubleSpinBox::valueChanged, this, changedHere);
    for (QSpinBox* b : {m_roughBox, m_seed})
        connect(b, &QSpinBox::valueChanged, this, changedHere);
    for (QComboBox* c : {m_base, m_edge, m_join, m_texture})
        connect(c, &QComboBox::currentIndexChanged, this, changedHere);
    connect(m_levelEdges, &QCheckBox::toggled, this, changedHere);
    connect(m_magnetUnder, &QCheckBox::toggled, this, changedHere);
    connect(m_rough, &QSlider::valueChanged, this, [this](int v) {
        const QSignalBlocker block(m_roughBox);
        m_roughBox->setValue(v);
        if (!m_rough->isSliderDown() && !m_loading) {
            readFields();
            emit changed();
        }
    });
    connect(m_rough, &QSlider::sliderReleased, this, [this] {
        readFields();
        emit changed();
    });
    connect(m_roughBox, &QSpinBox::valueChanged, this, [this](int v) {
        const QSignalBlocker block(m_rough);
        m_rough->setValue(v);
    });
    connect(another, &QPushButton::clicked, this,
            [this] { m_seed->setValue(int(QRandomGenerator::global()->bounded(1, 999999))); });
    const auto placer = [this](QPushButton* b, TerrainFeatureKind k) {
        connect(b, &QPushButton::clicked, this, [this, k](bool on) {
            setPlacing(on ? int(k) : -1);
            emit placeRequested(on ? int(k) : -1);
        });
    };
    placer(m_addCrater, TerrainFeatureKind::Crater);
    placer(m_addCrag, TerrainFeatureKind::Crag);
    placer(m_addPath, TerrainFeatureKind::Path);
    placer(m_addRiver, TerrainFeatureKind::River);
    placer(m_addTrench, TerrainFeatureKind::Trench);
    placer(m_addShellHole, TerrainFeatureKind::ShellHole);
    placer(m_addCrate, TerrainFeatureKind::Crate);
    placer(m_addVent, TerrainFeatureKind::Vent);
    placer(m_addHatch, TerrainFeatureKind::Hatch);
    placer(m_addConsole, TerrainFeatureKind::Console);
    placer(m_addPylon, TerrainFeatureKind::Pylon);
    placer(m_addPipe, TerrainFeatureKind::Pipe);
    placer(m_addMoat, TerrainFeatureKind::Moat);
    placer(m_addWell, TerrainFeatureKind::Well);
    placer(m_addRoad, TerrainFeatureKind::Road);
    placer(m_addPad, TerrainFeatureKind::Pad);
    connect(m_featureSurface, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_loading || m_selected < 0 || m_selected >= int(m_spec.features.size()))
            return;
        TerrainFeature& f = m_spec.features[std::size_t(m_selected)];
        f.surface = GroundTexture(std::max(i, 0));
        f.scattered = false;
        emit changed();
    });
    connect(m_featureEdged, &QCheckBox::toggled, this, [this](bool on) {
        if (m_loading || m_selected < 0 || m_selected >= int(m_spec.features.size()))
            return;
        TerrainFeature& f = m_spec.features[std::size_t(m_selected)];
        f.edged = on;
        f.scattered = false;
        showFeature();  // (a road's kerb height shown or not)
        emit changed();
    });
    connect(m_featureAngle, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (m_loading || m_selected < 0 || m_selected >= int(m_spec.features.size()))
            return;
        m_spec.features[std::size_t(m_selected)].angle = v;
        emit changed();
    });
    connect(m_resin, &QCheckBox::toggled, this, [this] {
        if (m_loading)
            return;
        readFields();
        emit changed();
    });
    connect(m_features, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_loading)
            return;
        m_selected = row;
        showFeature();
        emit selectionChanged(row);
    });
    for (QDoubleSpinBox* b : {m_featureSize, m_featureDepth})
        connect(b, &QDoubleSpinBox::valueChanged, this, [this] {
            if (m_loading || m_selected < 0 || m_selected >= int(m_spec.features.size()))
                return;
            TerrainFeature& f = m_spec.features[std::size_t(m_selected)];
            f.size = m_featureSize->value();
            f.depth = m_featureDepth->value();
            f.scattered = false;  // changed by hand: it stays
            fillFeatures();
            emit changed();
        });
    connect(remove, &QPushButton::clicked, this, [this] {
        if (m_selected < 0 || m_selected >= int(m_spec.features.size()))
            return;
        m_spec.features.erase(m_spec.features.begin() + m_selected);
        m_selected = std::min(m_selected, int(m_spec.features.size()) - 1);
        fillFeatures();
        emit changed();
        emit selectionChanged(m_selected);
    });
    const auto scatterNow = [this](bool none) {
        readFields();
        terrain::scatter(m_spec, none ? 0 : m_craters->value(), none ? 0 : m_crags->value(),
                         none ? 0 : m_paths->value(), QRandomGenerator::global()->generate(),
                         none ? 0 : m_shellHoles->value(), none ? 0 : m_techParts->value());
        QSettings s = preferences();
        s.setValue(QStringLiteral("terrain/craters"), m_craters->value());
        s.setValue(QStringLiteral("terrain/crags"), m_crags->value());
        s.setValue(QStringLiteral("terrain/paths"), m_paths->value());
        s.setValue(QStringLiteral("terrain/shellHoles"), m_shellHoles->value());
        s.setValue(QStringLiteral("terrain/techParts"), m_techParts->value());
        m_selected = -1;
        fillFeatures();
        emit changed();
        emit selectionChanged(-1);
    };
    connect(scatter, &QPushButton::clicked, this, [scatterNow] { scatterNow(false); });
    connect(clear, &QPushButton::clicked, this, [scatterNow] { scatterNow(true); });
    for (QWidget* w : findChildren<QAbstractSpinBox*>()) {
        w->setFocusPolicy(Qt::StrongFocus);
        w->installEventFilter(this);
    }
    for (QWidget* w : findChildren<QComboBox*>()) {
        w->setFocusPolicy(Qt::StrongFocus);
        w->installEventFilter(this);
    }
    m_rough->setFocusPolicy(Qt::StrongFocus);
    m_rough->installEventFilter(this);
    connect(m_apply, &QPushButton::clicked, this, &TerrainPanel::applyRequested);
    connect(cancel, &QPushButton::clicked, this, &TerrainPanel::cancelRequested);
}

bool TerrainPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Wheel) {
        if (auto* w = qobject_cast<QWidget*>(watched); w && !w->hasFocus()) {
            event->ignore();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void TerrainPanel::start(const TerrainSpec& spec, bool editing, bool base, bool tech)
{
    m_spec = spec;
    QSettings s = preferences();
    if (!editing) {
        m_spec.smallest = s.value(QStringLiteral("building/smallest"), 0.4).toDouble();
        m_spec.seed = std::uint32_t(QRandomGenerator::global()->bounded(1, 999999));
    }
    {
        const QSignalBlocker a(m_craters), b(m_crags), c(m_paths);
        m_craters->setValue(s.value(QStringLiteral("terrain/craters"), 3).toInt());
        m_crags->setValue(s.value(QStringLiteral("terrain/crags"), 2).toInt());
        m_paths->setValue(s.value(QStringLiteral("terrain/paths"), 1).toInt());
        m_shellHoles->setValue(s.value(QStringLiteral("terrain/shellHoles"), 0).toInt());
        m_techParts->setValue(s.value(QStringLiteral("terrain/techParts"), 0).toInt());
        if (tech || isTech(spec.texture)) {
            // A tech tile scatters tech parts, not craters.
            m_craters->setValue(0);
            m_crags->setValue(0);
            m_paths->setValue(0);
            m_shellHoles->setValue(0);
            m_techParts->setValue(s.value(QStringLiteral("terrain/techParts"), 0).toInt() > 0
                                      ? s.value(QStringLiteral("terrain/techParts")).toInt()
                                      : 6);
        }
    }
    m_selected = -1;
    m_title->setText(editing ? tr("Change the terrain") : base ? tr("New base") : tech ? tr("New tech tile") : tr("New terrain"));
    m_apply->setText(editing ? tr("Update Terrain") : base ? tr("Add Base") : tech ? tr("Add Tech Tile") : tr("Add Terrain"));
    setPlacing(-1);
    load();
    setStatus({}, false);
}

void TerrainPanel::setSpec(const TerrainSpec& spec)
{
    m_spec = spec;
    load();
}

void TerrainPanel::selectFeature(int index)
{
    m_selected = index;
    const QSignalBlocker block(m_features);
    m_features->setCurrentRow(index);
    showFeature();
}

void TerrainPanel::setPlacing(int kind)
{
    const QSignalBlocker a(m_addCrater), b(m_addCrag), c(m_addPath), d(m_addRiver), e(m_addTrench), f(m_addShellHole),
        g(m_addCrate), h(m_addVent), i(m_addHatch), j(m_addConsole), l(m_addPylon), m(m_addPipe), n(m_addMoat), o(m_addWell), p(m_addRoad), q(m_addPad);
    m_addRoad->setChecked(kind == int(TerrainFeatureKind::Road));
    m_addPad->setChecked(kind == int(TerrainFeatureKind::Pad));
    m_addMoat->setChecked(kind == int(TerrainFeatureKind::Moat));
    m_addWell->setChecked(kind == int(TerrainFeatureKind::Well));
    m_addCrate->setChecked(kind == int(TerrainFeatureKind::Crate));
    m_addVent->setChecked(kind == int(TerrainFeatureKind::Vent));
    m_addHatch->setChecked(kind == int(TerrainFeatureKind::Hatch));
    m_addConsole->setChecked(kind == int(TerrainFeatureKind::Console));
    m_addPylon->setChecked(kind == int(TerrainFeatureKind::Pylon));
    m_addPipe->setChecked(kind == int(TerrainFeatureKind::Pipe));
    m_addCrater->setChecked(kind == int(TerrainFeatureKind::Crater));
    m_addCrag->setChecked(kind == int(TerrainFeatureKind::Crag));
    m_addPath->setChecked(kind == int(TerrainFeatureKind::Path));
    m_addRiver->setChecked(kind == int(TerrainFeatureKind::River));
    m_addTrench->setChecked(kind == int(TerrainFeatureKind::Trench));
    m_addShellHole->setChecked(kind == int(TerrainFeatureKind::ShellHole));
}

void TerrainPanel::setStatus(const QString& text, bool problem)
{
    m_status->setText(text);
    m_status->setStyleSheet(problem ? QStringLiteral("color: #d04020;") : QString());
    m_status->setVisible(!text.isEmpty());
}

void TerrainPanel::load()
{
    m_loading = true;
    m_base->setCurrentIndex(int(m_spec.base));
    m_width->setValue(m_spec.width);
    m_depth->setValue(m_spec.depth);
    m_thickness->setValue(m_spec.baseThickness);
    m_edge->setCurrentIndex(int(m_spec.edge));
    m_bevel->setValue(m_spec.bevel);
    m_hillHeight->setValue(m_spec.hillHeight);
    m_hillSize->setValue(m_spec.hillSize);
    m_rough->setValue(int(std::lround(m_spec.roughness * 100)));
    m_roughBox->setValue(int(std::lround(m_spec.roughness * 100)));
    m_levelEdges->setChecked(m_spec.levelEdges);
    m_join->setCurrentIndex(int(m_spec.join));
    m_magnetUnder->setChecked(m_spec.magnetUnder);
    m_resin->setChecked(m_spec.waterForResin);
    m_texture->setCurrentIndex(int(m_spec.texture));
    m_textureSize->setValue(m_spec.textureSize);
    m_joinSpacing->setValue(m_spec.joinSpacing);
    m_magnetDiameter->setValue(m_spec.magnetDiameter);
    m_magnetDepth->setValue(m_spec.magnetDepth);
    m_seed->setValue(int(m_spec.seed));
    m_smallest->setValue(m_spec.smallest);
    m_loading = false;
    fillFeatures();
    showFields();
}

void TerrainPanel::readFields()
{
    m_spec.base = TerrainBase(m_base->currentIndex());
    m_spec.width = m_width->value();
    m_spec.depth = m_depth->value();
    m_spec.baseThickness = m_thickness->value();
    m_spec.edge = TerrainEdge(m_edge->currentIndex());
    m_spec.bevel = m_bevel->value();
    m_spec.hillHeight = m_hillHeight->value();
    m_spec.hillSize = m_hillSize->value();
    m_spec.roughness = m_roughBox->value() / 100.0;
    m_spec.levelEdges = m_levelEdges->isChecked();
    m_spec.join = TerrainJoin(m_join->currentIndex());
    m_spec.magnetUnder = m_magnetUnder->isChecked();
    m_spec.waterForResin = m_resin->isChecked();
    m_spec.texture = GroundTexture(m_texture->currentIndex());
    m_spec.textureSize = m_textureSize->value();
    m_spec.joinSpacing = m_joinSpacing->value();
    m_spec.magnetDiameter = m_magnetDiameter->value();
    m_spec.magnetDepth = m_magnetDepth->value();
    if (m_spec.join != TerrainJoin::None) {
        // What joining needs: straight sides (a round base becomes a rectangle), plain edges,
        // level at the edges, a base thick enough.
        if (m_spec.base == TerrainBase::Round)
            m_spec.base = TerrainBase::Rectangle;
        m_spec.edge = TerrainEdge::Plain;
        m_spec.levelEdges = true;
        m_spec.baseThickness = std::max(m_spec.baseThickness, m_spec.join == TerrainJoin::Clips
                                                                  ? terrain::kClipDepth + 1.0
                                                                  : m_spec.magnetDepth + 1.0);
        const bool was = m_loading;
        m_loading = true;
        m_base->setCurrentIndex(int(m_spec.base));
        m_edge->setCurrentIndex(int(m_spec.edge));
        m_levelEdges->setChecked(true);
        m_thickness->setValue(m_spec.baseThickness);
        m_loading = was;
    }
    m_spec.seed = std::uint32_t(m_seed->value());
    m_spec.smallest = m_smallest->value();
    preferences().setValue(QStringLiteral("building/smallest"), m_spec.smallest);
}

void TerrainPanel::showFields()
{
    {
        const QSignalBlocker a(m_printWidth), b(m_printDepth);
        m_printWidth->setValue(m_spec.width / m_spec.scale);
        m_printDepth->setValue(m_spec.depth / m_spec.scale);
    }
    const bool bevelled = m_spec.edge == TerrainEdge::Bevelled;
    m_bevelLabel->setVisible(bevelled);
    m_bevel->setVisible(bevelled);
    const bool joined = m_spec.join != TerrainJoin::None,
               magnets = m_spec.join == TerrainJoin::Magnets || m_spec.magnetUnder;
    m_joinDetails->setVisible(joined || magnets);
    m_joinSpacingLabel->setVisible(joined);
    m_joinSpacing->setVisible(joined);
    {
        const bool textured = m_spec.texture != GroundTexture::None;
        m_textureSizeLabel->setVisible(textured);
        m_textureSize->setVisible(textured);
        static const char* names[] = {"",           "Tuft size:", "Pebble size:", "Cobble size:", "Slab size:",
                                      "Lump size:", "Plate size:", "Pitch:",       "Slot length:"};
        m_textureSizeLabel->setText(tr(names[int(m_spec.texture)]));
    }
    // The figure base size that matches, or "your own".
    {
        int match = 0;
        for (int i = 1; i < m_preset->count(); ++i) {
            const QVariantList v = m_preset->itemData(i).toList();
            if (v.size() == 3 && v[0].toInt() == int(m_spec.base) && std::abs(v[1].toDouble() * m_spec.scale - m_spec.width) < 1.0 &&
                std::abs(v[2].toDouble() * m_spec.scale - m_spec.depth) < 1.0)
                match = i;
        }
        const QSignalBlocker block(m_preset);
        m_preset->setCurrentIndex(match);
    }
    for (QWidget* w : {static_cast<QWidget*>(m_magnetDiameterLabel), static_cast<QWidget*>(m_magnetDiameter),
                       static_cast<QWidget*>(m_magnetDepthLabel), static_cast<QWidget*>(m_magnetDepth)})
        w->setVisible(magnets);
    m_clipRow->setVisible(m_spec.join == TerrainJoin::Clips);
    showTileSize();
    const double k = 1.0 / m_spec.scale;
    m_size->setText(tr("On the plate: %1 x %2 mm, hills up to %3 mm above the base, at 1:%4")
                        .arg(m_spec.width * k, 0, 'f', 1)
                        .arg(m_spec.depth * k, 0, 'f', 1)
                        .arg(m_spec.hillHeight * k, 0, 'f', 1)
                        .arg(m_spec.scale));
}

// The tile size that matches its width and depth, or "your own".
void TerrainPanel::showTileSize()
{
    int match = 0;
    if (m_spec.base == TerrainBase::Rectangle)
        for (int i = 1; i < m_tileSize->count(); ++i) {
            const double mm = m_tileSize->itemData(i).toDouble() * m_spec.scale;
            if (std::abs(m_spec.width - mm) < 1.0 && std::abs(m_spec.depth - mm) < 1.0)
                match = i;
        }
    const QSignalBlocker block(m_tileSize);
    m_tileSize->setCurrentIndex(match);
}

void TerrainPanel::fillFeatures()
{
    const bool was = m_loading;
    m_loading = true;
    m_features->clear();
    for (const TerrainFeature& f : m_spec.features)
        m_features->addItem(tr("%1, %2 mm%3")
                                .arg(tr(terrain::title(f.kind)))
                                .arg(f.size, 0, 'f', 0)
                                .arg(f.scattered ? tr(" (scattered)") : QString()));
    if (m_selected >= int(m_spec.features.size()))
        m_selected = -1;
    m_features->setCurrentRow(m_selected);
    m_loading = was;
    showFeature();
}

void TerrainPanel::showFeature()
{
    const bool any = m_selected >= 0 && m_selected < int(m_spec.features.size());
    m_featureDetails->setVisible(any);
    if (!any)
        return;
    const TerrainFeature& f = m_spec.features[std::size_t(m_selected)];
    const bool was = m_loading;
    m_loading = true;
    switch (f.kind) {
    case TerrainFeatureKind::Crater:
        m_featureSizeLabel->setText(tr("Across:"));
        m_featureDepthLabel->setText(tr("Depth:"));
        m_featureDepth->setToolTip(tr("How deep the crater is"));
        break;
    case TerrainFeatureKind::Crag:
        m_featureSizeLabel->setText(tr("Across:"));
        m_featureDepthLabel->setText(tr("Height:"));
        m_featureDepth->setToolTip(tr("How high the rock stands out of the ground"));
        break;
    case TerrainFeatureKind::Path:
        m_featureSizeLabel->setText(tr("Width:"));
        m_featureDepthLabel->setText(tr("Sunk by:"));
        m_featureDepth->setToolTip(tr("How far the path is worn down into the ground"));
        break;
    case TerrainFeatureKind::River:
        m_featureSizeLabel->setText(tr("Width:"));
        m_featureDepthLabel->setText(tr("Depth:"));
        m_featureDepth->setToolTip(tr("How deep its bed is below the banks (the water a little below them)"));
        break;
    case TerrainFeatureKind::Trench:
        m_featureSizeLabel->setText(tr("Width:"));
        m_featureDepthLabel->setText(tr("Depth:"));
        m_featureDepth->setToolTip(tr("How deep it's dug (the base must be thick enough, or hills high enough, to take it)"));
        break;
    case TerrainFeatureKind::ShellHole:
        m_featureSizeLabel->setText(tr("Across:"));
        m_featureDepthLabel->setText(tr("Depth:"));
        m_featureDepth->setToolTip(tr("How deep the shell hole is"));
        break;
    case TerrainFeatureKind::Crate:
    case TerrainFeatureKind::Vent:
    case TerrainFeatureKind::Console:
    case TerrainFeatureKind::Pylon:
        m_featureSizeLabel->setText(tr("Across:"));
        m_featureDepthLabel->setText(tr("Height:"));
        m_featureDepth->setToolTip(tr("How tall it stands"));
        break;
    case TerrainFeatureKind::Hatch:
        m_featureSizeLabel->setText(tr("Across:"));
        m_featureDepthLabel->setText(tr("Height:"));
        m_featureDepth->setToolTip(tr("How far it stands up from the deck"));
        break;
    case TerrainFeatureKind::Moat:
        m_featureSizeLabel->setText(tr("Width:"));
        m_featureDepthLabel->setText(tr("Depth:"));
        m_featureDepth->setToolTip(tr("How deep its bed is below the bank (the water a little below the coping)"));
        break;
    case TerrainFeatureKind::Well:
        m_featureSizeLabel->setText(tr("Across:"));
        m_featureDepthLabel->setText(tr("Wall height:"));
        m_featureDepth->setToolTip(tr("How high its stone ring stands (the roof above it)"));
        break;
    case TerrainFeatureKind::Pad:
        m_featureSizeLabel->setText(tr("Width:"));
        m_featureDepthLabel->setText(tr("Length:"));
        m_featureDepth->setToolTip(tr("How long it is, along its turn (its level is the ground's there)"));
        break;
    case TerrainFeatureKind::Road:
        m_featureSizeLabel->setText(tr("Width:"));
        m_featureDepthLabel->setText(tr("Kerb height:"));
        m_featureDepth->setToolTip(tr("How far the pavements stand up from the road (with kerbs and pavements)"));
        break;
    case TerrainFeatureKind::Pipe:
        m_featureSizeLabel->setText(tr("Across:"));
        m_featureDepthLabel->setText(tr("Raised by:"));
        m_featureDepth->setToolTip(tr("How high its supports hold it off the ground"));
        break;
    }
    const bool laid = f.kind == TerrainFeatureKind::Path || f.kind == TerrainFeatureKind::Road;
    m_featureSurfaceBox->setVisible(laid);
    m_featureEdged->setVisible(laid);
    m_featureSurface->setItemText(0, f.kind == TerrainFeatureKind::Road ? tr("Tarmac (a centre line)") : tr("As the ground"));
    m_featureSurface->setCurrentIndex(int(f.surface));
    m_featureEdged->setText(f.kind == TerrainFeatureKind::Road ? tr("Kerbs and pavements") : tr("Edging stones"));
    m_featureEdged->setToolTip(f.kind == TerrainFeatureKind::Road
                                   ? tr("Kerbs each side, paved footways behind them up at the kerbs' height")
                                   : tr("Small stones set on edge along both sides"));
    m_featureEdged->setChecked(f.edged);
    m_featureDepthLabel->setVisible(!(f.kind == TerrainFeatureKind::Road && !f.edged));
    m_featureDepth->setVisible(!(f.kind == TerrainFeatureKind::Road && !f.edged));
    const bool turns = (isPart(f.kind) && !isLine(f.kind)) || f.kind == TerrainFeatureKind::Pad;
    m_featureAngleLabel->setVisible(turns);
    m_featureAngle->setVisible(turns);
    m_featureAngle->setValue(f.angle);
    m_featureSize->setValue(f.size);
    m_featureDepth->setValue(f.depth);
    m_loading = was;
}

}  // namespace forge::scenery
