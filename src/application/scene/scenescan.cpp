#include "scenescan.h"

#include "scenemeasuring.h"
#include "robotprogramrun.h"
#include "jsondocumentio.h"
#include "records/sessionrecorder.h"
#include "geometry/threeplanefit.h"
#include "geometry/utils.h"
#include "kinematics/kr10kinematics.h"

#include "viewport/occcontroller.h"
#include <QByteArrayList>
#include <QJsonDocument>
#include <cmath>
#include <tuple>
#include <utility>

SceneScan::SceneScan(SceneMeasuring* measuring, SceneModel* scene)
  : m_measuring(measuring), m_scene(scene)
{
  connect(&m_scanCad, &QFileSystemWatcher::fileChanged, this, &SceneScan::cadChanged);
  connect(scene, &SceneModel::objectsChanged, this, &SceneScan::updateCadWatches);
  connect(measuring, &SceneMeasuring::availabilityChanged, this, &SceneScan::recalculateNext, Qt::QueuedConnection);
}

bool SceneScan::hasAppliedCombinedCalibration() const
{
  return m_scene->section("measuring").value("appliedCalibration").isObject();
}

void SceneScan::queuePlanar(quint32 target, Origin origin)
{
  const auto* mount = m_measuring->placement().mount(target);
  if (!mount || (mount->isWorkpiece() && !mount->step().source) || m_scene->planarDefinition(target).isEmpty()) return;
  if (!m_queue.contains(target) && !hasAppliedCombinedCalibration())
    emit m_measuring->planarNotice({tr("Automatic Planar calculation requires applied EG22 G1 and G2 radii."), Status::Error});
  if (m_pending && m_pending->target == target && m_origin == Origin::UpdatedTcp) origin = Origin::UpdatedTcp;
  if (m_queue.value(target) != Origin::UpdatedTcp) m_queue.insert(target, origin);
}

void SceneScan::placementChanged(quint32 target)
{
  updateCadWatches();
  queuePlanar(target, Origin::Restore);
  // A path-only repair preserves every CadMount field. Retire the old result, not its running future.
  if (m_pending && m_pending->target == target) m_pending->target = 0;
  emit availabilityChanged();
}

void SceneScan::invalidatePaths(bool updatedTcp)
{
  for (const auto* object : m_scene->objectList())
    if (object->cadOwner()) queuePlanar(object->objectId(), updatedTcp ? Origin::UpdatedTcp : Origin::Restore);
  for (const auto id : m_scene->scanPathIds())
    if (!m_scene->ownsInput(id)) m_scene->removeObjects({id});
}

void SceneScan::recalculateNext()
{
  if (!m_scene->viewport() || !m_scene->tableTop() || !m_measuring->clearanceError().isEmpty()) return;
  if (m_queue.isEmpty() || !m_measuring->probeSetupStatus().text.isEmpty() || !hasAppliedCombinedCalibration()) return;
  while (!m_queue.isEmpty()) {
    const auto target = m_queue.firstKey();
    const auto origin = m_queue.take(target);
    ScanPathSource source;
    source.target = target;
    source.definition = m_scene->planarDefinition(target);
    if (source.definition.isEmpty()) continue;
    // An executing path is retained until its owning attempt releases it.
    m_scene->removeObjects(m_scene->scanPathIds(target));
    const auto error = startPlanar(std::move(source), origin);
    if (error.isEmpty()) return;
    emit m_measuring->planarNotice({error, Status::Error});
  }
}

void SceneScan::generate(quint32 targetId, const QJsonObject& draft)
{
  const auto* target = m_scene->findObject(targetId);
  if (!target || (!target->cadOwner() && target != m_measuring->sphereScanTarget())) {
    m_measuring->setError(tr("Select a placed scan target."));
    return;
  }
  const bool spherePreset = target->sphere() != nullptr;
  const double searchFeed = draft.value("searchFeedMmS").toDouble();
  const int group = draft.value("group").toInt();
  if (!positiveFinite(searchFeed) || (!spherePreset && group != 1 && group != 2)) {
    m_measuring->setError(tr("Select a probe group and a positive search feed."));
    return;
  }
  if (const auto reason = m_measuring->scanInputStatus(true); !reason.text.isEmpty()) { m_measuring->setError(reason.text); return; }
  ScanPathSource source;
  source.target = targetId;
  source.predecessor = m_scene->scanPathIds(targetId).value(0);
  if (spherePreset) {
    if (!m_scene->tableTop()) { m_measuring->setError(tr("Cannot check table clearance. Check the installation table.")); return; }
    source.spherePlacement = m_measuring->spherePlacement();
    if (const auto reason = m_measuring->spherePlacementError(source.spherePlacement, targetId); !reason.isEmpty()) { m_measuring->setError(reason); return; }
    auto plan = createSphereTouchPlan(target->sphere()->touchParameters(m_measuring->ballRadiusMm()), searchFeed);
    if (!plan.plan) { m_measuring->setError(plan.error); return; }
    plan.plan->tableTop = m_scene->tableTop();
    m_origin = Origin::Editor;
    m_pending = std::move(source);
    if (!m_measuring->startMotion(std::move(*plan.plan), m_measuring->robotSetup())) m_pending.reset();
    return;
  }
  if (const auto reason = m_measuring->placement().recordError(targetId); !reason.isEmpty()) { m_measuring->setError(reason); return; }
  const auto* viewport = m_scene->viewport();
  if (!viewport) { m_measuring->setError(tr("The CAD viewport is unavailable.")); return; }
  if (draft.size() != 3) { m_measuring->setError(tr("Expected only Planar group, search feed and planes.")); return; }
  auto [definition, error] = viewport->makePlanarDefinition(targetId, draft.value("planes").toArray());
  if (!error.isEmpty()) { m_measuring->setError(error); return; }
  definition.insert("group", group);
  definition.insert("searchFeedMmS", searchFeed);
  source.definition = std::move(definition);
  m_measuring->setError(startPlanar(std::move(source), Origin::Editor));
}

QString SceneScan::startPlanar(ScanPathSource source, Origin origin)
{
  const auto target = source.target;
  if (!m_scene->viewport() || !m_scene->tableTop()) return tr("Cannot check CAD or table clearance.");
  if (const auto error = m_measuring->clearanceError(); !error.isEmpty()) return error;
  const auto* mount = m_measuring->placement().mount(target);
  const int group = source.definition.value("group").toInt();
  const double searchFeed = source.definition.value("searchFeedMmS").toDouble();
  if (origin != Origin::Editor) {
    if (const auto error = m_measuring->placement().recordError(target); !error.isEmpty()) return error;
  }
  auto contacts = m_scene->viewport()->planarContacts(source.definition, target, mount->modelSha256);
  if (const auto* error = std::get_if<QString>(&contacts)) return *error;
  PlanarScan scan{std::get<0>(std::move(contacts)), *mount, m_measuring->ballRadiusMm(), {}, m_scene->tableTop()};
  if (const auto* fixture = m_measuring->sphere())
    scan.sphere = fixture->touchParameters(scan.ballRadius);
  m_origin = origin;
  m_pending = std::move(source);
  try {
    m_measuring->trackCalculation(std::async(std::launch::async, &PlanarScan::solve, std::move(scan),
                                             m_measuring->robotSetup(), group, searchFeed));
  } catch (const std::system_error& error) {
    m_pending.reset();
    return tr("Cannot start Generate: %1").arg(QString::fromLocal8Bit(error.what()));
  }
  return {};
}

void SceneScan::finishGeneration(ProbeTouchMotionResult result, bool current)
{
  const auto source = *std::exchange(m_pending, std::nullopt);
  if (!source.target) return;
  const auto origin = m_origin;
  if (origin != Origin::Editor && !m_measuring->playback().robotAvailable()) {
    queuePlanar(source.target, origin);
    return;
  }
  QString error;
  quint32 id = 0;
  if (!current || !m_measuring->playback().robotAvailable())
    error = tr("Scan inputs changed. Generate again.");
  else if (!result.motion) error = result.error;
  else {
    error = pathError(source.target, source.spherePlacement, result.motion->plan());
    if (error.isEmpty()) std::tie(id, error) = m_scene->publishScanPath(source, std::move(*result.motion), origin != Origin::Editor);
  }
  if (id) m_queue.remove(source.target);
  if (origin == Origin::Editor) {
    m_measuring->setError(error);
    if (id && m_measuring->selectGenerated(id)) emit generatedPathSelected(id);
  } else if (!error.isEmpty()) emit m_measuring->planarNotice({error, Status::Error});
  else if (id && origin == Origin::UpdatedTcp)
    emit m_measuring->planarNotice({tr("%1 recalculated using the updated probe TCP.").arg(m_scene->findObject(id)->name())});
}

StatusMessage SceneScan::routeStatus(const SceneTouchPath& path) const
{
  const auto& plan = path.motion->plan();
  if (!path.source.sphereScan()) {
    if (!plan.cadMount || plan.cadMount->placementRevision < 1 || plan.cadMount->cadOwnerId.isEmpty())
      return {tr("Physical Planar Scan requires a measured mounting."), Status::Guidance};
    if (plan.passes.size() != 3 || (plan.passes.front().group != 1 && plan.passes.front().group != 2))
      return {tr("Physical Planar Scan requires three passes in G1 or G2."), Status::Guidance};
  } else if (!plan.sphereScan()) {
    return {tr("Sphere Scan requires G1 and G2 in order."), Status::Guidance};
  }
  if (!hasAppliedCombinedCalibration())
    return {tr("Physical Scan requires applied EG22 G1 and G2 radii."), Status::Guidance};
  return m_measuring->scanInputStatus();
}

std::variant<QJsonObject, QString> ProbeSamplingSource::compensationInputs() const
{
  const auto& plan = motion->plan();
  const auto calibrationAndBallCentre = probeInputs.value("calibration_and_ball_centre").toObject();
  const auto gauge = calibrationAndBallCentre.value("gauge").toObject();
  if (gauge.isEmpty()) return SceneScan::tr("Physical Scan requires an applied EG22 calibration with G1 and G2 radii.");
  const auto ball = JsonDocumentIo::vectorValue(calibrationAndBallCentre.value("ballCentreF"));
  const auto& tool = motion->robot().flangeToTcp;
  if (!ball || *ball != tool.topRightCorner<3, 1>())
    return SceneScan::tr("Sampled TCP differs from the ball centre in the probe setup snapshot.");
  const double physical = probeInputs.value("ball_radius_mm").toDouble();
  if (!positiveFinite(physical) || physical != plan.scanBallRadius || !positiveFinite(plan.searchFeed()))
    return SceneScan::tr("Invalid Scan feed or physical probe radius.");
  QJsonObject compensation{{"calibration_id", calibrationAndBallCentre.value("source")}, {"compensation_basis", "EG22"}};
  if (plan.cadMount) {
    if (plan.passes.size() != 3 || (plan.passes.front().group != 1 && plan.passes.front().group != 2))
      return SceneScan::tr("Planar Scan requires three passes in G1 or G2.");
    compensation.insert("compensation_radius_mm", gauge.value(plan.passes.front().group == 1 ? "radiusG1Mm" : "radiusG2Mm"));
  } else {
    if (!plan.sphereScan()) return SceneScan::tr("Sphere Scan requires G1 and G2 in order.");
    const auto nominal = plan.sphere->sphereRadius;
    QJsonArray distances;
    for (const auto key : {"radiusG1Mm", "radiusG2Mm"}) {
      const auto distance = nominal + gauge.value(key).toDouble();
      if (!std::isfinite(distance) || distance <= nominal)
        return SceneScan::tr("Invalid SPH25 nominal radius or G1/G2 contact distances.");
      distances.append(distance);
    }
    compensation.insert("groups", QJsonArray{1, 2});
    compensation.insert("contact_distances_mm", distances);
  }
  const V3d stylusInTcp = tool.topLeftCorner<3, 3>().row(2).transpose();
  for (const auto& pass : plan.passes) {
    const int group = pass.group;
    if (plan.cadMount && group != plan.passes.front().group)
      return SceneScan::tr("All Planar passes must use the same probe group.");
    const V3d expected = group == 1 ? V3d(0, 0, -1) : V3d(1, 0, 0);
    for (const auto& touch : pass.touches) {
      const V3d stylus = touch.start.topLeftCorner<3, 3>() * stylusInTcp;
      if ((stylus - expected).cwiseAbs().maxCoeff() > RoboCrap3D::Kr10RotEps)
        return SceneScan::tr("Sampled probe mounting disagrees with the G%1 stylus orientation.").arg(group);
    }
  }
  return compensation;
}

QString SceneScan::pathError(quint32 target, const QJsonObject& spherePlacement, const ProbeTouchPlan& plan) const
{
  if (!plan.cadMount) return m_measuring->spherePlacementError(spherePlacement, target);
  if (const auto error = m_measuring->clearanceError(); !error.isEmpty()) return error;
  const auto* sphere = m_measuring->sphere();
  if (bool(sphere) != plan.sphere.has_value() || (sphere && (sphere->center != plan.sphere->sphereCentre
      || sphere->radius != plan.sphere->sphereRadius || sphere->strutRadius != plan.sphere->strutRadius
      || sphere->strutRecess != plan.sphere->strutRecess)))
    return tr("The SPH25 clearance geometry changed. Generate again.");
  if (const auto error = m_measuring->placement().recordError(target); !error.isEmpty()) return error;
  return m_scene->planarMountError(target, plan);
}

QString SceneScan::sourceError(const ProbeSamplingSource& probe) const
{
  const auto* object = m_scene->findObject(probe.pathId);
  const auto* path = object ? object->touchPath() : nullptr;
  if (!path || path->motion != probe.motion) return tr("The scan path changed. Run RSI Sampling again.");
  if (const auto error = m_measuring->sampledToolError(probe); !error.isEmpty()) return error;
  if (const auto target = object->planarTarget()) {
    const auto* mount = m_measuring->placement().mount(target);
    if (!mount || !m_scanCad.files().contains(mount->modelPath))
      return tr("The sampled CAD file was removed or replaced. Run RSI Sampling again.");
    if (mount->isWorkpiece() && probe.inputs.value("step_file_sha256") != mount->step().fileSha256)
      return tr("The sampled STEP instance changed. Run RSI Sampling again.");
  }
  return pathError(path->source.target, path->source.spherePlacement, path->motion->plan());
}

std::variant<ProbeSamplingSource, QString> SceneScan::samplingSource(const SceneObject& object) const
{
  if (!object.isScanPath()) return tr("Select a generated Scan Path.");
  const auto& path = *object.touchPath();
  const auto planar = object.planarTarget();
  if (planar && path.source.definition != m_scene->planarDefinition(planar))
    return tr("The accepted Planar definition changed. Generate again.");
  if (const auto error = pathError(path.source.target, path.source.spherePlacement, path.motion->plan()); !error.isEmpty()) return error;
  if (planar) {
    const auto contacts = m_scene->viewport()->planarContacts(path.source.definition, planar, path.motion->plan().cadMount->modelSha256);
    if (const auto* error = std::get_if<QString>(&contacts)) return *error;
    const auto& planes = std::get<0>(contacts);
    const auto& plan = path.motion->plan();
    const auto& passes = plan.passes;
    if (passes.size() != qsizetype(planes.size()) || path.source.definition.value("searchFeedMmS") != plan.searchFeed())
      return tr("The saved Scan passes or feed changed. Generate again.");
    for (size_t i = 0; i < planes.size(); ++i) {
      const auto& plane = planes[i];
      const auto& pass = passes[i];
      if (path.source.definition.value("group") != pass.group || pass.sourceFace != plane.faceIndex
          || pass.role != plane.role || pass.touches.size() != plane.points.size())
        return tr("The %1 face or included grid changed. Generate again.").arg(plane.role);
      for (qsizetype j = 0; j < plane.points.size(); ++j) {
        const auto& point = plane.points[j];
        if (pass.touches[j].cell != point.index || pass.touches[j].localMaterialPoint != point.position)
          return tr("The %1 contact at (%2,%3) changed. Generate again.").arg(plane.role).arg(point.index.x()).arg(point.index.y());
      }
    }
  }
  ProbeSamplingSource probe{SessionKind::Scan, path.motion, object.objectId(), m_measuring->probeSetupSnapshot(), {}};
  if (const auto error = m_measuring->sampledToolError(probe); !error.isEmpty()) return error;
  auto compensation = probe.compensationInputs();
  if (const auto* error = std::get_if<QString>(&compensation)) return *error;
  probe.inputs = std::get<QJsonObject>(std::move(compensation));
  if (!planar) {
    probe.inputs.insert("target", "SPH25");
    probe.inputs.insert("target_scene_id", qint64(path.source.target));
    probe.inputs.insert("sphere_placement", path.source.spherePlacement);
    return probe;
  }
  const auto* mount = m_measuring->placement().mount(planar);
  probe.inputs.insert("planar", path.source.definition);
  probe.inputs.insert("workpiece_model", m_scene->findObject(planar)->name());
  probe.inputs.insert("model_sha256", mount->modelSha256);
  if (mount->isWorkpiece()) probe.inputs.insert("step_file_sha256", mount->step().fileSha256);
  return probe;
}

bool SceneScan::watchSource(const ScanPathSource& source)
{
  const auto* mount = m_measuring->placement().mount(source.target);
  return mount && (m_scanCad.files().contains(mount->modelPath) || m_scanCad.addPath(mount->modelPath));
}

void SceneScan::cadChanged(const QString& path)
{
  updateCadWatches(); // A file replacement can drop the native watch.
  const auto objects = m_scene->objectList();
  for (const auto* object : objects) {
    const auto* mount = object->cadOwner();
    if (!mount || mount->modelPath != path) continue;
    const auto id = object->objectId();
    const auto error = m_measuring->placement().checkCadChange(*mount);
    if (error.isEmpty()) {
      if (m_scene->scanPathIds(id).isEmpty()) queuePlanar(id, Origin::Restore);
    } else {
      m_queue.remove(id);
      for (const auto row : m_scene->scanPathIds(id))
        if (!m_scene->ownsInput(row)) m_scene->removeObjects({row});
      emit m_measuring->planarNotice({error, Status::Error});
    }
  }
  emit availabilityChanged();
}

void SceneScan::updateCadWatches()
{
  for (const auto target : m_queue.keys())
    if (m_scene->planarDefinition(target).isEmpty()) m_queue.remove(target);
  auto unused = m_scanCad.files();
  for (const auto* object : m_scene->objectList()) {
    const auto* mount = object->cadOwner();
    if (!mount || (mount->isWorkpiece() && (!mount->step().source || m_scene->planarDefinition(object->objectId()).isEmpty()))) continue;
    if (!unused.removeOne(mount->modelPath)) m_scanCad.addPath(mount->modelPath);
  }
  if (!unused.isEmpty()) m_scanCad.removePaths(unused);
}

void SceneScan::finishMeasurements(const ProbeSamplingSource& source)
{
  const auto& motion = *source.motion;
  const auto& job = *m_recorder->armedJob();
  if (m_run->error().isEmpty()) m_run->fail(sourceError(source));
  const auto rows = motion.acquireScan(job.scanSearches, m_run->detections());
  const int expected = job.inputs.value("touches").toInt();
  if (expected != motion.plan().touchCount(ProbeTouchPurpose::Scan) || job.scanSearches.size() != expected)
    m_run->fail(tr("Sampled SEARCH count differs from the Scan plan."));
  if (rows.size() != expected)
    m_run->fail(tr("Recorded %1 of %2 scan detections.").arg(rows.size()).arg(expected));

  for (const auto& row : rows) m_run->fail(row.error);
  const auto result = motion.plan().cadMount ? finishPlanarMeasurements(source, rows) : finishSphereMeasurements(source, rows);
  auto evidence = m_run->scanCompletionEvidence();
  if (!result.isEmpty()) {
    if (m_run->error().isEmpty()) m_recorder->setResult(result);
    else evidence.insert("fit", result);
  }
  m_recorder->addFile({"scan_completion.json", QJsonDocument(evidence).toJson()});
}

QJsonObject SceneScan::finishSphereMeasurements(const ProbeSamplingSource& source, const QVector<ProbeScanObservation>& rows)
{
  const auto& plan = source.motion->plan();
  QJsonObject result;
  const auto distances = source.inputs.value("contact_distances_mm").toArray();
  const auto target = quint32(source.inputs.value("target_scene_id").toInteger());
  QVector<double> residuals;
  const auto* object = m_scene->findObject(target);
  SceneSphere candidate;
  if (m_run->error().isEmpty()) {
    auto fit = fitProbeSphereScan(plan, rows, {distances.at(0).toDouble(), distances.at(1).toDouble()});
    if (const auto* error = std::get_if<QString>(&fit)) m_run->fail(*error);
    else {
      auto& sphere = std::get<ProbeSphereScanFit>(fit);
      candidate = *object->sphere();
      candidate.source = SceneSphere::Scan;
      candidate.center = sphere.centre;
      candidate.ballCenterRadius = distances.at(0).toDouble();
      candidate.ballCenterRadiusG2 = distances.at(1).toDouble();
      candidate.compensatedRadius = candidate.radius;
      candidate.points.clear();
      residuals = std::move(sphere.residuals);
      const V3d delta = sphere.centre - plan.sphere->sphereCentre;
      result = {{"sphere_centre_b_mm", JsonDocumentIo::vectorArray(sphere.centre)},
                {"displacement_b_mm", JsonDocumentIo::vectorArray(delta)}};
    }
  }
  double squares = 0.0;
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
    if (!residuals.isEmpty()) {
      squares += residuals[i] * residuals[i];
      candidate.points.append(*row.centre);
    }
    labels.prepend(QByteArray::number(row.detection.touch));
    for (double coordinate : *row.centre) labels.append(QByteArray::number(coordinate, 'g', 17));
    for (double value : {row.axialMm, row.lateralMm, row.angularDeg})
      labels.append(row.search.step ? QByteArray::number(value, 'g', 17) : QByteArray{});
    labels.append(residuals.isEmpty() ? QByteArray{} : QByteArray::number(residuals[i], 'g', 17));
    csv += labels.join(';') + '\n';
  }
  if (!residuals.isEmpty()) {
    candidate.rms = std::sqrt(squares / rows.size());
    if (!std::isfinite(candidate.rms)) m_run->fail(tr("The sphere Scan RMS is not finite."));
    else m_candidate = Candidate{m_recorder->sessionAttempt(), source, target, object->name(), std::move(candidate)};
  }
  m_recorder->addFile({"touches.csv", touches});
  m_recorder->addFile({"observations.csv", csv});
  return result;
}

QJsonObject SceneScan::finishPlanarMeasurements(const ProbeSamplingSource& source, const QVector<ProbeScanObservation>& rows)
{
  const auto& motion = *source.motion;
  const auto& job = *m_recorder->armedJob();
  const auto& names = PlanarObservations::scanFaceNames(motion.plan().cadMount->isWorkpiece());
  PlanarObservations observations;
  observations.compensationRadiusMm = job.inputs.value("compensation_radius_mm").toDouble();
  observations.physicalBallRadiusMm = source.probeInputs.value("ball_radius_mm").toDouble();
  std::array<QList<QByteArray>, 3> centreRows;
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
    QByteArray csvRow = QByteArray::number(row.detection.touch) + ';' + labels + ';' + faceName.toUtf8();
    for (double value : {centre.x(), centre.y(), centre.z(), row.axialMm, row.lateralMm, row.angularDeg})
      csvRow += ';' + QByteArray::number(value, 'g', 17);
    centreRows[face].append(csvRow);
  }
  m_recorder->addFile({"touches.csv", touches});

  ThreePlaneFit fit;
  QJsonObject result;
  if (m_run->error().isEmpty()) {
    const auto& placement = m_measuring->placement();
    const auto& path = *m_scene->findObject(source.pathId)->touchPath();
    const auto* object = m_scene->findObject(path.source.target);
    const auto& mounted = *object->cadOwner();
    fit = placement.fitPlacement(mounted, observations);
    if (!fit.diagnostic.isEmpty()) result.insert("diagnostic", fit.diagnostic);
    if (fit.workpieceInBase) {
      result.insert("workpiece_in_base", JsonDocumentIo::frameRows(*fit.workpieceInBase));
      auto candidate = mounted;
      candidate.placementRecord = {};
      candidate.workpieceInBase = *fit.workpieceInBase;
      if (!candidate.isWorkpiece()) {
        auto& points = std::get<QList<V3d>>(candidate.data);
        points.clear();
        for (auto& group : observations.ballCentres) points.append(std::move(group));
      }
      m_candidate = Candidate{m_recorder->sessionAttempt(), source, path.source.target, object->name(), std::move(candidate)};
    } else m_run->fail(fit.diagnostic);
  }
  for (int face = 0; face < 3; ++face) {
    const auto& residuals = fit.planeResidualsMm[face];
    for (qsizetype i = 0; i < centreRows[face].size(); ++i) {
      csv += centreRows[face][i] + ';';
      if (!residuals.isEmpty()) csv += QByteArray::number(residuals[i], 'g', 17);
      csv += '\n';
    }
  }
  m_recorder->addFile({"observations.csv", csv});
  return result;
}

void SceneScan::attachRecorder(SessionRecorder* recorder, RobotProgramRun* run)
{
  m_run = run;
  m_recorder = recorder;
  connect(run, &RobotProgramRun::released, this, &SceneScan::onRunReleased);
  connect(recorder, &SessionRecorder::executionArchiveWritten, this, &SceneScan::onArchiveWritten);
}

bool SceneScan::attemptActiveOrScanReviewPending() const
{
  return reviewing() || (m_run && m_run->active());
}

void SceneScan::stopReviewNotifications()
{
  if (m_recorder) disconnect(m_recorder, &SessionRecorder::executionArchiveWritten, this, &SceneScan::onArchiveWritten);
  if (m_run) disconnect(m_run, &RobotProgramRun::released, this, &SceneScan::onRunReleased);
}

void SceneScan::onRunReleased()
{
  if (resultArchived()) emit resultChanged();
}

bool SceneScan::reviewReady() const
{
  return resultArchived() && !m_run->active();
}

QString SceneScan::targetName() const
{
  return reviewReady() ? m_candidate->targetName : QString{};
}

QVariantList SceneScan::fittedCentre() const
{
  if (!reviewReady()) return {};
  const auto* sphere = std::get_if<SceneSphere>(&m_candidate->result);
  if (!sphere) return {};
  return {sphere->center.x(), sphere->center.y(), sphere->center.z()};
}

static QVariantList frameValues(const M4d& frame)
{
  const auto angles = rot2euler(frame.topLeftCorner<3, 3>());
  return {frame(0, 3), frame(1, 3), frame(2, 3), angles.A1, angles.B1, angles.C1};
}

QVariantList SceneScan::fittedFrame() const
{
  if (!reviewReady()) return {};
  const auto* part = std::get_if<SceneCadOwner>(&m_candidate->result);
  return part ? frameValues(part->workpieceInBase) : QVariantList{};
}

QVariantList SceneScan::displacement() const
{
  if (!reviewReady()) return {};
  const auto& plan = m_candidate->probe.motion->plan();
  if (const auto* sphere = std::get_if<SceneSphere>(&m_candidate->result)) {
    const V3d delta = sphere->center - plan.sphere->sphereCentre;
    return {delta.x(), delta.y(), delta.z()};
  }
  return frameValues(inverseRigidTransform(plan.cadMount->workpieceInBase)
                     * std::get<SceneCadOwner>(m_candidate->result).workpieceInBase);
}

void SceneScan::onArchiveWritten(const RecordWriteResult& result)
{
  if (!m_candidate || !(m_candidate->attempt == result.attempt) || archiveFailed() || resultArchived()) return;
  m_candidate->archiveFailed = !result.error.isEmpty();
  if (result.error.isEmpty()) {
    m_candidate->folder = result.folder;
    if (auto* sphere = std::get_if<SceneSphere>(&m_candidate->result)) sphere->scanFolder = result.folder;
  } else emit diagnostic(result.error);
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
  if (!reviewReady()) {
    emit diagnostic(tr("Reassign requires a released Scan with a successfully archived result."));
    return false;
  }
  const auto& candidate = *m_candidate;
  QString error;
  if (const auto* part = std::get_if<SceneCadOwner>(&candidate.result))
    error = m_scene->restorePlacementDrawing(part->cadOwnerId);
  else if (!m_measuring->clearanceError().isEmpty()) m_measuring->cancelSpherePlacement();
  if (error.isEmpty()) error = m_measuring->sampledToolError(candidate.probe);
  const auto& source = candidate.probe;
  const auto& plan = source.motion->plan();
  auto placement = source.inputs.value("sphere_placement").toObject();
  if (error.isEmpty()) error = pathError(candidate.target, placement, plan);
  if (error.isEmpty()) {
    if (const auto* sphere = std::get_if<SceneSphere>(&candidate.result)) {
      placement.insert("centre", QJsonObject{{"source", "scan"}, {"centerB", JsonDocumentIo::vectorArray(sphere->center)},
          {"ballCenterRadiiMm", source.inputs.value("contact_distances_mm")}, {"fitRmsMm", sphere->rms}});
      placement.insert("scanEvidence", QJsonObject{{"session_folder", candidate.folder},
          {"observations", JsonDocumentIo::pointArray(sphere->points)}});
      error = m_measuring->acceptSpherePlacement(*sphere, placement);
    } else {
      error = m_measuring->placement().commit(candidate.target, std::get<SceneCadOwner>(candidate.result), candidate.folder);
    }
  }
  emit diagnostic(error);
  if (!error.isEmpty()) return false;
  discard();
  return true;
}

void SceneScan::discard()
{
  if (!m_candidate) return;
  m_recorder->discardProbeArchive(m_candidate->attempt);
  m_candidate.reset();
  emit resultChanged();
}
