#pragma once

#include <QString>

namespace RoboCrap3D {

struct ViewportAssets
{
  QString cadDirectory;
  QString occtResources;

  static ViewportAssets applicationAssets();
};

QString encodeSettingsPath(const QString& path);
QString resolveSettingsPath(const QString& path);

} // namespace RoboCrap3D
