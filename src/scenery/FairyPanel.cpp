// SPDX-License-Identifier: GPL-3.0-or-later
#include "FairyPanel.h"

#include "forge/core/FairyHouse.h"
#include "forge/core/Outline.h"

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
#include <QRandomGenerator>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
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

FairyPanel::FairyPanel(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    m_title = new QLabel;
    QFont bold = m_title->font();
    bold.setBold(true);
    m_title->setFont(bold);
    layout->addWidget(m_title);
    layout->addWidget(wrapped(tr("Sizes are real-world (millimetres); the house is made at the model scale.")));
    const QString real = tr(" mm");

    // The house.
    auto* houseBox = new QGroupBox(tr("House"));
    auto* house = new QVBoxLayout(houseBox);
    m_kind = new QComboBox;
    // (No snail shell from slice 140: one in an older file still opens, and is made as it was.)
    for (FairyKind k : {FairyKind::Stump, FairyKind::Toadstool, FairyKind::Log, FairyKind::Hill, FairyKind::Cottage,
                        FairyKind::Teapot, FairyKind::Boot, FairyKind::Pumpkin, FairyKind::Acorn})
        m_kind->addItem(tr(fairy::title(k)), int(k));
    m_kind->setToolTip(tr("A hollowed tree stump, a toadstool, a log on its side, a grassy hill, a "
                          "storybook cottage (built: crooked walls, a swooping roof), a teapot, an old boot, a pumpkin "
                          "or an acorn"));
    house->addWidget(labelled(tr("Kind:"), m_kind));
    auto* form = new QFormLayout;
    m_diameter = spin(300, 100000, 0, 100, real, tr("Across its body (a toadstool's stem)"));
    form->addRow(tr("Across:"), m_diameter);
    m_height = spin(300, 100000, 0, 100, real, {});
    m_heightLabel = new QLabel(tr("Height:"));
    form->addRow(m_heightLabel, m_height);
    house->addLayout(form);
    layout->addWidget(houseBox);

    // A storybook cottage's plan, walls and extras.
    auto* cottageBox = new QGroupBox(tr("Cottage"));
    m_cottageBox = cottageBox;
    auto* cottage = new QVBoxLayout(cottageBox);
    m_plan = new QComboBox;
    for (FairyPlan p : {FairyPlan::Rect, FairyPlan::L, FairyPlan::Round, FairyPlan::Drawn})
        m_plan->addItem(tr(fairy::title(p)));
    m_plan->setToolTip(tr("Its plan, as seen from above; or draw your own"));
    cottage->addWidget(labelled(tr("Plan:"), m_plan));
    // Drawing its plan (slice 138).
    m_drawFields = new QWidget;
    auto* drawLayout = new QVBoxLayout(m_drawFields);
    drawLayout->setContentsMargins(0, 0, 0, 0);
    m_drawStyle = new QComboBox;
    m_drawStyle->addItems({tr("Corners (straight walls)"), tr("Corners and curves"), tr("Freehand")});
    m_drawStyle->setToolTip(tr("Corners: click each corner. Corners and curves: the same, then drag the round handle "
                               "in a wall's middle to bend it. Freehand: hold the button down and draw round"));
    m_drawStyle->setCurrentIndex(std::clamp(preferences().value(QStringLiteral("fairy/drawStyle"), 0).toInt(), 0, 2));
    drawLayout->addWidget(labelled(tr("Draw with:"), m_drawStyle));
    m_draw = new QPushButton(tr("Draw Outline"));
    m_draw->setCheckable(true);
    m_draw->setToolTip(tr("Draw a new plan on the plate (it replaces this one)"));
    drawLayout->addWidget(m_draw);
    m_drawHelp = wrapped({});
    drawLayout->addWidget(m_drawHelp);
    m_removeCorner = new QPushButton(tr("Remove Corner"));
    m_removeCorner->setToolTip(tr("Take out the corner picked in the view (Delete does too)"));
    m_removeCorner->setEnabled(false);
    drawLayout->addWidget(m_removeCorner);
    cottage->addWidget(m_drawFields);
    m_walls = new QComboBox;
    m_walls->addItems({tr("Cobbled fieldstone"), tr("Smooth stucco"), tr("Brick")});
    m_walls->setToolTip(tr("What its walls are: rounded stones of mixed sizes, gently bulging plaster, or old bricks"));
    cottage->addWidget(labelled(tr("Walls:"), m_walls));
    auto* cform = new QFormLayout;
    m_depth = spin(600, 100000, 0, 100, real, tr("From front to back"));
    m_depthLabel = new QLabel(tr("Deep:"));
    cform->addRow(m_depthLabel, m_depth);
    cottage->addLayout(cform);
    m_posts = new QCheckBox(tr("Timber posts at its corners"));
    m_turret = new QCheckBox(tr("A turret at its front left"));
    m_steps = new QCheckBox(tr("Curved steps up to the door"));
    m_shutters = new QCheckBox(tr("Shutters and window boxes"));
    for (QCheckBox* c : {m_posts, m_turret, m_steps, m_shutters})
        cottage->addWidget(c);
    layout->addWidget(cottageBox);

    // Extras for any kind (slice 136): a chimney, ivy up the walls.
    auto* extrasBox = new QGroupBox(tr("Extras"));
    m_extrasBox = extrasBox;
    auto* extras = new QVBoxLayout(extrasBox);
    m_chimney = new QCheckBox(tr("A chimney"));
    m_chimney->setToolTip(tr("Half in its wall, rising past the roof"));
    extras->addWidget(m_chimney);
    m_chimneyStyle = new QComboBox;
    m_chimneyStyle->addItems({tr("Stacked stones (crooked)"), tr("A pipe with a hat")});
    m_chimneyStyle->setToolTip(tr("What the chimney is made of"));
    m_chimneyStyleBox = labelled(tr("Chimney style:"), m_chimneyStyle);
    extras->addWidget(m_chimneyStyleBox);
    m_ivy = new QCheckBox(tr("Add ivy"));
    m_ivy->setToolTip(tr("Ivy climbing its walls from the ground, round its doors and windows: its own piece, to colour apart"));
    extras->addWidget(m_ivy);
    auto* iform = new QFormLayout;
    m_ivyCover = new QSpinBox;
    m_ivyCover->setRange(5, 100);
    m_ivyCover->setSingleStep(5);
    m_ivyCover->setSuffix(tr(" %"));
    m_ivyCover->setKeyboardTracking(false);
    m_ivyCover->setToolTip(tr("About how much of the walls the ivy covers"));
    m_ivyLabel = new QLabel(tr("Ivy cover:"));
    iform->addRow(m_ivyLabel, m_ivyCover);
    extras->addLayout(iform);
    layout->addWidget(extrasBox);

    // The roof.
    auto* roofBox = new QGroupBox(tr("Roof"));
    m_roofBox = roofBox;
    auto* roof = new QVBoxLayout(roofBox);
    m_roof = new QComboBox;
    m_roof->setToolTip(tr("Thatch: thick, in courses, the straw running down. A mushroom cap, spotted. Shingles in "
                          "scalloped rows"));
    roof->addWidget(labelled(tr("Roof:"), m_roof));
    m_roofDetails = new QWidget;
    auto* roofForm = new QFormLayout(m_roofDetails);
    roofForm->setContentsMargins(0, 0, 0, 0);
    m_roofWidth = spin(300, 100000, 0, 100, real, tr("Across the roof, at its eaves (the cap's rim)"));
    m_roofWidthLabel = new QLabel(tr("Roof across:"));
    roofForm->addRow(m_roofWidthLabel, m_roofWidth);
    m_overhang = spin(0, 5000, 0, 50, real, tr("How far its eaves reach past the walls"));
    m_overhangLabel = new QLabel(tr("Overhang:"));
    roofForm->addRow(m_overhangLabel, m_overhang);
    m_roofHeight = spin(100, 100000, 0, 100, real, tr("How far it rises"));
    m_roofHeightLabel = new QLabel(tr("Roof height:"));
    roofForm->addRow(m_roofHeightLabel, m_roofHeight);
    m_spots = new QCheckBox(tr("Spots on the cap"));
    roofForm->addRow(m_spots);
    m_moss = new QCheckBox(tr("Add moss"));
    m_moss->setToolTip(tr("Rough, tufted patches of moss here and there on the roof"));
    roofForm->addRow(m_moss);
    m_mossCover = new QSpinBox;
    m_mossCover->setRange(5, 100);
    m_mossCover->setSingleStep(5);
    m_mossCover->setSuffix(tr(" %"));
    m_mossCover->setKeyboardTracking(false);
    m_mossCover->setToolTip(tr("About how much of the roof the moss covers"));
    m_mossLabel = new QLabel(tr("Moss cover:"));
    roofForm->addRow(m_mossLabel, m_mossCover);
    m_roofSeparate = new QCheckBox(tr("The roof its own shape (it lifts off)"));
    m_roofSeparate->setToolTip(tr("Printed apart and set on; lift it off to see or furnish inside"));
    roofForm->addRow(m_roofSeparate);
    roof->addWidget(m_roofDetails);
    layout->addWidget(roofBox);

    // Doors and windows.
    auto* openBox = new QGroupBox(tr("Doors and windows"));
    auto* open = new QVBoxLayout(openBox);
    auto* adds = new QHBoxLayout;
    m_addDoor = new QPushButton(tr("Add Door"));
    m_addDoor->setCheckable(true);
    m_addWindow = new QPushButton(tr("Add Window"));
    m_addWindow->setCheckable(true);
    adds->addWidget(m_addDoor);
    adds->addWidget(m_addWindow);
    open->addLayout(adds);
    open->addWidget(wrapped(tr("Click on the house to put it there. Click one to pick it; drag it to move it.")));
    m_openings = new QListWidget;
    m_openings->setMaximumHeight(100);
    open->addWidget(m_openings);
    m_openingDetails = new QWidget;
    auto* details = new QVBoxLayout(m_openingDetails);
    details->setContentsMargins(0, 0, 0, 0);
    m_shape = new QComboBox;
    for (FairyShape sh : {FairyShape::Round, FairyShape::Arched, FairyShape::Crooked})
        m_shape->addItem(tr(fairy::title(sh)));
    m_shape->setToolTip(tr("Round, arched (round-topped), or crooked (leaning, coming to a soft peak)"));
    details->addWidget(labelled(tr("Shape:"), m_shape));
    auto* openForm = new QFormLayout;
    m_openWidth = spin(150, 20000, 0, 50, real, {});
    openForm->addRow(tr("Width:"), m_openWidth);
    m_openHeight = spin(150, 20000, 0, 50, real, {});
    openForm->addRow(tr("Height:"), m_openHeight);
    m_bottom = spin(0, 100000, 0, 50, real, tr("How high its foot is off the ground"));
    m_bottomLabel = new QLabel(tr("Bottom's height:"));
    openForm->addRow(m_bottomLabel, m_bottom);
    details->addLayout(openForm);
    m_bars = new QCheckBox(tr("Bars across it"));
    details->addWidget(m_bars);
    m_doorSet = new QComboBox;
    m_doorSet->addItems({tr("Set into the wall"), tr("Standing proud")});
    m_doorSet->setToolTip(tr("The door is flat. Set in: its face at the wall's deepest point there, the wall cut back "
                             "flat round it. Proud: standing out at the wall's farthest point, the wall built out "
                             "flat behind it"));
    m_doorSetBox = labelled(tr("Door:"), m_doorSet);
    details->addWidget(m_doorSetBox);
    auto* remove = new QPushButton(tr("Remove"));
    details->addWidget(remove);
    open->addWidget(m_openingDetails);
    layout->addWidget(openBox);

    auto* more = new QFormLayout;
    m_seed = new QSpinBox;
    m_seed->setRange(1, 999999);
    m_seed->setToolTip(tr("Another house of the same kind: its roots, bark, spots and grass differ"));
    more->addRow(tr("Variation:"), m_seed);
    m_smallest = spin(0.1, 2.0, 2, 0.05, tr(" mm"), tr("The finest detail your printer makes (a 0.4 mm nozzle: about 0.4)"));
    more->addRow(tr("Smallest detail:"), m_smallest);
    layout->addLayout(more);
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

    for (QWidget* w : findChildren<QWidget*>())
        if (qobject_cast<QComboBox*>(w) || qobject_cast<QAbstractSpinBox*>(w)) {
            w->setFocusPolicy(Qt::StrongFocus);
            w->installEventFilter(this);
        }

    connect(m_draw, &QPushButton::toggled, this, [this](bool on) {
        showKind();
        if (!m_loading)
            emit drawRequested(on);
    });
    connect(m_removeCorner, &QPushButton::clicked, this, [this] { emit removeCornerRequested(); });
    connect(m_drawStyle, &QComboBox::currentIndexChanged, this, [this](int i) {
        preferences().setValue(QStringLiteral("fairy/drawStyle"), i);
        showKind();
        emit drawStyleChanged();
    });
    const auto edited = [this] {
        if (m_loading)
            return;
        readFields();
        emit changed();
    };
    for (QDoubleSpinBox* b : {m_diameter, m_height, m_roofWidth, m_roofHeight, m_smallest, m_depth, m_overhang})
        connect(b, &QDoubleSpinBox::valueChanged, this, edited);
    connect(m_seed, &QSpinBox::valueChanged, this, edited);
    connect(m_mossCover, &QSpinBox::valueChanged, this, edited);
    connect(m_ivyCover, &QSpinBox::valueChanged, this, edited);
    for (QCheckBox* c : {m_spots, m_moss, m_roofSeparate, m_posts, m_turret, m_steps, m_shutters})
        connect(c, &QCheckBox::toggled, this, edited);
    for (QCheckBox* c : {m_chimney, m_ivy})
        connect(c, &QCheckBox::toggled, this, [this, edited] {
            edited();
            showKind();
        });
    for (QComboBox* c : {m_plan, m_walls, m_chimneyStyle})
        connect(c, &QComboBox::currentIndexChanged, this, edited);
    connect(m_roof, &QComboBox::currentIndexChanged, this, [this, edited] {
        edited();
        showKind();
    });
    connect(m_kind, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_loading || i < 0)
            return;
        // Its usual sizes, roof, door and window.
        m_spec = fairy::defaults(FairyKind(m_kind->itemData(i).toInt()), m_spec);
        m_selected = -1;
        load();
        emit changed();
        emit selectionChanged(-1);
    });
    connect(m_addDoor, &QPushButton::toggled, this, [this](bool on) { setPlacing(on ? kDoor : m_placing == kDoor ? kNone : m_placing); });
    connect(m_addWindow, &QPushButton::toggled, this, [this](bool on) { setPlacing(on ? kWindow : m_placing == kWindow ? kNone : m_placing); });
    connect(m_openings, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_loading)
            return;
        m_selected = row;
        showOpening();
        emit selectionChanged(row);
    });
    const auto openingEdited = [this] {
        if (m_loading || m_selected < 0 || m_selected >= int(m_spec.openings.size()))
            return;
        FairyOpening& o = m_spec.openings[std::size_t(m_selected)];
        o.shape = FairyShape(m_shape->currentIndex());
        o.width = m_openWidth->value();
        o.height = m_openHeight->value();
        o.bottom = m_bottom->value();
        o.bars = m_bars->isChecked();
        o.proud = m_doorSet->currentIndex() == 1;
        fillOpenings();
        emit changed();
    };
    connect(m_shape, &QComboBox::currentIndexChanged, this, openingEdited);
    for (QDoubleSpinBox* b : {m_openWidth, m_openHeight, m_bottom})
        connect(b, &QDoubleSpinBox::valueChanged, this, openingEdited);
    connect(m_bars, &QCheckBox::toggled, this, openingEdited);
    connect(m_doorSet, &QComboBox::currentIndexChanged, this, openingEdited);
    connect(remove, &QPushButton::clicked, this, [this] {
        if (m_selected < 0 || m_selected >= int(m_spec.openings.size()))
            return;
        m_spec.openings.erase(m_spec.openings.begin() + m_selected);
        m_selected = -1;
        fillOpenings();
        emit changed();
        emit selectionChanged(-1);
    });
    connect(cancel, &QPushButton::clicked, this, &FairyPanel::cancelRequested);
    connect(m_apply, &QPushButton::clicked, this, &FairyPanel::applyRequested);
}

bool FairyPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Wheel) {
        if (auto* w = qobject_cast<QWidget*>(watched); w && !w->hasFocus()) {
            event->ignore();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void FairyPanel::start(const FairyHouseSpec& spec, bool editing)
{
    m_spec = spec;
    if (!editing) {
        m_spec.smallest = preferences().value(QStringLiteral("building/smallest"), 0.4).toDouble();
        m_spec.seed = std::uint32_t(QRandomGenerator::global()->bounded(1, 999999));
    }
    m_title->setText(editing ? tr("Change the fairy house") : tr("New fairy house"));
    m_apply->setText(editing ? tr("Update House") : tr("Add House"));
    m_selected = -1;
    m_placing = kNone;
    load();
    setStatus({}, false);
}

void FairyPanel::setSpec(const FairyHouseSpec& spec)
{
    m_spec = spec;
    load();
}

void FairyPanel::setStatus(const QString& text, bool problem)
{
    m_status->setText(text);
    m_status->setStyleSheet(problem ? QStringLiteral("color: #d04020;") : QString());
    m_status->setVisible(!text.isEmpty());
}

void FairyPanel::stopPlacing() { setPlacing(kNone); }

void FairyPanel::setPlacing(int what)
{
    m_placing = what;
    {
        const QSignalBlocker a(m_addDoor), b(m_addWindow);
        m_addDoor->setChecked(what == kDoor);
        m_addWindow->setChecked(what == kWindow);
    }
    emit placingChanged(what);
}

void FairyPanel::selectOpening(int i)
{
    m_selected = i;
    const QSignalBlocker block(m_openings);
    fillOpenings();
}

void FairyPanel::load()
{
    if (m_spec.roof == FairyRoof::Moss) {  // (a mossy mound, from before: moss on shingles now)
        m_spec.roof = FairyRoof::Swoop;
        m_spec.moss = true;
        m_spec.mossCover = std::max(m_spec.mossCover, 70.0);
    }
    m_loading = true;
    m_kind->setCurrentIndex(m_kind->findData(int(m_spec.kind)));
    m_diameter->setValue(m_spec.diameter);
    m_height->setValue(m_spec.height);
    m_roof->clear();
    for (FairyRoof r : fairy::roofsFor(m_spec.kind))
        m_roof->addItem(tr(fairy::title(r)), int(r));
    m_roof->setCurrentIndex(std::max(0, m_roof->findData(int(m_spec.roof))));
    m_roofWidth->setValue(m_spec.roofWidth);
    m_roofHeight->setValue(m_spec.roofHeight);
    m_spots->setChecked(m_spec.spots);
    m_roofSeparate->setChecked(m_spec.roofSeparate);
    m_moss->setChecked(m_spec.moss);
    m_mossCover->setValue(int(std::lround(m_spec.mossCover)));
    m_plan->setCurrentIndex(int(m_spec.plan));
    m_walls->setCurrentIndex(int(m_spec.walls));
    m_depth->setValue(m_spec.depth);
    m_overhang->setValue(m_spec.overhang);
    m_posts->setChecked(m_spec.posts);
    m_chimney->setChecked(m_spec.chimney);
    m_chimneyStyle->setCurrentIndex(int(m_spec.chimneyStyle));
    m_ivy->setChecked(m_spec.ivy);
    m_ivyCover->setValue(int(std::lround(m_spec.ivyCover)));
    m_turret->setChecked(m_spec.turret);
    m_steps->setChecked(m_spec.steps);
    m_shutters->setChecked(m_spec.shutters);
    m_seed->setValue(int(m_spec.seed));
    m_smallest->setValue(m_spec.smallest);
    m_loading = false;
    showKind();
    fillOpenings();
}

void FairyPanel::readFields()
{
    m_spec.diameter = m_diameter->value();
    m_spec.height = m_height->value();
    if (m_roof->currentIndex() >= 0)
        m_spec.roof = FairyRoof(m_roof->currentData().toInt());
    m_spec.roofWidth = m_roofWidth->value();
    m_spec.roofHeight = m_roofHeight->value();
    m_spec.spots = m_spots->isChecked();
    m_spec.roofSeparate = m_roofSeparate->isChecked();
    m_spec.moss = m_moss->isChecked();
    m_spec.mossCover = m_mossCover->value();
    if (const FairyPlan np = FairyPlan(m_plan->currentIndex()); np != m_spec.plan)
        m_spec = fairy::withPlan(m_spec, np);
    m_spec.walls = FairyWalls(m_walls->currentIndex());
    if (m_spec.plan == FairyPlan::Drawn && m_spec.outline.size() >= 3) {
        // A drawn plan's width or depth typed in: the outline stretched to it, about its middle.
        if (std::abs(m_diameter->value() - m_spec.diameter) > 0.5 || std::abs(m_depth->value() - m_spec.depth) > 0.5) {
            double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
            for (const auto& p : outline::polygon(m_spec.outline))
                x0 = std::min(x0, p[0]), y0 = std::min(y0, p[1]), x1 = std::max(x1, p[0]), y1 = std::max(y1, p[1]);
            const double sx = m_diameter->value() / std::max(1.0, x1 - x0), sy = m_depth->value() / std::max(1.0, y1 - y0);
            const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
            std::vector<OutlinePoint> o = m_spec.outline;
            for (OutlinePoint& p : o)
                p.x = std::round(cx + (p.x - cx) * sx), p.y = std::round(cy + (p.y - cy) * sy);
            m_spec = fairy::withOutline(m_spec, o);
        }
    } else {
        m_spec.depth = m_spec.plan == FairyPlan::Round ? m_spec.diameter : m_depth->value();
    }
    m_spec.overhang = m_overhang->value();
    m_spec.posts = m_posts->isChecked();
    m_spec.chimney = m_chimney->isChecked();
    m_spec.chimneyStyle = FairyChimney(m_chimneyStyle->currentIndex());
    m_spec.ivy = m_ivy->isChecked();
    m_spec.ivyCover = m_ivyCover->value();
    m_spec.turret = m_turret->isChecked();
    m_spec.steps = m_steps->isChecked();
    m_spec.shutters = m_shutters->isChecked();
    m_spec.seed = std::uint32_t(m_seed->value());
    m_spec.smallest = m_smallest->value();
    preferences().setValue(QStringLiteral("building/smallest"), m_spec.smallest);
    showKind();
}

void FairyPanel::showKind()
{
    const bool roofs = fairy::roofsFor(m_spec.kind).size() > 1 || fairy::roofsFor(m_spec.kind)[0] != FairyRoof::None;
    m_roofBox->setVisible(roofs);
    m_roofDetails->setVisible(roofs && m_spec.roof != FairyRoof::None);
    m_spots->setVisible(m_spec.roof == FairyRoof::Cap);
    m_mossCover->setVisible(m_spec.moss);
    m_mossLabel->setVisible(m_spec.moss);
    const bool cottage = m_spec.kind == FairyKind::Cottage;
    m_cottageBox->setVisible(cottage);
    m_drawFields->setVisible(cottage && m_spec.plan == FairyPlan::Drawn);
    switch (m_drawStyle->currentIndex()) {
    case kCorners:
    case kCurves:
        m_drawHelp->setText(m_draw->isChecked()
                                ? tr("Click each corner on the plate (they snap square and to a 100 mm grid; hold Shift "
                                     "to place freely). Click the first corner again, or press Enter, to close it. Esc stops.")
                                : m_drawStyle->currentIndex() == kCurves
                                    ? tr("Drag the round handle in a wall's middle to bend it (back to the middle: straight), "
                                         "the orange posts to move corners. Double-click a wall to put a corner in; Delete "
                                         "takes the picked corner out.")
                                    : tr("Drag the orange posts to move corners. Double-click a wall to put a corner in; pick a "
                                         "corner and press Delete (or Remove Corner) to take it out."));
        break;
    default:
        m_drawHelp->setText(m_draw->isChecked()
                                ? tr("Hold the left button down and draw round the plan on the plate; let go to finish (it "
                                     "closes itself).")
                                : tr("Drag the orange posts to move corners. Double-click a wall to put a corner in; Delete "
                                     "takes the picked corner out."));
        break;
    }
    m_extrasBox->setVisible(m_spec.kind != FairyKind::Snail);
    m_chimneyStyleBox->setVisible(m_spec.chimney);
    m_ivyCover->setVisible(m_spec.ivy);
    m_ivyLabel->setVisible(m_spec.ivy);
    m_depth->setVisible(cottage && m_spec.plan != FairyPlan::Round);
    m_depthLabel->setVisible(cottage && m_spec.plan != FairyPlan::Round);
    m_posts->setEnabled(m_spec.plan != FairyPlan::Round);
    const bool flat = m_spec.roof == FairyRoof::Flat;  // (a stump's lid: as wide as its top)
    m_roofWidth->setVisible(!cottage && !flat);
    m_roofWidthLabel->setVisible(!cottage && !flat);
    m_roofHeight->setVisible(!flat);
    m_roofHeightLabel->setVisible(!flat);
    m_overhang->setVisible(cottage);
    m_overhangLabel->setVisible(cottage);
    m_heightLabel->setText(m_spec.kind == FairyKind::Log ? tr("Length:") : tr("Height:"));
    m_height->setToolTip(m_spec.kind == FairyKind::Log ? tr("The log's length") : tr("Its body's height (under the roof)"));
    m_height->setVisible(m_spec.kind != FairyKind::Snail);
    m_heightLabel->setVisible(m_spec.kind != FairyKind::Snail);
    const double k = 1.0 / m_spec.scale;
    const double across = cottage ? std::max(m_spec.diameter, m_spec.depth * (m_spec.plan == FairyPlan::L ? 1.5 : 1.0)) + 2 * m_spec.overhang
                                  : std::max(m_spec.diameter, m_spec.roof != FairyRoof::None && roofs ? m_spec.roofWidth : 0.0);
    const double high = m_spec.kind == FairyKind::Log ? m_spec.diameter : m_spec.kind == FairyKind::Snail ? 1.9 * m_spec.diameter
                        : m_spec.height + (m_spec.roof != FairyRoof::None && roofs ? m_spec.roofHeight : 0.0);
    const double longest = m_spec.kind == FairyKind::Log ? m_spec.height : m_spec.kind == FairyKind::Snail ? 2.6 * m_spec.diameter / 2 * 1.0 : across;
    m_size->setText(tr("On the plate: about %1 mm across, %2 mm high, at 1:%3.")
                        .arg(std::max(across, longest) * k, 0, 'f', 1)
                        .arg(high * k, 0, 'f', 1)
                        .arg(m_spec.scale));
}

void FairyPanel::fillOpenings()
{
    const bool was = m_loading;
    m_loading = true;
    m_openings->clear();
    for (const FairyOpening& o : m_spec.openings) {
        const double a = std::remainder(o.angle + 90.0, 360.0);  // 0 at the front
        const QString where = std::abs(a) < 20 ? tr("front") : std::abs(a) > 160 ? tr("back") : a > 0 ? tr("right") : tr("left");
        m_openings->addItem(tr("%1 %2, %3, %4 × %5 mm")
                                .arg(tr(fairy::title(o.shape)), o.door ? tr("door") : tr("window"), where)
                                .arg(o.width, 0, 'f', 0)
                                .arg(o.height, 0, 'f', 0));
    }
    if (m_selected >= int(m_spec.openings.size()))
        m_selected = -1;
    m_openings->setCurrentRow(m_selected);
    m_loading = was;
    showOpening();
}

void FairyPanel::showOpening()
{
    const bool any = m_selected >= 0 && m_selected < int(m_spec.openings.size());
    m_openingDetails->setVisible(any);
    if (!any)
        return;
    const FairyOpening& o = m_spec.openings[std::size_t(m_selected)];
    const bool was = m_loading;
    m_loading = true;
    m_shape->setCurrentIndex(int(o.shape));
    m_openWidth->setValue(o.width);
    m_openHeight->setValue(o.height);
    m_bottom->setValue(o.bottom);
    m_bars->setChecked(o.bars);
    m_bars->setVisible(!o.door);
    m_doorSet->setCurrentIndex(o.proud ? 1 : 0);
    m_doorSetBox->setVisible(o.door);
    m_loading = was;
}

int FairyPanel::drawStyle() const
{
    return m_drawStyle->currentIndex();
}

void FairyPanel::setDrawing(bool on)
{
    m_loading = true;
    m_draw->setChecked(on);
    m_loading = false;
    showKind();
}

void FairyPanel::setPickedCorner(int i)
{
    m_removeCorner->setEnabled(i >= 0 && m_spec.plan == FairyPlan::Drawn && m_spec.outline.size() > 3);
}

}  // namespace forge::scenery
