#include <juce_audio_utils/juce_audio_utils.h>
#include "AetherDSP.h"

using namespace aether;
struct Info { const char* id; const char* name; float lo, hi, def, mul; const char* unit; int dp; };
static const Info info[NUM] = {
 {"space","SPACE",0,100,60,.01f," %",1}, {"density","DENSITY",0,100,70,.01f," %",1}, {"motion","MOTION",0,100,40,.01f," %",1},
 {"width","WIDTH",0,200,100,.01f," %",1}, {"distance","DISTANCE",0,100,50,.01f," %",1}, {"character","CHARACTER",0,100,30,.01f," %",1},
 {"reflection","SHAPE",0,100,50,.01f," %",1}, {"mix","MIX",0,100,30,.01f," %",1}, {"mode","MODE",0,3,0,1,"",0},
 {"predelay","PRE-DELAY",0,200,20,1," ms",1}, {"erOn","REFLECTIONS",0,1,1,1,"",0}, {"diffOn","DIFFUSION",0,1,1,1,"",0},
 {"diffDensity","DENSITY",0,100,70,.01f," %",1}, {"smoothing","SMOOTHING",0,100,60,.01f," %",1}, {"modOn","MODULATION",0,1,1,1,"",0},
 {"rate","RATE",.05f,3,.3f,1," Hz",2}, {"depth","DEPTH",0,100,20,.01f," %",1}, {"gain","GAIN",-24,12,0,1," dB",1},
 {"f1","Low Freq",20,500,100,1," Hz",0}, {"g1","Low Gain",-12,12,0,1," dB",1}, {"f2","Mid Freq",200,5000,1000,1," Hz",0},
 {"g2","Mid Gain",-12,12,0,1," dB",1}, {"f3","High Freq",2000,18000,10000,1," Hz",0}, {"g3","High Gain",-12,12,0,1," dB",1} };

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < NUM; ++i) {
        const auto& d = info[i];
        const juce::ParameterID id { d.id, 1 };
        if (i == MODE) layout.add(std::make_unique<juce::AudioParameterChoice>(id, d.name, juce::StringArray { "Hall", "Room", "Plate", "Atmosphere" }, 0));
        else if (i == EARLY_ON || i == DIFF_ON || i == MOD_ON) layout.add(std::make_unique<juce::AudioParameterBool>(id, d.name, true));
        else {
            juce::NormalisableRange<float> r(d.lo, d.hi);
            if (i == F1 || i == F2 || i == F3 || i == RATE) r.setSkewForCentre(std::sqrt(d.lo * d.hi));
            layout.add(std::make_unique<juce::AudioParameterFloat>(id, d.name, r, d.def));
        }
    }
    return layout;
}

class AetherProcessor : public juce::AudioProcessor {
public:
    AetherProcessor() : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
        state(*this, nullptr, "AETHER", makeLayout()) {
        for (int i = 0; i < NUM; ++i) raw[i] = state.getRawParameterValue(info[i].id);
    }
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
        const auto mono = juce::AudioChannelSet::mono(), st = juce::AudioChannelSet::stereo();
        return (in == mono || in == st) && (out == st || (out == mono && in == mono));
    }
    void prepareToPlay(double rate, int) override { engine.prepare(rate); tmp.setSize(1, 16384); }
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals noDenormals;
        float p[NUM];
        for (int i = 0; i < NUM; ++i) p[i] = raw[i]->load() * info[i].mul;
        const int n = buf.getNumSamples();
        if (getTotalNumOutputChannels() > 1) {
            if (getTotalNumInputChannels() == 1) buf.copyFrom(1, 0, buf, 0, 0, n);
            engine.process(buf.getWritePointer(0), buf.getWritePointer(1), n, p);
        } else {
            tmp.setSize(1, n, false, false, true);
            tmp.copyFrom(0, 0, buf, 0, 0, n);
            engine.process(buf.getWritePointer(0), tmp.getWritePointer(0), n, p);
            buf.addFrom(0, 0, tmp, 0, 0, n);
            buf.applyGain(0.5f);
        }
        for (int c = 0; c < 2; ++c)
            peak[c] = std::max(peak[c].load(), buf.getMagnitude(std::min(c, buf.getNumChannels() - 1), 0, n));
    }
    std::atomic<float> peak[2] { 0.0f, 0.0f };
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "AETHER"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& dest) override {
        if (auto xml = state.copyState().createXml()) copyXmlToBinary(*xml, dest);
    }
    void setStateInformation(const void* data, int size) override {
        if (auto xml = getXmlFromBinary(data, size))
            if (xml->hasTagName(state.state.getType()))
                state.replaceState(juce::ValueTree::fromXml(*xml));
    }
    juce::AudioProcessorValueTreeState state;
private:
    std::atomic<float>* raw[NUM] {};
    Engine engine;
    juce::AudioBuffer<float> tmp;
};

#include "Editor.h"

juce::AudioProcessorEditor* AetherProcessor::createEditor() { return new AetherEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AetherProcessor(); }
