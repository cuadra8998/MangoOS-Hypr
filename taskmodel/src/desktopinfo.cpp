// SPDX-License-Identifier: GPL-3.0-or-later
#include "desktopinfo.h"
#include "hypripc.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

VirtualDesktopInfo::VirtualDesktopInfo(QObject *parent)
    : QObject(parent)
{
    auto *ipc = HyprIpc::instance();
    connect(ipc, &HyprIpc::workspacesChanged, this, &VirtualDesktopInfo::refresh);
    refresh();
}

void VirtualDesktopInfo::refresh()
{
    auto *ipc = HyprIpc::instance();

    QVariantList ids;
    QStringList names;

    const QJsonArray workspaces = ipc->requestJson(QStringLiteral("workspaces"));
    for (const QJsonValue &value : workspaces) {
        const QJsonObject o = value.toObject();
        const int id = o.value(QStringLiteral("id")).toInt();
        // Special workspaces (including the one the dock parks minimised
        // windows on) are not desktops the user switches between.
        if (id < 0) {
            continue;
        }
        ids.append(id);
        const QString name = o.value(QStringLiteral("name")).toString();
        names.append(name.isEmpty() ? QString::number(id) : name);
    }

    // Hyprland creates workspaces lazily, so an empty list still means "one".
    if (ids.isEmpty()) {
        ids.append(1);
        names.append(QStringLiteral("1"));
    }

    const bool desktopsDiffer = (ids != m_ids || names != m_names);
    m_ids = ids;
    m_names = names;

    const QJsonObject active =
        QJsonDocument::fromJson(ipc->request(QStringLiteral("j/activeworkspace"))).object();
    const QVariant current = active.value(QStringLiteral("id")).toInt(1);

    if (desktopsDiffer) {
        Q_EMIT desktopsChanged();
    }
    if (current != m_currentDesktop) {
        m_currentDesktop = current;
        Q_EMIT currentDesktopChanged();
    }
}

void ScreencastingRequest::setUuid(const QString &uuid)
{
    if (m_uuid == uuid) {
        return;
    }
    m_uuid = uuid;
    Q_EMIT uuidChanged();
    // No stream is started yet; nodeId stays 0 and the dock shows the icon.
}
