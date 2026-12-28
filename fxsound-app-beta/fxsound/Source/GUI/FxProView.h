#pragma once

#include <JuceHeader.h>
#include <functional>
#include <cmath>
#include "FxView.h"
#include "FxAudioControls.h"
#include "FxEqualizer.h"
#include "FxVisualizer.h"

class YmRadarDial : public juce::Component
{
public:
    std::function<void(float)> onAngleDragged;
    float angleDeg = 0.0f;
    bool enabled3d = false;
    bool autoOrbit = true;

    YmRadarDial();
    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;

private:
    void updateAngleFromPoint(juce::Point<float> p);
};

class YmStudioPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int TOTAL_HEIGHT = 160;
    std::function<void()> onPresetApplied;

    YmStudioPanel();
    ~YmStudioPanel() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void syncFromIni();

private:
    bool swapLr_ = false;
    float balance_ = 0.0f;
    bool spatialEnabled_ = false;
    bool autoOrbit_ = true;
    float orbitSpeed_ = 0.14f;
    float manualAngle_ = 0.0f;
    float roomWidth_ = 1.25f;
    double animPhaseRad_ = 0.0;
    int activePreset_ = -1;

    juce::OwnedArray<juce::TextButton> presetBtns_;

    juce::Label lrTitle_;
    juce::TextButton swapBtn_;
    juce::Label balLabel_;
    juce::Label balValue_;
    juce::Slider balSlider_;
    juce::TextButton testLeftBtn_;
    juce::TextButton testCenterBtn_;
    juce::TextButton testRightBtn_;

    juce::Label spTitle_;
    juce::Label spAngleInfo_;
    juce::TextButton spToggleBtn_;
    YmRadarDial radar_;
    juce::TextButton autoOrbitBtn_;
    juce::TextButton fixedAngleBtn_;
    juce::Label spParamLabel_;
    juce::Label spParamValue_;
    juce::Slider spParamSlider_;
    juce::Label roomLabel_;
    juce::Label roomValue_;
    juce::Slider roomSlider_;

    static juce::File getIniFile();
    void loadIni();
    void writeIni();
    void syncUi();
    void updateTimerState();
    void applyPreset(int idx);
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(YmStudioPanel)
};

class FxProView : public FxView
{
public:
    FxProView();
    ~FxProView() = default;

    void startVisualizer();
    void pauseVisualizer();
    void update();
    void setLookAndFeel();

private:
    static constexpr int WIDTH = 1040;
    static constexpr int YM_PANEL_H = YmStudioPanel::TOTAL_HEIGHT;
    static constexpr int HEIGHT = 16 + 114 + 14 + YM_PANEL_H + 18;
    static constexpr int PRESET_LIST_X = 40;
    static constexpr int OUTPUT_LIST_X = 530;
    static constexpr int LIST_Y = 32;
    static constexpr int AUDIO_X = 40;
    static constexpr int AUDIO_Y = 88;
    static constexpr int LIST_WIDTH = 470;
    static constexpr int LIST_HEIGHT = 40;

    void resized() override;
    void paint(Graphics& g) override;
    void comboBoxChanged(ComboBox* combobox) override;
    void modelChanged(FxModel::Event model_event) override;
    void mouseEnter(const MouseEvent& mouse_event) override;
    void mouseExit(const MouseEvent& mouse_event) override;

    FxAudioControls audio_controls_;
    FxEqualizer equalizer_;
    TooltipWindow tool_tip_;
    FxVisualizer visualizer_;
    YmStudioPanel ym_panel_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FxProView)
};