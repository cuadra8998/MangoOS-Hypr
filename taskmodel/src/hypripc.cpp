// SPDX-License-Identifier: GPL-3.0-or-later
#include "hypripc.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QProcessEnvironment>
#include <QTimer>

#include <unistd.h>

HyprIpc *HyprIpc::instance()
{
    static HyprIpc *self = new HyprIpc(QCoreApplication::instance());
    return self;
}

HyprIpc::HyprIpc(QObject *parent)
    : QObject(parent)
{
    const auto env = QProcessEnvironment::systemEnvironment();
    m_signature = env.value(QStringLiteral("HYPRLAND_INSTANCE_SIGNATURE"));
    m_runtimeDir = env.value(QStringLiteral("XDG_RUNTIME_DIR"));
    if (m_runtimeDir.isEmpty()) {
        m_runtimeDir = QStringLiteral("/run/user/%1").arg(::getuid());
    }
    if (available()) {
        connectEvents();
    }
}

QString HyprIpc::socketPath(const char *name) const
{
    return QStringLiteral("%1/hypr/%2/%3")
        .arg(m_runtimeDir, m_signature, QString::fromLatin1(name));
}

void HyprIpc::connectEvents()
{
    m_events = new QLocalSocket(this);
    connect(m_events, &QLocalSocket::readyRead, this, &HyprIpc::onEventData);
    connect(m_events, &QLocalSocket::disconnected, this, &HyprIpc::onEventDisconnected);
    m_events->connectToServer(socketPath(".socket2.sock"));
}

void HyprIpc::onEventDisconnected()
{
    // Hyprland restarted or the socket dropped; retry rather than going deaf.
    QTimer::singleShot(1000, this, [this] {
        if (m_events && m_events->state() == QLocalSocket::UnconnectedState) {
            m_events->connectToServer(socketPath(".socket2.sock"));
        }
    });
}

void HyprIpc::onEventData()
{
    m_buffer.append(m_events->readAll());

    int nl;
    while ((nl = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(nl);
        m_buffer.remove(0, nl + 1);

        // Events look like "openwindow>>address,workspace,class,title".
        const int sep = line.indexOf(">>");
        const QByteArray name = sep >= 0 ? line.left(sep) : line;

        // Rather than patching the model per event, flag what changed and let
        // it re-query. A full `clients` query is a single cheap round trip,
        // and this keeps the model impossible to desynchronise.
        if (name == "openwindow" || name == "closewindow" || name == "movewindow"
            || name == "windowtitle" || name == "windowtitlev2"
            || name == "fullscreen" || name == "changefloatingmode"
            || name == "pin" || name == "minimize" || name == "openlayer"
            || name == "closelayer" || name == "movewindowv2") {
            Q_EMIT windowsChanged();
        } else if (name == "activewindow" || name == "activewindowv2") {
            Q_EMIT activeWindowChanged();
            Q_EMIT windowsChanged();
        } else if (name == "workspace" || name == "workspacev2"
                   || name == "createworkspace" || name == "createworkspacev2"
                   || name == "destroyworkspace" || name == "destroyworkspacev2"
                   || name == "moveworkspace" || name == "moveworkspacev2"
                   || name == "renameworkspace" || name == "focusedmon") {
            Q_EMIT workspacesChanged();
            Q_EMIT windowsChanged();
        }
    }
}

QByteArray HyprIpc::request(const QString &command) const
{
    if (!available()) {
        return {};
    }

    QLocalSocket sock;
    sock.connectToServer(socketPath(".socket.sock"));
    if (!sock.waitForConnected(200)) {
        return {};
    }

    sock.write(command.toUtf8());
    if (!sock.waitForBytesWritten(200)) {
        return {};
    }

    QByteArray reply;
    // Hyprland closes the socket when the reply is complete.
    while (sock.state() == QLocalSocket::ConnectedState) {
        if (!sock.waitForReadyRead(200)) {
            break;
        }
        reply.append(sock.readAll());
    }
    reply.append(sock.readAll());
    return reply;
}

QJsonArray HyprIpc::requestJson(const QString &command) const
{
    const QByteArray raw = request(QStringLiteral("j/") + command);
    if (raw.isEmpty()) {
        return {};
    }
    return QJsonDocument::fromJson(raw).array();
}

void HyprIpc::dispatch(const QString &verb, const QString &args) const
{
    const QString cmd = args.isEmpty()
        ? QStringLiteral("dispatch %1").arg(verb)
        : QStringLiteral("dispatch %1 %2").arg(verb, args);
    request(cmd);
}
