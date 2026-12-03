#include "ChaosProcessor.h"
#include "ChaosEditor.h"

static juce::AudioParameterFloatAttributes unitAttrs (const juce::String& unit, int decimals)
{
    return juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([unit, decimals] (float v, int)
                                      { return juce::String (v, decimals) + " " + unit; });
}

static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    // Todos los parametros son automatizables desde el DAW

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "panic", 1 }, "Panic",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 40.0f, unitAttrs ("%", 0)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "chaos", 1 }, "Chaos",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 40.0f, unitAttrs ("%", 0)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "speed", 1 }, "Speed",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 30.0f, unitAttrs ("%", 0)));

    // Tiempo que tarda en llegar al tono
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "glide", 1 }, "Time",
        NormalisableRange<float> (0.0f, 1000.0f, 1.0f, 0.4f), 60.0f, unitAttrs ("ms", 0)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "grit", 1 }, "Grit",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 15.0f, unitAttrs ("%", 0)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "blend", 1 }, "Blend",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, unitAttrs ("%", 0)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "output", 1 }, "Output",
        NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, unitAttrs ("dB", 1)));

    // Pedales (momentaneos o latch segun el boton LATCH)
    layout.add (std::make_unique<AudioParameterBool> (
        ParameterID { "oct1", 1 }, "Footswitch +1 Octave", false));

    layout.add (std::make_unique<AudioParameterBool> (
        ParameterID { "oct2", 1 }, "Footswitch +2 Octaves", false));

    layout.add (std::make_unique<AudioParameterBool> (
        ParameterID { "latch", 1 }, "Latch", false));

    return layout;
}

KenZoChaosProcessor::KenZoChaosProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    panicParam  = apvts.getRawParameterValue ("panic");
    chaosParam  = apvts.getRawParameterValue ("chaos");
    speedParam  = apvts.getRawParameterValue ("speed");
    glideParam  = apvts.getRawParameterValue ("glide");
    gritParam   = apvts.getRawParameterValue ("grit");
    blendParam  = apvts.getRawParameterValue ("blend");
    outputParam = apvts.getRawParameterValue ("output");
    oct1Param   = apvts.getRawParameterValue ("oct1");
    oct2Param   = apvts.getRawParameterValue ("oct2");
}

void KenZoChaosProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    bufSize = (int) (sampleRate * 0.1) + 8;

    for (auto& b : delayBuf)
        b.assign ((size_t) bufSize, 0.0f);

    writePos = 0;
    phase = 0.0f;
    curSt = 0.0f;
    engSm = 0.0f;
    fmPhase = 0.0f;
    panicB = KzBender();
    chaosB = KzBender();
}

bool KenZoChaosProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

static inline float readTap (const std::vector<float>& buf, int writePos, float delay)
{
    const int size = (int) buf.size();
    float pos = (float) writePos - delay;

    while (pos < 0.0f)
        pos += (float) size;

    int i0 = (int) pos;
    if (i0 >= size)
        i0 = size - 1;

    const float frac = pos - (float) i0;
    const int i1 = (i0 + 1 >= size) ? 0 : i0 + 1;

    return buf[(size_t) i0] * (1.0f - frac) + buf[(size_t) i1] * frac;
}

// Desplazamiento de tono aleatorio: salta a un valor nuevo cada cierto tiempo
static inline float runBender (KzBender& b, juce::Random& rng, float amount,
                               float minT, float maxT, float smoothCoef, float sr)
{
    if (--b.countdown <= 0)
    {
        b.target = (rng.nextFloat() * 2.0f - 1.0f) * amount;
        b.countdown = juce::jmax (1, (int) (sr * (minT + (maxT - minT) * rng.nextFloat())));
    }

    b.value += (b.target - b.value) * smoothCoef;
    return b.value;
}

void KenZoChaosProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn      = getTotalNumInputChannels();
    const int numOut     = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    const int numCh = juce::jmin (2, numIn, buffer.getNumChannels());
    if (numCh == 0 || bufSize == 0)
        return;

    const float sr = (float) currentSampleRate;
    const float W  = 0.04f * sr; // ventana del pitch shifter (40 ms)

    const bool f1 = oct1Param->load() > 0.5f;
    const bool f2 = oct2Param->load() > 0.5f;
    const bool pressed = f1 || f2;
    const float octTarget = f2 ? 24.0f : (f1 ? 12.0f : 0.0f);

    const float glideSec  = juce::jmax (glideParam->load() * 0.001f, 0.001f);
    const float glideCoef = std::exp (-1.0f / (glideSec * sr));
    const float engCoef   = std::exp (-1.0f / (0.005f * sr));
    const float panicSmooth = 1.0f - std::exp (-1.0f / (0.004f * sr));
    const float chaosSmooth = 1.0f - std::exp (-1.0f / (0.012f * sr));

    const float panicAmt = panicParam->load() * 0.01f * 7.0f;   // hasta +-7 semitonos
    const float chaosAmt = chaosParam->load() * 0.01f * 12.0f;  // hasta +-12 semitonos
    const float speed    = speedParam->load() * 0.01f;
    const float fmFreq   = 20.0f + 2000.0f * speed * speed;     // modulacion rapida
    const float fmDepth  = speed * 3.0f;

    const float grit     = gritParam->load() * 0.01f;
    const float drive    = 1.0f + 9.0f * grit;
    const float gritNorm = 1.0f / std::sqrt (drive);
    const float blend    = blendParam->load() * 0.01f;
    const float outGain  = juce::Decibels::decibelsToGain (outputParam->load());

    for (int i = 0; i < numSamples; ++i)
    {
        // El efecto solo suena mientras el pedal esta pisado (y mientras vuelve al tono original)
        const bool wetOn = pressed || std::abs (curSt) > 0.05f;
        engSm = engCoef * engSm + (1.0f - engCoef) * (wetOn ? 1.0f : 0.0f);

        curSt = glideCoef * curSt + (1.0f - glideCoef) * octTarget;

        const float pBend = runBender (panicB, rng, panicAmt, 0.04f, 0.20f, panicSmooth, sr);
        const float cBend = runBender (chaosB, rng, chaosAmt, 0.015f, 0.05f, chaosSmooth, sr);

        fmPhase += fmFreq / sr;
        if (fmPhase >= 1.0f)
            fmPhase -= 1.0f;
        const float fm = fmDepth * std::sin (juce::MathConstants<float>::twoPi * fmPhase);

        const float totalSt = juce::jlimit (-36.0f, 36.0f, curSt + engSm * (pBend + cBend + fm));

        const float ratio = std::exp2 (totalSt / 12.0f);
        const float inc = (1.0f - ratio) / W;

        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;
        if (phase < 0.0f)  phase += 1.0f;

        float phase2 = phase + 0.5f;
        if (phase2 >= 1.0f) phase2 -= 1.0f;

        const float d1 = phase  * W + 1.0f;
        const float d2 = phase2 * W + 1.0f;
        const float w1 = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * phase);
        const float w2 = 1.0f - w1;

        const float wetAmt = blend * engSm;

        for (int ch = 0; ch < numCh; ++ch)
        {
            float* data = buffer.getWritePointer (ch);
            auto& buf = delayBuf[(size_t) ch];

            const float in = data[i];
            buf[(size_t) writePos] = in;

            float wet = readTap (buf, writePos, d1) * w1 + readTap (buf, writePos, d2) * w2;
            wet = std::tanh (wet * drive) * gritNorm;

            data[i] = (in * (1.0f - wetAmt) + wet * wetAmt) * outGain;
        }

        if (++writePos >= bufSize)
            writePos = 0;
    }

    ledLevel.store (engSm);
}

juce::AudioProcessorEditor* KenZoChaosProcessor::createEditor()
{
    return new KenZoChaosEditor (*this);
}

void KenZoChaosProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void KenZoChaosProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KenZoChaosProcessor();
}
