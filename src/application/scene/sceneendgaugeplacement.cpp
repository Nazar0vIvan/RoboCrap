#include "sceneendgaugeplacement.h"

#include "probesettingsio.h"
#include "geometry/endgaugefit.h"
#include "geometry/utils.h"
#include "viewport/assetpaths.h"
#include "viewport/occcontroller.h"

#include <Eigen/LU>
#include <QCryptographicHash>
#include <QDateTime>
#include <QFileInfo>
#include <QJsonArray>
#include <QSet>
#include <QUuid>
#include <limits>
#include <utility>

using namespace ProbeSettingsIo;
using RoboCrap3D::encodeSettingsPath;
using RoboCrap3D::resolveSettingsPath;

namespace {

const auto& GaugeKey = SceneWorkpiece::GaugeKey;

bool stepPath(const QString& path)
{
  const auto suffix = QFileInfo(path).suffix().toLower();
  return suffix == "stp" || suffix == "step";
}

QString fileDigest(const QString& path)
{
  QFile file(path);
  QCryptographicHash hash(QCryptographicHash::Sha256);
  if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file) || file.error() != QFileDevice::NoError) return {};
  return QString::fromLatin1(hash.result().toHex());
}

bool finiteArray(const QJsonValue& value, int size)
{
  const auto entries = value.toArray();
  if (entries.size() != size) return false;
  for (const auto& entry : entries)
    if (!entry.isDouble() || !std::isfinite(entry.toDouble())) return false;
  return true;
}

std::optional<M4d> readFrame(const QJsonValue& value)
{
  const auto rows = value.toArray();
  if (rows.size() != 4) return {};
  M4d frame;
  for (int r = 0; r < 4; ++r) {
    const auto row = rows.at(r).toArray();
    if (!finiteArray(row, 4)) return {};
    for (int c = 0; c < 4; ++c) frame(r, c) = row.at(c).toDouble();
  }
  if (!isBasis(frame.block<3, 1>(0, 0), frame.block<3, 1>(0, 1), frame.block<3, 1>(0, 2))
      || frame.row(3) != Eigen::RowVector4d(0, 0, 0, 1)) return {};
  return frame;
}

QString preciseInputError(const QJsonObject& root, const QString& revision)
{
  const auto inputs = root.value("inputs").toObject();
  const auto setup = inputs.value("measuring_setup").toObject();
  const auto primary = setup.value("primary").toObject();
  const int group = inputs.value("group").toInt();
  const auto id = root.value("job_id").toString();
  const auto key = root.value("workpieceId").toString();
  const auto mounting = inputs.value("mounting").toObject();
  const bool historical = !inputs.contains("mounting") && key == GaugeKey;
  const auto digest = (historical ? inputs.value("gauge_observations_sha256") : mounting.value("observations_sha256")).toString().toLatin1();
  const auto provenance = historical ? inputs.value("gauge_source") : mounting.value("source");
  if (root.value("source") != "measured" || !id.startsWith("scan_") || QUuid(id.mid(5)).isNull()
      || key.trimmed().isEmpty() || key != inputs.value("workpiece_id").toString()
      || root.value("session_folder").toString().trimmed().isEmpty()
      || !QDateTime::fromString(root.value("acquired_at").toString(), Qt::ISODateWithMs).isValid()
      || (!inputs.value("planar").isObject() && (QUuid(inputs.value("refine_job_id").toString()).isNull() || inputs.value("refine_job_revision").toInt() < 1))
      || provenance != "measured" || digest.size() != 64 || QByteArray::fromHex(digest).toHex() != digest
      || inputs.value("robot_model").toString().trimmed().isEmpty() || setup.value("probe").toString().trimmed().isEmpty())
    return SceneEndGaugePlacement::tr("Invalid scan identity, acquisition or mounting provenance.");
  if (inputs.contains("planar")) {
    const auto definition = inputs.value("planar").toObject();
    if (const auto error = SceneModel::planarError(definition, revision); !error.isEmpty()) return error;
    if (definition.value("group") != inputs.value("group") || definition.value("searchFeedMmS") != inputs.value("search_feed_mm_s"))
      return SceneEndGaugePlacement::tr("The archived grid and sampled group or feed disagree.");
  }
  const auto tool = inputs.value("tool_xyzabc").toArray();
  if (!finiteArray(tool, 6) || !readFrame(historical ? inputs.value("gauge_workpiece_in_base") : mounting.value("workpiece_in_base")))
    return SceneEndGaugePlacement::tr("Invalid sampled workpiece or tool transform.");
  const bool legacy = root.value("version") == 1;
  if (legacy && primary.contains("gauge"))
    return SceneEndGaugePlacement::tr("Version 1 observations require sphere-derived compensation.");
  if (!legacy && inputs.contains("live_sphere")) {
    const auto obstacle = inputs.value("live_sphere").toObject();
    const auto size = positiveNumber(obstacle, "radius_mm");
    const auto recess = positiveNumber(obstacle, "strut_recess_mm");
    if (!finiteArray(obstacle.value("centre_b_mm"), 3) || !size || !recess
        || *recess >= 2.0 * *size || !positiveNumber(obstacle, "strut_radius_mm"))
      return SceneEndGaugePlacement::tr("Invalid sampled sphere clearance geometry.");
  }
  const double radius = (legacy ? inputs.value("sphere_radius_mm") : primary.value("referenceSphereRadiusMm")).toDouble();
  const auto compensation = scanCompensation(primary, radius, group);
  if (const auto* error = std::get_if<QString>(&compensation)) return *error;
  const auto& expected = std::get<QJsonObject>(compensation);
  if (primary.contains("gauge") || inputs.contains("compensation_basis") || inputs.contains("calibration_id")) {
    if (inputs.value("compensation_basis") != expected.value("compensation_basis")
        || inputs.value("calibration_id") != expected.value("calibration_id"))
      return SceneEndGaugePlacement::tr("Stored compensation basis or calibration identity differs from the sampled primary.");
  }
  const auto physical = positiveNumber(root, "physicalBallRadiusMm");
  const auto effective = positiveNumber(root, "compensationRadiusMm");
  if (!physical || !effective || !setup.value("settings_error").toString().isEmpty() || inputs.contains("scan_setup_error")
      || !finiteArray(primary.value("sphereCentreB"), 3)
      || (legacy && primary.value("sphereCentreB") != inputs.value("sphere_centre_b_mm"))
      || primary.value("ballCentreF").toArray() != QJsonArray{tool.at(0), tool.at(1), tool.at(2)}
      || *physical != setup.value("ball_radius_mm").toDouble()
      || (!legacy && *physical != inputs.value("ball_radius_mm").toDouble())
      || *effective != inputs.value("compensation_radius_mm").toDouble()
      || *effective != expected.value("compensation_radius_mm").toDouble())
    return SceneEndGaugePlacement::tr("Stored radii disagree with the sampled probe or applied primary calibration.");
  if (inputs.value("model_sha256") != revision)
    return SceneEndGaugePlacement::tr("The measured CAD revision differs from the loaded workpiece.");
  return {};
}

std::variant<EndGaugeObservations, QString> decodeObservations(const QJsonObject& root, bool precise, const QString& revision)
{
  const bool legacy = root.value("version") == 1 && root.value("model") == "GE-22";
  const bool current = root.value("version") == 2 && !root.value("model").toString().trimmed().isEmpty();
  if (!legacy && !current)
    return SceneEndGaugePlacement::tr("Unsupported three-plane observation version or model.");
  const auto source = root.value(QStringLiteral("source")).toString();
  if (source != QStringLiteral("measured"))
    return SceneEndGaugePlacement::tr("Expected measured observations.");
  if (precise) {
    const auto error = preciseInputError(root, revision);
    if (!error.isEmpty()) return error;
  }
  const QString field = precise ? QStringLiteral("observations") : QStringLiteral("roughPoints");
  const auto points = root.value(field);

  EndGaugeObservations observations;
  observations.compensationRadiusMm = root.value(precise ? "compensationRadiusMm" : "ballRadiusMm").toDouble();
  observations.physicalBallRadiusMm = precise ? root.value("physicalBallRadiusMm").toDouble() : observations.compensationRadiusMm;
  if (current && !precise) {
    const auto groups = points.toObject();
    for (int axis = 0; axis < 3; ++axis) {
      const QString name = QStringLiteral("XYZ").mid(axis, 1);
      if (!groups.value(name).isArray()) return QObject::tr("Missing %1Plane observations.").arg(name);
      for (const auto& entry : groups.value(name).toArray()) {
        const auto point = vectorValue(entry);
        if (!point) return QObject::tr("%1Plane requires finite BASE XYZ triples.").arg(name);
        observations.ballCentres[axis].append(*point);
      }
    }
    return observations;
  }
  if (!points.isArray()) return QObject::tr("%1 must be an array.").arg(field);
  const auto entries = points.toArray();
  const auto& names = EndGaugeObservations::scanFaceNames(precise && root.value("workpieceId") != GaugeKey);
  std::array<QSet<QPoint>, 3> cells;
  std::array<int, 3> sourceFaces{};
  const auto inputs = root.value("inputs").toObject();
  const auto grid = inputs.value("planar").toObject().value("planes").toArray();
  int previousStep = 0;
  for (qsizetype i = 0; i < entries.size(); ++i) {
    const auto entry = entries.at(i);
    const auto row = entry.toObject();
    const auto label = row.value(QStringLiteral("face")).toString();
    const auto face = names.indexOf(label);
    if (face < 0)
      return SceneEndGaugePlacement::tr("%1[%2] needs one of the sampled face labels: %3.").arg(field).arg(i).arg(names.join(", "));
    const auto point = roughPoint(entry);
    if (!point) return SceneEndGaugePlacement::tr("%1[%2] needs finite X, Y, Z.").arg(field).arg(i);
    if (precise) {
      if (inputs.contains("mounting")) {
        const int step = row.value("search_step").toInt();
        if (step <= previousStep || step > inputs.value("steps").toInt())
          return SceneEndGaugePlacement::tr("Invalid SEARCH step at observation %1.").arg(i + 1);
        previousStep = step;
      }
      const int sourceFace = row.value("sourceFace").toInt();
      const QPoint cell(row.value("u").toInt(), row.value("v").toInt());
      if (row.value("touch").toInt() != i + 1 || sourceFace < 1 || cell.x() < 1 || cell.y() < 1
          || (sourceFaces[face] && sourceFaces[face] != sourceFace) || cells[face].contains(cell))
        return SceneEndGaugePlacement::tr("Invalid touch, source face or repeated grid cell at observation %1.").arg(i + 1);
      if (!grid.isEmpty()) {
        const auto plane = grid.at(face).toObject();
        const auto counts = plane.value("countsUV").toArray();
        const auto skipped = plane.value("skippedUV").toArray();
        if (plane.value("faceIndex").toInt() != sourceFace || cell.x() > counts[0].toInt() || cell.y() > counts[1].toInt()
            || skipped.contains(QJsonArray{cell.x(), cell.y()})
            || qint64(counts[0].toInt()) * counts[1].toInt() - skipped.size() != root.value("expected_counts").toArray().at(face).toInt())
          return SceneEndGaugePlacement::tr("Observation %1 disagrees with its sampled grid.").arg(i + 1);
      }
      sourceFaces[face] = sourceFace;
      cells[face].insert(cell);
    }
    observations.ballCentres[face].append(*point);
  }
  if (precise) {
    const auto counts = root.value("expected_counts").toArray();
    if (counts.size() != 3 || inputs.value("touches").toInt() != entries.size())
      return SceneEndGaugePlacement::tr("Invalid expected scan counts.");
    for (int face = 0; face < 3; ++face)
      if (counts[face].toInt() != cells[face].size() || cells[face].size() < 3
          || sourceFaces[face] == sourceFaces[(face + 1) % 3])
        return SceneEndGaugePlacement::tr("Invalid count or duplicate CAD face for %1.").arg(names[face]);
  }
  return observations;
}

ThreePlaneFit storedCorner(const std::variant<EndGaugeObservations, QString>& decoded, bool external)
{
  if (const auto* error = std::get_if<QString>(&decoded)) return {{}, *error};
  const auto& points = std::get<EndGaugeObservations>(decoded);
  auto fit = points.fitCorner(RoboCrap3D::nativeXyzToleranceMm());
  if (external) return fit;
  return points.checkGauge(std::move(fit));
}

QString inputDigest(const QJsonObject& observations)
{
  return QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(observations).toJson(QJsonDocument::Compact),
                                                     QCryptographicHash::Sha256).toHex());
}

} // namespace

QString SceneEndGaugePlacement::stateError(const QJsonObject& owner, bool external)
{
  const auto key = owner.value("id").toString();
  const auto cad = owner.value("cad").toObject();
  const auto file = cad.value("file").toString();
  if (external ? QUuid(key).isNull() || !stepPath(file)
               : key != GaugeKey || (file != "EG22.brep" && file != "@cad/EG22.brep"))
    return tr("Invalid physical owner or CAD file.");
  const auto record = owner.value("placement").toObject();
  const bool placed = owner.contains("placement");
  const auto input = placed ? record.value("roughInput") : owner.value("firstUse");
  if ((placed && owner.contains("firstUse")) || (!placed && (external || !owner.contains("firstUse") || owner.contains("planar"))))
    return tr("Conflicting first-use and accepted placement inputs.");
  if (!placed && input.isNull()) return {};
  const auto rough = input.toObject().value("observations").toObject();
  const auto model = external ? rough.value("model").toString() : QStringLiteral("EG22");
  if (input.toObject().value("file").toString().isEmpty() || model.trimmed().isEmpty()
      || (rough.contains("workpieceId") && rough.value("workpieceId") != key)
      || (rough.value("version") == 1 ? external || rough.value("model") != "GE-22" : rough.value("model") != model))
    return tr("Invalid rough measurement reference or model.");
  auto fit = storedCorner(decodeObservations(rough, false, {}), external);
  if (!fit.workpieceInBase) return fit.diagnostic;
  if (!placed) return {};
  const auto saved = readFrame(record.value("workpieceInBase"));
  const auto revision = cad.value("modelSha256").toString().toLatin1();
  const auto bytes = cad.value("fileSha256").toString().toLatin1();
  if (owner.value("model") != model || revision.size() != 64 || QByteArray::fromHex(revision).toHex() != revision
      || (!cad.value("fileSha256").isNull() && (bytes.size() != 64 || QByteArray::fromHex(bytes).toHex() != bytes))
      || (!external && bytes != revision) || !saved || record.value("revision").toInt() < 1)
    return tr("Invalid CAD digest, placement revision or transform.");
  if (record.value("state") == "precise") {
    const auto evidence = record.value("scanEvidence").toObject();
    const auto inputs = evidence.value("inputs").toObject();
    if (evidence.value("workpieceId") != key
        || evidence.value("model") != (evidence.value("version") == 1 && !external ? QStringLiteral("GE-22") : model)
        || (external && inputs.value("step_file_sha256") != cad.value("fileSha256"))
        || (inputs.contains("mounting") && (inputs.value("placement_revision").toInt() != record.value("revision").toInt() - 1
                                            || inputs.value("workpiece_model") != model)))
      return tr("Precise evidence does not match the physical placement.");
    const double roughHand = fit.outwardNormals.determinant();
    fit = storedCorner(decodeObservations(evidence, true, QString::fromLatin1(revision)), external);
    if (!fit.workpieceInBase) return fit.diagnostic;
    if (roughHand * fit.outwardNormals.determinant() <= 0.0)
      return tr("Rough and Precise datum normals have opposite handedness.");
  } else if (record.value("state") != "rough" || record.contains("scanEvidence")) return tr("Invalid placement state.");
  // Only the axis lines and the corner (within import tolerance) are known before CAD loads.
  M3d axes = fit.workpieceInBase->topLeftCorner<3, 3>();
  const auto rotation = saved->topLeftCorner<3, 3>();
  for (int axis = 0; axis < 3; ++axis)
    if (axes.col(axis).dot(rotation.col(axis)) < 0.0) axes.col(axis) *= -1.0;
  if ((saved->topRightCorner<3, 1>() - fit.workpieceInBase->topRightCorner<3, 1>()).norm() > 2 * RoboCrap3D::nativeXyzToleranceMm()
      || (rotation - axes).norm() > GeomConst::Eps)
    return tr("Accepted transform disagrees with its measured Native XYZ placement.");
  return {};
}

SceneEndGaugePlacement::SceneEndGaugePlacement(SceneModel* scene) : m_scene(scene)
{
  connect(scene, &SceneModel::stepLoaded, this, &SceneEndGaugePlacement::onStepLoaded);
  connect(scene, &SceneModel::objectRemoved, this, &SceneEndGaugePlacement::onRemoved);
}

void SceneEndGaugePlacement::onRemoved(quint32 id)
{
  if (m_external && id == m_external->target) {
    cancel();
    emit workpiecePreviewChanged({{"error", tr("The placement target was removed.")}});
  }
  if (id != m_endGaugeId) return;
  if (!m_external) cancel();
  m_endGaugeId = 0;
  emit invalidated();
}

const SceneWorkpiece* SceneEndGaugePlacement::mount(quint32 target) const
{
  const auto* object = m_scene->findObject(target);
  return object ? object->workpiece() : nullptr;
}

SceneWorkpiece SceneEndGaugePlacement::gaugeSource() const
{
  SceneWorkpiece source;
  source.workpieceId = GaugeKey;
  source.modelSha256 = m_datums.revision;
  source.modelPath = SceneWorkpiece::endGaugeCadPath();
  source.placementRecord = m_scene->section("endGauge").value("placement").toObject();
  return source;
}

QJsonObject SceneWorkpiece::nextPlacementRecord(const QJsonObject& observations, const QString& roughFile, bool precise) const
{
  const int previous = placementRecord.value("revision").toInt();
  const int revision = previous == std::numeric_limits<int>::max() ? 0 : previous + 1;
  QJsonObject record{{"revision", revision}, {"state", precise ? "precise" : "rough"},
                     {"roughInput", precise ? roughInput() : QJsonObject{{"file", encodeSettingsPath(roughFile)}, {"observations", observations}}}};
  if (precise) record.insert("scanEvidence", observations);
  return record;
}

SceneEndGaugePlacement::Location SceneEndGaugePlacement::locate(QJsonObject record, SceneWorkpiece workpiece) const
{
  const bool external = workpiece.external();
  const auto& cad = external ? workpiece.imported.datums : m_datums;
  if (!cad.error.isEmpty()) return cad.error;
  if (cad.revision.isEmpty()) return tr("Waiting for workpiece CAD.");
  if (record.value("revision").toInt() < 1 || workpiece.modelSha256 != cad.revision)
    return tr("The placement revision or native CAD association is invalid.");
  const bool precise = record.value("state") == "precise";
  const auto rough = record.value("roughInput").toObject().value("observations").toObject();
  const auto input = precise ? record.value("scanEvidence").toObject() : rough;
  if (input.contains("workpieceId") && input.value("workpieceId") != workpiece.workpieceId)
    return tr("Observations belong to another workpiece.");
  if (external ? input.value("version") != 2 || input.value("model") != rough.value("model")
               : input.value("model") != (input.value("version") == 1 ? "GE-22" : "EG22"))
    return tr("Observation model differs from its placement.");
  if (precise && external && input.value("inputs").toObject().value("step_file_sha256") != workpiece.imported.fileSha256)
    return tr("The STEP bytes differ from the measured placement.");
  const auto decoded = decodeObservations(input, precise, cad.revision);
  if (const auto* error = std::get_if<QString>(&decoded)) return *error;
  const auto& observations = std::get<EndGaugeObservations>(decoded);
  const auto fit = fitPlacement(workpiece, observations);
  if (!fit.workpieceInBase) return fit.diagnostic;
  if (record.contains("workpieceInBase")) {
    const auto saved = readFrame(record.value("workpieceInBase"));
    if (!saved || (*saved - *fit.workpieceInBase).cwiseAbs().maxCoeff() > GeomConst::Eps)
      return tr("Saved workpiece transform disagrees with the measured and native datum planes.");
  } else {
    record.insert("workpieceInBase", frameRows(*fit.workpieceInBase));
  }
  workpiece.workpieceInBase = *fit.workpieceInBase;
  workpiece.observationsSha256 = inputDigest(input);
  workpiece.source = input.value("source").toString();
  workpiece.placementRevision = record.value("revision").toInt();
  workpiece.refined = precise;
  Candidate candidate;
  candidate.previous = std::exchange(workpiece.placementRecord, std::move(record));
  candidate.mount = std::move(workpiece);
  candidate.radiusMm = observations.physicalBallRadiusMm;
  for (const auto& residuals : fit.planeResidualsMm) {
    double squares = 0.0;
    for (const double value : residuals) squares += value * value;
    candidate.planes.append(QVariantMap{{"count", residuals.size()}, {"rms", std::sqrt(squares / residuals.size())}});
  }
  return candidate;
}

QString SceneEndGaugePlacement::publish(Location result, bool save, quint32 target)
{
  if (const auto* reason = std::get_if<QString>(&result)) return *reason;
  if (m_scene->ownsInput(target)) return tr("The current robot attempt owns this placement.");
  const auto& candidate = std::get<Candidate>(result);
  const auto& mount = candidate.mount;
  const auto& key = mount.workpieceId;
  if (fileDigest(mount.modelPath) != (mount.external() ? mount.imported.fileSha256 : mount.modelSha256))
    return tr("The CAD file changed since loading. Select it again.");
  const auto* object = m_scene->findObject(target);
  const auto* prior = object ? object->workpiece() : nullptr;
  if (target && (!prior || prior->workpieceId != key)) return tr("The placement target was removed.");
  const bool moved = !prior || prior->placementRevision != mount.placementRevision
      || prior->observationsSha256 != mount.observationsSha256 || prior->refined != mount.refined
      || prior->modelSha256 != mount.modelSha256 || prior->modelPath != mount.modelPath || (mount.external() && !prior->imported.source);
  const bool update = moved || prior->placementRecord != mount.placementRecord;
  auto error = update ? m_scene->stagePlacement(target, mount, false) : m_scene->restorePlacementDrawing(key);
  if (save && error.isEmpty()) {
    const auto section = mount.sectionName();
    const auto previous = m_scene->section(section);
    if ((!previous.isEmpty() && previous.value("id") != key) || previous.value("placement").toObject() != candidate.previous)
      error = tr("The physical placement changed before Apply.");
    else {
      const auto retained = previous.value("cad").toObject().value("modelSha256") == mount.modelSha256
          ? previous.value("planar") : QJsonValue(QJsonValue::Null);
      const QJsonObject cad{{"file", encodeSettingsPath(mount.modelPath)}, {"modelSha256", mount.modelSha256},
                            {"fileSha256", mount.external() ? mount.imported.fileSha256 : mount.modelSha256}};
      const QJsonObject owner{{"id", key}, {"model", mount.modelName()}, {"placement", mount.placementRecord},
                              {"cad", cad}, {"planar", retained.isUndefined() ? QJsonValue(QJsonValue::Null) : retained}};
      error = m_scene->commitSections({{section, owner}});
    }
  }
  if (!error.isEmpty()) {
    const auto restore = m_scene->restorePlacementDrawing(key);
    return restore.isEmpty() ? error : error + QLatin1Char('\n') + restore;
  }
  if (!mount.external()) m_gaugeError.clear();
  if (!update) return {};
  const auto* accepted = m_scene->acceptStagedPlacement(key);
  if (moved && target) m_scene->removePlacementPaths(target);
  if (!mount.external()) {
    m_endGaugeId = accepted->objectId();
    if (moved) emit invalidated();
  }
  if (moved) emit placementChanged(accepted->objectId());
  if (mount.external() && save && !mount.refined) emit workpieceLocated(accepted->objectId());
  return {};
}

QString SceneEndGaugePlacement::reload()
{
  m_gaugeError = restore();
  return m_gaugeError;
}

QString SceneEndGaugePlacement::changedCad(const QString& section)
{
  auto owner = m_scene->section(section);
  owner.insert("planar", QJsonValue::Null);
  const auto error = m_scene->commitSections({{section, owner}});
  const auto reason = tr("The imported CAD revision changed. Locate it again and assign the three faces.");
  return error.isEmpty() ? reason : reason + " " + error;
}

QString SceneEndGaugePlacement::restore()
{
  if (m_datums.revision.isEmpty()) m_datums = m_scene->nativeXyzDatums(SceneWorkpiece::endGaugeCadPath());
  if (!m_datums.error.isEmpty()) return m_datums.error;
  if (m_datums.revision.isEmpty()) return tr("Waiting for EG22 CAD.");
  const auto owner = m_scene->section("endGauge");
  if (!owner.contains("placement")) return {};
  if (owner.value("cad").toObject().value("modelSha256") != m_datums.revision)
    return changedCad("endGauge");
  if (mount(m_endGaugeId)) return m_scene->workpieceRevisionError(m_endGaugeId, m_datums.revision);
  const auto source = gaugeSource();
  return publish(locate(source.placementRecord, source), false, m_endGaugeId);
}

ThreePlaneFit SceneEndGaugePlacement::fitPlacement(const SceneWorkpiece& target, const EndGaugeObservations& observations) const
{
  return target.external() ? observations.fit(target.imported.datums) : observations.fitGauge(m_datums);
}

StatusMessage SceneEndGaugePlacement::recordStatus(quint32 target) const
{
  if (target == m_endGaugeId && !m_gaugeError.isEmpty()) return {m_gaugeError, Status::Error};
  const auto* mounted = mount(target);
  if (!mounted || mounted->placementRevision < 1) return {tr("The workpiece has no accepted placement."), Status::Guidance};
  if (mounted->external() && !mounted->imported.source)
    return {tr("STEP unavailable: %1. %2").arg(mounted->modelPath, mounted->imported.datums.error), Status::Error};
  return {};
}

QVariantMap SceneEndGaugePlacement::preview(const QUrl& url)
{
  RoughDraft fixture;
  auto& draft = m_external ? *m_external : fixture;
  if (!m_external) {
    draft.source = gaugeSource();
    draft.target = m_endGaugeId;
    const auto owner = m_scene->section("endGauge");
    const auto input = owner.contains("placement") ? draft.source.roughInput() : owner.value("firstUse").toObject();
    draft.roughFile = resolveSettingsPath(input.value("file").toString());
    draft.observations = input.value("observations").toObject();
  }
  if (!url.isEmpty()) {
    draft.roughFile = resolveSettingsPath(url.toLocalFile());
    auto [input, error] = readObjectFile(draft.roughFile);
    draft.observations = std::move(input);
    draft.inputError = draft.observations.isEmpty() && error.isEmpty() ? tr("The measurements document is empty.") : error;
  }
  return stagePreview(draft);
}

QVariantMap SceneEndGaugePlacement::stagePreview(const RoughDraft& draft)
{
  if (m_scene->ownsInput(draft.target)) return {{"error", tr("The current robot attempt owns this placement.")}};
  m_draft.reset();
  const auto& source = draft.source;
  const auto& prior = source.placementRecord;
  const auto& cad = source.external() ? source.imported.datums : m_datums;
  QVariantMap view{{"file", draft.roughFile}, {"cadFile", source.modelPath}};
  QString error = m_scene->restorePlacementDrawing(source.workpieceId);
  if (error.isEmpty()) error = draft.inputError;
  if (error.isEmpty()) error = cad.error;
  if (error.isEmpty() && cad.revision.isEmpty()) {
    if (draft.request || !source.external()) {
      error = tr("Loading CAD…");
      view.insert("waiting", true);
    }
  } else if (error.isEmpty() && fileDigest(source.modelPath) != (source.external() ? source.imported.fileSha256 : cad.revision)) {
    error = source.external() ? tr("The STEP source is unavailable or has changed. Select the CAD file again.")
                              : tr("EG22 CAD is unavailable or has changed.");
  }
  if (error.isEmpty() && !cad.revision.isEmpty() && !draft.observations.isEmpty()) {
    const auto currentCad = m_scene->section(source.sectionName()).value("cad").toObject();
    const bool same = prior.value("state") == "rough" && currentCad.value("modelSha256") == cad.revision
        && source.roughInput().value("observations") == draft.observations
        && resolveSettingsPath(source.roughInput().value("file").toString()) == draft.roughFile;
    auto record = same ? prior : source.nextPlacementRecord(draft.observations, draft.roughFile, false);
    auto result = locate(record, source);
    if (const auto* reason = std::get_if<QString>(&result)) error = *reason;
    else {
      auto candidate = std::get<Candidate>(std::move(result));
      error = m_scene->stagePlacement(draft.target, candidate.mount, true);
      if (error.isEmpty()) {
        view.insert("planes", candidate.planes);
        view.insert("ballRadius", candidate.radiusMm);
        view.insert("ready", true);
        m_draft = std::move(candidate);
      }
    }
  }
  if (!view.contains("planes") && source.external() && draft.observations.value("version") == 2) {
    const auto groups = draft.observations.value("roughPoints").toObject();
    QVariantList rows;
    for (const auto axis : {"X", "Y", "Z"})
      rows.append(QVariantMap{{"count", groups.value(axis).toArray().size()}});
    view.insert("planes", rows);
    view.insert("ballRadius", draft.observations.value("ballRadiusMm").toDouble());
  }
  view.insert("error", error);
  return view;
}

QVariantMap SceneEndGaugePlacement::openWorkpiece(quint32 target)
{
  cancel();
  auto& draft = m_external.emplace();
  const auto* object = m_scene->findObject(target);
  if (!object || object->kind() != SceneObject::Workpiece) {
    for (const auto* placed : m_scene->objectList())
      if (placed->kind() == SceneObject::Workpiece) { object = placed; break; }
  }
  if (object && object->kind() == SceneObject::Workpiece) {
    draft.target = object->objectId();
    draft.source = *object->workpiece();
    const auto input = draft.source.roughInput();
    draft.roughFile = resolveSettingsPath(input.value("file").toString());
    draft.observations = input.value("observations").toObject();
  } else {
    draft.source.workpieceId = QUuid::createUuid().toString(QUuid::WithoutBraces);
  }
  return stagePreview(draft);
}

QVariantMap SceneEndGaugePlacement::selectWorkpieceCad(const QUrl& url)
{
  if (!m_external) return {{"error", tr("Open Locate Workpiece first.")}};
  auto& draft = *m_external;
  draft.source.imported = {};
  draft.source.modelSha256.clear();
  draft.source.modelPath = resolveSettingsPath(url.toLocalFile());
  draft.request = 0;
  if (stepPath(draft.source.modelPath)) draft.request = m_scene->requestStep(draft.source.modelPath);
  else draft.source.imported.datums.error = tr("Select a .stp or .step file.");
  return stagePreview(draft);
}

void SceneEndGaugePlacement::restoreExternal()
{
  const auto owner = m_scene->section("workpiece");
  if (owner.isEmpty()) return;
  SceneWorkpiece source;
  source.workpieceId = owner.value("id").toString();
  source.placementRecord = owner.value("placement").toObject();
  const auto cad = owner.value("cad").toObject();
  source.modelPath = resolveSettingsPath(cad.value("file").toString());
  source.modelSha256 = cad.value("modelSha256").toString();
  source.refined = source.placementRecord.value("state") == "precise";
  source.placementRevision = source.placementRecord.value("revision").toInt();
  source.imported.datums.error = tr("Loading STEP: %1").arg(source.modelPath);
  auto* object = m_scene->addUnavailableWorkpiece(source);
  if (object) m_restoring = {m_scene->requestStep(source.modelPath), object->objectId()};
}

void SceneEndGaugePlacement::finishRestore(quint32 target, const RoboCrap3D::StepImport& imported)
{
  auto* object = m_scene->findObject(target);
  if (!object || !object->workpiece() || object->workpiece()->imported.source) return;
  auto source = *object->workpiece();
  source.imported = imported;
  QString error = imported.datums.error;
  const auto savedBytes = m_scene->section("workpiece").value("cad").toObject().value("fileSha256");
  if (error.isEmpty() && (source.modelSha256 != imported.datums.revision
                          || (!savedBytes.isNull() && savedBytes.toString() != imported.fileSha256)))
    error = fileDigest(source.modelPath) == imported.fileSha256 ? changedCad(source.sectionName())
        : tr("STEP changed during import. Select it again in Locate Workpiece.");
  if (error.isEmpty()) error = publish(locate(source.placementRecord, source), false, target);
  if (!error.isEmpty()) {
    const auto reason = tr("%1: %2").arg(source.modelPath, error);
    object->setWorkpieceError(reason);
    emit restoreFailed(reason);
  }
  if (m_external && m_external->target == target && !m_external->request
      && m_external->source.modelPath == source.modelPath && !m_external->source.imported.source) {
    m_external->source = *object->workpiece();
    emit workpiecePreviewChanged(stagePreview(*m_external));
  }
}

void SceneEndGaugePlacement::onStepLoaded(quint64 request, const RoboCrap3D::StepImport& imported)
{
  if (request && request == m_restoring.first) {
    const auto target = m_restoring.second;
    m_restoring = {};
    finishRestore(target, imported);
    return;
  }
  if (!m_external || m_external->request != request) return;
  m_external->request = 0;
  m_external->source.imported = imported;
  m_external->source.modelSha256 = imported.datums.revision;
  emit workpiecePreviewChanged(stagePreview(*m_external));
}

QString SceneEndGaugePlacement::apply()
{
  if (!m_draft) return tr("Select valid measurements and CAD before applying.");
  const auto key = m_draft->mount.workpieceId; // Publishing can close this editor.
  const auto target = m_external ? m_external->target : m_endGaugeId;
  if (m_scene->ownsInput(target)) return tr("The current robot attempt owns this placement.");
  const auto error = publish(*m_draft, true, target);
  if (error.isEmpty()) m_draft.reset();
  else if (const auto restore = m_scene->restorePlacementDrawing(key); !restore.isEmpty()) {
    if (!m_external) m_gaugeError = restore;
    return error + QLatin1Char('\n') + restore;
  }
  return error;
}

void SceneEndGaugePlacement::cancel()
{
  m_draft.reset();
  const auto error = m_scene->restorePlacementDrawing(m_external ? m_external->source.workpieceId : GaugeKey);
  if (!error.isEmpty()) {
    if (m_external) emit workpiecePreviewChanged({{"error", error}});
    else m_gaugeError = error;
  }
  m_external.reset();
}

QString SceneEndGaugePlacement::commit(quint32 target, const QJsonObject& document)
{
  const auto inputs = document.value("inputs").toObject();
  const auto mounting = inputs.value("mounting").toObject();
  const auto* mounted = mount(target);
  if (!mounted || mounted->workpieceId != document.value("workpieceId").toString()
      || mounted->modelName() != document.value("model")
      || mounted->placementRevision != inputs.value("placement_revision").toInt()
      || mounted->observationsSha256 != mounting.value("observations_sha256").toString()
      || frameRows(mounted->workpieceInBase) != mounting.value("workpiece_in_base").toArray())
    return tr("The sampled workpiece placement changed.");
  if (const auto error = recordError(target); !error.isEmpty()) return error;
  const auto* viewport = m_scene->viewport();
  if (!viewport || viewport->workpieceModelRevision(target) != mounted->modelSha256)
    return tr("The displayed workpiece CAD differs from the measured placement.");
  const auto next = mounted->nextPlacementRecord(document, mounted->roughInput().value("file").toString(), true);
  return publish(locate(next, *mounted), true, target);
}
