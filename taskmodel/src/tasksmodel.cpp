// SPDX-License-Identifier: GPL-3.0-or-later
#include "tasksmodel.h"
#include "hypripc.h"

#include <KService>

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>

namespace
{
// The workspace the dock parks "minimised" windows on. Hyprland has no
// minimised state, so this is the convention; hyprland.conf's Super+M binding
// uses the same name.
const QString kMinimisedWorkspace = QStringLiteral("special:minimised");

// Top-level rows use an invalid internalId; children carry parent row + 1 so
// that 0 stays free for "this is a top-level index".
constexpr quintptr kTopLevel = 0;
}

TasksModel::TasksModel(QObject *parent)
    : QAbstractItemModel(parent)
{
    // Hyprland can emit a burst of events for one user action (close a window:
    // closewindow, activewindow, windowtitle). Coalesce them into one refresh
    // rather than rebuilding the model three times.
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(16);
    connect(&m_refreshTimer, &QTimer::timeout, this, &TasksModel::refresh);

    auto *ipc = HyprIpc::instance();
    connect(ipc, &HyprIpc::windowsChanged, this, &TasksModel::scheduleRefresh);
    connect(ipc, &HyprIpc::workspacesChanged, this, &TasksModel::scheduleRefresh);

    loadLaunchers();
    refresh();
}

void TasksModel::scheduleRefresh()
{
    if (!m_refreshTimer.isActive()) {
        m_refreshTimer.start();
    }
}

// --- Querying Hyprland -------------------------------------------------

QVector<TasksModel::Window> TasksModel::queryWindows() const
{
    QVector<Window> windows;
    const QJsonArray clients = HyprIpc::instance()->requestJson(QStringLiteral("clients"));
    windows.reserve(clients.size());

    for (const QJsonValue &value : clients) {
        const QJsonObject o = value.toObject();

        Window w;
        w.address = o.value(QStringLiteral("address")).toString();
        // initialClass is the stable one: apps that rewrite `class` at runtime
        // would otherwise jump between dock entries.
        w.appId = o.value(QStringLiteral("initialClass")).toString();
        if (w.appId.isEmpty()) {
            w.appId = o.value(QStringLiteral("class")).toString();
        }
        w.title = o.value(QStringLiteral("title")).toString();

        const QJsonObject ws = o.value(QStringLiteral("workspace")).toObject();
        w.workspaceId = ws.value(QStringLiteral("id")).toInt();
        w.workspaceName = ws.value(QStringLiteral("name")).toString();

        w.minimized = (w.workspaceName == kMinimisedWorkspace);
        w.fullScreen = o.value(QStringLiteral("fullscreen")).toInt() > 0;
        // Hyprland has no "maximized" per se; a fullscreen mode of 1 is
        // maximise-like, 2 is true fullscreen.
        w.maximized = o.value(QStringLiteral("fullscreen")).toInt() == 1;
        w.keepAbove = o.value(QStringLiteral("pinned")).toBool();
        w.urgent = o.value(QStringLiteral("urgent")).toBool();

        const QJsonArray at = o.value(QStringLiteral("at")).toArray();
        const QJsonArray size = o.value(QStringLiteral("size")).toArray();
        if (at.size() == 2 && size.size() == 2) {
            w.geometry = QRect(at.at(0).toInt(), at.at(1).toInt(),
                               size.at(0).toInt(), size.at(1).toInt());
        }

        if (!w.address.isEmpty() && !w.appId.isEmpty()) {
            windows.append(w);
        }
    }

    // Mark the focused window.
    const QByteArray activeRaw =
        HyprIpc::instance()->request(QStringLiteral("j/activewindow"));
    const QJsonObject active =
        QJsonDocument::fromJson(activeRaw).object();
    const QString activeAddress = active.value(QStringLiteral("address")).toString();
    for (Window &w : windows) {
        w.active = (!activeAddress.isEmpty() && w.address == activeAddress);
    }

    return windows;
}

void TasksModel::resolveApp(Entry &entry) const
{
    const auto cached = m_appCache.constFind(entry.appId);
    if (cached != m_appCache.constEnd() && cached->size() == 3) {
        entry.appName = cached->at(0);
        entry.genericName = cached->at(1);
        entry.iconName = cached->at(2);
        return;
    }

    KService::Ptr service;
    // Hyprland's class is usually the desktop file's basename, sometimes its
    // StartupWMClass. Try the obvious lookups in order.
    for (const QString &candidate : {entry.appId,
                                     entry.appId + QStringLiteral(".desktop"),
                                     entry.appId.toLower() + QStringLiteral(".desktop")}) {
        service = KService::serviceByDesktopName(
            QFileInfo(candidate).completeBaseName());
        if (service) {
            break;
        }
    }
    if (!service) {
        service = KService::serviceByDesktopName(entry.appId.section(QLatin1Char('.'), -1));
    }

    if (service) {
        entry.appName = service->name();
        entry.genericName = service->genericName();
        entry.iconName = service->icon();
        if (entry.launcherUrl.isEmpty()) {
            entry.launcherUrl =
                QStringLiteral("applications:") + service->storageId();
        }
    } else {
        // No desktop entry: show the class, capitalised, with a generic icon.
        entry.appName = entry.appId;
        if (!entry.appName.isEmpty()) {
            entry.appName[0] = entry.appName[0].toUpper();
        }
        entry.iconName = QStringLiteral("application-x-executable");
    }

    m_appCache.insert(entry.appId,
                      {entry.appName, entry.genericName, entry.iconName});
}

void TasksModel::refresh()
{
    const QVector<Window> windows = queryWindows();

    // Group windows by app id.
    QHash<QString, QVector<Window>> byApp;
    for (const Window &w : windows) {
        byApp[w.appId].append(w);
    }

    QVector<Entry> entries;

    // Pinned launchers come first and keep their order, as on macOS.
    for (const QString &url : std::as_const(m_launchers)) {
        Entry e;
        e.launcherUrl = url;
        e.appId = appIdFromLauncherUrl(url);
        e.windows = byApp.take(e.appId);
        resolveApp(e);
        entries.append(e);
    }

    // Then everything running but not pinned, in manual order where we have
    // one, alphabetical otherwise.
    QStringList running = byApp.keys();
    std::sort(running.begin(), running.end(), [this](const QString &a, const QString &b) {
        const int ia = m_manualOrder.indexOf(a);
        const int ib = m_manualOrder.indexOf(b);
        if (ia >= 0 && ib >= 0) return ia < ib;
        if (ia >= 0) return true;
        if (ib >= 0) return false;
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });

    for (const QString &appId : std::as_const(running)) {
        Entry e;
        e.appId = appId;
        e.windows = byApp.value(appId);
        resolveApp(e);
        entries.append(e);
    }

    // A full reset is the honest thing here: entries can appear, disappear and
    // reorder in one event, and the dock animates from its own delegate state
    // rather than from model change signals.
    beginResetModel();
    m_entries = entries;
    endResetModel();
    Q_EMIT countChanged();
}

// --- QAbstractItemModel ------------------------------------------------

QModelIndex TasksModel::index(int row, int column, const QModelIndex &parent) const
{
    if (column != 0 || row < 0) {
        return {};
    }

    if (!parent.isValid()) {
        return row < m_entries.count() ? createIndex(row, 0, kTopLevel) : QModelIndex();
    }

    // One level of children only: windows under their app.
    if (parent.internalId() != kTopLevel) {
        return {};
    }
    const int parentRow = parent.row();
    if (parentRow >= m_entries.count()
        || row >= m_entries.at(parentRow).windows.count()) {
        return {};
    }
    return createIndex(row, 0, static_cast<quintptr>(parentRow + 1));
}

QModelIndex TasksModel::parent(const QModelIndex &child) const
{
    if (!child.isValid() || child.internalId() == kTopLevel) {
        return {};
    }
    return createIndex(static_cast<int>(child.internalId()) - 1, 0, kTopLevel);
}

int TasksModel::rowCount(const QModelIndex &parent) const
{
    if (!parent.isValid()) {
        return m_entries.count();
    }
    if (parent.internalId() != kTopLevel) {
        return 0;   // windows have no children
    }
    if (m_groupMode != GroupApplications) {
        return 0;
    }
    const int row = parent.row();
    if (row >= m_entries.count()) {
        return 0;
    }
    // The dock treats a single-window entry as ungrouped, so report the real
    // count and let it decide.
    return m_entries.at(row).windows.count();
}

int TasksModel::columnCount(const QModelIndex &) const
{
    return 1;
}

QHash<int, QByteArray> TasksModel::roleNames() const
{
    return {
        {Qt::DisplayRole, "display"},
        {Qt::DecorationRole, "decoration"},
        {AppId, "AppId"},
        {AppName, "AppName"},
        {GenericName, "GenericName"},
        {LauncherUrl, "LauncherUrl"},
        {LauncherUrlWithoutIcon, "LauncherUrlWithoutIcon"},
        {IsWindow, "IsWindow"},
        {IsStartup, "IsStartup"},
        {IsLauncher, "IsLauncher"},
        {IsActive, "IsActive"},
        {IsMinimized, "IsMinimized"},
        {IsMaximized, "IsMaximized"},
        {IsFullScreen, "IsFullScreen"},
        {IsKeepAbove, "IsKeepAbove"},
        {IsKeepBelow, "IsKeepBelow"},
        {IsDemandingAttention, "IsDemandingAttention"},
        {ChildCount, "ChildCount"},
        {Geometry, "Geometry"},
        {WinIdList, "WinIdList"},
    };
}

QVariant TasksModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid()) {
        return {};
    }

    // A child row: one specific window.
    if (index.internalId() != kTopLevel) {
        const int parentRow = static_cast<int>(index.internalId()) - 1;
        if (parentRow >= m_entries.count()) {
            return {};
        }
        const Entry &entry = m_entries.at(parentRow);
        if (index.row() >= entry.windows.count()) {
            return {};
        }
        const Window &w = entry.windows.at(index.row());

        switch (role) {
        case Qt::DisplayRole:          return w.title;
        case Qt::DecorationRole:       return entry.iconName;
        case AppId:                    return w.appId;
        case AppName:                  return entry.appName;
        case GenericName:              return entry.genericName;
        case LauncherUrl:
        case LauncherUrlWithoutIcon:   return entry.launcherUrl;
        case IsWindow:                 return true;
        case IsLauncher:               return false;
        case IsStartup:                return false;
        case IsActive:                 return w.active;
        case IsMinimized:              return w.minimized;
        case IsMaximized:              return w.maximized;
        case IsFullScreen:             return w.fullScreen;
        case IsKeepAbove:              return w.keepAbove;
        case IsKeepBelow:              return false;
        case IsDemandingAttention:     return w.urgent;
        case ChildCount:               return 0;
        case Geometry:                 return w.geometry;
        case WinIdList:                return QVariantList{w.address};
        default:                       return {};
        }
    }

    // A top-level row: an app, pinned and/or running.
    if (index.row() >= m_entries.count()) {
        return {};
    }
    const Entry &entry = m_entries.at(index.row());
    const bool running = !entry.windows.isEmpty();
    // When grouped, the entry reports the first window's state; the dock only
    // shows one indicator per app.
    const Window *first = running ? &entry.windows.first() : nullptr;

    switch (role) {
    case Qt::DisplayRole:
        return running && entry.windows.count() == 1 ? first->title : entry.appName;
    case Qt::DecorationRole:       return entry.iconName;
    case AppId:                    return entry.appId;
    case AppName:                  return entry.appName;
    case GenericName:              return entry.genericName;
    case LauncherUrl:
    case LauncherUrlWithoutIcon:   return entry.launcherUrl;
    case IsWindow:                 return running;
    case IsLauncher:               return !running;
    case IsStartup:                return false;
    case IsActive:
        return std::any_of(entry.windows.cbegin(), entry.windows.cend(),
                           [](const Window &w) { return w.active; });
    case IsMinimized:
        // Grouped: minimised only when every window is.
        return running && std::all_of(entry.windows.cbegin(), entry.windows.cend(),
                                      [](const Window &w) { return w.minimized; });
    case IsMaximized:              return first && first->maximized;
    case IsFullScreen:             return first && first->fullScreen;
    case IsKeepAbove:              return first && first->keepAbove;
    case IsKeepBelow:              return false;
    case IsDemandingAttention:
        return std::any_of(entry.windows.cbegin(), entry.windows.cend(),
                           [](const Window &w) { return w.urgent; });
    case ChildCount:               return entry.windows.count();
    case Geometry:                 return first ? first->geometry : QRect();
    case WinIdList: {
        QVariantList ids;
        for (const Window &w : entry.windows) {
            ids.append(w.address);
        }
        return ids;
    }
    default:
        return {};
    }
}

// --- Properties -----------------------------------------------------

void TasksModel::setGroupMode(int mode)
{
    if (m_groupMode == mode) {
        return;
    }
    m_groupMode = mode;
    Q_EMIT groupModeChanged();
    refresh();
}

void TasksModel::setSortMode(int mode)
{
    if (m_sortMode == mode) {
        return;
    }
    m_sortMode = mode;
    Q_EMIT sortModeChanged();
    refresh();
}

void TasksModel::setActivity(const QString &activity)
{
    // Accepted and ignored: Hyprland has no activities.
    if (m_activity == activity) {
        return;
    }
    m_activity = activity;
    Q_EMIT activityChanged();
}

void TasksModel::setVirtualDesktop(const QVariant &desktop)
{
    if (m_virtualDesktop == desktop) {
        return;
    }
    m_virtualDesktop = desktop;
    Q_EMIT virtualDesktopChanged();
    // The dock shows every window regardless of workspace, as macOS's dock
    // does, so this does not filter anything.
}

void TasksModel::setLauncherList(const QStringList &launchers)
{
    if (m_launchers == launchers) {
        return;
    }
    m_launchers = launchers;
    saveLaunchers();
    Q_EMIT launcherListChanged();
    refresh();
}

// --- Index helpers ------------------------------------------------------

QModelIndex TasksModel::makeModelIndex(int row, int childRow) const
{
    if (childRow < 0) {
        return index(row, 0);
    }
    return index(childRow, 0, index(row, 0));
}

const TasksModel::Window *TasksModel::windowFor(const QModelIndex &idx) const
{
    if (!idx.isValid()) {
        return nullptr;
    }
    if (idx.internalId() != kTopLevel) {
        const int parentRow = static_cast<int>(idx.internalId()) - 1;
        if (parentRow >= m_entries.count()) {
            return nullptr;
        }
        const Entry &e = m_entries.at(parentRow);
        return idx.row() < e.windows.count() ? &e.windows.at(idx.row()) : nullptr;
    }
    if (idx.row() >= m_entries.count()) {
        return nullptr;
    }
    const Entry &e = m_entries.at(idx.row());
    return e.windows.isEmpty() ? nullptr : &e.windows.first();
}

TasksModel::Entry *TasksModel::entryFor(const QModelIndex &idx)
{
    if (!idx.isValid()) {
        return nullptr;
    }
    const int row = idx.internalId() == kTopLevel
        ? idx.row()
        : static_cast<int>(idx.internalId()) - 1;
    return row < m_entries.count() ? &m_entries[row] : nullptr;
}

// --- Window actions ------------------------------------------------------

void TasksModel::requestActivate(const QModelIndex &idx)
{
    auto *ipc = HyprIpc::instance();
    const Window *w = windowFor(idx);

    if (!w) {
        // Nothing running: launch it.
        requestNewInstance(idx);
        return;
    }

    const QString target = QStringLiteral("address:%1").arg(w->address);

    // Restoring from our "minimised" workspace has to happen before focus,
    // or Hyprland focuses a window that is not on any visible workspace.
    if (w->minimized) {
        ipc->dispatch(QStringLiteral("movetoworkspace"),
                      QStringLiteral("+0,%1").arg(target));
    }
    ipc->dispatch(QStringLiteral("focuswindow"), target);
}

void TasksModel::requestNewInstance(const QModelIndex &idx)
{
    Entry *entry = entryFor(idx);
    if (!entry) {
        return;
    }

    QString storageId = entry->launcherUrl;
    storageId.remove(QStringLiteral("applications:"));
    if (storageId.isEmpty()) {
        storageId = entry->appId + QStringLiteral(".desktop");
    }

    KService::Ptr service = KService::serviceByStorageId(storageId);
    if (!service) {
        service = KService::serviceByDesktopName(
            QFileInfo(storageId).completeBaseName());
    }
    if (service) {
        HyprIpc::instance()->dispatch(
            QStringLiteral("exec"),
            service->exec().remove(QRegularExpression(QStringLiteral("%[fFuUdDnNickvm]"))).trimmed());
    }
}

void TasksModel::requestClose(const QModelIndex &idx)
{
    auto *ipc = HyprIpc::instance();
    Entry *entry = entryFor(idx);
    if (!entry) {
        return;
    }

    // "Quit All Windows" on a grouped entry closes every window; a child row
    // closes just that one.
    if (idx.internalId() == kTopLevel) {
        for (const Window &w : std::as_const(entry->windows)) {
            ipc->dispatch(QStringLiteral("closewindow"),
                          QStringLiteral("address:%1").arg(w.address));
        }
    } else if (const Window *w = windowFor(idx)) {
        ipc->dispatch(QStringLiteral("closewindow"),
                      QStringLiteral("address:%1").arg(w->address));
    }
}

void TasksModel::requestToggleMinimized(const QModelIndex &idx)
{
    auto *ipc = HyprIpc::instance();
    Entry *entry = entryFor(idx);
    if (!entry) {
        return;
    }

    QVector<Window> targets;
    if (idx.internalId() == kTopLevel) {
        targets = entry->windows;
    } else if (const Window *w = windowFor(idx)) {
        targets.append(*w);
    }

    for (const Window &w : std::as_const(targets)) {
        const QString target = QStringLiteral("address:%1").arg(w.address);
        if (w.minimized) {
            // Back to the workspace it is on now, i.e. the current one.
            ipc->dispatch(QStringLiteral("movetoworkspace"),
                          QStringLiteral("+0,%1").arg(target));
            ipc->dispatch(QStringLiteral("focuswindow"), target);
        } else {
            ipc->dispatch(QStringLiteral("movetoworkspacesilent"),
                          QStringLiteral("%1,%2").arg(kMinimisedWorkspace, target));
        }
    }
}

void TasksModel::requestToggleMaximized(const QModelIndex &idx)
{
    if (const Window *w = windowFor(idx)) {
        HyprIpc::instance()->dispatch(QStringLiteral("focuswindow"),
                                      QStringLiteral("address:%1").arg(w->address));
        // fullscreen 1 is Hyprland's maximise.
        HyprIpc::instance()->dispatch(QStringLiteral("fullscreen"), QStringLiteral("1"));
    }
}

void TasksModel::requestToggleFullScreen(const QModelIndex &idx)
{
    if (const Window *w = windowFor(idx)) {
        HyprIpc::instance()->dispatch(QStringLiteral("focuswindow"),
                                      QStringLiteral("address:%1").arg(w->address));
        HyprIpc::instance()->dispatch(QStringLiteral("fullscreen"), QStringLiteral("0"));
    }
}

void TasksModel::requestToggleKeepAbove(const QModelIndex &idx)
{
    if (const Window *w = windowFor(idx)) {
        // Hyprland's "pin" keeps a floating window above, on every workspace.
        HyprIpc::instance()->dispatch(QStringLiteral("pin"),
                                      QStringLiteral("address:%1").arg(w->address));
    }
}

void TasksModel::requestToggleKeepBelow(const QModelIndex &)
{
    // No Hyprland equivalent. The dock greys the entry out via IsKeepBelow,
    // which is always false.
}

void TasksModel::requestMove(const QModelIndex &idx)
{
    if (const Window *w = windowFor(idx)) {
        const QString target = QStringLiteral("address:%1").arg(w->address);
        HyprIpc::instance()->dispatch(QStringLiteral("setfloating"), target);
        HyprIpc::instance()->dispatch(QStringLiteral("focuswindow"), target);
    }
}

void TasksModel::requestResize(const QModelIndex &idx)
{
    requestMove(idx);   // same affordance on Hyprland: float it, then drag
}

void TasksModel::requestVirtualDesktops(const QModelIndex &idx, const QVariantList &desktops)
{
    const Window *w = windowFor(idx);
    if (!w) {
        return;
    }
    const QString target = QStringLiteral("address:%1").arg(w->address);

    if (desktops.isEmpty()) {
        // "All Desktops" → pin it, which is Hyprland's sticky.
        HyprIpc::instance()->dispatch(QStringLiteral("pin"), target);
        return;
    }
    HyprIpc::instance()->dispatch(
        QStringLiteral("movetoworkspace"),
        QStringLiteral("%1,%2").arg(desktops.first().toString(), target));
}

void TasksModel::requestNewVirtualDesktop(const QModelIndex &idx)
{
    const Window *w = windowFor(idx);
    if (!w) {
        return;
    }
    // "emptynext" is Hyprland's "the next workspace with nothing on it".
    HyprIpc::instance()->dispatch(
        QStringLiteral("movetoworkspace"),
        QStringLiteral("emptynext,address:%1").arg(w->address));
}

void TasksModel::requestPublishDelegateGeometry(const QModelIndex &idx,
                                                const QRect &geometry,
                                                QObject *)
{
    // Plasma forwards this to KWin so the minimise effect knows where to
    // animate to. Hyprland has no such protocol, so it is recorded only —
    // which is also why the Genie effect could not be ported.
    if (const Window *w = windowFor(idx)) {
        m_delegateGeometry.insert(w->address, geometry);
    }
}

// --- Launchers ------------------------------------------------------------

QString TasksModel::normaliseLauncherUrl(const QString &url)
{
    if (url.startsWith(QStringLiteral("applications:"))) {
        return url;
    }
    if (url.endsWith(QStringLiteral(".desktop"))) {
        return QStringLiteral("applications:") + QFileInfo(url).fileName();
    }
    return url;
}

QString TasksModel::appIdFromLauncherUrl(const QString &url)
{
    QString id = url;
    id.remove(QStringLiteral("applications:"));
    id = QFileInfo(QUrl(id).path().isEmpty() ? id : QUrl(id).path()).fileName();
    if (id.endsWith(QStringLiteral(".desktop"))) {
        id.chop(8);
    }
    return id;
}

void TasksModel::requestAddLauncher(const QString &url)
{
    const QString normalised = normaliseLauncherUrl(url);
    if (normalised.isEmpty() || m_launchers.contains(normalised)) {
        return;
    }
    m_launchers.append(normalised);
    saveLaunchers();
    Q_EMIT launcherListChanged();
    refresh();
}

void TasksModel::requestRemoveLauncher(const QString &url)
{
    const QString normalised = normaliseLauncherUrl(url);
    if (m_launchers.removeAll(normalised) == 0) {
        return;
    }
    saveLaunchers();
    Q_EMIT launcherListChanged();
    refresh();
}

int TasksModel::launcherPosition(const QString &url) const
{
    return m_launchers.indexOf(normaliseLauncherUrl(url));
}

void TasksModel::syncLaunchers()
{
    saveLaunchers();
    Q_EMIT launcherListChanged();
}

void TasksModel::move(int from, int to)
{
    if (from == to || from < 0 || to < 0
        || from >= m_entries.count() || to >= m_entries.count()) {
        return;
    }

    // Reordering a pinned app reorders the launcher list; reordering a running
    // one is remembered in the manual order so it survives a refresh.
    const Entry moved = m_entries.at(from);
    if (!moved.launcherUrl.isEmpty()) {
        const int li = m_launchers.indexOf(moved.launcherUrl);
        if (li >= 0) {
            m_launchers.move(li, qBound(0, to, m_launchers.count() - 1));
            saveLaunchers();
            Q_EMIT launcherListChanged();
        }
    } else {
        m_manualOrder.removeAll(moved.appId);
        m_manualOrder.insert(qBound(0, to, m_manualOrder.count()), moved.appId);
    }

    beginResetModel();
    m_entries.move(from, to);
    endResetModel();
}

void TasksModel::loadLaunchers()
{
    QSettings settings(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
                           + QStringLiteral("/mangoos-dockrc"),
                       QSettings::IniFormat);
    m_launchers = settings.value(QStringLiteral("Dock/launchers")).toStringList();

    if (m_launchers.isEmpty()) {
        // First run: the MangoOS default dock.
        m_launchers = {
            QStringLiteral("applications:org.mangoos.Finder.desktop"),
            QStringLiteral("applications:firefox.desktop"),
            QStringLiteral("applications:kitty.desktop"),
            QStringLiteral("applications:steam.desktop"),
            QStringLiteral("applications:org.mangoos.SystemSettings.desktop"),
        };
    }
}

void TasksModel::saveLaunchers()
{
    QSettings settings(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
                           + QStringLiteral("/mangoos-dockrc"),
                       QSettings::IniFormat);
    settings.setValue(QStringLiteral("Dock/launchers"), m_launchers);
}
