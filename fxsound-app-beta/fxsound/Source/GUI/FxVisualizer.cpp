#include "FxVisualizer.h"
#include "FxController.h"
#include "FxTheme.h"
#include <cmath>

namespace ym_neon
{
    static juce::Colour rainbow(float t)
    {
        t = juce::jlimit(0.0f, 1.0f, t);
        struct Stop { float p; juce::uint8 r, g, b; };
        static const Stop kStops[] = {
            { 0.00f, 0x9b, 0x1c, 0xff }, // Violet
            { 0.16f, 0xff, 0x14, 0xa8 }, // Magenta
            { 0.30f, 0xff, 0x22, 0x38 }, // Crimson Red
            { 0.45f, 0xff, 0x8c, 0x00 }, // Amber Orange
            { 0.58f, 0xff, 0xe8, 0x00 }, // Electric Gold
            { 0.72f, 0x18, 0xff, 0x72 }, // Neon Green
            { 0.86f, 0x00, 0xe5, 0xff }, // Cyan
            { 1.00f, 0x1e, 0x78, 0xff }  // Hyper Blue
        };
        for (int i = 0; i < 7; ++i)
        {
            if (t >= kStops[i].p && t <= kStops[i + 1].p)
            {
                float f = (t - kStops[i].p) / (kStops[i + 1].p - kStops[i].p);
                return juce::Colour::fromRGB(
                    static_cast<juce::uint8>(kStops[i].r + (kStops[i + 1].r - kStops[i].r) * f),
                    static_cast<juce::uint8>(kStops[i].g + (kStops[i + 1].g - kStops[i].g) * f),
                    static_cast<juce::uint8>(kStops[i].b + (kStops[i + 1].b - kStops[i].b) * f));
            }
        }
        return juce::Colour(0xff1e78ff);
    }

    static void addRainbowStops(juce::ColourGradient& grad, float alpha)
    {
        grad.addColour(0.16, juce::Colour(0xffff14a8).withAlpha(alpha));
        grad.addColour(0.30, juce::Colour(0xffff2238).withAlpha(alpha));
        grad.addColour(0.45, juce::Colour(0xffff8c00).withAlpha(alpha));
        grad.addColour(0.58, juce::Colour(0xffffe800).withAlpha(alpha));
        grad.addColour(0.72, juce::Colour(0xff18ff72).withAlpha(alpha));
        grad.addColour(0.86, juce::Colour(0xff00e5ff).withAlpha(alpha));
    }
}

FxVisualizer::FxVisualizer()
{
    band_values_.resize(FxController::NUM_SPECTRUM_BANDS);
    reset();

#if JUCE_MAJOR_VERSION >= 8
    start();
#else
    calcGradient();
    setFramesPerSecond(60);
#endif

    setOpaque(true);
    setSize(WIDTH, HEIGHT);
}

void FxVisualizer::start()
{
    calcGradient();
#if JUCE_MAJOR_VERSION >= 8
    if (vblank_listener_ == nullptr)
    {
        vblank_listener_ = std::make_unique<juce::VBlankAttachment>(
            this,
            [this](double timestamp)
            {
                if (!isShowing()) return;
                constexpr double fps = 1.0 / 60.0;
                if (timestamp - last_frame_time_ >= fps)
                {
                    last_frame_time_ = timestamp;
                    update();
                    repaint();
                }
            });
    }
#else
    setFramesPerSecond(60);
#endif
}

void FxVisualizer::pause()
{
    calcGradient();
    reset();
    repaint();
#if JUCE_MAJOR_VERSION < 8
    setFramesPerSecond(15);
#endif
}

void FxVisualizer::reset()
{
    levels_.fill(0.0f);
    peaks_.fill(0.0f);
    hold_.fill(0);
}

void FxVisualizer::update()
{
    phase_ += 0.045;
    if (phase_ > 628.31853) phase_ -= 628.31853;

    const bool processing = isEnabled() && FxController::getInstance().isAudioProcessing();
    if (processing)
        FxController::getInstance().getSpectrumBandValues(band_values_);

    const int nSrc = band_values_.size();
    for (int i = 0; i < NUM_BARS; ++i)
    {
        const float norm = static_cast<float>(i) / static_cast<float>(NUM_BARS - 1);
        float target = 0.0f;

        if (processing && nSrc > 0)
        {
            float pos = norm * static_cast<float>(juce::jmax(1, nSrc - 1));
            int i0 = juce::jlimit(0, nSrc - 1, static_cast<int>(pos));
            int i1 = juce::jlimit(0, nSrc - 1, i0 + 1);
            float frac = pos - static_cast<float>(i0);
            float v0 = (band_values_[i0] >= 0.0f && band_values_[i0] <= 1.0f) ? band_values_[i0] : 0.0f;
            float v1 = (band_values_[i1] >= 0.0f && band_values_[i1] <= 1.0f) ? band_values_[i1] : 0.0f;
            float raw = v0 * (1.0f - frac) + v1 * frac;
            float lift = 1.08f + 0.65f * norm;
            target = juce::jlimit(0.0f, 1.0f, std::pow(raw * lift, 0.72f));
        }

        // Gentle alive breathing ripple even before music peaks hit
        if (isEnabled() && target < 0.04f)
        {
            float idle = 0.05f + 0.035f * (0.5f + 0.5f * std::sin(static_cast<float>(phase_) * 1.4f + norm * 9.0f));
            target = juce::jmax(target, idle);
        }

        float cur = levels_[i];
        cur += (target - cur) * ((target > cur) ? 0.62f : 0.16f);
        levels_[i] = juce::jlimit(0.0f, 1.0f, cur);

        if (cur >= peaks_[i]) { peaks_[i] = cur; hold_[i] = 16; }
        else if (hold_[i] > 0) { hold_[i] -= 1; }
        else { peaks_[i] = juce::jmax(0.0f, peaks_[i] - 0.022f); }
    }
}

void FxVisualizer::paint(Graphics& g)
{
    const float W = static_cast<float>(getWidth());
    const float H = static_cast<float>(getHeight());
    const float baseY = H * 0.68f;
    const float maxUp = baseY - 8.0f;
    const float maxDown = H - baseY - 2.0f;
    const bool enabled = isEnabled();

    // 1. Rich obsidian background with subtle ambient rainbow glow
    g.fillAll(juce::Colour(0xff030306));
    if (enabled)
    {
        juce::ColourGradient ambL(juce::Colour(0x389b1cff), W * 0.15f, baseY, juce::Colours::transparentBlack, W * 0.42f, 0.0f, true);
        g.setGradientFill(ambL); g.fillAll();
        juce::ColourGradient ambC(juce::Colour(0x30ff9900), W * 0.50f, baseY, juce::Colours::transparentBlack, W * 0.50f, 0.0f, true);
        g.setGradientFill(ambC); g.fillAll();
        juce::ColourGradient ambR(juce::Colour(0x3400e5ff), W * 0.85f, baseY, juce::Colours::transparentBlack, W * 0.58f, 0.0f, true);
        g.setGradientFill(ambR); g.fillAll();
    }

    // 2. Thin glowing glass neon spectrum bars + hot caps + mirror reflection
    const float padX = 16.0f;
    const float innerW = W - padX * 2.0f;
    const float stepX = innerW / static_cast<float>(NUM_BARS);
    const float barW = juce::jmax(3.0f, stepX * 0.44f);

    for (int i = 0; i < NUM_BARS; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(NUM_BARS - 1);
        const float lvl = enabled ? levels_[i] : 0.04f;
        const float pk  = enabled ? peaks_[i]  : 0.04f;
        const float cx = padX + (static_cast<float>(i) + 0.5f) * stepX;
        const float bx = cx - barW * 0.5f;
        const float hUp = juce::jmax(3.0f, lvl * maxUp);
        const float topY = baseY - hUp;

        const juce::Colour col = enabled ? ym_neon::rainbow(t) : juce::Colour(0xff4c4e59);

        // Glass bar fill
        juce::ColourGradient barGrad(col.withAlpha(0.60f), bx, topY, col.withAlpha(0.06f), bx, baseY, false);
        g.setGradientFill(barGrad);
        g.fillRoundedRectangle(bx, topY, barW, hUp, 1.5f);

        // Crisp neon glass edge
        g.setColour(col.withAlpha(enabled ? 0.88f : 0.30f));
        g.drawRoundedRectangle(bx, topY, barW, hUp, 1.5f, 1.0f);

        // Hot white-core glowing cap at top of bar
        if (enabled && lvl > 0.06f)
        {
            g.setColour(col.withAlpha(0.45f));
            g.fillRect(bx - 1.5f, topY - 1.5f, barW + 3.0f, 4.0f);
            g.setColour(juce::Colours::white.withAlpha(0.92f));
            g.fillRect(bx, topY, barW, 1.6f);
        }

        // Peak spark line
        if (enabled && pk > lvl + 0.05f)
        {
            float py = baseY - pk * maxUp;
            g.setColour(col.interpolatedWith(juce::Colours::white, 0.55f).withAlpha(0.9f));
            g.fillRect(bx, py, barW, 1.4f);
        }

        // Mirror reflection below baseY
        const float hDn = juce::jmin(maxDown, hUp * 0.42f);
        juce::ColourGradient refGrad(col.withAlpha(0.28f), bx, baseY + 1.0f, col.withAlpha(0.0f), bx, baseY + hDn + 1.0f, false);
        g.setGradientFill(refGrad);
        g.fillRect(bx, baseY + 1.0f, barW, hDn);
    }

    // 3. Smooth multi-layered glowing ribbon wave (just like the reference image!)
    auto buildWave = [&](float ampScale, float freq, float phaseMul, float phaseOff, bool mirror)
    {
        juce::Path p;
        const int segs = 96;
        for (int s = 0; s <= segs; ++s)
        {
            const float u = static_cast<float>(s) / static_cast<float>(segs);
            const float fx = u * static_cast<float>(NUM_BARS - 1);
            const int i0 = juce::jlimit(0, NUM_BARS - 1, static_cast<int>(fx));
            const int i1 = juce::jlimit(0, NUM_BARS - 1, i0 + 1);
            const float fr = fx - static_cast<float>(i0);
            const float env = (enabled ? (levels_[i0] * (1.0f - fr) + levels_[i1] * fr) : 0.05f);

            const float swell = 0.55f + 0.45f * std::sin(u * freq + static_cast<float>(phase_) * phaseMul + phaseOff);
            const float h = (0.14f + env * 0.86f) * swell * maxUp * ampScale;
            const float px = padX + u * innerW;
            const float py = mirror ? (baseY + juce::jmin(maxDown, h * 0.50f)) : (baseY - h);

            if (s == 0) p.startNewSubPath(px, py);
            else p.lineTo(px, py);
        }
        return p;
    };

    // Build filled main wave & mirrored reflection
    auto waveBack = buildWave(0.62f, 11.5f, 1.35f, 0.9f, false);
    auto waveMain = buildWave(0.76f,  9.2f, 1.70f, 0.0f, false);
    auto waveRefl = buildWave(0.76f,  9.2f, 1.70f, 0.0f, true);

    juce::Path waveFill = waveMain;
    waveFill.lineTo(padX + innerW, baseY);
    waveFill.lineTo(padX, baseY);
    waveFill.closeSubPath();

    juce::Path reflFill = waveRefl;
    reflFill.lineTo(padX + innerW, baseY);
    reflFill.lineTo(padX, baseY);
    reflFill.closeSubPath();

    juce::ColourGradient hFill(juce::Colour(0x559b1cff), padX, baseY, juce::Colour(0x551e78ff), padX + innerW, baseY, false);
    if (enabled) ym_neon::addRainbowStops(hFill, 0.36f);
    g.setGradientFill(hFill);
    g.fillPath(waveFill);

    juce::ColourGradient rFill(juce::Colour(0x2e9b1cff), padX, baseY, juce::Colour(0x2e1e78ff), padX + innerW, baseY, false);
    if (enabled) ym_neon::addRainbowStops(rFill, 0.18f);
    g.setGradientFill(rFill);
    g.fillPath(reflFill);

    // Subtle secondary neon mesh wave
    juce::ColourGradient hBack(juce::Colour(0x889b1cff), padX, baseY, juce::Colour(0x881e78ff), padX + innerW, baseY, false);
    if (enabled) ym_neon::addRainbowStops(hBack, 0.55f);
    g.setGradientFill(hBack);
    g.strokePath(waveBack, juce::PathStrokeType(1.1f));

    // Luminous bloom halo + razor-sharp white-hot wave crest
    juce::ColourGradient hGlow(juce::Colour(0xff9b1cff), padX, baseY, juce::Colour(0xff1e78ff), padX + innerW, baseY, false);
    if (enabled) ym_neon::addRainbowStops(hGlow, 0.65f);
    g.setGradientFill(hGlow);
    g.strokePath(waveMain, juce::PathStrokeType(4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.strokePath(waveRefl, juce::PathStrokeType(1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(juce::Colours::white.withAlpha(enabled ? 0.90f : 0.25f));
    g.strokePath(waveMain, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // 4. Shimmering stardust particles dancing above peaks
    if (enabled)
    {
        for (int k = 0; k < NUM_SPARKS; ++k)
        {
            const float seed = static_cast<float>(k) * 1.73205f;
            const float u = std::fmod(seed * 0.61803f, 1.0f);
            const int bi = juce::jlimit(0, NUM_BARS - 1, static_cast<int>(u * (NUM_BARS - 1)));
            const float energy = levels_[bi];
            const float lift = std::fmod(static_cast<float>(phase_) * 0.18f + seed * 0.37f, 1.0f);
            const float px = padX + u * innerW + std::sin(static_cast<float>(phase_) + seed) * 4.0f;
            const float py = baseY - (0.10f + energy * 0.65f + lift * 0.30f) * maxUp;
            const float sz = (k % 3 == 0) ? 2.0f : 1.3f;
            const float a = (1.0f - lift) * (0.28f + energy * 0.65f);
            g.setColour(ym_neon::rainbow(u).interpolatedWith(juce::Colours::white, 0.55f).withAlpha(a));
            g.fillEllipse(px - sz * 0.5f, py - sz * 0.5f, sz, sz);
        }
    }

    // Precision horizon glass line + dark frame
    juce::ColourGradient hBase(juce::Colour(0x669b1cff), padX, baseY, juce::Colour(0x661e78ff), padX + innerW, baseY, false);
    if (enabled) ym_neon::addRainbowStops(hBase, 0.45f);
    g.setGradientFill(hBase);
    g.fillRect(padX, baseY, innerW, 1.0f);

    g.setColour(juce::Colour(0xff222430));
    g.drawRoundedRectangle(0.5f, 0.5f, W - 1.0f, H - 1.0f, 8.0f, 1.0f);
}

void FxVisualizer::enablementChanged()
{
    if (isEnabled()) start();
    else { pause(); reset(); }
}

void FxVisualizer::lookAndFeelChanged()
{
    calcGradient();
    repaint();
}

void FxVisualizer::calcGradient()
{
    gradient_ = ColourGradient(Colour(0xff9b1cff), 0.0f, 0.0f, Colour(0xff1e78ff), static_cast<float>(WIDTH), 0.0f, false);
}