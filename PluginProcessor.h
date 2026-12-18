#pragma once

#include <array>
#include <juce_audio_processors/juce_audio_processors.h>

// Speech Shredder: cuts incoming audio into very short grains (default ~80 ms,
// shorter than a typical syllable) and replays them shuffled, dropped,
// repeated, reversed and pitch-jittered, so speech stays speech-like
// but becomes unintelligible.
class ShredderProcessor : public juce::AudioProcessor
{
public:
    ShredderProcessor();
    ~ShredderProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Speech Shredder"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct Grain
    {
        bool active = false;
        double pos = 0.0;      // absolute source position (in samples)
        double rate = 1.0;     // playback speed (pitch)
        int length = 0;
        int age = 0;
        bool reverse = false;
        float gain = 0.0f;
    };

    void spawnGrain();
    float readRing (int channel, double position) const;

    static constexpr int maxGrains = 8;
    static constexpr double dryDelaySeconds = 0.15; // also the reported latency

    std::array<Grain, maxGrains> grains;
    juce::AudioBuffer<float> ring;
    int ringSize = 0;
    juce::int64 writeCount = 0;

    double sampleRate = 44100.0;
    int samplesToNextGrain = 0;
    juce::int64 lastSource = 0;
    bool haveLastSource = false;
    int dryDelaySamples = 0;

    juce::Random rng;
    int lastSeed = -1;

    // parameter values cached once per block
    float pGrainMs = 80.0f, pLengthRandom = 0.5f, pScatterMs = 150.0f;
    float pDropout = 0.3f, pReverse = 0.25f, pRepeat = 0.2f, pPitch = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShredderProcessor)
};
