// SPDX-License-Identifier: GPL-3.0-or-later
// A drop-in replacement for libtaskmanager's TasksModel, backed by Hyprland.
//
// The MangoOS dock (apps/dock/qml/Main.qml) is written against
// org.kde.taskmanager. This class reimplements the slice of that API the dock
// actually uses, so the dock's QML needs no changes beyond the import
// resolving here instead of to Plasma.
//
// Two things differ from Plasma, both unavoidable:
//
//  * Minimise. Hyprland has no minimised state — it accepts a foreign-toplevel
//    set_minimized request and changes nothing. So "minimised" here means
//    "moved to the special:minimised workspace", which is what the dock's
//    keybind in hyprland.conf does too. Restoring moves it back.
//
//  * Activities. There is no Hyprland equivalent, so ActivityInfo is a stub
//    and the `activity` property is accepted and ignored.
#pragma once

#include <QAbstractItemModel>
#include <QHash>
#include <QQmlEngine>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVector>

class TasksModel : public QAbstractItemModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int groupMode READ groupMode WRITE setGroupMode NOTIFY groupModeChanged)
    Q_PROPERTY(int sortMode READ sortMode WRITE setSortMode NOTIFY sortModeChanged)
    Q_PROPERTY(QString activity READ activity WRITE setActivity NOTIFY activityChanged)
    Q_PROPERTY(QVariant virtualDesktop READ virtualDesktop WRITE setVirtualDesktop NOTIFY virtualDesktopChanged)
    Q_PROPERTY(QStringList launcherList READ launcherList WRITE setLauncherList NOTIFY launcherListChanged)
    Q_PROPERTY(int count READ rowCountTopLevel NOTIFY countChanged)

public:
    // Mirrors libtaskmanager's enums so the dock's QML compares equal.
    enum GroupMode {
        GroupDisabled = 0,
        GroupApplications = 1,
    };
    Q_ENUM(GroupMode)

    enum SortMode {
        SortDisabled = 0,
        SortManual = 1,
        SortAlpha = 2,
    };
    Q_ENUM(SortMode)

    // Role names as libtaskmanager publishes them, so `model.IsActive` and
    // friends keep working in the dock's delegates.
    enum Roles {
        AppId = Qt::UserRole + 1,
        AppName,
        GenericName,
        LauncherUrl,
        LauncherUrlWithoutIcon,
        IsWindow,
        IsStartup,
        IsLauncher,
        IsActive,
        IsMinimized,
        IsMaximized,
        IsFullScreen,
        IsKeepAbove,
        IsKeepBelow,
        IsDemandingAttention,
        ChildCount,
        Geometry,
        WinIdList,
    };
    Q_ENUM(Roles)

    explicit TasksModel(QObject *parent = nullptr);

    // --- QAbstractItemModel -------------------------------------------
    QModelIndex index(int row, int column, const QModelIndex &parent = {}) const override;
    QModelIndex parent(const QModelIndex &child) const override;
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int rowCountTopLevel() const { return m_entries.count(); }

    // --- Properties -----------------------------------------------------
    int groupMode() const { return m_groupMode; }
    void setGroupMode(int mode);
    int sortMode() const { return m_sortMode; }
    void setSortMode(int mode);
    QString activity() const { return m_activity; }
    void setActivity(const QString &activity);
    QVariant virtualDesktop() const { return m_virtualDesktop; }
    void setVirtualDesktop(const QVariant &desktop);
    QStringList launcherList() const { return m_launchers; }
    void setLauncherList(const QStringList &launchers);

    // --- The API the dock calls ------------------------------------------
    Q_INVOKABLE QModelIndex makeModelIndex(int row, int childRow = -1) const;

    Q_INVOKABLE void requestActivate(const QModelIndex &index);
    Q_INVOKABLE void requestNewInstance(const QModelIndex &index);
    Q_INVOKABLE void requestClose(const QModelIndex &index);
    Q_INVOKABLE void requestToggleMinimized(const QModelIndex &index);
    Q_INVOKABLE void requestToggleMaximized(const QModelIndex &index);
    Q_INVOKABLE void requestToggleFullScreen(const QModelIndex &index);
    Q_INVOKABLE void requestToggleKeepAbove(const QModelIndex &index);
    Q_INVOKABLE void requestToggleKeepBelow(const QModelIndex &index);
    Q_INVOKABLE void requestMove(const QModelIndex &index);
    Q_INVOKABLE void requestResize(const QModelIndex &index);

    Q_INVOKABLE void requestVirtualDesktops(const QModelIndex &index, const QVariantList &desktops);
    Q_INVOKABLE void requestNewVirtualDesktop(const QModelIndex &index);

    // Accepted so the dock's genie/minimise target code runs unchanged.
    // Hyprland has no "tell the compositor where this icon is" protocol, so
    // the geometry is recorded and otherwise unused.
    Q_INVOKABLE void requestPublishDelegateGeometry(const QModelIndex &index,
                                                    const QRect &geometry,
                                                    QObject *delegate = nullptr);

    Q_INVOKABLE void requestAddLauncher(const QString &url);
    Q_INVOKABLE void requestRemoveLauncher(const QString &url);
    Q_INVOKABLE int launcherPosition(const QString &url) const;
    Q_INVOKABLE void syncLaunchers();
    Q_INVOKABLE void move(int from, int to);

Q_SIGNALS:
    void groupModeChanged();
    void sortModeChanged();
    void activityChanged();
    void virtualDesktopChanged();
    void launcherListChanged();
    void countChanged();

private:
    struct Window {
        QString address;        // Hyprland's window handle, e.g. "0x55f0…"
        QString appId;
        QString title;
        QString workspaceName;
        int workspaceId = 0;
        bool active = false;
        bool minimized = false;
        bool maximized = false;
        bool fullScreen = false;
        bool keepAbove = false;
        bool urgent = false;
        QRect geometry;
    };

    struct Entry {
        QString appId;
        QString appName;
        QString genericName;
        QString iconName;
        QString launcherUrl;    // non-empty when pinned
        QVector<Window> windows;

        bool isLauncherOnly() const { return windows.isEmpty(); }
    };

    void scheduleRefresh();
    void refresh();
    QVector<Window> queryWindows() const;

    // Resolve an app id to its desktop entry, for the name and icon the dock
    // shows. Cached: the dock asks for these on every data() call.
    void resolveApp(Entry &entry) const;

    const Window *windowFor(const QModelIndex &index) const;
    Entry *entryFor(const QModelIndex &index);

    void loadLaunchers();
    void saveLaunchers();
    static QString normaliseLauncherUrl(const QString &url);
    static QString appIdFromLauncherUrl(const QString &url);

    QVector<Entry> m_entries;
    QStringList m_launchers;
    // Manual sort order: pinned launchers keep their slot, and so do running
    // apps the user has dragged.
    QStringList m_manualOrder;

    int m_groupMode = GroupApplications;
    int m_sortMode = SortManual;
    QString m_activity;
    QVariant m_virtualDesktop;

    QTimer m_refreshTimer;
    mutable QHash<QString, QStringList> m_appCache;  // appId -> {name, generic, icon}
    QHash<QString, QRect> m_delegateGeometry;
};
