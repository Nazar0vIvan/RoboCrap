#include "viewport/occcontroller.h"
#include "viewport/assetpaths.h"

#include "occt/cadloadworker.h"
#include "occt/occviewport.h"
#include "occt/occviewwindow.h"

#include "geometry/plane.h"
#include "geometry/threeplanefit.h"
#include <Eigen/SVD>
#include <QJSEngine>
#include <QDir>
#include <QThread>
#include <QTimer>

#include <cmath>
#include <functional>
#include <utility>

#include <Font_FontMgr.hxx>
#include <Precision.hxx>
#include <Standard_Failure.hxx>

namespace RoboCrap3D {

namespace {

bool usesModel(const DrawingObject& object, const QString& path)
{
  for (const auto& part : object.parts)
    if (const auto* model = std::get_if<DrawingModel>(&part.geometry); model && !model->imported && model->path == path) return true;
  return false;
}

} // namespace

OccController::OccController(QString occtResources, QObject* parent)
  : QObject(parent), m_occtResources(std::move(occtResources))
{
  createWindow();
}

OccController::~OccController()
{
  m_shuttingDown = true;
  ++m_generation;
  for (auto* worker : {m_worker.get(), m_modelWorker.get()}) {
    if (!worker) continue;
    worker->requestInterruption();
    worker->wait();
  }
  if (m_window) {
    detachViewWindow(m_window);
    delete m_window.data();
  }
}

QWindow* OccController::viewWindow() const
{
  return m_window.data();
}

bool OccController::isReady() const
{
  return !m_loading && m_window && m_window->isReady();
}

bool OccController::isViewportReady() const
{
  return m_window && m_window->isViewportReady();
}

OccViewport* OccController::viewport()
{
  return m_window ? m_window->viewport() : nullptr;
}

// Without a native surface nothing is drawn now; the accepted document is replayed later.
ViewportOperationResult OccController::insertObject(const DrawingObject& object)
{
  if (!object.id || object.parts.isEmpty()) return {false, QStringLiteral("Empty object drawing.")};
  auto* drawing = viewport();
  const auto result = drawing ? drawing->insertObject(object) : ViewportOperationResult{true, {}};
  if (result.accepted) {
    m_document.objects.insert(object.id, object);
    if (drawing) applySelection(*drawing);
    // A model drawn before its load finishes is skipped; finishModelLoad redraws the object.
    for (const auto& part : object.parts)
      if (const auto* model = std::get_if<DrawingModel>(&part.geometry);
          model && !model->imported && !m_document.models.contains(model->path) && !m_modelQueue.contains({model->path, 0}))
        m_modelQueue.append({model->path, 0});
    startModelLoad();
  }
  if (!result.error.isEmpty()) emit message(result.error, true);
  return result;
}

NativeXyzDatums OccController::nativeXyzDatums(const QString& path)
{
  if (const auto loaded = m_document.models.value(path)) return loaded->nativeXyzDatums();
  if (!m_modelQueue.contains({path, 0})) m_modelQueue.append({path, 0});
  startModelLoad();
  return {}; // The path-specific completion signal resumes placement restoration.
}

quint64 OccController::requestStep(const QString& path)
{
  const auto request = m_nextRequest++;
  m_modelQueue.append({path, request});
  startModelLoad();
  return request;
}

const DrawingModel* DrawingDocument::cadOwnerModel(quint32 id) const
{
  const auto object = objects.constFind(id);
  if (object != objects.cend())
    for (const auto& part : object->parts) {
      const auto* model = std::get_if<DrawingModel>(&part.geometry);
      if (model && !model->cadOwnerId.isEmpty() && !part.style.decoration && model->modelInBase.allFinite())
        return model;
    }
  return nullptr;
}

QString OccController::cadModelSha256(quint32 objectId) const
{
  const auto* model = m_document.cadOwnerModel(objectId);
  if (!model) return {};
  const auto loaded = model->source(m_document.models);
  return loaded && loaded->error.isEmpty() ? QString::fromLatin1(loaded->modelSha256.toHex()) : QString{};
}

QString OccController::cadSourceError(quint32 id, const QString& expected, const QString& changedMessage) const
{
  const auto loaded = cadModelSha256(id);
  if (loaded.isEmpty()) return tr("Workpiece CAD is unavailable.");
  if (loaded != expected) return changedMessage;
  return cadSourceError(id);
}

DrawingFaceSelection DrawingDocument::cadOwnerFaceSelection(quint32 id) const
{
  const auto* model = cadOwnerModel(id);
  return model ? DrawingFaceSelection{id, model->path, model->source(models)} : DrawingFaceSelection{};
}

void OccController::setChamferPreview(DrawingChamferPreview preview)
{
  if (!preview.edge && !m_document.chamfer.edge) return;
  m_document.chamfer = std::move(preview);
  if (auto* drawing = viewport()) applySelection(*drawing);
}

void OccController::setPlanarScanTarget(quint32 objectId)
{
  m_document.face = m_document.cadOwnerFaceSelection(objectId);
  if (auto* drawing = viewport()) applySelection(*drawing);
}

QString OccController::showPlanarFace(int index, bool reversed, bool picking)
{
  auto& face = m_document.face;
  const auto previous = face;
  if (face.index != index) face.highlighted = {};
  face.index = index;
  face.reversed = reversed;
  face.picking = picking;
  if (auto* drawing = viewport()) {
    const auto result = drawing->setSelection();
    if (result.accepted && !result.error.isEmpty()) emit message(result.error, true);
    if (!result.accepted) {
      face = previous;
      applySelection(*drawing);
      return result.error;
    }
  }
  return {};
}

PlanarContactsResult OccController::planarContacts(const QJsonObject& definition, quint32 target, const QString& revision) const
{
  auto face = m_document.cadOwnerFaceSelection(target);
  if (!face.source) return tr("The workpiece CAD is unavailable. Wait for the model to load.");
  if (!face.source->error.isEmpty()) return face.source->error;
  if (cadModelSha256(target) != revision)
    return tr("The workpiece model has changed. Reassign the three faces.");

  const auto planes = definition.value("planes").toArray();
  const auto datums = face.source->nativeXyzDatums();
  if (!datums.error.isEmpty()) return datums.error;
  const auto checked = checkGrid(target, planes, std::move(face));
  if (!checked.error.isEmpty()) return checked.error;

  std::array<PlanarFaceContacts, 3> contacts;
  for (int role = 0; role < planes.size(); ++role) {
    const auto plane = planes.at(role).toObject();
    auto& result = contacts[role];
    result.role = QStringLiteral("%1Plane").arg(QStringLiteral("XYZ").at(role));
    result.faceIndex = plane.value("faceIndex").toInt();
    const auto& grid = *checked.grids.constFind(result.faceIndex);
    result.normal = grid.normal;
    if (plane.value("reversed").toBool()) result.normal = -result.normal;
    const V3d outward = datums.normals.row(role).transpose();
    if ((result.normal - outward).norm() > Precision::Angular()
        || std::abs(outward.dot(grid.points.front()) - datums.offsets[role]) > datums.toleranceMm)
      return tr("%1 must use the workpiece's native datum plane and its outward approach side.").arg(result.role);
    result.points.reserve(grid.points.size() - grid.skipped.size());
    for (int row = 0; row * grid.columns < grid.points.size(); ++row) {
      for (int col = 0; col < grid.columns; ++col) {
        const int offset = row * grid.columns + (row % 2 ? grid.columns - 1 - col : col);
        const QPoint index = grid.indexAt(offset);
        if (grid.skipped.contains(index)) continue;
        const auto& point = grid.points.at(offset);
        result.points.append({index, point});
      }
    }
  }
  return contacts;
}

QVariantMap OccController::restorePlanarGrids(const QJsonObject& definition)
{
  const auto target = m_document.face.target;
  auto [spacing, error, grids] = checkGrid(target, definition.value("planes").toArray(), m_document.face);
  if (!error.isEmpty()) {
    if (!m_document.face.sourceFileDigestError().isEmpty())
      return {{"error", tr("%1 Reload the workpiece model before assigning faces.").arg(error)}, {"staleFaces", true}};
    return {{"error", error}};
  }
  m_document.face.grids = std::move(grids);
  return {{"spacing", spacing}};
}

std::pair<QJsonObject, QString> OccController::makePlanarDefinition(quint32 target, const QJsonArray& planes) const
{
  const auto* model = m_document.cadOwnerModel(target);
  if (!model || target != m_document.face.target || model->path != m_document.face.path
      || m_document.face.source != model->source(m_document.models))
    return {{}, tr("Select the current placed workpiece again.")};
  QJsonArray saved;
  for (const auto& entry : planes) {
    const auto plane = entry.toObject();
    QJsonArray margins;
    for (const auto& text : plane.value("margins").toArray()) {
      bool ok;
      const double value = text.toString().toDouble(&ok);
      if (!ok || !std::isfinite(value) || value < 0) return {{}, tr("Enter a finite, nonnegative margin on each side.")};
      margins.append(value);
    }
    saved.append(QJsonObject{{"faceIndex", plane.value("faceIndex")}, {"reversed", plane.value("reversed")},
        {"countsUV", plane.value("countsUV")}, {"spacingMmUV", plane.value("spacingMmUV")},
        {"marginsMmLeftTopBottomRight", margins}, {"skippedUV", plane.value("skippedUV")}});
  }
  return {QJsonObject{{"planes", saved}}, {}};
}

OccController::CheckedGrid OccController::checkGrid(
    quint32 target, const QJsonArray& planes, DrawingFaceSelection face) const
{
  const auto* model = m_document.cadOwnerModel(target);
  if (!model || target != face.target || model->path != face.path || !face.source
      || face.source != model->source(m_document.models))
    return {{}, tr("Select the current placed workpiece again.")};
  if (const QString error = face.sourceFileDigestError(); !error.isEmpty()) return {{}, error};
  if (planes.size() != 3) return {{}, tr("Assign XPlane, YPlane and ZPlane.")};

  Eigen::Matrix3d normals;
  QSet<int> faces;
  QHash<int, DrawingGrid> grids;
  QVariantList spacing;
  for (int role = 0; role < 3; ++role) {
    const QString name = QStringLiteral("%1Plane").arg(QStringLiteral("XYZ").at(role));
    const QString prefix = name + QStringLiteral(": ");
    const auto draft = planes.at(role).toObject();
    face.index = draft.value("faceIndex").toInt();
    if (face.index <= 0) return {{}, prefix + tr("Assign a planar face.")};
    if (faces.contains(face.index)) return {{}, prefix + tr("Choose a different face for each role.")};
    faces.insert(face.index);
    const auto amounts = draft.value("countsUV").toArray();
    const auto pitches = draft.value("spacingMmUV").toArray();
    if (amounts.size() != 2 || pitches.size() != 2) return {{}, prefix + tr("Expected two counts and pitches.")};
    const QSize counts(amounts.at(0).toInt(), amounts.at(1).toInt());
    for (const auto& pitch : pitches)
      if (!pitch.isNull() && pitch.toDouble() <= 0) return {{}, prefix + tr("Expected positive spacing or automatic.")};
    const QSizeF requested(pitches.at(0).toDouble(-1), pitches.at(1).toDouble(-1));
    QStringList margins;
    for (const auto& value : draft.value("marginsMmLeftTopBottomRight").toArray())
      margins.append(QString::number(value.toDouble(-1), 'g', 17));
    auto preview = face.preview(counts, requested, margins);
    if (!preview.grid.fits) return {{}, prefix + preview.status};

    const auto skipped = draft.value("skippedUV");
    if (!skipped.isArray() || !draft.value("reversed").isBool()) return {{}, prefix + tr("Invalid plane draft.")};
    QSet<QPoint> excluded;
    for (const auto& value : skipped.toArray()) {
      const auto pair = value.toArray();
      if (pair.size() != 2) return {{}, prefix + tr("Expected a skipped U,V pair.")};
      const QPoint index(pair.at(0).toInt(), pair.at(1).toInt());
      if (index.x() < 1 || index.x() > counts.width()
          || index.y() < 1 || index.y() > counts.height() || excluded.contains(index))
        return {{}, prefix + tr("Each skipped index must occur once and lie inside the grid.")};
      excluded.insert(index);
    }
    QList<V3d> included;
    for (int i = 0; i < preview.grid.points.size(); ++i) {
      const QPoint index = preview.grid.indexAt(i);
      if (excluded.contains(index)) continue;
      if (preview.grid.invalid.contains(i))
        return {{}, prefix + tr("Point (%1,%2) is off the trimmed face. Skip it or change the grid.")
                                 .arg(index.x()).arg(index.y())};
      included.append(preview.grid.points.at(i));
    }
    if (included.size() < 3) return {{}, prefix + tr("At least three included points are required.")};
    const auto plane = Plane::fromPoints(included);
    if (!plane) return {{}, prefix + tr("Included points must be distinct and noncollinear.")};
    normals.row(role) = plane->normal().transpose();
    preview.grid.skipped = std::move(excluded);
    grids.insert(face.index, std::move(preview.grid));
    spacing.append(preview.spacing);
  }
  const Eigen::JacobiSVD<Eigen::Matrix3d> svd(normals);
  const double minimumRatio = std::sqrt(3.0) * 0.01 / 0.20;
  if (svd.info() != Eigen::Success || svd.singularValues().minCoeff() < minimumRatio * svd.singularValues().maxCoeff())
    return {{}, tr("The plane normals are dependent or ill-conditioned. Choose three independent directions.")};

  return {std::move(spacing), {}, std::move(grids)};
}

QVariantMap OccController::updatePlanarGrid(QSize counts, QSizeF spacing, const QStringList& margins)
{
  auto& face = m_document.face;
  auto [grid, status, usedSpacing] = face.preview(counts, spacing, margins);
  const auto invalid = grid.invalid.values();
  if (face.index) {
    auto& stored = face.grids[face.index];
    grid.skipped = std::move(stored.skipped);
    stored = std::move(grid);
  }
  if (auto* drawing = viewport()) {
    const auto displayed = drawing->setSelection();
    if (!displayed.error.isEmpty()) status = (status + " " + displayed.error).trimmed();
  }
  return {{QStringLiteral("message"), status}, {QStringLiteral("spacing"), usedSpacing},
          {QStringLiteral("invalid"), QVariant::fromValue(invalid)}};
}

void OccController::setGridVisibility(bool showAll, const QList<int>& assignedFaces)
{
  auto& face = m_document.face;
  for (auto it = face.grids.begin(); it != face.grids.end(); ) {
    if (assignedFaces.contains(it.key())) ++it;
    else it = face.grids.erase(it);
  }
  face.showAllPoints = showAll;
  if (auto* drawing = viewport()) applySelection(*drawing);
}

void OccController::setGridSelection(const QList<QPoint>& skipped, QPoint highlighted, bool picking)
{
  auto& face = m_document.face;
  face.pickingPoints = picking && face.index && !face.picking;
  if (!face.index) return;
  auto& grid = face.grids[face.index];
  const QSet<QPoint> indices(skipped.begin(), skipped.end());
  if (grid.skipped == indices && face.highlighted == highlighted) return;
  grid.skipped = indices;
  face.highlighted = highlighted;
  if (auto* drawing = viewport()) applySelection(*drawing);
}

void OccController::removeObject(quint32 id)
{
  m_document.objects.remove(id);
  if (auto* drawing = viewport()) {
    if (const auto removed = drawing->removeObject(id); !removed.error.isEmpty()) emit message(removed.error, true);
    applySelection(*drawing);
  }
}

void OccController::setObjectVisible(quint32 id, bool visible)
{
  auto it = m_document.objects.find(id);
  if (it == m_document.objects.end() || it->visible == visible) return;
  auto* drawing = viewport();
  const auto result = drawing ? drawing->setObjectVisible(id, visible) : ViewportOperationResult{true, {}};
  if (result.accepted) {
    it->visible = visible;
    if (drawing) applySelection(*drawing);
  }
  if (!result.error.isEmpty()) emit message(result.error, true);
}

void OccController::setObjectDiagnostics(quint32 id, const DrawingDiagnostics& diagnostics)
{
  auto it = m_document.objects.find(id);
  if (it == m_document.objects.end()) return;
  auto* drawing = viewport();
  const auto result = drawing ? drawing->setObjectDiagnostics(id, diagnostics) : ViewportOperationResult{true, {}};
  if (result.accepted) it->diagnostics = diagnostics;
  if (!result.error.isEmpty()) emit message(result.error, true);
}

void OccController::setDraftAxis(const std::optional<DrawingAxis>& axis)
{
  const auto& previous = m_document.axis;
  if ((!axis && !previous) || (axis && previous && axis->center == previous->center
      && axis->direction == previous->direction && axis->length == previous->length)) return;
  auto* drawing = viewport();
  const auto result = drawing ? drawing->setDraftAxis(axis) : ViewportOperationResult{true, {}};
  if (result.accepted) m_document.axis = axis;
  if (!result.error.isEmpty()) emit message(result.error, true);
}

void OccController::setShowSpindleTcp(bool visible)
{
  if (m_showSpindleTcp == visible) return;
  m_showSpindleTcp = visible;
  emit showSpindleTcpChanged();
}

void OccController::setShowSpindleCollet(bool visible)
{
  if (m_showSpindleCollet == visible) return;
  m_showSpindleCollet = visible;
  emit showSpindleColletChanged();
}

void OccController::setActiveTool(RobotTool tool)
{
  if (m_activeTool == tool) return;
  m_activeTool = tool;
  if (m_window) m_window->setActiveTool(tool);
}

void OccController::setSpindleFrames(const std::optional<M4d>& tcp, const std::optional<M4d>& collet)
{
  m_pose.spindleTcpInBase = tcp;
  m_pose.erInBase = collet;
  auto* drawing = viewport();
  if (!drawing) return;
  if (const auto frames = drawing->setSpindleFrames(tcp, collet); !frames.accepted) emit message(frames.error, true);
}

EdgePick OccController::pickedEdge(quint32 target)
{
  if (const auto* drawing = viewport()) return drawing->pickedEdge(target);
  return tr("The workpiece viewport is unavailable.");
}

void OccController::setSelectedEdge(std::shared_ptr<const DrawingEdge> edge)
{
  m_document.selected.clear();
  m_document.edge = std::move(edge);
  if (auto* drawing = viewport()) applySelection(*drawing);
}

void OccController::setSelectedObjects(const QList<quint32>& ids)
{
  m_document.edge.reset();
  m_document.selected = ids;
  if (auto* drawing = viewport()) applySelection(*drawing);
}

void OccController::setToolSelected(bool selected)
{
  m_document.toolSelected = selected;
  if (auto* drawing = viewport()) applySelection(*drawing);
}

void OccController::applySelection(OccViewport& drawing)
{
  const auto result = drawing.setSelection();
  if (!result.error.isEmpty()) emit message(result.error, true);
}

QString OccController::initializeOcct() const
{
  const QDir resources(m_occtResources);
  if (!resources.exists(QStringLiteral("Shaders")) || !resources.exists(QStringLiteral("XSTEPResource"))) {
    return QStringLiteral("OCCT runtime resources are missing: %1").arg(m_occtResources);
  }

  const std::pair<const char*, const char*> paths[] = {
    {"CSF_ShadersDirectory", "Shaders"}, {"CSF_MDTVTexturesDirectory", "Textures"},
    {"CSF_SHMessage", "SHMessage"}, {"CSF_XSMessage", "XSMessage"},
    {"CSF_STEPDefaults", "XSTEPResource"}, {"CSF_PluginDefaults", "StdResource"},
    {"CSF_StandardDefaults", "StdResource"}, {"CSF_XCAFDefaults", "StdResource"}
  };
  for (const auto& [variable, directory] : paths)
    qputenv(variable, resources.filePath(QLatin1String(directory)).toUtf8());
  try {
    Font_FontMgr::GetInstance()->InitFontDataBase();
    return {};
  } catch (const Standard_Failure& failure) {
    return QStringLiteral("Cannot initialize OCCT: %1").arg(QString::fromUtf8(failure.what()));
  }
}

void OccController::createWindow()
{
  if (m_window || m_shuttingDown) return;
  if (!m_occtInitialized) {
    const QString error = initializeOcct();
    m_occtInitialized = error.isEmpty();
    if (!m_occtInitialized) {
      setError(error);
      return;
    }
  }
  m_window = new OccViewWindow(m_document, m_pose);
  QJSEngine::setObjectOwnership(m_window, QJSEngine::CppOwnership);
  QObject::connect(m_window, &OccViewWindow::readyChanged, this, &OccController::readyChanged);
  QObject::connect(m_window, &OccViewWindow::viewportReadyChanged, this, &OccController::viewportReadyChanged);
  QObject::connect(m_window, &OccViewWindow::gridPointPicked, this, &OccController::gridPointPicked);
  QObject::connect(m_window, &OccViewWindow::gridEditKeyPressed, this, &OccController::gridEditKeyPressed);
  QObject::connect(m_window, &OccViewWindow::facePicked, this, &OccController::facePicked);
  QObject::connect(m_window, &OccViewWindow::applicationSelectionRequested,
                   this, &OccController::applicationSelectionRequested);
  QObject::connect(m_window, &OccViewWindow::toolSelectionRequested, this, &OccController::toolSelectionRequested);
  QObject::connect(m_window, &OccViewWindow::errorOccurred, this, &OccController::setError);
  QObject::connect(m_window, &QObject::destroyed, this, &OccController::onViewWindowDestroyed);
  QObject::connect(m_window, &OccViewWindow::deleteSelectionRequested, this, &OccController::deleteSelectionRequested);
  if (m_visuals && m_shapes) m_window->setScene(*m_visuals, m_shapes);
  m_window->setActiveTool(m_activeTool);
  emit viewWindowChanged();
}

void OccController::detachViewWindow(QWindow* window)
{
  if (!m_window || window != m_window.data()) return;
  m_window->hide();
  m_window->releaseSurface();
  m_window->setParent(nullptr);
}

void OccController::setError(const QString& error)
{
  if (m_error == error) return;
  m_error = error;
  emit errorStringChanged();
  if (!error.isEmpty()) emit message(error, true);
}

ViewportOperationResult OccController::loadRobot(const RobotVisualModel& visuals,
                                                 const DrawingPose& pose)
{
  Q_ASSERT(QThread::currentThread() == thread());
  if (m_shuttingDown) return {false, QStringLiteral("The viewport is shutting down.")};
  if (m_visuals) return {m_error.isEmpty(), m_error};
  createWindow();
  if (!m_window) return {false, m_error};
  m_visuals = visuals;
  m_pose = pose;
  QStringList sources;
  for (const auto& link : visuals.links) sources.append(link.fileName);
  sources += visuals.tools;
  setError({});
  m_loading = true;
  emit loadingChanged();
  emit readyChanged();
  const quint64 generation = ++m_generation;
  m_worker = std::make_unique<CadLoadWorker>(sources);
  QObject::connect(m_worker.get(), &QThread::finished, this,
                   std::bind(&OccController::finishRobotLoad, this, generation), Qt::QueuedConnection);
  m_worker->start();
  return {true, {}};
}

void OccController::onViewWindowDestroyed()
{
  if (m_shuttingDown) return;
  emit readyChanged();
  emit viewportReadyChanged();
  // A host may destroy its child QWindow before QML's detach handler runs.
  // QPointer prevents double deletion; renderer replay values are retained.
  QTimer::singleShot(0, this, &OccController::createWindow);
}

void OccController::finishRobotLoad(quint64 generation)
{
  if (m_shuttingDown || generation != m_generation) return;
  m_worker->wait();
  auto result = std::make_shared<CadLoadResult>(m_worker->takeResult());
  m_worker.reset();
  m_loading = false;
  emit loadingChanged();
  if (!result->error.isEmpty()) {
    setError(result->error);
    emit readyChanged();
    return;
  }
  m_shapes = std::move(result);
  if (m_window)
    m_window->setScene(*m_visuals, m_shapes);
  else
    createWindow();
  emit readyChanged();
}

void OccController::startModelLoad()
{
  if (m_shuttingDown || m_modelWorker || m_modelQueue.isEmpty()) return;
  m_modelWorker = std::make_unique<CadLoadWorker>(QStringList{m_modelQueue.first().first});
  QObject::connect(m_modelWorker.get(), &QThread::finished, this, &OccController::finishModelLoad,
                   Qt::QueuedConnection);
  m_modelWorker->start();
}

void OccController::finishModelLoad()
{
  if (m_shuttingDown) return;
  m_modelWorker->wait();
  const auto result = std::make_shared<const CadLoadResult>(m_modelWorker->takeResult());
  m_modelWorker.reset();
  const auto [path, request] = m_modelQueue.takeFirst();
  if (request) {
    const StepImport imported{result, result->nativeXyzDatums(), QString::fromLatin1(result->fileSha256.toHex())};
    emit stepLoaded(request, imported);
    startModelLoad();
    return;
  }
  // Deployed models are loaded once per path.
  m_document.models.insert(path, result);
  if (!result->error.isEmpty()) {
    emit message(result->error, true);
  } else if (auto* drawing = viewport()) {
    for (const auto& object : std::as_const(m_document.objects)) {
      if (!usesModel(object, path)) continue;
      const auto redrawn = drawing->insertObject(object);
      if (!redrawn.error.isEmpty()) emit message(redrawn.error, true);
    }
    applySelection(*drawing);
  }
  emit modelLoadFinished(path);
  emit cadModelsChanged();
  startModelLoad();
}

ViewportOperationResult OccController::applyRobotTransforms(const DrawingPose& pose)
{
  Q_ASSERT(QThread::currentThread() == thread());
  if (!isReady()) return {false, QStringLiteral("The robot preview is not ready.")};
  const auto result = m_window->applyTransforms(pose);
  if (result.accepted) {
    m_pose = pose;
    setError({});
  } else if (m_error == result.error) {
    emit message(result.error, true);
  } else {
    setError(result.error);
  }
  return result;
}

} // namespace RoboCrap3D
