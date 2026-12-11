#ifdef USE_FELGO_HOT_RELOAD
#include <FelgoApplication>
#include <FelgoHotReload>

#include <QDir>
#include <QStandardPaths>
#endif

#include <QApplication>
#include <QLockFile>
#include <QMessageBox>
#include <qt_windows.h>
#include <memory>

#include <QFontDatabase>
#include <QLocale>
#include <QMetaType>
#include <QQmlApplicationEngine>
#include <QQmlEngine>

#include "viewport/viewportqmltypes.h"
#include "viewport/assetpaths.h"
#include "robot/robotcontroller.h"

#include "backendqmltypes.h"
#include "workspacecontroller.h"
#include "devices/devicehub.h"
#include "records/sessionrecorder.h"

#include "devices/fts/rdtmessage.h"
#include "devices/fts/ftsdevice.h"
#include "devices/plc/plcdevice.h"
#include "devices/rsi/rsidevice.h"

#include <QDebug>

namespace {

void logViewportMessage(const QString& text, bool error)
{
  qInfo().noquote() << (error ? "[ERROR]" : "[INFO]") << "3D:" << text;
}

} // namespace

int main(int argc, char* argv[])
{
  QLocale::setDefault(QLocale::English);
  QApplication app(argc, argv);
  qSetMessagePattern(QStringLiteral("[%{time yyyy-MM-dd hh:mm:ss}] %{message}"));

  // Every installation on this Windows host exports to C:/RoboCrapJobs.
  // Kernel handle lifetime also releases the name after an abnormal exit.
  const std::unique_ptr<void, decltype(&CloseHandle)> exchange(
      CreateMutexW(nullptr, FALSE, L"Global\\RoboCrapJobs.Owner"), &CloseHandle);
  const DWORD exchangeError = GetLastError();
  if (!exchange || exchangeError == ERROR_ALREADY_EXISTS) {
    QMessageBox::critical(nullptr, QObject::tr("Installation unavailable"),
                          QObject::tr("Cannot own C:/RoboCrapJobs (Windows error %1).").arg(exchangeError));
    return 1;
  }
  QLockFile stateLock(SceneModel::StatePath + QStringLiteral(".lock"));
  stateLock.setStaleLockTime(0);
  if (!stateLock.tryLock(0)) {
    QMessageBox::critical(nullptr, QObject::tr("Installation unavailable"),
                          QObject::tr("Cannot lock %1 (lock error %2).").arg(SceneModel::StatePath).arg(stateLock.error()));
    return 1;
  }
  auto [state, error] = ProbeSettingsIo::readObjectFile(SceneModel::StatePath);
  if (error.isEmpty()) error = SceneModel::stateError(state);
  if (!error.isEmpty()) {
    QMessageBox::critical(nullptr, QObject::tr("Invalid installation state"), SceneModel::StatePath + ": " + error);
    return 1;
  }

#ifdef USE_FELGO_HOT_RELOAD
  FelgoApplication felgo;
#endif

  for (const char* path : {"://fonts/roboto/Roboto-Regular.ttf", "://fonts/roboto/Roboto-Medium.ttf",
                           "://fonts/roboto/Roboto-Bold.ttf"}) {
    if (QFontDatabase::addApplicationFont(path) == -1)
      qWarning() << "Failed to load font from resources:" << path;
  }

  qRegisterMetaType<RDTResponse>("RDTResponse");
  qRegisterMetaType<QVector<RDTResponse>>("QVector<RDTResponse>");
  qRegisterMetaType<QVector<QVector<V6d>>>("QVector<QVector<V6d>>");
  qRegisterMetaType<V6d>("V6d");
  qRegisterMetaType<QVector<ProbeSearchProfile>>("QVector<ProbeSearchProfile>");
  qRegisterMetaType<ProbeTouchDetection>("ProbeTouchDetection");
  qRegisterMetaType<ProbeAttempt>("ProbeAttempt");
  qRegisterMetaType<RsiCapture>("RsiCapture");
  qRegisterMetaType<PlcIoRecord>("PlcIoRecord");

  // The scene outlives the QML engine and survives workspace recreation.
  SceneModel scene(std::move(state));
  SceneEndEffectors endEffectors(scene);
  if (const auto reason = endEffectors.restoreSpindle(); !reason.isEmpty()) {
    QMessageBox::critical(nullptr, QObject::tr("Invalid installation state"), SceneModel::StatePath + ": " + reason);
    return 1;
  }
  SceneSingletonQml::s_inst = &scene;
  SceneEndEffectorsQml::s_inst = &endEffectors;

  auto* plcDev = new PlcDevice(QStringLiteral("PLC_AS332T"));
  auto* ftsDev = new FtsDevice(QStringLiteral("FTS_Delta"));
  auto* rsiDev = new RsiDevice(QStringLiteral("KRC4_RSI"));

  DeviceHub hub;

  hub.add(QStringLiteral("plc"), plcDev, DeviceHub::DeviceGroup::General);
  hub.add(QStringLiteral("fts"), ftsDev, DeviceHub::DeviceGroup::Control);
  hub.add(QStringLiteral("rsi"), rsiDev, DeviceHub::DeviceGroup::Control);

  DeviceHubQml::s_inst = &hub;

  hub.startAll();

  ScenePlayback playback(&scene);
  ScenePlaybackQml::s_inst = &playback;
  SceneMachining machining(&scene, &endEffectors, &playback);
  SceneMachiningQml::s_inst = &machining;

  WorkspaceController workspaceController(&scene, &machining, &endEffectors);
  SceneCalibration calibration(&workspaceController, &endEffectors, &playback);
  machining.attachPlacement(calibration.placement(), &workspaceController);
  SceneCalibrationQml::s_inst = &calibration;

  // Declared before preparation, which calls it until its own destruction.
  SessionRecorder recorder;
  QObject::connect(rsiDev, &RsiDevice::captureReady, &recorder, &SessionRecorder::addRsiCapture,
                   Qt::QueuedConnection);
  QObject::connect(rsiDev, &RsiDevice::tableRetired, &recorder, &SessionRecorder::onTableRetired, Qt::QueuedConnection);
  QObject::connect(plcDev, &PlcDevice::ioRecorded, &recorder, &SessionRecorder::addPlcRecord, Qt::QueuedConnection);
  QObject::connect(&recorder, &SessionRecorder::plcCaptureRequested, plcDev, &PlcDevice::flushRecords, Qt::QueuedConnection);
  QObject::connect(plcDev, &PlcDevice::captureDrained, &recorder, &SessionRecorder::plcCaptureDrained, Qt::QueuedConnection);
  QObject::connect(&recorder, &SessionRecorder::captureRequested, rsiDev, &RsiDevice::flushCapture,
                   Qt::QueuedConnection);

  SceneMachiningPreparation preparation(&workspaceController, &machining, &calibration);
  SceneMachiningPreparationQml::s_inst = &preparation;
  preparation.attachRecorder(&recorder);
  // The outgoing table must be retired on ControlIO before publishing another KRL file.
  QObject::connect(&preparation, &SceneMachiningPreparation::retireCorrections,
                   rsiDev, &RsiDevice::clearCorrections, Qt::BlockingQueuedConnection);
  // Implicitly shared corrections and their log identifier cross to ControlIO together.
  QObject::connect(&preparation, &SceneMachiningPreparation::correctionsReady,
                   rsiDev, &RsiDevice::setCorrections, Qt::QueuedConnection);
  QObject::connect(rsiDev, &RsiDevice::tableInstalled, &preparation, &SceneMachiningPreparation::confirmInstallation,
                   Qt::QueuedConnection);
  // PLC feedback owns run admission; ControlIO applies permission changes before returning.
  preparation.attachPlc(hub.device(QStringLiteral("plc")), hub.device(QStringLiteral("rsi")));
  QObject::connect(&recorder, &SessionRecorder::machiningCaptureRequested,
                   rsiDev, &RsiDevice::armMachiningCapture, Qt::QueuedConnection);
  QObject::connect(&preparation, &SceneMachiningPreparation::motionPermission,
                   rsiDev, &RsiDevice::permitMotion, Qt::BlockingQueuedConnection);
  // Touches and the final capture share a GUI receiver, also during the recorder's shutdown drain.
  QObject::connect(rsiDev, &RsiDevice::touchDetected, &recorder, &SessionRecorder::probeTouch, Qt::QueuedConnection);
  QObject::connect(rsiDev, &RsiDevice::scanSearchFailed, &recorder, &SessionRecorder::scanSearchFailed, Qt::QueuedConnection);
  // Disable result dispatch and finish the worker before shutting down ControlIO.
  QObject::connect(&app, &QApplication::aboutToQuit, &preparation, &SceneMachiningPreparation::shutdown);
  QObject::connect(&app, &QApplication::aboutToQuit, &calibration, &SceneCalibration::shutdown);
  QObject::connect(&app, &QApplication::aboutToQuit, &hub, &DeviceHub::stopAll);
  // After stopAll: the devices' last captures and PLC rows, then the record writes.
  QObject::connect(&app, &QApplication::aboutToQuit, &recorder, &SessionRecorder::shutdown);

  RoboCrap3D::OccController viewportController(
      RoboCrap3D::ViewportAssets::applicationAssets().occtResources);
  scene.setViewport(&viewportController);
  QObject::connect(&machining, &SceneMachining::draftAxisChanged,
                   &viewportController, &RoboCrap3D::OccController::setDraftAxis);
  OccControllerQml::s_inst = &viewportController;
  RoboCrap3D::RobotController robotController(&viewportController, &endEffectors, &playback);
  playback.setRobotController(&robotController);
  QObject::connect(&workspaceController, &WorkspaceController::resetRequested, &playback, &ScenePlayback::stop);
  QObject::connect(&viewportController, &RoboCrap3D::OccController::workpieceModelsChanged,
                   &calibration, &SceneCalibration::availabilityChanged);
  QObject::connect(&viewportController, &RoboCrap3D::OccController::applicationSelectionRequested,
                   &workspaceController, &WorkspaceController::pickObject);
  QObject::connect(&viewportController, &RoboCrap3D::OccController::toolSelectionRequested,
                   &workspaceController, &WorkspaceController::selectTool);
  QObject::connect(&workspaceController, &WorkspaceController::toolSelectedChanged,
                   &viewportController, &RoboCrap3D::OccController::setToolSelected);
  QObject::connect(&viewportController, &RoboCrap3D::OccController::deleteSelectionRequested,
                   &workspaceController, &WorkspaceController::deleteSelected);

  QObject::connect(&viewportController, &RoboCrap3D::OccController::message, &app, &logViewportMessage);
  QObject::connect(&robotController, &RoboCrap3D::RobotController::message, &app, &logViewportMessage);

  if (const auto error = scene.installTable(); !error.isEmpty()) {
    QMessageBox::critical(nullptr, QObject::tr("Cannot install table"), SceneModel::StatePath + ": " + error);
    return 1;
  }
  calibration.restorePlacement();
  robotController.loadRobot();

  QQmlApplicationEngine engine;

#ifdef USE_FELGO_HOT_RELOAD
  felgo.initialize(&engine);
#endif

#ifdef USE_FELGO_HOT_RELOAD

  const QString appName = QCoreApplication::applicationName();
  const QString appDataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

  const QString hotReloadModulesPath =
      QDir(appDataPath).filePath(
        QStringLiteral("FelgoDevApp/%1/%1/qml/Modules").arg(appName)
      );

  engine.addImportPath(hotReloadModulesPath);

  qWarning() << "Application name:"
             << QCoreApplication::applicationName();

  qWarning() << "App data:"
             << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

  FelgoHotReload felgoHotReload(&engine);

#else

  engine.loadFromModule("robocrap_qml_module", "Main");

  if (engine.rootObjects().isEmpty())
    return 77;

#endif

  return app.exec();
}
