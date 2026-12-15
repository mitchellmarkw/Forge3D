# SPDX-License-Identifier: GPL-3.0-or-later
# forge_core: geometry and document logic. No Qt: OpenCASCADE, plus miniz and
# nlohmann-json for the file format,
# so it can be unit-tested anywhere and reused by command-line tools later.

add_library(forge_core STATIC
    include/forge/core/Align.h
    include/forge/core/Arrange.h
    include/forge/core/Body.h
    include/forge/core/CommandStack.h
    include/forge/core/Commands.h
    include/forge/core/Document.h
    include/forge/core/Export.h
    include/forge/core/FileFormat.h
    include/forge/core/Import.h
    include/forge/core/Mesh.h
    include/forge/core/MeshKernel.h
    include/forge/core/Picking.h
    include/forge/core/Primitives.h
    include/forge/core/Scale.h
    include/forge/core/Split.h
    include/forge/core/Tessellator.h
    include/forge/core/Transform.h
    src/Align.cpp
    src/Arrange.cpp
    src/Layout.cpp
    src/ShapeLibrary.cpp
    src/Socket.cpp
    src/Join.cpp
    src/MaskSplit.cpp
    src/Reference.cpp
    src/Hinge.cpp
    src/Pose.cpp
    src/Tolerance.cpp
    src/PrintCheck.cpp
    src/Mannequin.cpp
    src/Hollow.cpp
    src/Rig.cpp
    src/Paint.cpp
    src/JointStandard.cpp
    src/LimbCut.cpp
    src/Mould.cpp
    src/Port.cpp
    src/Hand.cpp
    src/Balance.cpp
    src/DisplayBase.cpp
    src/Variables.cpp
    src/Illustration.cpp
    src/Sewing.cpp
    src/Render.cpp
    src/Stamp.cpp
    src/PanelLines.cpp
    src/Kit.cpp
    src/PartsList.cpp
    src/Body.cpp
    src/CommandStack.cpp
    src/Commands.cpp
    src/Document.cpp
    src/Edges.cpp
    src/Shell.cpp
    src/Follow.cpp
    src/Pattern.cpp
    src/Emboss.cpp
    src/Export.cpp
    src/History.cpp
    src/FileFormat.cpp
    src/Import.cpp
    src/ImportPlyGltf.cpp
    src/MeshKernel.cpp
    src/Mesh.cpp
    src/Picking.cpp
    src/Primitives.cpp
    src/MakePart.cpp
    src/Lasso.cpp
    src/Accessory.cpp
    src/FigureStyle.cpp
    src/BrickFigure.cpp
    src/MegaFigure.cpp
    src/LDraw.cpp
    src/ModelScale.cpp
    src/Building.cpp
    src/Rock.cpp
    src/Terrain.cpp
    src/Tree.cpp
    src/Thatch.cpp
    src/RoofCover.cpp
    src/Ruin.cpp
    src/Outline.cpp
    src/FairyHouse.cpp
    src/Boundary.cpp
    src/Reshape.cpp
    src/PrintOrient.cpp
    src/PrintSplit.cpp
    src/SceneryFit.cpp
    src/BuildingPanels.cpp
    src/CastleTrim.cpp
    src/Scale.cpp
    src/Split.cpp
    src/SplitJoint.cpp
    src/Tessellator.cpp
    src/Sketch.cpp
    src/SketchEdit.cpp
    src/SketchShape.cpp
    src/Text.cpp
    src/Picture.cpp
    src/Updates.cpp
    src/Sculpt.cpp
    src/Remesh.cpp
    src/MeshSteps.cpp
    src/Solidify.cpp
    src/Patterns.cpp
    src/Measure.cpp
    src/Thread.cpp
    src/Transform.cpp
)
add_library(Forge3D::core ALIAS forge_core)

target_include_directories(forge_core PUBLIC include)
# SYSTEM keeps OCCT's own warnings out of our build output.
target_include_directories(forge_core SYSTEM PUBLIC ${OpenCASCADE_INCLUDE_DIR})

target_link_libraries(forge_core PUBLIC
    TKernel TKMath TKG2d TKG3d TKGeomBase TKBRep
    TKGeomAlgo TKTopAlgo TKPrim TKMesh
    TKBO TKBool TKShHealing TKOffset TKFillet
    TKService TKV3d  # fonts: Font_FontMgr, StdPrs_BRepFont / StdPrs_BRepTextBuilder
)

# File format libraries are an implementation detail of FileFormat.cpp.
target_link_libraries(forge_core PRIVATE miniz::miniz nlohmann_json::nlohmann_json manifold::manifold)
