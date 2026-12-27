#include <JuceHeader.h>
#include "Engine.h"
using namespace juce;

static const char* ids[] = { "pitch","formant","tune","speed","breath","presence","soft","mix","gain" };
static const char* names[] = { "PITCH","FORMANT","TUNE","RETUNE","BREATH","PRESENCE","SOFT","MIX","OUTPUT" };
struct Preset { const char* name; float v[9]; };
static const Preset presets[] = {
    { "Shy Cutie",     { 7.0f, 1.17f, 60, 30, 28, 2, 45, 100, 0 } },
    { "Present Lead",  { 7.5f, 1.16f, 85, 12, 15, 5, 15, 100, 0 } },
    { "Rage Princess", { 8.0f, 1.18f, 100, 0, 8, 7, 0, 100, -1 } },
    { "Cloud Angel",   { 7.0f, 1.20f, 90, 25, 38, 3, 30, 100, 0 } } };

class Proc : public AudioProcessor {
public:
    AudioProcessorValueTreeState state;
    Engine engine; Random rng;
    IIRFilter hp, presence, air, soft, breathHp;
    float env = 0;

    Proc() : AudioProcessor(BusesProperties().withInput("In", AudioChannelSet::stereo())
                                             .withOutput("Out", AudioChannelSet::stereo())),
             state(*this, nullptr, "FREHY", layout()) {}

    static AudioProcessorValueTreeState::ParameterLayout layout() {
        AudioProcessorValueTreeState::ParameterLayout l;
        const float lo[] = { 0, 1.0f, 0, 0, 0, -6, 0, 0, -18 };
        const float hi[] = { 12, 1.35f, 100, 200, 100, 9, 100, 100, 12 };
        for (int i = 0; i < 9; ++i)
            l.add(std::make_unique<AudioParameterFloat>(ParameterID{ ids[i], 1 }, names[i],
                  NormalisableRange<float>(lo[i], hi[i], 0.01f), presets[0].v[i]));
        l.add(std::make_unique<AudioParameterChoice>(ParameterID{ "key", 1 }, "Key",
              StringArray{ "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" }, 0));
        l.add(std::make_unique<AudioParameterChoice>(ParameterID{ "scale", 1 }, "Scale",
              StringArray{ "Chromatic","Major","Minor" }, 0));
        l.add(std::make_unique<AudioParameterChoice>(ParameterID{ "range", 1 }, "Your Voice",
              StringArray{ "Low male","Mid male","High male" }, 1));
        return l;
    }
    float p(const char* id) const { return state.getRawParameterValue(id)->load(); }

    void prepareToPlay(double sr, int) override {
        engine.prepare(sr); setLatencySamples(engine.L); env = 0;
        for (auto* f : { &hp, &presence, &air, &soft, &breathHp }) f->reset();
        hp.setCoefficients(IIRCoefficients::makeHighPass(sr, 140.0));
        breathHp.setCoefficients(IIRCoefficients::makeHighPass(sr, 3500.0));
        air.setCoefficients(IIRCoefficients::makeHighShelf(sr, 9000.0, 0.7, 1.4f));
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& b) const override {
        return b.getMainInputChannelSet() == b.getMainOutputChannelSet() && b.getMainOutputChannels() <= 2;
    }
    void processBlock(AudioBuffer<float>& buf, MidiBuffer&) override {
        ScopedNoDenormals nd;
        const double sr = getSampleRate();
        const int ch = buf.getNumChannels(), range = (int)p("range");
        const float lows[] = { 80, 95, 130 }, highs[] = { 300, 400, 550 };
        const float softAmt = p("soft") / 100, breath = p("breath") / 100, mix = p("mix") / 100;
        const float gain = Decibels::decibelsToGain(p("gain"));
        presence.setCoefficients(IIRCoefficients::makePeakFilter(sr, 3800.0, 0.9, Decibels::decibelsToGain(p("presence"))));
        soft.setCoefficients(IIRCoefficients::makeLowPass(sr, jmin(sr * 0.45, 18000.0 - 9000.0 * softAmt)));
        for (int s = 0; s < buf.getNumSamples(); ++s) {
            float x = 0, dry = 0;
            for (int c = 0; c < ch; ++c) x += buf.getSample(c, s) / ch;
            float y = engine.process(x, p("pitch"), p("formant"), p("tune") / 100, p("speed"),
                                     (int)p("key"), (int)p("scale"), lows[range], highs[range], dry);
            env += (std::abs(y) - env) * (std::abs(y) > env ? 0.01f : 0.001f);
            y += breathHp.processSingleSampleRaw(rng.nextFloat() * 2 - 1) * env * breath * 0.6f;
            y = soft.processSingleSampleRaw(air.processSingleSampleRaw(
                    presence.processSingleSampleRaw(hp.processSingleSampleRaw(y))));
            const float o = (dry + (y - dry) * mix) * gain;
            for (int c = 0; c < ch; ++c) buf.setSample(c, s, o);
        }
    }
    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const String getName() const override { return "FREHYTUNE"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String&) override {}
    void getStateInformation(MemoryBlock& d) override { if (auto x = state.copyState().createXml()) copyXmlToBinary(*x, d); }
    void setStateInformation(const void* d, int size) override {
        if (auto x = getXmlFromBinary(d, size)) state.replaceState(ValueTree::fromXml(*x));
    }
};

struct Kawaii : LookAndFeel_V4 {
    Kawaii() {
        setColour(ComboBox::backgroundColourId, Colours::white);
        setColour(ComboBox::textColourId, Colour(0xff8a2d6b));
        setColour(ComboBox::outlineColourId, Colour(0xffff8ccf));
        setColour(ComboBox::arrowColourId, Colour(0xffff5fb8));
        setColour(PopupMenu::backgroundColourId, Colour(0xfffff0fa));
        setColour(PopupMenu::textColourId, Colour(0xff8a2d6b));
        setColour(Slider::textBoxTextColourId, Colour(0xff8a2d6b));
        setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    }
    void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&) override {
        auto r = Rectangle<int>(x, y, w, h).toFloat().reduced(6);
        const float rad = jmin(r.getWidth(), r.getHeight()) / 2, a = a0 + pos * (a1 - a0);
        const auto c = r.getCentre();
        Path arc; arc.addCentredArc(c.x, c.y, rad, rad, 0, a0, a, true);
        g.setColour(Colours::white); g.fillEllipse(Rectangle<float>(rad * 1.6f, rad * 1.6f).withCentre(c));
        g.setColour(Colour(0xffff5fb8)); g.strokePath(arc, PathStrokeType(5, PathStrokeType::curved, PathStrokeType::rounded));
        g.drawLine(Line<float>(c, c.getPointOnCircumference(rad * 0.65f, a)), 4);
    }
};

static void oval(Graphics& g, uint32 col, float x, float y, float w, float h) {
    g.setColour(Colour(col)); g.fillEllipse(x, y, w, h);
}
// original mascot: blonde anime volleyball player, drawn in a 220 x 340 box
static void drawMascot(Graphics& g) {
    oval(g, 0xffffd45c, 25, 15, 170, 190);                       // back hair
    oval(g, 0xffffd45c, 5, 90, 55, 180); oval(g, 0xffffd45c, 160, 90, 55, 180); // twin tails
    g.setColour(Colour(0xffff6fbd)); g.fillRoundedRectangle(55, 195, 110, 140, 30); // jersey
    g.setColour(Colours::white); g.setFont(FontOptions(30.0f, Font::bold)); g.drawText("07", 55, 210, 110, 30, Justification::centred);
    oval(g, 0xffffe3d1, 48, 50, 124, 145);                       // face
    Path fringe; fringe.startNewSubPath(42, 112); fringe.quadraticTo(45, 25, 110, 25);
    fringe.quadraticTo(180, 25, 178, 115); fringe.lineTo(150, 75); fringe.lineTo(135, 100);
    fringe.lineTo(112, 68); fringe.lineTo(88, 98); fringe.lineTo(72, 76); fringe.closeSubPath();
    g.setColour(Colour(0xffffe079)); g.fillPath(fringe);
    for (float x : { 68.0f, 122.0f }) {
        oval(g, 0xff4a2148, x, 105, 31, 40); oval(g, 0xff4fb6ff, x + 4, 119, 23, 23);
        oval(g, 0xffffffff, x + 5, 110, 12, 12); oval(g, 0xffffffff, x + 19, 130, 6, 6);
    }
    oval(g, 0x88ff6f91, 55, 147, 28, 13); oval(g, 0x88ff6f91, 137, 147, 28, 13);
    Path mouth; mouth.startNewSubPath(100, 165); mouth.quadraticTo(110, 174, 120, 165);
    g.setColour(Colour(0xff9b3b5a)); g.strokePath(mouth, PathStrokeType(2.5f));
    oval(g, 0xffffffff, 62, 232, 96, 96);                        // volleyball
    g.setColour(Colour(0xff4fb6ff));
    for (int i = 0; i < 3; ++i) {
        Path s; s.startNewSubPath(110, 280); s.quadraticTo(150, 260, 143, 248);
        g.strokePath(s, PathStrokeType(6), AffineTransform::rotation(i * 2.094f, 110, 280));
    }
    oval(g, 0xffffe3d1, 50, 265, 30, 30); oval(g, 0xffffe3d1, 140, 265, 30, 30); // hands
}

class Editor : public AudioProcessorEditor {
    Proc& proc; Kawaii look;
    Slider knob[9]; ComboBox preset, key, scale, range;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> sa[9];
    std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> ca[3];
public:
    Editor(Proc& pr) : AudioProcessorEditor(pr), proc(pr) {
        setLookAndFeel(&look);
        for (int i = 0; i < 9; ++i) {
            knob[i].setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
            knob[i].setTextBoxStyle(Slider::TextBoxBelow, false, 70, 18);
            addAndMakeVisible(knob[i]);
            sa[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.state, ids[i], knob[i]);
        }
        ComboBox* boxes[] = { &key, &scale, &range }; const char* bid[] = { "key","scale","range" };
        for (int i = 0; i < 3; ++i) {
            boxes[i]->addItemList(static_cast<AudioParameterChoice*>(proc.state.getParameter(bid[i]))->choices, 1);
            addAndMakeVisible(boxes[i]);
            ca[i] = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(proc.state, bid[i], *boxes[i]);
        }
        for (int i = 0; i < 4; ++i) preset.addItem(presets[i].name, i + 1);
        preset.setTextWhenNothingSelected("Choose preset");
        preset.onChange = [this] {
            const int i = preset.getSelectedId() - 1; if (i < 0) return;
            for (int k = 0; k < 9; ++k) knob[k].setValue(presets[i].v[k], sendNotificationSync);
        };
        addAndMakeVisible(preset);
        setSize(720, 470);
    }
    ~Editor() override { setLookAndFeel(nullptr); }
    void paint(Graphics& g) override {
        g.setGradientFill(ColourGradient(Colour(0xffffd6ef), 0, 0, Colour(0xffd9ccff), 720, 470, false)); g.fillAll();
        g.setColour(Colour(0xffff3fa8)); g.setFont(FontOptions(40.0f, Font::bold));
        g.drawText("FREHYTUNE", 20, 12, 420, 46, Justification::left);
        g.setColour(Colour(0xff8a2d6b)); g.setFont(FontOptions(14.0f, Font::bold));
        for (int i = 0; i < 9; ++i) g.drawText(names[i], knob[i].getX(), knob[i].getY() - 18, knob[i].getWidth(), 18, Justification::centred);
        const char* labels[] = { "PRESET","KEY","SCALE","YOUR VOICE" };
        for (int i = 0; i < 4; ++i) g.drawText(labels[i], 20 + i * 112, 398, 104, 18, Justification::left);
        Graphics::ScopedSaveState save(g);
        g.addTransform(AffineTransform::translation(480, 80));
        drawMascot(g);
    }
    void resized() override {
        for (int i = 0; i < 9; ++i) {
            const int col = i < 5 ? i : i - 5, row = i < 5 ? 0 : 1;
            knob[i].setBounds(20 + col * 90 + row * 45, 90 + row * 150, 86, 110);
        }
        ComboBox* b[] = { &preset, &key, &scale, &range };
        for (int i = 0; i < 4; ++i) b[i]->setBounds(20 + i * 112, 418, 104, 28);
    }
};
AudioProcessorEditor* Proc::createEditor() { return new Editor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Proc(); }
