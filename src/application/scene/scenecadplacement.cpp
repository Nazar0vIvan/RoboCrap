#include "scenecadplacement.h"

#include "jsondocumentio.h"
#include "geometry/threeplanefit.h"
#include "geometry/utils.h"
#include "viewport/assetpaths.h"
#include "viewport/occcontroller.h"

#include <QCryptographicHash>
#include <QFileInfo>
#include <QJsonArray>
#include <QUuid>
#include <limits>
#include <utility>

using namespace JsonDocumentIo;
using RoboCrap3D::encodeSettingsPath;
using RoboCrap3D::resolveSettingsPath;

namespace {

const auto& GaugeKey = SceneCadOwner::GaugeKey;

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

std::optional<M4d> readFrame(const QJsonValue& value)
{
  const auto rows = value.toArray();
  if (rows.size() != 4) return {};
  M4d frame;
  for (int r = 0; r < 4; ++r) {
    const auto row = rows.at(r).toArray();
    if (row.size() != 4) return {};
    for (int c = 0; c < 4; ++c) {
      if (!row.at(c).isDouble()) return {};
      frame(r, c) = row.at(c).toDouble();
    }
  }
  if (!frame.allFinite() || !isBasis(frame.block<3, 1>(0, 0), frame.block<3, 1>(0, 1), frame.block<3, 1>(0, 2))
      || frame.row(3) != Eigen::RowVector4d(0, 0, 0, 1)) return {};
  return frame;
}

bool isDigest(const QJsonValue& value)
{
  const auto hex = value.toString().toLatin1();
  return hex.size() == 64 && QByteArray::fromHex(hex).toHex() == hex;
}

std::variant<PlanarObservations, QString> decodeObservations(const QJsonObject& input)
{
  const auto groups = input.value("points").toObject();
  if (groups.size() != 3) return QObject::tr("Expected X, Y and Z groups in roughInput.points.");
  PlanarObservations observations;
  for (int axis = 0; axis < 3; ++axis) {
    const auto name = QStringLiteral("XYZ").mid(axis, 1);
    auto points = pointList(groups.value(name));
    if (!points) return QObject::tr("roughInput.points.%1 requires finite BASE XYZ triples.").arg(name);
    observations.ballCentres[axis] = std::move(*points);
  }
  return observations;
}

} // namespace

QString SceneCadPlacement::restoreOwners()
{
  for (bool external : {false, true}) {
    SceneCadOwner value;
    const auto section = external ? QStringLiteral("workpiece") : QStringLiteral("endGauge");
    const auto owner = m_scene->section(section);
    if (owner.isEmpty()) continue;
    if (!external && !owner.contains("placement")) {
      if (owner.contains("cad") || owner.contains("planar")) return tr("Unplaced EG22 cannot have CAD or a grid.");
      continue;
    }
    const auto cad = owner.value("cad").toObject();
    if (!isDigest(cad.value("modelSha256"))) return section + tr(": invalid cad.modelSha256.");
    value.modelSha256 = cad.value("modelSha256").toString();
    value.placementRecord = owner.value("placement").toObject();
    value.placementRevision = 1;
    const auto frame = readFrame(value.placementRecord.value("workpieceInBase"));
    if (!frame) return section + tr(": expected a rigid 4×4 placement.workpieceInBase.");
    value.workpieceInBase = *frame;
    const auto scan = value.placementRecord.value("scanEvidence").toObject();
    if (value.precise() && scan.value("session_folder").toString().trimmed().isEmpty())
      return section + tr(": missing placement.scanEvidence.session_folder.");
    if (owner.contains("planar")) {
      const auto definition = owner.value("planar").toObject();
      const auto planes = definition.value("planes").toArray();
      if (definition.size() != 3 || !definition.value("group").isDouble()
          || !definition.value("searchFeedMmS").isDouble() || planes.size() != 3)
        return section + tr(": expected only numeric planar.group and planar.searchFeedMmS, plus three planes.");
      for (int role = 0; role < 3; ++role) {
        const auto plane = planes.at(role).toObject();
        const auto prefix = section + QStringLiteral(".planar.%1Plane: ").arg(QStringLiteral("XYZ").at(role));
        const auto counts = plane.value("countsUV").toArray();
        const auto paddings = plane.value("paddingsMmLeftTopBottomRight").toArray();
        const auto skipped = plane.value("skippedUV");
        if (plane.size() != 4 || !plane.value("faceIndex").isDouble()
            || counts.size() != 2 || paddings.size() != 4 || !skipped.isArray())
          return prefix + tr("Expected only faceIndex, countsUV[2], paddingsMmLeftTopBottomRight[4] and skippedUV.");
        for (const auto& count : counts)
          if (!count.isDouble()) return prefix + tr("Invalid countsUV.");
        for (const auto& padding : paddings)
          if (!padding.isDouble()) return prefix + tr("Invalid padding.");
        for (const auto& cell : skipped.toArray()) {
          const auto pair = cell.toArray();
          if (pair.size() != 2 || !pair.at(0).isDouble() || !pair.at(1).isDouble())
            return prefix + tr("Invalid skippedUV.");
        }
      }
    }
    if (!external) {
      value.cadOwnerId = GaugeKey;
      value.modelPath = SceneCadOwner::endGaugeCadPath();
      if (value.precise()) {
        auto points = pointList(scan.value("observations"));
        if (!points) return tr("endGauge.placement.scanEvidence requires measured BASE triples.");
        value.data = std::move(*points);
      } else {
        auto decoded = decodeObservations(owner.value("roughInput").toObject());
        if (const auto* error = std::get_if<QString>(&decoded)) return section + ": " + *error;
        for (auto& group : std::get<PlanarObservations>(decoded).ballCentres)
          std::get<QList<V3d>>(value.data).append(std::move(group));
      }
      m_loadingGauge = std::move(value);
      continue;
    }
    value.cadOwnerId = owner.value("id").toString();
    value.modelPath = resolveSettingsPath(cad.value("file").toString());
    if (QUuid(value.cadOwnerId).isNull() || !stepPath(value.modelPath))
      return tr("Invalid workpiece id or STEP path.");
    value.data.emplace<RoboCrap3D::StepImport>().datums.error = tr("STEP not loaded: %1").arg(value.modelPath);
    auto* object = m_scene->addUnavailableWorkpiece(value);
    if (!object) return tr("Cannot allocate the workpiece scene ID.");
    m_restoring = {m_scene->requestStep(value.modelPath), object->objectId(), value.placementRevision};
  }
  return {};
}

SceneCadPlacement::SceneCadPlacement(SceneModel* scene) : m_scene(scene)
{
  connect(scene, &SceneModel::stepLoaded, this, &SceneCadPlacement::onStepLoaded);
  connect(scene, &SceneModel::objectRemoved, this, &SceneCadPlacement::onRemoved);
}

void SceneCadPlacement::onRemoved(quint32 id)
{
  if (m_workpieceDraft && id == m_workpieceDraft->target) {
    cancel();
    emit workpiecePreviewChanged({{"error", tr("The placement target was removed.")}});
  }
  if (id != m_endGaugeId) return;
  if (!m_workpieceDraft) cancel();
  m_endGaugeId = 0;
  emit invalidated();
}

const SceneCadOwner* SceneCadPlacement::mount(quint32 target) const
{
  const auto* object = m_scene->findObject(target);
  return object ? object->cadOwner() : nullptr;
}

QJsonObject SceneCadOwner::nextPlacementRecord(const QString& folder) const
{
  QJsonObject record{{"workpieceInBase", frameRows(workpieceInBase)}};
  if (!folder.isEmpty()) {
    QJsonObject scan{{"session_folder", folder}};
    if (!isWorkpiece()) scan.insert("observations", pointArray(std::get<QList<V3d>>(data)));
    record.insert("scanEvidence", scan);
  }
  return record;
}

QString SceneCadPlacement::publish(Candidate candidate, const QString& folder)
{
  auto& value = candidate.mount;
  const auto target = candidate.target;
  const auto& key = value.cadOwnerId;
  const auto section = value.sectionName();
  const bool scan = !folder.isEmpty();
  const bool locate = !candidate.roughInput.isEmpty();
  const bool recover = candidate.action == Candidate::Recover;
  const bool save = scan || locate || recover;
  const auto* prior = mount(target);
  auto owner = m_scene->section(section);
  QString error;
  if (m_scene->ownsInput(target)) return tr("The current robot attempt owns this placement.");
  if ((target && (!prior || prior->cadOwnerId != key || prior->placementRevision != value.placementRevision))
      || (value.isWorkpiece() && (target ? owner.value("id") != key : !owner.isEmpty()))
      || (!value.isWorkpiece() && target != m_endGaugeId))
    error = tr("The physical placement changed before acceptance.");
  else if (!scan && fileDigest(value.modelPath) != (value.isWorkpiece() ? value.step().fileSha256 : value.modelSha256))
    error = tr("The CAD file changed since loading. Select it again.");

  if (recover && !error.isEmpty()) return error;
  if (error.isEmpty() && candidate.action == Candidate::Unchanged) return m_scene->restorePlacementDrawing(key);
  if (error.isEmpty() && scan && value.placementRevision == std::numeric_limits<int>::max())
    error = tr("Placement revision exhausted.");
  if (error.isEmpty() && (scan || locate)) {
    value.placementRecord = value.nextPlacementRecord(folder);
    ++value.placementRevision;
    owner.insert("placement", value.placementRecord);
  }
  if (error.isEmpty() && (locate || recover)) {
    auto cad = owner.value("cad").toObject();
    if (locate) {
      if (cad.value("modelSha256") != value.modelSha256) owner.remove("planar");
      owner.insert("roughInput", candidate.roughInput);
      if (value.isWorkpiece()) owner.insert("id", key);
      cad = QJsonObject{{"modelSha256", value.modelSha256}};
    } else if (cad.value("modelSha256") != value.modelSha256) {
      return tr("The saved workpiece CAD identity changed.");
    }
    if (value.isWorkpiece()) cad.insert("file", encodeSettingsPath(value.modelPath));
    owner.insert("cad", cad);
  }
  if (error.isEmpty()) error = m_scene->stagePlacement(target, value, false);
  if (error.isEmpty() && save) error = m_scene->commitSections({{section, owner}});
  if (!error.isEmpty()) {
    const auto restore = m_scene->restorePlacementDrawing(key);
    return restore.isEmpty() ? error : error + QLatin1Char('\n') + restore;
  }
  const auto id = m_scene->acceptStagedPlacement(key)->objectId();
  if (save && target) m_scene->removePlacementPaths(target);
  if (!value.isWorkpiece()) {
    m_loadingGauge.reset();
    m_gaugeError.clear();
    m_endGaugeId = id;
    emit invalidated();
  }
  emit placementChanged(id);
  if (value.isWorkpiece() && locate) emit workpieceLocated(id);
  return {};
}

QString SceneCadPlacement::reload()
{
  m_gaugeError = restore();
  return m_gaugeError;
}

QString SceneCadPlacement::checkCadChange(const SceneCadOwner& value)
{
  const auto digest = fileDigest(value.modelPath);
  if (digest.isEmpty()) return tr("Cannot verify the source CAD revision.");
  if (digest != (value.isWorkpiece() ? value.step().fileSha256 : value.modelSha256))
    return changedCad(value.sectionName());
  return {};
}

QString SceneCadPlacement::changedCad(const QString& section)
{
  auto owner = m_scene->section(section);
  owner.remove("planar");
  const auto error = m_scene->commitSections({{section, owner}});
  const auto reason = tr("The imported CAD revision changed. Locate it again and assign the three faces.");
  return error.isEmpty() ? reason : reason + " " + error;
}

QString SceneCadPlacement::restore()
{
  if (m_datums.modelSha256.isEmpty() || !m_datums.error.isEmpty())
    m_datums = m_scene->nativeXyzDatums(SceneCadOwner::endGaugeCadPath());
  if (!m_datums.error.isEmpty()) return m_datums.error;
  if (m_datums.modelSha256.isEmpty()) return tr("Waiting for EG22 CAD.");
  if (!m_loadingGauge) return {};
  if (m_loadingGauge->modelSha256 != m_datums.modelSha256) {
    if (fileDigest(m_loadingGauge->modelPath) != m_datums.modelSha256) return tr("EG22 changed during CAD loading.");
    return changedCad("endGauge");
  }
  return publish({*m_loadingGauge});
}

ThreePlaneFit SceneCadPlacement::fitPlacement(const SceneCadOwner& target, const PlanarObservations& observations) const
{
  return target.isWorkpiece() ? observations.fit(target.step().datums) : observations.fitGauge(m_datums);
}

StatusMessage SceneCadPlacement::recordStatus(quint32 target) const
{
  if (target == m_endGaugeId && !m_gaugeError.isEmpty()) return {m_gaugeError, Status::Error};
  const auto* mounted = mount(target);
  if (!mounted || mounted->placementRevision < 1) return {tr("The workpiece has no accepted placement."), Status::Guidance};
  if (mounted->isWorkpiece() && !mounted->step().source)
    return {mounted->step().datums.error, Status::Error};
  return {};
}

QVariantMap SceneCadPlacement::preview(const QUrl& url)
{
  RoughDraft fixture;
  auto& draft = m_workpieceDraft ? *m_workpieceDraft : fixture;
  if (!m_workpieceDraft) {
    draft.target = m_endGaugeId;
    draft.source.cadOwnerId = GaugeKey;
    draft.source.modelPath = SceneCadOwner::endGaugeCadPath();
    draft.source.modelSha256 = m_datums.modelSha256;
    if (const auto* prior = mount(draft.target)) draft.source.placementRevision = prior->placementRevision;
    draft.roughInput = m_waitingGaugeInput.isEmpty() ? m_scene->section("endGauge").value("roughInput").toObject()
                                                     : m_waitingGaugeInput;
  }
  if (!url.isEmpty()) {
    const auto file = resolveSettingsPath(url.toLocalFile());
    auto [input, error] = readObjectFile(file);
    const auto model = input.value("model").toString().trimmed();
    if (error.isEmpty() && (input.value("version") != 2 || input.value("source") != "measured"
        || (input.contains("workpieceId") && input.value("workpieceId") != draft.source.cadOwnerId)
        || (m_workpieceDraft ? model.isEmpty() : model != "EG22")))
      error = tr("Expected measured version 2 observations for this owner and model.");
    draft.inputError = error;
    draft.roughInput = {{"file", encodeSettingsPath(file)}, {"points", input.value("roughPoints")},
                        {"ballRadiusMm", input.value("ballRadiusMm")}};
  }
  auto view = stagePreview(draft);
  if (!m_workpieceDraft) m_waitingGaugeInput = view.value("waiting").toBool() ? draft.roughInput : QJsonObject{};
  return view;
}

QVariantMap SceneCadPlacement::stagePreview(const RoughDraft& draft)
{
  if (m_scene->ownsInput(draft.target)) return {{"error", tr("The current robot attempt owns this placement.")}};
  m_draft.reset();
  const auto& source = draft.source;
  const auto& cad = source.isWorkpiece() ? source.step().datums : m_datums;
  const auto file = draft.roughInput.value("file").toString();
  QVariantMap view{{"file", resolveSettingsPath(file)}, {"cadFile", source.modelPath}};
  QString error = m_scene->restorePlacementDrawing(source.cadOwnerId);
  if (error.isEmpty()) error = draft.inputError;
  if (error.isEmpty()) error = cad.error;
  if (error.isEmpty() && cad.modelSha256.isEmpty()) {
    if (draft.request || !source.isWorkpiece()) {
      error = tr("Loading CAD…");
      view.insert("waiting", true);
    }
  } else if (error.isEmpty() && fileDigest(source.modelPath) != (source.isWorkpiece() ? source.step().fileSha256 : cad.modelSha256)) {
    error = source.isWorkpiece() ? tr("The STEP source is unavailable or has changed. Select the CAD file again.")
                              : tr("EG22 CAD is unavailable or has changed.");
  }
  if (!error.isEmpty() || draft.roughInput.isEmpty()) {
    view.insert("error", error);
    return view;
  }
  const auto radius = positiveNumber(draft.roughInput, "ballRadiusMm");
  if (!radius || file.trimmed().isEmpty()) {
    view.insert("error", QObject::tr("roughInput requires a file and a positive ballRadiusMm."));
    return view;
  }
  auto decoded = decodeObservations(draft.roughInput);
  if (const auto* reason = std::get_if<QString>(&decoded)) {
    view.insert("error", *reason);
    return view;
  }
  auto& observations = std::get<PlanarObservations>(decoded);
  view.insert("ballRadius", *radius);
  ThreePlaneFit fit;
  if (!cad.modelSha256.isEmpty()) {
    observations.physicalBallRadiusMm = *radius;
    observations.compensationRadiusMm = *radius;
    fit = fitPlacement(source, observations);
  }
  QVariantList planes;
  for (int i = 0; i < 3; ++i) {
    QVariantMap row{{"count", observations.ballCentres[i].size()}};
    if (fit.workpieceInBase) {
      const auto& residuals = fit.planeResidualsMm[i];
      double squares = 0.0;
      for (double residual : residuals) squares += residual * residual;
      row.insert("rms", std::sqrt(squares / residuals.size()));
    }
    planes.append(row);
  }
  view.insert("planes", planes);
  if (!fit.workpieceInBase) {
    view.insert("error", fit.diagnostic);
    return view;
  }

  const auto* prior = mount(draft.target);
  const bool same = prior && !prior->precise() && prior->modelSha256 == cad.modelSha256 && prior->modelPath == source.modelPath
      && (!source.isWorkpiece() || prior->step().source) && m_scene->section(source.sectionName()).value("roughInput") == draft.roughInput;
  if (!same && source.placementRevision == std::numeric_limits<int>::max()) {
    view.insert("error", tr("Placement revision exhausted."));
    return view;
  }
  auto value = source;
  value.workpieceInBase = *fit.workpieceInBase;
  value.placementRecord = {};
  if (!value.isWorkpiece())
    for (auto& group : observations.ballCentres) std::get<QList<V3d>>(value.data).append(std::move(group));
  error = m_scene->stagePlacement(draft.target, value, true);
  if (error.isEmpty()) {
    view.insert("ready", true);
    m_draft = Candidate{std::move(value), draft.target, draft.roughInput, same ? Candidate::Unchanged : Candidate::Install};
  }
  view.insert("error", error);
  return view;
}

QVariantMap SceneCadPlacement::openWorkpiece(quint32 target)
{
  if (!m_restoring.candidatePath.isEmpty()) m_restoring = {};
  cancel();
  auto& draft = m_workpieceDraft.emplace();
  const auto* object = m_scene->findObject(target);
  if (!object || object->kind() != SceneObject::Workpiece) {
    for (const auto* placed : m_scene->objectList())
      if (placed->kind() == SceneObject::Workpiece) { object = placed; break; }
  }
  if (object && object->kind() == SceneObject::Workpiece) {
    draft.target = object->objectId();
    draft.source = *object->cadOwner();
    draft.roughInput = m_scene->section("workpiece").value("roughInput").toObject();
  } else {
    draft.source.cadOwnerId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    draft.source.data.emplace<RoboCrap3D::StepImport>();
  }
  return stagePreview(draft);
}

QVariantMap SceneCadPlacement::selectWorkpieceCad(const QUrl& url)
{
  if (!m_workpieceDraft) return {{"error", tr("Open Locate Workpiece first.")}};
  auto& draft = *m_workpieceDraft;
  auto& step = draft.source.data.emplace<RoboCrap3D::StepImport>();
  draft.source.stepFailure.clear();
  draft.source.modelSha256.clear();
  draft.source.modelPath = resolveSettingsPath(url.toLocalFile());
  draft.request = 0;
  if (stepPath(draft.source.modelPath)) draft.request = m_scene->requestStep(draft.source.modelPath);
  else step.datums.error = tr("Select a .stp or .step file.");
  return stagePreview(draft);
}

QString SceneCadPlacement::recoverWorkpieceCad(quint32 target, const QUrl& url)
{
  const auto* current = mount(target);
  if (!current || !current->isWorkpiece()) return tr("The workpiece was removed.");
  if (m_workpieceDraft) return tr("Finish Locate Workpiece first.");
  if (!m_restoring.candidatePath.isEmpty()) m_restoring = {};
  if (m_scene->ownsInput(target)) return tr("The current robot attempt owns this placement.");
  if (!current->stepMissing()) return tr("Browse requires a missing STEP file.");
  const auto path = resolveSettingsPath(url.toLocalFile());
  if (!stepPath(path)) return tr("Select a local .stp or .step file.");
  m_restoring = {m_scene->requestStep(path), target, current->placementRevision, path};
  return {};
}

void SceneCadPlacement::finishRestore(StepRequest pending, const RoboCrap3D::StepImport& imported)
{
  const auto target = pending.target;
  auto* object = m_scene->findObject(target);
  if (!object || !object->cadOwner() || object->cadOwner()->placementRevision != pending.revision) return;
  auto source = *object->cadOwner();
  if (pending.candidatePath.isEmpty() && source.step().source) return;
  source.data = imported;
  if (!pending.candidatePath.isEmpty()) {
    if (!imported.datums.error.isEmpty()) emit restoreFailed(imported.datums.error);
    else if (!imported.source || imported.datums.modelSha256.isEmpty())
      emit restoreFailed(tr("Cannot identify the imported STEP solid."));
    else if (imported.datums.modelSha256 != source.modelSha256)
      emit restoreFailed(tr("The selected STEP model does not match the saved workpiece."));
    else if (!source.stepMissing()) emit restoreFailed(tr("Browse requires a missing STEP file."));
    else {
      source.modelPath = std::move(pending.candidatePath);
      source.stepFailure.clear();
      const auto error = publish({std::move(source), target, {}, Candidate::Recover});
      if (!error.isEmpty()) emit restoreFailed(error);
    }
    return;
  }
  QString stepFailure = imported.datums.error;
  QString error = stepFailure;
  if (!imported.datums.modelSha256.isEmpty() && source.modelSha256 != imported.datums.modelSha256) {
    const bool confirmed = fileDigest(source.modelPath) == imported.fileSha256;
    stepFailure = confirmed ? tr("The imported CAD revision changed.")
                            : tr("STEP changed during import. Select it again in Locate Workpiece.");
    error = confirmed ? changedCad(source.sectionName()) : stepFailure;
  }
  if (error.isEmpty()) error = publish({source, target});
  if (!error.isEmpty()) {
    if (!error.contains(source.modelPath)) error += " " + source.modelPath;
    object->setWorkpieceError(error, stepFailure);
    emit restoreFailed(error);
  }
  if (m_workpieceDraft && m_workpieceDraft->target == target && !m_workpieceDraft->request
      && m_workpieceDraft->source.modelPath == source.modelPath && !m_workpieceDraft->source.step().source) {
    m_workpieceDraft->source = *object->cadOwner();
    emit workpiecePreviewChanged(stagePreview(*m_workpieceDraft));
  }
}

void SceneCadPlacement::onStepLoaded(quint64 request, const RoboCrap3D::StepImport& imported)
{
  if (request && request == m_restoring.request)
    return finishRestore(std::exchange(m_restoring, {}), imported);
  if (!m_workpieceDraft || m_workpieceDraft->request != request) return;
  m_workpieceDraft->request = 0;
  m_workpieceDraft->source.data = imported;
  m_workpieceDraft->source.modelSha256 = imported.datums.modelSha256;
  emit workpiecePreviewChanged(stagePreview(*m_workpieceDraft));
}

QString SceneCadPlacement::apply()
{
  if (!m_draft) return tr("Select valid measurements and CAD before applying.");
  const auto error = publish(*m_draft);
  if (error.isEmpty()) m_draft.reset();
  return error;
}

void SceneCadPlacement::cancel()
{
  m_draft.reset();
  const auto error = m_scene->restorePlacementDrawing(m_workpieceDraft ? m_workpieceDraft->source.cadOwnerId : GaugeKey);
  if (!error.isEmpty()) {
    if (m_workpieceDraft) emit workpiecePreviewChanged({{"error", error}});
    else m_gaugeError = error;
  }
  m_waitingGaugeInput = {};
  m_workpieceDraft.reset();
}

QString SceneCadPlacement::commit(quint32 target, SceneCadOwner value, const QString& folder)
{
  const auto* current = mount(target);
  if (!current || current->modelPath != value.modelPath || current->modelSha256 != value.modelSha256
      || (value.isWorkpiece() && current->step().source != value.step().source))
    return tr("The sampled CAD instance changed.");
  return publish({std::move(value), target}, folder);
}
