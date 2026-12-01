#pragma once

#include "geometry/mathtypes.h"

#include <QtGlobal>
#include <optional>

constexpr double RsiCyclePeriod = 0.004; // seconds
constexpr int RsiSettleCycles = 50;
constexpr double SearchAcceleration = 20.0; // mm/s²

inline V6d wireValues(const V6d& values)
{
  return ((values * 1e6).array().round() / 1e6).matrix();
}

// Scalar timing of a straight or circular path; length in mm, peak in mm/s, times in s.
struct DistanceProfile
{
  double length = 0.0;
  double peak = 0.0;
  double ramp = 0.0;
  double cruise = 0.0;

  double duration() const { return 2.0 * ramp + cruise; }
  double progress(double seconds) const;
};

enum class SearchPhase { Unknown, InitialRamp, Cruise, ResumedRamp, Braking, Transitional, Held, Settling };
const char* searchPhaseName(SearchPhase phase);

struct SearchSample
{
  double distance = 0.0; // Commanded progress from the original start, mm.
  V6d offset = V6d::Zero(); // Rounded cumulative WORLD XYZ, zero ABC.
  V6d increment = V6d::Zero();
  SearchPhase phase = SearchPhase::Unknown;
};

struct SearchTiming : DistanceProfile
{
  double origin = 0.0; // Last successfully commanded distance at this start, mm.
  int cycles = 0; // Moving ticks including a possible partial terminal interval.
  double cruiseTime(double distance) const { return distance / peak + 0.5 * ramp; }
  SearchPhase phase(int cycle) const;
};

struct ProbeSearchProfile
{
  V3d inward = V3d::Zero();
  double distance = 0.0;
  double feed = 0.0;
  SearchTiming timing;

  std::optional<SearchTiming> fromRest(double origin) const;
  V6d offset(double progress) const;
  // The suffix uses original coordinates even after repeated interruptions.
  SearchSample sample(const SearchTiming& suffix, int cycle, const SearchSample& previous) const;
  bool bounded(const SearchSample& previous, const SearchSample& next) const;
};

struct ProbeTouchDetection
{
  int touch = 0;
  V6d joints = V6d::Zero(); // AIPos in degrees.
  quint64 ipoc = 0;
  SearchPhase phase = SearchPhase::Unknown;
  double progress = 0.0; // Last successful write for this touch, mm.
};
