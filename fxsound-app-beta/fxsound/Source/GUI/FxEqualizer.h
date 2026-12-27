#pragma once

#include <JuceHeader.h>
#include <vector>

class FxEqualizer : public Component, Slider::Listener, Timer
{
public:
    static FxEqualizer& getInstance()
    {
        static FxEqualizer equalizer;
        return equalizer;
    }

    FxEqualizer();
    ~FxEqualizer() override = default;

    void reinit(int num_bands);

    void sliderValueChanged(Slider*) override;
    void sliderDragStarted(Slider* slider) override;
    void sliderDragEnded(Slider* slider) override;

    void timerCallback() override;

    void update();
    void showValues(bool show);

private:
    class FxEqSlider : public Slider
    {
    public:
        FxEqSlider(int band, float max_gain);
        ~FxEqSlider() override = default;

        void enablementChanged() override;
        void setGainValue(float value);
        void showValue(bool show);

    private:
        static constexpr int LABEL_HEIGHT = 11;

        void resized() override;
        void valueChanged() override;
        bool keyPressed(const KeyPress& key) override;
        void mouseDown(const juce::MouseEvent& event) override;

        Label gain_label_;
        int band_;
    };

    class FxBandCenterFreqSlider : public Slider
    {
    public:
        FxBandCenterFreqSlider(int band, Label& freq_label);
        ~FxBandCenterFreqSlider() override = default;

        void setFrequency(float value);
        void enablementChanged() override;
        void resetToDefaultFrequency();

    private:
        void valueChanged() override;
        bool keyPressed(const KeyPress& key) override;
        void mouseDown(const juce::MouseEvent& event) override;

        Label& freq_label_;
        int band_;
    };

    static constexpr int WIDTH = 776;
    static constexpr int HEIGHT = 257;
    static constexpr int SLIDER_HEIGHT = 180;
    static constexpr int LABEL_HEIGHT = 11;
    static constexpr int SMALL_FONT = 10;
    static constexpr int ROTARY_SLIDER_HEIGHT = 36;
    static constexpr int X_MARGIN = 16;
    static constexpr int Y_MARGIN = 8;
    static constexpr float MAX_GAIN = 12.0f;

    void resized() override;
    void paint(Graphics& g) override;
    void updateTooltips(int num_bands);
    void updateLedSpectrum();

    std::vector<std::unique_ptr<Label>> labels_;
    std::vector<std::unique_ptr<FxEqSlider>> band_boosts_;
    std::vector<std::unique_ptr<FxBandCenterFreqSlider>> center_frequencies_;
    std::vector<float> band_gain_values_;

    // 4K crisp dancing LED bars behind every EQ slider
    Array<float> led_raw_;
    std::vector<float> led_levels_;
    std::vector<float> led_peaks_;
    std::vector<int> led_hold_;
    double last_led_time_ = 0.0;
#if JUCE_MAJOR_VERSION >= 8
    std::unique_ptr<juce::VBlankAttachment> led_vblank_;
#endif

    bool highlight_mode_ = false;
    bool tooltips_valid_ = false;
    bool tooltips_hidden_ = false;
    int tooltips_num_bands_ = 0;
    String tooltips_language_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FxEqualizer)
};