// SPDX-License-Identifier: GPL-3.0-or-later
#include "controlglass.h"

#include <QVariantMap>

ControlGlass::ControlGlass(QObject *parent)
    : QObject(parent)
{
    m_applyTimer.setSingleShot(true);
    m_applyTimer.setInterval(0);   // next event loop pass
    connect(&m_applyTimer, &QTimer::timeout, this, &ControlGlass::applyMask);
}

void ControlGlass::setWindow(QQuickWindow *window)
{
    if (m_window == window) {
        return;
    }
    m_window = window;
    Q_EMIT windowChanged();
    m_applyTimer.start();
}

void ControlGlass::setMaskWindow(bool mask)
{
    if (m_maskWindow == mask) {
        return;
    }
    m_maskWindow = mask;
    Q_EMIT maskWindowChanged();
    m_applyTimer.start();
}

void ControlGlass::setSurfaces(const QVariantList &surfaces)
{
    if (m_surfaces == surfaces) {
        return;
    }
    m_surfaces = surfaces;
    Q_EMIT surfacesChanged();
    m_applyTimer.start();
}

void ControlGlass::applyMask()
{
    if (!m_window) {
        return;
    }

    // maskWindow: false means "take the whole window", which is what the
    // Finder's QuickLook and the settings windows want — they are ordinary
    // windows, not screen-wide layer surfaces.
    if (!m_maskWindow) {
        m_window->setMask(QRegion());
        return;
    }

    QRegion region;
    for (const QVariant &entry : std::as_const(m_surfaces)) {
        const QVariantMap s = entry.toMap();
        const int x = s.value(QStringLiteral("x")).toInt();
        const int y = s.value(QStringLiteral("y")).toInt();
        const int w = s.value(QStringLiteral("width")).toInt();
        const int h = s.value(QStringLiteral("height")).toInt();
        if (w <= 0 || h <= 0) {
            continue;
        }

        // Rounded corners matter here: the dock's corners must not take clicks
        // that belong to the window behind it.
        const int r = qBound(0, s.value(QStringLiteral("radius")).toInt(),
                             qMin(w, h) / 2);
        if (r > 0) {
            const int d = 2 * r;
            region += QRect(x + r, y, w - d, h);          // vertical bar
            region += QRect(x, y + r, w, h - d);          // horizontal bar
            region += QRegion(x, y, d, d, QRegion::Ellipse);                  // top left
            region += QRegion(x + w - d, y, d, d, QRegion::Ellipse);          // top right
            region += QRegion(x, y + h - d, d, d, QRegion::Ellipse);          // bottom left
            region += QRegion(x + w - d, y + h - d, d, d, QRegion::Ellipse);  // bottom right
        } else {
            region += QRect(x, y, w, h);
        }
    }

    // An empty region would make the surface click-through entirely; Qt treats
    // a null QRegion as "no mask", so guard the difference explicitly.
    m_window->setMask(region.isEmpty() ? QRegion(0, 0, 0, 0) : region);
}
