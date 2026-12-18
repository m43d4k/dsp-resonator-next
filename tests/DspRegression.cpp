#include <juce_audio_processors/juce_audio_processors.h>
#include <fstream>
#include <iostream>

static void setParameter(juce::AudioProcessor& processor, const juce::String& id, float value)
{
    for (auto* parameter : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter))
            if (ranged->paramID == id)
            {
                ranged->setValueNotifyingHost(ranged->convertTo0to1(value));
                return;
            }
    throw std::runtime_error("Unknown parameter " + id.toStdString());
}

static const juce::String prefixes[] = { "", "nat_", "crs_", "drk_" };

static std::vector<float> render(int inputs, int channels, int capacity, bool identical = false, bool all = false)
{
    std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
    processor->setPlayConfigDetails(inputs, channels, 48000, capacity);
    processor->prepareToPlay(48000, capacity);
    std::vector<float> output;
    for (int block = 0; block < 160; ++block)
    {
        const int engine = (block / 32) % 4;
        if (block % 32 == 0)
            setParameter(*processor, "engine", engine);
        const auto& prefix = prefixes[engine];
        if (all && block % 32 == 0)
            for (int i = 3; i <= 7; ++i)
                setParameter(*processor, prefix + "res" + juce::String(i) + "_enabled", 1);
        switch (block % 32)
        {
            case 1: setParameter(*processor, prefix + "res2_enabled", 1); break;
            case 2: setParameter(*processor, prefix + "res2_pan", 37); break;
            case 4: setParameter(*processor, prefix + "res1_fine", 20); break;
            case 6: setParameter(*processor, prefix + "decay", 62); break;
            case 8: setParameter(*processor, prefix + "color", 27); break;
            case 10: setParameter(*processor, prefix + "mode", 1); break;
            case 12: setParameter(*processor, prefix + "const_mode", 1); break;
            case 14: setParameter(*processor, prefix + "per_res_mode", 1); break;
            case 16: setParameter(*processor, prefix + "res2_decay", 80); break;
            case 18: setParameter(*processor, prefix + "res2_enabled", 0); break;
            case 19: setParameter(*processor, prefix + "res2_pitch", 7); break;
            case 20: setParameter(*processor, prefix + "res2_enabled", 1); break;
            case 22: setParameter(*processor, prefix + "filter_enabled", 1); break;
            case 24: setParameter(*processor, prefix + "filter_freq", 720); break;
            case 26: setParameter(*processor, prefix + "filter_type", 1); break;
            case 28: setParameter(*processor, prefix + "res1_gain", -4); break;
        }
        if (block == 72)
            setParameter(*processor, "crs_oversample_2x", 1);
        if (block == 40 || block == 80)
        {
            setParameter(*processor, "nat_res1_gain", -6);
            setParameter(*processor, "crs_res1_gain", -3);
        }

        const int size = block % 2 == 0 ? 513 : 97;
        juce::AudioBuffer<float> buffer(channels, size);
        buffer.clear();
        for (int ch = 0; ch < channels; ++ch)
            if (block % 4 == 0)
                buffer.setSample(ch, identical ? 0 : ch, 0.5f);
        juce::MidiBuffer midi;
        if (block == 3)
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 10);
        if (block == 15)
            midi.addEvent(juce::MidiMessage::noteOff(1, 60), 10);
        processor->processBlock(buffer, midi);
        for (int ch = 0; ch < channels; ++ch)
        {
            const auto* data = buffer.getReadPointer(ch);
            output.insert(output.end(), data, data + size);
        }
    }
    processor->releaseResources();
    return output;
}

static std::vector<float> renderAfterRateChange(int engine, bool warmUp)
{
    std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
    setParameter(*processor, "engine", engine);
    setParameter(*processor, engine == 0 ? "filter_enabled" : "drk_filter_enabled", 1);
    juce::AudioBuffer<float> buffer(2, 1024);
    juce::MidiBuffer midi;
    auto renderImpulse = [&](double rate)
    {
        processor->setPlayConfigDetails(2, 2, rate, buffer.getNumSamples());
        processor->prepareToPlay(rate, buffer.getNumSamples());
        buffer.clear();
        buffer.setSample(0, 0, 0.5f);
        processor->processBlock(buffer, midi);
        processor->releaseResources();
    };
    if (warmUp) renderImpulse(48000);
    renderImpulse(44100);
    const auto* samples = buffer.getReadPointer(0);
    return { samples, samples + buffer.getNumSamples() };
}

static void checkRouting(int engine)
{
    const juce::String prefix = prefixes[engine];
    auto check = [engine](bool ok, const char* message)
    {
        if (!ok)
            throw std::runtime_error("Engine " + std::to_string(engine) + " " + message);
    };

    enum class Tuning { initial, midi, manual };
    constexpr int all = 127;
    auto impulse = [&](int outputs, int mask, int pan = 0, int width = 100,
                       Tuning tuning = Tuning::initial, int mix = 100, bool wetOnly = false)
    {
        std::unique_ptr<juce::AudioProcessor> p(createPluginFilter());
        p->setPlayConfigDetails(1, outputs, 48000, 513);
        check(p->getTotalNumInputChannels() == 1 && p->getTotalNumOutputChannels() == outputs,
              "mono layout rejected");
        setParameter(*p, "engine", engine);
        setParameter(*p, "drywet", mix);
        setParameter(*p, "wet_only", wetOnly);
        setParameter(*p, prefix + "width", width);
        juce::MidiBuffer midi;
        for (int i = 0; i < 7; ++i)
        {
            const auto id = prefix + "res" + juce::String(i + 1);
            setParameter(*p, id + "_enabled", (mask >> i) & 1);
            setParameter(*p, id + "_pan", pan);
            if (tuning == Tuning::initial) continue;

            // Different gains make a swap of two otherwise identical voices audible.
            setParameter(*p, id + "_gain", -2 * i);
            if (tuning == Tuning::midi)
                midi.addEvent(juce::MidiMessage::noteOn(1, 55 + i * 2, 0.8f), i);
            else
                setParameter(*p, id + (i == 0 ? "_note" : "_pitch"), i == 0 ? 55 : i * 2);
        }
        p->prepareToPlay(48000, 513);
        juce::AudioBuffer<float> buffer(outputs, 4096);
        buffer.clear();
        buffer.setSample(0, 0, 0.5f);
        if (outputs == 2) buffer.setSample(1, 1, -0.75f);
        p->processBlock(buffer, midi);
        p->releaseResources();
        return buffer;
    };
    auto equal = [](const auto& a, int x, const auto& b, int y)
    {
        const auto* data = a.getReadPointer(x);
        return std::equal(data, data + a.getNumSamples(), b.getReadPointer(y));
    };
    auto peak = [](const auto& b, int ch) { return b.getMagnitude(ch, 0, b.getNumSamples()); };

    for (int i = 0; i < 7; ++i)
    {
        const auto mono = impulse(1, 1 << i, -100, 0);
        check(peak(mono, 0) > 0 && equal(mono, 0, impulse(1, 1 << i, 100), 0), "mono Pan/Width");
        const auto left = impulse(2, 1 << i, -100);
        const auto right = impulse(2, 1 << i, 100);
        check(peak(left, 0) > 0 && peak(left, 1) == 0 && peak(right, 0) == 0
              && std::abs(peak(left, 0) - peak(right, 1)) < 1.0e-5f, "stereo Pan");
        check(std::abs(peak(mono, 0) - peak(left, 0) * (i == 0 ? 1.0f : 0.5f)) < 1.0e-5f, "mono gain");
    }

    const auto narrow = impulse(2, all - 1, 100, 0);
    check(peak(narrow, 0) > 0 && equal(narrow, 0, narrow, 1), "Width zero");
    const auto first = impulse(2, 1, 100, 0);
    check(peak(first, 0) == 0 && equal(first, 1, impulse(2, 1, 100), 1), "Width affected I");
    for (int outputs : { 1, 2 })
    {
        const auto midi = impulse(outputs, all, 33, 100, Tuning::midi);
        const auto manual = impulse(outputs, all, 33, 100, Tuning::manual);
        for (int ch = 0; ch < outputs; ++ch)
            check(peak(midi, ch) > 0 && equal(midi, ch, manual, ch), "MIDI tuning");
    }

    juce::ScopedNoDenormals noDenormals;
    const auto half = impulse(2, 1, 100, 0, Tuning::initial, 50);
    for (int ch = 0; ch < 2; ++ch)
        for (int t = 0; t < half.getNumSamples(); ++t)
            check(half.getSample(ch, t) == (t == 0 ? 0.25f : 0.0f) + 0.5f * first.getSample(ch, t),
                  "Dry/Wet midpoint");

    const auto dry = impulse(2, all, 0, 100, Tuning::initial, 0);
    const auto silent = impulse(2, all, 0, 100, Tuning::initial, 0, true);
    for (int ch = 0; ch < 2; ++ch)
        check(dry.getSample(ch, 0) == 0.5f && dry.getMagnitude(ch, 1, 4095) == 0
              && peak(silent, ch) == 0, "Dry/Wet zero");

    const auto one = peak(impulse(1, 1), 0);
    const auto seven = peak(impulse(1, all), 0);
    std::cout << "Engine " << engine << " mono peaks I / all " << one << " / " << seven << "\n";
    check(std::abs(seven / one - 4.0f) < 0.001f, "mono sum");
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    for (int engine = 0; engine < 4; ++engine)
        checkRouting(engine);
    if (render(2, 2, 513, true, true) != render(1, 2, 64, true, true))
        throw std::runtime_error("Mono expansion differs from identical stereo");
    for (int engine : { 0, 3 })
        if (renderAfterRateChange(engine, true) != renderAfterRateChange(engine, false))
        {
            std::cerr << "Stale coefficients after sample rate change for engine " << engine << "\n";
            return 1;
        }
    if (render(2, 2, 513, false, true) != render(2, 2, 64, false, true))
        throw std::runtime_error("Stereo block splitting changed seven-voice output");
    std::ofstream reference;
    if (argc == 2)
    {
        reference.exceptions(std::ios::failbit | std::ios::badbit);
        reference.open(argv[1], std::ios::binary);
    }
    for (int channels : { 1, 2 })
    {
        const auto expected = render(channels, channels, 513);
        if (argc == 2)
            reference.write(reinterpret_cast<const char*>(expected.data()), expected.size() * sizeof(float));
        else if (expected != render(channels, channels, 64))
        {
            std::cerr << "Block splitting changed output for " << channels << " channels\n";
            return 1;
        }
    }
}
