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

static std::vector<float> render(int channels, int capacity)
{
    std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
    processor->setPlayConfigDetails(channels, channels, 48000, capacity);
    processor->prepareToPlay(48000, capacity);
    std::vector<float> output;
    for (int block = 0; block < 160; ++block)
    {
        if (block % 32 == 0)
            setParameter(*processor, "engine", (block / 32) % 4);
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
                buffer.setSample(ch, ch, 0.5f);
        juce::MidiBuffer midi;
        if (block == 3)
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 10);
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

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    std::ofstream reference;
    if (argc == 2)
    {
        reference.exceptions(std::ios::failbit | std::ios::badbit);
        reference.open(argv[1], std::ios::binary);
    }
    for (int channels : { 1, 2 })
    {
        const auto expected = render(channels, 513);
        if (argc == 2)
            reference.write(reinterpret_cast<const char*>(expected.data()), expected.size() * sizeof(float));
        else if (expected != render(channels, 64))
        {
            std::cerr << "Block splitting changed output for " << channels << " channels\n";
            return 1;
        }
    }
}
