// SPDX-License-Identifier: GPL-3.0-or-later
#include "PlaneMarks.h"

#include "forge/core/Primitives.h"
#include "forge/core/Tessellator.h"

#include <QVector3D>

#include <cmath>

namespace forge::app {

// A 2 x 2 square in the XY plane, centred, facing both ways.
std::shared_ptr<const Mesh> splitPlaneMesh()
{
    static const std::shared_ptr<const Mesh> mesh = [] {
        Mesh m;
        const float c[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        for (float side : {1.0f, -1.0f})
            for (const auto& p : c) {
                m.positions.insert(m.positions.end(), {p[0], p[1], 0.0f});
                m.normals.insert(m.normals.end(), {0.0f, 0.0f, side});
            }
        m.indices = {0, 1, 2, 0, 2, 3, 4, 6, 5, 4, 7, 6};
        return std::make_shared<const Mesh>(std::move(m));
    }();
    return mesh;
}

// The plane's arrow, 1 unit long along +Z: a thin shaft and a cone tip.
std::shared_ptr<const Mesh> splitArrowMesh(bool head)
{
    static const std::shared_ptr<const Mesh> shaft =
        std::make_shared<const Mesh>(tessellate(primitives::makeCylinder(0.025, 0.75)));
    static const std::shared_ptr<const Mesh> tip = [] {
        TessellationSettings s;
        Mesh m = tessellate(primitives::makeCone(0.08, 0.0, 0.25), s);
        for (std::size_t i = 2; i < m.positions.size(); i += 3)
            m.positions[i] += 0.75f;  // sit on top of the shaft
        return std::make_shared<const Mesh>(std::move(m));
    }();
    return head ? tip : shaft;
}

// Places a unit-sized model at `point`, turned so its +Z faces `normal`, scaled by s.
QMatrix4x4 planeFrame(const Vec3& point, const Vec3& normal, float s)
{
    QVector3D n{static_cast<float>(normal[0]), static_cast<float>(normal[1]), static_cast<float>(normal[2])};
    n.normalize();
    const QVector3D helper = std::abs(n.z()) < 0.9f ? QVector3D(0, 0, 1) : QVector3D(1, 0, 0);
    const QVector3D u = QVector3D::crossProduct(helper, n).normalized();
    const QVector3D v = QVector3D::crossProduct(n, u);
    QMatrix4x4 m(u.x(), v.x(), n.x(), float(point[0]),  //
                 u.y(), v.y(), n.y(), float(point[1]),  //
                 u.z(), v.z(), n.z(), float(point[2]),  //
                 0.0f, 0.0f, 0.0f, 1.0f);
    m.scale(s);
    return m;
}

}  // namespace forge::app
