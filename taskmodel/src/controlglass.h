// SPDX-License-Identifier: GPL-3.0-or-later
// A drop-in org.kde.mac.tahoe.launcher ControlGlass for Hyprland.
//
// COPYRIGHT AND PROVENANCE NOTICE
// The API reproduced here (window / maskWindow / surfaces, each surface being
// {x, y, width, height, radius, glass}) is that of ControlGlass from
//   https://github.com/lestercorderomurillo/macos-tahoe-liquid-kde   (GPL-3.0)
// which the MangoOS dock, Finder and System Settings all instantiate. This is
// a reimplementation of its behaviour against Hyprland; credit the source.
//
// What it does on each compositor:
//
//   Plasma    tells KWin's acrylic effect which regions to blur, and masks the
//             window so clicks outside those regions fall through.
//   Hyprland  the blur is the compositor's, declared per layer-shell namespace
//             by `layerrule = blur, …` in hyprland.conf — there is no
//             per-region blur API to call. So this class does the other half:
//             the input mask.
//
// The mask is not cosmetic. The MangoOS dock is a layer surface as wide as the
// screen with a small dock drawn in the middle of it; without a mask it would
// swallow every click along the bottom of the display.
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QRegion>
#include <QTimer>
#include <QVariantList>

class ControlGlass : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickWindow *window READ window WRITE setWindow NOTIFY windowChanged)
    Q_PROPERTY(bool maskWindow READ maskWindow WRITE setMaskWindow NOTIFY maskWindowChanged)
    Q_PROPERTY(QVariantList surfaces READ surfaces WRITE setSurfaces NOTIFY surfacesChanged)

public:
    explicit ControlGlass(QObject *parent = nullptr);

    QQuickWindow *window() const { return m_window; }
    void setWindow(QQuickWindow *window);

    bool maskWindow() const { return m_maskWindow; }
    void setMaskWindow(bool mask);

    QVariantList surfaces() const { return m_surfaces; }
    void setSurfaces(const QVariantList &surfaces);

Q_SIGNALS:
    void windowChanged();
    void maskWindowChanged();
    void surfacesChanged();

private Q_SLOTS:
    void applyMask();

private:
    QQuickWindow *m_window = nullptr;
    bool m_maskWindow = true;
    QVariantList m_surfaces;
    // The dock rewrites `surfaces` on every magnification frame; coalesce so
    // we set the input region once per frame at most.
    QTimer m_applyTimer;
};
