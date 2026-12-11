#pragma once

#include "devices/abstractdevice.h"
#include "geometry/searchprofile.h"

#include <QByteArray>
#include <QUuid>
#include <QVector>

#include <optional>

class QNetworkDatagram;
class QTimer;
class QUdpSocket;

enum class SessionKind { TestLin = 0, Calibration = 1, Scan = 2, Chamfer = 3 };

enum class MachiningRunPhase { Approach, WaitingOn, Cutting, WaitingOff, SendingResult, WaitingEcho, Stopping, Retreat };
const char* machiningRunPhaseName(MachiningRunPhase phase);

struct ProbeAttempt
{
  SessionKind kind = SessionKind::Calibration;
  QString jobId;
  QUuid executionId;
  bool numbered() const { return kind == SessionKind::Calibration || kind == SessionKind::Scan; }
  bool operator==(const ProbeAttempt& other) const
  {
    return executionId == other.executionId && kind == other.kind && jobId == other.jobId;
  }
};

// One accepted controller request of a capture, stamped with recordClockNs() (devices/recordclock.h).
struct RsiCaptureRecord
{
  qint64 receivedNs = 0; // Dequeued from the socket.
  qsizetype xmlBegin = 0; // Request bytes in RsiCapture::requestXml.
  qsizetype xmlSize = 0;
  // Only the newest request of one read is answered; replyNs is -1 for the others.
  qint64 entryNs = -1; // Receive handler entry.
  qint64 sleepNs = -1; // ControlIO event loop last went to sleep before the handler.
  qint64 wakeNs = -1; // ControlIO event loop last woke up before the handler.
  qint64 previousDoneNs = -1; // Previous replying handler finished.
  qint64 replyNs = -1; // writeDatagram called.
  qint64 writeNs = -1; // writeDatagram duration.
  qint64 written = -1; // writeDatagram result.
  qsizetype streamIndex = -1; // Index of the correction sent in the reply.
  V6d correction = V6d::Zero();
  bool stop = false;
  qint64 result = 0;
  std::optional<SearchPhase> detectionPhase; // First contact, including unanswered requests.
  std::optional<SearchPhase> replyPhase;
  double progress = 0.0; // After the last successful write on this touch.
  bool restart = false;
  bool writeOk = false;
  const char* machiningPhase = nullptr;
  qint64 deadlineNs = -1;
};

// Requests stored during the exchange with one stream table, handed over without file work.
struct RsiCapture
{
  QString diagnosticId; // The table's Sampling identifier.
  QVector<RsiCaptureRecord> records;
  QByteArray requestXml; // Accepted request datagrams, concatenated as received.
  qsizetype dropped = 0; // Requests not stored because the reserved memory was full.
  bool completed = false; // The stream reached Stopping (Result 1 echoed).
  QUuid executionId; // Acquisition owner, including silence chunks.
  bool finalFlush = false;
};

// KUKA RSI UDP partner: answers every controller cycle and, while the controller reports
// Start = 1, plays the correction stream selected by the request's TouchIndex.
class RsiDevice : public AbstractDevice
{
  Q_OBJECT

  struct SearchCursor
  {
    SearchTiming suffix;
    SearchSample last;
    int cycle = 0;
    int settle = RsiSettleCycles;
    bool restart = false;
  };

public:
  // Fields of a controller <Rob> packet; other elements are ignored.
  struct Request
  {
    quint64 ipoc = 0;
    bool validSignals = false;
    bool start = false;
    qint64 result = 0;
    qsizetype touchIndex = 0; // Stream index; 0 when the context leaves TouchIndex unconnected.
    bool touch = false; // Touch 1: the probe input $IN[8] of RSI_Probe_Calibration is on.
    std::optional<V6d> joints; // AIPos A1-A6, deg; empty when missing or not numeric.
    bool delayed = false;
  };

  // One PC reply. Stop ends RSI_MOVECORR; Result = 1 reports normal completion.
  struct Reply
  {
    quint64 ipoc = 0;
    V6d correction = V6d::Zero(); // Relative X/Y/Z mm, A/B/C deg.
    bool stop = false;
    qint64 result = 0;
    std::optional<SearchCursor> cursor; // Proposed until the complete datagram is written.
    bool restart = false;
  };

  explicit RsiDevice(const QString& name, QObject* parent = nullptr);

  Q_INVOKABLE void connectDevice(const QVariantMap& config);
  Q_INVOKABLE void disconnectDevice();
  Q_INVOKABLE void confirmSpindle(const QVariantMap& confirmation);

public slots:
  bool clearCorrections()
  {
    setCorrections({}, {});
    return m_attempt.jobId.isEmpty() && m_streams.isEmpty() && m_profiles.isEmpty();
  }
  // Discard buffered requests and reset run/peer state; install the table in Idle.
  // Numbered probes use profiles[TouchIndex - 1]. Chamfer and Test LIN use streams[0].
  void setCorrections(const QVector<QVector<V6d>>& streams, const ProbeAttempt& job,
                      const QVector<ProbeSearchProfile>& profiles = {});
  void armMachiningCapture(const ProbeAttempt& attempt);
  void permitMotion(const ProbeAttempt& attempt, bool paused);
  // Acknowledge the closing execution even if silence already flushed its last requests.
  void flushCapture(const QString& jobId, const QUuid& executionId);

signals:
  // Once per search: the joint angles of the first packet with Touch 1 of touch number touch.
  void touchDetected(const QString& diagnosticId, const QUuid& attempt, const ProbeTouchDetection& detection);
  void scanSearchFailed(const QString& diagnosticId, const QUuid& attempt, const QString& reason);
  // Stored requests: after 1 s without a request, on flushCapture, before a new table, on disconnect and stop.
  void captureReady(const RsiCapture& capture);
  // Queued after the outgoing table's final capture, before accepting requests for the next table.
  void tableRetired(const QString& diagnosticId, qint64 endNs);
  void tableInstalled(const ProbeAttempt& table, bool accepted);

protected:
  void startDevice() override;
  void stopDevice() override;

private:
  enum class RunState { Idle, Streaming, Finished, Stopping };

  void onReadyRead();
  void onDispatcherAboutToBlock();
  void onDispatcherAwake();
  bool acceptsSender(const QNetworkDatagram& datagram) const;
  // State-machine step for the newest accepted request.
  Reply advance(const Request& request);
  Reply searchReply();
  void setMachiningRunPhase(MachiningRunPhase phase, qint64 deadlineNs = -1);
  Reply chamferReply(const Request& request);
  void failChamfer(const QString& reason);
  MachiningRunPhase m_chamferPhase = MachiningRunPhase::Approach;
  qint64 m_phaseDeadlineNs = -1;
  qint64 m_lastRequestNs = -1;
  std::optional<quint64> m_clearResultIpoc;
  void revoke();
  bool reportsTouch(const Request& request) const; // A detection not yet reported for its touch.
  qsizetype activeStreamSize() const; // 0 when the active index has no stream.
  void resetRun();
  void setState(RunState state);
  void publishState();
  // Copies an accepted request into the reserved capture memory while a table is installed;
  // returns its record index, or -1 when it was not stored.
  qsizetype storeRequest(const QByteArray& xml, qint64 receivedNs);
  void emitCapture(const QUuid& executionId = {});
  void onCaptureTimer();

  QUdpSocket* m_sock = nullptr;
  std::optional<SocketEndpoints> m_endpoints; // Without a peer port; never cleared after the first valid set.
  quint16 m_pp = 0; // Learned from the first accepted controller packet.

  QVector<QVector<V6d>> m_streams;
  QVector<ProbeSearchProfile> m_profiles;
  ProbeAttempt m_attempt;
  SearchCursor m_cursor;
  std::optional<quint64> m_previousReplyIpoc;
  std::optional<quint64> m_highestSearchIpoc; // Includes Start-low and paused requests in the numbered attempt.
  qsizetype m_activeStream = 0; // TouchIndex of the current run.
  qsizetype m_index = 0;
  // TouchIndex reported in the current search; 0 after a Start = 0 packet or a new table.
  qsizetype m_reportedTouch = 0;
  enum class ScanAccess { LegacyTest, Prepared, Running, Paused, Revoked };
  ScanAccess m_scanAccess = ScanAccess::LegacyTest;
  bool m_scanStartHigh = false;
  qsizetype m_scanSearch = 0; // Last admitted rising Start, retained across Start-low packets.
  RunState m_state = RunState::Idle;
  // Capture timing, recordClockNs(); -1 until first recorded.
  qint64 m_sleepNs = -1; // ControlIO event loop last went to sleep.
  qint64 m_wakeNs = -1; // ControlIO event loop last woke up.
  qint64 m_handlerDoneNs = -1; // Previous replying onReadyRead finished.
  QTimer* m_captureTimer = nullptr; // Silence check while requests are stored.
  // Requests of the installed table since the last emission; its diagnosticId identifies the table.
  RsiCapture m_capture;
};
