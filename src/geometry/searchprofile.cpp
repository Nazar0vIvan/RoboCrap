#include "geometry/searchprofile.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr double ChangeLimit = SearchAcceleration * RsiCyclePeriod * RsiCyclePeriod;
constexpr double RoundError = 1.732050807568878e-6; // sqrt(3) coordinate quanta, mm
constexpr double RampStep = ChangeLimit - 2.0 * RoundError;
constexpr double ArithmeticError = 1e-13; // mm, subtraction of fixed-decimal offsets
}

double DistanceProfile::progress(double seconds) const
{
  if (seconds <= 0.0) return 0.0;
  if (seconds >= duration()) return 1.0;
  const double rampDistance = 0.5 * peak * ramp;
  if (seconds < ramp) {
    const double fraction = seconds / ramp;
    return rampDistance * fraction * fraction / length;
  }
  if (seconds < ramp + cruise) return (rampDistance + peak * (seconds - ramp)) / length;
  const double remaining = (duration() - seconds) / ramp;
  return std::clamp(1.0 - rampDistance * remaining * remaining / length, 0.0, 1.0);
}

const char* searchPhaseName(SearchPhase phase)
{
  static constexpr const char* names[]{"unknown", "initial_acceleration", "cruise", "resumed_acceleration",
                                       "braking", "transitional", "held", "settling"};
  return names[static_cast<int>(phase)];
}

V6d ProbeSearchProfile::offset(double progress) const
{
  V6d value = V6d::Zero();
  value.head<3>() = progress * inward;
  return wireValues(value);
}

std::optional<SearchTiming> ProbeSearchProfile::fromRest(double origin) const
{
  const double remaining = distance - origin;
  const double step = feed * RsiCyclePeriod;
  if (!(remaining > 0.0 && std::isfinite(remaining) && step > 0.0 && std::isfinite(step)))
    return {};
  SearchTiming law{{remaining, feed, 0.0, remaining / feed}, origin};
  constexpr int maximum = std::numeric_limits<int>::max() - RsiSettleCycles;
  if (!(law.cruise / RsiCyclePeriod <= maximum)) return {};
  // Cruise-to-cruise differences are at most two rounding errors. Only the ends
  // (including the change into a partial last tick) can disqualify a direct start.
  const double lastStart = std::max(0.0, (std::ceil(remaining / step) - 1.0) * step);
  const V6d last = offset(distance) - offset(origin + lastStart);
  const V6d before = offset(origin + lastStart) - offset(origin + std::max(0.0, lastStart - step));
  const bool direct = step <= ChangeLimit + RoundError
      && (offset(origin + std::min(step, remaining)) - offset(origin)).norm() <= ChangeLimit + ArithmeticError
      && last.norm() <= ChangeLimit + ArithmeticError && (last - before).norm() <= ChangeLimit + ArithmeticError;
  if (!direct) {
    law.ramp = std::ceil(step / RampStep) * RsiCyclePeriod;
    if (feed * law.ramp >= remaining) {
      const double cycles = std::ceil(std::max(std::sqrt(remaining / RampStep), remaining / step));
      law.ramp = cycles * RsiCyclePeriod;
      law.peak = remaining / law.ramp;
      law.cruise = 0.0;
    } else {
      law.cruise = (remaining - feed * law.ramp) / feed;
    }
  }
  const double duration = law.duration();
  double cycles = std::ceil(duration / RsiCyclePeriod);
  if ((cycles - 1.0) * RsiCyclePeriod >= duration) --cycles;
  if (cycles * RsiCyclePeriod < duration) ++cycles;
  if (!(cycles >= 1 && cycles <= maximum)) return {};
  law.cycles = static_cast<int>(cycles);
  return law;
}

SearchSample ProbeSearchProfile::sample(const SearchTiming& suffix, int cycle, const SearchSample& previous) const
{
  const double end = cycle * RsiCyclePeriod;
  SearchSample next;
  next.distance = cycle == suffix.cycles ? distance : std::min(distance, suffix.origin + suffix.length * suffix.progress(end));
  next.offset = offset(next.distance);
  next.increment = wireValues(next.offset - previous.offset);
  next.phase = suffix.phase(cycle);
  return next;
}

SearchPhase SearchTiming::phase(int cycle) const
{
  const double start = (cycle - 1) * RsiCyclePeriod;
  const double end = cycle * RsiCyclePeriod;
  const double brake = ramp + cruise;
  if (end <= ramp) return origin == 0.0 ? SearchPhase::InitialRamp : SearchPhase::ResumedRamp;
  if (cruise > 0.0 && start >= ramp && end <= brake) return SearchPhase::Cruise;
  if (ramp > 0.0 && start >= brake && end <= duration()) return SearchPhase::Braking;
  return SearchPhase::Transitional;
}

bool ProbeSearchProfile::bounded(const SearchSample& previous, const SearchSample& next) const
{
  const V3d step = next.increment.head<3>();
  const double travel = next.distance - previous.distance;
  return travel >= 0.0 && next.increment.tail<3>().isZero(0.0)
      && (next.offset - previous.offset - next.increment).norm() <= ArithmeticError
      && step.dot(inward) >= -ArithmeticError
      && (step - inward * travel).norm() <= RoundError + ArithmeticError
      && step.norm() <= feed * RsiCyclePeriod + RoundError + ArithmeticError
      && (next.increment - previous.increment).norm() <= ChangeLimit + ArithmeticError;
}
