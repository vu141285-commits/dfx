#include <JuceHeader.h>
#include "FxProView.h"
#include "FxController.h"
#include "FxTheme.h"

namespace ym_ui
{
    struct PresetDef
    {
        const wchar_t* name;
        float bands[10];
        float fx[5]; // clarity, ambience, surround, dynamic, bass
    };

    static const PresetDef kPresets[] = {
        { L"Nghe nh\u1ea1c hay",      {  3.0f, 2.5f, 1.0f,-1.0f,-1.0f, 0.0f, 1.5f, 2.5f, 3.0f, 2.0f }, { 4.0f, 3.0f, 3.5f, 2.0f, 3.0f } },
        { L"Bolero / Tr\u1eef t\u00ecnh", {  1.5f, 1.0f, 0.5f,-0.5f, 0.5f, 2.0f, 2.5f, 1.5f, 1.5f, 1.0f }, { 5.0f, 4.0f, 3.0f, 1.5f, 1.5f } },
        { L"Remix / EDM",             {  5.0f, 4.5f, 2.0f,-1.5f,-1.5f, 0.0f, 1.0f, 2.5f, 3.5f, 3.0f }, { 4.0f, 2.0f, 4.5f, 3.0f, 5.5f } },
        { L"Acoustic / Chill",        {  1.0f, 1.5f, 0.0f,-0.5f, 0.0f, 1.0f, 2.0f, 2.5f, 2.5f, 2.0f }, { 5.5f, 5.0f, 4.0f, 1.0f, 1.0f } },
        { L"Loa laptop / \u0110T",    { -2.0f, 1.5f, 3.0f,-1.0f, 0.0f, 1.5f, 3.0f, 2.5f, 1.5f, 0.5f }, { 5.5f, 2.5f, 2.5f, 3.0f, 2.5f } },
        { L"Karaoke m\u01b0\u1ee3t",  {  1.0f, 1.5f, 0.0f,-1.5f,-0.5f, 1.5f, 2.5f, 1.5f, 1.0f, 0.5f }, { 5.0f, 4.0f, 4.0f, 2.0f, 2.0f } },
        { L"Ph\u1eb3ng (G\u1ed1c)",   {  0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f } },
    };
    static constexpr int kPresetCount = 7;

    static const float kSrcFreqs[10] = { 32.f, 64.f, 125.f, 250.f, 500.f, 1000.f, 2000.f, 4000.f, 8000.f, 16000.f };

    static float interpDb(float freq, const float gains[10])
    {
        if (freq <= kSrcFreqs[0]) return gains[0];
        if (freq >= kSrcFreqs[9]) return gains[9];
        const float tLog = std::log2(freq);
        for (int i = 0; i < 9; ++i)
        {
            if (freq >= kSrcFreqs[i] && freq <= kSrcFreqs[i + 1])
            {
                const float r = (tLog - std::log2(kSrcFreqs[i])) / (std::log2(kSrcFreqs[i + 1]) - std::log2(kSrcFreqs[i]));
                return gains[i] * (1.0f - r) + gains[i + 1] * r;
            }
        }
        return 0.0f;
    }

    static juce::Colour accentRed() { return juce::Colour(0xffea384c); }
    static juce::Colour cardBg()    { return juce::Colour(0xff101013); }
    static juce::Colour cardLine()  { return juce::Colour(0xff27272e); }
    static juce::Colour btnDark()   { return juce::Colour(0xff1c1c22); }
    static juce::Colour txtMain()   { return juce::Colour(0xfff1f1f4); }
    static juce::Colour txtMuted()  { return juce::Colour(0xff9ca3af); }

    static juce::Font uiFont(float h, bool bold = false)
    {
        return juce::Font(juce::FontOptions("Segoe UI", h, bold ? juce::Font::bold : juce::Font::plain));
    }

    static juce::String dirLabel(float deg)
    {
        float d = deg;
        while (d > 180.0f) d -= 360.0f;
        while (d < -180.0f) d += 360.0f;
        float a = std::fabs(d);
        if (a <= 45.0f) return juce::String(L"Tr\u01b0\u1edbc");
        if (a >= 135.0f) return juce::String(L"Sau");
        return d > 0.0f ? juce::String(L"Ph\u1ea3i") : juce::String(L"Tr\u00e1i");
    }
}

//==============================================================================
YmRadarDial::YmRadarDial()
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void YmRadarDial::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced(2.0f);
    const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();

    g.setColour(juce::Colour(0xff0b0b0e));
    g.fillEllipse(c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setColour(ym_ui::cardLine());
    g.drawEllipse(c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.2f);

    // Inner guide ring
    g.setColour(juce::Colour(0x446b7280));
    float ir = r * 0.58f;
    g.drawEllipse(c.x - ir, c.y - ir, ir * 2.0f, ir * 2.0f, 1.0f);
    g.drawLine(c.x - r + 6.0f, c.y, c.x + r - 6.0f, c.y, 0.8f);
    g.drawLine(c.x, c.y - r + 6.0f, c.x, c.y + r - 6.0f, 0.8f);

    // Direction labels
    g.setFont(ym_ui::uiFont(9.5f, true));
    g.setColour(ym_ui::txtMuted());
    g.drawText(juce::String(L"Tr\u01b0\u1edbc"), juce::Rectangle<float>(c.x - 22.0f, c.y - r + 3.0f, 44.0f, 12.0f), juce::Justification::centred);
    g.drawText(juce::String(L"Sau"), juce::Rectangle<float>(c.x - 18.0f, c.y + r - 15.0f, 36.0f, 12.0f), juce::Justification::centred);
    g.drawText("T", juce::Rectangle<float>(c.x - r + 4.0f, c.y - 6.0f, 14.0f, 12.0f), juce::Justification::centred);
    g.drawText("P", juce::Rectangle<float>(c.x + r - 18.0f, c.y - 6.0f, 14.0f, 12.0f), juce::Justification::centred);

    // Center head dot
    g.setColour(juce::Colour(0xff1e1e26));
    g.fillEllipse(c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f);
    g.setColour(juce::Colour(0xff9ca3af));
    g.drawEllipse(c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f, 1.3f);

    // Orbit dot
    const float rad = juce::degreesToRadians(angleDeg);
    const float dr = r * 0.68f;
    const float px = c.x + std::sin(rad) * dr;
    const float py = c.y - std::cos(rad) * dr;

    const auto dotCol = enabled3d ? ym_ui::accentRed() : juce::Colour(0xff6b7280);
    g.setColour(dotCol.withAlpha(enabled3d ? 0.55f : 0.25f));
    g.drawLine(c.x, c.y, px, py, 1.8f);

    if (enabled3d)
    {
        g.setColour(dotCol.withAlpha(0.28f));
        g.fillEllipse(px - 10.0f, py - 10.0f, 20.0f, 20.0f);
    }
    g.setColour(dotCol);
    g.fillEllipse(px - 5.5f, py - 5.5f, 11.0f, 11.0f);
    g.setColour(juce::Colours::white.withAlpha(0.85f));
    g.drawEllipse(px - 5.5f, py - 5.5f, 11.0f, 11.0f, 1.2f);
}

void YmRadarDial::updateAngleFromPoint(juce::Point<float> p)
{
    auto c = getLocalBounds().toFloat().getCentre();
    float dx = p.x - c.x;
    float dy = p.y - c.y;
    if (dx * dx + dy * dy < 9.0f) return;
    float deg = juce::radiansToDegrees(std::atan2(dx, -dy));
    if (onAngleDragged) onAngleDragged(deg);
}

void YmRadarDial::mouseDown(const juce::MouseEvent& e) { updateAngleFromPoint(e.position); }
void YmRadarDial::mouseDrag(const juce::MouseEvent& e) { updateAngleFromPoint(e.position); }

//==============================================================================
YmStudioPanel::YmStudioPanel()
{
    setOpaque(false);

    // 7 Quick preset buttons
    for (int i = 0; i < ym_ui::kPresetCount; ++i)
    {
        auto* btn = new juce::TextButton(juce::String(ym_ui::kPresets[i].name));
        btn->setMouseCursor(juce::MouseCursor::PointingHandCursor);
        btn->onClick = [this, i]() { applyPreset(i); };
        addAndMakeVisible(btn);
        presetBtns_.add(btn);
    }

    // Left Card: Swap L/R + Balance
    lrTitle_.setText(juce::String(L"\u0110\u1ea3o loa Tr\u00e1i / Ph\u1ea3i & C\u00e2n b\u1eb1ng k\u00eanh"), juce::dontSendNotification);
    lrTitle_.setFont(ym_ui::uiFont(12.5f, true));
    lrTitle_.setColour(juce::Label::textColourId, ym_ui::txtMain());
    addAndMakeVisible(lrTitle_);

    swapBtn_.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    swapBtn_.onClick = [this]()
    {
        swapLr_ = !swapLr_;
        writeIni();
        syncUi();
    };
    addAndMakeVisible(swapBtn_);

    balLabel_.setText(juce::String(L"C\u00e2n b\u1eb1ng loa (Balance)"), juce::dontSendNotification);
    balLabel_.setFont(ym_ui::uiFont(11.5f));
    balLabel_.setColour(juce::Label::textColourId, ym_ui::txtMuted());
    addAndMakeVisible(balLabel_);

    balValue_.setFont(ym_ui::uiFont(11.5f, true));
    balValue_.setJustificationType(juce::Justification::centredRight);
    balValue_.setColour(juce::Label::textColourId, ym_ui::txtMain());
    addAndMakeVisible(balValue_);

    balSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    balSlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    balSlider_.setRange(-100.0, 100.0, 1.0);
    balSlider_.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    balSlider_.onValueChange = [this]()
    {
        balance_ = static_cast<float>(balSlider_.getValue()) / 100.0f;
        writeIni();
        syncUi();
    };
    addAndMakeVisible(balSlider_);

    auto setupQuickBtn = [this](juce::TextButton& b, float balVal)
    {
        b.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        b.onClick = [this, balVal]()
        {
            balance_ = balVal;
            balSlider_.setValue(balVal * 100.0, juce::dontSendNotification);
            writeIni();
            syncUi();
        };
        addAndMakeVisible(b);
    };
    setupQuickBtn(testLeftBtn_, -1.0f);
    setupQuickBtn(testCenterBtn_, 0.0f);
    setupQuickBtn(testRightBtn_, 1.0f);
    testCenterBtn_.setButtonText(juce::String(L"Gi\u1eefa (0%)"));

    // Right Card: 3D / 8D Spatial
    spTitle_.setText(juce::String(L"\u00c2m thanh kh\u00f4ng gian 3D / 8D"), juce::dontSendNotification);
    spTitle_.setFont(ym_ui::uiFont(12.5f, true));
    spTitle_.setColour(juce::Label::textColourId, ym_ui::txtMain());
    addAndMakeVisible(spTitle_);

    spAngleInfo_.setFont(ym_ui::uiFont(11.0f));
    spAngleInfo_.setColour(juce::Label::textColourId, ym_ui::txtMuted());
    addAndMakeVisible(spAngleInfo_);

    spToggleBtn_.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    spToggleBtn_.onClick = [this]()
    {
        spatialEnabled_ = !spatialEnabled_;
        writeIni();
        syncUi();
        updateTimerState();
    };
    addAndMakeVisible(spToggleBtn_);

    radar_.onAngleDragged = [this](float deg)
    {
        autoOrbit_ = false;
        spatialEnabled_ = true;
        manualAngle_ = juce::jlimit(-180.0f, 180.0f, std::round(deg));
        writeIni();
        syncUi();
        updateTimerState();
    };
    addAndMakeVisible(radar_);

    autoOrbitBtn_.setButtonText(juce::String(L"8D t\u1ef1 xoay"));
    autoOrbitBtn_.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    autoOrbitBtn_.onClick = [this]()
    {
        autoOrbit_ = true;
        writeIni();
        syncUi();
        updateTimerState();
    };
    addAndMakeVisible(autoOrbitBtn_);

    fixedAngleBtn_.setButtonText(juce::String(L"G\u00f3c c\u1ed1 \u0111\u1ecbnh"));
    fixedAngleBtn_.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    fixedAngleBtn_.onClick = [this]()
    {
        autoOrbit_ = false;
        writeIni();
        syncUi();
        updateTimerState();
    };
    addAndMakeVisible(fixedAngleBtn_);

    spParamLabel_.setFont(ym_ui::uiFont(11.0f));
    spParamLabel_.setColour(juce::Label::textColourId, ym_ui::txtMuted());
    addAndMakeVisible(spParamLabel_);

    spParamValue_.setFont(ym_ui::uiFont(11.0f, true));
    spParamValue_.setJustificationType(juce::Justification::centredRight);
    spParamValue_.setColour(juce::Label::textColourId, ym_ui::txtMain());
    addAndMakeVisible(spParamValue_);

    spParamSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    spParamSlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    spParamSlider_.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    spParamSlider_.onValueChange = [this]()
    {
        if (autoOrbit_)
        {
            orbitSpeed_ = juce::jlimit(0.04f, 0.50f, static_cast<float>(spParamSlider_.getValue()));
        }
        else
        {
            manualAngle_ = juce::jlimit(-180.0f, 180.0f, static_cast<float>(spParamSlider_.getValue()));
        }
        writeIni();
        syncUi();
    };
    addAndMakeVisible(spParamSlider_);

    roomLabel_.setText(juce::String(L"\u0110\u1ed9 s\u00e2u ph\u00f2ng (Reverb 3D)"), juce::dontSendNotification);
    roomLabel_.setFont(ym_ui::uiFont(11.0f));
    roomLabel_.setColour(juce::Label::textColourId, ym_ui::txtMuted());
    addAndMakeVisible(roomLabel_);

    roomValue_.setFont(ym_ui::uiFont(11.0f, true));
    roomValue_.setJustificationType(juce::Justification::centredRight);
    roomValue_.setColour(juce::Label::textColourId, ym_ui::txtMain());
    addAndMakeVisible(roomValue_);

    roomSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    roomSlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    roomSlider_.setRange(100.0, 160.0, 1.0);
    roomSlider_.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    roomSlider_.onValueChange = [this]()
    {
        roomWidth_ = static_cast<float>(roomSlider_.getValue()) / 100.0f;
        writeIni();
        syncUi();
    };
    addAndMakeVisible(roomSlider_);

    loadIni();
    syncUi();
    updateTimerState();
}

YmStudioPanel::~YmStudioPanel()
{
    stopTimer();
}

juce::File YmStudioPanel::getIniFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("FxSound").getChildFile("ymusic_dsp.ini");
}

void YmStudioPanel::syncFromIni()
{
    loadIni();
    syncUi();
    updateTimerState();
}

void YmStudioPanel::loadIni()
{
    auto f = getIniFile();
    if (!f.existsAsFile()) return;
    juce::StringArray lines;
    f.readLines(lines);
    for (auto& raw : lines)
    {
        auto line = raw.trim();
        if (line.isEmpty() || line.startsWith("#") || line.startsWith(";")) continue;
        int eq = line.indexOfChar('=');
        if (eq <= 0) continue;
        auto k = line.substring(0, eq).trim();
        auto v = line.substring(eq + 1).trim();
        if (k == "swap_lr") swapLr_ = (v.getIntValue() != 0);
        else if (k == "balance") balance_ = juce::jlimit(-1.0f, 1.0f, v.getFloatValue());
        else if (k == "spatial_enabled") spatialEnabled_ = (v.getIntValue() != 0);
        else if (k == "auto_orbit") autoOrbit_ = (v.getIntValue() != 0);
        else if (k == "orbit_speed") orbitSpeed_ = juce::jlimit(0.04f, 0.50f, v.getFloatValue());
        else if (k == "manual_angle") manualAngle_ = juce::jlimit(-180.0f, 180.0f, v.getFloatValue());
        else if (k == "room_width") roomWidth_ = juce::jlimit(1.0f, 1.6f, v.getFloatValue());
    }
}

void YmStudioPanel::writeIni()
{
    auto f = getIniFile();
    f.getParentDirectory().createDirectory();
    juce::String out;
    out << "swap_lr=" << (swapLr_ ? 1 : 0) << "\r\n"
        << "balance=" << juce::String(balance_, 2) << "\r\n"
        << "spatial_enabled=" << (spatialEnabled_ ? 1 : 0) << "\r\n"
        << "auto_orbit=" << (autoOrbit_ ? 1 : 0) << "\r\n"
        << "orbit_speed=" << juce::String(orbitSpeed_, 2) << "\r\n"
        << "manual_angle=" << juce::String(std::round(manualAngle_), 0) << "\r\n"
        << "room_width=" << juce::String(roomWidth_, 2) << "\r\n";
    f.replaceWithText(out, false, false, "\r\n");
}

void YmStudioPanel::syncUi()
{
    // Preset buttons
    for (int i = 0; i < presetBtns_.size(); ++i)
    {
        bool act = (i == activePreset_);
        presetBtns_[i]->setColour(juce::TextButton::buttonColourId, act ? ym_ui::accentRed().withAlpha(0.22f) : ym_ui::btnDark());
        presetBtns_[i]->setColour(juce::TextButton::textColourOffId, act ? ym_ui::accentRed() : ym_ui::txtMain());
    }

    // Swap button
    swapBtn_.setButtonText(swapLr_
        ? juce::String(L"\u21c4  \u0110ang \u0111\u1ea3o loa Tr\u00e1i \u2194 Ph\u1ea3i   [B\u1eacT]")
        : juce::String(L"\u21c4  \u0110\u1ea3o loa Tr\u00e1i \u2194 Ph\u1ea3i   [T\u1eaeT]"));
    swapBtn_.setColour(juce::TextButton::buttonColourId, swapLr_ ? ym_ui::accentRed() : ym_ui::btnDark());
    swapBtn_.setColour(juce::TextButton::textColourOffId, swapLr_ ? juce::Colours::white : ym_ui::txtMain());

    // Balance
    balSlider_.setValue(std::round(balance_ * 100.0f), juce::dontSendNotification);
    int pct = static_cast<int>(std::round(balance_ * 100.0f));
    if (pct == 0) balValue_.setText(juce::String(L"Gi\u1eefa (0%)"), juce::dontSendNotification);
    else if (pct < 0) balValue_.setText(juce::String(L"Tr\u00e1i ") + juce::String(std::abs(pct)) + "%", juce::dontSendNotification);
    else balValue_.setText(juce::String(L"Ph\u1ea3i ") + juce::String(pct) + "%", juce::dontSendNotification);

    testLeftBtn_.setButtonText(swapLr_ ? juce::String(L"K\u00eanh T \u2192 ra P") : juce::String(L"K\u00eanh T (Tr\u00e1i)"));
    testRightBtn_.setButtonText(swapLr_ ? juce::String(L"K\u00eanh P \u2192 ra T") : juce::String(L"K\u00eanh P (Ph\u1ea3i)"));
    testLeftBtn_.setColour(juce::TextButton::buttonColourId, ym_ui::btnDark());
    testCenterBtn_.setColour(juce::TextButton::buttonColourId, ym_ui::btnDark());
    testRightBtn_.setColour(juce::TextButton::buttonColourId, ym_ui::btnDark());

    // Spatial toggle
    spToggleBtn_.setButtonText(spatialEnabled_ ? juce::String(L"3D \u0111ang B\u1eacT") : juce::String(L"B\u1eadt 3D / 8D"));
    spToggleBtn_.setColour(juce::TextButton::buttonColourId, spatialEnabled_ ? ym_ui::accentRed() : ym_ui::btnDark());
    spToggleBtn_.setColour(juce::TextButton::textColourOffId, spatialEnabled_ ? juce::Colours::white : ym_ui::txtMain());

    // Mode buttons
    autoOrbitBtn_.setColour(juce::TextButton::buttonColourId, autoOrbit_ ? ym_ui::accentRed().withAlpha(0.22f) : ym_ui::btnDark());
    autoOrbitBtn_.setColour(juce::TextButton::textColourOffId, autoOrbit_ ? ym_ui::accentRed() : ym_ui::txtMuted());
    fixedAngleBtn_.setColour(juce::TextButton::buttonColourId, !autoOrbit_ ? ym_ui::accentRed().withAlpha(0.22f) : ym_ui::btnDark());
    fixedAngleBtn_.setColour(juce::TextButton::textColourOffId, !autoOrbit_ ? ym_ui::accentRed() : ym_ui::txtMuted());

    // Speed or Fixed Angle slider
    if (autoOrbit_)
    {
        spParamLabel_.setText(juce::String(L"T\u1ed1c \u0111\u1ed9 xoay v\u00f2ng 8D"), juce::dontSendNotification);
        float sec = orbitSpeed_ > 0.001f ? (1.0f / orbitSpeed_) : 7.1f;
        spParamValue_.setText(juce::String(sec, 1) + juce::String(L"s / v\u00f2ng"), juce::dontSendNotification);
        spParamSlider_.setRange(0.04, 0.50, 0.01);
        spParamSlider_.setValue(orbitSpeed_, juce::dontSendNotification);
    }
    else
    {
        spParamLabel_.setText(juce::String(L"G\u00f3c c\u1ed1 \u0111\u1ecbnh"), juce::dontSendNotification);
        int deg = static_cast<int>(std::round(manualAngle_));
        spParamValue_.setText((deg > 0 ? "+" : "") + juce::String(deg) + juce::String(L"\u00b0"), juce::dontSendNotification);
        spParamSlider_.setRange(-180.0, 180.0, 1.0);
        spParamSlider_.setValue(manualAngle_, juce::dontSendNotification);
    }

    // Room width
    roomSlider_.setValue(std::round(roomWidth_ * 100.0f), juce::dontSendNotification);
    int roomPct = static_cast<int>(std::round(((roomWidth_ - 1.0f) / 0.60f) * 100.0f));
    roomValue_.setText(juce::String(juce::jlimit(0, 100, roomPct)) + "%", juce::dontSendNotification);

    // Radar
    radar_.enabled3d = spatialEnabled_;
    radar_.autoOrbit = autoOrbit_;
    float displayDeg = autoOrbit_ ? juce::radiansToDegrees(static_cast<float>(animPhaseRad_)) : manualAngle_;
    while (displayDeg > 180.0f) displayDeg -= 360.0f;
    while (displayDeg < -180.0f) displayDeg += 360.0f;
    radar_.angleDeg = displayDeg;
    spAngleInfo_.setText(ym_ui::dirLabel(displayDeg) + "  " + (displayDeg > 0 ? "+" : "") + juce::String(static_cast<int>(std::round(displayDeg))) + juce::String(L"\u00b0"), juce::dontSendNotification);
    radar_.repaint();
}

void YmStudioPanel::updateTimerState()
{
    if (spatialEnabled_ && autoOrbit_)
    {
        if (!isTimerRunning()) startTimerHz(30);
    }
    else
    {
        stopTimer();
    }
}

void YmStudioPanel::timerCallback()
{
    if (!spatialEnabled_ || !autoOrbit_) return;
    animPhaseRad_ += (2.0 * juce::MathConstants<double>::pi * orbitSpeed_) / 30.0;
    if (animPhaseRad_ >= 2.0 * juce::MathConstants<double>::pi)
        animPhaseRad_ -= 2.0 * juce::MathConstants<double>::pi;

    float deg = juce::radiansToDegrees(static_cast<float>(animPhaseRad_));
    if (deg > 180.0f) deg -= 360.0f;
    radar_.angleDeg = deg;
    spAngleInfo_.setText(ym_ui::dirLabel(deg) + "  " + (deg > 0 ? "+" : "") + juce::String(static_cast<int>(std::round(deg))) + juce::String(L"\u00b0"), juce::dontSendNotification);
    radar_.repaint();
}

void YmStudioPanel::applyPreset(int idx)
{
    if (idx < 0 || idx >= ym_ui::kPresetCount) return;
    activePreset_ = idx;
    const auto& p = ym_ui::kPresets[idx];
    auto& ctrl = FxController::getInstance();

    ctrl.setEffectValue(FxEffects::Fidelity, p.fx[0]);
    ctrl.setEffectValue(FxEffects::Ambience, p.fx[1]);
    ctrl.setEffectValue(FxEffects::Surround, p.fx[2]);
    ctrl.setEffectValue(FxEffects::DynamicBoost, p.fx[3]);
    ctrl.setEffectValue(FxEffects::Bass, p.fx[4]);

    int nb = ctrl.getNumEqBands();
    for (int i = 0; i < nb; ++i)
    {
        float f = ctrl.getEqBandFrequency(i);
        float db = juce::jlimit(-12.0f, 12.0f, std::round(ym_ui::interpDb(f, p.bands)));
        ctrl.setEqBandBoostCut(i, db);
    }

    syncUi();
    if (onPresetApplied) onPresetApplied();
}

void YmStudioPanel::paint(juce::Graphics& g)
{
    // Left Card
    g.setColour(ym_ui::cardBg());
    g.fillRoundedRectangle(0.0f, 38.0f, 438.0f, 150.0f, 8.0f);
    g.setColour(ym_ui::cardLine());
    g.drawRoundedRectangle(0.5f, 38.5f, 437.0f, 149.0f, 8.0f, 1.0f);

    // Right Card
    g.setColour(ym_ui::cardBg());
    g.fillRoundedRectangle(452.0f, 38.0f, 508.0f, 150.0f, 8.0f);
    g.setColour(ym_ui::cardLine());
    g.drawRoundedRectangle(452.5f, 38.5f, 507.0f, 149.0f, 8.0f, 1.0f);
}

void YmStudioPanel::resized()
{
    // Top preset strip
    const int n = presetBtns_.size();
    if (n > 0)
    {
        const int gap = 6;
        const int bw = (getWidth() - gap * (n - 1)) / n;
        for (int i = 0; i < n; ++i)
            presetBtns_[i]->setBounds(i * (bw + gap), 0, bw, 30);
    }

    // Left Card
    lrTitle_.setBounds(14, 46, 360, 18);
    swapBtn_.setBounds(14, 68, 410, 30);
    balLabel_.setBounds(14, 104, 220, 16);
    balValue_.setBounds(264, 104, 160, 16);
    balSlider_.setBounds(8, 120, 422, 24);
    testLeftBtn_.setBounds(14, 150, 150, 26);
    testCenterBtn_.setBounds(172, 150, 94, 26);
    testRightBtn_.setBounds(274, 150, 150, 26);

    // Right Card (offset x=452)
    const int rx = 452;
    spTitle_.setBounds(rx + 14, 46, 228, 22);
    spAngleInfo_.setBounds(rx + 236, 48, 114, 18);
    spToggleBtn_.setBounds(rx + 358, 44, 136, 26);

    radar_.setBounds(rx + 14, 76, 104, 104);

    autoOrbitBtn_.setBounds(rx + 132, 76, 116, 24);
    fixedAngleBtn_.setBounds(rx + 256, 76, 116, 24);

    spParamLabel_.setBounds(rx + 132, 106, 220, 16);
    spParamValue_.setBounds(rx + 362, 106, 130, 16);
    spParamSlider_.setBounds(rx + 126, 120, 372, 22);

    roomLabel_.setBounds(rx + 132, 145, 220, 16);
    roomValue_.setBounds(rx + 362, 145, 130, 16);
    roomSlider_.setBounds(rx + 126, 159, 372, 22);
}

//==============================================================================
FxProView::FxProView() : tool_tip_(this)
{
    addAndMakeVisible(audio_controls_);
    addAndMakeVisible(equalizer_);
    addChildComponent(visualizer_);
    addAndMakeVisible(ym_panel_);

    ym_panel_.onPresetApplied = [this]()
    {
        audio_controls_.update();
        equalizer_.update();
    };

    equalizer_.addMouseListener(this, true);
    audio_controls_.addMouseListener(this, true);

    auto& theme = dynamic_cast<LookAndFeel_V4&>(getLookAndFeel());

    tool_tip_.setColour(TooltipWindow::ColourIds::textColourId, theme.getCurrentColourScheme().getUIColour(LookAndFeel_V4::ColourScheme::defaultText));
    tool_tip_.setOpaque(false);

    setOpaque(false);
    setSize(WIDTH, HEIGHT);
}

void FxProView::startVisualizer()
{
    visualizer_.setVisible(false);
}

void FxProView::pauseVisualizer()
{
    visualizer_.pause();
}

void FxProView::update()
{
    audio_controls_.update();
    equalizer_.update();

    visualizer_.calcGradient();

    if (FxController::getInstance().isAudioProcessing())
    {
        visualizer_.reset();
    }

    visualizer_.setVisible(false);
    visualizer_.pause();
    setSize(WIDTH, HEIGHT + 20);
    resized();
    equalizer_.showValues(true);
    audio_controls_.showValues(true);
}

void FxProView::setLookAndFeel()
{
    audio_controls_.setLookAndFeel();
}

void FxProView::resized()
{
    auto component_bounds = juce::Rectangle<int>(PRESET_LIST_X, LIST_Y, LIST_WIDTH, LIST_HEIGHT);
    preset_list_.setBounds(component_bounds);

    component_bounds = juce::Rectangle<int>(OUTPUT_LIST_X, LIST_Y, LIST_WIDTH, LIST_HEIGHT);
    endpoint_list_.setBounds(component_bounds);

    auto visualizer_offset = 0;
    if (visualizer_.isVisible())
    {
        visualizer_.setBounds(40, preset_list_.getBottom() + 20, visualizer_.getWidth(), visualizer_.getHeight());
        visualizer_offset = visualizer_.getHeight() + 20;
    }

    audio_controls_.setBounds(audio_controls_.getBounds().withX(AUDIO_X).withY(AUDIO_Y + visualizer_offset));
    equalizer_.setBounds(equalizer_.getBounds().withX(audio_controls_.getRight() + 16).withY(AUDIO_Y + visualizer_offset));

    int panelY = juce::jmax(audio_controls_.getBottom(), equalizer_.getBottom()) + 12;
    ym_panel_.setBounds(40, panelY, 960, YM_PANEL_H - 2);
}

void FxProView::paint(Graphics& g)
{
    auto& theme = dynamic_cast<LookAndFeel_V4&>(getLookAndFeel());

    auto visualizer_offset = 0;
    if (visualizer_.isVisible())
    {
        visualizer_offset = visualizer_.getHeight() + 20;
    }

    g.setFillType(FillType(theme.getCurrentColourScheme().getUIColour(LookAndFeel_V4::ColourScheme::windowBackground)));
    g.fillAll();

    float cardH = static_cast<float>(ym_panel_.getBottom() > 0 ? (ym_panel_.getBottom() - 4) : (347 + visualizer_offset + YM_PANEL_H));
    g.setFillType(FillType(Colour(FXCOLOR(PanelBackground)).withAlpha(0.2f)));
    g.fillRoundedRectangle(20.0f, 16.0f, 1000.0f, cardH, 8.0f);

    auto enable_controls = FxModel::getModel().getPowerState();

    preset_list_.setEnabled(enable_controls);
    audio_controls_.setEnabled(enable_controls);
    equalizer_.setEnabled(enable_controls);
    visualizer_.setEnabled(enable_controls);
    ym_panel_.setEnabled(enable_controls);
}

void FxProView::comboBoxChanged(ComboBox* combobox)
{
    FxView::comboBoxChanged(combobox);
}

void FxProView::modelChanged(FxModel::Event model_event)
{
    FxView::modelChanged(model_event);

    if (model_event == FxModel::Event::PresetSelected)
    {
        update();
    }
}

void FxProView::mouseEnter(const MouseEvent& mouse_event)
{
    FxView::mouseEnter(mouse_event);
}

void FxProView::mouseExit(const MouseEvent& mouse_event)
{
    FxView::mouseEnter(mouse_event);
}