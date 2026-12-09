#pragma once

// Vereiste 13: correct protections (for header files)

#include <QQuick3DGeometry>
#include <QVector3D>
#include <QByteArray>
#include <algorithm>
#include <QtMath>
#include <cmath>
#include <vector>

namespace ct::viewer {

namespace PcMeshUtil {

inline constexpr float kPi = 3.14159265358979323846f;

struct Vertex {
    float x, y, z;
    float nx, ny, nz;
};

inline void appendTriangle(std::vector<Vertex> &verts,
                           const QVector3D &a, const QVector3D &b, const QVector3D &c) {
    QVector3D n = QVector3D::crossProduct(b - a, c - a);
    if (n.lengthSquared() > 1e-12f) {
        n.normalize();
    } else {
        n = QVector3D(0.0f, 1.0f, 0.0f);
    }
    verts.push_back({a.x(), a.y(), a.z(), n.x(), n.y(), n.z()});
    verts.push_back({b.x(), b.y(), b.z(), n.x(), n.y(), n.z()});
    verts.push_back({c.x(), c.y(), c.z(), n.x(), n.y(), n.z()});
}

inline void appendQuad(std::vector<Vertex> &verts,
                       const QVector3D &a, const QVector3D &b,
                       const QVector3D &c, const QVector3D &d) {
    appendTriangle(verts, a, b, c);
    appendTriangle(verts, a, c, d);
}

inline void uploadGeometry(QQuick3DGeometry *geom, const std::vector<Vertex> &verts) {
    geom->clear();
    if (verts.empty()) return;

    QVector3D minB(verts[0].x, verts[0].y, verts[0].z);
    QVector3D maxB = minB;
    for (const auto &v : verts) {
        minB.setX(std::min(minB.x(), v.x));
        minB.setY(std::min(minB.y(), v.y));
        minB.setZ(std::min(minB.z(), v.z));
        maxB.setX(std::max(maxB.x(), v.x));
        maxB.setY(std::max(maxB.y(), v.y));
        maxB.setZ(std::max(maxB.z(), v.z));
    }

    QByteArray raw(reinterpret_cast<const char *>(verts.data()),
                   static_cast<int>(verts.size() * sizeof(Vertex)));

    geom->setStride(sizeof(Vertex));
    geom->addAttribute(QQuick3DGeometry::Attribute::PositionSemantic, 0,
                       QQuick3DGeometry::Attribute::F32Type);
    geom->addAttribute(QQuick3DGeometry::Attribute::NormalSemantic, 3 * sizeof(float),
                       QQuick3DGeometry::Attribute::F32Type);
    geom->setVertexData(raw);
    geom->setPrimitiveType(QQuick3DGeometry::PrimitiveType::Triangles);
    geom->setBounds(minB, maxB);
    geom->update();
}

} // namespace PcMeshUtil

// Vereiste 57: usage of OpenGL or other 3D engine
// These custom QQuick3DGeometry meshes provide the fans, aerodynamic blades and curved AIO tubes used by the 3D engine.
// These custom QQuick3DGeometry meshes are consumed by the Qt Quick 3D scene.
// 1. Holle vierkante PC-fan behuizing (open luchttunnel in het midden + afgeschuinde hoeken)
class FanFrameGeometry : public QQuick3DGeometry {
    Q_OBJECT
public:
    explicit FanFrameGeometry(QQuick3DObject *parent = nullptr) : QQuick3DGeometry(parent) {
        rebuild();
    }

    void rebuild() {
        using namespace PcMeshUtil;
        std::vector<Vertex> verts;

        const float halfSize = 50.0f;   // 100x100 lokale eenheden (schaalbaar in QML)
        const float innerR   = 44.5f;   // Open luchtgat
        const float halfD    = 10.5f;   // Dikte (21mm)
        const int segments   = 48;

        auto outerPoint = [&](float angle) -> QVector3D {
            float c = std::cos(angle);
            float s = std::sin(angle);
            float m = std::max(std::abs(c), std::abs(s));
            float x = (c / m) * halfSize;
            float y = (s / m) * halfSize;
            // Subtiele afronding van de 4 buitenhoeken
            float r = std::hypot(x, y);
            const float maxCornerR = halfSize * 1.33f;
            if (r > maxCornerR) {
                float scale = maxCornerR / r;
                x *= scale;
                y *= scale;
            }
            return QVector3D(x, y, 0.0f);
        };

        for (int i = 0; i < segments; ++i) {
            float a0 = (2.0f * kPi * i) / segments;
            float a1 = (2.0f * kPi * (i + 1)) / segments;

            QVector3D o0 = outerPoint(a0);
            QVector3D o1 = outerPoint(a1);
            QVector3D i0(std::cos(a0) * innerR, std::sin(a0) * innerR, 0.0f);
            QVector3D i1(std::cos(a1) * innerR, std::sin(a1) * innerR, 0.0f);

            QVector3D o0F(o0.x(), o0.y(),  halfD), o1F(o1.x(), o1.y(),  halfD);
            QVector3D o0B(o0.x(), o0.y(), -halfD), o1B(o1.x(), o1.y(), -halfD);
            QVector3D i0F(i0.x(), i0.y(),  halfD), i1F(i1.x(), i1.y(),  halfD);
            QVector3D i0B(i0.x(), i0.y(), -halfD), i1B(i1.x(), i1.y(), -halfD);

            // Voorzijde ringvlak (+Z)
            appendQuad(verts, i0F, o0F, o1F, i1F);
            // Achterzijde ringvlak (-Z)
            appendQuad(verts, o0B, i0B, i1B, o1B);
            // Buitenrand
            appendQuad(verts, o0F, o0B, o1B, o1F);
            // Binnenste luchttunnel (normals wijzen naar binnen naar het midden)
            appendQuad(verts, i0B, i0F, i1F, i1B);
        }

        uploadGeometry(this, verts);
    }
};

// 2. Gebogen aerodynamisch ventilatorblad
class FanBladeGeometry : public QQuick3DGeometry {
    Q_OBJECT
public:
    explicit FanBladeGeometry(QQuick3DObject *parent = nullptr) : QQuick3DGeometry(parent) {
        rebuild();
    }

    void rebuild() {
        using namespace PcMeshUtil;
        std::vector<Vertex> verts;

        const float rInner = 13.5f;
        const float rOuter = 42.5f;
        const int radialSteps = 10;
        const int chordSteps  = 6;
        const float thickness = 1.1f;

        auto bladePoint = [&](float u, float v, float side) -> QVector3D {
            // u in [0,1] van hub naar tip; v in [-0.5, 0.5] van leading naar trailing edge
            float r = rInner + u * (rOuter - rInner);
            // Pitch hoek neemt af richting de tip (echte aerodynamische twist)
            float pitch = qDegreesToRadians(44.0f - u * 16.0f);
            // Voorwaartse sikkelkromming (swept blade)
            float sweepAngle = 0.28f * std::sin(u * kPi * 0.85f) + 0.14f * u * u;
            // Koordebreedte breder in het midden, smaller bij tip
            float chord = 15.5f + 5.5f * std::sin(u * kPi);
            // Lichte welving (camber)
            float camber = (1.0f - 4.0f * v * v) * 1.4f;

            float localChord = v * chord;
            float normalOffset = camber + side * (thickness * 0.5f * (1.0f - 0.35f * u));

            float tang = localChord * std::cos(pitch) - normalOffset * std::sin(pitch);
            float z    = localChord * std::sin(pitch) + normalOffset * std::cos(pitch);

            float theta = sweepAngle + (tang / std::max(r, 10.0f));
            return QVector3D(r * std::cos(theta), r * std::sin(theta), z);
        };

        for (int i = 0; i < radialSteps; ++i) {
            float u0 = float(i) / radialSteps;
            float u1 = float(i + 1) / radialSteps;
            for (int j = 0; j < chordSteps; ++j) {
                float v0 = -0.5f + float(j) / chordSteps;
                float v1 = -0.5f + float(j + 1) / chordSteps;

                // Bovenkant (+1)
                QVector3D t00 = bladePoint(u0, v0,  1.0f);
                QVector3D t10 = bladePoint(u1, v0,  1.0f);
                QVector3D t11 = bladePoint(u1, v1,  1.0f);
                QVector3D t01 = bladePoint(u0, v1,  1.0f);
                appendQuad(verts, t00, t10, t11, t01);

                // Onderkant (-1)
                QVector3D b00 = bladePoint(u0, v0, -1.0f);
                QVector3D b10 = bladePoint(u1, v0, -1.0f);
                QVector3D b11 = bladePoint(u1, v1, -1.0f);
                QVector3D b01 = bladePoint(u0, v1, -1.0f);
                appendQuad(verts, b00, b01, b11, b10);

                // Randen sluiten
                if (j == 0) appendQuad(verts, b00, t00, t10, b10);
                if (j == chordSteps - 1) appendQuad(verts, t01, b01, b11, t11);
                if (i == radialSteps - 1) appendQuad(verts, t10, t11, b11, b10);
            }
        }

        uploadGeometry(this, verts);
    }
};


// Vereiste 57: usage of OpenGL or other 3D engine
// One geometry batches the 24 small ARGB ring segments into a single draw call per fan.
class FanRingGeometry : public QQuick3DGeometry {
    Q_OBJECT
public:
    explicit FanRingGeometry(QQuick3DObject* parent = nullptr) : QQuick3DGeometry(parent) {
        rebuild();
    }

    void rebuild() {
        using namespace PcMeshUtil;
        std::vector<Vertex> verts;
        constexpr int segments = 48;
        constexpr float innerRadius = 42.0f;
        constexpr float outerRadius = 46.0f;
        constexpr float halfDepth = 1.5f;
        for (int i = 0; i < segments; ++i) {
            const float a0 = (2.0f * kPi * static_cast<float>(i)) / segments;
            const float a1 = (2.0f * kPi * static_cast<float>(i + 1)) / segments;
            const QVector3D i0(std::cos(a0) * innerRadius, std::sin(a0) * innerRadius,  halfDepth);
            const QVector3D o0(std::cos(a0) * outerRadius, std::sin(a0) * outerRadius,  halfDepth);
            const QVector3D i1(std::cos(a1) * innerRadius, std::sin(a1) * innerRadius,  halfDepth);
            const QVector3D o1(std::cos(a1) * outerRadius, std::sin(a1) * outerRadius,  halfDepth);
            const QVector3D i0b(i0.x(), i0.y(), -halfDepth);
            const QVector3D o0b(o0.x(), o0.y(), -halfDepth);
            const QVector3D i1b(i1.x(), i1.y(), -halfDepth);
            const QVector3D o1b(o1.x(), o1.y(), -halfDepth);
            appendQuad(verts, i0, o0, o1, i1);
            appendQuad(verts, o0b, i0b, i1b, o1b);
            appendQuad(verts, o0, o0b, o1b, o1);
            appendQuad(verts, i0b, i0, i1, i1b);
        }
        uploadGeometry(this, verts);
    }
};

// Vereiste 57: usage of OpenGL or other 3D engine
// Nine aerodynamic blades are baked into one mesh instead of nine QML Model objects.
class FanRotorGeometry : public QQuick3DGeometry {
    Q_OBJECT
public:
    explicit FanRotorGeometry(QQuick3DObject* parent = nullptr) : QQuick3DGeometry(parent) {
        rebuild();
    }

    void rebuild() {
        using namespace PcMeshUtil;
        std::vector<Vertex> verts;
        constexpr int bladeCount = 9;
        constexpr int radialSteps = 10;
        constexpr int chordSteps = 6;
        constexpr float rInner = 13.5f;
        constexpr float rOuter = 42.5f;
        constexpr float thickness = 1.1f;

        auto bladePoint = [&](float u, float v, float side, float rotation) -> QVector3D {
            const float r = rInner + u * (rOuter - rInner);
            const float pitch = qDegreesToRadians(44.0f - u * 16.0f);
            const float sweepAngle = 0.28f * std::sin(u * kPi * 0.85f) + 0.14f * u * u;
            const float chord = 15.5f + 5.5f * std::sin(u * kPi);
            const float camber = (1.0f - 4.0f * v * v) * 1.4f;
            const float localChord = v * chord;
            const float normalOffset = camber + side * (thickness * 0.5f * (1.0f - 0.35f * u));
            const float tang = localChord * std::cos(pitch) - normalOffset * std::sin(pitch);
            const float z = localChord * std::sin(pitch) + normalOffset * std::cos(pitch);
            const float theta = sweepAngle + tang / std::max(r, 10.0f) + rotation;
            return QVector3D(r * std::cos(theta), r * std::sin(theta), z);
        };

        for (int blade = 0; blade < bladeCount; ++blade) {
            const float rotation = (2.0f * kPi * static_cast<float>(blade)) / bladeCount;
            for (int i = 0; i < radialSteps; ++i) {
                const float u0 = static_cast<float>(i) / radialSteps;
                const float u1 = static_cast<float>(i + 1) / radialSteps;
                for (int j = 0; j < chordSteps; ++j) {
                    const float v0 = -0.5f + static_cast<float>(j) / chordSteps;
                    const float v1 = -0.5f + static_cast<float>(j + 1) / chordSteps;
                    const QVector3D t00 = bladePoint(u0, v0,  1.0f, rotation);
                    const QVector3D t10 = bladePoint(u1, v0,  1.0f, rotation);
                    const QVector3D t11 = bladePoint(u1, v1,  1.0f, rotation);
                    const QVector3D t01 = bladePoint(u0, v1,  1.0f, rotation);
                    const QVector3D b00 = bladePoint(u0, v0, -1.0f, rotation);
                    const QVector3D b10 = bladePoint(u1, v0, -1.0f, rotation);
                    const QVector3D b11 = bladePoint(u1, v1, -1.0f, rotation);
                    const QVector3D b01 = bladePoint(u0, v1, -1.0f, rotation);
                    appendQuad(verts, t00, t10, t11, t01);
                    appendQuad(verts, b00, b01, b11, b10);
                    if (j == 0) appendQuad(verts, b00, t00, t10, b10);
                    if (j == chordSteps - 1) appendQuad(verts, t01, b01, b11, t11);
                    if (i == radialSteps - 1) appendQuad(verts, t10, t11, b11, b10);
                }
            }
        }
        uploadGeometry(this, verts);
    }
};

// 3. Gebogen 3D buis/kabel (voor AIO koelslangen en gevlochten voedingskabels)
class CurvedTubeGeometry : public QQuick3DGeometry {
    Q_OBJECT
    Q_PROPERTY(QVector3D p0 READ p0 WRITE setP0 NOTIFY paramsChanged)
    Q_PROPERTY(QVector3D p1 READ p1 WRITE setP1 NOTIFY paramsChanged)
    Q_PROPERTY(QVector3D p2 READ p2 WRITE setP2 NOTIFY paramsChanged)
    Q_PROPERTY(QVector3D p3 READ p3 WRITE setP3 NOTIFY paramsChanged)
    Q_PROPERTY(float radius READ radius WRITE setRadius NOTIFY paramsChanged)

public:
    explicit CurvedTubeGeometry(QQuick3DObject *parent = nullptr) : QQuick3DGeometry(parent) {
        rebuild();
    }

    QVector3D p0() const { return m_p0; }
    QVector3D p1() const { return m_p1; }
    QVector3D p2() const { return m_p2; }
    QVector3D p3() const { return m_p3; }
    float radius() const { return m_radius; }

    void setP0(const QVector3D &v) { if (m_p0 != v) { m_p0 = v; rebuild(); emit paramsChanged(); } }
    void setP1(const QVector3D &v) { if (m_p1 != v) { m_p1 = v; rebuild(); emit paramsChanged(); } }
    void setP2(const QVector3D &v) { if (m_p2 != v) { m_p2 = v; rebuild(); emit paramsChanged(); } }
    void setP3(const QVector3D &v) { if (m_p3 != v) { m_p3 = v; rebuild(); emit paramsChanged(); } }
    void setRadius(float r)        { if (!qFuzzyCompare(m_radius, r)) { m_radius = r; rebuild(); emit paramsChanged(); } }

signals:
    void paramsChanged();

private:
    QVector3D evalBezier(float t) const {
        float u = 1.0f - t;
        return (u * u * u) * m_p0
             + (3.0f * u * u * t) * m_p1
             + (3.0f * u * t * t) * m_p2
             + (t * t * t) * m_p3;
    }

    void rebuild() {
        using namespace PcMeshUtil;
        std::vector<Vertex> verts;

        const int pathSteps   = 28;
        const int radialSteps = 14;

        std::vector<QVector3D> centers(pathSteps + 1);
        for (int i = 0; i <= pathSteps; ++i) {
            centers[i] = evalBezier(float(i) / pathSteps);
        }

        std::vector<std::vector<QVector3D>> rings(pathSteps + 1, std::vector<QVector3D>(radialSteps));
        QVector3D prevNormal(0.0f, 0.0f, 1.0f);

        for (int i = 0; i <= pathSteps; ++i) {
            QVector3D tangent;
            if (i == 0) tangent = (centers[1] - centers[0]).normalized();
            else if (i == pathSteps) tangent = (centers[pathSteps] - centers[pathSteps - 1]).normalized();
            else tangent = (centers[i + 1] - centers[i - 1]).normalized();

            if (tangent.lengthSquared() < 1e-8f) tangent = QVector3D(0, 1, 0);

            QVector3D ref = (std::abs(QVector3D::dotProduct(tangent, prevNormal)) > 0.92f)
                            ? QVector3D(1.0f, 0.0f, 0.0f)
                            : prevNormal;
            QVector3D binormal = QVector3D::crossProduct(tangent, ref).normalized();
            QVector3D normal   = QVector3D::crossProduct(binormal, tangent).normalized();
            prevNormal = normal;

            for (int j = 0; j < radialSteps; ++j) {
                float phi = (2.0f * kPi * j) / radialSteps;
                QVector3D offset = (normal * std::cos(phi) + binormal * std::sin(phi)) * m_radius;
                rings[i][j] = centers[i] + offset;
            }
        }

        for (int i = 0; i < pathSteps; ++i) {
            for (int j = 0; j < radialSteps; ++j) {
                int jn = (j + 1) % radialSteps;
                appendQuad(verts, rings[i][j], rings[i + 1][j], rings[i + 1][jn], rings[i][jn]);
            }
        }

        uploadGeometry(this, verts);
    }

    QVector3D m_p0{0, 0, 0};
    QVector3D m_p1{0, 40, 20};
    QVector3D m_p2{40, 80, 20};
    QVector3D m_p3{80, 100, 0};
    float m_radius = 4.5f;
};

} // namespace ct::viewer
