// Copyright (c) 2026 Don Hasitha Suran Mahawithana
// SPDX-License-Identifier: MIT

#include <ProjectManager.h>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>

namespace {

constexpr auto kFormatId      = "eventhorizon-project";
constexpr int  kFormatVersion = 1;
constexpr int  kMaxNameLength = 64;

constexpr auto kSettingsArray = "recentProjects";
constexpr auto kKeyName       = "name";
constexpr auto kKeyPath       = "path";
constexpr auto kKeyLastOpened = "lastOpened";

struct ProjectTemplate
{
    const char *id;
    const char *name;
};

/// Templates offered for new projects; ids are stored in project files, so never change them.
constexpr ProjectTemplate kTemplates[] = {
    {"mars-rover", QT_TRANSLATE_NOOP("ProjectManager", "Mars Space Rover")},
};

bool isKnownTemplate(const QString &id)
{
    for (const ProjectTemplate &t : kTemplates)
        if (id == QLatin1String(t.id)) return true;
    return false;
}

} // namespace

ProjectManager::ProjectManager(const QString &projectsRoot, QObject *parent)
    : QObject(parent)
    , m_projectsRoot(QDir::cleanPath(projectsRoot))
{
    loadRecentProjects();
}

QString ProjectManager::defaultProjectsRoot()
{
    return QDir::homePath() + QStringLiteral("/EventHorizon/Projects");
}

QVariantList ProjectManager::templates() const
{
    QVariantList list;
    for (const ProjectTemplate &t : kTemplates)
        list.append(QVariantMap{
            {"id", QString::fromLatin1(t.id)},
            {"name", tr(t.name)},
        });
    return list;
}

QString ProjectManager::validateName(const QString &name) const
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) return tr("Enter a project name.");
    if (trimmed.size() > kMaxNameLength)
        return tr("Use at most %1 characters.").arg(kMaxNameLength);

    // Letters, digits, space, '-', '_', '.'; must not start with '.' (hidden folder)
    static const QRegularExpression allowed(
        QStringLiteral("^[\\p{L}\\p{N}_-][\\p{L}\\p{N} ._-]*$"));
    if (!allowed.match(trimmed).hasMatch())
        return tr("Only letters, digits, spaces and - _ . are allowed (no leading dot).");

    if (QFileInfo::exists(QDir(m_projectsRoot).filePath(trimmed)))
        return tr("A project named \"%1\" already exists.").arg(trimmed);

    return {};
}

bool ProjectManager::createProject(const QString &name, const QString &templateId)
{
    if (const QString problem = validateName(name); !problem.isEmpty()) {
        emit errorOccurred(problem);
        return false;
    }
    if (!isKnownTemplate(templateId)) {
        emit errorOccurred(tr("Unknown project template \"%1\".").arg(templateId));
        return false;
    }
    const QString trimmed = name.trimmed();

    const QString projectDir = QDir(m_projectsRoot).filePath(trimmed);
    if (!QDir().mkpath(projectDir)) {
        emit errorOccurred(tr("Could not create the folder %1.").arg(projectDir));
        return false;
    }

    const QJsonObject project{
        {"format", kFormatId},
        {"version", kFormatVersion},
        {"name", trimmed},
        {"template", templateId},
        {"created", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
    };

    const QString projectFile
        = QDir(projectDir).filePath(trimmed + QLatin1Char('.') + kProjectFileSuffix);
    QSaveFile file(projectFile);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(project).toJson()) < 0
        || !file.commit()) {
        emit errorOccurred(tr("Could not write %1: %2").arg(projectFile, file.errorString()));
        return false;
    }

    addToRecentProjects(trimmed, projectFile);
    setCurrentProject(trimmed, projectFile);
    return true;
}

bool ProjectManager::openProject(const QString &projectFilePath)
{
    const QString path = QDir::cleanPath(projectFilePath);

    QFile file(path);
    if (!file.exists()) {
        removeFromRecentProjects(path);
        emit errorOccurred(tr("The project %1 no longer exists.").arg(path));
        return false;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        emit errorOccurred(tr("Could not open %1: %2").arg(path, file.errorString()));
        return false;
    }

    QJsonParseError   parseError;
    const QJsonObject project = QJsonDocument::fromJson(file.readAll(), &parseError).object();
    if (parseError.error != QJsonParseError::NoError
        || project.value("format").toString() != QLatin1String(kFormatId)) {
        emit errorOccurred(tr("%1 is not an EventHorizon project file.").arg(path));
        return false;
    }
    if (project.value("version").toInt() > kFormatVersion) {
        emit errorOccurred(tr("%1 was created by a newer EventHorizon version.").arg(path));
        return false;
    }

    QString name = project.value("name").toString();
    if (name.isEmpty()) name = QFileInfo(path).completeBaseName();

    addToRecentProjects(name, path);
    setCurrentProject(name, path);
    return true;
}

void ProjectManager::loadRecentProjects()
{
    QSettings settings;
    const int size = settings.beginReadArray(kSettingsArray);
    for (int i = 0; i < size && m_recentProjects.size() < kMaxRecentProjects; ++i) {
        settings.setArrayIndex(i);
        const QString path = settings.value(kKeyPath).toString();
        if (path.isEmpty() || !QFileInfo::exists(path)) continue;

        m_recentProjects.append(QVariantMap{
            {kKeyName, settings.value(kKeyName).toString()},
            {kKeyPath, path},
            {kKeyLastOpened, settings.value(kKeyLastOpened).toDateTime()},
        });
    }
    settings.endArray();
}

void ProjectManager::saveRecentProjects() const
{
    QSettings settings;
    settings.beginWriteArray(kSettingsArray, int(m_recentProjects.size()));
    for (int i = 0; i < m_recentProjects.size(); ++i) {
        const QVariantMap entry = m_recentProjects.at(i).toMap();
        settings.setArrayIndex(i);
        settings.setValue(kKeyName, entry.value(kKeyName));
        settings.setValue(kKeyPath, entry.value(kKeyPath));
        settings.setValue(kKeyLastOpened, entry.value(kKeyLastOpened));
    }
    settings.endArray();
}

void ProjectManager::addToRecentProjects(const QString &name, const QString &projectFilePath)
{
    // Move to the front: drop any existing entry for this project first
    m_recentProjects.removeIf([&](const QVariant &entry) {
        return entry.toMap().value(kKeyPath).toString() == projectFilePath;
    });
    m_recentProjects.prepend(QVariantMap{
        {kKeyName, name},
        {kKeyPath, projectFilePath},
        {kKeyLastOpened, QDateTime::currentDateTime()},
    });
    while (m_recentProjects.size() > kMaxRecentProjects) m_recentProjects.removeLast();

    saveRecentProjects();
    emit recentProjectsChanged();
}

void ProjectManager::removeFromRecentProjects(const QString &projectFilePath)
{
    const auto removed = m_recentProjects.removeIf([&](const QVariant &entry) {
        return entry.toMap().value(kKeyPath).toString() == projectFilePath;
    });
    if (removed == 0) return;

    saveRecentProjects();
    emit recentProjectsChanged();
}

void ProjectManager::setCurrentProject(const QString &name, const QString &projectFilePath)
{
    if (name == m_currentProjectName && projectFilePath == m_currentProjectPath) return;
    m_currentProjectName = name;
    m_currentProjectPath = projectFilePath;
    emit currentProjectChanged();
}
