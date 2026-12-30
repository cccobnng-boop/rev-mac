#pragma once
#include <complex>
#include "Presets.h"
using juce::Colour; using juce::Graphics; using Rect = juce::Rectangle<float>;
static const Colour gold(0xffffdfae), ink(0xffeeeae4), dark(0xff111113);

static float getP(AetherProcessor& p, int i) { return p.state.getRawParameterValue(info[i].id)->load(); }
static juce::RangedAudioParameter& par(AetherProcessor& p, int i) { return *p.state.getParameter(info[i].id); }
static void setP(AetherProcessor& p, int i, float v) { par(p, i).setValueNotifyingHost(par(p, i).convertTo0to1(v)); }
static void text(Graphics& g, const juce::String& t, float cx, float cy, float size, Colour c = ink) {
    g.setColour(c); g.setFont(juce::FontOptions(size));
    g.drawText(t, Rect(cx - 200, cy - 20, 400, 40), juce::Justification::centred);
}
static void line(Graphics& g, juce::Point<float> a, juce::Point<float> b, float w = 1.5f) { g.drawLine({ a, b }, w); }

static float presetValue(int n, int i) {
    static const int map[NUM] = { 1,2,3,4,5,6,7,8,0,9,-1,-1,2,-1,-1,10,11,-1,-1,12,-1,13,-1,14 };
    return (n > 0 && map[i] >= 0) ? presets[n].v[map[i]] : info[i].def;
}
static void change(AetherProcessor& p, int i, float v) {
    par(p, i).beginChangeGesture(); setP(p, i, v); par(p, i).endChangeGesture();
}

struct Look : juce::LookAndFeel_V4 {
    Look() {
        setColour(juce::TextButton::buttonColourId, dark);
        setColour(juce::TextButton::buttonOnColourId, Colour(0xff4a3b26));
        setColour(juce::TextButton::textColourOnId, gold);
    }
    void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override {
        const float cx = x + w * 0.5f, cy = y + h * 0.5f, r = w * 0.5f - 8, a = a0 + pos * (a1 - a0);
        auto at = [=](float ang, float rad) { return juce::Point<float>(cx + rad * std::sin(ang), cy - rad * std::cos(ang)); };
        g.setColour(Colour(0xff77736c));
        for (int i = 0; i <= 8; ++i) { const float t = a0 + (a1 - a0) * i / 8; line(g, at(t, r + 3), at(t, r + 8)); }
        juce::Path arc; arc.addCentredArc(cx, cy, r - 3, r - 3, 0, a0, a, true);
        g.setColour(gold.withAlpha(0.2f)); g.strokePath(arc, juce::PathStrokeType(10));
        g.setColour(gold); g.strokePath(arc, juce::PathStrokeType(4));
        const float k = r - 9;
        g.setGradientFill({ Colour(0xff55555a), cx - k, cy - k, Colour(0xff0b0b0d), cx + k, cy + k, false });
        g.fillEllipse(cx - k, cy - k, 2 * k, 2 * k);
        g.setColour(Colour(0xff2a2a2e)); g.fillEllipse(cx - k * .78f, cy - k * .78f, k * 1.56f, k * 1.56f);
        g.setColour(gold); line(g, at(a, k * .4f), at(a, k * .75f), 4);
    }
    void drawToggleButton(Graphics& g, juce::ToggleButton& b, bool, bool) override {
        auto r = b.getLocalBounds().toFloat().reduced(2);
        g.setColour(b.getToggleState() ? gold : Colour(0xff444448)); g.fillRoundedRectangle(r, r.getHeight() / 2);
    }
    void drawLinearSlider(Graphics& g, int x, int y, int w, int h, float, float, float, juce::Slider::SliderStyle, juce::Slider& s) override {
        g.setColour(dark); g.fillRoundedRectangle(Rect((float) x, (float) y, (float) w, (float) h), h * 0.5f);
        text(g, "WIDTH    " + juce::String(s.getValue(), 1) + " %", x + w * .5f, y + h * .5f, 22);
    }
};

// Live 3D field: room follows SPACE/WIDTH, source follows DISTANCE, dots follow DENSITY/MOTION, glow follows audio.
// Drag: left-right = WIDTH, up-down = DISTANCE.
struct Field : juce::Component {
    AetherProcessor& p; float t = 0, level = 0;
    explicit Field(AetherProcessor& a) : p(a) {}
    void paint(Graphics& g) override {
        const float cx = getWidth() * .5f, cy = getHeight() * .47f;
        juce::Path circle; circle.addEllipse(getLocalBounds().toFloat().reduced(4));
        g.setColour(Colour(0xff080a10)); g.fillPath(circle);
        g.reduceClipRegion(circle);
        const float sp = getP(p, SPACE) * .01f, wd = getP(p, WIDTH) * .01f, dist = getP(p, DISTANCE) * .01f;
        const float size = .7f + .35f * sp;
        auto project = [&](float x, float y, float z) {   // x,y,z in -1..1
            const float k = 3.2f / (3.8f + z);
            return juce::Point<float>(cx + x * k * 170 * size * (.75f + .25f * wd), cy + y * k * 170 * size);
        };
        g.setColour(Colour(0xaac8d8ff));
        for (int i = 0; i < 4; ++i) {
            const float u = (i & 1) ? 1.f : -1.f, v = (i & 2) ? 1.f : -1.f;
            line(g, project(-1, u, v), project(1, u, v));
            line(g, project(u, -1, v), project(u, 1, v));
            line(g, project(u, v, -1), project(u, v, 1));
        }
        juce::Random rnd(7);
        const int count = 80 + (int) (getP(p, DENSITY) * 6);
        const float mo = getP(p, MOTION) * .01f;
        for (int i = 0; i < count; ++i) {
            const float x = rnd.nextFloat() * 2 - 1, y = rnd.nextFloat() * 2 - 1, z = rnd.nextFloat() * 2 - 1;
            const auto q = project(x + .08f * mo * std::sin(t + i), y * .7f + .08f * mo * std::cos(t * 1.3f + i), z);
            g.setColour(Colours(rnd.nextFloat() * .5f + .25f + level * .4f));
            g.fillEllipse(q.x, q.y, 3, 3);
        }
        const auto src = project(0, 0, dist * 1.6f - .8f);
        const float glow = (40 + 140 * level) * (1.2f - .5f * dist);
        g.setGradientFill({ gold.withAlpha(.8f), src.x, src.y, gold.withAlpha(0.f), src.x + glow, src.y, true });
        g.fillEllipse(src.x - glow, src.y - glow, glow * 2, glow * 2);
        g.setColour(juce::Colours::white); g.fillEllipse(src.x - 11, src.y - 11, 22, 22);
    }
    static Colour Colours(float a) { return gold.withAlpha(juce::jlimit(0.f, 1.f, a)); }
    float startW = 0, startD = 0;
    void mouseDown(const juce::MouseEvent&) override {
        startW = getP(p, WIDTH); startD = getP(p, DISTANCE);
        par(p, WIDTH).beginChangeGesture(); par(p, DISTANCE).beginChangeGesture();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        setP(p, WIDTH, startW + e.getDistanceFromDragStartX() * .5f);
        setP(p, DISTANCE, startD + e.getDistanceFromDragStartY() * .3f);
    }
    void mouseUp(const juce::MouseEvent&) override { par(p, WIDTH).endChangeGesture(); par(p, DISTANCE).endChangeGesture(); }
};

struct Eq : juce::Component {
    AetherProcessor& p; juce::TextButton link { "LINK" }; int drag = -1;
    explicit Eq(AetherProcessor& a) : p(a) { link.setClickingTogglesState(true); addAndMakeVisible(link); link.setBounds(380, 10, 66, 26); }
    float xOf(float f) const { return 58 + 385 * std::log(f / 20) / std::log(1000.f); }
    float yOf(float dB) const { return 119 - dB * 3.75f; }
    void paint(Graphics& g) override {
        g.setColour(dark); g.fillRoundedRectangle(getLocalBounds().toFloat(), 10);
        text(g, "FREQUENCY CONTROL", 122, 23, 18);
        for (float db : { 12.f, 0.f, -12.f }) { text(g, juce::String((int) db), 28, yOf(db), 15);
            g.setColour(Colour(0xff333336)); g.fillRect(58.f, yOf(db), 385.f, 1.f); }
        for (float f : { 20.f, 100.f, 1000.f, 10000.f, 20000.f })
            text(g, f < 1000 ? juce::String((int) f) : juce::String((int) f / 1000) + "k", xOf(f), 198, 15);
        juce::Path curve;
        for (int i = 0; i <= 128; ++i) {
            const float f = 20 * std::pow(1000.f, i / 128.f);
            const auto z = std::polar(1.f, -2 * kPi * f / 48000);
            float db = 0;
            for (int b = 0; b < 3; ++b) {
                const auto co = band(b, 48000, getP(p, F1 + 2 * b), getP(p, G1 + 2 * b));
                const float* c = co.coefficients;
                db += 20 * std::log10(std::abs((c[0] + c[1] * z + c[2] * z * z) / (1.f + c[3] * z + c[4] * z * z)));
            }
            const float x = xOf(f), y = juce::jlimit(50.f, 185.f, yOf(db));
            i == 0 ? curve.startNewSubPath(x, y) : curve.lineTo(x, y);
        }
        g.setColour(gold); g.strokePath(curve, juce::PathStrokeType(2));
        for (int b = 0; b < 3; ++b) g.drawEllipse(xOf(getP(p, F1 + 2 * b)) - 7, yOf(getP(p, G1 + 2 * b)) - 7, 14, 14, 3);
    }
    void gesture(bool on) { for (int i = F1; i <= G3; ++i) on ? par(p, i).beginChangeGesture() : par(p, i).endChangeGesture(); }
    void mouseDown(const juce::MouseEvent& e) override {
        float best = 1.0e6f;
        for (int b = 0; b < 3; ++b) { const float d = std::abs(e.position.x - xOf(getP(p, F1 + 2 * b))); if (d < best) { best = d; drag = b; } }
        gesture(true);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        const float db = juce::jlimit(-12.f, 12.f, (119 - e.position.y) / 3.75f);
        const float delta = db - getP(p, G1 + 2 * drag);
        setP(p, F1 + 2 * drag, 20 * std::pow(1000.f, (e.position.x - 58) / 385));
        for (int b = 0; b < 3; ++b) if (b == drag || link.getToggleState()) setP(p, G1 + 2 * b, getP(p, G1 + 2 * b) + delta);
    }
    void mouseUp(const juce::MouseEvent&) override { gesture(false); }
    // double-click a point: reset that band. Double-click elsewhere: reset all three.
    void mouseDoubleClick(const juce::MouseEvent& e) override {
        int hit = -1;
        for (int b = 0; b < 3; ++b)
            if (e.position.getDistanceFrom({ xOf(getP(p, F1 + 2 * b)), yOf(getP(p, G1 + 2 * b)) }) < 20) hit = b;
        for (int b = 0; b < 3; ++b)
            if (hit < 0 || hit == b) { change(p, F1 + 2 * b, info[F1 + 2 * b].def); change(p, G1 + 2 * b, info[G1 + 2 * b].def); }
    }
};

struct Knob { int id; float x, y, r, nameY, valueY; };
static const Knob layoutK[] = {
    {SPACE,121,363,72,455,498}, {DENSITY,281,363,72,455,498}, {MOTION,429,363,72,455,498},
    {DISTANCE,1114,310,68,218,393}, {CHARACTER,1264,310,68,218,393}, {MIX,1423,310,68,218,393},
    {PREDELAY,121,840,52,767,908}, {REFLECTION,292,840,52,767,908}, {DIFFDENS,496,840,52,767,908},
    {SMOOTHING,664,840,52,767,908}, {RATE,865,840,52,767,908}, {DEPTH,1037,840,52,767,908}, {GAIN,1265,840,52,767,908} };

struct Panel : juce::Component {
    AetherProcessor& p; Field field; Eq eq;
    juce::Slider knobs[13], width; juce::TextButton modes[4], less { "<" }, more { ">" }, gear { "SET" };
    juce::ToggleButton toggles[3]; float meter[2] = { -48, -48 };
    juce::TextButton prev { "<" }, next { ">" }, presetName, reset { "DEFAULT" };
    int current() const { return juce::jlimit(0, numPresets - 1, (int) p.state.state.getProperty("preset", 0)); }
    void apply(int n) {
        n = (n + numPresets) % numPresets;
        for (int i = 0; i < NUM; ++i) change(p, i, presetValue(n, i));
        p.state.state.setProperty("preset", n, nullptr);
    }
    void showPresets() {
        juce::PopupMenu menu, sub;
        menu.addItem(1, "Default");
        for (int i = 1; i < numPresets; ++i) {
            sub.addItem(i + 1, presets[i].name, true, i == current());
            if (i + 1 == numPresets || juce::String(presets[i].cat) != presets[i + 1].cat) {
                menu.addSubMenu(presets[i].cat, sub); sub.clear();
            }
        }
        juce::Component::SafePointer<Panel> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presetName),
                           [safe](int r) { if (safe != nullptr && r > 0) safe->apply(r - 1); });
    }
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sa;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> ba;
    explicit Panel(AetherProcessor& a) : p(a), field(a), eq(a) {
        auto slider = [this](juce::Slider& s, int id) {
            s.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0); addAndMakeVisible(s);
            sa.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, info[id].id, s));
        };
        for (int i = 0; i < 13; ++i) {
            const auto& k = layoutK[i];
            knobs[i].setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            slider(knobs[i], k.id);
            knobs[i].setBounds((int) (k.x - k.r), (int) (k.y - k.r), (int) (2 * k.r), (int) (2 * k.r));
        }
        width.setSliderStyle(juce::Slider::LinearHorizontal); slider(width, WIDTH); width.setBounds(642, 615, 252, 42);
        auto button = [this](juce::Button& b, int x, int y, int w, int h) { addAndMakeVisible(b); b.setBounds(x, y, w, h); };
        button(less, 600, 615, 42, 42); button(more, 894, 615, 42, 42); button(gear, 1456, 42, 50, 46);
        button(prev, 498, 43, 44, 42); button(presetName, 546, 43, 344, 42);
        button(next, 894, 43, 44, 42); button(reset, 950, 43, 108, 42);
        prev.onClick = [this] { apply(current() - 1); };
        next.onClick = [this] { apply(current() + 1); };
        reset.onClick = [this] { apply(0); };
        presetName.onClick = [this] { showPresets(); };
        less.onClick = [this] { width.setValue(width.getValue() - 5); };
        more.onClick = [this] { width.setValue(width.getValue() + 5); };
        const int mx[4] = { 46, 147, 248, 349 };
        for (int i = 0; i < 4; ++i) {
            modes[i].setButtonText(par(p, MODE).getAllValueStrings()[i]);
            modes[i].onClick = [this, i] { par(p, MODE).beginChangeGesture(); setP(p, MODE, (float) i); par(p, MODE).endChangeGesture(); };
            button(modes[i], mx[i], 199, i == 3 ? 130 : 99, 42);
        }
        const int ids[3] = { EARLY_ON, DIFF_ON, MOD_ON }, tx[3] = { 208, 561, 940 };
        for (int i = 0; i < 3; ++i) {
            button(toggles[i], tx[i], 705, 40, 26);
            ba.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state, info[ids[i]].id, toggles[i]));
        }
        addAndMakeVisible(field); field.setBounds(512, 108, 514, 505);
        addAndMakeVisible(eq); eq.setBounds(1040, 440, 460, 220);
        setSize(1536, 1024);
    }
    void paint(Graphics& g) override {
        g.setGradientFill({ Colour(0xff303033), 0, 0, Colour(0xff171719), 0, 1024, false }); g.fillAll();
        g.setColour(Colour(0x0cffffff));
        for (int y = 0; y < 1024; y += 3) g.fillRect(0, y, 1536, 1);          // brushed metal
        for (float y : { 117.f, 677.f, 938.f }) {
            g.setGradientFill({ Colour(0xffd8cfc0), 0, y, Colour(0xff4a4640), 768, y, true }); g.fillRect(8.f, y, 1520.f, 6.f);
        }
        g.setColour(Colour(0xff55555a));
        for (float x : { 393.f, 757.f, 1141.f }) g.fillRect(x, 700.f, 2.f, 228.f);
        g.setColour(gold);
        for (int i = 0; i < 8; ++i) {                                        // star logo
            const float a = i * kPi / 4, r = (i % 2) ? 18.f : 36.f;
            line(g, { 77, 65 }, { 77 + r * std::sin(a), 65 - r * std::cos(a) }, 3);
        }
        text(g, "A E T H E R", 276, 56, 46);
        text(g, "SPATIAL FIELD PROCESSOR", 282, 89, 15);
        g.setFont(juce::FontOptions("Times New Roman", 25.f, juce::Font::italic));
        g.drawText("Create a Deeper Space", 1130, 45, 290, 40, juce::Justification::centred);
        text(g, "MODE", 77, 172, 19);
        text(g, "REFLECTIONS", 118, 718, 19); text(g, "DIFFUSION", 480, 718, 19);
        text(g, "MODULATION", 855, 718, 19); text(g, "OUTPUT", 1225, 718, 19);
        text(g, "A E T H E R", 768, 978, 24);
        for (const auto& k : layoutK) {
            text(g, info[k.id].name, k.x, k.nameY, 18);
            text(g, juce::String(getP(p, k.id), info[k.id].dp) + info[k.id].unit, k.x, k.valueY, 20);
        }
        auto yOf = [](float db) {   // 0 dB at the top, spaced like the printed scale
            return db > -6 ? 728 - db * 47 / 6 : db > -12 ? 775 - (db + 6) * 8
                 : db > -24 ? 823 - (db + 12) * 47 / 12 : 870 - (db + 24) * 38 / 24;
        };
        for (int c = 0; c < 2; ++c) {
            const float x = 1394.f + 27 * c;
            g.setColour(dark); g.fillRect(x, 722.f, 20.f, 186.f);
            g.setColour(gold); g.fillRect(x, yOf(meter[c]), 20.f, 908 - yOf(meter[c]));
        }
        for (int db : { 0, -6, -12, -24, -48 }) text(g, juce::String(db), 1470, yOf((float) db), 15);
    }
    void tick() {
        for (int c = 0; c < 2; ++c)
            meter[c] = std::max(meter[c] - 1.5f, juce::jlimit(-48.f, 0.f, juce::Decibels::gainToDecibels(p.peak[c].exchange(0))));
        field.level = juce::jlimit(0.f, 1.f, (std::max(meter[0], meter[1]) + 48) / 48);
        field.t += .03f + .1f * getP(p, RATE);
        for (int i = 0; i < 4; ++i) modes[i].setToggleState((int) getP(p, MODE) == i, juce::dontSendNotification);
        const int n = current();
        bool edited = false;
        for (int i = 0; i < NUM; ++i)
            edited = edited || std::abs(getP(p, i) - presetValue(n, i)) > (info[i].hi - info[i].lo) * 0.002f;
        presetName.setButtonText(juce::String(presets[n].name) + (edited ? " *" : ""));
        repaint();
    }
};

class AetherEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit AetherEditor(AetherProcessor& p) : AudioProcessorEditor(p), panel(p) {
        setLookAndFeel(&look); addAndMakeVisible(panel);
        panel.gear.onClick = [this] {
            juce::PopupMenu menu;
            for (int pc : { 50, 65, 75, 100 }) menu.addItem(pc, "UI " + juce::String(pc) + "%");
            juce::Component::SafePointer<AetherEditor> safe(this);
            menu.showMenuAsync({}, [safe](int pc) { if (safe != nullptr && pc > 0) safe->scale(pc); });
        };
        scale(65); startTimerHz(30);
    }
    ~AetherEditor() override { setLookAndFeel(nullptr); }
private:
    void scale(int pc) { panel.setTransform(juce::AffineTransform::scale(pc / 100.f)); setSize(1536 * pc / 100, 1024 * pc / 100); }
    void timerCallback() override { panel.tick(); }
    Look look; Panel panel;
};
