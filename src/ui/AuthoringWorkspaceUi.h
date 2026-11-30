#pragma once

#include "ui/AuthoringUiContext.h"
#include "ui/panels/AtmosphereSunPanel.h"
#include "ui/panels/CloudLightingPanel.h"
#include "ui/panels/CloudWeatherMapPanel.h"
#include "ui/panels/DiagnosticsLogsPanel.h"
#include "ui/panels/GenerativePresetsPanel.h"
#include "ui/panels/PostProcessPanel.h"
#include "ui/panels/VerticalProfilePanel.h"
#include "ui/panels/ViewportPanel.h"

namespace caelum::ui {

class AuthoringWorkspaceUi {
public:
    void BuildUi(AuthoringUiContext& ctx, float timeSeconds);

private:
    void DrawMainMenuBar(AuthoringUiContext& ctx);

    GenerativePresetsPanel m_generativePanel;
    CloudWeatherMapPanel m_weatherMapPanel;
    VerticalProfilePanel m_verticalProfilePanel;
    ViewportPanel m_viewportPanel;
    CloudLightingPanel m_cloudLightingPanel;
    AtmosphereSunPanel m_atmosphereSunPanel;
    PostProcessPanel m_postProcessPanel;
    DiagnosticsLogsPanel m_diagnosticsPanel;

    bool m_dockInitialized = false;
};

} // namespace caelum::ui
