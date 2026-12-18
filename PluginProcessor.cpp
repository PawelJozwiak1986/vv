#include "PluginProcessor.h"

#include <cmath>

using juce::AudioParameterFloat;
using juce::AudioParameterInt;
using juce::NormalisableRange;
using juce::ParameterID;

juce::AudioProcessorValueTreeState::ParameterLayout ShredderProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "grain", 1 }, "Grain length (ms)",
                                                        NormalisableRange<float> (20.0f, 250.0f, 1.0f), 80.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lengthRandom", 1 }, "Length random",
                                                        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "scatter", 1 }, "Scatter (ms)",
                                                        NormalisableRange<float> (0.0f, 500.0f, 1.0f), 150.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "dropout", 1 }, "Dropout",
                                                        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.3f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "reverse", 1 }, "Reverse chance",
                                                        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.25f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "repeat", 1 }, "Repeat chance",
                                                        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.2f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "pitch", 1 }, "Pitch jitter (semitones)",
                                                        NormalisableRange<float> (0.0f, 12.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
                                                        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f));
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "seed", 1 }, "Seed", 0, 9999, 1));

    return { p.begin(), p.end() };
}

ShredderProcessor::ShredderProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool ShredderProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void ShredderProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    ringSize = (int) (3.0 * sampleRate);
    ring.setSize (2, ringSize);
    ring.clear();
    writeCount = 0;
    for (auto& g : grains)
        g = {};
    samplesToNextGrain = 0;
    haveLastSource = false;
    dryDelaySamples = (int) (dryDelaySeconds * sampleRate);
    lastSeed = -1;
    setLatencySamples (dryDelaySamples);
}

float ShredderProcessor::readRing (int channel, double position) const
{
    const auto i0 = (juce::int64) std::floor (position);
    const float frac = (float) (position - (double) i0);

    auto wrap = [this] (juce::int64 i)
    {
        int m = (int) (i % ringSize);
        return m < 0 ? m + ringSize : m;
    };

    const float* d = ring.getReadPointer (channel);
    const float a = d[wrap (i0)];
    const float b = d[wrap (i0 + 1)];
    return a + frac * (b - a);
}

void ShredderProcessor::spawnGrain()
{
    const float lenMs = juce::jlimit (5.0f, 400.0f,
                                      pGrainMs * (1.0f + pLengthRandom * 0.8f * (rng.nextFloat() * 2.0f - 1.0f)));
    const int len = juce::jmax (64, (int) (lenMs * 0.001 * sampleRate));

    const bool drop = rng.nextFloat() < pDropout;
    const bool repeat = haveLastSource && rng.nextFloat() < pRepeat;
    const bool rev = rng.nextFloat() < pReverse;
    const double ratio = std::pow (2.0, (rng.nextFloat() * 2.0f - 1.0f) * pPitch / 12.0);

    // lag = how far in the past the grain starts reading. It must be at least
    // the grain length so a forward grain never overtakes the write head.
    const juce::int64 minLag = (juce::int64) len * 2 + 4;
    const juce::int64 maxLag = (juce::int64) ringSize - ((juce::int64) len * 2 + 8);

    juce::int64 lag;
    if (repeat)
        lag = writeCount - lastSource;
    else
        lag = minLag + (juce::int64) (rng.nextFloat() * pScatterMs * 0.001 * sampleRate);

    lag = juce::jlimit (minLag, juce::jmax (minLag, maxLag), lag);
    const juce::int64 source = writeCount - lag;

    // find a free slot, otherwise steal the oldest grain
    int slot = 0;
    int oldest = -1;
    bool found = false;
    for (int i = 0; i < maxGrains; ++i)
    {
        if (! grains[(size_t) i].active)
        {
            slot = i;
            found = true;
            break;
        }
        if (grains[(size_t) i].age > oldest)
        {
            oldest = grains[(size_t) i].age;
            slot = i;
        }
    }
    juce::ignoreUnused (found);

    auto& g = grains[(size_t) slot];
    g.active = true;
    g.pos = (double) source;
    g.rate = ratio;
    g.length = len;
    g.age = 0;
    g.reverse = rev;
    g.gain = drop ? 0.0f : 1.0f;

    lastSource = source;
    haveLastSource = true;
    samplesToNextGrain = juce::jmax (1, len / 2); // 50% overlap with Hann windows
}

void ShredderProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();
    if (numCh == 0 || ringSize == 0)
        return;

    pGrainMs = apvts.getRawParameterValue ("grain")->load();
    pLengthRandom = apvts.getRawParameterValue ("lengthRandom")->load();
    pScatterMs = apvts.getRawParameterValue ("scatter")->load();
    pDropout = apvts.getRawParameterValue ("dropout")->load();
    pReverse = apvts.getRawParameterValue ("reverse")->load();
    pRepeat = apvts.getRawParameterValue ("repeat")->load();
    pPitch = apvts.getRawParameterValue ("pitch")->load();
    const float mix = apvts.getRawParameterValue ("mix")->load();
    const int seed = (int) apvts.getRawParameterValue ("seed")->load();

    if (seed != lastSeed)
    {
        rng.setSeed (seed);
        lastSeed = seed;
    }

    for (int n = 0; n < numSamples; ++n)
    {
        // 1. record input
        const int w = (int) (writeCount % ringSize);
        for (int ch = 0; ch < numCh; ++ch)
            ring.setSample (ch, w, buffer.getSample (ch, n));

        // 2. schedule grains
        if (--samplesToNextGrain <= 0)
            spawnGrain();

        // 3. sum active grains
        float wet[2] = { 0.0f, 0.0f };
        for (auto& g : grains)
        {
            if (! g.active)
                continue;

            const float phase = (float) g.age / (float) g.length;
            const float window = 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi * phase));
            const double p = g.reverse ? g.pos - g.rate * g.age : g.pos + g.rate * g.age;

            if (g.gain > 0.0f)
                for (int ch = 0; ch < numCh; ++ch)
                    wet[ch] += readRing (ch, p) * window * g.gain;

            if (++g.age >= g.length)
                g.active = false;
        }

        // 4. dry (delayed to match reported latency) / wet mix
        for (int ch = 0; ch < numCh; ++ch)
        {
            const float dry = readRing (ch, (double) (writeCount - dryDelaySamples));
            buffer.setSample (ch, n, dry * (1.0f - mix) + wet[ch] * mix);
        }

        ++writeCount;
    }
}

juce::AudioProcessorEditor* ShredderProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

void ShredderProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ShredderProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ShredderProcessor();
}
