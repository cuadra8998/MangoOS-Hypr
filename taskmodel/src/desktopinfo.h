// SPDX-License-Identifier: GPL-3.0-or-later
// The remaining org.kde.taskmanager types the MangoOS dock imports.
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QStringList>
#include <QVariantList>

// Plasma's virtual desktops; Hyprland's workspaces.
class VirtualDesktopInfo : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVariant currentDesktop READ currentDesktop NOTIFY currentDesktopChanged)
    Q_PROPERTY(QVariantList desktopIds READ desktopIds NOTIFY desktopsChanged)
    Q_PROPERTY(QStringList desktopNames READ desktopNames NOTIFY desktopsChanged)
    Q_PROPERTY(int numberOfDesktops READ numberOfDesktops NOTIFY desktopsChanged)

public:
    explicit VirtualDesktopInfo(QObject *parent = nullptr);

    QVariant currentDesktop() const { return m_currentDesktop; }
    QVariantList desktopIds() const { return m_ids; }
    QStringList desktopNames() const { return m_names; }
    int numberOfDesktops() const { return m_ids.count(); }

Q_SIGNALS:
    void currentDesktopChanged();
    void desktopsChanged();

private Q_SLOTS:
    void refresh();

private:
    QVariant m_currentDesktop;
    QVariantList m_ids;
    QStringList m_names;
};

// Plasma Activities have no Hyprland equivalent. The dock reads
// `activityInfo.currentActivity` and passes it to TasksModel, which ignores
// it; this exists so that binding resolves.
class ActivityInfo : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString currentActivity READ currentActivity CONSTANT)
    Q_PROPERTY(int numberOfRunningActivities READ numberOfRunningActivities CONSTANT)

public:
    explicit ActivityInfo(QObject *parent = nullptr) : QObject(parent) {}

    QString currentActivity() const { return QStringLiteral("hyprland"); }
    int numberOfRunningActivities() const { return 1; }
};

// kpipewire's ScreencastingRequest, as far as the dock needs it.
//
// On Plasma this asks KWin to start a PipeWire stream of one window so the
// dock can draw a live preview. Hyprland exposes window capture through
// hyprland-toplevel-export-v1 (via xdg-desktop-portal-hyprland) instead, which
// needs a different handshake. Until that is wired up, nodeId stays 0 and the
// dock's Loader falls back to the app icon — see Main.qml's `sourceComponent`.
class ScreencastingRequest : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString uuid READ uuid WRITE setUuid NOTIFY uuidChanged)
    Q_PROPERTY(quint32 nodeId READ nodeId NOTIFY nodeIdChanged)

public:
    explicit ScreencastingRequest(QObject *parent = nullptr) : QObject(parent) {}

    QString uuid() const { return m_uuid; }
    void setUuid(const QString &uuid);
    quint32 nodeId() const { return 0; }

Q_SIGNALS:
    void uuidChanged();
    void nodeIdChanged();

private:
    QString m_uuid;
};
