#include "sceneendgaugeplacement.h"

#include "probesettingsio.h"
#include "scenecalibration.h"
#include "geometry/endgaugefit.h"
#include "geometry/utils.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFileInfo>
#include <QJsonArray>
#include <QLockFile>
#include <QSet>
#include <QUuid>
#include <filesystem>
#include <limits>

using namespace ProbeSettingsIo;

const QString SceneEndGaugePlacement::StorePath = QStringLiteral(ROBOCRAP_SETTINGS_DIR "/workpiece_placements.json");

namespace {

const QString PreciseGaugePath = QStringLiteral(ROBOCRAP_SETTINGS_DIR "/EG22_precise.json");

const QString RoughPath = QStringLiteral(ROBOCRAP_SETTINGS_DIR "/EG22_rough.json");
const auto& GaugeKey = SceneWorkpiece::GaugeKey;
const QDir Settings(QStringLiteral(ROBOCRAP_SETTINGS_DIR));

QString portablePath(const QString& path)
{
  const QString relative = Settings.relativeFilePath(path);
  return relative.startsWith("../") ? path : relative;
}

bool stepPath(const QString& path)
{
  const auto suffix = QFileInfo(path).suffix().toLower();
  return suffix == "stp" || suffix == "step";
}

std::pair<QJsonObject, QString> readStore()
{
  std::error_code error;
  const auto status = std::filesystem::symlink_status(SceneEndGaugePlacement::StorePath.toStdWString(), error);
  if (status.type() == std::filesystem::file_type::not_found)
    return {QJsonObject{{"version", 1}, {"placements", QJsonObject{}}}, {}};
  const auto [store, reason] = readObjectFile(SceneEndGaugePlacement::StorePath);
  if (!reason.isEmpty()) return {{}, reason};
  const auto records = store.value("placements");
  if (store.value("version") != 1 || !records.isObject())
    return {{}, QObject::tr("Invalid workpiece placement store.")};
  for (const auto& record : records.toObject())
    if (!record.isObject() || record.toObject().value("revision").toInt() < 1)
      return {{}, QObject::tr("Invalid active placement revision.")};
  return {store, {}};
}

QString replaceRecord(const QString& key, const QJsonObject& previous, const QJsonObject& next)
{
  QLockFile lock(SceneEndGaugePlacement::StorePath + QStringLiteral(".lock"));
  if (!lock.tryLock(0)) return QObject::tr("Cannot lock %1.").arg(SceneEndGaugePlacement::StorePath);
  auto [store, error] = readStore();
  if (!error.isEmpty()) return error;
  auto placements = store.value("placements").toObject();
  if (placements.value(key).toObject() != previous)
    return QObject::tr("The placement changed on disk. Restart to reload its accepted inputs.");
  if (previous == next) return {};
  if (next.isEmpty()) placements.remove(key);
  else placements.insert(key, next);
  store.insert("placements", placements);
  return writeSettingsDocument(SceneEndGaugePlacement::StorePath, store);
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
      || QUuid(inputs.value("refine_job_id").toString()).isNull() || inputs.value("refine_job_revision").toInt() < 1
      || provenance != "measured" || digest.size() != 64 || QByteArray::fromHex(digest).toHex() != digest
      || inputs.value("robot_model").toString().trimmed().isEmpty() || setup.value("probe").toString().trimmed().isEmpty())
    return SceneEndGaugePlacement::tr("Invalid scan identity, acquisition or mounting provenance.");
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
  if (source != QStringLiteral("synthetic") && source != QStringLiteral("measured"))
    return SceneEndGaugePlacement::tr("Expected a synthetic or measured source.");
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

QString inputDigest(const QJsonObject& observations)
{
  return QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(observations).toJson(QJsonDocument::Compact),
                                                     QCryptographicHash::Sha256).toHex());
}

} // namespace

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
  source.placementRecord = m_record;
  return source;
}

QJsonObject SceneWorkpiece::nextPlacementRecord(const QJsonObject& observations, const QString& roughFile, bool precise) const
{
  const int previous = placementRecord.value("revision").toInt();
  const int revision = previous == std::numeric_limits<int>::max() ? 0 : previous + 1;
  QJsonObject record{{"revision", revision}, {"model", external() ? observations.value("model").toString() : QStringLiteral("EG22")},
                     {"modelFile", external() ? portablePath(modelPath) : QStringLiteral("EG22.brep")},
                     {"modelSha256", modelSha256}, {"datumCorrespondence", "Native XYZ"},
                     {"state", precise ? "precise" : "rough"}, {"roughFile", roughFile}, {"observations", observations},
                     {"legacyMountings", placementRecord.value("modelSha256") == modelSha256 ? placementRecord.value("legacyMountings").toArray() : QJsonArray{}}};
  if (!external() && !precise && observations.value("version") == 1) {
    QFile file(roughFile);
    if (file.open(QIODevice::ReadOnly)) {
      const auto bytes = file.readAll();
      if (file.error() == QFileDevice::NoError && QJsonDocument::fromJson(bytes).object() == observations) {
        const auto lf = QByteArray(bytes).replace("\r\n", "\n");
        auto aliases = record.value("legacyMountings").toArray();
        for (const auto& text : {lf, QByteArray(lf).replace("\n", "\r\n")}) {
          const QString hash = QString::fromLatin1(QCryptographicHash::hash(text, QCryptographicHash::Sha256).toHex());
          if (!aliases.contains(hash)) aliases.append(hash);
        }
        record.insert("legacyMountings", aliases);
      }
    }
  }
  if (precise) record.insert("roughInput", placementRecord.value(placementRecord.contains("roughInput") ? "roughInput" : "observations"));
  return record;
}

std::variant<SceneEndGaugePlacement::Candidate, QString> SceneEndGaugePlacement::locate(QJsonObject record, SceneWorkpiece source) const
{
  const bool external = source.external();
  const auto& cad = external ? source.imported.datums : m_datums;
  if (!cad.error.isEmpty()) return cad.error;
  if (cad.revision.isEmpty()) return tr("Waiting for workpiece CAD.");
  if (record.value("revision").toInt() < 1 || record.value("modelSha256") != cad.revision
      || record.value("datumCorrespondence") != "Native XYZ")
    return tr("The placement revision or its native CAD association is invalid.");
  if (!record.value("roughFile").isString() || !record.value("legacyMountings").isArray())
    return tr("Missing observation provenance.");
  const bool precise = record.value("state") == "precise";
  if (precise && !record.value("roughInput").isObject()) return tr("Missing original rough observations.");
  if (!precise && record.value("state") != "rough") return tr("Invalid active placement state.");
  const auto input = record.value("observations").toObject();
  const auto inputs = input.value("inputs").toObject();
  if (precise && inputs.contains("mounting") && (inputs.value("placement_revision").toInt() < 1
      || inputs.value("placement_revision").toInt() != record.value("revision").toInt() - 1
      || inputs.value("workpiece_model") != record.value("model")))
    return tr("The sampled model or previous placement revision disagrees with the precise record.");
  if (external) {
    if (input.value("version") != 2 || record.value("model") != input.value("model")
        || (precise && inputs.value("step_file_sha256") != source.imported.fileSha256)
        || Settings.absoluteFilePath(record.value("modelFile").toString()) != source.modelPath)
      return tr("Invalid external STEP or observation association.");
  } else if (record.value("model") != "EG22" || record.value("modelFile") != "EG22.brep"
             || input.value("model") != (input.value("version") == 1 ? "GE-22" : "EG22"))
    return tr("Expected EG22 observations and its built-in CAD.");
  if (input.contains("workpieceId") && input.value("workpieceId") != source.workpieceId)
    return tr("Observations belong to another workpiece.");
  const auto decoded = decodeObservations(input, precise, cad.revision);
  if (const auto* error = std::get_if<QString>(&decoded)) return *error;
  const auto& observations = std::get<EndGaugeObservations>(decoded);
  const auto fit = fitPlacement(source, observations);
  if (!fit.workpieceInBase) return fit.diagnostic;
  Candidate candidate;
  candidate.previous = source.placementRecord;
  candidate.mount = std::move(source);
  auto& gauge = candidate.mount;
  gauge.workpieceInBase = *fit.workpieceInBase;
  gauge.observationsSha256 = inputDigest(input);
  gauge.source = input.value("source").toString();
  gauge.modelSha256 = record.value("modelSha256").toString();
  gauge.placementRevision = record.value("revision").toInt();
  gauge.refined = precise;
  gauge.roughMountingDigests.clear();
  for (const auto& value : record.value("legacyMountings").toArray()) {
    const auto hash = value.toString().toLatin1();
    if (hash.size() != 64 || QByteArray::fromHex(hash).toHex() != hash) return tr("Invalid legacy mounting digest.");
    gauge.roughMountingDigests.append(value.toString());
  }
  if (record.contains("workpieceInBase")) {
    const auto saved = readFrame(record.value("workpieceInBase"));
    if (!saved || (*saved - gauge.workpieceInBase).cwiseAbs().maxCoeff() > GeomConst::Eps)
      return tr("Saved workpiece transform disagrees with its observations.");
  } else {
    record.insert("workpieceInBase", frameRows(gauge.workpieceInBase));
    record.insert("fitDiagnostic", fit.diagnostic);
  }
  gauge.placementRecord = std::move(record);
  candidate.radiusMm = observations.physicalBallRadiusMm;
  for (const auto& residuals : fit.planeResidualsMm) {
    double squares = 0.0;
    for (const double value : residuals) squares += value * value;
    candidate.planes.append(QVariantMap{{"count", residuals.size()}, {"rms", std::sqrt(squares / residuals.size())}});
  }
  return candidate;
}

QString SceneEndGaugePlacement::publish(const Candidate& candidate, bool save, quint32 target)
{
  const auto& mount = candidate.mount;
  const auto& key = mount.workpieceId;
  if (fileDigest(mount.modelPath) != (mount.external() ? mount.imported.fileSha256 : mount.modelSha256))
    return tr("The CAD file changed since loading. Select it again.");
  const auto* object = m_scene->findObject(target);
  const auto* prior = object ? object->workpiece() : nullptr;
  if (target && (!prior || prior->workpieceId != key)) return tr("The placement target was removed.");
  const bool moved = !prior || prior->placementRevision != mount.placementRevision
      || prior->observationsSha256 != mount.observationsSha256 || prior->refined != mount.refined
      || prior->modelPath != mount.modelPath || (mount.external() && !prior->imported.source);
  const bool update = moved || (mount.external() && prior->placementRecord != mount.placementRecord);
  auto error = update ? m_scene->stagePlacement(target, mount, false) : m_scene->restorePlacementDrawing(key);
  if (error.isEmpty()) error = replaceRecord(key, save ? candidate.previous : mount.placementRecord, mount.placementRecord);
  if (!error.isEmpty()) {
    const auto restore = m_scene->restorePlacementDrawing(key);
    return restore.isEmpty() ? error : error + QLatin1Char('\n') + restore;
  }
  if (!mount.external()) {
    m_record = mount.placementRecord;
    m_gaugeError.clear();
  }
  if (!update) return {};
  const auto* accepted = m_scene->acceptStagedPlacement(key);
  if (moved && target) m_scene->removeObjects(m_scene->refinePathIds({}, target));
  if (!mount.external()) {
    m_endGaugeId = accepted->objectId();
    emit invalidated();
  } else if (save) emit workpieceLocated(accepted->objectId());
  return {};
}

QString SceneEndGaugePlacement::reload()
{
  m_gaugeError = restore();
  return m_gaugeError;
}

QString SceneEndGaugePlacement::restore()
{
  if (m_datums.revision.isEmpty()) m_datums = m_scene->nativeXyzDatums(SceneWorkpiece::endGaugeCadPath());
  if (!m_datums.error.isEmpty()) return m_datums.error;
  if (m_datums.revision.isEmpty()) return tr("Waiting for EG22 CAD.");
  const auto [store, error] = readStore();
  if (!error.isEmpty()) return error;
  auto record = store.value("placements").toObject().value(GaugeKey).toObject();
  const bool migrate = record.isEmpty();
  if (migrate) {
    if (!m_record.isEmpty()) return tr("The active EG22 record was removed on disk.");
    const auto [input, reason] = readObjectFile(RoughPath);
    if (!reason.isEmpty()) return reason;
    record = gaugeSource().nextPlacementRecord(input, RoughPath, false);
    record.insert("roughFile", QStringLiteral("EG22_rough.json"));
    // Old Refine Jobs may identify the prior mounting by either newline convention.
    const auto [history, historicalError] = readObjectFile(PreciseGaugePath);
    if (historicalError.isEmpty() && history.value("workpieceId").toString(GaugeKey) == GaugeKey
        && history.value("inputs").toObject().value("model_sha256") == m_datums.revision) {
      auto aliases = record.value("legacyMountings").toArray();
      for (const auto& hash : history.value("rough_mounting_sha256").toArray())
        if (!aliases.contains(hash)) aliases.append(hash);
      record.insert("legacyMountings", aliases);
    }
  } else {
    if (!record.contains("workpieceInBase")) return tr("Missing accepted EG22 transform.");
    if (record.value("modelSha256") != m_datums.revision) {
      // Keep the disk revision for an explicit Locate against the replacement CAD.
      m_record = record;
      return tr("EG22 CAD has changed. Locate it again and reassign the saved faces.");
    }
    if (record == m_record && mount(m_endGaugeId)) return m_scene->workpieceRevisionError(m_endGaugeId, m_datums.revision);
  }
  const auto result = locate(record, gaugeSource());
  if (const auto* reason = std::get_if<QString>(&result)) return *reason;
  return publish(std::get<Candidate>(result), migrate, m_endGaugeId);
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
  if (mounted->external() && !mounted->imported.source) return {tr("The placed STEP solid is unavailable."), Status::Error};
  const auto [store, error] = readStore();
  if (!error.isEmpty()) return {error, Status::Error};
  if (store.value("placements").toObject().value(mounted->workpieceId).toObject() != mounted->placementRecord)
    return {tr("The workpiece placement changed on disk. Reload its accepted placement."), Status::Error};
  return {};
}

QVariantMap SceneEndGaugePlacement::preview(const QUrl& url)
{
  RoughDraft fixture;
  auto& draft = m_external ? *m_external : fixture;
  if (!m_external) {
    draft.source = gaugeSource();
    draft.target = m_endGaugeId;
    draft.roughFile = Settings.absoluteFilePath(m_record.value("roughFile").toString(RoughPath));
    draft.observations = m_record.value(m_record.contains("roughInput") ? "roughInput" : "observations").toObject();
  }
  if (!url.isEmpty() || (!m_external && draft.observations.isEmpty())) {
    if (!url.isEmpty()) draft.roughFile = url.toLocalFile();
    auto [input, error] = readObjectFile(draft.roughFile);
    draft.observations = std::move(input);
    draft.inputError = draft.observations.isEmpty() && error.isEmpty() ? tr("The measurements document is empty.") : error;
  }
  return stagePreview(draft);
}

QVariantMap SceneEndGaugePlacement::stagePreview(const RoughDraft& draft)
{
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
    const auto file = portablePath(draft.roughFile);
    const bool same = prior.value("state") == "rough" && prior.value("modelSha256") == cad.revision
        && prior.value("observations") == draft.observations
        && (!source.external() || prior.value("modelFile") == portablePath(source.modelPath));
    auto record = same ? prior : source.nextPlacementRecord(draft.observations, draft.roughFile, false);
    record.insert("roughFile", file);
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
  if (object && object->kind() == SceneObject::Workpiece) {
    draft.target = target;
    draft.source = *object->workpiece();
    const auto& record = draft.source.placementRecord;
    draft.roughFile = Settings.absoluteFilePath(record.value("roughFile").toString());
    draft.observations = record.value(record.contains("roughInput") ? "roughInput" : "observations").toObject();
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
  draft.source.modelPath = url.toLocalFile();
  draft.request = 0;
  if (stepPath(draft.source.modelPath)) draft.request = m_scene->requestStep(draft.source.modelPath);
  else draft.source.imported.datums.error = tr("Select a .stp or .step file.");
  return stagePreview(draft);
}

QString SceneEndGaugePlacement::removeExternal(const SceneWorkpiece& mount)
{
  return replaceRecord(mount.workpieceId, mount.placementRecord, {});
}

void SceneEndGaugePlacement::restoreExternal()
{
  const auto [store, error] = readStore();
  if (!error.isEmpty()) return; // Gauge restoration reports errors in the same store.
  const auto records = store.value("placements").toObject();
  for (auto it = records.begin(); it != records.end(); ++it) {
    if (QUuid(it.key()).isNull()) continue;
    SceneWorkpiece source;
    source.workpieceId = it.key();
    source.placementRecord = it.value().toObject();
    source.modelPath = Settings.absoluteFilePath(source.placementRecord.value("modelFile").toString());
    const bool valid = stepPath(source.modelPath) && source.placementRecord.contains("workpieceInBase");
    source.imported.datums.error = valid ? tr("Loading STEP…") : tr("Invalid saved STEP placement.");
    auto* object = m_scene->addUnavailableWorkpiece(source);
    if (object && valid) m_restoring.insert(m_scene->requestStep(source.modelPath), object->objectId());
  }
}

void SceneEndGaugePlacement::finishRestore(quint32 target, const RoboCrap3D::StepImport& imported)
{
  auto* object = m_scene->findObject(target);
  if (!object || !object->workpiece() || object->workpiece()->imported.source) return;
  auto source = *object->workpiece();
  source.imported = imported;
  QString error = imported.datums.error;
  if (error.isEmpty() && source.placementRecord.value("modelSha256") != imported.datums.revision)
    error = tr("The STEP revision changed. Select the CAD file in Locate Workpiece to reimport.");
  if (error.isEmpty()) {
    auto result = locate(source.placementRecord, source);
    if (const auto* reason = std::get_if<QString>(&result)) error = *reason;
    else error = publish(std::get<Candidate>(result), false, target);
  }
  if (!error.isEmpty()) object->setWorkpieceError(error);
  if (m_external && m_external->target == target && !m_external->request
      && m_external->source.modelPath == source.modelPath && !m_external->source.imported.source) {
    m_external->source = *object->workpiece();
    emit workpiecePreviewChanged(stagePreview(*m_external));
  }
}

void SceneEndGaugePlacement::onStepLoaded(quint64 request, const RoboCrap3D::StepImport& imported)
{
  if (const auto target = m_restoring.take(request)) {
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
  const auto candidate = *m_draft; // Publishing can change the selection and close this editor.
  const auto error = publish(candidate, true, m_external ? m_external->target : m_endGaugeId);
  if (error.isEmpty()) m_draft.reset();
  else if (const auto restore = m_scene->restorePlacementDrawing(candidate.mount.workpieceId); !restore.isEmpty()) {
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

QString SceneEndGaugePlacement::commit(quint32 target, const QJsonObject& document, const SceneCalibration& calibration)
{
  const auto inputs = document.value("inputs").toObject();
  const auto mounting = inputs.value("mounting").toObject();
  const auto* mounted = mount(target);
  if (!mounted || mounted->workpieceId != document.value("workpieceId").toString()
      || mounted->placementRecord.value("model") != document.value("model")
      || mounted->placementRevision != inputs.value("placement_revision").toInt()
      || mounted->observationsSha256 != mounting.value("observations_sha256").toString()
      || frameRows(mounted->workpieceInBase) != mounting.value("workpiece_in_base").toArray())
    return tr("The sampled workpiece placement changed.");
  const auto next = mounted->nextPlacementRecord(document, mounted->placementRecord.value("roughFile").toString(), true);
  const auto result = locate(next, *mounted);
  if (const auto* reason = std::get_if<QString>(&result)) return *reason;
  if (const auto error = calibration.savedPrimaryError(inputs.value("measuring_setup").toObject().value("primary").toObject());
      !error.isEmpty()) return error;
  return publish(std::get<Candidate>(result), true, target);
}
