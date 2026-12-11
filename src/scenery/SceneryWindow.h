// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/CommandStack.h"
#include "forge/core/Document.h"
#include "forge/core/Building.h"
#include "forge/core/Rock.h"
#include "forge/core/Terrain.h"
#include "forge/core/Tree.h"
#include "forge/core/FairyHouse.h"
#include "forge/core/Boundary.h"
#include "forge/core/ModelScale.h"
#include "forge/core/Transform.h"
#include "forge/core/OutlinePoint.h"
#include "forge/core/PrintSplit.h"
#include "forge/view/Gizmo.h"

#include <QMainWindow>

#include <array>
#include <future>
#include <memory>
#include <optional>
#include <vector>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QNetworkAccessManager;
class QDockWidget;
class QPushButton;
class QTimer;

namespace forge::app {
class Viewport;
struct DisplayItem;
class FitPanel;
}

namespace forge::scenery {

class BuildingPanel;
class RockPanel;
class TerrainPanel;
class TreePanel;
class FairyPanel;
class BoundaryPanel;

// Forge3D Scenery's window (slice 110: the groundwork). The same 3D view and .f3d files as
// Forge3D: open a model, see it on the plate, save it, export it for printing; and the
// model scale the scenery tools will build to. The tools themselves come next.
class SceneryWindow : public QMainWindow {
    Q_OBJECT

public:
    SceneryWindow();
    ~SceneryWindow() override;
    void openFile(const QString& path);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    Document m_doc;
    CommandStack m_stack{m_doc};
    QString m_filePath;
    modelscale::Scale m_scale;

    app::Viewport* m_viewport = nullptr;
    QListWidget* m_objects = nullptr;
    QComboBox* m_scaleBox = nullptr;
    QComboBox* m_lookBox = nullptr;  // Solid or See-through (slice 129)
    QLabel* m_status = nullptr;
    QNetworkAccessManager* m_network = nullptr;
    // The shape picked in Objects.
    ObjectId m_selected = kInvalidId;
    Transform m_editTurn = Transform::identity();  // how the shape being changed is turned (slice 161)
    std::vector<ObjectId> m_rows;  // Objects' rows' shapes
    QPushButton* m_newBuilding = nullptr;
    QPushButton* m_newRock = nullptr;
    QPushButton* m_newTerrain = nullptr;
    QPushButton* m_newTree = nullptr;
    QPushButton* m_newBoundary = nullptr;
    QPushButton* m_editBuilding = nullptr;  // Change: the picked building or rock

    // The building designer (slice 111).
    BuildingPanel* m_buildingPanel = nullptr;
    QDockWidget* m_panelDock = nullptr;
    struct BuildMode {
        bool active = false;
        ObjectId editing = kInvalidId;  // the walls being changed; none: a new building
        ObjectId roof = kInvalidId;     // its roof, if it has its own
        double x = 0.0, y = 0.0, z = 0.0;  // where the building's middle is on the plate
        int placing = -1;               // the next click puts a door (0) or window (1)
        int dragging = -1;              // the opening being dragged
        double grabAlong = 0.0, grabUp = 0.0;  // where it was held, from its middle and bottom
        std::shared_ptr<const Mesh> walls, roofMesh, piecesMesh, marker, posts;
        int corner = -1;         // the footprint's corner being dragged (slice 115)
        int tower = -1;          // the tower being dragged (slice 117)
        double towerZ = 0.0;     // the height it was grabbed at (model mm)
        double cornerZ = 0.0;    // the height it was grabbed at (model mm)
        int generation = 0;  // the latest description (a detailed preview for an older one is dropped)
        // Drawing an outline (slice 137): its corners so far (real mm about the building's
        // middle), a freehand path, where the mouse is; the line shown.
        bool drawing = false;
        std::vector<OutlinePoint> draft;
        std::vector<std::array<double, 2>> freehand;
        std::optional<std::array<double, 2>> hover;
        std::shared_ptr<const Mesh> draftMesh;
        int bend = -1;          // the wall whose bend handle is being dragged
        double bendZ = 0.0;
        int pickedCorner = -1;  // the corner last grabbed (Delete takes it out)
        qint64 lastClick = 0;   // for a double-click on a wall
        int lastWall = -1;
    };
    BuildMode m_build;
    // Slice 137: drawing an outline.
    std::optional<std::array<double, 2>> plateSpot(const QVector3D& origin, const QVector3D& direction) const;
    bool drawClicked(const QVector3D& origin, const QVector3D& direction);
    void finishDrawing(std::vector<OutlinePoint> o);
    void updateDraft();
    QTimer* m_detailTimer = nullptr;
    std::future<void> m_detail;

    // The rock designer (slice 112).
    RockPanel* m_rockPanel = nullptr;
    QDockWidget* m_rockDock = nullptr;
    struct RockMode {
        bool active = false;
        ObjectId editing = kInvalidId;
        double x = 0.0, y = 0.0, z = 0.0;
        std::shared_ptr<const Mesh> mesh;
        int generation = 0;
    };
    RockMode m_rock;
    QTimer* m_rockTimer = nullptr;
    std::future<void> m_rockDetail;
    // The tree designer (slice 114).
    TreePanel* m_treePanel = nullptr;
    QDockWidget* m_treeDock = nullptr;
    struct TreeMode {
        bool active = false;
        ObjectId editing = kInvalidId;
        double x = 0.0, y = 0.0, z = 0.0;
        std::shared_ptr<const Mesh> mesh;
        // (slice 175) with its shapes apart: its foliage and fruit, each in its own colour
        std::shared_ptr<const Mesh> foliage, fruit;
        int generation = 0;
    };
    TreeMode m_tree;
    QTimer* m_treeTimer = nullptr;
    std::future<void> m_treeDetail;
    // The fairy house designer (slice 131).
    FairyPanel* m_fairyPanel = nullptr;
    QDockWidget* m_fairyDock = nullptr;
    QPushButton* m_newFairy = nullptr;
    QPushButton* m_newBase = nullptr;  // slice 145
    QPushButton* m_newTech = nullptr;  // slice 148
    QPushButton* m_newKeep = nullptr;  // slice 150
    QPushButton* m_newTimber = nullptr;  // slice 152
    QPushButton* m_splitFit = nullptr;  // Split to Fit (slice 141)
    QPushButton* m_panels = nullptr;    // Wall Panels (slice 143)
    QPushButton* m_kit = nullptr;       // Kit Layout (slice 174)
    QPushButton* m_turnLeft = nullptr;  // turning (slice 161)
    QPushButton* m_setOnTerrain = nullptr;  // (slice 170)
    QPushButton* m_turnRight = nullptr;
    QPushButton* m_turnBy = nullptr;
    QDoubleSpinBox* m_turnAngle = nullptr;
    void wallPanels();

    // Split to Fit (slice 141): a shape too big for the printer cut into pieces that fit,
    // keyed with pegs. The cuts are planned first and shown; moved in the panel or by
    // dragging their planes, then made.
    app::FitPanel* m_fitPanel = nullptr;
    QDockWidget* m_fitDock = nullptr;
    struct FitMode {
        bool active = false;
        ObjectId target = kInvalidId;
        Bounds box;           // the shape's, when the cuts were planned
        FitPlan plan;
        int selected = -1;    // the cut picked
        int dragging = -1;    // the cut whose plane is being dragged
        double grab = 0.0;    // where along its way it was grabbed
        double grabbedAt = 0.0;  // its position then
        Vec3 grabPoint{}, grabNormal{};  // its plane then
    };
    FitMode m_fit;
    std::array<double, 3> printerVolume() const;
    KeyOptions keyOptions() const;
    void splitToFit();
    std::vector<ObjectId> ownPieces(ObjectId id) const;  // its roof, moss, ivy... (roofOf it)
    void planFit(bool angled);
    void updateFit();
    void endFit();
    void applyFit();
    bool fitPressed(const QVector3D& origin, const QVector3D& direction);
    bool fitDragged(const QVector3D& origin, const QVector3D& direction);
    bool fitReleased();
    void addFitItems(std::vector<app::DisplayItem>& items) const;
    struct FairyMode {
        bool active = false;
        ObjectId editing = kInvalidId;
        double x = 0.0, y = 0.0, z = 0.0;
        std::shared_ptr<const Mesh> mesh, roof, marker, moss, ivy;
        std::shared_ptr<const Mesh> raw;  // the house as made (for clicks to find)
        int generation = 0;
        int dragging = -1;
        double grabAngle = 0.0, grabUp = 0.0;
        // A drawn plan (slice 138): drawing it (as BuildMode), its corner posts and bend handles.
        bool drawing = false;
        std::vector<OutlinePoint> draft;
        std::vector<std::array<double, 2>> freehand;
        std::optional<std::array<double, 2>> hover;
        std::shared_ptr<const Mesh> draftMesh, posts;
        int corner = -1, bend = -1;
        double handleZ = 0.0;
        int pickedCorner = -1;
        qint64 lastClick = 0;
        std::array<double, 2> lastAt{0, 0};
    };
    FairyMode m_fairy;
    // Slice 138: a cottage's drawn plan.
    std::optional<std::array<double, 2>> fairyPlateSpot(const QVector3D& origin, const QVector3D& direction) const;
    void updateFairyDraft();
    void updateFairyPosts();
    void finishFairyDrawing(std::vector<OutlinePoint> o);
    void setFairyOutline(const std::vector<OutlinePoint>& o, bool detail);
    bool fairyBent() const;
    QTimer* m_fairyTimer = nullptr;
    std::future<void> m_fairyDetail;
    // The terrain designer (slice 113).
    TerrainPanel* m_terrainPanel = nullptr;
    QDockWidget* m_terrainDock = nullptr;
    struct TerrainMode {
        bool active = false;
        ObjectId editing = kInvalidId;
        bool base = false;  // a figure's base (slice 145): named "Base"
        bool tech = false;  // a tech tile (slice 148): named "Tech Tile"
        double x = 0.0, y = 0.0, z = 0.0;  // the terrain's own origin on the plate
        int placing = -1;                   // the next click puts a TerrainFeatureKind
        std::optional<std::array<double, 2>> pathStart;  // a path's first click (real mm)
        int dragging = -1;                  // the feature being dragged
        int dragEnd = 0;                    // a path's: 0 all of it, 1 its start, 2 its end
        double grabX = 0.0, grabY = 0.0;    // where it was held, from its point
        std::shared_ptr<const Mesh> mesh, marker;
        int generation = 0;
    };
    TerrainMode m_terrain;
    QTimer* m_terrainTimer = nullptr;
    std::future<void> m_terrainDetail;
    void startTerrain(ObjectId editing, bool base = false, bool tech = false);
    void endTerrain();
    void applyTerrain();
    void updateTerrainPreview(bool quick);
    void requestTerrainDetail();
    std::optional<std::array<double, 2>> terrainSpot(const QVector3D& origin, const QVector3D& direction) const;
    void terrainClicked(const QVector3D& origin, const QVector3D& direction);
    void terrainPressed(const QVector3D& origin, const QVector3D& direction);
    void terrainDragged(const QVector3D& origin, const QVector3D& direction);

    // The wall and fence designer (slice 119).
    BoundaryPanel* m_boundaryPanel = nullptr;
    QDockWidget* m_boundaryDock = nullptr;
    struct BoundaryMode {
        bool active = false;
        ObjectId editing = kInvalidId;
        double x = 0.0, y = 0.0, z = 0.0;  // its own origin on the plate
        int picked = -1;                    // the point picked
        int dragging = -1;                  // the point being dragged
        std::shared_ptr<const Mesh> mesh, posts, pieces;
        int generation = 0;
    };
    BoundaryMode m_boundary;
    QTimer* m_boundaryTimer = nullptr;
    std::future<void> m_boundaryDetail;
    void startBoundary(ObjectId editing);
    void endBoundary();
    void applyBoundary();
    void updateBoundaryPreview(bool quick);
    void requestBoundaryDetail();
    bool boundaryClicked(const QVector3D& origin, const QVector3D& direction);
    bool boundaryPressed(const QVector3D& origin, const QVector3D& direction);
    bool boundaryDragged(const QVector3D& origin, const QVector3D& direction);

    // The mouse's ray in the design being changed (turned back, if the shape is turned: slice 161).
    std::pair<QVector3D, QVector3D> intoDesign(const QVector3D& origin, const QVector3D& direction) const;
    // Turns the picked shape (and its pieces) about its middle, `degrees` anticlockwise seen from above.
    void turnSelected(double degrees);
    void setOnTerrain();  // slice 170
    void kitLayout();     // slice 174
    bool designing() const
    {
        return m_build.active || m_rock.active || m_terrain.active || m_tree.active || m_boundary.active || m_fairy.active ||
               m_fit.active;
    }
    void startRock(ObjectId editing);
    void endRock();
    void applyRock();
    void updateRockPreview();
    void requestRockDetail();
    void startTree(ObjectId editing);
    void endTree();
    void applyTree();
    void updateTreePreview();
    static void setTreeMeshes(TreeMode& into, const TreeSpec& spec, bool quick);
    void requestTreeDetail();
    void startFairy(ObjectId editing);
    void endFairy();
    void applyFairy();
    void updateFairyPreview();
    void requestFairyDetail();
    void updateFairyMarker();
    std::optional<fairy::Spot> fairySpot(const QVector3D& origin, const QVector3D& direction) const;
    bool fairyClicked(const QVector3D& origin, const QVector3D& direction);
    bool fairyPressed(const QVector3D& origin, const QVector3D& direction);
    bool fairyDragged(const QVector3D& origin, const QVector3D& direction);
    bool fairyReleased();
    void changeSelected();

    void startBuilding(ObjectId editing, bool keep = false, bool timber = false);
    void endBuilding();
    void applyBuilding();
    void updateBuildingPreview(bool quick);
    void requestDetail();
    std::optional<building::Spot> spotFromRay(const QVector3D& origin, const QVector3D& direction) const;
    void onViewClicked(const QVector3D& origin, const QVector3D& direction);
    void onViewPressed(const QVector3D& origin, const QVector3D& direction);
    void onViewDragged(const QVector3D& origin, const QVector3D& direction);
    void onViewReleased();
    // Moving the picked shape by its arrows (slice 128), its own pieces (roof, floors...) with it.
    struct MoveDrag {
        view::GizmoHandle handle;
        QVector3D centre, dir;
        float start = 0.0f;
        std::vector<std::pair<ObjectId, Placement>> before;
        bool moved = false;
    };
    std::optional<MoveDrag> m_move;
    std::optional<view::GizmoTarget> moveGizmo() const;
    bool movePressed(const QVector3D& origin, const QVector3D& direction, const view::GizmoHandle& handle);
    bool moveDragged(const QVector3D& origin, const QVector3D& direction);
    bool moveReleased();
    void pickInView(const QVector3D& origin, const QVector3D& direction);
    void deleteSelected();
    void refreshCommands();
    void buildMenus();
    QWidget* buildRibbon();
    void refreshScene();
    void refreshTitle();
    bool modified() const;
    bool askToSave();  // false: cancelled
    void newModel();
    void openModel();
    bool saveModel();
    bool saveModelAs();
    bool saveTo(const QString& path);
    void exportModel();
    void useScale(const modelscale::Scale& s);
    // The scale picked by the user: what's being designed follows it, and scenery already
    // made can be remade at it.
    void changeScale(const modelscale::Scale& s);
    void checkForUpdates(bool quietly);
    void showAbout();
};

}  // namespace forge::scenery
