#pragma once

#include <array>
#include <string>

namespace audio {
constexpr unsigned sampleCount = 1024;
using Waveform = std::array<float, sampleCount>;

bool initialize();
void shutdown();
bool open(const std::wstring &path);
bool playing();
void togglePlayback();
void restart();
void seek(float fraction);
float position();
float duration();
void setVolume(int percent);
int volume();
Waveform waveform();
}
