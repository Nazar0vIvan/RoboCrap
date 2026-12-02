#include "viewport/assetpaths.h"

#include <QCoreApplication>
#include <QDir>
#include <utility>

namespace RoboCrap3D {

namespace {
const QDir Settings(QStringLiteral(ROBOCRAP_SETTINGS_DIR));
const QDir Source(QStringLiteral(ROBOCRAP_SOURCE_DIR));
const QString CadPrefix = QStringLiteral("@cad/");
const QString SourcePrefix = QStringLiteral("@source/");
}

ViewportAssets ViewportAssets::applicationAssets()
{
  const QDir executable(QCoreApplication::applicationDirPath());
  return {
    executable.filePath(QStringLiteral("resources/cad")),
    executable.filePath(QStringLiteral("resources/occt"))
  };
}

QString resolveSettingsPath(const QString& path)
{
  if (path.isEmpty()) return {};
  const QString stored = QDir::fromNativeSeparators(path);
  if (stored.startsWith(CadPrefix))
    return QDir::cleanPath(QDir(ViewportAssets::applicationAssets().cadDirectory).filePath(stored.mid(CadPrefix.size())));
  if (stored.startsWith(SourcePrefix))
    return QDir::cleanPath(Source.filePath(stored.mid(SourcePrefix.size())));
  return QDir::cleanPath(Settings.absoluteFilePath(stored));
}

QString encodeSettingsPath(const QString& path)
{
  const QString absolute = resolveSettingsPath(path);
  if (absolute.isEmpty()) return {};
  const std::pair<QDir, QString> roots[] = {
    {QDir(ViewportAssets::applicationAssets().cadDirectory), CadPrefix}, {Settings, {}}, {Source, SourcePrefix}
  };
  for (const auto& [directory, prefix] : roots) {
    const QString relative = directory.relativeFilePath(absolute);
    if (QDir::isAbsolutePath(relative) || relative == ".." || relative.startsWith("../")) continue;
    if (prefix.isEmpty() && (relative.startsWith(CadPrefix) || relative.startsWith(SourcePrefix)))
      return QStringLiteral("./") + relative;
    return prefix + relative;
  }
  return absolute;
}

} // namespace RoboCrap3D
