#define _USE_MATH_DEFINES
#include "audio.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>

#define MINIAUDIO_IMPLEMENTATION
#include "libs/miniaudio.h"

namespace audio {
namespace {
ma_engine engine;
std::unique_ptr<ma_sound> track;
float length = 0;
int volumePercent = 100;
std::atomic<int> samples[sampleCount];
std::atomic<unsigned> cursor(0);

void clearSamples() {
  for (auto &sample : samples)
    sample.store(0, std::memory_order_relaxed);
  cursor.store(0, std::memory_order_release);
}

void capture(void *, float *frames, ma_uint64 count) {
  unsigned next = cursor.load(std::memory_order_relaxed);
  for (ma_uint64 i = 0; i < count; i += 8) {
    float sample = (frames[2 * i] + frames[2 * i + 1]) * 0.5f;
    sample = std::max(-1.0f, std::min(1.0f, sample));
    samples[next % sampleCount].store(int(sample * 32767.0f),
                                      std::memory_order_relaxed);
    ++next;
  }
  cursor.store(next, std::memory_order_release);
}
}

bool initialize() {
  for (auto &sample : samples)
    std::atomic_init(&sample, 0);
  cursor.store(0, std::memory_order_release);
  ma_engine_config config = ma_engine_config_init();
  config.channels = 2;
  config.onProcess = capture;
  return ma_engine_init(&config, &engine) == MA_SUCCESS;
}

void shutdown() {
  if (track) {
    ma_sound_uninit(track.get());
    track.reset();
  }
  ma_engine_uninit(&engine);
}

bool open(const std::wstring &path) {
  std::unique_ptr<ma_sound> next(new ma_sound);
  unsigned flags = MA_SOUND_FLAG_STREAM | MA_SOUND_FLAG_NO_SPATIALIZATION;
  if (ma_sound_init_from_file_w(&engine, path.c_str(), flags, nullptr, nullptr,
                                next.get()) != MA_SUCCESS)
    return false;

  ma_sound_set_volume(next.get(), volumePercent / 100.0f);
  bool resumePrevious = playing();
  if (resumePrevious)
    ma_sound_stop(track.get());
  if (ma_sound_start(next.get()) != MA_SUCCESS) {
    if (resumePrevious)
      ma_sound_start(track.get());
    ma_sound_uninit(next.get());
    return false;
  }
  if (track)
    ma_sound_uninit(track.get());
  track = std::move(next);
  clearSamples();
  length = 0;
  ma_sound_get_length_in_seconds(track.get(), &length);
  return true;
}

bool hasTrack() { return track != nullptr; }

bool playing() { return track && ma_sound_is_playing(track.get()); }

bool finished() { return track && ma_sound_at_end(track.get()) != 0; }

void togglePlayback() {
  if (!track)
    return;
  if (playing())
    ma_sound_stop(track.get());
  else
    ma_sound_start(track.get());
}

void restart() {
  if (!track)
    return;
  clearSamples();
  ma_sound_seek_to_pcm_frame(track.get(), 0);
  ma_sound_start(track.get());
}

void seek(float fraction) {
  if (!track || length <= 0)
    return;
  float clamped = std::max(0.0f, std::min(fraction, 1.0f));
  bool wasAtEnd = ma_sound_at_end(track.get()) != 0;
  ma_sound_seek_to_second(track.get(), length * clamped);
  if (wasAtEnd && clamped < 1.0f)
    ma_sound_start(track.get());
}

void seekSeconds(float seconds) {
  if (!track || length <= 0)
    return;
  seek(seconds / length);
}

float position() {
  if (!track)
    return 0;
  if (ma_sound_at_end(track.get()))
    return length;
  float seconds = 0;
  ma_sound_get_cursor_in_seconds(track.get(), &seconds);
  return seconds;
}

float duration() { return length; }

void setVolume(int percent) {
  volumePercent = std::max(0, std::min(percent, 100));
  if (track)
    ma_sound_set_volume(track.get(), volumePercent / 100.0f);
}

int volume() { return volumePercent; }

Waveform waveform() {
  Waveform result;
  size_t start = cursor.load(std::memory_order_acquire) % result.size();
  for (size_t i = 0; i < result.size(); ++i)
    result[i] =
        samples[(start + i) % result.size()].load(std::memory_order_relaxed) /
        32767.0f;
  return result;
}

Spectrum spectrum() {
  Spectrum bands = {};
  if (!playing())
    return bands;

  const size_t N = 256;
  static float hann[N];
  static float coeffs[bandCount];
  static bool ready = false;
  if (!ready) {
    for (size_t i = 0; i < N; ++i)
      hann[i] = 0.5f * (1.0f - std::cos(2.0f * float(M_PI) * i / (N - 1)));
    const float fMin = 0.012f;
    const float fMax = 0.44f;
    for (unsigned b = 0; b < bandCount; ++b) {
      float t = float(b) / float(bandCount - 1);
      float freq = fMin * std::pow(fMax / fMin, t);
      coeffs[b] = 2.0f * std::cos(2.0f * float(M_PI) * freq);
    }
    ready = true;
  }

  float windowed[N];
  unsigned cur = cursor.load(std::memory_order_acquire);
  size_t base = (cur + sampleCount - N) % sampleCount;
  for (size_t i = 0; i < N; ++i) {
    float s =
        samples[(base + i) % sampleCount].load(std::memory_order_relaxed) /
        32767.0f;
    windowed[i] = s * hann[i];
  }

  for (unsigned b = 0; b < bandCount; ++b) {
    float c = coeffs[b];
    float s1 = 0.0f, s2 = 0.0f;
    for (size_t i = 0; i < N; ++i) {
      float s0 = windowed[i] + c * s1 - s2;
      s2 = s1;
      s1 = s0;
    }
    float power = s1 * s1 + s2 * s2 - c * s1 * s2;
    if (power < 0.0f)
      power = 0.0f;
    float mag = std::sqrt(power) / (N * 0.22f);
    float tilt = 1.0f + 1.6f * (float(b) / float(bandCount - 1));
    bands[b] = std::min(1.0f, std::sqrt(mag * tilt));
  }
  return bands;
}
}
