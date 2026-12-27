#pragma once

#include "viewport/occcontroller.h"
#include "occt/occscene.h"
#include <QHash>

namespace RoboCrap3D {

class OccSceneAdapter final
{
public:
  // Borrows the controller's finished model loads, as the viewport borrows its document.
  OccSceneAdapter(OccScene& scene, const QHash<QString, std::shared_ptr<const CadLoadResult>>& models)
    : m_scene(scene), m_models(models) {}

  ViewportOperationResult insertObject(const DrawingObject& object);
  // Not accepted for an object that was never installed; the error lists failed part removals.
  ViewportOperationResult removeObject(quint32 id);
  ViewportOperationResult setObjectVisible(quint32 id, bool visible);
  ViewportOperationResult setObjectDiagnostics(quint32 id, const DrawingDiagnostics& diagnostics);
  ViewportOperationResult setDraftAxis(const std::optional<DrawingAxis>& axis, const DrawingDiagnostics* faceGrid = nullptr,
                                       const M4d& markerPlacement = M4d::Identity());
  bool hasFaceOverlay() const { return !m_faceAxisParts.empty(); }
  // Surface parts of the visible listed objects, without duplicates.
  std::vector<OccScene::PartId> selectedParts(const QList<quint32>& ids) const;
  quint32 objectIdFor(const Handle(AIS_InteractiveObject)& picked) const;

private:
  struct Presentation {
    std::vector<OccScene::PartId> surfaces;
    std::vector<OccScene::PartId> decorations; // Decorative object parts; diagnostic updates keep them.
    std::vector<OccScene::PartId> diagnostics; // Markers and normal lines only.
    bool visible = true;
    std::vector<OccScene::PartId> parts() const;
  };
  std::pair<Presentation, QString> createPresentation(const DrawingObject& object,
                                                      const std::optional<M4d>& gridPlacement = std::nullopt);
  QString removeParts(const std::vector<OccScene::PartId>& ids);

  OccScene& m_scene;
  const QHash<QString, std::shared_ptr<const CadLoadResult>>& m_models;
  QHash<quint32, Presentation> m_parts;
  std::vector<OccScene::PartId> m_axisParts;
  std::vector<OccScene::PartId> m_faceAxisParts;
  // Parts whose OCCT removal failed; retried by every later removeParts call.
  std::vector<OccScene::PartId> m_unremovedParts;
};

} // namespace RoboCrap3D
