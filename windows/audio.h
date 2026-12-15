#pragma once

#include <array>
#include <string>

namespace audio {
constexpr unsigned sampleCount = 1024;
constexpr unsigned bandCount = 28;
using Waveform = std::array<float, sampleCount>;
using Spectrum = std::array<float, bandCount>;

bool initialize();
void shutdown();
bool open(const std::wstring &path);
bool hasTrack();
bool playing();
bool finished();
void togglePlayback();
void restart();
void seek(float fraction);
void seekSeconds(float seconds);
float position();
float duration();
void setVolume(int percent);
int volume();
Waveform waveform();
Spectrum spectrum();
}
