// SPDX-License-Identifier: GPL-3.0-or-later
#include "SceneryWindow.h"

#include "BuildInfo.h"
#include "BuildingPanel.h"
#include "RockPanel.h"
#include "TerrainPanel.h"
#include "TreePanel.h"
#include "FairyPanel.h"
#include "BoundaryPanel.h"
#include "FitPanel.h"
#include "PlaneMarks.h"
#include "Theme.h"
#include "Viewport.h"
#include "forge/core/Commands.h"
#include "forge/core/Hinge.h"
#include "forge/core/Terrain.h"
#include "forge/core/Kit.h"
#include "KitDialog.h"
#include "forge/core/Picking.h"
#include "forge/core/Export.h"
#include "forge/core/MeshKernel.h"
#include "forge/core/Outline.h"
#include "forge/core/FileFormat.h"
#include "forge/core/Updates.h"
#include "forge/core/Layout.h"
#include "forge/core/SceneryFit.h"
#include "forge/core/BuildingPanels.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QGuiApplication>
#include <QDesktopServices>
#include <QDockWidget>
#include <tuple>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPushButton>
#include <QScrollArea>
#include <QStyle>
#include <QScrollBar>
#include <QShortcut>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <QPointer>
#include <QUrl>
#include <QVBoxLayout>

#include <filesystem>
#include <thread>

namespace forge::scenery {

namespace {

// Scenery's own settings.
QSettings preferences()
{
    return QSettings(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("Forge3D"),
                     QStringLiteral("Forge3D Scenery"));
}
// Forge3D's, for what the two share: the printer's plate.
QSettings forgePreferences()
{
    return QSettings(QSettings::NativeFormat, QSettings::UserScope, QStringLiteral("Forge3D"), QStringLiteral("Forge3D"));
}

// What's wrong with a split's cuts for the pieces that go with the shape being split (its
// roof...): too long anywhere the cuts leave them (a cut missing them is no matter).
std::vector<std::string> ownProblems(const Document& doc, const std::vector<ObjectId>& own, const FitPlan& plan,
                                     const std::array<double, 3>& volume, const KeyOptions& keys)
{
    std::vector<std::string> out;
    for (ObjectId id : own)
        for (const std::string& p : fitProblems(doc, id, plan, volume, keys))
            if (p.find("misses") == std::string::npos && p.find("cross inside") == std::string::npos)
                out.push_back(doc.find(id)->name + ": " + p);
    return out;
}

std::filesystem::path toPath(const QString& s)
{
#ifdef _WIN32
    return std::filesystem::path(s.toStdWString());
#else
    return std::filesystem::path(s.toStdString());
#endif
}

QMatrix4x4 toQMatrix(const Transform& t)
{
    const auto f = [&t](int r, int c) { return static_cast<float>(t.m[r][c]); };
    return QMatrix4x4(f(0, 0), f(0, 1), f(0, 2), f(0, 3),  //
                      f(1, 0), f(1, 1), f(1, 2), f(1, 3),  //
                      f(2, 0), f(2, 1), f(2, 2), f(2, 3),  //
                      0.0f, 0.0f, 0.0f, 1.0f);
}

QString versionText()
{
    const QString label = QString::fromLatin1(build::kReleaseLabel);
    return label.isEmpty() ? QString::fromLatin1(build::kVersion)
                           : QStringLiteral("%1 %2").arg(QString::fromLatin1(build::kVersion), label);
}

}  // namespace

SceneryWindow::SceneryWindow()
{
    setWindowIcon(QIcon(QStringLiteral(":/scenery/scenery.png")));
    resize(1400, 860);

    // The ribbon above the view.
    auto* central = new QWidget;
    auto* column = new QVBoxLayout(central);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(buildRibbon());
    m_viewport = new app::Viewport;
    column->addWidget(m_viewport, 1);
    m_lookBox->setCurrentIndex(std::clamp(preferences().value(QStringLiteral("scenery/look"), 0).toInt(), 0, 1));
    m_viewport->setLook(m_lookBox->currentIndex() == 1 ? app::Viewport::Look::SeeThrough : app::Viewport::Look::Solid);
    setCentralWidget(central);

    // The shapes in the model.
    auto* dock = new QDockWidget(tr("Objects"), this);
    dock->setObjectName(QStringLiteral("objects"));
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    m_objects = new QListWidget;
    m_objects->setSelectionMode(QAbstractItemView::SingleSelection);
    m_objects->setToolTip(tr("Click a shape to pick it (or click it in the view), then drag its arrows to move it; "
                             "double-click a building, rock, terrain or tree to change it"));
    dock->setWidget(m_objects);
    addDockWidget(Qt::LeftDockWidgetArea, dock);
    connect(m_objects, &QListWidget::currentRowChanged, this, [this](int row) {
        if (designing())
            return;
        m_selected = row >= 0 && row < int(m_rows.size()) ? m_rows[std::size_t(row)] : kInvalidId;
        refreshScene();
        refreshCommands();
    });
    connect(m_objects, &QListWidget::itemDoubleClicked, this, [this] {
        if (!designing() && m_editBuilding->isEnabled())
            changeSelected();
    });

    // The building designer's panel, on the right while it's open.
    m_panelDock = new QDockWidget(tr("Building"), this);
    m_panelDock->setObjectName(QStringLiteral("building"));
    m_panelDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    m_buildingPanel = new BuildingPanel;
    scroll->setWidget(m_buildingPanel);
    scroll->setMinimumWidth(330);
    m_panelDock->setWidget(scroll);
    addDockWidget(Qt::RightDockWidgetArea, m_panelDock);
    m_panelDock->hide();
    m_detailTimer = new QTimer(this);
    m_detailTimer->setSingleShot(true);
    m_detailTimer->setInterval(500);
    connect(m_detailTimer, &QTimer::timeout, this, [this] { requestDetail(); });
    connect(m_buildingPanel, &BuildingPanel::changed, this, [this] {
        updateBuildingPreview(true);
        m_detailTimer->start();
    });
    connect(m_buildingPanel, &BuildingPanel::placeRequested, this, [this](int kind) {
        m_build.placing = kind;
        statusBar()->showMessage(kind < 0                              ? QString()
                                 : kind == BuildingPanel::kPlaceTower ? tr("Click a corner's post or a wall where the tower goes.")
                                                                      : tr("Click on a wall or a tower where the %1 goes.")
                                                                            .arg(tr(building::title(OpeningKind(kind))).toLower()));
    });
    connect(m_buildingPanel, &BuildingPanel::towerSelectionChanged, this, [this](int i) {
        if (i >= 0)
            m_buildingPanel->selectOpening(-1);
        updateBuildingPreview(true);
        m_detailTimer->start();
    });
    connect(m_buildingPanel, &BuildingPanel::selectionChanged, this, [this] {
        updateBuildingPreview(true);  // the marker
        m_detailTimer->start();
    });
    connect(m_buildingPanel, &BuildingPanel::applyRequested, this, [this] { applyBuilding(); });
    connect(m_buildingPanel, &BuildingPanel::drawRequested, this, [this](bool on) {
        if (!m_build.active)
            return;
        m_build.drawing = on;
        m_build.draft.clear();
        m_build.freehand.clear();
        m_build.hover.reset();
        m_build.placing = -1;
        m_buildingPanel->setPlacing(-1);
        updateDraft();
        refreshScene();
        if (on) {
            m_viewport->setFocus();
            statusBar()->showMessage(m_buildingPanel->drawStyle() == BuildingPanel::kFreehand
                                         ? tr("Hold the left button and draw round the outline on the plate; let go to finish. Esc stops.")
                                         : tr("Click each corner on the plate (Shift: freely); click the first again, or press Enter, to close. Esc stops."));
        } else {
            statusBar()->clearMessage();
        }
    });
    connect(m_buildingPanel, &BuildingPanel::removeCornerRequested, this, [this] { deleteSelected(); });
    connect(m_buildingPanel, &BuildingPanel::drawStyleChanged, this, [this] {
        if (m_build.active)
            updateBuildingPreview(true);
    });
    connect(m_buildingPanel, &BuildingPanel::cancelRequested, this, [this] { endBuilding(); });

    // The rock designer's panel, in the same place.
    m_rockDock = new QDockWidget(tr("Rock"), this);
    m_rockDock->setObjectName(QStringLiteral("rock"));
    m_rockDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    auto* rockScroll = new QScrollArea;
    rockScroll->setWidgetResizable(true);
    rockScroll->setFrameShape(QFrame::NoFrame);
    m_rockPanel = new RockPanel;
    rockScroll->setWidget(m_rockPanel);
    rockScroll->setMinimumWidth(330);
    m_rockDock->setWidget(rockScroll);
    addDockWidget(Qt::RightDockWidgetArea, m_rockDock);
    m_rockDock->hide();
    m_rockTimer = new QTimer(this);
    m_rockTimer->setSingleShot(true);
    m_rockTimer->setInterval(500);
    connect(m_rockTimer, &QTimer::timeout, this, [this] { requestRockDetail(); });
    connect(m_rockPanel, &RockPanel::changed, this, [this] {
        updateRockPreview();
        m_rockTimer->start();
    });
    connect(m_rockPanel, &RockPanel::applyRequested, this, [this] { applyRock(); });
    connect(m_rockPanel, &RockPanel::cancelRequested, this, [this] { endRock(); });

    // The tree designer's panel, in the same place.
    m_treeDock = new QDockWidget(tr("Tree"), this);
    m_treeDock->setObjectName(QStringLiteral("tree"));
    m_treeDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    auto* treeScroll = new QScrollArea;
    treeScroll->setWidgetResizable(true);
    treeScroll->setFrameShape(QFrame::NoFrame);
    m_treePanel = new TreePanel;
    treeScroll->setWidget(m_treePanel);
    treeScroll->setMinimumWidth(330);
    m_treeDock->setWidget(treeScroll);
    addDockWidget(Qt::RightDockWidgetArea, m_treeDock);
    m_treeDock->hide();
    m_treeTimer = new QTimer(this);
    m_treeTimer->setSingleShot(true);
    m_treeTimer->setInterval(500);
    connect(m_treeTimer, &QTimer::timeout, this, [this] { requestTreeDetail(); });
    connect(m_treePanel, &TreePanel::changed, this, [this] {
        updateTreePreview();
        m_treeTimer->start();
    });
    connect(m_treePanel, &TreePanel::applyRequested, this, [this] { applyTree(); });
    connect(m_treePanel, &TreePanel::cancelRequested, this, [this] { endTree(); });

    // The fairy house designer (slice 131), on the right while it's open.
    m_fairyDock = new QDockWidget(tr("Fairy House"), this);
    m_fairyDock->setObjectName(QStringLiteral("fairy"));
    m_fairyDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    auto* fairyScroll = new QScrollArea;
    fairyScroll->setWidgetResizable(true);
    fairyScroll->setFrameShape(QFrame::NoFrame);
    m_fairyPanel = new FairyPanel;
    fairyScroll->setWidget(m_fairyPanel);
    fairyScroll->setMinimumWidth(m_fairyPanel->sizeHint().width() + 24);
    m_fairyDock->setWidget(fairyScroll);
    addDockWidget(Qt::RightDockWidgetArea, m_fairyDock);
    m_fairyDock->hide();
    m_fairyTimer = new QTimer(this);
    m_fairyTimer->setSingleShot(true);
    m_fairyTimer->setInterval(500);
    connect(m_fairyTimer, &QTimer::timeout, this, [this] { requestFairyDetail(); });
    connect(m_fairyPanel, &FairyPanel::changed, this, [this] {
        updateFairyPreview();
        m_fairyTimer->start();
    });
    connect(m_fairyPanel, &FairyPanel::selectionChanged, this, [this](int) {
        updateFairyMarker();
        refreshScene();
    });
    connect(m_fairyPanel, &FairyPanel::placingChanged, this, [this](int what) {
        if (m_fairy.active)
            statusBar()->showMessage(what == FairyPanel::kDoor     ? tr("Click on the house where the door goes. Esc stops.")
                                     : what == FairyPanel::kWindow ? tr("Click on the house where the window goes. Esc stops.")
                                                                   : tr("Fairy house: set it up on the right. Esc cancels."));
    });
    connect(m_fairyPanel, &FairyPanel::applyRequested, this, [this] { applyFairy(); });
    connect(m_fairyPanel, &FairyPanel::cancelRequested, this, [this] { endFairy(); });
    connect(m_fairyPanel, &FairyPanel::drawRequested, this, [this](bool on) {
        if (!m_fairy.active)
            return;
        m_fairy.drawing = on;
        m_fairy.draft.clear();
        m_fairy.freehand.clear();
        m_fairy.hover.reset();
        m_fairyPanel->stopPlacing();
        updateFairyDraft();
        refreshScene();
        if (on) {
            m_viewport->setFocus();
            statusBar()->showMessage(m_fairyPanel->drawStyle() == FairyPanel::kFreehand
                                         ? tr("Hold the left button and draw round the plan on the plate; let go to finish. Esc stops.")
                                         : tr("Click each corner on the plate (Shift: freely); click the first again, or press Enter, to close. Esc stops."));
        } else {
            statusBar()->clearMessage();
        }
    });
    connect(m_fairyPanel, &FairyPanel::removeCornerRequested, this, [this] { deleteSelected(); });
    connect(m_fairyPanel, &FairyPanel::drawStyleChanged, this, [this] {
        if (m_fairy.active) {
            updateFairyPosts();
            refreshScene();
        }
    });

    // The terrain designer's panel, in the same place.
    m_terrainDock = new QDockWidget(tr("Terrain"), this);
    m_terrainDock->setObjectName(QStringLiteral("terrain"));
    m_terrainDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    auto* terrainScroll = new QScrollArea;
    terrainScroll->setWidgetResizable(true);
    terrainScroll->setFrameShape(QFrame::NoFrame);
    m_terrainPanel = new TerrainPanel;
    terrainScroll->setWidget(m_terrainPanel);
    terrainScroll->setMinimumWidth(340);
    m_terrainDock->setWidget(terrainScroll);
    addDockWidget(Qt::RightDockWidgetArea, m_terrainDock);
    m_terrainDock->hide();
    m_terrainTimer = new QTimer(this);
    m_terrainTimer->setSingleShot(true);
    m_terrainTimer->setInterval(500);
    connect(m_terrainTimer, &QTimer::timeout, this, [this] { requestTerrainDetail(); });
    connect(m_terrainPanel, &TerrainPanel::changed, this, [this] {
        updateTerrainPreview(true);
        m_terrainTimer->start();
    });
    connect(m_terrainPanel, &TerrainPanel::placeRequested, this, [this](int kind) {
        m_terrain.placing = kind;
        m_terrain.pathStart.reset();
        statusBar()->showMessage(kind < 0                                    ? QString()
                                 : kind >= 0 && isLine(TerrainFeatureKind(kind)) ? tr("Click on the ground where it starts.")
                                                                         : tr("Click on the ground where it goes."));
    });
    connect(m_terrainPanel, &TerrainPanel::selectionChanged, this, [this] { updateTerrainPreview(false); });
    connect(m_terrainPanel, &TerrainPanel::applyRequested, this, [this] { applyTerrain(); });
    connect(m_terrainPanel, &TerrainPanel::cancelRequested, this, [this] { endTerrain(); });
    // Clips for tiles (slice 144): a shape of its own, beside the plate's front.
    connect(m_terrainPanel, &TerrainPanel::makeClipsRequested, this, [this](int count) {
        try {
            Mesh m = terrain::clips(count);
            const double y = -m_viewport->plateSize().height() / 2.0 + 5.0;
            for (std::size_t j = 0; j + 2 < m.positions.size(); j += 3) {
                m.positions[j] += float(m_viewport->plateSize().width() / 2.0 + 10.0);
                m.positions[j + 1] += float(y);
            }
            Body b = hinge::pieceBody(m, m_doc.uniqueName("Tile clips"));
            b.id = m_doc.allocateId();
            b.colour = 0x9A9A9A;
            m_stack.execute(std::make_unique<AddBodyCommand>(std::move(b)));
            statusBar()->showMessage((count == 1 ? tr("A clip added, beside the plate")
                                                 : tr("%1 clips added, beside the plate").arg(count)) +
                                         tr(": press one into the slot under two tiles' edges where they meet."),
                                     15000);
            refreshScene();
        } catch (const std::exception& e) {
            QMessageBox::warning(this, tr("Make Clips"), QString::fromUtf8(e.what()));
        }
    });

    // The wall and fence designer's panel, in the same place.
    m_boundaryDock = new QDockWidget(tr("Wall or Fence"), this);
    m_boundaryDock->setObjectName(QStringLiteral("boundary"));
    m_boundaryDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    auto* boundaryScroll = new QScrollArea;
    boundaryScroll->setWidgetResizable(true);
    boundaryScroll->setFrameShape(QFrame::NoFrame);
    m_boundaryPanel = new BoundaryPanel;
    boundaryScroll->setWidget(m_boundaryPanel);
    boundaryScroll->setMinimumWidth(340);
    m_boundaryDock->setWidget(boundaryScroll);
    addDockWidget(Qt::RightDockWidgetArea, m_boundaryDock);
    m_boundaryDock->hide();
    m_boundaryTimer = new QTimer(this);
    m_boundaryTimer->setSingleShot(true);
    m_boundaryTimer->setInterval(500);
    connect(m_boundaryTimer, &QTimer::timeout, this, [this] { requestBoundaryDetail(); });
    connect(m_boundaryPanel, &BoundaryPanel::changed, this, [this] {
        updateBoundaryPreview(true);
        m_boundaryTimer->start();
    });
    connect(m_boundaryPanel, &BoundaryPanel::addingChanged, this, [this](bool on) {
        if (m_boundary.active)
            statusBar()->showMessage(on ? tr("Click on the plate to put the next point. Esc stops.")
                                        : tr("Drag a point's post to move it; click one and press Delete to take it out."));
    });
    connect(m_boundaryPanel, &BoundaryPanel::placingGateChanged, this, [this](bool on) {
        if (m_boundary.active && on)
            statusBar()->showMessage(tr("Click on the wall where the gateway goes. Esc stops."));
    });
    connect(m_boundaryPanel, &BoundaryPanel::applyRequested, this, [this] { applyBoundary(); });
    connect(m_boundaryPanel, &BoundaryPanel::cancelRequested, this, [this] { endBoundary(); });
    // Split to Fit's panel (slice 141), in the same place.
    m_fitDock = new QDockWidget(tr("Split to Fit"), this);
    m_fitDock->setObjectName(QStringLiteral("fit"));
    m_fitDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    auto* fitScroll = new QScrollArea;
    fitScroll->setWidgetResizable(true);
    fitScroll->setFrameShape(QFrame::NoFrame);
    m_fitPanel = new app::FitPanel;
    m_fitPanel->setNotes(tr("Each cut goes right through the shape and is keyed with pegs, so the pieces glue back "
                            "one way (the pegs as set in Forge3D's Split; 5 mm at first). One Undo puts it all back."),
                         true);
    fitScroll->setWidget(m_fitPanel);
    fitScroll->setMinimumWidth(320);
    m_fitDock->setWidget(fitScroll);
    addDockWidget(Qt::RightDockWidgetArea, m_fitDock);
    m_fitDock->hide();
    connect(m_fitPanel, &app::FitPanel::cutSelected, this, [this](int index) {
        m_fit.selected = index;
        refreshScene();
    });
    connect(m_fitPanel, &app::FitPanel::cutEdited, this, [this](int index, FitCut cut) {
        if (!m_fit.active || index < 0 || index >= int(m_fit.plan.cuts.size()))
            return;
        m_fit.plan.cuts[std::size_t(index)] = cut;
        m_fit.selected = index;
        m_fitPanel->setCuts(m_fit.plan.cuts, m_fit.selected);
        updateFit();
    });
    connect(m_fitPanel, &app::FitPanel::angledChanged, this, [this](bool angled) {
        preferences().setValue(QStringLiteral("fit/angled"), angled);
        planFit(angled);
    });
    connect(m_fitPanel, &app::FitPanel::layOutChanged, this,
            [](bool on) { preferences().setValue(QStringLiteral("fit/layOut"), on); });
    connect(m_fitPanel, &app::FitPanel::replanRequested, this, [this] { planFit(m_fitPanel->angled()); });
    connect(m_fitPanel, &app::FitPanel::applyRequested, this, [this] { applyFit(); });
    connect(m_fitPanel, &app::FitPanel::cancelRequested, this, [this] { endFit(); });

    // (While changing a turned shape, the mouse's ray is turned back into its design: slice 161.)
    connect(m_viewport, &app::Viewport::clicked, this, [this](const QVector3D& o, const QVector3D& d, Qt::KeyboardModifiers) {
        const auto [lo, ld] = intoDesign(o, d);
        onViewClicked(lo, ld);
    });
    connect(m_viewport, &app::Viewport::leftPressed, this,
            [this](const QVector3D& o, const QVector3D& d, const view::GizmoHandle& h, const QPointF&,
                   Qt::KeyboardModifiers) {
                if (!movePressed(o, d, h)) {
                    const auto [lo, ld] = intoDesign(o, d);
                    onViewPressed(lo, ld);
                }
            });
    connect(m_viewport, &app::Viewport::leftDragged, this,
            [this](const QVector3D& o, const QVector3D& d, const QPointF&, Qt::KeyboardModifiers) {
                if (!moveDragged(o, d)) {
                    const auto [lo, ld] = intoDesign(o, d);
                    onViewDragged(lo, ld);
                }
            });
    connect(m_viewport, &app::Viewport::leftReleased, this, [this](bool) {
        if (!moveReleased())
            onViewReleased();
    });
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(escape, &QShortcut::activated, this, [this] {
        if (m_fit.active) {
            endFit();
            return;
        }
        if (m_rock.active) {
            endRock();
            return;
        }
        if (m_tree.active) {
            endTree();
            return;
        }
        if (m_fairy.active && m_fairy.drawing) {  // stop drawing first (slice 138)
            m_fairy.drawing = false;
            m_fairy.draft.clear();
            m_fairy.freehand.clear();
            m_fairy.hover.reset();
            m_fairyPanel->setDrawing(false);
            updateFairyDraft();
            refreshScene();
            statusBar()->clearMessage();
            return;
        }
        if (m_fairy.active) {
            if (m_fairyPanel->placing() != FairyPanel::kNone)
                m_fairyPanel->stopPlacing();  // stop placing first
            else
                endFairy();
            return;
        }
        if (m_boundary.active) {
            if (m_boundaryPanel->adding())
                m_boundaryPanel->setAdding(false);  // stop adding points first
            else
                endBoundary();
            return;
        }
        if (m_terrain.active) {
            if (m_terrain.placing >= 0) {  // stop placing first
                m_terrain.placing = -1;
                m_terrain.pathStart.reset();
                m_terrainPanel->setPlacing(-1);
                statusBar()->clearMessage();
            } else {
                endTerrain();
            }
            return;
        }
        if (!m_build.active)
            return;
        if (m_build.drawing) {  // stop drawing first (slice 137)
            m_build.drawing = false;
            m_build.draft.clear();
            m_build.freehand.clear();
            m_build.hover.reset();
            m_buildingPanel->setDrawing(false);
            updateDraft();
            refreshScene();
            statusBar()->clearMessage();
        } else if (m_build.placing >= 0) {  // stop placing first
            m_build.placing = -1;
            m_buildingPanel->setPlacing(-1);
            statusBar()->clearMessage();
        } else {
            endBuilding();
        }
    });
    // Enter closes an outline being drawn (slice 137).
    for (const auto key : {Qt::Key_Return, Qt::Key_Enter}) {
        auto* enter = new QShortcut(QKeySequence(key), this);
        connect(enter, &QShortcut::activated, this, [this] {
            if (m_build.active && m_build.drawing && m_build.draft.size() >= 3)
                finishDrawing(m_build.draft);
            if (m_fairy.active && m_fairy.drawing && m_fairy.draft.size() >= 3)
                finishFairyDrawing(m_fairy.draft);
        });
    }
    connect(m_viewport, &app::Viewport::hovered, this, [this](const QVector3D& o0, const QVector3D& d0, const QPointF&) {
        const auto [o, d] = intoDesign(o0, d0);
        if (m_fairy.active && m_fairy.drawing && !m_fairy.draft.empty() && m_fairyPanel->drawStyle() != FairyPanel::kFreehand) {
            if (const auto p = fairyPlateSpot(o, d)) {
                const bool free = QGuiApplication::keyboardModifiers() & Qt::ShiftModifier;
                m_fairy.hover = outline::snapped(*p, m_fairy.draft, free ? 0.0 : 100.0, !free);
                updateFairyDraft();
                refreshScene();
            }
            return;
        }
        if (!m_build.active || !m_build.drawing || m_build.draft.empty() || m_buildingPanel->drawStyle() == BuildingPanel::kFreehand)
            return;
        const auto p = plateSpot(o, d);
        if (!p)
            return;
        const bool free = QGuiApplication::keyboardModifiers() & Qt::ShiftModifier;
        m_build.hover = outline::snapped(*p, m_build.draft, free ? 0.0 : 100.0, !free);
        updateDraft();
        refreshScene();
    });

    m_status = new QLabel;
    statusBar()->addPermanentWidget(m_status);

    // The printer's plate, as set in Forge3D.
    const QSettings forge = forgePreferences();
    m_viewport->setPlateSize(forge.value(QStringLiteral("plate/x"), 220.0).toFloat(),
                             forge.value(QStringLiteral("plate/y"), 220.0).toFloat());
    m_viewport->setPlateHeight(forge.value(QStringLiteral("plate/z"), 250.0).toFloat());

    buildMenus();
    if (const auto saved = modelscale::parse(preferences().value(QStringLiteral("scale"), QStringLiteral("1:35"))
                                                 .toString()
                                                 .toStdString()))
        useScale(*saved);
    else
        useScale({35});
    m_stack.setListener([this] {
        refreshScene();
        refreshTitle();
    });
    refreshScene();
    refreshTitle();
    statusBar()->showMessage(tr("Welcome to Forge3D Scenery. Open a model, or set the scale the scenery tools will "
                                "build to: New Building, New Rock, New Terrain, New Tree and New Wall or Fence make scenery at it."),
                             12000);
    if (preferences().value(QStringLiteral("updates/checkAtStart"), true).toBool())
        checkForUpdates(true);
}

SceneryWindow::~SceneryWindow()
{
    if (m_detail.valid())
        m_detail.wait();
    if (m_rockDetail.valid())
        m_rockDetail.wait();
    if (m_terrainDetail.valid())
        m_terrainDetail.wait();
    if (m_treeDetail.valid())
        m_treeDetail.wait();
    if (m_fairyDetail.valid())
        m_fairyDetail.wait();
    if (m_boundaryDetail.valid())
        m_boundaryDetail.wait();
}

QWidget* SceneryWindow::buildRibbon()
{
    auto* tabs = new QTabWidget;
    tabs->setDocumentMode(true);

    auto* page = new QWidget;
    auto* row = new QHBoxLayout(page);
    row->setContentsMargins(10, 6, 10, 6);

    // The scale, its label resting on its list.
    auto* scaleColumn = new QVBoxLayout;
    scaleColumn->setSpacing(0);
    scaleColumn->addWidget(new QLabel(tr("Model scale:")));
    m_scaleBox = new QComboBox;
    m_scaleBox->setEditable(true);
    m_scaleBox->setInsertPolicy(QComboBox::NoInsert);
    m_scaleBox->setMinimumWidth(150);
    for (const auto& n : modelscale::common())
        m_scaleBox->addItem(QString::fromStdString(n.name));
    m_scaleBox->lineEdit()->setPlaceholderText(QStringLiteral("1:35"));
    m_scaleBox->setToolTip(tr("The scale the scenery tools build to: a real 194 mm brick is 5.5 mm at 1:35. Pick "
                              "one, or type your own (1:76, 1:87.1)"));
    scaleColumn->addWidget(m_scaleBox);
    scaleColumn->addStretch(1);
    row->addLayout(scaleColumn);
    // How the shapes are drawn (slice 129), its label resting on its list: see-through to see
    // where a door or window goes from inside, or what's behind a wall.
    auto* lookColumn = new QVBoxLayout;
    lookColumn->setSpacing(0);
    lookColumn->addWidget(new QLabel(tr("View:")));
    m_lookBox = new QComboBox;
    m_lookBox->addItem(tr("Solid"));
    m_lookBox->addItem(tr("See-through"));
    m_lookBox->setToolTip(tr("See-through: every shape drawn half clear, to place doors and windows by what's inside "
                             "or behind (Ctrl+T switches)"));
    lookColumn->addWidget(m_lookBox);
    lookColumn->addStretch(1);
    row->addLayout(lookColumn);
    connect(m_lookBox, &QComboBox::currentIndexChanged, this, [this](int i) {
        preferences().setValue(QStringLiteral("scenery/look"), i);
        if (m_viewport)
            m_viewport->setLook(i == 1 ? app::Viewport::Look::SeeThrough : app::Viewport::Look::Solid);
    });
    connect(m_scaleBox, &QComboBox::activated, this, [this](int i) {
        if (i >= 0 && i < int(modelscale::common().size()))
            changeScale(modelscale::common()[std::size_t(i)].scale);
    });
    connect(m_scaleBox->lineEdit(), &QLineEdit::editingFinished, this, [this] {
        if (const auto s = modelscale::parse(m_scaleBox->currentText().toStdString()))
            changeScale(*s);
        else
            useScale(m_scale);  // back to what it was
    });

    // Buildings.
    row->addSpacing(18);
    auto* buildings = new QVBoxLayout;
    buildings->setSpacing(4);
    m_newBuilding = new QPushButton(tr("New Building"));
    m_newBuilding->setToolTip(tr("Design a building: brick, stone blocks, logs or wood planks, from real sizes at the "
                                 "model scale, with doors, windows and a roof"));
    m_newRock = new QPushButton(tr("New Rock"));
    m_newRock->setToolTip(tr("Design a rock: a boulder, a crag, a slab or a pile of rocks, from real sizes at the "
                             "model scale, sunk into the ground"));
    m_newTerrain = new QPushButton(tr("New Terrain"));
    m_newTerrain->setToolTip(tr("Design a terrain piece: a base with rolling hills, craters, crags and paths, from "
                                "real sizes at the model scale"));
    buildings->addWidget(m_newBuilding);
    buildings->addWidget(m_newRock);
    buildings->addStretch(1);
    row->addLayout(buildings);
    auto* changing = new QVBoxLayout;
    changing->setSpacing(4);
    m_editBuilding = new QPushButton(tr("Change"));
    m_editBuilding->setToolTip(tr("Change the building, rock, terrain or tree picked in Objects (or double-click it there)"));
    m_newTree = new QPushButton(tr("New Tree"));
    m_newTree->setToolTip(tr("Design a tree: broadleaf, conifer, dead or palm, from real sizes at the model scale"));
    changing->addWidget(m_newTerrain);
    changing->addWidget(m_newTree);
    changing->addStretch(1);
    row->addLayout(changing);
    auto* editing = new QVBoxLayout;
    editing->setSpacing(4);
    m_newBoundary = new QPushButton(tr("New Wall or Fence"));
    m_newBoundary->setToolTip(tr("Draw a free-standing wall (brick or stone; piers, coping, battlements) or a fence "
                                 "(picket, post and rail, wattle, chain-link, barbed wire) by clicking points on the plate"));
    editing->addWidget(m_newBoundary);
    editing->addWidget(m_editBuilding);
    editing->addStretch(1);
    row->addLayout(editing);
    auto* mythical = new QVBoxLayout;
    mythical->setSpacing(4);
    m_newFairy = new QPushButton(tr("New Fairy House"));
    m_newFairy->setToolTip(tr("Design a fairy or mythical house: a tree stump, a toadstool, a snail's shell, a hollow "
                              "log or a gnome's hill, with round and crooked doors and windows, thatch or a cap"));
    mythical->addWidget(m_newFairy);
    m_newBase = new QPushButton(tr("New Base"));
    m_newBase->setToolTip(tr("Design a figure's or diorama's base: round, oval, square or hexagon, at its usual "
                             "size, with grass, gravel, cobbles, flagstones or mud on it"));
    mythical->addWidget(m_newBase);
    connect(m_newBase, &QPushButton::clicked, this, [this] { startTerrain(kInvalidId, true); });
    m_newTech = new QPushButton(tr("New Tech Tile"));
    m_newTech->setToolTip(tr("Design a sci-fi tile: deck plates, tread plate or grating, with crates, vents, hatches, "
                             "consoles, pylons and pipes on it; joining like the other tiles"));
    connect(m_newTech, &QPushButton::clicked, this, [this] { startTerrain(kInvalidId, false, true); });
    mythical->addStretch(1);
    row->addLayout(mythical);
    auto* sciFi = new QVBoxLayout;  // slice 148
    sciFi->setSpacing(4);
    sciFi->addWidget(m_newTech);
    m_newKeep = new QPushButton(tr("New Keep"));
    m_newKeep->setToolTip(tr("A castle's keep in the building designer: a square stone great tower, battlemented and "
                             "machicolated, turrets at its corners, slits up its walls, a door at its foot"));
    sciFi->addWidget(m_newKeep);
    connect(m_newKeep, &QPushButton::clicked, this, [this] { startBuilding(kInvalidId, true); });
    m_newTimber = new QPushButton(tr("New Timber House"));
    m_newTimber->setToolTip(tr("A timber-framed house in the building designer: two storeys, the upper jettied out over "
                               "the front, braced oak framing on a plinth, a steep gable roof"));
    sciFi->addWidget(m_newTimber);
    connect(m_newTimber, &QPushButton::clicked, this, [this] { startBuilding(kInvalidId, false, true); });
    sciFi->addStretch(1);
    row->addLayout(sciFi);
    // Turning (slice 161).
    row->addSpacing(18);
    auto* turning = new QVBoxLayout;
    turning->setSpacing(4);
    m_turnLeft = new QPushButton(tr("Turn Left 90°"));
    m_turnLeft->setToolTip(tr("Turn the shape picked in Objects (with its roof and other pieces) a quarter turn "
                              "anticlockwise, seen from above, about its middle"));
    m_turnRight = new QPushButton(tr("Turn Right 90°"));
    m_turnRight->setToolTip(tr("Turn the shape picked in Objects a quarter turn clockwise, seen from above"));
    m_turnAngle = new QDoubleSpinBox;
    m_turnAngle->setRange(-180.0, 180.0);
    m_turnAngle->setDecimals(1);
    m_turnAngle->setSingleStep(5.0);
    m_turnAngle->setSuffix(tr("°"));
    m_turnAngle->setValue(15.0);
    m_turnAngle->setToolTip(tr("How far Turn turns it: more than 0 anticlockwise, less clockwise, seen from above"));
    m_turnBy = new QPushButton(tr("Turn"));
    m_turnBy->setToolTip(tr("Turn the shape picked in Objects by the angle above"));
    auto* turnAngleColumn = new QVBoxLayout;
    turnAngleColumn->setSpacing(0);
    turnAngleColumn->addWidget(new QLabel(tr("Turn by:")));
    turnAngleColumn->addWidget(m_turnAngle);
    // Setting it on the terrain (slice 170).
    m_setOnTerrain = new QPushButton(tr("Set on Terrain"));
    m_setOnTerrain->setToolTip(tr("Put the shape picked in Objects down on the terrain under it: a building on a level "
                                  "pad cut into the ground (or built up) for it; a rock, tree or anything else on the "
                                  "ground, at its lowest under it"));
    connect(m_setOnTerrain, &QPushButton::clicked, this, [this] { setOnTerrain(); });
    turning->addWidget(m_turnLeft);
    turning->addWidget(m_turnRight);
    turning->addWidget(m_setOnTerrain);
    turning->addStretch(1);
    row->addLayout(turning);
    row->addSpacing(6);
    auto* turningBy = new QVBoxLayout;
    turningBy->setSpacing(4);
    turningBy->addLayout(turnAngleColumn);
    turningBy->addWidget(m_turnBy);
    turningBy->addStretch(1);
    row->addLayout(turningBy);
    connect(m_turnLeft, &QPushButton::clicked, this, [this] { turnSelected(90.0); });
    connect(m_turnRight, &QPushButton::clicked, this, [this] { turnSelected(-90.0); });
    connect(m_turnBy, &QPushButton::clicked, this, [this] { turnSelected(m_turnAngle->value()); });
    // Printing (slice 141).
    row->addSpacing(18);
    auto* printing = new QVBoxLayout;
    printing->setSpacing(4);
    m_splitFit = new QPushButton(tr("Split to Fit"));
    m_splitFit->setToolTip(tr("Cut the shape picked in Objects into pieces that fit your printer, keyed with pegs so "
                              "they glue back one way (the printer's size is the one set in Forge3D)"));
    printing->addWidget(m_splitFit);
    m_panels = new QPushButton(tr("Wall Panels"));
    m_panels->setToolTip(tr("Take the building picked in Objects apart into flat wall panels, mitred at the corners, "
                            "to print lying down with no supports and glue back together"));
    printing->addWidget(m_panels);
    connect(m_panels, &QPushButton::clicked, this, [this] { wallPanels(); });
    m_kit = new QPushButton(tr("Kit Layout"));
    m_kit->setToolTip(tr("Lay small parts out in rows on a frame like a model kit's sprue, each on a thin gate with "
                         "its number by it (a tree's foliage, a building's roof go with it)"));
    printing->addWidget(m_kit);
    connect(m_kit, &QPushButton::clicked, this, [this] { kitLayout(); });
    printing->addStretch(1);
    row->addLayout(printing);
    connect(m_splitFit, &QPushButton::clicked, this, [this] { splitToFit(); });
    connect(m_newFairy, &QPushButton::clicked, this, [this] { startFairy(kInvalidId); });
    connect(m_newBuilding, &QPushButton::clicked, this, [this] { startBuilding(kInvalidId); });
    connect(m_newRock, &QPushButton::clicked, this, [this] { startRock(kInvalidId); });
    connect(m_newTerrain, &QPushButton::clicked, this, [this] { startTerrain(kInvalidId); });
    connect(m_newTree, &QPushButton::clicked, this, [this] { startTree(kInvalidId); });
    connect(m_newBoundary, &QPushButton::clicked, this, [this] { startBoundary(kInvalidId); });
    connect(m_editBuilding, &QPushButton::clicked, this, [this] { changeSelected(); });

    auto* coming = new QLabel(tr("Pick a shape and drag its arrows to move it; double-click it in Objects to change it."));
    coming->setWordWrap(true);
    coming->setMinimumWidth(240);  // (not squeezed to a word a line while a designer's open)
    coming->setStyleSheet(QStringLiteral("color: palette(mid);"));
    row->addSpacing(24);
    row->addWidget(coming, 1);
    // The buttons scroll sideways when the window's too narrow for them all, so they never make the
    // window wider than the screen (which pushed the designers' panels off its right-hand side).
    auto* across = new QScrollArea;
    across->setWidget(page);
    across->setWidgetResizable(true);
    across->setFrameShape(QFrame::NoFrame);
    across->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    across->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    across->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    across->setMinimumWidth(200);
    // (as tall as the buttons, and a scroll bar under them for a narrow screen)
    across->setFixedHeight(page->sizeHint().height() + across->style()->pixelMetric(QStyle::PM_ScrollBarExtent) + 2);
    across->viewport()->setAutoFillBackground(false);
    page->setAutoFillBackground(false);
    tabs->addTab(across, tr("Scenery"));
    return tabs;
}

void SceneryWindow::buildMenus()
{
    QMenu* file = menuBar()->addMenu(tr("&File"));
    file->addAction(tr("&New"), QKeySequence::New, this, [this] { newModel(); });
    file->addAction(tr("&Open..."), QKeySequence::Open, this, [this] { openModel(); });
    file->addAction(tr("&Save"), QKeySequence::Save, this, [this] { saveModel(); });
    file->addAction(tr("Save &As..."), QKeySequence::SaveAs, this, [this] { saveModelAs(); });
    file->addSeparator();
    file->addAction(tr("&Export for Printing..."), QKeySequence(Qt::CTRL | Qt::Key_E), this,
                    [this] { exportModel(); });
    file->addSeparator();
    file->addAction(tr("E&xit"), QKeySequence::Quit, this, &QWidget::close);

    QMenu* edit = menuBar()->addMenu(tr("&Edit"));
    QAction* undo = edit->addAction(tr("&Undo"), QKeySequence::Undo, this, [this] { m_stack.undo(); });
    QAction* redo = edit->addAction(tr("&Redo"), QKeySequence::Redo, this, [this] { m_stack.redo(); });
    edit->addSeparator();
    edit->addAction(tr("&Delete"), QKeySequence::Delete, this, [this] { deleteSelected(); });
    edit->addSeparator();
    edit->addAction(tr("Turn &Left 90°"), QKeySequence(Qt::CTRL | Qt::Key_BracketLeft), this, [this] { turnSelected(90.0); });
    edit->addAction(tr("Turn &Right 90°"), QKeySequence(Qt::CTRL | Qt::Key_BracketRight), this, [this] { turnSelected(-90.0); });
    edit->addAction(tr("Set on &Terrain"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T), this, [this] { setOnTerrain(); });
    edit->addAction(tr("&Kit Layout..."), this, [this] { kitLayout(); });
    QAction* fit = edit->addAction(tr("Split to &Fit..."), this, [this] { splitToFit(); });
    QAction* panels = edit->addAction(tr("Wall &Panels"), this, [this] { wallPanels(); });
    connect(edit, &QMenu::aboutToShow, this, [this, undo, redo, fit, panels] {
        fit->setEnabled(m_splitFit->isEnabled());
        panels->setEnabled(m_panels->isEnabled());
        undo->setEnabled(m_stack.canUndo());
        redo->setEnabled(m_stack.canRedo());
    });

    QMenu* view = menuBar()->addMenu(tr("&View"));
    view->addAction(tr("&Fit All"), QKeySequence(Qt::Key_F), this, [this] { m_viewport->fitView(); });
    view->addAction(tr("&Home View"), QKeySequence(Qt::Key_Home), this, [this] { m_viewport->resetView(); });
    view->addAction(tr("&Solid"), this, [this] { m_lookBox->setCurrentIndex(0); });
    view->addAction(tr("See-&Through"), this, [this] { m_lookBox->setCurrentIndex(1); });
    view->addAction(tr("Switch Solid/See-Through"), QKeySequence(Qt::CTRL | Qt::Key_T), this,
                    [this] { m_lookBox->setCurrentIndex(1 - m_lookBox->currentIndex()); });
    QMenu* theme = view->addMenu(tr("&Theme"));
    const auto setTheme = [this](app::theme::Choice c) {
        app::theme::save(c);
        app::theme::apply(*qApp, c);
        m_viewport->themeChanged();
    };
    theme->addAction(tr("Like &Windows"), this, [setTheme] { setTheme(app::theme::Choice::System); });
    theme->addAction(tr("&Light"), this, [setTheme] { setTheme(app::theme::Choice::Light); });
    theme->addAction(tr("&Dark"), this, [setTheme] { setTheme(app::theme::Choice::Dark); });

    QMenu* help = menuBar()->addMenu(tr("&Help"));
    help->addAction(tr("Check for &Updates..."), this, [this] { checkForUpdates(false); });
    QAction* atStart = help->addAction(tr("Check for Updates at &Start"));
    atStart->setCheckable(true);
    atStart->setChecked(preferences().value(QStringLiteral("updates/checkAtStart"), true).toBool());
    connect(atStart, &QAction::toggled, this,
            [](bool on) { preferences().setValue(QStringLiteral("updates/checkAtStart"), on); });
    help->addSeparator();
    help->addAction(tr("&About Forge3D Scenery"), this, [this] { showAbout(); });
}

void SceneryWindow::useScale(const modelscale::Scale& s)
{
    m_scale = s;
    preferences().setValue(QStringLiteral("scale"), QString::fromStdString(modelscale::format(s)));
    // Show it by its usual name if it has one.
    QString shown = QString::fromStdString(modelscale::format(s));
    for (const auto& n : modelscale::common())
        if (n.scale == s)
            shown = QString::fromStdString(n.name);
    const QSignalBlocker block(m_scaleBox);
    const int i = m_scaleBox->findText(shown);
    if (i >= 0)
        m_scaleBox->setCurrentIndex(i);
    else
        m_scaleBox->setEditText(shown);
    refreshTitle();
}

void SceneryWindow::changeScale(const modelscale::Scale& s)
{
    if (s == m_scale) {
        useScale(s);
        return;
    }
    useScale(s);
    const QString name = QString::fromStdString(modelscale::format(s));
    // What's being designed: made again at the new scale.
    if (m_build.active) {
        BuildingSpec spec = m_buildingPanel->spec();
        spec.scale = s.ratio;
        m_buildingPanel->setSpec(spec);
        updateBuildingPreview(true);
        m_detailTimer->start();
    } else if (m_rock.active) {
        RockSpec spec = m_rockPanel->spec();
        spec.scale = s.ratio;
        m_rockPanel->setSpec(spec);
        updateRockPreview();
        m_rockTimer->start();
    } else if (m_terrain.active) {
        TerrainSpec spec = m_terrainPanel->spec();
        spec.scale = s.ratio;
        m_terrainPanel->setSpec(spec);
        updateTerrainPreview(true);
        m_terrainTimer->start();
    } else if (m_boundary.active) {
        BoundarySpec spec = m_boundaryPanel->spec();
        // Its points are real-world too: the line stays the same length in the world.
        spec.scale = s.ratio;
        m_boundaryPanel->setSpec(spec);
        updateBoundaryPreview(true);
        m_boundaryTimer->start();
    } else if (m_tree.active) {
        TreeSpec spec = m_treePanel->spec();
        spec.scale = s.ratio;
        m_treePanel->setSpec(spec);
        updateTreePreview();
        m_treeTimer->start();
    } else if (m_fairy.active) {
        FairyHouseSpec spec = m_fairyPanel->spec();
        spec.scale = s.ratio;
        m_fairyPanel->setSpec(spec);
        updateFairyPreview();
        m_fairyTimer->start();
    }
    // Scenery already made at another scale (not what's being changed now).
    std::vector<ObjectId> others;
    for (ObjectId id : m_doc.topLevelIds()) {
        const Body* b = m_doc.find(id);
        if (!b || id == m_build.editing || id == m_rock.editing || id == m_terrain.editing || id == m_tree.editing ||
            id == m_boundary.editing || id == m_fairy.editing)
            continue;
        const double at = b->building   ? b->building->scale
                          : b->rock     ? b->rock->scale
                          : b->terrain  ? b->terrain->scale
                          : b->tree     ? b->tree->scale
                          : b->boundary ? b->boundary->scale
                          : b->fairy    ? b->fairy->scale
                                        : 0.0;
        if (at > 0 && std::abs(at - s.ratio) > 1e-9)
            others.push_back(id);
    }
    if (others.empty()) {
        statusBar()->showMessage(designing() ? tr("Now %1: it's made at that scale.").arg(name)
                                             : tr("Now %1: new scenery is made at that scale.").arg(name),
                                 8000);
        return;
    }
    const auto answer = QMessageBox::question(
        this, tr("Change Scale"),
        (others.size() == 1
             ? tr("A scenery piece in this model was made at another scale.\n\nRemake it at %1? It keeps where it "
                  "stands; sizes are real-world, so it gets bigger or smaller on the plate. (Undo takes it back.)\n\n"
                  "No: it stays as it is; only new scenery is made at %1.")
                   .arg(name)
             : tr("%2 scenery pieces in this model were made at another scale.\n\nRemake them at %1? They keep where "
                  "they stand; sizes are real-world, so they get bigger or smaller on the plate. (Undo takes it "
                  "back.)\n\nNo: they stay as they are; only new scenery is made at %1.")
                   .arg(name, QString::number(others.size()))),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
    if (answer != QMessageBox::Yes) {
        statusBar()->showMessage(tr("Now %1 for new scenery; what's made stays as it was.").arg(name), 8000);
        return;
    }
    QStringList failed;
    {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        m_stack.beginMacro("Change Scale");
        for (ObjectId id : others) {
            const Body* b = m_doc.find(id);
            if (!b)
                continue;
            const QString what = QString::fromStdString(b->name);
            try {
                if (b->building) {
                    BuildingSpec spec = *b->building;
                    spec.scale = s.ratio;
                    building::update(m_stack, m_doc, id, spec);
                } else if (b->rock) {
                    RockSpec spec = *b->rock;
                    spec.scale = s.ratio;
                    rock::update(m_stack, m_doc, id, spec);
                } else if (b->terrain) {
                    TerrainSpec spec = *b->terrain;
                    spec.scale = s.ratio;
                    terrain::update(m_stack, m_doc, id, spec);
                } else if (b->tree) {
                    TreeSpec spec = *b->tree;
                    spec.scale = s.ratio;
                    tree::update(m_stack, m_doc, id, spec);
                } else if (b->boundary) {
                    BoundarySpec spec = *b->boundary;
                    spec.scale = s.ratio;
                    boundary::update(m_stack, m_doc, id, spec);
                } else if (b->fairy) {
                    FairyHouseSpec spec = *b->fairy;
                    spec.scale = s.ratio;
                    fairy::update(m_stack, m_doc, id, spec);
                }
            } catch (const std::exception& e) {
                failed << tr("%1: %2").arg(what, QString::fromUtf8(e.what()));
            }
        }
        m_stack.endMacro();
        QApplication::restoreOverrideCursor();
    }
    refreshScene();
    if (!failed.isEmpty())
        QMessageBox::warning(this, tr("Change Scale"),
                             tr("These couldn't be made at %1, and stay as they were:\n\n%2").arg(name, failed.join('\n')));
    else
        statusBar()->showMessage(tr("Remade at %1.").arg(name), 8000);
}

void SceneryWindow::refreshScene()
{
    std::vector<app::DisplayItem> items;
    std::size_t triangles = 0;
    if (m_selected != kInvalidId && !m_doc.find(m_selected))
        m_selected = kInvalidId;
    const QSignalBlocker block(m_objects);
    m_objects->clear();
    m_rows.clear();
    try {
        for (ObjectId id : m_doc.topLevelIds()) {
            const auto mesh = m_doc.mesh(id);
            if (!mesh)
                continue;
            m_rows.push_back(id);
            m_objects->addItem(QString::fromStdString(m_doc.find(id)->name));
            if (id == m_selected)
                m_objects->setCurrentRow(m_objects->count() - 1);
            if ((m_build.active && (id == m_build.editing || id == m_build.roof ||
                                    (m_build.editing != kInvalidId && m_doc.find(id)->roofOf == m_build.editing))) ||
                (m_rock.active && id == m_rock.editing) || (m_terrain.active && id == m_terrain.editing) ||
                (m_tree.active && (id == m_tree.editing ||
                                   (m_tree.editing != kInvalidId && m_doc.find(id)->roofOf == m_tree.editing))) ||
                (m_fairy.active && (id == m_fairy.editing ||
                                    (m_fairy.editing != kInvalidId && m_doc.find(id)->roofOf == m_fairy.editing))) ||
                (m_boundary.active && (id == m_boundary.editing ||
                                       (m_boundary.editing != kInvalidId && m_doc.find(id)->roofOf == m_boundary.editing)))) {
                if (m_build.active)
                    triangles += mesh->triangleCount();
                continue;  // shown as it's being changed instead
            }
            app::DisplayItem item;
            item.id = id;
            item.mesh = mesh;
            item.model = toQMatrix(m_doc.worldTransform(id));
            const std::uint32_t c = m_doc.colourOf(id);
            item.color = QVector3D(float((c >> 16) & 0xFF) / 255.0f, float((c >> 8) & 0xFF) / 255.0f,
                                   float(c & 0xFF) / 255.0f);
            item.selected = !designing() && id == m_selected;
            items.push_back(std::move(item));
            triangles += mesh->triangleCount();
        }
        if (m_build.active) {
            QMatrix4x4 at;
            at.translate(float(m_build.x), float(m_build.y), float(m_build.z));
            at *= toQMatrix(m_editTurn);
            const auto add = [&](const std::shared_ptr<const Mesh>& m, std::uint64_t id, const QVector3D& colour,
                                 float alpha) {
                if (!m || m->empty())
                    return;
                app::DisplayItem item;
                item.id = id;
                item.mesh = m;
                item.model = at;
                item.color = colour;
                item.alpha = alpha;
                item.helper = alpha < 1.0f;
                items.push_back(std::move(item));
            };
            {
                // The material's own colour, as the made shape gets.
                const std::uint32_t c = building::colourOf(m_buildingPanel->spec().material);
                // (Faint while a new outline's drawn over it, slice 137.)
                add(m_build.walls, 0xB0000001ull,
                    QVector3D(float((c >> 16) & 0xFF) / 255.0f, float((c >> 8) & 0xFF) / 255.0f, float(c & 0xFF) / 255.0f),
                    m_build.drawing ? 0.25f : 1.0f);
            }
            add(m_build.roofMesh, 0xB0000002ull, QVector3D(0.45f, 0.38f, 0.36f), m_build.drawing ? 0.2f : 1.0f);
            add(m_build.piecesMesh, 0xB0000009ull, QVector3D(0.35f, 0.27f, 0.2f), 1.0f);
            add(m_build.marker, 0xB0000003ull, QVector3D(1.0f, 0.6f, 0.1f), 0.6f);
            if (!m_build.drawing)
                add(m_build.posts, 0xB0000008ull, QVector3D(1.0f, 0.55f, 0.1f), 0.45f);
            add(m_build.draftMesh, 0xB0000011ull, QVector3D(1.0f, 0.45f, 0.05f), 0.9f);
        }
        if (m_terrain.active) {
            QMatrix4x4 at;
            at.translate(float(m_terrain.x), float(m_terrain.y), float(m_terrain.z));
            at *= toQMatrix(m_editTurn);
            for (const auto& [m, id, colour, alpha] :
                 {std::tuple{m_terrain.mesh, 0xB0000005ull, QVector3D(0.49f, 0.42f, 0.31f), 1.0f},
                  std::tuple{m_terrain.marker, 0xB0000006ull, QVector3D(1.0f, 0.6f, 0.1f), 0.35f}}) {
                if (!m || m->empty())
                    continue;
                app::DisplayItem item;
                item.id = id;
                item.mesh = m;
                item.model = at;
                item.color = colour;
                item.alpha = alpha;
                item.helper = alpha < 1.0f;
                items.push_back(std::move(item));
                if (alpha >= 1.0f)
                    triangles += m->triangleCount();
            }
        }
        if (m_boundary.active) {
            QMatrix4x4 at;
            at.translate(float(m_boundary.x), float(m_boundary.y), float(m_boundary.z));
            at *= toQMatrix(m_editTurn);
            if (m_boundary.mesh && !m_boundary.mesh->empty()) {
                app::DisplayItem item;
                item.id = 0xB0000009ull;
                item.mesh = m_boundary.mesh;
                item.model = at;
                const std::uint32_t c = boundary::colour(m_boundaryPanel->spec());
                item.color = QVector3D(float((c >> 16) & 0xFF) / 255.0f, float((c >> 8) & 0xFF) / 255.0f, float(c & 0xFF) / 255.0f);
                items.push_back(std::move(item));
                triangles += m_boundary.mesh->triangleCount();
            }
            if (m_boundary.pieces && !m_boundary.pieces->empty()) {
                app::DisplayItem item;
                item.id = 0xB000000Bull;
                item.mesh = m_boundary.pieces;
                item.model = at;
                item.color = QVector3D(0.35f, 0.27f, 0.2f);
                items.push_back(std::move(item));
            }
            if (m_boundary.posts && !m_boundary.posts->empty()) {
                app::DisplayItem item;
                item.id = 0xB000000Aull;
                item.mesh = m_boundary.posts;
                item.model = at;
                item.color = QVector3D(1.0f, 0.55f, 0.1f);
                item.alpha = 0.5f;
                item.helper = true;
                items.push_back(std::move(item));
            }
        }
        if (m_fairy.active) {
            const FairyHouseSpec spec = m_fairyPanel->spec();
            const auto rgb = [](std::uint32_t c) {
                return QVector3D(float((c >> 16) & 0xFF) / 255.0f, float((c >> 8) & 0xFF) / 255.0f, float(c & 0xFF) / 255.0f);
            };
            const float faint = m_fairy.drawing ? 0.25f : 1.0f;  // (while a new plan's drawn over it)
            for (const auto& [m, id, colour, alpha] :
                 {std::tuple{m_fairy.mesh, 0xB000000Cull, rgb(fairy::colour(spec)), faint},
                  std::tuple{m_fairy.roof, 0xB000000Dull, rgb(fairy::roofColour(spec)), m_fairy.drawing ? 0.2f : 1.0f},
                  std::tuple{m_fairy.drawing ? std::shared_ptr<const Mesh>{} : m_fairy.posts, 0xB0000012ull, QVector3D(1.0f, 0.55f, 0.1f), 0.45f},
                  std::tuple{m_fairy.draftMesh, 0xB0000013ull, QVector3D(1.0f, 0.45f, 0.05f), 0.9f},
                  std::tuple{m_fairy.moss, 0xB000000Full, rgb(fairy::mossColour), 1.0f},
                  std::tuple{m_fairy.ivy, 0xB0000010ull, rgb(fairy::ivyColour), 1.0f},
                  std::tuple{m_fairy.marker, 0xB000000Eull, QVector3D(1.0f, 0.6f, 0.1f), 0.6f}}) {
                if (!m || m->empty())
                    continue;
                app::DisplayItem item;
                item.id = id;
                item.mesh = m;
                item.model.translate(float(m_fairy.x), float(m_fairy.y), float(m_fairy.z));
                item.model *= toQMatrix(m_editTurn);
                item.color = colour;
                item.alpha = alpha;
                item.helper = alpha < 1.0f;
                items.push_back(std::move(item));
                if (alpha >= 1.0f)
                    triangles += m->triangleCount();
            }
        }
        if (m_tree.active && m_tree.mesh && !m_tree.mesh->empty()) {
            const TreeSpec spec = m_treePanel->spec();
            const auto rgb = [](std::uint32_t c) {
                return QVector3D(float((c >> 16) & 0xFF) / 255.0f, float((c >> 8) & 0xFF) / 255.0f, float(c & 0xFF) / 255.0f);
            };
            const bool apart = m_tree.foliage || m_tree.fruit;
            const QVector3D one = spec.kind == TreeKind::Alien
                                      ? (spec.alien == AlienStyle::Mushroom ? QVector3D(0.69f, 0.44f, 0.35f) : QVector3D(0.43f, 0.35f, 0.63f))
                                  : spec.leaves && spec.kind != TreeKind::Dead ? QVector3D(0.33f, 0.44f, 0.25f)
                                                                               : QVector3D(0.43f, 0.35f, 0.26f);
            for (const auto& [m, id, colour] :
                 {std::tuple{m_tree.mesh, 0xB0000007ull, apart ? rgb(tree::woodColour(spec)) : one},
                  std::tuple{m_tree.foliage, 0xB0000014ull, rgb(tree::foliageColour(spec))},
                  std::tuple{m_tree.fruit, 0xB0000015ull, rgb(tree::fruitColour(spec))}}) {
                if (!m || m->empty())
                    continue;
                app::DisplayItem item;
                item.id = id;
                item.mesh = m;
                item.model.translate(float(m_tree.x), float(m_tree.y), float(m_tree.z));
                item.model *= toQMatrix(m_editTurn);
                item.color = colour;
                items.push_back(std::move(item));
                triangles += m->triangleCount();
            }
        }
        if (m_rock.active && m_rock.mesh && !m_rock.mesh->empty()) {
            app::DisplayItem item;
            item.id = 0xB0000004ull;
            item.mesh = m_rock.mesh;
            item.model.translate(float(m_rock.x), float(m_rock.y), float(m_rock.z));
            item.model *= toQMatrix(m_editTurn);
            item.color = QVector3D(0.54f, 0.53f, 0.50f);
            items.push_back(std::move(item));
            triangles += m_rock.mesh->triangleCount();
        }
    } catch (const std::exception& e) {
        statusBar()->showMessage(tr("Something couldn't be shown: %1").arg(QString::fromUtf8(e.what())), 8000);
    }
    addFitItems(items);
    {
        // Plates 2, 3...: drawn while something lies wholly on them (Split to Fit lays pieces out on them).
        int plates = 1;
        const auto volume = printerVolume();
        for (ObjectId id : m_doc.topLevelIds()) {
            try {
                plates = std::max(plates, plateHolding(m_doc.worldBounds(id), volume) + 1);
            } catch (const std::exception&) {
            }
        }
        m_viewport->setPlateCount(plates);
    }
    m_viewport->setItems(std::move(items));
    if (!m_move)
        m_viewport->setGizmo(designing() ? std::nullopt : moveGizmo(), view::GizmoMode::Move);
    refreshCommands();
    const int shapes = m_objects->count();
    m_status->setText((shapes == 1 ? tr("1 shape") : tr("%1 shapes").arg(shapes)) + QStringLiteral("  |  ") +
                      tr("%1 triangles").arg(triangles));
}

void SceneryWindow::refreshTitle()
{
    const QString name = m_filePath.isEmpty() ? tr("Untitled") : QFileInfo(m_filePath).fileName();
    setWindowTitle(QStringLiteral("%1%2 - %3 - Forge3D Scenery %4")
                       .arg(name, modified() ? QStringLiteral("*") : QString(),
                            QString::fromStdString(modelscale::format(m_scale)), versionText()));
}

bool SceneryWindow::modified() const
{
    return !m_stack.isClean();
}

bool SceneryWindow::askToSave()
{
    if (!modified())
        return true;
    const auto answer = QMessageBox::question(this, tr("Forge3D Scenery"), tr("Save the changes to this model?"),
                                              QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (answer == QMessageBox::Cancel)
        return false;
    return answer == QMessageBox::Discard || saveModel();
}

void SceneryWindow::newModel()
{
    if (!askToSave())
        return;
    endBuilding();
    endRock();
    endTerrain();
    endTree();
    endBoundary();
    endFairy();
    m_stack.clear();
    m_doc.replaceAll({});
    m_filePath.clear();
    m_stack.setClean();
    refreshScene();
    refreshTitle();
}

void SceneryWindow::openModel()
{
    if (!askToSave())
        return;
    QSettings s = preferences();
    const QString start = s.value(QStringLiteral("folder"),
                                  QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
                              .toString();
    const QString path =
        QFileDialog::getOpenFileName(this, tr("Open a model"), start, tr("Forge3D models (*.f3d);;All files (*)"));
    if (path.isEmpty())
        return;
    s.setValue(QStringLiteral("folder"), QFileInfo(path).absolutePath());
    openFile(path);
}

void SceneryWindow::openFile(const QString& path)
{
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        struct RestoreCursor {
            ~RestoreCursor() { QApplication::restoreOverrideCursor(); }
        } restore;
        std::vector<Body> bodies = file::load(toPath(path));
        endBuilding();
        endRock();
        endTerrain();
        endTree();
        endBoundary();
        endFairy();
        m_stack.clear();
        m_doc.replaceAll(std::move(bodies));
    } catch (const std::exception& e) {
        QMessageBox::warning(this, tr("Forge3D Scenery"),
                             tr("%1 couldn't be opened:\n%2").arg(QFileInfo(path).fileName(), QString::fromUtf8(e.what())));
        return;
    }
    m_filePath = path;
    m_stack.setClean();
    qInfo().noquote() << "Opened" << path << "-" << m_doc.topLevelIds().size() << "shapes";
    refreshScene();
    refreshTitle();
    m_viewport->fitView();
}

bool SceneryWindow::saveModel()
{
    return m_filePath.isEmpty() ? saveModelAs() : saveTo(m_filePath);
}

bool SceneryWindow::saveModelAs()
{
    QSettings s = preferences();
    const QString start = s.value(QStringLiteral("folder"),
                                  QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
                              .toString();
    QString path = QFileDialog::getSaveFileName(
        this, tr("Save the model"),
        m_filePath.isEmpty() ? QDir(start).filePath(tr("Scenery.f3d")) : m_filePath, tr("Forge3D models (*.f3d)"));
    if (path.isEmpty())
        return false;
    if (!path.endsWith(QLatin1String(".f3d"), Qt::CaseInsensitive))
        path += QStringLiteral(".f3d");
    s.setValue(QStringLiteral("folder"), QFileInfo(path).absolutePath());
    return saveTo(path);
}

bool SceneryWindow::saveTo(const QString& path)
{
    try {
        file::save(m_doc, toPath(path), std::string(build::kAppName) + " " + build::kVersion);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, tr("Forge3D Scenery"),
                             tr("The model couldn't be saved:\n%1").arg(QString::fromUtf8(e.what())));
        return false;
    }
    m_filePath = path;
    m_stack.setClean();
    refreshTitle();
    statusBar()->showMessage(tr("Saved %1. It opens in Forge3D too.").arg(QFileInfo(path).fileName()), 6000);
    return true;
}

void SceneryWindow::exportModel()
{
    const std::vector<ObjectId> ids = m_doc.topLevelIds();
    if (ids.empty()) {
        statusBar()->showMessage(tr("There's nothing to export yet."), 5000);
        return;
    }
    QSettings s = preferences();
    const QString start = s.value(QStringLiteral("exportFolder"),
                                  QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
                              .toString();
    const QString base = m_filePath.isEmpty() ? tr("Scenery") : QFileInfo(m_filePath).completeBaseName();
    QString filter;
    QString path = QFileDialog::getSaveFileName(this, tr("Export for printing"), QDir(start).filePath(base + ".3mf"),
                                                tr("3MF - best for slicers (*.3mf);;STL (*.stl);;OBJ (*.obj)"),
                                                &filter);
    if (path.isEmpty())
        return;
    const QString lower = path.toLower();
    if (!lower.endsWith(QLatin1String(".stl")) && !lower.endsWith(QLatin1String(".3mf")) &&
        !lower.endsWith(QLatin1String(".obj")))
        path += filter.contains(QStringLiteral("*.stl")) ? QStringLiteral(".stl")
                : filter.contains(QStringLiteral("*.obj")) ? QStringLiteral(".obj")
                                                             : QStringLiteral(".3mf");
    s.setValue(QStringLiteral("exportFolder"), QFileInfo(path).absolutePath());
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        struct RestoreCursor {
            ~RestoreCursor() { QApplication::restoreOverrideCursor(); }
        } restore;
        writeMeshes(exportMeshes(m_doc, ids), toPath(path), formatForPath(toPath(path)));
    } catch (const std::exception& e) {
        QMessageBox::warning(this, tr("Forge3D Scenery"), tr("It couldn't be exported:\n%1").arg(QString::fromUtf8(e.what())));
        return;
    }
    statusBar()->showMessage(tr("Exported %1.").arg(QFileInfo(path).fileName()), 6000);
}

void SceneryWindow::checkForUpdates(bool quietly)
{
    if (!m_network)
        m_network = new QNetworkAccessManager(this);
    QNetworkRequest request(QUrl(QString::fromLatin1(updates::kReleasesApi)));
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("Forge3D-Scenery/%1").arg(QString::fromLatin1(build::kVersion)));
    request.setTransferTimeout(15000);
    QNetworkReply* reply = m_network->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, quietly] {
        reply->deleteLater();
        std::optional<updates::Release> newer;
        QString problem;
        if (reply->error() != QNetworkReply::NoError) {
            problem = reply->errorString();
        } else {
            try {
                newer = updates::newerRelease(reply->readAll().toStdString(), build::kVersion, updates::kSceneryTags,
                                              build::kAppName);
            } catch (const std::exception& e) {
                problem = QString::fromUtf8(e.what());
            }
        }
        if (!problem.isEmpty()) {
            qWarning().noquote() << "Update check failed:" << problem;
            if (!quietly)
                QMessageBox::warning(this, tr("Check for Updates"),
                                     tr("Couldn't check for updates (%1).").arg(problem.toHtmlEscaped()));
            return;
        }
        if (!newer) {
            qInfo() << "Update check: up to date";
            if (!quietly)
                QMessageBox::information(this, tr("Check for Updates"),
                                         tr("You have the newest Forge3D Scenery (%1).").arg(versionText()));
            return;
        }
        const QString name = QString::fromStdString(newer->name), url = QString::fromStdString(newer->url);
        qInfo().noquote() << "Update check: newer release" << name << url;
        if (quietly) {
            auto* note = new QLabel(tr("<a href=\"%1\">%2 is out: download</a>").arg(url, name.toHtmlEscaped()));
            note->setOpenExternalLinks(true);
            statusBar()->addPermanentWidget(note);
            return;
        }
        if (QMessageBox::question(this, tr("Check for Updates"),
                                  tr("%1 is out (you have %2). Download it?").arg(name, versionText())) ==
            QMessageBox::Yes)
            QDesktopServices::openUrl(QUrl(url));
    });
}

void SceneryWindow::showAbout()
{
    QMessageBox::about(this, tr("About Forge3D Scenery"),
                       tr("<b>Forge3D Scenery %1</b><p>Scenery for models and dioramas: buildings, trees, rocks and "
                          "terrain, to your scale. The companion to Forge3D: the same engine, and the same .f3d "
                          "files, so a model opens in either.</p><p>Free software under the GNU GPL, version 3 or "
                          "later.</p>")
                           .arg(versionText()));
}

// ---- The building designer --------------------------------------------------------------

void SceneryWindow::refreshCommands()
{
    const Body* b = m_doc.find(m_selected);
    // (A roof whose house was split to fit: the house is in pieces now, not to be changed.)
    const bool building = b && (b->building || (b->roofOf != kInvalidId && m_doc.find(b->roofOf) && m_doc.isTopLevel(b->roofOf)));
    m_newBuilding->setEnabled(!designing());
    m_newRock->setEnabled(!designing());
    m_newTerrain->setEnabled(!designing());
    m_newBase->setEnabled(!designing());
    m_newTech->setEnabled(!designing());
    m_newKeep->setEnabled(!designing());
    m_newTimber->setEnabled(!designing());
    m_newTree->setEnabled(!designing());
    m_newBoundary->setEnabled(!designing());
    m_newFairy->setEnabled(!designing());
    m_splitFit->setEnabled(!designing() && b && m_doc.isTopLevel(m_selected));
    for (QPushButton* t : {m_turnLeft, m_turnRight, m_turnBy})
        t->setEnabled(!designing() && b && m_doc.isTopLevel(m_selected));
    m_setOnTerrain->setEnabled(!designing() && b && m_doc.isTopLevel(m_selected) && !b->terrain);
    {
        // A building, or its roof (or another of its own pieces): its walls come apart.
        const Body* owner = b;
        while (owner && !owner->building && owner->roofOf != kInvalidId)
            owner = m_doc.find(owner->roofOf);
        m_panels->setEnabled(!designing() && owner && owner->building && m_doc.isTopLevel(owner->id));
        m_kit->setEnabled(!designing() && !m_doc.topLevelIds().empty());
    }
    m_editBuilding->setEnabled(!designing() && (building || (b && (b->rock || b->terrain || b->tree || b->boundary || b->fairy))));
}

void SceneryWindow::changeSelected()
{
    const Body* b = m_doc.find(m_selected);
    // A fairy house's roof: its house.
    if (b && b->roofOf != kInvalidId && !m_doc.isTopLevel(b->roofOf))
        return;  // its house was split to fit (slice 141)
    if (b && b->roofOf != kInvalidId) {
        if (const Body* owner = m_doc.find(b->roofOf); owner && owner->fairy) {
            startFairy(owner->id);
            return;
        }
        if (const Body* owner = m_doc.find(b->roofOf); owner && owner->tree) {
            startTree(owner->id);  // (a tree's foliage: its tree, slice 158)
            return;
        }
    }
    if (b && b->fairy)
        startFairy(m_selected);
    else if (b && b->rock)
        startRock(m_selected);
    else if (b && b->terrain)
        startTerrain(m_selected);
    else if (b && b->tree)
        startTree(m_selected);
    else if (b && b->boundary)
        startBoundary(m_selected);
    else
        startBuilding(m_selected);
}

void SceneryWindow::startBuilding(ObjectId editing, bool keep, bool timber)
{
    if (designing())
        return;
    BuildMode mode;
    mode.active = true;
    BuildingSpec spec;
    m_editTurn = Transform::identity();  // (a new one: not turned)
    if (editing != kInvalidId) {
        const Body* b = m_doc.find(editing);
        if (b && b->roofOf != kInvalidId)  // the roof picked: its building
            b = m_doc.find(b->roofOf);
        if (!b || !b->building)
            return;
        mode.editing = b->id;
        spec = *b->building;
        // Where its design's origin is, turned as it is (slice 161).
        const Transform f = m_doc.worldTransform(b->id) * Transform::translation({-spec.offset[0], -spec.offset[1], -spec.offset[2]});
        mode.x = f.m[0][3];
        mode.y = f.m[1][3];
        mode.z = f.m[2][3];
        m_editTurn = f;
        m_editTurn.m[0][3] = m_editTurn.m[1][3] = m_editTurn.m[2][3] = 0.0;
        for (ObjectId id : m_doc.topLevelIds())
            if (const Body* r = m_doc.find(id); r && r->roofOf == b->id)
                mode.roof = id;
    } else {
        spec = keep     ? building::keep(m_scale.ratio)
               : timber ? building::timberHouse(m_scale.ratio)
                        : building::defaults(WallMaterial::Brick);
        spec.scale = m_scale.ratio;
        // On the plate's middle, or beside what's there.
        if (!m_doc.empty()) {
            Bounds all;
            for (ObjectId id : m_doc.topLevelIds()) {
                const Bounds b = m_doc.worldBounds(id);
                all.expand(b.min[0], b.min[1], b.min[2]);
                all.expand(b.max[0], b.max[1], b.max[2]);
            }
            mode.x = all.max[0] + spec.width / spec.scale / 2 + spec.overhang / spec.scale + 10.0;
            mode.y = all.center()[1];
        }
    }
    m_build = mode;
    m_buildingPanel->start(spec, editing != kInvalidId);
    m_panelDock->show();
    if (auto* scroll = qobject_cast<QScrollArea*>(m_panelDock->widget()))
        scroll->verticalScrollBar()->setValue(0);
    m_viewport->setFocus();
    statusBar()->showMessage(tr("Building: set it up on the right; Add Door, Add Window, Add Slit or Add Gateway, then click on a wall or a tower. Esc "
                                "cancels."));
    updateBuildingPreview(true);
    if (editing == kInvalidId)
        m_viewport->fitView();
    requestDetail();
    refreshCommands();
}

void SceneryWindow::endBuilding()
{
    if (!m_build.active)
        return;
    m_detailTimer->stop();
    m_build = BuildMode{};
    m_panelDock->hide();
    statusBar()->clearMessage();
    refreshScene();
}

void SceneryWindow::applyBuilding()
{
    if (!m_build.active)
        return;
    const BuildingSpec spec = m_buildingPanel->spec();
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        struct RestoreCursor {
            ~RestoreCursor() { QApplication::restoreOverrideCursor(); }
        } restore;
        if (m_build.editing != kInvalidId) {
            building::update(m_stack, m_doc, m_build.editing, spec);
            m_selected = m_build.editing;
        } else {
            m_selected = building::add(m_stack, m_doc, spec, tr("Building").toStdString(), m_build.x, m_build.y);
        }
    } catch (const std::exception& e) {
        m_buildingPanel->setStatus(tr("It couldn't be made: %1").arg(QString::fromUtf8(e.what())), true);
        return;
    }
    endBuilding();
    statusBar()->showMessage(tr("Building made. Double-click it in Objects to change it."), 8000);
}

namespace {
// Separate pieces (a portcullis...) as one mesh to show.
std::shared_ptr<const Mesh> joined(const std::vector<std::pair<std::string, Mesh>>& pieces)
{
    Mesh all;
    for (const auto& [role, m] : pieces) {
        const auto base = std::uint32_t(all.positions.size() / 3);
        all.positions.insert(all.positions.end(), m.positions.begin(), m.positions.end());
        for (std::uint32_t v : m.indices)
            all.indices.push_back(base + v);
    }
    if (all.indices.empty())
        return nullptr;
    return std::make_shared<const Mesh>(meshkernel::displayMesh(meshkernel::fromTriangles(all.positions, all.indices)));
}
}  // namespace

// The building as it's set up: quickly (plain walls) now, in full a moment later.
void SceneryWindow::updateBuildingPreview(bool quick)
{
    if (!m_build.active)
        return;
    const BuildingSpec spec = m_buildingPanel->spec();
    ++m_build.generation;
    try {
        if (quick) {
            const building::Made made = building::make(spec, true);
            m_build.walls = std::make_shared<const Mesh>(
                meshkernel::displayMesh(meshkernel::fromTriangles(made.walls.positions, made.walls.indices)));
            m_build.roofMesh =
                made.roof.empty() ? nullptr
                                  : std::make_shared<const Mesh>(meshkernel::displayMesh(
                                        meshkernel::fromTriangles(made.roof.positions, made.roof.indices)));
            m_build.piecesMesh = joined(made.pieces);
        }
        {
            // The posts at the footprint's corners, to drag.
            Mesh posts;
            std::vector<Mesh> markers;
            for (std::size_t i = 0; i < building::corners(spec).size(); ++i)
                markers.push_back(building::cornerMarker(spec, i));
            // A drawn outline's bend handles (drawing with curves, or any wall bent already).
            bool bentAny = false;
            for (const OutlinePoint& p : spec.outline)
                bentAny = bentAny || std::abs(p.bulge) > 1e-4;
            if (spec.shape == BuildingShape::Drawn && (m_buildingPanel->drawStyle() == BuildingPanel::kCurves || bentAny))
                for (std::size_t i = 0; i < spec.outline.size(); ++i)
                    markers.push_back(building::bendMarker(spec, i));
            for (const Mesh& one : markers) {
                const auto base = std::uint32_t(posts.positions.size() / 3);
                posts.positions.insert(posts.positions.end(), one.positions.begin(), one.positions.end());
                for (std::uint32_t v : one.indices)
                    posts.indices.push_back(base + v);
            }
            m_build.posts = std::make_shared<const Mesh>(
                meshkernel::displayMesh(meshkernel::fromTriangles(posts.positions, posts.indices)));
        }
        const int picked = m_buildingPanel->selectedOpening();
        const int pickedTower = m_buildingPanel->selectedTower();
        const auto shown = [](const Mesh& m) {
            return std::make_shared<const Mesh>(meshkernel::displayMesh(meshkernel::fromTriangles(m.positions, m.indices)));
        };
        m_build.marker = picked >= 0 && picked < int(spec.openings.size())
                             ? shown(building::openingMarker(spec, spec.openings[std::size_t(picked)]))
                         : pickedTower >= 0 && pickedTower < int(spec.towers.size())
                             ? shown(building::towerMarker(spec, std::size_t(pickedTower)))
                             : nullptr;
        m_buildingPanel->setStatus({}, false);
    } catch (const std::exception& e) {
        m_buildingPanel->setStatus(QString::fromUtf8(e.what()), true);
    }
    refreshScene();
}

void SceneryWindow::requestDetail()
{
    if (!m_build.active)
        return;
    const BuildingSpec spec = m_buildingPanel->spec();
    const int generation = m_build.generation;
    QPointer<SceneryWindow> self(this);
    if (m_detail.valid())
        m_detail.wait();  // one at a time
    m_detail = std::async(std::launch::async, [self, spec, generation] {
        std::shared_ptr<const Mesh> walls, roof, pieces;
        QStringList notes;
        QString problem;
        try {
            const building::Made made = building::make(spec);
            walls = std::make_shared<const Mesh>(
                meshkernel::displayMesh(meshkernel::fromTriangles(made.walls.positions, made.walls.indices)));
            if (!made.roof.empty())
                roof = std::make_shared<const Mesh>(
                    meshkernel::displayMesh(meshkernel::fromTriangles(made.roof.positions, made.roof.indices)));
            pieces = joined(made.pieces);
            for (const auto& n : made.notes)
                notes << QString::fromStdString(n);
        } catch (const std::exception& e) {
            problem = QString::fromUtf8(e.what());
        }
        QMetaObject::invokeMethod(
            qApp,
            [self, generation, walls, roof, pieces, notes, problem] {
                if (!self || !self->m_build.active || self->m_build.generation != generation)
                    return;  // changed since: a newer one is on its way
                if (!problem.isEmpty()) {
                    self->m_buildingPanel->setStatus(problem, true);
                    return;
                }
                self->m_build.walls = walls;
                self->m_build.roofMesh = roof;
                self->m_build.piecesMesh = pieces;
                self->m_buildingPanel->setNotes(notes);
                self->refreshScene();
            },
            Qt::QueuedConnection);
    });
}

std::optional<std::array<double, 2>> SceneryWindow::plateSpot(const QVector3D& origin, const QVector3D& direction) const
{
    // Where the ray meets the plate, real mm about the building's middle.
    if (std::abs(direction.z()) < 1e-9)
        return std::nullopt;
    const double t = (m_build.z - origin.z()) / direction.z();
    if (t < 0)
        return std::nullopt;
    const double scale = m_buildingPanel->spec().scale;
    return std::array<double, 2>{(origin.x() + direction.x() * t - m_build.x) * scale,
                                 (origin.y() + direction.y() * t - m_build.y) * scale};
}

void SceneryWindow::updateDraft()
{
    m_build.draftMesh.reset();
    if (!m_build.active || !m_build.drawing)
        return;
    const BuildingSpec spec = m_buildingPanel->spec();
    const double k = 1.0 / spec.scale, w = std::max(0.35, 0.004 * std::max(spec.width, spec.depth) * k), h = 0.4;
    std::vector<std::array<double, 2>> line;
    if (m_buildingPanel->drawStyle() == BuildingPanel::kFreehand)
        line = m_build.freehand;
    else {
        for (const OutlinePoint& p : m_build.draft)
            line.push_back({p.x, p.y});
        if (m_build.hover && !line.empty())
            line.push_back(*m_build.hover);
    }
    std::vector<MeshSolid> bits;
    try {
        for (std::size_t i = 0; i + 1 < line.size(); ++i) {
            const double ax = line[i][0] * k, ay = line[i][1] * k, bx = line[i + 1][0] * k, by = line[i + 1][1] * k;
            const double l = std::hypot(bx - ax, by - ay);
            if (l < 1e-6)
                continue;
            const double nx = -(by - ay) / l * w / 2, ny = (bx - ax) / l * w / 2;
            bits.push_back(meshkernel::extruded({{{ax - nx, ay - ny}, {bx - nx, by - ny}, {bx + nx, by + ny}, {ax + nx, ay + ny}}}, 0, h));
        }
        if (m_buildingPanel->drawStyle() != BuildingPanel::kFreehand)
            for (const OutlinePoint& p : m_build.draft) {
                const double x = p.x * k, y = p.y * k, r = 1.6 * w;
                bits.push_back(meshkernel::extruded({{{x - r, y - r}, {x + r, y - r}, {x + r, y + r}, {x - r, y + r}}}, 0, 3 * h));
            }
        if (!bits.empty())
            m_build.draftMesh = std::make_shared<const Mesh>(meshkernel::displayMesh(meshkernel::together(bits)));
    } catch (const std::exception&) {
    }
}

void SceneryWindow::finishDrawing(std::vector<OutlinePoint> o)
{
    m_build.drawing = false;
    m_build.draft.clear();
    m_build.freehand.clear();
    m_build.hover.reset();
    m_buildingPanel->setDrawing(false);
    updateDraft();
    BuildingSpec spec = m_buildingPanel->spec();
    o = outline::anticlockwise(std::move(o));
    if (const auto bad = outline::problem(o, spec.material == WallMaterial::Logs ? spec.unitHeight : spec.wallThickness)) {
        statusBar()->showMessage(QString::fromStdString(*bad) + tr(" Draw it again (Draw Outline)."), 8000);
        refreshScene();
        return;
    }
    spec.shape = BuildingShape::Drawn;
    spec = building::withOutline(spec, o);
    m_buildingPanel->setSpec(spec);
    statusBar()->showMessage(tr("Outline drawn: drag its corners to change it; double-click a wall to put a corner in."), 8000);
    updateBuildingPreview(true);
    m_detailTimer->start();
}

bool SceneryWindow::drawClicked(const QVector3D& origin, const QVector3D& direction)
{
    if (!m_build.active || !m_build.drawing || m_buildingPanel->drawStyle() == BuildingPanel::kFreehand)
        return m_build.active && m_build.drawing;
    const auto p = plateSpot(origin, direction);
    if (!p)
        return true;
    const bool free = QGuiApplication::keyboardModifiers() & Qt::ShiftModifier;
    const auto at = outline::snapped(*p, m_build.draft, free ? 0.0 : 100.0, !free);
    if (!m_build.draft.empty()) {
        const BuildingSpec spec = m_buildingPanel->spec();
        const double near = std::max(250.0, 0.03 * std::max(spec.width, spec.depth));
        // Back on the first corner: it's closed.
        if (m_build.draft.size() >= 3 && std::hypot(at[0] - m_build.draft.front().x, at[1] - m_build.draft.front().y) < near) {
            finishDrawing(m_build.draft);
            return true;
        }
        if (std::hypot(at[0] - m_build.draft.back().x, at[1] - m_build.draft.back().y) < 1.0)
            return true;  // the same corner again
    }
    m_build.draft.push_back({at[0], at[1], 0.0});
    updateDraft();
    refreshScene();
    return true;
}

std::optional<building::Spot> SceneryWindow::spotFromRay(const QVector3D& origin, const QVector3D& direction) const
{
    const BuildingSpec spec = m_buildingPanel->spec();
    return building::spotAt(spec, {origin.x() - m_build.x, origin.y() - m_build.y, origin.z() - m_build.z},
                            {direction.x(), direction.y(), direction.z()});
}

std::pair<QVector3D, QVector3D> SceneryWindow::intoDesign(const QVector3D& o, const QVector3D& d) const
{
    if (!designing())
        return {o, d};
    const auto at = m_build.active     ? std::array<double, 3>{m_build.x, m_build.y, m_build.z}
                    : m_terrain.active ? std::array<double, 3>{m_terrain.x, m_terrain.y, m_terrain.z}
                    : m_boundary.active ? std::array<double, 3>{m_boundary.x, m_boundary.y, m_boundary.z}
                    : m_fairy.active   ? std::array<double, 3>{m_fairy.x, m_fairy.y, m_fairy.z}
                    : m_tree.active    ? std::array<double, 3>{m_tree.x, m_tree.y, m_tree.z}
                    : m_rock.active    ? std::array<double, 3>{m_rock.x, m_rock.y, m_rock.z}
                                       : std::array<double, 3>{0, 0, 0};
    // Turned back: the turn's transpose, about the design's origin.
    const auto& r = m_editTurn.m;
    const auto back = [&](double x, double y, double z) {
        return QVector3D(float(r[0][0] * x + r[1][0] * y + r[2][0] * z), float(r[0][1] * x + r[1][1] * y + r[2][1] * z),
                         float(r[0][2] * x + r[1][2] * y + r[2][2] * z));
    };
    const QVector3D p{float(at[0]), float(at[1]), float(at[2])};
    const QVector3D rel = o - p;
    return {p + back(rel.x(), rel.y(), rel.z()), back(d.x(), d.y(), d.z())};
}

void SceneryWindow::onViewClicked(const QVector3D& origin, const QVector3D& direction)
{
    if (fairyClicked(origin, direction))
        return;
    if (boundaryClicked(origin, direction))
        return;
    if (m_terrain.active) {
        terrainClicked(origin, direction);
        return;
    }
    if (!m_build.active) {
        if (!designing())
            pickInView(origin, direction);
        return;
    }
    if (drawClicked(origin, direction))
        return;
    const auto spot = spotFromRay(origin, direction);
    BuildingSpec spec = m_buildingPanel->spec();
    const std::array<double, 3> o{origin.x() - m_build.x, origin.y() - m_build.y, origin.z() - m_build.z},
        d{direction.x(), direction.y(), direction.z()};
    if (spec.shape == BuildingShape::Drawn && m_build.placing < 0 && spot && spot->wall < building::kTowerWall) {
        // A double-click on a wall of a drawn outline: a corner put in there (slice 137).
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (spot->wall == m_build.lastWall && now - m_build.lastClick < QApplication::doubleClickInterval()) {
            m_build.lastClick = 0;
            m_build.lastWall = -1;
            const int ow = building::outlineWall(spec, spot->wall);
            const building::Face f = building::face(spec, spot->wall);
            const std::array<double, 2> at{(f.start[0] + f.along[0] * spot->along / spec.scale) * spec.scale,
                                           (f.start[1] + f.along[1] * spot->along / spec.scale) * spec.scale};
            if (ow >= 0) {
                const BuildingSpec more = building::withOutline(spec, outline::withCorner(spec.outline, std::size_t(ow), at));
                if (outline::problem(more.outline, spec.material == WallMaterial::Logs ? spec.unitHeight : spec.wallThickness)) {
                    statusBar()->showMessage(tr("A corner can't go there (too near another)."), 5000);
                } else {
                    m_buildingPanel->setSpec(more);
                    m_build.pickedCorner = ow + 1;
                    m_buildingPanel->setPickedCorner(ow + 1);
                    statusBar()->showMessage(tr("Corner put in: drag its post to move it."), 5000);
                    updateBuildingPreview(true);
                    m_detailTimer->start();
                }
            }
            return;
        }
        m_build.lastClick = now;
        m_build.lastWall = spot->wall;
    }
    if (m_build.placing == BuildingPanel::kPlaceTower) {
        // On a corner's post, or on a wall where it was clicked (snapped onto its middle).
        std::optional<std::array<double, 2>> at;
        if (const auto c = building::pickedCorner(spec, o, d))
            at = building::corners(spec)[*c];
        else if (spot && spot->wall < building::kTowerWall) {
            const building::Face f = building::face(spec, spot->wall);
            at = std::array<double, 2>{(f.start[0] + f.along[0] * spot->along / spec.scale) * spec.scale,
                                       (f.start[1] + f.along[1] * spot->along / spec.scale) * spec.scale};
        }
        if (!at) {
            statusBar()->showMessage(tr("Click a corner's post or a wall."), 5000);
            return;
        }
        spec.towers.push_back(building::tower(spec, TowerShape::Round, (*at)[0], (*at)[1]));
        m_build.placing = -1;
        m_buildingPanel->setPlacing(-1);
        m_buildingPanel->setSpec(spec);
        m_buildingPanel->selectOpening(-1);
        m_buildingPanel->selectTower(int(spec.towers.size()) - 1);
        statusBar()->showMessage(tr("Tower placed. Drag it to move it; set it up on the right."), 6000);
        updateBuildingPreview(true);
        m_detailTimer->start();
        return;
    }
    if (m_build.placing >= 0) {
        if (!spot) {
            statusBar()->showMessage(tr("That's not on a wall or a tower: click on the outside of one."), 5000);
            return;
        }
        const BuildingOpening o = building::openingAt(spec, OpeningKind(m_build.placing), *spot);
        if (building::clashes(spec, o)) {
            statusBar()->showMessage(tr("That's on top of another door or window: click somewhere clear."), 5000);
            return;
        }
        spec.openings.push_back(o);
        m_build.placing = -1;
        m_buildingPanel->setPlacing(-1);
        m_buildingPanel->setSpec(spec);
        m_buildingPanel->selectTower(-1);
        m_buildingPanel->selectOpening(int(spec.openings.size()) - 1);
        statusBar()->showMessage(tr("Placed. Drag it to move it; set its size on the right."), 6000);
        updateBuildingPreview(true);
        m_detailTimer->start();
        return;
    }
    // A door or window on a tower first (slice 122): then the tower itself.
    if (const auto picked = spot ? building::pickedOpening(spec, *spot) : std::nullopt;
        picked && building::onTower(spec.openings[*picked])) {
        m_buildingPanel->selectTower(-1);
        m_buildingPanel->selectOpening(int(*picked));
        updateBuildingPreview(false);
        return;
    }
    if (const auto t = building::pickedTower(spec, o, d)) {
        m_buildingPanel->selectOpening(-1);
        m_buildingPanel->selectTower(int(*t));
        updateBuildingPreview(false);
        return;
    }
    const auto picked = spot ? building::pickedOpening(spec, *spot) : std::nullopt;
    m_buildingPanel->selectOpening(picked ? int(*picked) : -1);
    m_buildingPanel->selectTower(-1);
    updateBuildingPreview(false);
}

void SceneryWindow::onViewPressed(const QVector3D& origin, const QVector3D& direction)
{
    if (fitPressed(origin, direction))
        return;
    if (fairyPressed(origin, direction))
        return;
    if (boundaryPressed(origin, direction))
        return;
    if (m_terrain.active) {
        terrainPressed(origin, direction);
        return;
    }
    if (!m_build.active || m_build.placing >= 0)
        return;
    if (m_build.drawing) {
        // Freehand (slice 137): the path begins.
        if (m_buildingPanel->drawStyle() == BuildingPanel::kFreehand)
            if (const auto p = plateSpot(origin, direction)) {
                m_build.freehand = {*p};
                updateDraft();
                refreshScene();
            }
        return;
    }
    {
        // A drawn outline's bend handle (slice 137).
        const BuildingSpec spec = m_buildingPanel->spec();
        double z = 0;
        bool bentAny = false;
        for (const OutlinePoint& p : spec.outline)
            bentAny = bentAny || std::abs(p.bulge) > 1e-4;
        if (m_buildingPanel->drawStyle() == BuildingPanel::kCurves || bentAny)
            if (const auto b = building::pickedBend(spec, {origin.x() - m_build.x, origin.y() - m_build.y, origin.z() - m_build.z},
                                                    {direction.x(), direction.y(), direction.z()}, &z);
                b && !building::pickedCorner(spec, {origin.x() - m_build.x, origin.y() - m_build.y, origin.z() - m_build.z},
                                             {direction.x(), direction.y(), direction.z()})) {
                m_build.bend = int(*b);
                m_build.bendZ = z;
                return;
            }
    }
    if (const auto spot = spotFromRay(origin, direction); spot && spot->wall >= building::kTowerWall) {
        // A door or window on a tower: drag it round the tower (before dragging the tower).
        const BuildingSpec spec = m_buildingPanel->spec();
        if (const auto picked = building::pickedOpening(spec, *spot)) {
            const BuildingOpening& o = spec.openings[*picked];
            m_build.dragging = int(*picked);
            m_build.grabAlong = spot->along - o.along;
            m_build.grabUp = spot->up - o.bottom;
            m_buildingPanel->selectTower(-1);
            m_buildingPanel->selectOpening(int(*picked));
            return;
        }
    }
    {
        // A tower: drag it (it snaps to corners and walls).
        const BuildingSpec spec = m_buildingPanel->spec();
        double z = 0;
        if (const auto t = building::pickedTower(spec, {origin.x() - m_build.x, origin.y() - m_build.y, origin.z() - m_build.z},
                                                 {direction.x(), direction.y(), direction.z()}, &z)) {
            m_build.tower = int(*t);
            m_build.towerZ = z;
            m_buildingPanel->selectOpening(-1);
            m_buildingPanel->selectTower(int(*t));
            return;
        }
    }
    {
        // A corner's post first: drag it to size the footprint.
        const BuildingSpec spec = m_buildingPanel->spec();
        double z = 0;
        if (const auto c = building::pickedCorner(spec, {origin.x() - m_build.x, origin.y() - m_build.y, origin.z() - m_build.z},
                                                  {direction.x(), direction.y(), direction.z()}, &z)) {
            m_build.corner = int(*c);
            m_build.cornerZ = z;
            m_build.pickedCorner = spec.shape == BuildingShape::Drawn ? int(*c) : -1;
            m_buildingPanel->setPickedCorner(m_build.pickedCorner);
            return;
        }
    }
    const auto spot = spotFromRay(origin, direction);
    if (!spot)
        return;
    const BuildingSpec spec = m_buildingPanel->spec();
    const auto picked = building::pickedOpening(spec, *spot);
    if (!picked)
        return;
    const BuildingOpening& o = spec.openings[*picked];
    m_build.dragging = int(*picked);
    m_build.grabAlong = spot->along - o.along;
    m_build.grabUp = spot->up - o.bottom;
    m_buildingPanel->selectOpening(int(*picked));
}

void SceneryWindow::onViewDragged(const QVector3D& origin, const QVector3D& direction)
{
    if (fitDragged(origin, direction))
        return;
    if (fairyDragged(origin, direction))
        return;
    if (boundaryDragged(origin, direction))
        return;
    if (m_terrain.active) {
        terrainDragged(origin, direction);
        return;
    }
    if (m_build.active && m_build.drawing) {
        if (m_buildingPanel->drawStyle() == BuildingPanel::kFreehand && !m_build.freehand.empty())
            if (const auto p = plateSpot(origin, direction)) {
                const BuildingSpec spec = m_buildingPanel->spec();
                if (std::hypot((*p)[0] - m_build.freehand.back()[0], (*p)[1] - m_build.freehand.back()[1]) > 0.5 * spec.scale) {
                    m_build.freehand.push_back(*p);
                    updateDraft();
                    refreshScene();
                }
            }
        return;
    }
    if (m_build.active && m_build.bend >= 0) {
        if (std::abs(direction.z()) < 1e-9)
            return;
        const double t = (m_build.bendZ + m_build.z - origin.z()) / direction.z();
        if (t < 0)
            return;
        const BuildingSpec spec = m_buildingPanel->spec();
        const double x = (origin.x() + direction.x() * t - m_build.x) * spec.scale;
        const double y = (origin.y() + direction.y() * t - m_build.y) * spec.scale;
        const BuildingSpec b = building::bent(spec, std::size_t(m_build.bend), x, y);
        if (b == spec)
            return;
        m_buildingPanel->setSpec(b);
        updateBuildingPreview(true);
        return;
    }
    if (m_build.active && m_build.tower >= 0) {
        if (std::abs(direction.z()) < 1e-9)
            return;
        const double t = (m_build.towerZ + m_build.z - origin.z()) / direction.z();
        if (t < 0)
            return;
        BuildingSpec spec = m_buildingPanel->spec();
        if (m_build.tower >= int(spec.towers.size()))
            return;
        BuildingTower& tw = spec.towers[std::size_t(m_build.tower)];
        const double x = (origin.x() + direction.x() * t - m_build.x) * spec.scale;
        const double y = (origin.y() + direction.y() * t - m_build.y) * spec.scale;
        const auto at = building::snapTower(spec, tw.size, x, y);
        if (at[0] == tw.x && at[1] == tw.y)
            return;
        tw.x = at[0];
        tw.y = at[1];
        m_buildingPanel->setSpec(spec);
        m_buildingPanel->selectTower(m_build.tower);
        updateBuildingPreview(true);
        return;
    }
    if (m_build.active && m_build.corner >= 0) {
        // Where the ray crosses the height it was grabbed at.
        if (std::abs(direction.z()) < 1e-9)
            return;
        const double t = (m_build.cornerZ + m_build.z - origin.z()) / direction.z();
        if (t < 0)
            return;
        BuildingSpec spec = m_buildingPanel->spec();
        const double x = (origin.x() + direction.x() * t - m_build.x) * spec.scale;
        const double y = (origin.y() + direction.y() * t - m_build.y) * spec.scale;
        const BuildingSpec moved = building::movedCorner(spec, std::size_t(m_build.corner), x, y);
        if (moved == spec)
            return;
        m_buildingPanel->setSpec(moved);
        updateBuildingPreview(true);
        return;
    }
    if (!m_build.active || m_build.dragging < 0)
        return;
    BuildingSpec spec = m_buildingPanel->spec();
    if (m_build.dragging >= int(spec.openings.size()))
        return;
    const auto spot = spotFromRay(origin, direction);
    if (!spot)
        return;
    BuildingOpening& o = spec.openings[std::size_t(m_build.dragging)];
    o.wall = spot->wall;  // onto another wall, if it's dragged round a corner
    o.along = spot->along - m_build.grabAlong;
    if (!building::fromFloor(o.kind) && o.kind != OpeningKind::Dormer)
        o.bottom = spot->up - m_build.grabUp;
    o = building::keptIn(spec, o);
    if (building::clashes(spec, o, std::size_t(m_build.dragging)))
        return;  // kept where it was: it would be on top of another
    m_buildingPanel->setSpec(spec);
    m_buildingPanel->selectOpening(m_build.dragging);
    updateBuildingPreview(true);
}

void SceneryWindow::onViewReleased()
{
    if (fitReleased())
        return;
    if (fairyReleased())
        return;
    if (m_boundary.active) {
        if (m_boundary.dragging >= 0) {
            m_boundary.dragging = -1;
            m_boundaryTimer->start();
        }
        return;
    }
    if (m_terrain.active) {
        if (m_terrain.dragging >= 0) {
            m_terrain.dragging = -1;
            m_terrainTimer->start();
        }
        return;
    }
    if (m_build.active && m_build.drawing) {
        if (m_buildingPanel->drawStyle() == BuildingPanel::kFreehand && m_build.freehand.size() > 2) {
            const BuildingSpec spec = m_buildingPanel->spec();
            double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
            for (const auto& p : m_build.freehand)
                x0 = std::min(x0, p[0]), y0 = std::min(y0, p[1]), x1 = std::max(x1, p[0]), y1 = std::max(y1, p[1]);
            const double tol = std::max(80.0, 0.025 * std::max(x1 - x0, y1 - y0));
            std::vector<OutlinePoint> o = outline::simplified(m_build.freehand, tol);
            for (OutlinePoint& p : o)
                p.x = std::round(p.x / 10.0) * 10.0, p.y = std::round(p.y / 10.0) * 10.0;
            finishDrawing(o);
        }
        return;
    }
    if (m_build.active && (m_build.corner >= 0 || m_build.tower >= 0 || m_build.bend >= 0)) {
        m_build.corner = -1;
        m_build.tower = -1;
        m_build.bend = -1;
        m_detailTimer->start();
        return;
    }
    if (!m_build.active || m_build.dragging < 0)
        return;
    m_build.dragging = -1;
    m_detailTimer->start();
}

// ---- Moving a shape (slice 128) -------------------------------------------------------

std::optional<view::GizmoTarget> SceneryWindow::moveGizmo() const
{
    if (m_selected == kInvalidId || !m_doc.find(m_selected))
        return std::nullopt;
    const Bounds b = m_doc.worldBounds(m_selected);
    if (!b.valid)
        return std::nullopt;
    const auto c = b.center(), size = b.size();
    view::GizmoTarget t;
    t.centre = QVector3D(c[0], c[1], c[2]);
    t.halfExtents = QVector3D(size[0] / 2, size[1] / 2, size[2] / 2);
    t.resizable = false;
    return t;
}

void SceneryWindow::pickInView(const QVector3D& origin, const QVector3D& direction)
{
    Ray ray;
    ray.origin = {origin.x(), origin.y(), origin.z()};
    ray.direction = {direction.x(), direction.y(), direction.z()};
    ObjectId id = kInvalidId;
    try {
        if (const auto hit = pick(m_doc, ray))
            id = hit->id;
    } catch (const std::exception&) {
    }
    const auto row = std::find(m_rows.begin(), m_rows.end(), id);
    m_objects->setCurrentRow(row == m_rows.end() ? -1 : int(row - m_rows.begin()));
}

bool SceneryWindow::movePressed(const QVector3D& origin, const QVector3D& direction, const view::GizmoHandle& handle)
{
    m_move.reset();
    if (designing() || handle.kind != view::GizmoHandle::Kind::Arrow)
        return false;
    const auto target = moveGizmo();
    if (!target)
        return false;
    MoveDrag d;
    d.handle = handle;
    d.centre = target->centre;
    d.dir = QVector3D(handle.axis == 0, handle.axis == 1, handle.axis == 2);
    const auto s = view::closestOnLine(origin, direction, d.centre, d.dir);
    if (!s)
        return false;
    d.start = *s;
    // The shape, and its pieces (a building's roof, floors, portcullis...) if it's not one itself.
    d.before.push_back({m_selected, m_doc.find(m_selected)->placement});
    for (ObjectId id : m_doc.topLevelIds())
        if (const Body* b = m_doc.find(id); b && id != m_selected && b->roofOf == m_selected)
            d.before.push_back({id, b->placement});
    // A roof lifted off takes its moss with it (slice 134).
    const auto endsWith = [](const std::string& s, const std::string& end) {
        return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
    };
    if (const Body* picked = m_doc.find(m_selected); picked && picked->roofOf != kInvalidId && endsWith(picked->name, " roof"))
        for (ObjectId id : m_doc.topLevelIds())
            if (const Body* b = m_doc.find(id); b && b->roofOf == picked->roofOf && endsWith(b->name, " moss"))
                d.before.push_back({id, b->placement});
    m_move = d;
    m_viewport->setActiveHandle(handle);
    return true;
}

bool SceneryWindow::moveDragged(const QVector3D& origin, const QVector3D& direction)
{
    if (!m_move)
        return false;
    const auto s = view::closestOnLine(origin, direction, m_move->centre, m_move->dir);
    if (!s)
        return true;
    const double by = view::snapTo(*s - m_move->start, 0.1);
    const int axis = m_move->handle.axis;
    try {
        for (auto [id, p] : m_move->before) {
            (axis == 0 ? p.x : axis == 1 ? p.y : p.z) += by;
            m_doc.setPlacement(id, p);
        }
    } catch (const std::exception&) {
    }
    m_move->moved = m_move->moved || std::abs(by) > 1e-9;
    statusBar()->showMessage(tr("Moving %1 mm along %2").arg(by, 0, 'f', 1).arg(QChar("XYZ"[axis])));
    refreshScene();
    return true;
}

bool SceneryWindow::moveReleased()
{
    if (!m_move)
        return false;
    const MoveDrag d = *m_move;
    m_move.reset();
    m_viewport->setActiveHandle({});
    if (d.moved) {
        std::vector<Placement> after;
        for (const auto& [id, p] : d.before) {
            after.push_back(m_doc.find(id)->placement);
            m_doc.setPlacement(id, p);
        }
        m_stack.beginMacro("Move");
        for (std::size_t i = 0; i < d.before.size(); ++i)
            m_stack.execute(std::make_unique<SetPlacementCommand>(d.before[i].first, after[i], false));
        m_stack.endMacro();
        statusBar()->showMessage(tr("Moved. (Undo puts it back; changing its building puts its pieces back in place.)"), 6000);
    }
    refreshScene();
    return true;
}

void SceneryWindow::turnSelected(double degrees)
{
    const Body* picked = m_doc.find(m_selected);
    if (designing() || !picked || !m_doc.isTopLevel(m_selected) || degrees == 0.0)
        return;
    // The shape and its pieces, as Move takes them; turned about the shape's middle.
    std::vector<ObjectId> ids{m_selected};
    for (ObjectId id : m_doc.topLevelIds())
        if (const Body* b = m_doc.find(id); b && id != m_selected && b->roofOf == m_selected)
            ids.push_back(id);
    const auto endsWith = [](const std::string& s, const std::string& end) {
        return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
    };
    if (picked->roofOf != kInvalidId && endsWith(picked->name, " roof"))
        for (ObjectId id : m_doc.topLevelIds())
            if (const Body* b = m_doc.find(id); b && b->roofOf == picked->roofOf && endsWith(b->name, " moss"))
                ids.push_back(id);
    const Bounds bb = m_doc.worldBounds(m_selected);
    if (!bb.valid)
        return;
    const double cx = (bb.min[0] + bb.max[0]) / 2, cy = (bb.min[1] + bb.max[1]) / 2;
    const Transform turn = Transform::translation({cx, cy, 0}) * Transform::rotationXYZ(0, 0, degrees) *
                           Transform::translation({-cx, -cy, 0});
    m_stack.beginMacro("Turn");
    try {
        for (ObjectId id : ids) {
            const Body* b = m_doc.find(id);
            const Vec3 c = pivotOf(*b);
            const Placement p = placementFromTransform(turn * placementTransform(b->placement, c), c);
            m_stack.execute(std::make_unique<SetPlacementCommand>(id, p, false));
        }
    } catch (const std::exception& e) {
        m_stack.abortMacro();
        statusBar()->showMessage(QString::fromStdString(e.what()), 6000);
        return;
    }
    m_stack.endMacro();
    statusBar()->showMessage(degrees > 0 ? tr("Turned %1° anticlockwise.").arg(degrees)
                                         : tr("Turned %1° clockwise.").arg(-degrees),
                             5000);
    refreshScene();
}

void SceneryWindow::setOnTerrain()
{
    const Body* picked = m_doc.find(m_selected);
    if (designing() || !picked || !m_doc.isTopLevel(m_selected) || picked->terrain)
        return;
    // The shape and its pieces, as Turn takes them.
    std::vector<ObjectId> ids{m_selected};
    for (ObjectId id : m_doc.topLevelIds())
        if (const Body* b = m_doc.find(id); b && id != m_selected && b->roofOf == m_selected)
            ids.push_back(id);
    const Body* owner = picked;
    while (owner && !owner->building && !owner->fairy && owner->roofOf != kInvalidId)
        owner = m_doc.find(owner->roofOf);
    if (owner && owner != picked && m_doc.isTopLevel(owner->id)) {
        // A roof picked: its building and all its pieces.
        ids = {owner->id};
        for (ObjectId id : m_doc.topLevelIds())
            if (const Body* b = m_doc.find(id); b && id != owner->id && b->roofOf == owner->id)
                ids.push_back(id);
    } else {
        owner = picked;
    }
    // Its points, in the world.
    std::vector<Vec3> points;
    double zLow = 1e300;
    for (ObjectId id : ids) {
        const Body* b = m_doc.find(id);
        if (!b || !std::holds_alternative<MeshSpec>(b->spec))
            continue;
        const MeshSpec& spec = std::get<MeshSpec>(b->spec);
        const MeshData& d = *spec.data;
        const Transform t = m_doc.worldTransform(id);
        const Vec3 sc{spec.width / d.size[0], spec.depth / d.size[1], spec.height / d.size[2]};
        for (std::size_t i = 0; i + 2 < d.positions.size(); i += 3) {
            const Vec3 p = t.apply({d.positions[i] * sc[0], d.positions[i + 1] * sc[1], d.positions[i + 2] * sc[2]});
            points.push_back(p);
            zLow = std::min(zLow, p[2]);
        }
    }
    if (points.empty())
        return;
    Vec3 mid{0, 0, 0};
    for (const Vec3& p : points)
        mid = {mid[0] + p[0], mid[1] + p[1], mid[2] + p[2]};
    mid = {mid[0] / double(points.size()), mid[1] / double(points.size()), mid[2] / double(points.size())};
    // The terrain under its middle.
    const Body* ground = nullptr;
    Transform frame;
    for (ObjectId id : m_doc.topLevelIds()) {
        const Body* t = m_doc.find(id);
        if (!t || !t->terrain || ids.end() != std::find(ids.begin(), ids.end(), id))
            continue;
        const Transform f = designFrame(*t, t->terrain->offset);
        const Vec3 local = f.inverse().apply(mid);
        if (terrain::inside(*t->terrain, local[0] * t->terrain->scale, local[1] * t->terrain->scale)) {
            ground = t;
            frame = f;
            break;
        }
    }
    if (!ground) {
        statusBar()->showMessage(tr("There's no terrain under it: move it over a terrain piece first."), 6000);
        return;
    }
    const Transform toLocal = frame.inverse();
    std::vector<std::array<double, 2>> flat;
    flat.reserve(points.size());
    for (const Vec3& p : points) {
        const Vec3 l = toLocal.apply(p);
        flat.push_back({l[0], l[1]});
    }
    const bool pad = owner->building || owner->fairy;
    const double angle = eulerXYZ(m_doc.worldTransform(owner->id))[2] - eulerXYZ(frame)[2];
    const ObjectId groundId = ground->id;
    terrain::Seat seat;
    try {
        seat = terrain::seat(*ground->terrain, flat, angle, pad);
    } catch (const std::exception& e) {
        statusBar()->showMessage(QString::fromStdString(e.what()), 6000);
        return;
    }
    const Vec3 localMid = toLocal.apply(mid);
    const double target = frame.apply({localMid[0], localMid[1], seat.z})[2];
    double dz = target - zLow;
    if (owner->tree && owner->tree->foot == TreeFoot::Peg)
        dz -= tree::footOf(*owner->tree)[1];  // (its peg pushed into the ground)
    m_stack.beginMacro(pad ? "Set on Terrain (a pad)" : "Set on Terrain");
    try {
        if (pad)
            terrain::update(m_stack, m_doc, groundId, seat.spec);
        for (ObjectId id : ids) {
            const Body* b = m_doc.find(id);
            Placement p = b->placement;
            p.z += dz;
            m_stack.execute(std::make_unique<SetPlacementCommand>(id, p, false));
        }
    } catch (const std::exception& e) {
        m_stack.abortMacro();
        statusBar()->showMessage(QString::fromStdString(e.what()), 6000);
        return;
    }
    m_stack.endMacro();
    statusBar()->showMessage(pad ? tr("Set on the terrain, on a level pad cut for it (double-click the terrain to change "
                                      "the pad).")
                                 : tr("Set on the terrain, on the lowest of the ground under it."),
                             6000);
    refreshScene();
}

void SceneryWindow::deleteSelected()
{
    if (m_fairy.active) {
        // A drawn plan's picked corner taken out (slice 138).
        const FairyHouseSpec spec = m_fairyPanel->spec();
        if (spec.plan == FairyPlan::Drawn && m_fairy.pickedCorner >= 0 && m_fairy.pickedCorner < int(spec.outline.size())) {
            if (spec.outline.size() <= 3) {
                statusBar()->showMessage(tr("An outline needs at least three corners."), 5000);
                return;
            }
            const auto fewer = outline::withoutCorner(spec.outline, std::size_t(m_fairy.pickedCorner));
            if (outline::problem(fewer, fairy::wallThickness(spec))) {
                statusBar()->showMessage(tr("Without that corner the outline would cross itself."), 5000);
                return;
            }
            m_fairy.pickedCorner = -1;
            m_fairyPanel->setPickedCorner(-1);
            setFairyOutline(fewer, true);
        }
        return;
    }
    if (m_build.active) {
        // A drawn outline's picked corner taken out (slice 137).
        BuildingSpec spec = m_buildingPanel->spec();
        if (spec.shape == BuildingShape::Drawn && m_build.pickedCorner >= 0 && m_build.pickedCorner < int(spec.outline.size())) {
            if (spec.outline.size() <= 3) {
                statusBar()->showMessage(tr("An outline needs at least three corners."), 5000);
                return;
            }
            const BuildingSpec fewer = building::withOutline(spec, outline::withoutCorner(spec.outline, std::size_t(m_build.pickedCorner)));
            if (outline::problem(fewer.outline, spec.material == WallMaterial::Logs ? spec.unitHeight : spec.wallThickness)) {
                statusBar()->showMessage(tr("Without that corner the outline would cross itself."), 5000);
                return;
            }
            m_build.pickedCorner = -1;
            m_buildingPanel->setPickedCorner(-1);
            m_buildingPanel->setSpec(fewer);
            updateBuildingPreview(true);
            m_detailTimer->start();
        }
        return;
    }
    if (m_boundary.active) {
        BoundarySpec spec = m_boundaryPanel->spec();
        if (m_boundary.picked >= 0 && m_boundary.picked < int(spec.points.size())) {
            spec.points.erase(spec.points.begin() + m_boundary.picked);
            if (spec.points.size() < 3)
                spec.closed = false;
            m_boundary.picked = -1;
            m_boundaryPanel->setSpec(spec);
            updateBoundaryPreview(true);
            m_boundaryTimer->start();
        }
        return;
    }
    if (m_terrain.active) {
        // The picked crater, crag or path.
        TerrainSpec spec = m_terrainPanel->spec();
        const int i = m_terrainPanel->selectedFeature();
        if (i >= 0 && i < int(spec.features.size())) {
            spec.features.erase(spec.features.begin() + i);
            m_terrainPanel->setSpec(spec);
            m_terrainPanel->selectFeature(-1);
            updateTerrainPreview(true);
            m_terrainTimer->start();
        }
        return;
    }
    if (m_fairy.active) {
        // The picked door or window.
        FairyHouseSpec spec = m_fairyPanel->spec();
        const int i = m_fairyPanel->selectedOpening();
        if (i >= 0 && i < int(spec.openings.size())) {
            spec.openings.erase(spec.openings.begin() + i);
            m_fairyPanel->setSpec(spec);
            m_fairyPanel->selectOpening(-1);
            updateFairyMarker();
            updateFairyPreview();
            m_fairyTimer->start();
        }
        return;
    }
    if (m_rock.active || m_tree.active)
        return;
    if (m_build.active) {
        // The picked door or window.
        BuildingSpec spec = m_buildingPanel->spec();
        if (const int t = m_buildingPanel->selectedTower(); t >= 0 && t < int(spec.towers.size())) {
            spec.towers.erase(spec.towers.begin() + t);
            m_buildingPanel->setSpec(spec);
            m_buildingPanel->selectTower(-1);
            updateBuildingPreview(true);
            m_detailTimer->start();
            return;
        }
        const int i = m_buildingPanel->selectedOpening();
        if (i >= 0 && i < int(spec.openings.size())) {
            spec.openings.erase(spec.openings.begin() + i);
            m_buildingPanel->setSpec(spec);
            m_buildingPanel->selectOpening(-1);
            updateBuildingPreview(true);
            m_detailTimer->start();
        }
        return;
    }
    if (m_selected == kInvalidId)
        return;
    m_stack.execute(std::make_unique<RemoveBodyCommand>(m_selected));
    m_selected = kInvalidId;
}

void SceneryWindow::closeEvent(QCloseEvent* event)
{
    endBuilding();
    endRock();
    endTerrain();
    endTree();
    endBoundary();
    endFairy();
    if (askToSave())
        event->accept();
    else
        event->ignore();
}

// ---- The rock designer ------------------------------------------------------------------

void SceneryWindow::startRock(ObjectId editing)
{
    if (designing())
        return;
    RockMode mode;
    mode.active = true;
    RockSpec spec;
    m_editTurn = Transform::identity();  // (a new one: not turned)
    if (editing != kInvalidId) {
        const Body* b = m_doc.find(editing);
        if (!b || !b->rock)
            return;
        mode.editing = b->id;
        spec = *b->rock;
        // Where its design's origin is, turned as it is (slice 161).
        const Transform f = m_doc.worldTransform(b->id) * Transform::translation({-spec.offset[0], -spec.offset[1], -spec.offset[2]});
        mode.x = f.m[0][3];
        mode.y = f.m[1][3];
        mode.z = f.m[2][3];
        m_editTurn = f;
        m_editTurn.m[0][3] = m_editTurn.m[1][3] = m_editTurn.m[2][3] = 0.0;
    } else {
        spec = rock::defaults(RockKind::Boulder);
        spec.scale = m_scale.ratio;
        if (!m_doc.empty()) {  // beside what's there
            Bounds all;
            for (ObjectId id : m_doc.topLevelIds()) {
                const Bounds b = m_doc.worldBounds(id);
                all.expand(b.min[0], b.min[1], b.min[2]);
                all.expand(b.max[0], b.max[1], b.max[2]);
            }
            mode.x = all.max[0] + spec.length / spec.scale / 2 + 10.0;
            mode.y = all.center()[1];
        }
    }
    m_rock = mode;
    m_rockPanel->start(spec, editing != kInvalidId);
    m_rockDock->show();
    if (auto* scroll = qobject_cast<QScrollArea*>(m_rockDock->widget()))
        scroll->verticalScrollBar()->setValue(0);
    m_viewport->setFocus();
    statusBar()->showMessage(tr("Rock: set it up on the right; New Shape for another like it. Esc cancels."));
    updateRockPreview();
    if (editing == kInvalidId)
        m_viewport->fitView();
    requestRockDetail();
    refreshCommands();
}

void SceneryWindow::endRock()
{
    if (!m_rock.active)
        return;
    m_rockTimer->stop();
    m_rock = RockMode{};
    m_rockDock->hide();
    statusBar()->clearMessage();
    refreshScene();
}

void SceneryWindow::applyRock()
{
    if (!m_rock.active)
        return;
    const RockSpec spec = m_rockPanel->spec();
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        struct RestoreCursor {
            ~RestoreCursor() { QApplication::restoreOverrideCursor(); }
        } restore;
        if (m_rock.editing != kInvalidId) {
            rock::update(m_stack, m_doc, m_rock.editing, spec);
            m_selected = m_rock.editing;
        } else {
            const QString name = tr(rock::title(spec.kind)).section(QStringLiteral(" ("), 0, 0);  // "Crag"
            m_selected = rock::add(m_stack, m_doc, spec, name.toStdString(), m_rock.x, m_rock.y);
        }
    } catch (const std::exception& e) {
        m_rockPanel->setStatus(tr("It couldn't be made: %1").arg(QString::fromUtf8(e.what())), true);
        return;
    }
    endRock();
    statusBar()->showMessage(tr("Rock made. Double-click it in Objects to change it."), 8000);
}

// The rock as it's set up: coarsely now, in full a moment later.
void SceneryWindow::updateRockPreview()
{
    if (!m_rock.active)
        return;
    const RockSpec spec = m_rockPanel->spec();
    ++m_rock.generation;
    try {
        const Mesh made = rock::make(spec, true);
        m_rock.mesh = std::make_shared<const Mesh>(
            meshkernel::displayMesh(meshkernel::fromTriangles(made.positions, made.indices)));
        m_rockPanel->setStatus({}, false);
    } catch (const std::exception& e) {
        m_rockPanel->setStatus(QString::fromUtf8(e.what()), true);
    }
    refreshScene();
}

void SceneryWindow::requestRockDetail()
{
    if (!m_rock.active)
        return;
    const RockSpec spec = m_rockPanel->spec();
    const int generation = m_rock.generation;
    QPointer<SceneryWindow> self(this);
    if (m_rockDetail.valid())
        m_rockDetail.wait();  // one at a time
    m_rockDetail = std::async(std::launch::async, [self, spec, generation] {
        std::shared_ptr<const Mesh> mesh;
        QString problem;
        try {
            const Mesh made = rock::make(spec);
            mesh = std::make_shared<const Mesh>(
                meshkernel::displayMesh(meshkernel::fromTriangles(made.positions, made.indices)));
        } catch (const std::exception& e) {
            problem = QString::fromUtf8(e.what());
        }
        QMetaObject::invokeMethod(
            qApp,
            [self, generation, mesh, problem] {
                if (!self || !self->m_rock.active || self->m_rock.generation != generation)
                    return;
                if (!problem.isEmpty()) {
                    self->m_rockPanel->setStatus(problem, true);
                    return;
                }
                self->m_rock.mesh = mesh;
                self->refreshScene();
            },
            Qt::QueuedConnection);
    });
}

// ---- The tree designer ------------------------------------------------------------------

void SceneryWindow::startTree(ObjectId editing)
{
    if (designing())
        return;
    TreeMode mode;
    mode.active = true;
    TreeSpec spec;
    m_editTurn = Transform::identity();  // (a new one: not turned)
    if (editing != kInvalidId) {
        const Body* b = m_doc.find(editing);
        if (!b || !b->tree)
            return;
        mode.editing = b->id;
        spec = *b->tree;
        // Where its design's origin is, turned as it is (slice 161).
        const Transform f = m_doc.worldTransform(b->id) * Transform::translation({-spec.offset[0], -spec.offset[1], -spec.offset[2]});
        mode.x = f.m[0][3];
        mode.y = f.m[1][3];
        mode.z = f.m[2][3];
        m_editTurn = f;
        m_editTurn.m[0][3] = m_editTurn.m[1][3] = m_editTurn.m[2][3] = 0.0;
    } else {
        spec = tree::defaults(TreeKind::Broadleaf);
        spec.scale = m_scale.ratio;
        if (!m_doc.empty()) {  // beside what's there
            Bounds all;
            for (ObjectId id : m_doc.topLevelIds()) {
                const Bounds b = m_doc.worldBounds(id);
                all.expand(b.min[0], b.min[1], b.min[2]);
                all.expand(b.max[0], b.max[1], b.max[2]);
            }
            mode.x = all.max[0] + spec.crownWidth / spec.scale / 2 + 10.0;
            mode.y = all.center()[1];
        }
    }
    m_tree = mode;
    m_treePanel->setPrinter(m_viewport->plateHeight(), std::min(m_viewport->plateSize().width(), m_viewport->plateSize().height()));
    m_treePanel->start(spec, editing != kInvalidId);
    m_treeDock->show();
    if (auto* scroll = qobject_cast<QScrollArea*>(m_treeDock->widget()))
        scroll->verticalScrollBar()->setValue(0);
    m_viewport->setFocus();
    statusBar()->showMessage(tr("Tree: set it up on the right; New Shape for another like it. Esc cancels."));
    updateTreePreview();
    if (editing == kInvalidId)
        m_viewport->fitView();
    requestTreeDetail();
    refreshCommands();
}

void SceneryWindow::endTree()
{
    if (!m_tree.active)
        return;
    m_treeTimer->stop();
    m_tree = TreeMode{};
    m_treeDock->hide();
    statusBar()->clearMessage();
    refreshScene();
}

void SceneryWindow::applyTree()
{
    if (!m_tree.active)
        return;
    const TreeSpec spec = m_treePanel->spec();
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        struct RestoreCursor {
            ~RestoreCursor() { QApplication::restoreOverrideCursor(); }
        } restore;
        if (m_tree.editing != kInvalidId) {
            tree::update(m_stack, m_doc, m_tree.editing, spec);
            m_selected = m_tree.editing;
        } else {
            const QString name = tr(tree::title(spec.kind)).section(QStringLiteral(" ("), 0, 0);  // "Conifer"
            m_selected = tree::add(m_stack, m_doc, spec, name.toStdString(), m_tree.x, m_tree.y);
        }
    } catch (const std::exception& e) {
        m_treePanel->setStatus(tr("It couldn't be made: %1").arg(QString::fromUtf8(e.what())), true);
        return;
    }
    endTree();
    statusBar()->showMessage(tr("Tree made. Double-click it in Objects to change it."), 8000);
}

// The tree as it's set up: coarsely now, in full a moment later.
// The tree's preview meshes (slice 175): one, or with its shapes apart its wood, foliage and fruit, so
// the preview shows them in their own colours as they'll be added.
void SceneryWindow::setTreeMeshes(TreeMode& into, const TreeSpec& spec, bool quick)
{
    const auto shown = [](const Mesh& m) -> std::shared_ptr<const Mesh> {
        if (m.indices.empty())
            return {};
        return std::make_shared<const Mesh>(meshkernel::displayMesh(meshkernel::fromTriangles(m.positions, m.indices)));
    };
    if (spec.twoShapes) {
        const tree::Made made = tree::makeParts(spec, quick);
        into.mesh = shown(made.wood);
        into.foliage = shown(made.foliage);
        into.fruit = shown(made.fruit);
    } else {
        into.mesh = shown(tree::make(spec, quick));
        into.foliage.reset();
        into.fruit.reset();
    }
}

void SceneryWindow::updateTreePreview()
{
    if (!m_tree.active)
        return;
    const TreeSpec spec = m_treePanel->spec();
    ++m_tree.generation;
    try {
        setTreeMeshes(m_tree, spec, true);
        m_treePanel->setStatus({}, false);
    } catch (const std::exception& e) {
        m_treePanel->setStatus(QString::fromUtf8(e.what()), true);
    }
    refreshScene();
}

void SceneryWindow::requestTreeDetail()
{
    if (!m_tree.active)
        return;
    const TreeSpec spec = m_treePanel->spec();
    const int generation = m_tree.generation;
    QPointer<SceneryWindow> self(this);
    if (m_treeDetail.valid())
        m_treeDetail.wait();  // one at a time
    m_treeDetail = std::async(std::launch::async, [self, spec, generation] {
        TreeMode made;
        QString problem;
        try {
            setTreeMeshes(made, spec, false);
        } catch (const std::exception& e) {
            problem = QString::fromUtf8(e.what());
        }
        QMetaObject::invokeMethod(
            qApp,
            [self, generation, made, problem] {
                if (!self || !self->m_tree.active || self->m_tree.generation != generation)
                    return;
                if (!problem.isEmpty()) {
                    self->m_treePanel->setStatus(problem, true);
                    return;
                }
                self->m_tree.mesh = made.mesh;
                self->m_tree.foliage = made.foliage;
                self->m_tree.fruit = made.fruit;
                self->refreshScene();
            },
            Qt::QueuedConnection);
    });
}

// ---- The fairy house designer (slice 131) ------------------------------------------------

void SceneryWindow::startFairy(ObjectId editing)
{
    if (designing())
        return;
    FairyMode mode;
    mode.active = true;
    FairyHouseSpec spec;
    m_editTurn = Transform::identity();  // (a new one: not turned)
    if (editing != kInvalidId) {
        const Body* b = m_doc.find(editing);
        if (!b || !b->fairy)
            return;
        mode.editing = b->id;
        spec = *b->fairy;
        // Where its design's origin is, turned as it is (slice 161).
        const Transform f = m_doc.worldTransform(b->id) * Transform::translation({-spec.offset[0], -spec.offset[1], -spec.offset[2]});
        mode.x = f.m[0][3];
        mode.y = f.m[1][3];
        mode.z = f.m[2][3];
        m_editTurn = f;
        m_editTurn.m[0][3] = m_editTurn.m[1][3] = m_editTurn.m[2][3] = 0.0;
    } else {
        FairyHouseSpec from;
        from.scale = m_scale.ratio;
        spec = fairy::defaults(FairyKind::Stump, from);
        if (!m_doc.empty()) {  // beside what's there
            Bounds all;
            for (ObjectId id : m_doc.topLevelIds()) {
                const Bounds b = m_doc.worldBounds(id);
                all.expand(b.min[0], b.min[1], b.min[2]);
                all.expand(b.max[0], b.max[1], b.max[2]);
            }
            mode.x = all.max[0] + std::max(spec.diameter, spec.roofWidth) / spec.scale / 2 + 10.0;
            mode.y = all.center()[1];
        }
    }
    m_fairy = mode;
    m_fairyPanel->start(spec, editing != kInvalidId);
    m_fairyDock->show();
    if (auto* scroll = qobject_cast<QScrollArea*>(m_fairyDock->widget()))
        scroll->verticalScrollBar()->setValue(0);
    m_viewport->setFocus();
    statusBar()->showMessage(tr("Fairy house: set it up on the right; Add Door or Add Window, then click on the house. "
                                "Esc cancels."));
    updateFairyPreview();
    if (editing == kInvalidId)
        m_viewport->fitView();
    requestFairyDetail();
    refreshCommands();
}

void SceneryWindow::endFairy()
{
    if (!m_fairy.active)
        return;
    m_fairyTimer->stop();
    m_fairy = FairyMode{};
    m_fairyDock->hide();
    statusBar()->clearMessage();
    refreshScene();
}

void SceneryWindow::applyFairy()
{
    if (!m_fairy.active)
        return;
    const FairyHouseSpec spec = m_fairyPanel->spec();
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        struct RestoreCursor {
            ~RestoreCursor() { QApplication::restoreOverrideCursor(); }
        } restore;
        if (m_fairy.editing != kInvalidId) {
            fairy::update(m_stack, m_doc, m_fairy.editing, spec);
            m_selected = m_fairy.editing;
        } else {
            const QString name = tr(fairy::title(spec.kind)).section(QStringLiteral(" ("), 0, 0);
            m_selected = fairy::add(m_stack, m_doc, spec, name.toStdString(), m_fairy.x, m_fairy.y);
        }
    } catch (const std::exception& e) {
        m_fairyPanel->setStatus(tr("It couldn't be made: %1").arg(QString::fromUtf8(e.what())), true);
        return;
    }
    endFairy();
    statusBar()->showMessage(tr("Fairy house made. Double-click it in Objects to change it."), 8000);
}

namespace {
std::shared_ptr<const Mesh> shownMesh(const Mesh& m)
{
    if (m.indices.empty())
        return {};
    return std::make_shared<const Mesh>(meshkernel::displayMesh(meshkernel::fromTriangles(m.positions, m.indices)));
}
}  // namespace

void SceneryWindow::updateFairyPreview()
{
    if (!m_fairy.active)
        return;
    const FairyHouseSpec spec = m_fairyPanel->spec();
    ++m_fairy.generation;
    try {
        const fairy::Made made = fairy::make(spec, true);
        m_fairy.raw = std::make_shared<const Mesh>(made.house);
        m_fairy.mesh = shownMesh(made.house);
        Mesh roof, moss, ivy;
        for (const auto& [role, m] : made.pieces)
            (role == "moss" ? moss : role == "ivy" ? ivy : roof) = m;
        m_fairy.roof = shownMesh(roof);
        m_fairy.moss = shownMesh(moss);
        m_fairy.ivy = shownMesh(ivy);
        m_fairyPanel->setStatus({}, false);
    } catch (const std::exception& e) {
        m_fairyPanel->setStatus(QString::fromUtf8(e.what()), true);
    }
    updateFairyPosts();
    updateFairyMarker();
    refreshScene();
}

void SceneryWindow::updateFairyMarker()
{
    m_fairy.marker.reset();
    if (!m_fairy.active)
        return;
    const FairyHouseSpec spec = m_fairyPanel->spec();
    const int i = m_fairyPanel->selectedOpening();
    if (i < 0 || i >= int(spec.openings.size()))
        return;
    try {
        m_fairy.marker = shownMesh(fairy::openingMarker(spec, spec.openings[std::size_t(i)]));
    } catch (const std::exception&) {
    }
}

void SceneryWindow::requestFairyDetail()
{
    if (!m_fairy.active)
        return;
    const FairyHouseSpec spec = m_fairyPanel->spec();
    const int generation = m_fairy.generation;
    QPointer<SceneryWindow> self(this);
    if (m_fairyDetail.valid())
        m_fairyDetail.wait();  // one at a time
    m_fairyDetail = std::async(std::launch::async, [self, spec, generation] {
        std::shared_ptr<const Mesh> house, roof, raw, moss, ivy;
        QString problem;
        try {
            const fairy::Made made = fairy::make(spec);
            raw = std::make_shared<const Mesh>(made.house);
            house = shownMesh(made.house);
            for (const auto& [role, m] : made.pieces)
                (role == "moss" ? moss : role == "ivy" ? ivy : roof) = shownMesh(m);
        } catch (const std::exception& e) {
            problem = QString::fromUtf8(e.what());
        }
        QMetaObject::invokeMethod(
            qApp,
            [self, generation, house, roof, raw, moss, ivy, problem] {
                if (!self || !self->m_fairy.active || self->m_fairy.generation != generation)
                    return;
                if (!problem.isEmpty()) {
                    self->m_fairyPanel->setStatus(problem, true);
                    return;
                }
                self->m_fairy.mesh = house;
                self->m_fairy.roof = roof;
                self->m_fairy.moss = moss;
                self->m_fairy.ivy = ivy;
                self->m_fairy.raw = raw;
                self->refreshScene();
            },
            Qt::QueuedConnection);
    });
}

std::optional<std::array<double, 2>> SceneryWindow::fairyPlateSpot(const QVector3D& origin, const QVector3D& direction) const
{
    if (std::abs(direction.z()) < 1e-9)
        return std::nullopt;
    const double t = (m_fairy.z - origin.z()) / direction.z();
    if (t < 0)
        return std::nullopt;
    const double scale = m_fairyPanel->spec().scale;
    return std::array<double, 2>{(origin.x() + direction.x() * t - m_fairy.x) * scale,
                                 (origin.y() + direction.y() * t - m_fairy.y) * scale};
}

bool SceneryWindow::fairyBent() const
{
    const FairyHouseSpec spec = m_fairyPanel->spec();
    if (m_fairyPanel->drawStyle() == FairyPanel::kCurves)
        return true;
    for (const OutlinePoint& p : spec.outline)
        if (std::abs(p.bulge) > 1e-4)
            return true;
    return false;
}

namespace {
// A drawn plan's handles (model mm): its corners, then (if shown) its walls' middles.
struct FairyHandles {
    std::vector<std::array<double, 2>> corners, bends;
    double r = 1, top = 1;
};
FairyHandles fairyHandles(const FairyHouseSpec& spec, bool bends)
{
    FairyHandles h;
    const double k = 1.0 / spec.scale;
    h.r = std::max(0.8, 0.012 * std::max(spec.diameter, spec.depth) * k);
    h.top = (spec.height + 1.3 * spec.roofHeight) * k + 3 * h.r;
    for (const OutlinePoint& p : spec.outline)
        h.corners.push_back({p.x * k, p.y * k});
    if (bends)
        for (std::size_t i = 0; i < spec.outline.size(); ++i) {
            const auto m = outline::wallMiddle(spec.outline, i);
            h.bends.push_back({m[0] * k, m[1] * k});
        }
    return h;
}
}  // namespace

void SceneryWindow::updateFairyPosts()
{
    m_fairy.posts.reset();
    const FairyHouseSpec spec = m_fairyPanel->spec();
    if (spec.kind != FairyKind::Cottage || spec.plan != FairyPlan::Drawn)
        return;
    const FairyHandles h = fairyHandles(spec, fairyBent());
    try {
        std::vector<std::array<double, 2>> all = h.corners;
        Mesh m = outline::posts(all, h.r, h.top);
        if (!h.bends.empty()) {
            const Mesh b = outline::posts(h.bends, 0.8 * h.r, 0.8 * h.top);
            const auto base = std::uint32_t(m.positions.size() / 3);
            m.positions.insert(m.positions.end(), b.positions.begin(), b.positions.end());
            m.normals.insert(m.normals.end(), b.normals.begin(), b.normals.end());
            for (std::uint32_t i : b.indices)
                m.indices.push_back(base + i);
        }
        m_fairy.posts = std::make_shared<const Mesh>(std::move(m));
    } catch (const std::exception&) {
    }
}

void SceneryWindow::updateFairyDraft()
{
    m_fairy.draftMesh.reset();
    if (!m_fairy.active || !m_fairy.drawing)
        return;
    const FairyHouseSpec spec = m_fairyPanel->spec();
    const double k = 1.0 / spec.scale, w = std::max(0.35, 0.004 * std::max(spec.diameter, spec.depth) * k), h = 0.4;
    std::vector<std::array<double, 2>> line;
    if (m_fairyPanel->drawStyle() == FairyPanel::kFreehand)
        line = m_fairy.freehand;
    else {
        for (const OutlinePoint& p : m_fairy.draft)
            line.push_back({p.x, p.y});
        if (m_fairy.hover && !line.empty())
            line.push_back(*m_fairy.hover);
    }
    std::vector<MeshSolid> bits;
    try {
        for (std::size_t i = 0; i + 1 < line.size(); ++i) {
            const double ax = line[i][0] * k, ay = line[i][1] * k, bx = line[i + 1][0] * k, by = line[i + 1][1] * k;
            const double l = std::hypot(bx - ax, by - ay);
            if (l < 1e-6)
                continue;
            const double nx = -(by - ay) / l * w / 2, ny = (bx - ax) / l * w / 2;
            bits.push_back(meshkernel::extruded({{{ax - nx, ay - ny}, {bx - nx, by - ny}, {bx + nx, by + ny}, {ax + nx, ay + ny}}}, 0, h));
        }
        if (m_fairyPanel->drawStyle() != FairyPanel::kFreehand)
            for (const OutlinePoint& p : m_fairy.draft) {
                const double x = p.x * k, y = p.y * k, r = 1.6 * w;
                bits.push_back(meshkernel::extruded({{{x - r, y - r}, {x + r, y - r}, {x + r, y + r}, {x - r, y + r}}}, 0, 3 * h));
            }
        if (!bits.empty())
            m_fairy.draftMesh = std::make_shared<const Mesh>(meshkernel::displayMesh(meshkernel::together(bits)));
    } catch (const std::exception&) {
    }
}

void SceneryWindow::setFairyOutline(const std::vector<OutlinePoint>& o, bool detail)
{
    m_fairyPanel->setSpec(fairy::withOutline(m_fairyPanel->spec(), o));
    updateFairyPreview();
    if (detail)
        m_fairyTimer->start();
}

void SceneryWindow::finishFairyDrawing(std::vector<OutlinePoint> o)
{
    m_fairy.drawing = false;
    m_fairy.draft.clear();
    m_fairy.freehand.clear();
    m_fairy.hover.reset();
    m_fairyPanel->setDrawing(false);
    updateFairyDraft();
    o = outline::anticlockwise(std::move(o));
    const FairyHouseSpec spec = m_fairyPanel->spec();
    if (const auto bad = outline::problem(o, fairy::wallThickness(fairy::withOutline(spec, o)))) {
        statusBar()->showMessage(QString::fromStdString(*bad) + tr(" Draw it again (Draw Outline)."), 8000);
        refreshScene();
        return;
    }
    setFairyOutline(o, true);
    statusBar()->showMessage(tr("Plan drawn: drag its corners to change it; double-click a wall to put a corner in."), 8000);
}

std::optional<fairy::Spot> SceneryWindow::fairySpot(const QVector3D& origin, const QVector3D& direction) const
{
    if (!m_fairy.raw)
        return std::nullopt;
    return fairy::spotAt(m_fairyPanel->spec(), *m_fairy.raw,
                         {origin.x() - m_fairy.x, origin.y() - m_fairy.y, origin.z() - m_fairy.z},
                         {direction.x(), direction.y(), direction.z()});
}

bool SceneryWindow::fairyClicked(const QVector3D& origin, const QVector3D& direction)
{
    if (!m_fairy.active)
        return false;
    FairyHouseSpec spec = m_fairyPanel->spec();
    if (m_fairy.drawing) {
        // Drawing its plan (slice 138): a corner.
        if (m_fairyPanel->drawStyle() == FairyPanel::kFreehand)
            return true;
        const auto p = fairyPlateSpot(origin, direction);
        if (!p)
            return true;
        const bool free = QGuiApplication::keyboardModifiers() & Qt::ShiftModifier;
        const auto at = outline::snapped(*p, m_fairy.draft, free ? 0.0 : 100.0, !free);
        if (!m_fairy.draft.empty()) {
            const double near = std::max(200.0, 0.03 * std::max(spec.diameter, spec.depth));
            if (m_fairy.draft.size() >= 3 && std::hypot(at[0] - m_fairy.draft.front().x, at[1] - m_fairy.draft.front().y) < near) {
                finishFairyDrawing(m_fairy.draft);
                return true;
            }
            if (std::hypot(at[0] - m_fairy.draft.back().x, at[1] - m_fairy.draft.back().y) < 1.0)
                return true;
        }
        m_fairy.draft.push_back({at[0], at[1], 0.0});
        updateFairyDraft();
        refreshScene();
        return true;
    }
    const auto spot = fairySpot(origin, direction);
    const int placing = m_fairyPanel->placing();
    if (placing == FairyPanel::kNone && spot && spec.kind == FairyKind::Cottage && spec.plan == FairyPlan::Drawn) {
        // A double-click on a wall of a drawn plan: a corner put in there.
        // (Where the click's line meets the plate is near the wall's foot: its nearest wall.)
        const auto p = fairyPlateSpot(origin, direction);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (p && now - m_fairy.lastClick < QApplication::doubleClickInterval() &&
            std::hypot((*p)[0] - m_fairy.lastAt[0], (*p)[1] - m_fairy.lastAt[1]) < 0.05 * std::max(spec.diameter, spec.depth)) {
            m_fairy.lastClick = 0;
            std::array<double, 2> on{};
            const std::size_t wall = outline::nearestWall(spec.outline, *p, &on);
            const auto more = outline::withCorner(spec.outline, wall, on);
            if (outline::problem(more, fairy::wallThickness(spec))) {
                statusBar()->showMessage(tr("A corner can't go there (too near another)."), 5000);
            } else {
                setFairyOutline(more, true);
                m_fairy.pickedCorner = int(wall) + 1;
                m_fairyPanel->setPickedCorner(m_fairy.pickedCorner);
                statusBar()->showMessage(tr("Corner put in: drag its post to move it."), 5000);
            }
            return true;
        }
        m_fairy.lastClick = now;
        if (p)
            m_fairy.lastAt = *p;
    }
    if (placing != FairyPanel::kNone) {
        if (!spot) {
            statusBar()->showMessage(tr("Click on the house itself."), 4000);
            return true;
        }
        spec.openings.push_back(fairy::openingAt(spec, placing == FairyPanel::kDoor, *spot));
        m_fairyPanel->setSpec(spec);
        m_fairyPanel->stopPlacing();
        m_fairyPanel->selectOpening(int(spec.openings.size()) - 1);
        updateFairyPreview();
        m_fairyTimer->start();
        return true;
    }
    // Picking one.
    const auto picked = spot ? fairy::pickedOpening(spec, *spot) : std::nullopt;
    m_fairyPanel->selectOpening(picked ? int(*picked) : -1);
    updateFairyMarker();
    refreshScene();
    return true;
}

bool SceneryWindow::fairyPressed(const QVector3D& origin, const QVector3D& direction)
{
    if (!m_fairy.active)
        return false;
    m_fairy.dragging = -1;
    m_fairy.corner = m_fairy.bend = -1;
    if (m_fairyPanel->placing() != FairyPanel::kNone)
        return true;
    if (m_fairy.drawing) {
        if (m_fairyPanel->drawStyle() == FairyPanel::kFreehand)
            if (const auto p = fairyPlateSpot(origin, direction)) {
                m_fairy.freehand = {*p};
                updateFairyDraft();
                refreshScene();
            }
        return true;
    }
    {
        // A drawn plan's corner post or bend handle (slice 138).
        const FairyHouseSpec spec = m_fairyPanel->spec();
        if (spec.kind == FairyKind::Cottage && spec.plan == FairyPlan::Drawn) {
            const FairyHandles h = fairyHandles(spec, fairyBent());
            const std::array<double, 3> o{origin.x() - m_fairy.x, origin.y() - m_fairy.y, origin.z() - m_fairy.z},
                d{direction.x(), direction.y(), direction.z()};
            // (The nearer of a corner's post and a bend handle along the click's line.)
            double zc = 0, zb = 0, tc = 1e300, tb = 1e300;
            const auto c = outline::pickedPost(h.corners, 2 * h.r, h.top, o, d, &zc, &tc);
            const auto b = outline::pickedPost(h.bends, 2 * h.r, 0.8 * h.top, o, d, &zb, &tb);
            if (c && (!b || tc <= tb)) {
                m_fairy.corner = int(*c);
                m_fairy.handleZ = zc;
                m_fairy.pickedCorner = int(*c);
                m_fairyPanel->setPickedCorner(m_fairy.pickedCorner);
                return true;
            }
            if (b) {
                m_fairy.bend = int(*b);
                m_fairy.handleZ = zb;
                return true;
            }
        }
    }
    const auto spot = fairySpot(origin, direction);
    if (!spot)
        return true;
    const FairyHouseSpec spec = m_fairyPanel->spec();
    if (const auto picked = fairy::pickedOpening(spec, *spot)) {
        const FairyOpening& o = spec.openings[*picked];
        m_fairy.dragging = int(*picked);
        m_fairy.grabAngle = std::remainder(spot->angle - o.angle, 360.0);
        m_fairy.grabUp = spot->up - o.bottom;
        m_fairyPanel->selectOpening(int(*picked));
        updateFairyMarker();
        refreshScene();
    }
    return true;
}

bool SceneryWindow::fairyDragged(const QVector3D& origin, const QVector3D& direction)
{
    if (!m_fairy.active)
        return false;
    if (m_fairy.drawing) {
        if (m_fairyPanel->drawStyle() == FairyPanel::kFreehand && !m_fairy.freehand.empty())
            if (const auto p = fairyPlateSpot(origin, direction)) {
                const FairyHouseSpec spec = m_fairyPanel->spec();
                if (std::hypot((*p)[0] - m_fairy.freehand.back()[0], (*p)[1] - m_fairy.freehand.back()[1]) > 0.5 * spec.scale) {
                    m_fairy.freehand.push_back(*p);
                    updateFairyDraft();
                    refreshScene();
                }
            }
        return true;
    }
    if (m_fairy.corner >= 0 || m_fairy.bend >= 0) {
        if (std::abs(direction.z()) < 1e-9)
            return true;
        const double t = (m_fairy.handleZ + m_fairy.z - origin.z()) / direction.z();
        if (t < 0)
            return true;
        const FairyHouseSpec spec = m_fairyPanel->spec();
        const double x = (origin.x() + direction.x() * t - m_fairy.x) * spec.scale;
        const double y = (origin.y() + direction.y() * t - m_fairy.y) * spec.scale;
        std::vector<OutlinePoint> o = spec.outline;
        if (m_fairy.corner >= 0 && m_fairy.corner < int(o.size())) {
            o[std::size_t(m_fairy.corner)].x = std::round(x / 10.0) * 10.0;
            o[std::size_t(m_fairy.corner)].y = std::round(y / 10.0) * 10.0;
        } else if (m_fairy.bend >= 0 && m_fairy.bend < int(o.size())) {
            o[std::size_t(m_fairy.bend)].bulge = outline::bulgeThrough(o, std::size_t(m_fairy.bend), {x, y});
        }
        if (o == spec.outline || outline::problem(o, fairy::wallThickness(spec)))
            return true;
        setFairyOutline(o, false);
        return true;
    }
    if (m_fairy.dragging < 0)
        return true;
    const auto spot = fairySpot(origin, direction);
    if (!spot)
        return true;
    FairyHouseSpec spec = m_fairyPanel->spec();
    if (m_fairy.dragging >= int(spec.openings.size()))
        return true;
    FairyOpening& o = spec.openings[std::size_t(m_fairy.dragging)];
    o.angle = std::remainder(spot->angle - m_fairy.grabAngle, 360.0);
    o.bottom = std::max(0.0, spot->up - m_fairy.grabUp);
    m_fairyPanel->setSpec(spec);
    m_fairyPanel->selectOpening(m_fairy.dragging);
    updateFairyPreview();
    return true;
}

bool SceneryWindow::fairyReleased()
{
    if (!m_fairy.active)
        return false;
    if (m_fairy.drawing) {
        if (m_fairyPanel->drawStyle() == FairyPanel::kFreehand && m_fairy.freehand.size() > 2) {
            double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
            for (const auto& p : m_fairy.freehand)
                x0 = std::min(x0, p[0]), y0 = std::min(y0, p[1]), x1 = std::max(x1, p[0]), y1 = std::max(y1, p[1]);
            const double tol = std::max(60.0, 0.025 * std::max(x1 - x0, y1 - y0));
            std::vector<OutlinePoint> o = outline::simplified(m_fairy.freehand, tol);
            for (OutlinePoint& p : o)
                p.x = std::round(p.x / 10.0) * 10.0, p.y = std::round(p.y / 10.0) * 10.0;
            finishFairyDrawing(o);
        }
        return true;
    }
    if (m_fairy.dragging >= 0 || m_fairy.corner >= 0 || m_fairy.bend >= 0) {
        m_fairy.dragging = m_fairy.corner = m_fairy.bend = -1;
        m_fairyTimer->start();
    }
    return true;
}

// ---- The terrain designer ---------------------------------------------------------------

void SceneryWindow::startTerrain(ObjectId editing, bool base, bool tech)
{
    if (designing())
        return;
    TerrainMode mode;
    mode.active = true;
    TerrainSpec spec;
    m_editTurn = Transform::identity();  // (a new one: not turned)
    if (editing != kInvalidId) {
        const Body* b = m_doc.find(editing);
        if (!b || !b->terrain)
            return;
        mode.editing = b->id;
        spec = *b->terrain;
        // Where its design's origin is, turned as it is (slice 161).
        const Transform f = m_doc.worldTransform(b->id) * Transform::translation({-spec.offset[0], -spec.offset[1], -spec.offset[2]});
        mode.x = f.m[0][3];
        mode.y = f.m[1][3];
        mode.z = f.m[2][3];
        m_editTurn = f;
        m_editTurn.m[0][3] = m_editTurn.m[1][3] = m_editTurn.m[2][3] = 0.0;
    } else if (tech) {
        // A tech tile (slice 148): 6 inches square, deck-plated, flat.
        spec = terrain::techTile(m_scale.ratio);
        mode.tech = true;
        if (!m_doc.empty()) {
            Bounds all;
            for (ObjectId id : m_doc.topLevelIds()) {
                const Bounds b = m_doc.worldBounds(id);
                all.expand(b.min[0], b.min[1], b.min[2]);
                all.expand(b.max[0], b.max[1], b.max[2]);
            }
            mode.x = all.max[0] + spec.width / spec.scale / 2 + 20.0;
            mode.y = all.center()[1];
        }
    } else if (base) {
        // A figure's base (slice 145): a 32 mm round one, grassed, to start.
        spec = terrain::baseFor(m_scale.ratio, TerrainBase::Round, 32, 32);
        mode.base = true;
        if (!m_doc.empty()) {
            Bounds all;
            for (ObjectId id : m_doc.topLevelIds()) {
                const Bounds b = m_doc.worldBounds(id);
                all.expand(b.min[0], b.min[1], b.min[2]);
                all.expand(b.max[0], b.max[1], b.max[2]);
            }
            mode.x = all.max[0] + 30.0;
            mode.y = all.center()[1];
        }
    } else {
        spec = terrain::defaults();
        spec.scale = m_scale.ratio;
        // Most of the printer's plate, whatever the scale.
        const QSizeF plate = m_viewport->plateSize();
        spec.width = std::max(100.0, std::floor(plate.width() * 0.8 * spec.scale / 100.0) * 100.0);
        spec.depth = std::max(100.0, std::floor(std::min(plate.height() * 0.8, plate.width() * 0.6) * spec.scale / 100.0) * 100.0);
        spec.hillSize = std::round(spec.width * 0.7 / 100.0) * 100.0;
        spec.hillHeight = std::round(spec.depth * 0.18 / 100.0) * 100.0;
        if (!m_doc.empty()) {  // beside what's there
            Bounds all;
            for (ObjectId id : m_doc.topLevelIds()) {
                const Bounds b = m_doc.worldBounds(id);
                all.expand(b.min[0], b.min[1], b.min[2]);
                all.expand(b.max[0], b.max[1], b.max[2]);
            }
            mode.x = all.max[0] + spec.width / spec.scale / 2 + 10.0;
            mode.y = all.center()[1];
        }
    }
    m_terrain = mode;
    m_terrainPanel->start(spec, editing != kInvalidId, base, tech);
    m_terrainDock->show();
    if (auto* scroll = qobject_cast<QScrollArea*>(m_terrainDock->widget()))
        scroll->verticalScrollBar()->setValue(0);
    m_viewport->setFocus();
    statusBar()->showMessage(tr("Terrain: set it up on the right; Add Crater, Add Crag or Add Path, then click on the "
                                "ground, or Scatter. Esc cancels."));
    updateTerrainPreview(true);
    if (editing == kInvalidId)
        m_viewport->fitView();
    requestTerrainDetail();
    refreshCommands();
}

void SceneryWindow::endTerrain()
{
    if (!m_terrain.active)
        return;
    m_terrainTimer->stop();
    m_terrain = TerrainMode{};
    m_terrainDock->hide();
    statusBar()->clearMessage();
    refreshScene();
}

void SceneryWindow::applyTerrain()
{
    if (!m_terrain.active)
        return;
    const TerrainSpec spec = m_terrainPanel->spec();
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        struct RestoreCursor {
            ~RestoreCursor() { QApplication::restoreOverrideCursor(); }
        } restore;
        if (m_terrain.editing != kInvalidId) {
            terrain::update(m_stack, m_doc, m_terrain.editing, spec);
            m_selected = m_terrain.editing;
        } else {
            m_selected = terrain::add(m_stack, m_doc, spec, (m_terrain.base ? tr("Base") : m_terrain.tech ? tr("Tech Tile") : tr("Terrain")).toStdString(), m_terrain.x, m_terrain.y);
        }
    } catch (const std::exception& e) {
        m_terrainPanel->setStatus(tr("It couldn't be made: %1").arg(QString::fromUtf8(e.what())), true);
        return;
    }
    endTerrain();
    statusBar()->showMessage(tr("Terrain made. Double-click it in Objects to change it."), 8000);
}

// The terrain as it's set up: coarsely now (and the picked one's marker), in full a moment later.
void SceneryWindow::updateTerrainPreview(bool quick)
{
    if (!m_terrain.active)
        return;
    const TerrainSpec spec = m_terrainPanel->spec();
    try {
        if (quick) {
            ++m_terrain.generation;
            const Mesh made = terrain::make(spec, true);
            m_terrain.mesh = std::make_shared<const Mesh>(
                meshkernel::displayMesh(meshkernel::fromTriangles(made.positions, made.indices)));
        }
        const int picked = m_terrainPanel->selectedFeature();
        if (picked >= 0 && picked < int(spec.features.size())) {
            const Mesh m = terrain::marker(spec, spec.features[std::size_t(picked)]);
            m_terrain.marker =
                std::make_shared<const Mesh>(meshkernel::displayMesh(meshkernel::fromTriangles(m.positions, m.indices)));
        } else {
            m_terrain.marker = nullptr;
        }
        m_terrainPanel->setStatus({}, false);
    } catch (const std::exception& e) {
        m_terrainPanel->setStatus(QString::fromUtf8(e.what()), true);
    }
    refreshScene();
}

void SceneryWindow::requestTerrainDetail()
{
    if (!m_terrain.active)
        return;
    const TerrainSpec spec = m_terrainPanel->spec();
    const int generation = m_terrain.generation;
    QPointer<SceneryWindow> self(this);
    if (m_terrainDetail.valid())
        m_terrainDetail.wait();  // one at a time
    m_terrainDetail = std::async(std::launch::async, [self, spec, generation] {
        std::shared_ptr<const Mesh> mesh;
        QString problem;
        try {
            const Mesh made = terrain::make(spec);
            mesh = std::make_shared<const Mesh>(
                meshkernel::displayMesh(meshkernel::fromTriangles(made.positions, made.indices)));
        } catch (const std::exception& e) {
            problem = QString::fromUtf8(e.what());
        }
        QMetaObject::invokeMethod(
            qApp,
            [self, generation, mesh, problem] {
                if (!self || !self->m_terrain.active || self->m_terrain.generation != generation)
                    return;
                if (!problem.isEmpty()) {
                    self->m_terrainPanel->setStatus(problem, true);
                    return;
                }
                self->m_terrain.mesh = mesh;
                self->refreshScene();
            },
            Qt::QueuedConnection);
    });
}

std::optional<std::array<double, 2>> SceneryWindow::terrainSpot(const QVector3D& origin,
                                                                const QVector3D& direction) const
{
    return terrain::hitAt(m_terrainPanel->spec(),
                          {origin.x() - m_terrain.x, origin.y() - m_terrain.y, origin.z() - m_terrain.z},
                          {direction.x(), direction.y(), direction.z()});
}

void SceneryWindow::terrainClicked(const QVector3D& origin, const QVector3D& direction)
{
    const auto spot = terrainSpot(origin, direction);
    TerrainSpec spec = m_terrainPanel->spec();
    if (m_terrain.placing >= 0) {
        if (!spot) {
            statusBar()->showMessage(tr("Click on the ground."), 4000);
            return;
        }
        const auto kind = TerrainFeatureKind(m_terrain.placing);
        if (isLine(kind) && !m_terrain.pathStart) {
            m_terrain.pathStart = spot;
            statusBar()->showMessage(tr("Now click where it ends."));
            return;
        }
        TerrainFeature f = isLine(kind)
                               ? terrain::feature(spec, kind, (*m_terrain.pathStart)[0], (*m_terrain.pathStart)[1],
                                                  (*spot)[0], (*spot)[1])
                               : terrain::feature(spec, kind, (*spot)[0], (*spot)[1]);
        spec.features.push_back(f);
        m_terrain.placing = -1;
        m_terrain.pathStart.reset();
        m_terrainPanel->setPlacing(-1);
        m_terrainPanel->setSpec(spec);
        m_terrainPanel->selectFeature(int(spec.features.size()) - 1);
        statusBar()->clearMessage();
        updateTerrainPreview(true);
        m_terrainTimer->start();
        return;
    }
    const auto picked = spot ? terrain::pickedFeature(spec, (*spot)[0], (*spot)[1]) : std::nullopt;
    m_terrainPanel->selectFeature(picked ? int(*picked) : -1);
    updateTerrainPreview(false);
}

void SceneryWindow::terrainPressed(const QVector3D& origin, const QVector3D& direction)
{
    if (m_terrain.placing >= 0)
        return;
    const auto spot = terrainSpot(origin, direction);
    if (!spot)
        return;
    const TerrainSpec spec = m_terrainPanel->spec();
    const auto picked = terrain::pickedFeature(spec, (*spot)[0], (*spot)[1]);
    if (!picked)
        return;
    const TerrainFeature& f = spec.features[*picked];
    m_terrain.dragging = int(*picked);
    m_terrain.dragEnd = 0;
    m_terrain.grabX = (*spot)[0] - f.x;
    m_terrain.grabY = (*spot)[1] - f.y;
    if (isLine(f.kind)) {
        const double toStart = std::hypot((*spot)[0] - f.x, (*spot)[1] - f.y);
        const double toEnd = std::hypot((*spot)[0] - f.x2, (*spot)[1] - f.y2);
        const double length = std::hypot(f.x2 - f.x, f.y2 - f.y);
        const double near = std::min(f.size * 1.5, length / 4);
        if (toStart < near && toStart <= toEnd)
            m_terrain.dragEnd = 1;
        else if (toEnd < near)
            m_terrain.dragEnd = 2;
        if (m_terrain.dragEnd == 2) {
            m_terrain.grabX = (*spot)[0] - f.x2;
            m_terrain.grabY = (*spot)[1] - f.y2;
        }
    }
    m_terrainPanel->selectFeature(int(*picked));
    updateTerrainPreview(false);
}

void SceneryWindow::terrainDragged(const QVector3D& origin, const QVector3D& direction)
{
    if (m_terrain.dragging < 0)
        return;
    TerrainSpec spec = m_terrainPanel->spec();
    if (m_terrain.dragging >= int(spec.features.size()))
        return;
    const auto spot = terrainSpot(origin, direction);
    if (!spot)
        return;
    TerrainFeature& f = spec.features[std::size_t(m_terrain.dragging)];
    const double nx = (*spot)[0] - m_terrain.grabX, ny = (*spot)[1] - m_terrain.grabY;
    if (m_terrain.dragEnd == 2) {
        f.x2 = nx, f.y2 = ny;
    } else if (m_terrain.dragEnd == 1) {
        f.x = nx, f.y = ny;
    } else {
        f.x2 += nx - f.x, f.y2 += ny - f.y;
        f.x = nx, f.y = ny;
    }
    f.scattered = false;  // moved by hand: it stays
    m_terrainPanel->setSpec(spec);
    m_terrainPanel->selectFeature(m_terrain.dragging);
    updateTerrainPreview(true);
}

// ---- The wall and fence designer ---------------------------------------------------------

void SceneryWindow::startBoundary(ObjectId editing)
{
    if (designing())
        return;
    BoundaryMode mode;
    mode.active = true;
    BoundarySpec spec;
    m_editTurn = Transform::identity();  // (a new one: not turned)
    if (editing != kInvalidId) {
        const Body* b = m_doc.find(editing);
        if (!b || !b->boundary)
            return;
        mode.editing = b->id;
        spec = *b->boundary;
        // Where its design's origin is, turned as it is (slice 161).
        const Transform f = m_doc.worldTransform(b->id) * Transform::translation({-spec.offset[0], -spec.offset[1], -spec.offset[2]});
        mode.x = f.m[0][3];
        mode.y = f.m[1][3];
        mode.z = f.m[2][3];
        m_editTurn = f;
        m_editTurn.m[0][3] = m_editTurn.m[1][3] = m_editTurn.m[2][3] = 0.0;
    } else {
        spec = boundary::defaults(BoundaryKind::Wall);
        spec.scale = m_scale.ratio;
        // Its points are where you click: its origin the plate's middle.
    }
    m_boundary = mode;
    m_boundaryPanel->start(spec, editing != kInvalidId);
    m_boundaryDock->show();
    if (auto* scroll = qobject_cast<QScrollArea*>(m_boundaryDock->widget()))
        scroll->verticalScrollBar()->setValue(0);
    m_viewport->setFocus();
    statusBar()->showMessage(editing != kInvalidId
                                 ? tr("Wall or fence: drag a point's post to move it; Adding Points to add more. Esc cancels.")
                                 : tr("Wall or fence: click on the plate where it starts, then at each corner. Esc stops adding."));
    updateBoundaryPreview(true);
    requestBoundaryDetail();
    refreshCommands();
}

void SceneryWindow::endBoundary()
{
    if (!m_boundary.active)
        return;
    m_boundaryTimer->stop();
    m_boundary = BoundaryMode{};
    m_boundaryDock->hide();
    statusBar()->clearMessage();
    refreshScene();
}

void SceneryWindow::applyBoundary()
{
    if (!m_boundary.active)
        return;
    const BoundarySpec spec = m_boundaryPanel->spec();
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        struct RestoreCursor {
            ~RestoreCursor() { QApplication::restoreOverrideCursor(); }
        } restore;
        if (m_boundary.editing != kInvalidId) {
            boundary::update(m_stack, m_doc, m_boundary.editing, spec);
            m_selected = m_boundary.editing;
        } else {
            m_selected = boundary::add(m_stack, m_doc, spec, tr(boundary::title(spec.kind)).toStdString(), m_boundary.x,
                                       m_boundary.y);
        }
    } catch (const std::exception& e) {
        m_boundaryPanel->setStatus(tr("It couldn't be made: %1").arg(QString::fromUtf8(e.what())), true);
        return;
    }
    endBoundary();
    statusBar()->showMessage(tr("Made. Double-click it in Objects to change it."), 8000);
}

// What's drawn: its posts at once; the wall or fence quickly (if it has two points), in full
// a moment later.
void SceneryWindow::updateBoundaryPreview(bool quick)
{
    if (!m_boundary.active)
        return;
    const BoundarySpec spec = m_boundaryPanel->spec();
    const Mesh posts = boundary::pointMarkers(spec, m_boundary.picked);
    m_boundary.posts = posts.indices.empty() ? nullptr
                                             : std::make_shared<const Mesh>(meshkernel::displayMesh(
                                                   meshkernel::fromTriangles(posts.positions, posts.indices)));
    if (quick) {
        ++m_boundary.generation;
        m_boundary.mesh = nullptr;
        m_boundary.pieces = nullptr;
        if (spec.points.size() >= 2) {
            try {
                std::vector<std::string> notes;
                std::vector<std::pair<std::string, Mesh>> pieces;
                const Mesh made = boundary::make(spec, true, &notes, &pieces);
                m_boundary.mesh = std::make_shared<const Mesh>(
                    meshkernel::displayMesh(meshkernel::fromTriangles(made.positions, made.indices)));
                m_boundary.pieces = joined(pieces);
                m_boundaryPanel->setStatus({}, false);
            } catch (const std::exception& e) {
                m_boundaryPanel->setStatus(QString::fromUtf8(e.what()), true);
            }
        } else {
            m_boundaryPanel->setStatus({}, false);
        }
    }
    refreshScene();
}

void SceneryWindow::requestBoundaryDetail()
{
    if (!m_boundary.active)
        return;
    const BoundarySpec spec = m_boundaryPanel->spec();
    if (spec.points.size() < 2)
        return;
    const int generation = m_boundary.generation;
    QPointer<SceneryWindow> self(this);
    if (m_boundaryDetail.valid())
        m_boundaryDetail.wait();  // one at a time
    m_boundaryDetail = std::async(std::launch::async, [self, spec, generation] {
        std::shared_ptr<const Mesh> mesh, pieceMesh;
        QString problem;
        QStringList notes;
        try {
            std::vector<std::string> said;
            std::vector<std::pair<std::string, Mesh>> pieces;
            const Mesh made = boundary::make(spec, false, &said, &pieces);
            pieceMesh = joined(pieces);
            for (const auto& n : said)
                notes << QString::fromStdString(n);
            mesh = std::make_shared<const Mesh>(
                meshkernel::displayMesh(meshkernel::fromTriangles(made.positions, made.indices)));
        } catch (const std::exception& e) {
            problem = QString::fromUtf8(e.what());
        }
        QMetaObject::invokeMethod(
            qApp,
            [self, generation, mesh, pieceMesh, problem, notes] {
                if (!self || !self->m_boundary.active || self->m_boundary.generation != generation)
                    return;
                if (!problem.isEmpty()) {
                    self->m_boundaryPanel->setStatus(problem, true);
                    return;
                }
                self->m_boundaryPanel->setNotes(notes);
                self->m_boundary.mesh = mesh;
                self->m_boundary.pieces = pieceMesh;
                self->refreshScene();
            },
            Qt::QueuedConnection);
    });
}

bool SceneryWindow::boundaryClicked(const QVector3D& origin, const QVector3D& direction)
{
    if (!m_boundary.active)
        return false;
    BoundarySpec spec = m_boundaryPanel->spec();
    const std::array<double, 3> o{origin.x() - m_boundary.x, origin.y() - m_boundary.y, origin.z() - m_boundary.z},
        d{direction.x(), direction.y(), direction.z()};
    if (m_boundaryPanel->adding()) {
        const auto spot = boundary::onPlate(spec, o, d);
        if (!spot)
            return true;
        // Not on top of the last point (a double-click).
        if (!spec.points.empty() &&
            std::hypot((*spot)[0] - spec.points.back()[0], (*spot)[1] - spec.points.back()[1]) < 100.0)
            return true;
        spec.points.push_back({std::round((*spot)[0] / 10.0) * 10.0, std::round((*spot)[1] / 10.0) * 10.0});
        m_boundary.picked = int(spec.points.size()) - 1;
        m_boundaryPanel->setSpec(spec);
        updateBoundaryPreview(true);
        m_boundaryTimer->start();
        return true;
    }
    if (m_boundaryPanel->placingGate()) {
        // A gateway where the wall's clicked (slice 126).
        const auto g = boundary::gateAt(spec, o, d);
        if (!g) {
            statusBar()->showMessage(tr("That's not on it: click on the wall, fence or hedge itself."), 4000);
            return true;
        }
        spec.gates.push_back(*g);
        m_boundaryPanel->setPlacingGate(false);
        statusBar()->showMessage(g->style == GateStyle::Gateway ? tr("Gateway put in: change it on the right. Click it again to pick it.")
                                 : g->style == GateStyle::Gate ? tr("Gate put in: change it on the right. Click it again to pick it.")
                                                               : tr("Gap put in: change it on the right. Click it again to pick it."),
                                 6000);
        m_boundaryPanel->setSpec(spec);
        m_boundaryPanel->selectGate(int(spec.gates.size()) - 1);
        updateBoundaryPreview(true);
        m_boundaryTimer->start();
        return true;
    }
    const auto p = boundary::pickedPoint(spec, o, d);
    m_boundary.picked = p ? int(*p) : -1;
    if (!p)
        if (const auto g = boundary::pickedGate(spec, o, d))
            m_boundaryPanel->selectGate(int(*g));
    updateBoundaryPreview(false);
    return true;
}

bool SceneryWindow::boundaryPressed(const QVector3D& origin, const QVector3D& direction)
{
    if (!m_boundary.active)
        return false;
    if (m_boundaryPanel->adding() || m_boundaryPanel->placingGate())
        return true;
    const BoundarySpec spec = m_boundaryPanel->spec();
    if (const auto p = boundary::pickedPoint(
            spec, {origin.x() - m_boundary.x, origin.y() - m_boundary.y, origin.z() - m_boundary.z},
            {direction.x(), direction.y(), direction.z()})) {
        m_boundary.dragging = int(*p);
        m_boundary.picked = int(*p);
    }
    return true;
}

bool SceneryWindow::boundaryDragged(const QVector3D& origin, const QVector3D& direction)
{
    if (!m_boundary.active)
        return false;
    if (m_boundary.dragging < 0)
        return true;
    BoundarySpec spec = m_boundaryPanel->spec();
    if (m_boundary.dragging >= int(spec.points.size()))
        return true;
    const auto spot = boundary::onPlate(
        spec, {origin.x() - m_boundary.x, origin.y() - m_boundary.y, origin.z() - m_boundary.z},
        {direction.x(), direction.y(), direction.z()});
    if (!spot)
        return true;
    spec.points[std::size_t(m_boundary.dragging)] = {std::round((*spot)[0] / 10.0) * 10.0,
                                                     std::round((*spot)[1] / 10.0) * 10.0};
    m_boundaryPanel->setSpec(spec);
    updateBoundaryPreview(true);
    return true;
}

// ---- Split to Fit (slice 141) ----------------------------------------------------------

std::array<double, 3> SceneryWindow::printerVolume() const
{
    return {double(m_viewport->plateSize().width()), double(m_viewport->plateSize().height()),
            double(m_viewport->plateHeight())};
}

// The pegs: as set in Forge3D's Split (the two share them, as they share the plate).
KeyOptions SceneryWindow::keyOptions() const
{
    const QSettings s = forgePreferences();
    KeyOptions o;
    o.keys = s.value(QStringLiteral("split/keys"), true).toBool();
    o.loosePins = s.value(QStringLiteral("split/pins"), false).toBool();
    o.diameter = s.value(QStringLiteral("split/diameter"), 5.0).toDouble();
    o.length = s.value(QStringLiteral("split/length"), 6.0).toDouble();
    o.taper = s.value(QStringLiteral("split/taper"), 2.0).toDouble();
    o.clearance = s.value(QStringLiteral("split/clearance"), 0.2).toDouble();
    return o;
}

// Kit Layout (slice 174): Forge3D's, here: the picked shape or everything, each with its pieces
// (a roof, a tree's foliage and fruit) going with it, laid out on a sprue as one undo step.
void SceneryWindow::kitLayout()
{
    if (designing())
        return;
    const std::vector<ObjectId> top = m_doc.topLevelIds();
    // Whose piece a shape is (its owner, if that's on the plate too).
    const auto ownerOf = [this](ObjectId id) {
        ObjectId at = id;
        for (const Body* b = m_doc.find(at); b && b->roofOf != kInvalidId && m_doc.isTopLevel(b->roofOf); b = m_doc.find(at))
            at = b->roofOf;
        return at;
    };
    std::vector<ObjectId> owners;
    kit::Settings with;
    for (ObjectId id : top) {
        const ObjectId o = ownerOf(id);
        if (o == id)
            owners.push_back(id);
        else
            with.with[o].push_back(id);
    }
    if (owners.empty()) {
        statusBar()->showMessage(tr("Kit Layout: there's nothing on the plate."), 5000);
        return;
    }
    std::vector<ObjectId> picked;
    if (m_selected != kInvalidId && m_doc.find(m_selected))
        picked.push_back(ownerOf(m_selected));
    app::KitDialog dialog(int(picked.size()), int(owners.size()), this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    kit::Settings s = dialog.settings();
    s.with = with.with;
    const std::vector<ObjectId>& ids = dialog.selectedOnly() ? picked : owners;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    try {
        const ObjectId made = kit::make(m_stack, m_doc, ids, s);
        QApplication::restoreOverrideCursor();
        m_selected = made;
        refreshScene();
        refreshCommands();
        QTimer::singleShot(50, this, [this] { m_viewport->fitView(); });
        statusBar()->showMessage(tr("Made a kit of %1 parts. Undo takes it apart again.").arg(ids.size()), 8000);
    } catch (const std::exception& e) {
        QApplication::restoreOverrideCursor();
        QMessageBox::warning(this, tr("Kit Layout"), tr("The kit couldn't be made:\n%1").arg(QString::fromUtf8(e.what())));
        refreshScene();
    }
}

// Wall Panels (slice 143): the picked building's walls taken apart into flat panels, laid out
// on the plates with its roof and other pieces, as one undo step.
void SceneryWindow::wallPanels()
{
    if (designing())
        return;
    ObjectId target = m_selected;
    for (const Body* b = m_doc.find(target); b && !b->building && b->roofOf != kInvalidId; b = m_doc.find(target))
        target = b->roofOf;
    const Body* body = m_doc.find(target);
    if (!body || !body->building || !m_doc.isTopLevel(target)) {
        statusBar()->showMessage(tr("Pick a building in Objects first, then Wall Panels."), 8000);
        return;
    }
    const QString name = QString::fromStdString(body->name);
    if (const std::string why = building::panelProblem(*body->building); !why.empty()) {
        QMessageBox::information(this, tr("Wall Panels"), tr("'%1' can't be taken apart into panels: %2").arg(name, QString::fromStdString(why)));
        return;
    }
    const std::vector<ObjectId> own = ownPieces(target);
    building::PanelsMade made;
    LayoutResult laid;
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        struct RestoreCursor {
            ~RestoreCursor() { QApplication::restoreOverrideCursor(); }
        } restore;
        m_stack.beginMacro("Take " + body->name + " apart into wall panels");
        try {
            made = building::layFlat(m_stack, m_doc, target);
            std::vector<ObjectId> all = made.panels;
            if (made.rest != kInvalidId)
                all.push_back(made.rest);
            all.insert(all.end(), own.begin(), own.end());
            LayoutOptions options;
            options.plate = printerVolume();
            laid = layOut(m_stack, m_doc, all, options);
        } catch (...) {
            m_stack.abortMacro();
            throw;
        }
        m_stack.endMacro();
    } catch (const std::exception& e) {
        QMessageBox::warning(this, tr("Wall Panels"), tr("Wall Panels did not work:\n%1").arg(QString::fromUtf8(e.what())));
        return;
    }
    m_selected = made.panels.empty() ? kInvalidId : made.panels.front();
    refreshScene();
    refreshCommands();
    QTimer::singleShot(50, this, [this] { m_viewport->fitView(); });
    QString message = tr("%1 wall panels, laid out on %2 plate(s) with the rest: each lies on its inside face, mitred at "
                         "its ends to glue square at the corners. Undo puts the building back.")
                          .arg(made.panels.size())
                          .arg(std::max(1, laid.plates));
    if (!laid.tooBig.empty())
        message += tr(" %n piece(s) too big for the plate were left where they were: Split to Fit them.", nullptr,
                      int(laid.tooBig.size()));
    statusBar()->showMessage(message, 30000);
}

// The shapes that go with `id` (its roof, a lid, moss, ivy...: made as their own shapes,
// naming it, or naming one of them), top-level ones only.
std::vector<ObjectId> SceneryWindow::ownPieces(ObjectId id) const
{
    std::vector<ObjectId> out{id};
    for (std::size_t i = 0; i < out.size(); ++i)
        for (ObjectId other : m_doc.topLevelIds())
            if (const Body* b = m_doc.find(other); b && b->roofOf == out[i] &&
                                                   std::find(out.begin(), out.end(), other) == out.end())
                out.push_back(other);
    out.erase(out.begin());
    return out;
}

void SceneryWindow::splitToFit()
{
    if (designing())
        return;
    ObjectId target = m_selected;
    // Its roof (or moss...) picked: the house, which takes its own pieces with it.
    for (const Body* b = m_doc.find(target); b && b->roofOf != kInvalidId && m_doc.isTopLevel(b->roofOf);
         b = m_doc.find(target))
        target = b->roofOf;
    const Body* body = m_doc.find(target);
    if (!body || !m_doc.isTopLevel(target)) {
        statusBar()->showMessage(tr("Pick a shape in Objects first, then Split to Fit."), 8000);
        return;
    }
    const QString name = QString::fromStdString(body->name);
    const auto volume = printerVolume();
    const QString printer = tr("%1 × %2 × %3 mm").arg(volume[0]).arg(volume[1]).arg(volume[2]);
    SmartPlan smart;
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        struct RestoreCursor {
            ~RestoreCursor() { QApplication::restoreOverrideCursor(); }
        } restore;
        smart = planSmartSplit(m_doc, target, volume, keyOptions());
    } catch (const std::exception& e) {
        QMessageBox::warning(this, tr("Split to Fit"), QString::fromUtf8(e.what()));
        return;
    }
    if (smart.pieces <= 1) {
        QMessageBox::information(this, tr("Split to Fit"),
                                 tr("'%1' already fits your printer (%2): there's nothing to split.\n\n"
                                    "(The printer's size is the one set in Forge3D: Edit > Build Plate Size.)")
                                     .arg(name, printer));
        return;
    }
    m_move.reset();
    m_fit = FitMode{};
    m_fit.active = true;
    m_fit.target = target;
    const bool angled = preferences().value(QStringLiteral("fit/angled"), false).toBool();
    m_fitPanel->start(tr("Split '%1' to fit the printer").arg(name), QString(), angled,
                      preferences().value(QStringLiteral("fit/layOut"), true).toBool());
    m_fitDock->show();
    planFit(angled);
    if (!m_fit.active)
        return;  // couldn't plan
    statusBar()->showMessage(tr("Split to Fit: these are the cuts it would make. Drag a plane (or use the panel) to "
                                "move a cut, then click Split. Esc cancels."));
    refreshCommands();
}

void SceneryWindow::planFit(bool angled)
{
    if (!m_fit.active)
        return;
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        struct RestoreCursor {
            ~RestoreCursor() { QApplication::restoreOverrideCursor(); }
        } restore;
        m_fit.box = m_doc.worldBounds(m_fit.target);
        m_fit.plan = planFitCuts(m_doc, m_fit.target, printerVolume(), keyOptions(), angled,
                                 sceneryFitHints(m_doc, m_fit.target));
    } catch (const std::exception& e) {
        const QString why = QString::fromUtf8(e.what());
        endFit();
        QTimer::singleShot(0, this, [this, why] { QMessageBox::warning(this, tr("Split to Fit"), why); });
        return;
    }
    m_fit.selected = m_fit.plan.cuts.empty() ? -1 : 0;
    m_fitPanel->setCuts(m_fit.plan.cuts, m_fit.selected);
    updateFit();
}

void SceneryWindow::updateFit()
{
    if (!m_fit.active)
        return;
    const auto volume = printerVolume();
    const KeyOptions keys = keyOptions();
    const auto size = m_fit.box.size();
    QString summary = tr("%1 × %2 × %3 mm; your printer takes %4 × %5 × %6 mm. ")
                          .arg(std::round(size[0] * 10) / 10)
                          .arg(std::round(size[1] * 10) / 10)
                          .arg(std::round(size[2] * 10) / 10)
                          .arg(volume[0])
                          .arg(volume[1])
                          .arg(volume[2]);
    summary += tr("%n cut(s), making about %1 pieces.", nullptr, int(m_fit.plan.cuts.size())).arg(m_fit.plan.pieces);
    if (m_fit.plan.turned)
        summary += tr(" The pieces are meant to lie turned a quarter on the plate.");
    if (const Body* t = m_doc.find(m_fit.target); t && t->terrain)
        summary += tr(" Terrain is cut evenly, into tiles the same size.");
    else if (t && (t->building || t->fairy || t->boundary))
        summary += tr(" The cuts keep clear of its doors, windows and gateways where they can.");
    if (!ownPieces(m_fit.target).empty())
        summary += tr(" Its own pieces (its roof...) are cut along the same lines.");
    if (!keys.keys)
        summary += tr(" The cuts won't be keyed (alignment pegs are off in Forge3D's Split).");
    m_fitPanel->setSummary(summary);
    QStringList problems;
    try {
        for (const std::string& p : fitProblems(m_doc, m_fit.target, m_fit.plan, volume, keys))
            problems << QString::fromStdString(p);
        for (const std::string& p : ownProblems(m_doc, ownPieces(m_fit.target), m_fit.plan, volume, keys))
            problems << QString::fromStdString(p);
    } catch (const std::exception& e) {
        problems << QString::fromUtf8(e.what());
    }
    m_fitPanel->setProblems(problems);
    refreshScene();
}

void SceneryWindow::endFit()
{
    if (!m_fit.active)
        return;
    m_fit = FitMode{};
    m_fitDock->hide();
    statusBar()->clearMessage();
    refreshScene();
    refreshCommands();
}

void SceneryWindow::applyFit()
{
    if (!m_fit.active)
        return;
    const ObjectId target = m_fit.target;
    const std::vector<FitCut> cuts = m_fit.plan.cuts;
    const KeyOptions keys = keyOptions();
    const bool thenLayOut = m_fitPanel->layOut();
    std::vector<Vec3> cutDirections;
    for (const FitCut& c : cuts)
        cutDirections.push_back(planeOf(c, m_fit.box).normal);
    std::vector<std::string> problems;
    const std::vector<ObjectId> own = ownPieces(target);
    try {
        problems = fitProblems(m_doc, target, m_fit.plan, printerVolume(), keys);
        for (const std::string& p : ownProblems(m_doc, own, m_fit.plan, printerVolume(), keys))
            problems.push_back(p);
    } catch (const std::exception&) {
    }
    if (!problems.empty()) {
        QStringList lines;
        for (const std::string& p : problems)
            lines << QString::fromStdString(p);
        if (QMessageBox::question(this, tr("Split to Fit"),
                                  tr("These cuts may not make pieces that fit:\n\n%1\n\nSplit anyway?")
                                      .arg(lines.join(QStringLiteral("\n"))),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
    }
    endFit();
    KeyedSplit made;
    try {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        struct RestoreCursor {
            ~RestoreCursor() { QApplication::restoreOverrideCursor(); }
        } restore;
        const std::string name = m_doc.find(target)->name;
        m_stack.beginMacro("Split " + name + " to fit the printer");
        try {
            made = splitAlong(m_stack, m_doc, target, cuts, keys);
            for (ObjectId piece : own) {  // its roof and so on, along the same lines
                const KeyedSplit more = splitAlong(m_stack, m_doc, piece, cuts, keys);
                made.pieces.insert(made.pieces.end(), more.pieces.begin(), more.pieces.end());
                made.pins.insert(made.pins.end(), more.pins.begin(), more.pins.end());
                made.keys += more.keys;
            }
            if (thenLayOut) {
                LayoutOptions options;
                options.plate = printerVolume();
                options.favour = cutDirections;  // pegs up and holes down: they print round
                std::vector<ObjectId> all = made.pieces;
                all.insert(all.end(), made.pins.begin(), made.pins.end());
                layOut(m_stack, m_doc, all, options);
            }
        } catch (...) {
            m_stack.abortMacro();  // undo what was done of it
            throw;
        }
        m_stack.endMacro();
    } catch (const std::exception& e) {
        QMessageBox::warning(this, tr("Split to Fit"), tr("Split to Fit did not work:\n%1").arg(QString::fromUtf8(e.what())));
        return;
    }
    qInfo().noquote() << "Command:" << QString::fromStdString(m_stack.undoLabel()) << "-" << made.pieces.size()
                      << "pieces," << made.keys << "keys";
    m_selected = made.pieces.empty() ? kInvalidId : made.pieces.front();
    refreshScene();
    refreshCommands();
    if (thenLayOut)
        QTimer::singleShot(50, this, [this] { m_viewport->fitView(); });  // once the plates are drawn
    statusBar()->showMessage((thenLayOut ? tr("Split into %1 pieces (%2 alignment %3), laid out on the plates. Undo "
                                              "puts it back in one piece.")
                                         : tr("Split into %1 pieces (%2 alignment %3). Undo puts it back in one piece."))
                                 .arg(made.pieces.size())
                                 .arg(made.keys)
                                 .arg(made.keys == 1 ? tr("key") : tr("keys")),
                             20000);
}

namespace {
constexpr std::uint64_t kFitItemBase = ~std::uint64_t{0} - 100;  // ids no shape will reach

// The size a cut's plane is drawn (half its width), for a shape whose box is `box`.
float fitPlaneSize(const Bounds& box)
{
    const auto size = box.size();
    return std::max({float(size[0]), float(size[1]), float(size[2]), 2.0f}) * 0.6f;
}

Vec3 unit(const Vec3& v)
{
    const double l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    return l > 0 ? Vec3{v[0] / l, v[1] / l, v[2] / l} : Vec3{0, 0, 1};
}
double dot(const Vec3& a, const Vec3& b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

// How far along the line through `p` in direction `n` (unit) the point nearest the ray is;
// none when the ray runs along the line.
std::optional<double> alongLine(const QVector3D& origin, const QVector3D& direction, const Vec3& p, const Vec3& n)
{
    const Vec3 d{direction.x(), direction.y(), direction.z()}, w{p[0] - origin.x(), p[1] - origin.y(), p[2] - origin.z()};
    const double b = dot(n, d), c = dot(d, d), dn = dot(n, w), e = dot(d, w);
    const double den = c - b * b;
    if (std::abs(den) < 1e-9 * c)
        return std::nullopt;
    return (b * e - c * dn) / den;
}
}  // namespace

void SceneryWindow::addFitItems(std::vector<app::DisplayItem>& items) const
{
    if (!m_fit.active)
        return;
    const float s = fitPlaneSize(m_fit.box);
    for (std::size_t i = 0; i < m_fit.plan.cuts.size(); ++i) {
        SplitPlane plane;
        try {
            plane = planeOf(m_fit.plan.cuts[i], m_fit.box);
        } catch (const std::exception&) {
            continue;
        }
        const bool picked = int(i) == m_fit.selected;
        app::DisplayItem quad;
        quad.id = kFitItemBase - i * 3;
        quad.mesh = app::splitPlaneMesh();
        quad.model = app::planeFrame(plane.point, plane.normal, s);
        quad.color = picked ? QVector3D(1.0f, 0.82f, 0.1f) : QVector3D(0.35f, 0.65f, 1.0f);
        quad.alpha = picked ? 0.45f : 0.28f;
        quad.helper = true;
        items.push_back(quad);
        if (!picked)
            continue;
        for (const bool head : {false, true}) {
            app::DisplayItem arrow;
            arrow.id = kFitItemBase - i * 3 - (head ? 1 : 2);
            arrow.mesh = app::splitArrowMesh(head);
            arrow.model = app::planeFrame(plane.point, plane.normal, s * 0.6f);
            arrow.color = QVector3D(1.0f, 0.75f, 0.0f);
            arrow.helper = true;
            items.push_back(arrow);
        }
    }
}

// A cut's plane clicked: it's picked, and dragged along the way it faces.
bool SceneryWindow::fitPressed(const QVector3D& origin, const QVector3D& direction)
{
    if (!m_fit.active)
        return false;
    const float s = fitPlaneSize(m_fit.box);
    const Vec3 o{origin.x(), origin.y(), origin.z()}, d{direction.x(), direction.y(), direction.z()};
    int best = -1;
    double bestT = 1e300;
    SplitPlane bestPlane;
    for (std::size_t i = 0; i < m_fit.plan.cuts.size(); ++i) {
        SplitPlane plane;
        try {
            plane = planeOf(m_fit.plan.cuts[i], m_fit.box);
        } catch (const std::exception&) {
            continue;
        }
        const Vec3 n = unit(plane.normal);
        const double den = dot(d, n);
        if (std::abs(den) < 1e-9)
            continue;
        const double t = dot({plane.point[0] - o[0], plane.point[1] - o[1], plane.point[2] - o[2]}, n) / den;
        if (t < 0 || t >= bestT)
            continue;
        // Within its square (as drawn: planeFrame's axes)?
        const Vec3 r{o[0] + t * d[0] - plane.point[0], o[1] + t * d[1] - plane.point[1], o[2] + t * d[2] - plane.point[2]};
        const Vec3 helper = std::abs(n[2]) < 0.9 ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
        const Vec3 u = unit({helper[1] * n[2] - helper[2] * n[1], helper[2] * n[0] - helper[0] * n[2], helper[0] * n[1] - helper[1] * n[0]});
        const Vec3 v{n[1] * u[2] - n[2] * u[1], n[2] * u[0] - n[0] * u[2], n[0] * u[1] - n[1] * u[0]};
        if (std::abs(dot(r, u)) > s || std::abs(dot(r, v)) > s)
            continue;
        best = int(i);
        bestT = t;
        bestPlane = plane;
    }
    if (best < 0)
        return true;  // (nothing else to click while splitting)
    const Vec3 n = unit(bestPlane.normal);
    const auto k = alongLine(origin, direction, bestPlane.point, n);
    m_fit.selected = best;
    m_fitPanel->setCuts(m_fit.plan.cuts, m_fit.selected);
    if (k) {
        m_fit.dragging = best;
        m_fit.grab = *k;
        m_fit.grabbedAt = m_fit.plan.cuts[std::size_t(best)].position;
        m_fit.grabPoint = bestPlane.point;
        m_fit.grabNormal = n;
    }
    refreshScene();
    return true;
}

bool SceneryWindow::fitDragged(const QVector3D& origin, const QVector3D& direction)
{
    if (!m_fit.active)
        return false;
    if (m_fit.dragging < 0 || m_fit.dragging >= int(m_fit.plan.cuts.size()))
        return true;
    const auto k = alongLine(origin, direction, m_fit.grabPoint, m_fit.grabNormal);
    if (!k)
        return true;
    FitCut& cut = m_fit.plan.cuts[std::size_t(m_fit.dragging)];
    // Moved this far along the way it faces: its crossing moves along its axis by as much,
    // more when it leans.
    const double across = m_fit.grabNormal[std::size_t(cut.axis)];
    if (std::abs(across) < 0.2)
        return true;
    cut.position = std::round((m_fit.grabbedAt + (*k - m_fit.grab) / across) * 10) / 10;
    m_fitPanel->setCuts(m_fit.plan.cuts, m_fit.selected);
    statusBar()->showMessage(tr("Cut %1 at %2 mm").arg(m_fit.dragging + 1).arg(cut.position, 0, 'f', 1));
    updateFit();
    return true;
}

bool SceneryWindow::fitReleased()
{
    if (!m_fit.active)
        return false;
    m_fit.dragging = -1;
    return true;
}

}  // namespace forge::scenery
