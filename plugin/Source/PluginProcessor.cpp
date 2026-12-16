#include "PluginProcessor.h"
#include "PluginEditor.h"

DubProcessor::BusesProperties DubProcessor::buses()
{
   #if JucePlugin_IsSynth
    return BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true);
   #else
    return BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                            .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
   #endif
}

DubProcessor::DubProcessor() : AudioProcessor (buses()) {}

void DubProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    session.preview.prepare (sampleRate, samplesPerBlock);
}

void DubProcessor::releaseResources()
{
    session.preview.release();
}

bool DubProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
   #if JucePlugin_IsSynth
    return true;
   #else
    return layouts.getMainInputChannelSet() == out;
   #endif
}

void DubProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();

    // Outputs with no matching input start with garbage; an instrument has no input.
    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    session.preview.render (buffer, 0, buffer.getNumSamples());
}

juce::AudioProcessorEditor* DubProcessor::createEditor()
{
    return new DubEditor (*this);
}

void DubProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // Hosts may ask from any thread; the session belongs to the message thread.
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    std::unique_ptr<juce::XmlElement> xml;
    if (mm != nullptr && mm->isThisTheMessageThread())
        xml = session.toXml();
    else
        xml = juce::parseXML (session.savedState());
    if (xml != nullptr)
        copyXmlToBinary (*xml, destData);
}

void DubProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::shared_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr)
        return;
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    if (mm != nullptr && mm->isThisTheMessageThread())
        session.fromXml (*xml);
    else
        juce::MessageManager::callAsync ([weak = juce::WeakReference<dub::Session> (&session), xml]
        {
            if (auto* s = weak.get())
                s->fromXml (*xml);
        });
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DubProcessor();
}
