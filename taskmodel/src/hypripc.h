// SPDX-License-Identifier: GPL-3.0-or-later
// Hyprland's IPC, wrapped.
//
// Two sockets live under $XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE:
//   .socket.sock   request/response — write a command, read the reply, done.
//   .socket2.sock  a line-per-event stream we stay subscribed to.
//
// Why IPC rather than a Wayland protocol: KWin speaks
// org_kde_plasma_window_management and Hyprland speaks the wlroots
// foreign-toplevel protocols, so the dock's model had to be replaced either
// way. Hyprland's IPC gives windows AND workspaces from one source, carries
// fields the protocols do not (floating, fullscreen state, geometry, the
// workspace a window is on), and sidesteps the single-client limitation that
// both foreign-toplevel protocols have.
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>
#include <QString>

class HyprIpc : public QObject
{
    Q_OBJECT

public:
    static HyprIpc *instance();

    // True when Hyprland is actually running; everything else no-ops if not.
    bool available() const { return !m_signature.isEmpty(); }

    // Synchronous request on .socket.sock. Short-lived and cheap: Hyprland
    // answers immediately, and the dock only calls this on events, not per
    // frame.
    QByteArray request(const QString &command) const;
    QJsonArray requestJson(const QString &command) const;

    // Fire-and-forget dispatch, e.g. dispatch("closewindow", "address:0x…").
    void dispatch(const QString &verb, const QString &args = QString()) const;

Q_SIGNALS:
    // Anything that could have changed the window list.
    void windowsChanged();
    // Anything that could have changed workspaces or the active one.
    void workspacesChanged();
    void activeWindowChanged();

private Q_SLOTS:
    void onEventData();
    void onEventDisconnected();

private:
    explicit HyprIpc(QObject *parent = nullptr);

    QString socketPath(const char *name) const;
    void connectEvents();

    QString m_signature;
    QString m_runtimeDir;
    QLocalSocket *m_events = nullptr;
    QByteArray m_buffer;
};
