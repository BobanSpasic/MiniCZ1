#include "minicz/config.h"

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
        "LCDEnabled=1\n"
        "[Display]\n"
        "LCDColumns=16\n";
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

    const char invalid[] = "MIDIChannel=17\nMasterVolume=200\nSampleRate=22050\n";
    assert(!minicz::parseRuntimeConfig(invalid, std::strlen(invalid), config));
    assert(config.midiChannel == 5);
    assert(config.masterVolume == 96);
    assert(config.sampleRate == 44100);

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
    assert(!defaults.channelsSwapped);
    assert(defaults.dacI2cAddress == 0);
    return 0;
}
