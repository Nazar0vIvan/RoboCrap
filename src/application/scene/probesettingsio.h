#pragma once

#include "geometry/mathtypes.h"
#include "trajectories/probecalibrationfit.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QSaveFile>
#include <cmath>
#include <optional>
#include <utility>
#include <variant>

namespace ProbeSettingsIo {

// In valid JSON each colon outside a string introduces exactly one object member.
inline qsizetype memberCount(const QByteArray& json)
{
  qsizetype count = 0;
  bool quoted = false;
  for (qsizetype i = 0; i < json.size(); ++i) {
    if (quoted && json[i] == '\\') ++i;
    else if (json[i] == '"') quoted = !quoted;
    else if (!quoted && json[i] == ':') ++count;
  }
  return count;
}

inline std::pair<QJsonObject, QString> readObjectFile(const QString& path)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return {{}, file.errorString()};
  QJsonParseError parse;
  const auto bytes = file.readAll();
  const auto document = QJsonDocument::fromJson(bytes, &parse);
  if (file.error() != QFileDevice::NoError) return {{}, file.errorString()};
  if (!document.isObject()) return {{}, QObject::tr("Expected a JSON object in %1 (%2).").arg(path, parse.errorString())};
  if (memberCount(bytes) != memberCount(document.toJson(QJsonDocument::Compact)))
    return {{}, QObject::tr("Duplicate JSON member in %1.").arg(path)};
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

inline std::optional<V3d> roughPoint(const QJsonValue& entry)
{
  const QJsonObject point = entry.toObject();
  const QJsonValue x = point.value(QStringLiteral("X"));
  const QJsonValue y = point.value(QStringLiteral("Y"));
  const QJsonValue z = point.value(QStringLiteral("Z"));
  if (!x.isDouble() || !y.isDouble() || !z.isDouble()) return std::nullopt;
  const V3d result{x.toDouble(), y.toDouble(), z.toDouble()};
  return result.allFinite() ? std::optional<V3d>{result} : std::nullopt;
}

inline std::optional<double> positiveNumber(const QJsonObject& root, const QString& key)
{
  const QJsonValue value = root.value(key);
  if (!value.isDouble() || !std::isfinite(value.toDouble()) || value.toDouble() <= 0.0) return std::nullopt;
  return value.toDouble();
}

// The part of one archived EG22 fit that travels with the applied probe settings.
struct GaugeCalibration
{
  ProbeGaugeReference reference;
  QString jobId;
  double radiusG1 = 0.0;
  double radiusG2 = 0.0;
  qint64 touches = 0;

  QJsonObject object() const
  {
    return {{"referenceLengthMm", reference.length}, {"reference", reference.source}, {"jobId", jobId},
            {"radiusG1Mm", radiusG1}, {"radiusG2Mm", radiusG2}, {"touches", touches}};
  }

  static std::optional<GaugeCalibration> read(const QJsonValue& value, const QString& sessionId)
  {
    if (!value.isObject() || sessionId.trimmed().isEmpty() || sessionId == "manual") return {};
    const auto block = value.toObject();
    const auto length = positiveNumber(block, "referenceLengthMm");
    const auto source = block.value("reference").toString();
    const auto job = block.value("jobId").toString();
    const auto g1 = positiveNumber(block, "radiusG1Mm");
    const auto g2 = positiveNumber(block, "radiusG2Mm");
    const auto count = block.value("touches").toInteger();
    if (!length || source.trimmed().isEmpty() || job.trimmed().isEmpty() || !g1 || !g2 || count <= 0) return {};
    return GaugeCalibration{{*length, source}, job, *g1, *g2, count};
  }
};

inline std::variant<QJsonObject, QString> scanCompensation(const QJsonObject& primary, double referenceRadius,
                                                          std::optional<int> planarGroup)
{
  const auto vertical = positiveNumber(primary, "contactVertical");
  const auto horizontal = positiveNumber(primary, "contactHorizontal");
  if (!std::isfinite(referenceRadius) || referenceRadius <= 0.0 || !vertical || !horizontal
      || *vertical <= referenceRadius || *horizontal <= referenceRadius)
    return QObject::tr("Both applied contact distances must exceed the positive reference sphere radius.");
  if (!planarGroup) return QJsonObject{{"groups", QJsonArray{1, 2}}, {"contact_distances_mm", QJsonArray{*vertical, *horizontal}}};
  if (*planarGroup != 1 && *planarGroup != 2) return QObject::tr("Planar compensation requires G1 or G2.");
  const auto id = primary.value("source").toString();
  if (primary.contains("gauge")) {
    const auto gauge = GaugeCalibration::read(primary.value("gauge"), id);
    if (!gauge) return QObject::tr("Invalid applied EG22 calibration or provenance.");
    return QJsonObject{{"compensation_radius_mm", *planarGroup == 1 ? gauge->radiusG1 : gauge->radiusG2},
                       {"compensation_basis", "EG22"}, {"calibration_id", id}};
  }
  return QJsonObject{{"compensation_radius_mm", (*planarGroup == 1 ? *vertical : *horizontal) - referenceRadius},
                     {"compensation_basis", "sphere-derived"}, {"calibration_id", id}};
}

// Atomically replaces the settings file; empty on success.
inline QString writeSettingsDocument(const QString& path, const QJsonObject& root)
{
  const QByteArray contents = QJsonDocument(root).toJson(QJsonDocument::Indented);
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly) || file.write(contents) != contents.size() || !file.commit())
    return QObject::tr("Cannot save %1: %2").arg(QDir::toNativeSeparators(path), file.errorString());
  return {};
}

} // namespace ProbeSettingsIo
