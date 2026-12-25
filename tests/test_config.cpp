#include "minicz/config.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstring>

int main() {
    minicz::RuntimeConfig config;
    const char ini[] =
        "# MiniDexed-compatible root INI\n"
        "SoundDevice=i2s\n"
        "SampleRate=44100\n"
        "ChunkSize=512\n"
        "MIDIBaudRate=31250\n"
        "DINUARTDevice=1\n"
        "MIDIChannel=5\n"
        "MasterVolume=96\n"
        "ChannelsSwapped=1\n"
        "DACI2CAddress=0x27\n"
        "MIDIInputEnabled=0\n"
        "SysExEnabled=yes\n"
        "ToneBankEnabled=0\n"
        "ChorusEnabled=1\n"
        "ChorusRate=80\n"
        "ChorusDepth=100\n"
        "ChorusMix=64\n"
        "PerformanceMode=keysplit\n"
        "PerformanceTone2=7\n"
        "SplitPoint=36\n"
        "Tone1Level=12\n"
        "Tone2Level=9\n"
        "Tone1Enabled=yes\n"
        "Tone2Enabled=0\n"
        "AfterTouchModDepth=73\n"
        "AfterTouchAmpRange=12\n"
        "PitchBendRange=7\n"
        "PortamentoEnabled=1\n"
        "PortamentoTime=42\n"
        "PortamentoSweep=yes\n"
        "GlideEnabled=0\n"
        "UpperPortamentoEnabled=0\n"
        "UpperGlideEnabled=1\n"
        "GlideNote=-7\n"
        "GlideTime=18\n"
        "LowerSustainEnabled=no\n"
        "UpperSustainEnabled=yes\n"
        "OperationMemoryEnabled=1\n"
        "OperationMemorySlot=12\n"
        "OperationMemoryWrite=yes\n"
        "OperationMemoryProgramChange=no\n"
        "LCDEnabled=1\n"
        "I2CDevice=1\n"
        "LCDI2CAddress=0x3F\n"
        "LCDColumns=20\n"
        "LCDRows=4\n"
        "EncoderPinA=17\n"
        "EncoderPinB=27\n"
        "EncoderButtonPin=22\n"
        "[Display]\n";
    assert(minicz::parseRuntimeConfig(ini, std::strlen(ini), config));
    assert(config.audioDevice == minicz::AudioDevice::I2S);
    assert(config.sampleRate == 44100);
    assert(config.chunkSize == 512);
    assert(config.midiBaudRate == 31250);
    assert(config.dinUartDevice == 1);
    assert(config.midiChannel == 5);
    assert(config.masterVolume == 96);
    assert(config.channelsSwapped);
    assert(config.dacI2cAddress == 0x27);
    assert(!config.midiInputEnabled);
    assert(config.sysexEnabled);
    assert(!config.toneBankEnabled);
    assert(config.chorusEnabled);
    assert(config.chorusRate == 80 && config.chorusDepth == 100 && config.chorusMix == 64);
    assert(config.performanceMode == 2u && config.performanceTone2 == 7u);
    assert(config.splitPoint == 36u && config.tone1Level == 12u && config.tone2Level == 9u);
    assert(config.tone1Enabled && !config.tone2Enabled);
    assert(config.afterTouchModDepth == 73u && config.afterTouchAmpRange == 12u);
    assert(config.pitchBendRange == 7u);
    assert(config.portamentoEnabled && config.portamentoTime == 42u && config.portamentoSweep);
    assert(!config.glideEnabled && config.glideNote == -7 && config.glideTime == 18u);
    assert(!config.upperPortamentoEnabled && config.upperGlideEnabled);
    assert(!config.lowerSustainEnabled && config.upperSustainEnabled);
    assert(config.operationMemoryEnabled && config.operationMemorySlot == 12u && config.operationMemoryWrite);
    assert(!config.operationMemoryProgramChange);
    assert(config.lcdEnabled);
    assert(config.i2cDevice == 1);
    assert(config.lcdI2cAddress == 0x3F);
    assert(config.lcdColumns == 20 && config.lcdRows == 4);
    assert(config.encoderPinA == 17 && config.encoderPinB == 27 && config.encoderButtonPin == 22);

    const char invalid[] = "MIDIChannel=17\nMasterVolume=200\nSampleRate=22050\nLCDRows=1\nChorusRate=200\nSplitPoint=61\nPerformanceMode=invalid\nPerformanceTone2=65\nTone1Level=0\nAfterTouchModDepth=100\nAfterTouchAmpRange=16\nPitchBendRange=13\nOperationMemorySlot=65\n";
    assert(!minicz::parseRuntimeConfig(invalid, std::strlen(invalid), config));
    assert(config.midiChannel == 5);
    assert(config.masterVolume == 96);
    assert(config.sampleRate == 44100);
    assert(config.lcdRows == 4);
    assert(config.performanceMode == 2u && config.performanceTone2 == 7u);
    assert(config.tone1Level == 12u);
    assert(config.afterTouchModDepth == 73u && config.afterTouchAmpRange == 12u);
    assert(config.pitchBendRange == 7u);
    assert(config.operationMemorySlot == 12u);

    char oversized[256];
    std::memset(oversized, 'x', sizeof(oversized));
    oversized[sizeof(oversized) - 1] = '\n';
    assert(!minicz::parseRuntimeConfig(oversized, sizeof(oversized), config));

    minicz::RuntimeConfig defaults;
    assert(defaults.audioDevice == minicz::AudioDevice::Pwm);
    assert(defaults.sampleRate == 48000);
    assert(defaults.chunkSize == 256);
    assert(defaults.midiChannel == 0);
    assert(defaults.masterVolume == 64);
    assert(defaults.toneBankEnabled);
    assert(!defaults.chorusEnabled);
    assert(defaults.chorusRate == 34 && defaults.chorusDepth == 64 && defaults.chorusMix == 45);
    assert(defaults.performanceMode == 0u && defaults.performanceTone2 == 2u);
    assert(defaults.splitPoint == 24u && defaults.tone1Level == 15u && defaults.tone2Level == 15u);
    assert(defaults.tone1Enabled && defaults.tone2Enabled);
    assert(defaults.afterTouchModDepth == 50u && defaults.afterTouchAmpRange == 0u);
    assert(defaults.pitchBendRange == 3u);
    assert(!defaults.portamentoEnabled && defaults.portamentoTime == 30u && !defaults.portamentoSweep);
    assert(!defaults.glideEnabled && defaults.glideNote == -2 && defaults.glideTime == 30u);
    assert(!defaults.upperPortamentoEnabled && !defaults.upperGlideEnabled);
    assert(defaults.lowerSustainEnabled && defaults.upperSustainEnabled);
    assert(defaults.operationMemoryEnabled && defaults.operationMemorySlot == 1u);
    assert(!defaults.operationMemoryWrite && defaults.operationMemoryProgramChange);
    assert(!defaults.lcdEnabled);
    assert(defaults.i2cDevice == 1);
    assert(defaults.lcdI2cAddress == 0x27);
    assert(defaults.lcdColumns == 16 && defaults.lcdRows == 2);
    assert(!defaults.channelsSwapped);
    assert(defaults.dacI2cAddress == 0);
    return 0;
}
