#include "PluginProcessor.h"

//#include <D2DBaseTypes.h>

#if !MIDISTRUMMER_HEADLESS
#include "PluginEditor.h"
#endif

//==============================================================================
MidiStrummerAudioProcessor::MidiStrummerAudioProcessor()
    : AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
#if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
#endif
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
      ) , parameters(*this, nullptr, juce::Identifier("ValueTreeState"),
                    {
                        std::make_unique<juce::AudioParameterFloat>("strumDelayMs", "Strum Delay Time", 0.0f, 1000.0f, 250.0f),
                        std::make_unique<juce::AudioParameterBool>("isSynced", "Sync Mode", true),
                        std::make_unique<juce::AudioParameterChoice>("timeSignatureChoice", "Time Signature", choices(), 2),
                        std::make_unique<juce::AudioParameterBool>("isTriplet", "Triplet", false),
                        std::make_unique<juce::AudioParameterBool>("isStrummingUp", "Strumming Direction", true),
                        std::make_unique<juce::AudioParameterBool>("enforceOrder", "Order Mode", false)
                    }
          )
{
    strumDelayParameter = parameters.getRawParameterValue("strumDelayMs");
    isSyncedParameter = parameters.getRawParameterValue("isSynced");
    isTripletParameter = parameters.getRawParameterValue("isTriplet");
    timeSignatureChoice = dynamic_cast<juce::AudioParameterChoice*>(parameters.getParameter("timeSignatureChoice"));
    isStrummingUpParameter = parameters.getRawParameterValue("isStrummingUp");
    enforceOrderParameter = parameters.getRawParameterValue("enforceOrder");
}

MidiStrummerAudioProcessor::~MidiStrummerAudioProcessor()
{
}

//==============================================================================
const juce::String MidiStrummerAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool MidiStrummerAudioProcessor::acceptsMidi() const
{
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool MidiStrummerAudioProcessor::producesMidi() const
{
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool MidiStrummerAudioProcessor::isMidiEffect() const
{
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

double MidiStrummerAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int MidiStrummerAudioProcessor::getNumPrograms()
{
    return 1; // NB: some hosts don't cope very well if you tell them there are 0 programs,
    // so this should be at least 1, even if you're not really implementing programs.
}

int MidiStrummerAudioProcessor::getCurrentProgram()
{
    return 0;
}

void MidiStrummerAudioProcessor::setCurrentProgram(int index)
{
    juce::ignoreUnused(index);
}

const juce::String MidiStrummerAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}

void MidiStrummerAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

//==============================================================================
void MidiStrummerAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(sampleRate, samplesPerBlock);
    processedMidi.ensureSize(65536); // the audio thread should not have to allocate
    reset();
}

void MidiStrummerAudioProcessor::releaseResources()
{
    reset();
}

void MidiStrummerAudioProcessor::reset()
{
    // The next block ends the notes that sound and forgets the ones that wait.
    endAllNotes = true;
}

bool MidiStrummerAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    // Some plugin hosts, such as certain GarageBand versions, will only
    // load plugins that support stereo bus layouts.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
#if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
#endif

    return true;
#endif
}

void MidiStrummerAudioProcessor::play(int channel, int note, juce::MidiBuffer& midi)
{
    auto& waiting = waitingNotes[channel][note];
    midi.addEvent(juce::MidiMessage::noteOn(channel + 1, note, waiting.velocity), waiting.position);
    waiting.position = -1;
    soundingNotes[channel][note] = true;
}

void MidiStrummerAudioProcessor::forgetWaiting(int channel)
{
    for (auto& waiting : waitingNotes[channel])
        waiting.position = -1;
}

void MidiStrummerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    const int numSamples = buffer.getNumSamples();
    const auto sampleRate = getSampleRate();

    juce::AudioPlayHead::PositionInfo position;
    if (auto* head = getPlayHead())
        position = head->getPosition().orFallback(juce::AudioPlayHead::PositionInfo{});

    bpm = position.getBpm().orFallback(120);
    timeSig = position.getTimeSignature().orFallback(juce::AudioPlayHead::TimeSignature{4, 4});
    hostTimeSig = timeSig;


    int strumSampleDelay = 0;
    if (isSyncedParameter->load())
    {
        int numerator =  timeSig.numerator == 0 ? 4 : timeSig.numerator;
        int denominator = timeSigList[timeSignatureChoice->getIndex()];
        strumSampleDelay = static_cast<int>(timePerBeat(juce::jmax(1, static_cast<int>(bpm)), numerator, denominator, isTripletParameter->load()) * sampleRate / 1000.0f);
    }
    else
        strumSampleDelay = static_cast<int>(*strumDelayParameter * sampleRate / 1000.0f);

    processedMidi.clear();

    if (endAllNotes.exchange(false))
    {
        for (int channel = 0; channel < 16; channel++)
        {
            forgetWaiting(channel);
            for (int note = 0; note < 128; note++)
                if (soundingNotes[channel][note])
                    processedMidi.addEvent(juce::MidiMessage::noteOff(channel + 1, note), 0);
            soundingNotes[channel].reset();
        }
    }

    int strumSampleOffset = 0;
    int eventsAhead = midiMessages.getNumEvents();

    std::bitset<128> notes;
    for (const auto metadata : midiMessages)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
            notes[msg.getNoteNumber()] = true;
    }


    bool onNoteSeen = false;


    for (const auto metadata : midiMessages)
    {
        eventsAhead--;
        const auto msg = metadata.getMessage();
        const auto originalSamplePosition = metadata.samplePosition;
        if (msg.isNoteOff())
        {
            const auto channel = msg.getChannel() - 1;
            const auto note = msg.getNoteNumber();
            auto& waiting = waitingNotes[channel][note];

            if (waiting.position >= 0 && waiting.position < originalSamplePosition)
                play(channel, note, processedMidi);

            // A note that is released before its turn is not played at all.
            const auto wasWaiting = std::exchange(waiting.position, -1) >= 0;
            if (!wasWaiting || soundingNotes[channel][note])
                processedMidi.addEvent(msg, originalSamplePosition);
            soundingNotes[channel][note] = false;
            continue;
        }

        if (!enforceOrderParameter->load() && !onNoteSeen)
        {
            onNoteSeen = true;
            if (isStrummingUpParameter->load())
                strumSampleOffset = 0;
            else
                strumSampleOffset = strumSampleDelay * (eventsAhead);
        }

        if (msg.isNoteOn())
        {
            const auto channel = msg.getChannel() - 1;
            const auto note = msg.getNoteNumber();
            auto targetSamplePosition = originalSamplePosition + strumSampleOffset;
            if (enforceOrderParameter->load())
            {
                int index = 0; // among the notes of this block, from the lowest
                for (int i = 0; i < note; i++)
                    index += notes[i];
                if (!isStrummingUpParameter->load())
                    index = static_cast<int>(notes.count()) - index - 1;
                targetSamplePosition = originalSamplePosition + index * strumSampleDelay;
            }

            auto& waiting = waitingNotes[channel][note];
            if (waiting.position >= 0 && waiting.position <= originalSamplePosition)
                play(channel, note, processedMidi);
            waiting = {targetSamplePosition, msg.getVelocity()};
        }
        else
        {
            // Everything else is not strummed, but takes a step like a note.
            if (msg.isAllNotesOff() || msg.isAllSoundOff())
            {
                forgetWaiting(msg.getChannel() - 1);
                soundingNotes[msg.getChannel() - 1].reset();
            }
            processedMidi.addEvent(msg, originalSamplePosition);
        }

        if (!enforceOrderParameter->load())
        {
            if (isStrummingUpParameter->load())
                strumSampleOffset += strumSampleDelay;
            else
                strumSampleOffset -= strumSampleDelay;
        }
    }


    for (int channel = 0; channel < 16; channel++)
    {
        for (int note = 0; note < 128; note++)
        {
            auto& waiting = waitingNotes[channel][note];
            if (waiting.position < 0)
                continue;
            if (waiting.position < numSamples)
                play(channel, note, processedMidi);
            else
                waiting.position -= numSamples;
        }
    }

    midiMessages.swapWith(processedMidi);
}

//==============================================================================
bool MidiStrummerAudioProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* MidiStrummerAudioProcessor::createEditor()
{
#if MIDISTRUMMER_HEADLESS
    return nullptr;
#else
    return new MidiStrummerAudioProcessorEditor(*this , parameters);
#endif
}



//==============================================================================
void MidiStrummerAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void MidiStrummerAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));

    if (xmlState.get() != nullptr)
        if (xmlState->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xmlState));
}

double MidiStrummerAudioProcessor::timePerBeat(int bpm, int x, int y, bool triplet = false) {
    double factor = triplet ? 2.0 / 3.0 : 1.0; // For triplet rhythm, adjust factor
    double divisor = triplet ? 2.0 : 1.0; // For triplet rhythm, use 2 BPM

    return 60000.0 / (bpm * divisor * y) * x * factor;
}

const juce::StringArray MidiStrummerAudioProcessor::choices(bool triplet)
{
    juce::StringArray choices = {};
    for (auto denumerator : timeSigList)
    {
        choices.add("1/"+juce::String(denumerator) + (triplet ? "T" : ""));
    }
    return choices;
}



//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MidiStrummerAudioProcessor();
}
