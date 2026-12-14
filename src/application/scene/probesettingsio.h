#pragma once

#include "geometry/mathtypes.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QSaveFile>
#include <QList>
#include <cmath>
#include <optional>
#include <utility>

namespace ProbeSettingsIo {

inline std::pair<QJsonObject, QString> readObjectFile(const QString& path)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return {{}, file.errorString()};
  QJsonParseError parse;
  const auto bytes = file.readAll();
  const auto document = QJsonDocument::fromJson(bytes, &parse);
  if (file.error() != QFileDevice::NoError) return {{}, file.errorString()};
  if (!document.isObject()) return {{}, QObject::tr("Expected a JSON object in %1 (%2).").arg(path, parse.errorString())};
  return {document.object(), {}};
}

inline QJsonArray vectorArray(const VXdRef& vector)
{
  QJsonArray values;
  for (double value : vector) values.append(value);
  return values;
}

inline QJsonArray frameRows(const M4d& frame)
{
  QJsonArray rows;
  for (int r = 0; r < 4; ++r) rows.append(QJsonArray{frame(r, 0), frame(r, 1), frame(r, 2), frame(r, 3)});
  return rows;
}

// [x, y, z] with three finite numbers.
inline std::optional<V3d> vectorValue(const QJsonValue& entry)
{
  const QJsonArray array = entry.toArray();
  if (array.size() != 3 || !array[0].isDouble() || !array[1].isDouble() || !array[2].isDouble())
    return std::nullopt;
  const V3d result{array[0].toDouble(), array[1].toDouble(), array[2].toDouble()};
  return result.allFinite() ? std::optional<V3d>{result} : std::nullopt;
}

inline std::optional<QList<V3d>> pointList(const QJsonValue& value)
{
  const auto entries = value.toArray();
  if (entries.isEmpty()) return {};
  QList<V3d> points;
  points.reserve(entries.size());
  for (const auto& entry : entries) {
    const auto point = vectorValue(entry);
    if (!point) return {};
    points.append(*point);
  }
  return points;
}

inline QJsonArray pointArray(const QList<V3d>& points)
{
  QJsonArray entries;
  for (const auto& point : points) entries.append(vectorArray(point));
  return entries;
}

inline std::optional<double> positiveNumber(const QJsonObject& root, const QString& key)
{
  const QJsonValue value = root.value(key);
  if (!value.isDouble() || !std::isfinite(value.toDouble()) || value.toDouble() <= 0.0) return std::nullopt;
  return value.toDouble();
}

// Atomically replaces the settings file; empty on success.
inline QString writeSettingsDocument(const QString& path, const QJsonObject& root)
{
  const QByteArray contents = QJsonDocument(root).toJson(QJsonDocument::Compact);
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly) || file.write(contents) != contents.size() || !file.commit())
    return QObject::tr("Cannot save %1: %2").arg(QDir::toNativeSeparators(path), file.errorString());
  return {};
}

} // namespace ProbeSettingsIo
