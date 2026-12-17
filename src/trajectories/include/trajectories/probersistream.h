#pragma once

#include "trajectories/probetouchmotion.h"

#include <QByteArray>
#include <QVector>
#include <optional>

// Calibration and Scan share this step format. TouchIndex selects the Search profile.
struct ProbeRsiStep
{
  ProbeRsiStepKind kind = ProbeRsiStepKind::Ptp;
  int touch = 0; // Global touch number of a Search, 0 otherwise.
  V6d target = V6d::Zero(); // Six-decimal XYZ mm, principal ABC deg; PTP, LIN and CIRC only.
  V6d auxiliary = V6d::Zero(); // CIRC only, with the target's orientation and S/T.
  int status = 0;
  int turn = 0;
};

struct ProbeRsiJob
{
  QString jobId; // Pairs the Search profiles with this job and its session records.
  V6d toolCoordinates = V6d::Zero(); // Six-decimal flange-to-TCP XYZABC for KRL $TOOL.
  QVector<ProbeRsiStep> steps;
  QVector<ProbeSearchProfile> profiles; // Entry t - 1 describes numbered SEARCH t.
  int touchCount = 0;
  // plan.csv of the sessions that run this job (docs/code_context/RECORDS_FORMAT.md), one row per touch.
  QByteArray plan;
  QVector<SampledProbeSearch> scanSearches; // Entry t - 1 identifies SEARCH t from this sampling.
};

struct ProbeRsiJobResult
{
  std::optional<ProbeRsiJob> job;
  QString error;
};

// Copied-input worker operation; writes no file.
ProbeRsiJobResult sampleProbeCalibrationRsi(const ProbeTouchMotion& motion);
ProbeRsiJobResult sampleProbeScanRsi(const ProbeTouchMotion& motion);
