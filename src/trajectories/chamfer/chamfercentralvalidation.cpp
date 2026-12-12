#include "chamfercentralvalidation.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

constexpr double PreviewPositionTolerance = 0.01; // mm; Cartesian chord criterion only.
constexpr double MaximumExternalPreviewSpacingMm = 4.0;

struct PreviewSchedule
{
  QVector<ChamferCentralPreviewSpan> spans;
  qsizetype points = 1; // Shared starts/ends are stored only once.
  QString error;
};

PreviewSchedule makePreviewSchedule(const ChamferCentralMotion& motion)
{
  const auto curvature = motion.path().phaseCurvatureBounds();
  if (!curvature) return {{}, 0, QStringLiteral("Cannot bound TCP curvature: degenerate projection, ill-conditioned lead dimensions or numerical range exceeded.")};
  PreviewSchedule schedule;
  for (int index = 0; index < 3; ++index) {
    const auto phase = ChamferPhases[index];
    const auto profile = motion.profile(phase);
    if (!profile) {
      schedule.error = QStringLiteral("Missing preview phase profile.");
      return schedule;
    }
    const double start = motion.phaseTimes()[index];
    const double end = motion.phaseTimes()[index + 1];
    QVector<double> stops{start};
    if (const auto change = profile->switchSeconds(phase)) stops.append(start + *change);
    stops.append(end);
    const double normalAcceleration = profile->speed * (profile->speed
        * (*curvature)[index]);
    for (qsizetype part = 1; part < stops.size(); ++part) {
      const bool ramp = index == 0 ? part == 1 : index == 2 && part == stops.size() - 1;
      const double bound = std::hypot(ramp ? profile->acceleration : 0.0, normalAcceleration);
      const double duration = stops[part] - stops[part - 1];
      double count = std::max(1.0, std::ceil(duration
          * std::sqrt(bound / (8.0 * PreviewPositionTolerance))));
      if (motion.path().parameters().external) {
        count = std::max(count, std::ceil(profile->speed * duration / MaximumExternalPreviewSpacingMm));
        // Bound total tangent rotation, including turns of opposite sign within the same cut.
        if (phase == ChamferPhase::Machining)
          count = std::max(count, std::ceil(profile->speed * duration * (*curvature)[index] / (0.5 * GeomConst::Pi)));
      }
      if (!std::isfinite(bound) || !std::isfinite(duration) || duration <= 0.0
          || !std::isfinite(count) || count > MaximumScheduledPoints - schedule.points) {
        schedule.error = QStringLiteral("Preview geometric schedule exceeds numerical range or %1 points.")
            .arg(MaximumScheduledPoints);
        return schedule;
      }
      const int intervals = static_cast<int>(count);
      if (!(duration / intervals > TimeResolution)) {
        schedule.error = QStringLiteral("Preview geometric interval is below time resolution.");
        return schedule;
      }
      schedule.spans.append({stops[part - 1], stops[part], intervals, phase});
      schedule.points += intervals;
    }
  }
  return schedule;
}

} // namespace

ChamferCentralPreparation::ChamferCentralPreparation(const ChamferPath& path,
                                                     const ChamferTimingParameters& timing)
  : m_path(path), m_timing(timing) {}

QString ChamferCentralPreparation::prepare()
{
  if (m_attempted) return m_error;
  m_attempted = true;
  auto motion = ChamferCentralMotion::create(m_path, m_timing);
  m_error = motion.error;
  if (motion.motion) {
    m_motion = std::move(motion.motion);
    auto schedule = makePreviewSchedule(*m_motion);
    m_error = schedule.error;
    if (m_error.isEmpty()) {
      m_spans = std::move(schedule.spans);
      m_plannedSamples = schedule.points;
    }
  }
  return m_error;
}

std::optional<ChamferCentralPose> ChamferCentralPreparation::evaluateTarget(qsizetype index,
                                                                         double seconds) const
{
  if (index >= 0 && index < m_targets.size()) return m_targets[index];
  if (!m_motion || index != m_targets.size() || index >= m_plannedSamples)
    return std::nullopt;
  const auto target = m_motion->evaluate(seconds);
  m_targets.append(target); // A failed target remains at this exact scheduled index.
  return target;
}

PathSchedule CentralPath::schedule() const
{
  PathSchedule result;
  const auto& spans = m_preparation.spans();
  result.times.reserve(m_preparation.plannedSamples() - 1);
  for (qsizetype index = 0; index < spans.size(); ++index) {
    const auto& span = spans[index];
    for (int point = 1; point <= span.intervals; ++point)
      result.times.append(point == span.intervals ? span.end
          : span.start + (span.end - span.start) * (double(point) / span.intervals));
    if (index + 1 == spans.size() || spans[index + 1].phase != span.phase)
      result.phases.append(std::pair<qsizetype, QString>{result.times.size(), chamferPhaseLabel(span.phase)});
  }
  return result;
}

std::optional<PathTarget> CentralPath::target(qsizetype index, double seconds) const
{
  const auto pose = m_preparation.evaluateTarget(index, seconds);
  if (!pose) return std::nullopt;
  // The shared point at a phase end belongs to the ending phase.
  const auto& times = m_preparation.motion().phaseTimes();
  const bool phaseEnd = seconds == times[1] || seconds == times[2] || seconds == times[3];
  return PathTarget{pose->tcp, phaseEnd ? 1.0 : pose->progress};
}
