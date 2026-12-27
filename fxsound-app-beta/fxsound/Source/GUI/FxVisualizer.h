#pragma once

#include <JuceHeader.h>
#include <array>

#if JUCE_MAJOR_VERSION >= 8
class FxVisualizer : public Component
#else
class FxVisualizer : public AnimatedAppComponent
#endif
{
public:
    FxVisualizer();

    void start();
    void pause();
    void reset();
#if JUCE_MAJOR_VERSION >= 8
    void update();
#else
    void update() override;
#endif
    void calcGradient();

private:
    static constexpr int WIDTH = 960;
    static constexpr int HEIGHT = 120;
    static constexpr int NUM_BARS = 40;
    static constexpr int NUM_SPARKS = 36;

    void paint(Graphics& g) override;
    void enablementChanged() override;
    void lookAndFeelChanged() override;

    Array<float> band_values_;
    std::array<float, NUM_BARS> levels_{};
    std::array<float, NUM_BARS> peaks_{};
    std::array<int, NUM_BARS> hold_{};
    double phase_ = 0.0;
    double last_frame_time_ = 0.0;
    ColourGradient gradient_;

#if JUCE_MAJOR_VERSION >= 8
    std::unique_ptr<juce::VBlankAttachment> vblank_listener_;
#endif
};