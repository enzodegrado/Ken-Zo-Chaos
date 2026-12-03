#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <vector>

struct KzBender
{
    float target = 0.0f;
    float value = 0.0f;
    int countdown = 1;
};

class KenZoChaosProcessor : public juce::AudioProcessor
{
public:
    KenZoChaosProcessor();
    ~KenZoChaosProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Ken-Zo Chaos"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Nivel del LED (0 = apagado, 1 = efecto activo)
    std::atomic<float> ledLevel { 0.0f };

private:
    std::atomic<float>* panicParam  = nullptr;
    std::atomic<float>* chaosParam  = nullptr;
    std::atomic<float>* speedParam  = nullptr;
    std::atomic<float>* glideParam  = nullptr;
    std::atomic<float>* gritParam   = nullptr;
    std::atomic<float>* blendParam  = nullptr;
    std::atomic<float>* outputParam = nullptr;
    std::atomic<float>* oct1Param   = nullptr;
    std::atomic<float>* oct2Param   = nullptr;

    double currentSampleRate = 44100.0;

    std::array<std::vector<float>, 2> delayBuf;
    int   bufSize = 0;
    int   writePos = 0;
    float phase = 0.0f;
    float curSt = 0.0f;
    float engSm = 0.0f;
    float fmPhase = 0.0f;
    KzBender panicB, chaosB;
    juce::Random rng;

    // Estat intern del motor de brutícia: soroll, crackles i feedback.
    std::array<float, 2> feedbackState { 0.0f, 0.0f };
    std::array<float, 2> previousNoise { 0.0f, 0.0f };
    float crackleEnvelope = 0.0f;
    int crackleCountdown = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KenZoChaosProcessor)
};
