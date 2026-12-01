// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

/**
 * @file ProjectManager.h
 * @brief Creates and opens EventHorizon projects and tracks recently used ones.
 */

#pragma once
#include <QObject>
#include <QString>
#include <QVariantList>

/**
 * @class ProjectManager
 * @brief Project creation, opening and the recent-projects list for the home screen.
 *
 * A project is a folder under the projects root containing a project file:
 * @code
 * <projectsRoot>/<name>/<name>.ehproj
 * @endcode
 * The project file is a small JSON document:
 * @code{.json}
 * { "format": "eventhorizon-project", "version": 1,
 *   "name": "Rover Test", "template": "mars-rover",
 *   "created": "2026-12-01T10:00:00Z" }
 * @endcode
 *
 * Every project starts from a template (see #templates). Only the template id
 * is recorded for now; templates contribute no project content yet.
 *
 * The recent-projects list (most recent first, at most #kMaxRecentProjects)
 * is stored with QSettings, so the application's organization name must be
 * set before construction. Entries whose project file no longer exists are
 * dropped when the list is loaded.
 *
 * Exposed to QML as the @c projectManager context property.
 */
class ProjectManager : public QObject
{
    Q_OBJECT

    /// Recent projects, most recent first. Each entry is a map with
    /// @c name (string), @c path (project file path) and @c lastOpened (date).
    Q_PROPERTY(QVariantList recentProjects READ recentProjects NOTIFY recentProjectsChanged)

    /// Name of the open project; empty when none is open.
    Q_PROPERTY(QString currentProjectName READ currentProjectName NOTIFY currentProjectChanged)

    /// Project file path of the open project; empty when none is open.
    Q_PROPERTY(QString currentProjectPath READ currentProjectPath NOTIFY currentProjectChanged)

    /// Folder new projects are created in.
    Q_PROPERTY(QString projectsRoot READ projectsRoot CONSTANT)

    /// Templates a new project can start from. Each entry is a map with
    /// @c id (stored in the project file) and @c name (user-facing).
    Q_PROPERTY(QVariantList templates READ templates CONSTANT)

public:
    /// Maximum number of entries kept in the recent-projects list.
    static constexpr int kMaxRecentProjects = 10;

    /// Project file extension, without the dot.
    static constexpr auto kProjectFileSuffix = "ehproj";

    /**
     * @brief Constructs the manager and loads the recent-projects list.
     * @param projectsRoot  Folder new projects are created in (created on demand).
     * @param parent        Optional Qt parent.
     */
    explicit ProjectManager(const QString &projectsRoot, QObject *parent = nullptr);

    /// Default projects root: @c ~/EventHorizon/Projects.
    static QString defaultProjectsRoot();

    QVariantList recentProjects() const { return m_recentProjects; }
    QString      currentProjectName() const { return m_currentProjectName; }
    QString      currentProjectPath() const { return m_currentProjectPath; }
    QString      projectsRoot() const { return m_projectsRoot; }
    QVariantList templates() const;

    /**
     * @brief Checks whether @p name can be used for a new project.
     *
     * Allowed: 1–64 characters of letters, digits, spaces, '-', '_' and '.',
     * not starting with '.' or a space, and no existing project folder of
     * that name.
     *
     * @param name  Proposed project name (leading/trailing spaces are ignored).
     * @return      Empty string if valid, otherwise a user-facing reason.
     */
    Q_INVOKABLE QString validateName(const QString &name) const;

    /**
     * @brief Creates a new project and makes it the current one.
     * @param name        Project name; see validateName().
     * @param templateId  Id of one of the #templates.
     * @return            true on success; on failure errorOccurred() is emitted.
     */
    Q_INVOKABLE bool createProject(const QString &name, const QString &templateId);

    /**
     * @brief Opens an existing project and makes it the current one.
     *
     * A project file that no longer exists is removed from the recent list.
     *
     * @param projectFilePath  Path to the project's @c .ehproj file.
     * @return                 true on success; on failure errorOccurred() is emitted.
     */
    Q_INVOKABLE bool openProject(const QString &projectFilePath);

signals:
    void recentProjectsChanged();
    void currentProjectChanged();

    /// A create/open failed; @p message is user-facing.
    void errorOccurred(const QString &message);

private:
    void loadRecentProjects();
    void saveRecentProjects() const;
    void addToRecentProjects(const QString &name, const QString &projectFilePath);
    void removeFromRecentProjects(const QString &projectFilePath);
    void setCurrentProject(const QString &name, const QString &projectFilePath);

    QString      m_projectsRoot;
    QVariantList m_recentProjects;
    QString      m_currentProjectName;
    QString      m_currentProjectPath;
};
