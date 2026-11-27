#pragma once
// Perde audio processor: parameters, presets, MIDI, latency reporting around perde::Engine.
#include <juce_audio_processors/juce_audio_processors.h>
#include <perde/Engine.h>

#include <atomic>

#include "Parameters.h"

class PerdeAudioProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    PerdeAudioProcessor();
    ~PerdeAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Perde"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    /** The DSP engine (telemetry is popped from the GUI thread). */
    perde::Engine& engine() { return dsp; }
    /** Latency the engine currently needs (updated by the audio thread). */
    int engineLatency() const { return pendingLatency.load(); }
    /** Message thread (30 Hz timer): tells the host when the latency changed. */
    void updateHostLatency();

    juce::AudioProcessorValueTreeState apvts;

private:
    void timerCallback() override;
    void handleMidi(const juce::MidiBuffer& midi);
    void run(juce::AudioBuffer<float>& buffer, bool bypassed);

    perde::Engine dsp;
    std::atomic<int> pendingLatency{0};
    int currentProgram = 0;
    bool prepared = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PerdeAudioProcessor)
};
