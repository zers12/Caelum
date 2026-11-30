#pragma once

#include <cstdint>

namespace caelum::ui {

enum class TutorialStep : uint8_t {
    Step1_GenerateBase = 0,
    Step2_PaintWeatherMap,
    Step3_VerticalProfile,
    Step4_LightingAndSun,
    Step5_ExportVolume,
    Completed
};

enum class TutorialTarget : uint8_t {
    GenerativePresets = 0,
    CloudWeatherMap,
    VerticalProfile,
    CloudLighting,
    AtmosphereSun,
    PostProcess,
    DiagnosticsExport
};

class TutorialController {
public:
    TutorialController() = default;

    bool IsActive() const { return m_visible && m_step != TutorialStep::Completed; }
    bool IsVisible() const { return m_visible; }
    void Close() { m_visible = false; }
    void Restart();

    TutorialStep GetStep() const { return m_step; }
    bool CanAdvanceStep() const { return m_stepSatisfied; }
    void AdvanceStep();

    bool IsTargetHighlighted(TutorialTarget target) const;
    bool ShouldDisableTarget(TutorialTarget target) const;
    void NotifyTargetInteracted(TutorialTarget target);

    const char* GetStepTitle() const;
    const char* GetStepInstruction() const;

    int PushHighlightStyleIfNeeded(TutorialTarget target, float timeSeconds) const;
    static void PopHighlightStyle(int pushedColors);

private:
    TutorialStep m_step = TutorialStep::Step1_GenerateBase;
    bool m_visible = true;
    bool m_stepSatisfied = false;
};

} // namespace caelum::ui
