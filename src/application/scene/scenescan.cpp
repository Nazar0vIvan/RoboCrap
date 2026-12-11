#include "scenescan.h"

#include "scenecalibration.h"
#include "proberun.h"
#include "probesettingsio.h"
#include "records/sessionrecorder.h"
#include "geometry/endgaugefit.h"
#include "geometry/utils.h"
#include "kinematics/kr10kinematics.h"

#include "viewport/occcontroller.h"
#include <QByteArrayList>
#include <QDateTime>
#include <QJsonDocument>
#include <algorithm>
#include <cmath>
#include <utility>

SceneScan::SceneScan(SceneCalibration* calibration, SceneModel* scene)
  : m_calibration(calibration), m_scene(scene)
{
  connect(&m_scanCad, &QFileSystemWatcher::fileChanged, this, &SceneScan::availabilityChanged);
  connect(calibration, &SceneCalibration::availabilityChanged, this, &SceneScan::checkCandidate);
  connect(calibration, &SceneCalibration::settingsErrorChanged, this, &SceneScan::checkCandidate);
  connect(scene, &SceneModel::objectsChanged, this, &SceneScan::checkCandidate);
}

void SceneScan::invalidatePaths()
{
  m_scene->removeObjects(m_scene->refinePathIds());
}

void SceneScan::generate(quint32 targetId, const QJsonObject& draft)
{
  const auto* target = m_scene->findObject(targetId);
  if (!target || (!target->workpiece() && target != m_calibration->sphereScanTarget())) {
    m_calibration->setError(tr("Select a placed scan target."));
    return;
  }
  const bool spherePreset = target->sphere() != nullptr;
  const double searchFeed = draft.value("searchFeedMmS").toDouble();
  const int group = draft.value("group").toInt();
  if (!positiveFinite(searchFeed) || (!spherePreset && group != 1 && group != 2)) {
    m_calibration->setError(tr("Select a probe group and a positive search feed."));
    return;
  }
  if (const auto reason = m_calibration->scanInputStatus(true); !reason.text.isEmpty()) { m_calibration->setError(reason.text); return; }
  if (!m_scene->tableTop()) { m_calibration->setError(tr("Cannot check table clearance. Check the installation table.")); return; }
  RefineScanSource source;
  source.target = targetId;
  source.predecessor = m_scene->refinePathIds(targetId).value(0);
  if (spherePreset) {
    source.spherePlacement = m_calibration->spherePlacement();
    if (const auto reason = m_calibration->spherePlacementError(source.spherePlacement, targetId); !reason.isEmpty()) { m_calibration->setError(reason); return; }
    auto plan = createProbeTouchPlan(target->sphere()->touchParameters(m_calibration->ballRadiusMm()), searchFeed);
    if (!plan.plan) { m_calibration->setError(plan.error); return; }
    plan.plan->tableTop = m_scene->tableTop();
    m_pending = std::move(source);
    if (!m_calibration->startMotion(std::move(*plan.plan), m_calibration->robotSetup())) m_pending.reset();
    return;
  }
  if (const auto reason = m_calibration->placement().recordError(targetId); !reason.isEmpty()) { m_calibration->setError(reason); return; }
  const auto* viewport = m_scene->viewport();
  if (!viewport) { m_calibration->setError(tr("The CAD viewport is unavailable.")); return; }
  auto [definition, error] = viewport->planarDefinition(targetId, draft.value("planes").toArray());
  if (!error.isEmpty()) { m_calibration->setError(error); return; }
  definition.insert("group", group);
  definition.insert("searchFeedMmS", searchFeed);
  auto contacts = viewport->refineContacts(definition, targetId, true);
  if (const auto* reason = std::get_if<QString>(&contacts)) { m_calibration->setError(*reason); return; }
  const auto* mount = target->workpiece();
  source.definition = std::move(definition);
  RefineScan scan{std::get<0>(std::move(contacts)), *mount, m_calibration->ballRadiusMm(), {}, m_scene->tableTop()};
  if (const auto* fixture = m_calibration->sphere())
    scan.sphere = fixture->touchParameters(scan.ballRadius);
  m_pending = std::move(source);
  try {
    m_calibration->trackCalculation(std::async(std::launch::async, &RefineScan::solve, std::move(scan),
                                               m_calibration->robotSetup(), group, searchFeed));
  } catch (const std::system_error& error) {
    m_pending.reset();
    m_calibration->setError(tr("Cannot start Generate: %1").arg(QString::fromLocal8Bit(error.what())));
  }
}

void SceneScan::finishGeneration(ProbeTouchMotionResult result, bool current)
{
  const auto source = *std::exchange(m_pending, std::nullopt);
  if (!current || !m_calibration->playback().robotAvailable()) {
    m_calibration->setError(tr("Scan inputs changed. Generate again."));
    return;
  }
  if (!result.motion) { m_calibration->setError(result.error); return; }
  if (const auto reason = pathError(source, result.motion->plan()); !reason.isEmpty()) { m_calibration->setError(reason); return; }
  const auto [id, error] = m_scene->publishRefineScan(source, std::move(*result.motion));
  m_calibration->setError(error);
  if (id && m_calibration->selectGenerated(id)) emit generated(id);
}

StatusMessage SceneScan::routeStatus(const SceneTouchPath& path) const
{
  const auto& plan = path.motion->plan();
  if (!plan.gauge) return {tr("Physical Sphere Scan is unavailable."), Status::Guidance};
  if (plan.gauge->source != QStringLiteral("measured"))
    return {tr("Physical Scan requires a measured mounting."), Status::Guidance};
  if (plan.passes.size() != 3 || plan.passes.front().group != 2 || plan.searchFeed() != 1.0)
    return {tr("Physical Scan requires three G2 planar passes at 1 mm/s."), Status::Guidance};
  if (plan.gauge->external()) {
    const auto* mount = m_calibration->placement().mount(path.source.target);
    if (!mount || !(*mount == *plan.gauge) || mount->modelName() != "BlankHoles"
        || path.source.definition.value("modelSha256").toString() != QStringLiteral("8398f6931d4cebb33a198763bb7d3647766f5a6335bbca87c7d5d96c704e578f")
        || mount->imported.fileSha256 != QStringLiteral("c8967f0f12a97198a1078c01914e80f5b4d897515207e6fb579252abd2e35c2f"))
      return {tr("Physical external Scan requires the commissioned BlankHoles model."), Status::Guidance};
  } else if (path.source.target != m_calibration->placement().objectId() || plan.gauge->workpieceId != SceneWorkpiece::GaugeKey
             || path.source.definition.value("modelSha256").toString() != QStringLiteral("79641b3d7e872f541faec374c214a54008db0667a305e145c513baa32e227271"))
    return {tr("Physical fixture Scan requires the commissioned EG22."), Status::Guidance};
  return m_calibration->scanInputStatus();
}

std::variant<QJsonObject, QString> ProbeSamplingSource::compensationInputs() const
{
  const auto& plan = motion->plan();
  const auto primary = probeInputs.value("primary").toObject();
  if (const QString error = probeInputs.value("settings_error").toString(); !error.isEmpty()) return error;
  const auto ball = ProbeSettingsIo::vectorValue(primary.value("ballCentreF"));
  if (!ball || !ProbeSettingsIo::vectorValue(primary.value("sphereCentreB")))
    return SceneScan::tr("Both saved calibration centres require three finite coordinates.");
  const auto& tool = motion->robot().flangeToTcp;
  if (*ball != tool.topRightCorner<3, 1>())
    return SceneScan::tr("Sampled TCP differs from the applied primary ball centre.");
  const double physical = probeInputs.value("ball_radius_mm").toDouble();
  const double referenceRadius = primary.value("referenceSphereRadiusMm").toDouble();
  if (!positiveFinite(physical) || physical != plan.scanBallRadius || !positiveFinite(referenceRadius))
    return SceneScan::tr("Invalid calibration reference radius or physical probe ball radius.");
  if (!plan.gauge && (!plan.sphere || plan.sphere->sphereRadius != referenceRadius))
    return SceneScan::tr("The SPH25 radius differs from the applied calibration reference radius.");
  const auto compensation = ProbeSettingsIo::scanCompensation(primary, referenceRadius,
      plan.gauge ? std::optional<int>{plan.passes.front().group} : std::nullopt);
  if (std::holds_alternative<QString>(compensation)) return compensation;
  const V3d stylusInTcp = tool.topLeftCorner<3, 3>().row(2).transpose();
  for (const auto& pass : plan.passes) {
    const int group = pass.group;
    const V3d expected = group == 1 ? V3d(0, 0, -1) : V3d(1, 0, 0);
    for (const auto& touch : pass.touches) {
      const V3d stylus = touch.start.topLeftCorner<3, 3>() * stylusInTcp;
      if ((stylus - expected).cwiseAbs().maxCoeff() > RoboCrap3D::Kr10RotEps)
        return SceneScan::tr("Sampled probe mounting disagrees with the G%1 stylus orientation.").arg(group);
    }
  }
  return compensation;
}

QString SceneScan::pathError(const RefineScanSource& source, const ProbeTouchPlan& plan) const
{
  if (source.sphereScan()) return m_calibration->spherePlacementError(source.spherePlacement, source.target);
  if (const auto error = m_calibration->placement().recordError(source.target); !error.isEmpty()) return error;
  return m_scene->refineScanError(source, plan);
}

QString SceneScan::sourceError(const ProbeSamplingSource& probe) const
{
  const auto* object = m_scene->findObject(probe.pathId);
  const auto* path = object ? object->touchPath() : nullptr;
  if (!path || path->motion != probe.motion || probe.probeInputs != m_calibration->scanProbeInputs())
    return tr("The scan path or measuring setup changed. Run RSI Sampling again.");
  if (!path->source.sphereScan() && m_scanCad.files().isEmpty()) return tr("The sampled CAD file was removed or replaced. Run RSI Sampling again.");
  if (probe.inputs.contains("step_file_sha256")) {
    const auto* mount = m_calibration->placement().mount(path->source.target);
    if (!mount || probe.inputs.value("step_file_sha256") != mount->imported.fileSha256
        || probe.inputs.value("workpiece_model") != mount->modelName())
      return tr("The sampled STEP instance changed. Run RSI Sampling again.");
  }
  return pathError(path->source, path->motion->plan());
}

std::variant<ProbeSamplingSource, QString> SceneScan::samplingSource(const SceneObject& object) const
{
  if (!object.planarTarget()) return tr("Select the generated Planar Scan Path.");
  if (object.touchPath()->source.definition != m_scene->planarDefinition(object.planarTarget()))
    return tr("The accepted Planar definition changed. Generate again.");
  const auto& path = *object.touchPath();
  if (const auto error = pathError(path.source, path.motion->plan()); !error.isEmpty()) return error;
  const auto contacts = m_scene->viewport()->refineContacts(path.source.definition, path.source.target, true);
  if (const auto* error = std::get_if<QString>(&contacts)) return *error;
  const auto& planes = std::get<0>(contacts);
  const auto& passes = path.motion->plan().passes;
  if (passes.size() != qsizetype(planes.size())) return tr("The three saved Scan passes changed. Generate again.");
  for (size_t i = 0; i < planes.size(); ++i) {
    const auto& plane = planes[i];
    const auto& pass = passes[i];
    if (pass.sourceFace != plane.faceIndex || pass.role != plane.role || pass.touches.size() != plane.points.size())
      return tr("The %1 face or included grid changed. Generate again.").arg(plane.role);
    for (qsizetype j = 0; j < plane.points.size(); ++j) {
      const auto& point = plane.points[j];
      if (pass.touches[j].cell != point.index || pass.touches[j].localMaterialPoint != point.position)
        return tr("The %1 contact at (%2,%3) changed. Generate again.").arg(plane.role).arg(point.index.x()).arg(point.index.y());
    }
  }
  ProbeSamplingSource probe{SessionKind::Scan, path.motion, object.objectId(), m_calibration->scanProbeInputs(), {}};
  auto compensation = probe.compensationInputs();
  if (const auto* error = std::get_if<QString>(&compensation)) return *error;
  probe.inputs = std::get<QJsonObject>(std::move(compensation));
  const auto* mount = m_calibration->placement().mount(path.source.target);
  if (mount->external() && probe.inputs.value("compensation_basis") != "EG22")
    return tr("Physical BlankHoles Scan requires the applied EG22 G2 radius.");
  probe.inputs.insert("planar", path.source.definition);
  probe.inputs.insert("workpiece_model", mount->modelName());
  probe.inputs.insert("model_sha256", path.source.definition.value("modelSha256").toString());
  if (mount->external()) probe.inputs.insert("step_file_sha256", mount->imported.fileSha256);
  return probe;
}

bool SceneScan::watchSource(const RefineScanSource& source)
{
  const auto* mount = m_calibration->placement().mount(source.target);
  return mount && m_scanCad.addPath(mount->modelPath);
}

void SceneScan::finishMeasurements(const ProbeSamplingSource& source)
{
  const auto& motion = *source.motion;
  const auto& job = *m_recorder->armedJob();
  if (m_run->error().isEmpty()) m_run->fail(sourceError(source));
  const auto rows = motion.acquireScan(job.scanSearches, m_run->detections());
  const int expected = job.inputs.value("touches").toInt();
  if (rows.size() != expected)
    m_run->fail(tr("Recorded %1 of %2 scan detections.").arg(rows.size()).arg(expected));

  for (const auto& row : rows) m_run->fail(row.error);
  const auto result = motion.plan().gauge ? finishPlanarMeasurements(source, rows) : finishSphereMeasurements(source, rows);
  auto evidence = m_run->scanEvidence();
  if (!result.isEmpty()) {
    if (m_run->error().isEmpty()) m_recorder->setResult(result);
    else evidence.insert("fit", result);
  }
  m_recorder->addFile({"scan_completion.json", QJsonDocument(evidence).toJson()});
}

QJsonObject SceneScan::finishSphereMeasurements(const ProbeSamplingSource& source, const QVector<ProbeScanObservation>& rows)
{
  const auto& plan = source.motion->plan();
  const auto& job = *m_recorder->armedJob();
  QJsonObject result;
  QVector<double> residuals;
  if (m_run->error().isEmpty()) {
    const auto distances = job.inputs.value("contact_distances_mm").toArray();
    if (distances.size() != 2) m_run->fail(tr("Missing sampled G1/G2 contact distances."));
    else {
      auto fit = fitProbeSphereScan(plan, rows, {distances[0].toDouble(), distances[1].toDouble()});
      if (const auto* error = std::get_if<QString>(&fit)) m_run->fail(*error);
      else {
        auto& sphere = std::get<ProbeSphereScanFit>(fit);
        const auto& centre = sphere.centre;
        const V3d delta = centre - plan.sphere->sphereCentre;
        result = {{"sphere_centre_b_mm", QJsonArray{centre.x(), centre.y(), centre.z()}},
                  {"displacement_b_mm", QJsonArray{delta.x(), delta.y(), delta.z()}}, {"quantile95_mm", sphere.quantile95}};
        auto document = result;
        document.insert("job_id", job.jobId);
        document.insert("inputs", job.inputs);
        m_candidate = Candidate{m_recorder->sessionAttempt(), source, std::move(document), std::nullopt};
        residuals = std::move(sphere.residuals);
      }
    }
  }
  const QByteArray columns = "search_step;pass;group;pass_touch;tilt_deg;roll_deg";
  QByteArray touches = TouchColumns + ';' + columns + '\n';
  QByteArray csv = "touch;" + columns + ";x_mm;y_mm;z_mm;axial_mm;lateral_mm;angular_deg;radial_residual_mm\n";
  for (qsizetype i = 0; i < rows.size(); ++i) {
    const auto& row = rows[i];
    QByteArrayList labels(6, QByteArray{});
    if (row.search.step) {
      const auto& pass = plan.passes[row.search.pass];
      const auto& point = pass.touches[row.search.passTouch - 1];
      labels = {QByteArray::number(row.search.step), QByteArray::number(row.search.pass + 1),
                QByteArray::number(pass.group), QByteArray::number(row.search.passTouch),
                QByteArray::number(point.tilt), QByteArray::number(point.roll)};
    }
    touches += recordTouchRow(row.detection) + ';' + labels.join(';') + '\n';
    if (!row.centre) continue;
    labels.prepend(QByteArray::number(row.detection.touch));
    for (double coordinate : *row.centre) labels.append(QByteArray::number(coordinate, 'g', 17));
    for (double value : {row.axialMm, row.lateralMm, row.angularDeg})
      labels.append(row.search.step ? QByteArray::number(value, 'g', 17) : QByteArray{});
    labels.append(residuals.isEmpty() ? QByteArray{} : QByteArray::number(residuals[i], 'g', 17));
    csv += labels.join(';') + '\n';
  }
  m_recorder->addFile({"touches.csv", touches});
  m_recorder->addFile({"observations.csv", csv});
  return result;
}

QJsonObject SceneScan::finishPlanarMeasurements(const ProbeSamplingSource& source, const QVector<ProbeScanObservation>& rows)
{
  const auto& motion = *source.motion;
  const auto& job = *m_recorder->armedJob();
  const auto& names = EndGaugeObservations::scanFaceNames(motion.plan().gauge->external());
  EndGaugeObservations observations;
  observations.compensationRadiusMm = job.inputs.value("compensation_radius_mm").toDouble();
  observations.physicalBallRadiusMm = source.probeInputs.value("ball_radius_mm").toDouble();
  std::array<QList<QByteArray>, 3> centreRows;
  QJsonArray measured;
  const QByteArray columns = "search_step;pass;role;source_face;u;v";
  QByteArray touches = TouchColumns + ';' + columns + '\n';
  QByteArray csv = "touch;" + columns + ";face;x_mm;y_mm;z_mm;axial_mm;lateral_mm;angular_deg;plane_residual_mm\n";
  for (const auto& row : rows) {
    touches += recordTouchRow(row.detection) + ';';
    if (!row.search.step) {
      touches += ";;;;;\n";
      if (row.centre) {
        QByteArrayList fields(8, QByteArray{});
        fields[0] = QByteArray::number(row.detection.touch);
        for (double coordinate : *row.centre) fields.append(QByteArray::number(coordinate, 'g', 17));
        csv += fields.join(';') + ";;;;\n";
      }
      continue;
    }
    const int face = row.search.pass;
    const auto& pass = motion.plan().passes[face];
    const QPoint cell = pass.touches[row.search.passTouch - 1].cell;
    const QByteArray labels = QByteArrayList{
        QByteArray::number(row.search.step), QByteArray::number(face + 1), pass.role.toUtf8(),
        QByteArray::number(pass.sourceFace), QByteArray::number(cell.x()), QByteArray::number(cell.y())}.join(';');
    touches += labels + '\n';
    if (!row.centre) continue;
    const V3d& centre = *row.centre;
    observations.ballCentres[face].append(centre);
    const auto& faceName = names[face];
    measured.append(QJsonObject{{"touch", row.detection.touch}, {"search_step", row.search.step}, {"face", faceName}, {"sourceFace", pass.sourceFace},
                                {"u", cell.x()}, {"v", cell.y()}, {"X", centre.x()}, {"Y", centre.y()}, {"Z", centre.z()}});
    QByteArray csvRow = QByteArray::number(row.detection.touch) + ';' + labels + ';' + faceName.toUtf8();
    for (double value : {centre.x(), centre.y(), centre.z(), row.axialMm, row.lateralMm, row.angularDeg})
      csvRow += ';' + QByteArray::number(value, 'g', 17);
    centreRows[face].append(csvRow);
  }
  m_recorder->addFile({"touches.csv", touches});

  ThreePlaneFit fit;
  QJsonObject result;
  if (m_run->error().isEmpty()) {
    const auto& placement = m_calibration->placement();
    const auto& path = *m_scene->findObject(source.pathId)->touchPath();
    fit = placement.fitPlacement(*placement.mount(path.source.target), observations);
    result.insert("diagnostic", fit.diagnostic);
    if (fit.workpieceInBase) {
      result.insert("workpiece_in_base", ProbeSettingsIo::frameRows(*fit.workpieceInBase));
      QJsonArray counts;
      for (const auto& pass : motion.plan().passes) counts.append(pass.touches.size());
      QJsonObject inputs = job.inputs;
      const auto& tool = motion.robot().flangeToTcp;
      const auto abc = rot2euler(tool.topLeftCorner<3, 3>());
      inputs.insert("tool_xyzabc", QJsonArray{tool(0, 3), tool(1, 3), tool(2, 3), abc.A1, abc.B1, abc.C1});
      QJsonObject document{{"version", 2}, {"model", inputs.value("workpiece_model")}, {"source", "measured"},
                           {"workpieceId", inputs.value("workpiece_id")}, {"job_id", job.jobId},
                           {"acquired_at", QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
                           {"inputs", inputs}, {"expected_counts", counts}, {"observations", measured},
                           {"compensationRadiusMm", observations.compensationRadiusMm},
                           {"physicalBallRadiusMm", observations.physicalBallRadiusMm}};
      m_candidate = Candidate{m_recorder->sessionAttempt(), source, std::move(document), *fit.workpieceInBase};
    } else m_run->fail(fit.diagnostic);
  }
  QJsonObject summaries;
  for (int face = 0; face < 3; ++face) {
    const auto& residuals = fit.planeResidualsMm[face];
    double squares = 0.0;
    double maximum = 0.0;
    for (qsizetype i = 0; i < centreRows[face].size(); ++i) {
      csv += centreRows[face][i] + ';';
      if (!residuals.isEmpty()) {
        const double residual = residuals[i];
        csv += QByteArray::number(residual, 'g', 17);
        squares += residual * residual;
        maximum = std::max(maximum, std::abs(residual));
      }
      csv += '\n';
    }
    if (!residuals.isEmpty())
      summaries.insert(names[face], QJsonObject{{"count", residuals.size()},
                       {"rms_mm", std::sqrt(squares / residuals.size())}, {"max_abs_mm", maximum}});
  }
  if (!summaries.isEmpty()) result.insert("plane_residuals", summaries);
  m_recorder->addFile({"observations.csv", csv});
  return result;
}

void SceneScan::attachRecorder(SessionRecorder* recorder, ProbeRun* run)
{
  m_run = run;
  m_recorder = recorder;
  connect(run, &ProbeRun::released, this, &SceneScan::onRunReleased);
  connect(recorder, &SessionRecorder::probeArchiveWritten, this, &SceneScan::onArchiveWritten);
}

bool SceneScan::holdsRunOrReview() const
{
  return reviewing() || (m_run && m_run->active());
}

void SceneScan::stopReviewNotifications()
{
  if (m_recorder) disconnect(m_recorder, &SessionRecorder::probeArchiveWritten, this, &SceneScan::onArchiveWritten);
  if (m_run) disconnect(m_run, &ProbeRun::released, this, &SceneScan::onRunReleased);
}

void SceneScan::releaseSampling()
{
  if (!m_candidate && !m_scanCad.files().isEmpty()) m_scanCad.removePaths(m_scanCad.files());
}

void SceneScan::onRunReleased()
{
  if (resultArchived()) emit resultChanged();
}

void SceneScan::checkCandidate()
{
  if (m_candidate && m_candidate->stale.isEmpty()) m_candidate->stale = sourceError(m_candidate->probe);
}

QVariantList SceneScan::fittedCentre() const
{
  return m_candidate ? m_candidate->document.value("sphere_centre_b_mm").toArray().toVariantList() : QVariantList{};
}

QVariantList SceneScan::displacement() const
{
  if (!m_candidate || m_run->scan() || !m_candidate->document.contains("session_folder")) return {};
  if (!m_candidate->fittedFrame) return m_candidate->document.value("displacement_b_mm").toArray().toVariantList();
  const M4d relative = inverseRigidTransform(m_candidate->probe.motion->plan().gauge->workpieceInBase)
      * m_candidate->fittedFrame.value();
  const auto angles = rot2euler(relative.topLeftCorner<3, 3>());
  return {relative(0, 3), relative(1, 3), relative(2, 3), angles.A1, angles.B1, angles.C1};
}

void SceneScan::onArchiveWritten(const RecordWriteResult& result)
{
  if (!m_candidate || !(m_candidate->attempt == result.attempt) || archiveFailed()
      || m_candidate->document.contains("session_folder")) return;
  m_candidate->archiveFailed = !result.error.isEmpty();
  if (result.error.isEmpty()) m_candidate->document.insert("session_folder", result.folder);
  else emit diagnostic(result.error);
  emit resultChanged();
}

void SceneScan::retryArchive()
{
  if (!archiveFailed()) return;
  m_candidate->archiveFailed = false;
  m_recorder->retryProbeArchive(m_candidate->attempt);
  emit diagnostic({});
  emit resultChanged();
}

bool SceneScan::reassign()
{
  if (!m_candidate || m_run->scan() || !m_candidate->document.contains("session_folder")) return false;
  checkCandidate();
  if (!m_candidate->stale.isEmpty()) { emit diagnostic(m_candidate->stale); return false; }
  const auto* path = m_scene->findObject(m_candidate->probe.pathId)->touchPath();
  const bool committed = m_calibration->applyScanObservations(path->source.target, m_candidate->document);
  emit diagnostic(m_calibration->error());
  if (committed) discard();
  return committed;
}

void SceneScan::discard()
{
  if (!m_candidate) return;
  m_recorder->discardProbeArchive(m_candidate->attempt);
  m_candidate.reset();
  if (!m_run->scan()) releaseSampling();
  emit resultChanged();
}
