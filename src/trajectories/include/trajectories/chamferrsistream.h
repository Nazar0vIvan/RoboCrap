#pragma once

#include "trajectories/chamfermotion.h"

#include <QByteArray>
#include <QVector>
#include <optional>

// Relative RSI corrections for the central phases (lead-in, machining, lead-out).
// XYZ in mm and Z-Y-X Euler ABC in degrees, with POSCORR1 RefCorrSys = World.
// Compose each offset rotation before the preceding TCP rotation; add XYZ separately.
struct ChamferRsiStream
{
  V6d initialCoordinates = V6d::Zero(); // Six-decimal LeadStart XYZABC, principal Euler branch.
  V6d finalCoordinates = V6d::Zero(); // Six-decimal composed LeadEnd XYZABC, principal branch.
  std::optional<V6d> boundaryCoordinates(ChamferBoundary boundary, const M4d& savedTcp) const;
  V6d toolCoordinates = V6d::Zero(); // Six-decimal flange-to-TCP XYZABC for KRL $TOOL.
  // One increment per controller cycle after Start = 1, then settle zeros.
  QVector<V6d> increments;
  QString diagnosticId; // Pairs the stream table with this job; job_id in the session records.
  // plan.csv of the sessions that run this stream (docs/code context/RECORDS_FORMAT.md), one row per cycle.
  QByteArray plan;
  int motionCycles = 0; // Increments that carry motion, excluding settle zeros.
  double duration = 0.0; // Central movement seconds, not computation time.
  double maximumTranslationOffset = 0.0; // Largest |X|, |Y| or |Z| displacement from LeadStart, mm.
  double maximumRotationOffset = 0.0; // Largest shortest rotation from LeadStart, [0, 180] deg.
};

struct ChamferRsiStreamResult
{
  std::optional<ChamferRsiStream> stream;
  QString error;
};

// Copied-input worker operation on the 4 ms controller clock; never retimes and writes no file.
ChamferRsiStreamResult sampleChamferRsiStream(const ChamferMotion& motion);
