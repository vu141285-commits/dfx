#include "FxEqualizer.h"
#include "FxController.h"
#include "FxTheme.h"
#include <cmath>

namespace ym_eq_led
{
    static juce::Colour colTop(int i)
    {
        switch (i % 3)
        {
            case 0:  return juce::Colour(0xffff3b4e); // Laser Red
            case 1:  return juce::Colour(0xff00ff80); // Neon Emerald
            default: return juce::Colour(0xff29a3ff); // Electric Blue
        }
    }

    static juce::Colour colBot(int i)
    {
        switch (i % 3)
        {
            case 0:  return juce::Colour(0xffb80d22);
            case 1:  return juce::Colour(0xff00a64f);
            default: return juce::Colour(0xff0052cc);
        }
    }

    static juce::Colour colPeak(int i)
    {
        switch (i % 3)
        {
            case 0:  return juce::Colour(0xffffdce0);
            case 1:  return juce::Colour(0xffdcffec);
            default: return juce::Colour(0xffdcf0ff);
        }
    }
}

FxEqualizer::FxEqualizer()
{
    auto& controller = FxController::getInstance();
    int num_bands = controller.getNumEqBands();
    labels_.resize(num_bands);
    band_boosts_.resize(num_bands);
    center_frequencies_.resize(num_bands);
    band_gain_values_.resize(num_bands, 0.0f);

    led_raw_.resize(FxController::NUM_SPECTRUM_BANDS);
    led_levels_.assign(num_bands, 0.0f);
    led_peaks_.assign(num_bands, 0.0f);
    led_hold_.assign(num_bands, 0);

    float min_freq, max_freq;
    for (int i = 0; i < num_bands; i++)
    {
        labels_[i].reset(new Label());
        band_boosts_[i].reset(new FxEqSlider(i, MAX_GAIN));
        center_frequencies_[i].reset(new FxBandCenterFreqSlider(i, *labels_[i]));

        labels_[i]->setJustificationType(Justification::centredTop);
        labels_[i]->setBorderSize(BorderSize<int>(0));
        addAndMakeVisible(labels_[i].get());

        band_boosts_[i]->setSliderStyle(Slider::LinearVertical);
        band_boosts_[i]->setRange(-MAX_GAIN, MAX_GAIN, 1.0);
        band_boosts_[i]->setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
        band_boosts_[i]->addListener(this);
        addAndMakeVisible(band_boosts_[i].get());

        center_frequencies_[i]->setRotaryParameters(3.66519f, 8.90118f, true);
        controller.getEqBandFrequencyRange(i, &min_freq, &max_freq);
        center_frequencies_[i]->setRange(min_freq, max_freq, 1.0);
        center_frequencies_[i]->setFrequency(controller.getEqBandFrequency(i));
        addAndMakeVisible(center_frequencies_[i].get());
    }

    highlight_mode_ = false;
    setSize(WIDTH, HEIGHT);

#if JUCE_MAJOR_VERSION >= 8
    led_vblank_ = std::make_unique<juce::VBlankAttachment>(
        this,
        [this](double timestamp)
        {
            if (!isShowing())
                return;
            constexpr double fps_interval = 1.0 / 60.0;
            if (timestamp - last_led_time_ >= fps_interval)
            {
                last_led_time_ = timestamp;
                updateLedSpectrum();
                repaint();
            }
        });
#endif
}

void FxEqualizer::reinit(int num_bands)
{
    auto& controller = FxController::getInstance();
    removeAllChildren();
    tooltips_valid_ = false;

    labels_.clear();
    band_boosts_.clear();
    center_frequencies_.clear();
    band_gain_values_.clear();

    labels_.resize(num_bands);
    band_boosts_.resize(num_bands);
    center_frequencies_.resize(num_bands);
    band_gain_values_.resize(num_bands, 0.0f);

    led_levels_.assign(num_bands, 0.0f);
    led_peaks_.assign(num_bands, 0.0f);
    led_hold_.assign(num_bands, 0);

    float min_freq, max_freq;
    for (int i = 0; i < num_bands; i++)
    {
        labels_[i].reset(new Label());
        band_boosts_[i].reset(new FxEqSlider(i, MAX_GAIN));
        center_frequencies_[i].reset(new FxBandCenterFreqSlider(i, *labels_[i]));

        labels_[i]->setJustificationType(Justification::centredTop);
        labels_[i]->setBorderSize(BorderSize<int>(0));
        addAndMakeVisible(labels_[i].get());

        band_boosts_[i]->setSliderStyle(Slider::LinearVertical);
        band_boosts_[i]->setRange(-MAX_GAIN, MAX_GAIN, 1.0);
        band_boosts_[i]->setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
        band_boosts_[i]->addListener(this);
        addAndMakeVisible(band_boosts_[i].get());

        center_frequencies_[i]->setRotaryParameters(3.66519f, 8.90118f, true);
        controller.getEqBandFrequencyRange(i, &min_freq, &max_freq);
        center_frequencies_[i]->setRange(min_freq, max_freq, 1.0);
        center_frequencies_[i]->setFrequency(controller.getEqBandFrequency(i));
        addAndMakeVisible(center_frequencies_[i].get());
    }

    resized();
    update();
    showValues(true);
}

void FxEqualizer::updateLedSpectrum()
{
    const int nBands = static_cast<int>(band_boosts_.size());
    if (nBands <= 0) return;

    if (static_cast<int>(led_levels_.size()) != nBands)
    {
        led_levels_.assign(nBands, 0.0f);
        led_peaks_.assign(nBands, 0.0f);
        led_hold_.assign(nBands, 0);
    }

    const bool processing = isEnabled() && FxController::getInstance().isAudioProcessing();
    if (processing)
    {
        FxController::getInstance().getSpectrumBandValues(led_raw_);
    }

    const int nSrc = led_raw_.size();
    for (int i = 0; i < nBands; ++i)
    {
        float target = 0.0f;
        if (processing && nSrc > 0)
        {
            const float norm = (nBands > 1) ? (static_cast<float>(i) / static_cast<float>(nBands - 1)) : 0.0f;
            const float pos = norm * static_cast<float>(juce::jmax(1, nSrc - 1));
            const int i0 = juce::jlimit(0, nSrc - 1, static_cast<int>(pos));
            const int i1 = juce::jlimit(0, nSrc - 1, i0 + 1);
            const float frac = pos - static_cast<float>(i0);

            float v0 = led_raw_[i0];
            float v1 = led_raw_[i1];
            if (v0 < 0.0f || v0 > 1.0f) v0 = 0.0f;
            if (v1 < 0.0f || v1 > 1.0f) v1 = 0.0f;

            float raw = v0 * (1.0f - frac) + v1 * frac;
            float lift = 1.05f + 0.72f * norm;
            target = juce::jlimit(0.0f, 1.0f, std::pow(raw * lift, 0.76f));
        }

        float cur = led_levels_[i];
        float coeff = (target > cur) ? 0.65f : 0.17f;
        cur += (target - cur) * coeff;
        if (cur < 0.004f) cur = 0.0f;
        led_levels_[i] = cur;

        if (cur >= led_peaks_[i])
        {
            led_peaks_[i] = cur;
            led_hold_[i] = 18;
        }
        else if (led_hold_[i] > 0)
        {
            led_hold_[i] -= 1;
        }
        else
        {
            led_peaks_[i] = juce::jmax(0.0f, led_peaks_[i] - 0.025f);
        }
    }
}

void FxEqualizer::sliderValueChanged(Slider*) {}

void FxEqualizer::sliderDragStarted(Slider* slider)
{
    if (highlight_mode_) return;

    if (ModifierKeys::getCurrentModifiersRealtime().isAltDown())
    {
        auto& controller = FxController::getInstance();
        highlight_mode_ = true;
        startTimerHz(30);

        for (auto i = 0; i < band_boosts_.size(); i++)
        {
            if (band_boosts_[i].get() != slider)
            {
                band_boosts_[i]->setEnabled(false);
                band_boosts_[i]->showValue(false);
                band_gain_values_[i] = controller.getEqBandBoostCut(i);
            }
        }
    }
}

void FxEqualizer::sliderDragEnded(Slider* slider)
{
    if (highlight_mode_)
    {
        auto& controller = FxController::getInstance();
        highlight_mode_ = false;

        for (auto i = 0; i < band_boosts_.size(); i++)
        {
            if (band_boosts_[i].get() != slider)
            {
                band_boosts_[i]->setEnabled(true);
                band_boosts_[i]->showValue(true);
                controller.setEqBandBoostCut(i, band_gain_values_[i]);
                band_boosts_[i]->setValue(band_gain_values_[i], NotificationType::dontSendNotification);
            }
        }
    }
}

void FxEqualizer::timerCallback()
{
    auto& controller = FxController::getInstance();
    if (highlight_mode_)
    {
        auto done = false;
        for (auto i = 0; i < band_boosts_.size(); i++)
        {
            if (!band_boosts_[i]->isEnabled())
            {
                auto gain = controller.getEqBandBoostCut(i);
                if (gain != -(MAX_GAIN - 2))
                {
                    done = true;
                    if (gain < -(MAX_GAIN - 2))
                    {
                        controller.setEqBandBoostCut(i, gain + 1.0f);
                        band_boosts_[i]->setValue(gain + 1.0f, NotificationType::dontSendNotification);
                    }
                    else
                    {
                        controller.setEqBandBoostCut(i, gain - 1.0f);
                        band_boosts_[i]->setValue(gain - 1.0f, NotificationType::dontSendNotification);
                    }
                }
            }
        }
        if (!done) stopTimer();
    }
    else
    {
        stopTimer();
    }
}

void FxEqualizer::update()
{
    auto& controller = FxController::getInstance();
    for (auto i = 0; i < band_boosts_.size() && i < controller.getNumEqBands(); i++)
    {
        auto value = controller.getEqBandBoostCut(i);
        if (value >= -MAX_GAIN && value <= MAX_GAIN)
            band_boosts_[i]->setGainValue(value);

        auto freq = controller.getEqBandFrequency(i);
        center_frequencies_[i]->setFrequency(freq);
    }
}

void FxEqualizer::showValues(bool show)
{
    for (int i = 0; i < band_boosts_.size(); i++)
        band_boosts_[i]->showValue(show);
}

void FxEqualizer::resized()
{
    auto& controller = FxController::getInstance();
    int num_bands = controller.getNumEqBands();
    if (num_bands != static_cast<int>(labels_.size()))
    {
        repaint();
        return;
    }

    auto bounds = getLocalBounds();
    int x = X_MARGIN;
    int width = (bounds.getWidth() - X_MARGIN * 2) / static_cast<int>(labels_.size());
    int rotary_width = jmin(ROTARY_SLIDER_HEIGHT, width);
    bool show_center_frequencies = (labels_.size() <= 10);

    auto& theme = dynamic_cast<FxTheme&>(getLookAndFeel());
    for (auto i = 0; i < labels_.size(); i++)
    {
        center_frequencies_[i]->setVisible(show_center_frequencies);
        if (show_center_frequencies)
        {
            labels_[i]->setFont(theme.getNormalFont().withHeight(LABEL_HEIGHT));
            band_boosts_[i]->setBounds(x + (width - FxTheme::SLIDER_THUMB_RADIUS * 4) / 2, Y_MARGIN, FxTheme::SLIDER_THUMB_RADIUS * 4, SLIDER_HEIGHT);
            labels_[i]->setBounds(x, band_boosts_[i]->getBottom() + 6, width, LABEL_HEIGHT);
            center_frequencies_[i]->setBounds(x + (width - rotary_width) / 2, labels_[i]->getBottom() + 4, rotary_width, rotary_width);
        }
        else
        {
            float fSize = (labels_.size() >= 20) ? 8.5f : 9.5f;
            labels_[i]->setFont(Font(FontOptions("Segoe UI", fSize, Font::plain)));
            band_boosts_[i]->setBounds(x + (width - FxTheme::SLIDER_THUMB_RADIUS * 4) / 2, Y_MARGIN, FxTheme::SLIDER_THUMB_RADIUS * 4, SLIDER_HEIGHT + ROTARY_SLIDER_HEIGHT);
            labels_[i]->setBounds(x - 1, band_boosts_[i]->getBottom() + 6, width + 2, LABEL_HEIGHT * 2);
        }
        x += width;
    }
}

void FxEqualizer::updateTooltips(int num_bands)
{
    auto& controller = FxController::getInstance();
    auto hidden = controller.isHelpTooltipsHidden();
    auto language = controller.getLanguage();
    if (tooltips_valid_ && tooltips_hidden_ == hidden && tooltips_num_bands_ == num_bands && tooltips_language_ == language)
        return;

    tooltips_valid_ = true;
    tooltips_hidden_ = hidden;
    tooltips_num_bands_ = num_bands;
    tooltips_language_ = language;

    if (hidden)
    {
        for (int i = 0; i < num_bands; i++)
        {
            band_boosts_[i]->setTooltip("");
            center_frequencies_[i]->setTooltip("");
        }
        return;
    }

    StringArray tool_tips = {
        TRANS("Hyper-low Bass - First band for very low frequencies down to 20 Hz."),
        TRANS("Super-low Bass. Increase this for more rumble and \"thump\", decrease if there's too much boominess."),
        TRANS("Center of your Bass sound. Increase this for a fuller low end, decrease if the bass sounds overwhelming."),
        TRANS("The low end of your mid-range. Increase this to make vocals sound rich and warm, decrease it to help control instruments that sound loud and muffled."),
        TRANS("A focal point of the low-mid-range. Increase this to bring out electric guitars and vocal volume, decrease it to reduce any \"boxy\" tones."),
        TRANS("The center mid-range band. Increase this to drastically boost rhythm instruments and snare hits, reduce it to cut out \"nasal\" tones."),
        TRANS("The high-mid-range. Increase this to get more instrumental harmonics, reduce it to improve drums that have too much \"clickiness\" or orchestral instruments that are piercing."),
        TRANS("The lower end of the high-end range. Increase this for more vocal clarity and articulation, reduce it and move the frequency wheel up and down to find and cut out overly loud \"S\" and \"T\" sounds."),
        TRANS("The core high-end range. Increase this to make your audio sound more like it's in an airy, large space, reduce it to help with room noises and unwanted echoing."),
        TRANS("The highest range of average human hearing. Increase this to give your sound more of a crisp tone, with lots of overtones. Reduce it to remove hiss or painfully high sounds.")
    };

    String center_freq_tip = TRANS("This wheel allows you to adjust which frequencies this EQ band is affecting\r\n"
                                   "up or down to target different frequencies/pitches. The EQ slider above\r\n"
                                   "controls the volume of this EQ band. Increase or decrease to boost or cut\r\n"
                                   "a portion of your audio's frequencies, without modifying the rest of your sound.");

    for (int i = 0; i < num_bands; i++)
    {
        if (num_bands == 10) band_boosts_[i]->setTooltip(tool_tips[i]);
        center_frequencies_[i]->setTooltip(center_freq_tip);
    }
}

void FxEqualizer::paint(Graphics& g)
{
    auto& controller = FxController::getInstance();
    int num_bands = controller.getNumEqBands();
    if (num_bands != static_cast<int>(labels_.size()))
        reinit(num_bands);

    auto bounds = getLocalBounds();
    const bool enabled = isEnabled();

    // 1. Razor-sharp OLED dark background
    g.setColour(juce::Colour(0xff06060a));
    g.fillRoundedRectangle(bounds.toFloat(), 8.0f);
    g.setColour(juce::Colour(0xff1e202a));
    g.drawRoundedRectangle(bounds.toFloat().reduced(0.5f), 8.0f, 1.0f);

    // 2. Rainbow Neon Glass Bars + Flowing Luminous Wave behind every draggable EQ slider!
    const int nBands = static_cast<int>(band_boosts_.size());
    if (nBands > 0 && static_cast<int>(led_levels_.size()) == nBands)
    {
        auto rainbowAt = [](float t) -> juce::Colour
        {
            t = juce::jlimit(0.0f, 1.0f, t);
            struct Stop { float p; juce::uint8 r, g, b; };
            static const Stop s[] = {
                { 0.00f, 0x9b, 0x1c, 0xff }, { 0.16f, 0xff, 0x14, 0xa8 },
                { 0.30f, 0xff, 0x22, 0x38 }, { 0.45f, 0xff, 0x8c, 0x00 },
                { 0.58f, 0xff, 0xe8, 0x00 }, { 0.72f, 0x18, 0xff, 0x72 },
                { 0.86f, 0x00, 0xe5, 0xff }, { 1.00f, 0x1e, 0x78, 0xff }
            };
            for (int k = 0; k < 7; ++k)
                if (t >= s[k].p && t <= s[k + 1].p)
                {
                    float f = (t - s[k].p) / (s[k + 1].p - s[k].p);
                    return juce::Colour::fromRGB(
                        static_cast<juce::uint8>(s[k].r + (s[k + 1].r - s[k].r) * f),
                        static_cast<juce::uint8>(s[k].g + (s[k + 1].g - s[k].g) * f),
                        static_cast<juce::uint8>(s[k].b + (s[k + 1].b - s[k].b) * f));
                }
            return juce::Colour(0xff1e78ff);
        };
        auto addStops = [](juce::ColourGradient& grad, float a)
        {
            grad.addColour(0.16, juce::Colour(0xffff14a8).withAlpha(a));
            grad.addColour(0.30, juce::Colour(0xffff2238).withAlpha(a));
            grad.addColour(0.45, juce::Colour(0xffff8c00).withAlpha(a));
            grad.addColour(0.58, juce::Colour(0xffffe800).withAlpha(a));
            grad.addColour(0.72, juce::Colour(0xff18ff72).withAlpha(a));
            grad.addColour(0.86, juce::Colour(0xff00e5ff).withAlpha(a));
        };

        const float leftX = static_cast<float>(band_boosts_.front()->getX() + band_boosts_.front()->getWidth() / 2);
        const float rightX = static_cast<float>(band_boosts_.back()->getX() + band_boosts_.back()->getWidth() / 2);
        const float topY = static_cast<float>(band_boosts_[0]->getY() + 8);
        const float botY = static_cast<float>(band_boosts_[0]->getBottom() - 8);
        const float baseY = topY + (botY - topY) * 0.78f;
        const float maxUp = baseY - topY;
        const float barW = static_cast<float>(juce::jlimit(4, 14, ((bounds.getWidth() - X_MARGIN * 2) / nBands) / 2));

        // Ambient rainbow backdrop glow
        if (enabled)
        {
            juce::ColourGradient agL(juce::Colour(0x289b1cff), leftX + 60.0f, baseY, juce::Colours::transparentBlack, bounds.getWidth() * 0.45f, topY, true);
            g.setGradientFill(agL); g.fillRoundedRectangle(bounds.toFloat(), 8.0f);
            juce::ColourGradient agR(juce::Colour(0x2600e5ff), rightX - 60.0f, baseY, juce::Colours::transparentBlack, bounds.getWidth() * 0.55f, topY, true);
            g.setGradientFill(agR); g.fillRoundedRectangle(bounds.toFloat(), 8.0f);
        }

        const float animP = static_cast<float>(last_led_time_) * 2.2f;
        juce::Path waveMain, waveFill, reflFill;
        const float spanX = juce::jmax(1.0f, rightX - leftX);

        for (int i = 0; i < nBands; ++i)
        {
            const float u = (nBands > 1) ? (static_cast<float>(i) / static_cast<float>(nBands - 1)) : 0.5f;
            const float cx = static_cast<float>(band_boosts_[i]->getX() + band_boosts_[i]->getWidth() / 2);
            const float lvl = enabled ? led_levels_[i] : 0.0f;
            const float pk  = enabled ? led_peaks_[i] : 0.0f;
            const float colH = juce::jmax(4.0f, (0.04f + lvl * 0.96f) * maxUp);
            const float by = baseY - colH;
            const juce::Colour col = enabled ? rainbowAt(u) : juce::Colour(0xff3e404a);

            juce::ColourGradient bg(col.withAlpha(lvl > 0.02f ? 0.44f : 0.22f), cx - barW * 0.5f, by,
                                    col.withAlpha(0.04f), cx - barW * 0.5f, baseY, false);
            g.setGradientFill(bg);
            g.fillRoundedRectangle(cx - barW * 0.5f, by, barW, colH, 1.5f);
            g.setColour(col.withAlpha(enabled ? 0.55f : 0.20f));
            g.drawRoundedRectangle(cx - barW * 0.5f, by, barW, colH, 1.5f, 1.0f);
            if (enabled && lvl > 0.04f)
            {
                g.setColour(juce::Colours::white.withAlpha(0.75f));
                g.fillRect(cx - barW * 0.5f, by, barW, 1.5f);
            }
            if (enabled && pk > lvl + 0.05f)
            {
                float py = baseY - pk * maxUp;
                g.setColour(col.interpolatedWith(juce::Colours::white, 0.55f).withAlpha(0.75f));
                g.fillRect(cx - barW * 0.5f, py, barW, 1.4f);
            }
            // Mirror bar below horizon
            const float rH = juce::jmin(botY - baseY, colH * 0.36f);
            juce::ColourGradient rg(col.withAlpha(0.18f), cx, baseY + 1.0f, col.withAlpha(0.0f), cx, baseY + rH + 1.0f, false);
            g.setGradientFill(rg);
            g.fillRect(cx - barW * 0.5f, baseY + 1.0f, barW, rH);
        }

        // Smooth rainbow ribbon wave across the EQ background
        const int segs = 72;
        for (int s = 0; s <= segs; ++s)
        {
            const float u = static_cast<float>(s) / static_cast<float>(segs);
            const float fx = u * static_cast<float>(nBands - 1);
            const int i0 = juce::jlimit(0, nBands - 1, static_cast<int>(fx));
            const int i1 = juce::jlimit(0, nBands - 1, i0 + 1);
            const float fr = fx - static_cast<float>(i0);
            const float e = enabled ? (led_levels_[i0] * (1.0f - fr) + led_levels_[i1] * fr) : 0.02f;
            const float swell = 0.55f + 0.45f * std::sin(u * 9.5f + animP);
            const float h = (0.08f + e * 0.62f) * swell * maxUp;
            const float px = leftX + u * spanX;
            const float py = baseY - h;
            const float ry = baseY + juce::jmin(botY - baseY, h * 0.45f);
            if (s == 0) { waveMain.startNewSubPath(px, py); waveFill.startNewSubPath(px, baseY); reflFill.startNewSubPath(px, baseY); }
            else waveMain.lineTo(px, py);
            waveFill.lineTo(px, py);
            reflFill.lineTo(px, ry);
        }
        waveFill.lineTo(rightX, baseY); waveFill.closeSubPath();
        reflFill.lineTo(rightX, baseY); reflFill.closeSubPath();

        juce::ColourGradient wGrad(juce::Colour(0x409b1cff), leftX, baseY, juce::Colour(0x401e78ff), rightX, baseY, false);
        if (enabled) addStops(wGrad, 0.25f);
        g.setGradientFill(wGrad); g.fillPath(waveFill);

        juce::ColourGradient rGrad(juce::Colour(0x209b1cff), leftX, baseY, juce::Colour(0x201e78ff), rightX, baseY, false);
        if (enabled) addStops(rGrad, 0.12f);
        g.setGradientFill(rGrad); g.fillPath(reflFill);

        juce::ColourGradient sGrad(juce::Colour(0x999b1cff), leftX, baseY, juce::Colour(0x991e78ff), rightX, baseY, false);
        if (enabled) addStops(sGrad, 0.55f);
        g.setGradientFill(sGrad);
        g.strokePath(waveMain, juce::PathStrokeType(2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(juce::Colours::white.withAlpha(enabled ? 0.55f : 0.15f));
        g.strokePath(waveMain, juce::PathStrokeType(1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 3. EQ Curve & Soft Fill floating cleanly ON TOP of the LED bars
    Path path;
    Colour line_colour = Colour(FXCOLOR(SliderTrack)).withAlpha(1.0f);
    Colour gradient_colour_1 = Colour(FXCOLOR(EqStart)).withAlpha(0.22f);
    Colour gradient_colour_2 = Colour(FXCOLOR(EqEnd)).withAlpha(0.0f);

    if (!enabled)
    {
        line_colour = line_colour.withSaturation(0.0f);
        gradient_colour_1 = gradient_colour_1.withSaturation(0.0f);
        gradient_colour_2 = gradient_colour_2.withSaturation(0.0f);
    }
    else
    {
        updateTooltips(num_bands);
    }

    if (highlight_mode_)
        gradient_colour_2 = gradient_colour_2.withSaturation(0.0f);

    Path enabled_lines;
    Path disabled_lines;

    for (auto i = 0; i < static_cast<int>(band_boosts_.size()) - 1; i++)
    {
        auto y0 = static_cast<float>(band_boosts_[i]->getPositionOfValue(band_boosts_[i]->getValue()) + Y_MARGIN);
        auto y1 = static_cast<float>(band_boosts_[i + 1]->getPositionOfValue(band_boosts_[i + 1]->getValue()) + Y_MARGIN);
        auto x0 = static_cast<float>(band_boosts_[i]->getX() + band_boosts_[i]->getWidth() / 2);
        auto x1 = static_cast<float>(band_boosts_[i + 1]->getX() + band_boosts_[i + 1]->getWidth() / 2);

        auto& lines = (band_boosts_[i]->isEnabled() || band_boosts_[i + 1]->isEnabled()) ? enabled_lines : disabled_lines;
        lines.addLineSegment(Line<float>(x0, y0, x1, y1), 1.5f);
    }

    if (!enabled_lines.isEmpty())
    {
        g.setColour(line_colour);
        g.strokePath(enabled_lines, PathStrokeType(1.8f));
    }

    if (!disabled_lines.isEmpty())
    {
        g.setColour(line_colour.withSaturation(0.0f));
        g.strokePath(disabled_lines, PathStrokeType(1.2f));
    }

    if (band_boosts_.size() > 1)
    {
        for (auto i = 0; i < band_boosts_.size(); i++)
        {
            auto x = static_cast<float>(band_boosts_[i]->getX() + band_boosts_[i]->getWidth() / 2);
            auto y = static_cast<float>(band_boosts_[i]->getPositionOfValue(band_boosts_[i]->getValue()) + Y_MARGIN);
            if (i == 0)
                path.startNewSubPath(Point<float>(x, static_cast<float>(band_boosts_[i]->getBottom() - FxTheme::SLIDER_THUMB_RADIUS)));
            path.lineTo(x, y);
            if (i == band_boosts_.size() - 1)
                path.lineTo(x, static_cast<float>(band_boosts_[i]->getBottom() - FxTheme::SLIDER_THUMB_RADIUS));
        }
        path.closeSubPath();

        auto gradient = ColourGradient(gradient_colour_1, 0, static_cast<float>(band_boosts_[1]->getY()),
                                       gradient_colour_2, 0, static_cast<float>(band_boosts_[1]->getBottom()), false);
        g.setFillType(FillType(gradient));
        g.fillPath(path);
    }
}

FxEqualizer::FxEqSlider::FxEqSlider(int band, float)
{
    band_ = band;
    setMouseCursor(MouseCursor::PointingHandCursor);
    auto& theme = dynamic_cast<FxTheme&>(getLookAndFeel());
    gain_label_.setFont(theme.getSmallFont().withHeight(LABEL_HEIGHT));
    gain_label_.setJustificationType(Justification::centred);
    gain_label_.setInterceptsMouseClicks(false, false);
    addChildComponent(gain_label_);
    setWantsKeyboardFocus(true);
}

void FxEqualizer::FxEqSlider::setGainValue(float value)
{
    setValue(value, NotificationType::dontSendNotification);
    auto text = String::formatted(value == 0.0 ? "%.0f" : "%+.0f", value);
    gain_label_.setText(text, NotificationType::dontSendNotification);
    auto y = getPositionOfValue(value) - (FxTheme::SLIDER_THUMB_RADIUS * 3);
    gain_label_.setBounds(gain_label_.getBounds().withY(static_cast<int>(y)));
}

void FxEqualizer::FxEqSlider::showValue(bool show)
{
    gain_label_.setVisible(show && isEnabled());
}

void FxEqualizer::FxEqSlider::enablementChanged()
{
    setMouseCursor(isEnabled() ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void FxEqualizer::FxEqSlider::resized()
{
    Slider::resized();
    gain_label_.setBounds(gain_label_.getX(), gain_label_.getY(), getWidth(), LABEL_HEIGHT);
}

void FxEqualizer::FxEqSlider::valueChanged()
{
    auto value = getValue();
    if (value != FxController::getInstance().getEqBandBoostCut(band_))
    {
        FxController::getInstance().setEqBandBoostCut(band_, static_cast<float>(value));
        auto text = String::formatted(value == 0.0 ? "%.0f" : "%+.0f", value);
        gain_label_.setText(text, NotificationType::dontSendNotification);
        auto y = getPositionOfValue(value) - (FxTheme::SLIDER_THUMB_RADIUS * 3);
        gain_label_.setBounds(gain_label_.getBounds().withY(static_cast<int>(y)));
    }
}

bool FxEqualizer::FxEqSlider::keyPressed(const KeyPress& key)
{
    if (isEnabled())
    {
        if (key.isKeyCode(KeyPress::upKey)) { setValue(getValue() + getInterval()); return true; }
        if (key.isKeyCode(KeyPress::downKey)) { setValue(getValue() - getInterval()); return true; }
    }
    return false;
}

void FxEqualizer::FxEqSlider::mouseDown(const juce::MouseEvent& event)
{
    if (event.mods.isRightButtonDown() || event.getNumberOfClicks() >= 2)
        setValue(0.0, juce::NotificationType::sendNotification);
    else
        juce::Slider::mouseDown(event);
}

FxEqualizer::FxBandCenterFreqSlider::FxBandCenterFreqSlider(int band, Label& freq_label)
    : Slider(Slider::SliderStyle::Rotary, Slider::TextEntryBoxPosition::NoTextBox), freq_label_(freq_label), band_(band)
{
    setMouseCursor(MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus(true);
}

void FxEqualizer::FxBandCenterFreqSlider::setFrequency(float value)
{
    setValue(value, NotificationType::dontSendNotification);
    String text;
    if (value > 0)
    {
        int nBands = FxController::getInstance().getNumEqBands();
        if (nBands >= 15)
        {
            if (value >= 10000) text = String::formatted("%.0f\nk", value / 1000.0f);
            else if (value >= 1000) text = String::formatted("%.1f\nk", value / 1000.0f);
            else text = String::formatted("%.0f", value);
        }
        else
        {
            if (value > 1000) text = String::formatted("%.2f kHz", value / 1000.0f);
            else text = String::formatted("%.0f Hz", value);
        }
        freq_label_.setText(text, NotificationType::dontSendNotification);
    }
}

void FxEqualizer::FxBandCenterFreqSlider::enablementChanged()
{
    setMouseCursor(isEnabled() ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void FxEqualizer::FxBandCenterFreqSlider::valueChanged()
{
    auto freq = static_cast<float>(getValue());
    if (freq != FxController::getInstance().getEqBandFrequency(band_))
    {
        FxController::getInstance().setEqBandFrequency(band_, freq);
        setFrequency(freq);
    }
}

bool FxEqualizer::FxBandCenterFreqSlider::keyPressed(const KeyPress& key)
{
    if (isEnabled())
    {
        if (key.isKeyCode(KeyPress::upKey)) { setValue(getValue() + getInterval()); return true; }
        if (key.isKeyCode(KeyPress::downKey)) { setValue(getValue() - getInterval()); return true; }
    }
    return false;
}

void FxEqualizer::FxBandCenterFreqSlider::mouseDown(const juce::MouseEvent& event)
{
    int nBands = FxController::getInstance().getNumEqBands();
    if (nBands >= 15) return;
    if (event.mods.isRightButtonDown() || event.getNumberOfClicks() >= 2)
        resetToDefaultFrequency();
    else
        juce::Slider::mouseDown(event);
}

void FxEqualizer::FxBandCenterFreqSlider::resetToDefaultFrequency()
{
    int nBands = FxController::getInstance().getNumEqBands();
    float default_freq;
    if (FxController::getInstance().getDefaultEqBandFrequency(band_, &default_freq))
    {
        setValue(default_freq, juce::NotificationType::sendNotification);
    }
    else if (nBands > 1)
    {
        float min_freq = 20;
        float max_freq = 20000;
        int f = static_cast<int>(min_freq * std::pow((max_freq / min_freq), (static_cast<float>(band_) / (nBands - 1))));
        setValue(f, juce::NotificationType::sendNotification);
    }
}