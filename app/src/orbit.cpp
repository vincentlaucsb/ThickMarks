#include "cad.hpp"
#include <QPainter>
#include <QVector3D>
#include <algorithm>
#include <cmath>
#include <limits>

namespace thickmarks {
void OrbitSurface::paint(QPainter* painter) {
    painter->drawImage(boundingRect(), image);
}
QString OrbitSurface::pick(int x, int y) const {
    return image.valid(x, y) ? names.value(ids.at(y * image.width() + x)) : QString();
}

// Interpolate camera depth per sample. Sorting whole triangles puts a long panel
// in front of a wall whenever their projected depth ranges overlap.
void OrbitSurface::renderMesh(QVariantList faces, bool transparent) {
    setSize(parentItem()->size());
    int w = qCeil(width()), h = qCeil(height());
    image = QImage(w, h, QImage::Format_ARGB32);
    if (image.isNull())
        return;
    image.fill(Qt::transparent);
    names.clear();
    ids.fill(-1, w * h);
    QVector<float> depth(w * h, std::numeric_limits<float>::infinity());
    QVector<QRgb> outlines;
    QVector<float> behind;
    QVector<QRgb> under;
    if (transparent) {
        behind = depth;
        under.fill(0, w * h);
    }
    constexpr QVector3D light(-.35f, -.65f, -.68f);
    for (auto& item : faces) {
        auto face = item.toList();
        if (face.size() != 12)
            continue;
        auto name = face[0].toString();
        int id = int(names.indexOf(name));
        if (id < 0) {
            id = int(names.size());
            names << name;
            outlines << QColor(face[2].toString()).rgb();
        }
        auto point = [&](int i) {
            return QVector3D(face[i].toFloat(), face[i + 1].toFloat(), face[i + 2].toFloat());
        };
        auto a = point(3), b = point(6), c = point(9);
        auto u = b - a, v = c - a, normal = QVector3D::crossProduct(u, v);
        if (normal.z() >= -1e-6f)
            continue;
        auto shade =
            std::clamp(.65f + .45f * QVector3D::dotProduct(normal.normalized(), light), .48f, 1.1f);
        auto color = QColor(face[1].toString()).lighter(qRound(100 * shade));
        color.setAlpha(transparent ? 112 : 255);
        auto minX = std::max(0, qFloor(std::min({a.x(), b.x(), c.x()})));
        auto minY = std::max(0, qFloor(std::min({a.y(), b.y(), c.y()})));
        auto maxX = std::min(w, qCeil(std::max({a.x(), b.x(), c.x()})));
        auto maxY = std::min(h, qCeil(std::max({a.y(), b.y(), c.y()})));
        for (int y = minY; y < maxY; ++y) {
            auto line = reinterpret_cast<QRgb*>(image.scanLine(y));
            for (int x = minX; x < maxX; ++x) {
                float dx = x + .5f - a.x(), dy = y + .5f - a.y();
                float s = (dx * v.y() - dy * v.x()) / normal.z(),
                      t = (dy * u.x() - dx * u.y()) / normal.z();
                if (s < -.00001f || t < -.00001f || s + t > 1.00001f)
                    continue;
                float z = a.z() + u.z() * s + v.z() * t;
                int i = y * w + x;
                if (transparent && id != ids[i] && z < behind[i]) {
                    behind[i] = std::max(z, depth[i]);
                    under[i] = z < depth[i] ? line[x] : color.rgba();
                }
                if (z >= depth[i])
                    continue;
                depth[i] = z;
                line[x] = color.rgba();
                ids[i] = id;
            }
        }
    }
    for (int y = 1; y < h - 1; ++y) {
        auto line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 1; x < w - 1; ++x) {
            int i = y * w + x, id = ids[i];
            if (transparent && under[i]) {
                auto a = line[x], b = under[i];
                line[x] = qRgba((2 * qRed(a) + qRed(b)) / 3, (2 * qGreen(a) + qGreen(b)) / 3,
                                (2 * qBlue(a) + qBlue(b)) / 3, 180);
            }
            if (id >= 0 &&
                (ids[i - 1] != id || ids[i + 1] != id || ids[i - w] != id || ids[i + w] != id))
                line[x] = outlines[id];
        }
    }
    update();
}
} // namespace thickmarks
