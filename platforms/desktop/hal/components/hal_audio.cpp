/*
 * SPDX-FileCopyrightText: 2025 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "../hal_desktop.h"
#include <algorithm>
#include "hal/hal.h"
#include <cmath>
#include <diagnostics.h>
#include <SDL2/SDL.h>

static constexpr char _tag[] = "audio";

void HalDesktop::setSpeakerVolume(uint8_t volume)
{
    _current_speaker_volume = std::clamp((int)volume, 0, 100);
    APP_LOGI(_tag, "set speaker volume: %d%%", _current_speaker_volume);
}

uint8_t HalDesktop::getSpeakerVolume()
{
    return _current_speaker_volume;
}

HalDesktop::~HalDesktop()
{
    if (_audio_device) SDL_CloseAudioDevice(_audio_device);
    if (_audio_initialized) SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

void HalDesktop::audioPlay(std::vector<int16_t>& data, bool)
{
    if (!_audio_initialized) {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            APP_LOGE(_tag, "Initialize audio: %s", SDL_GetError());
            return;
        }
        _audio_initialized = true;
        SDL_AudioSpec spec{};
        spec.freq     = 48000;
        spec.format   = AUDIO_S16SYS;
        spec.channels = 2;
        spec.samples  = 4096;
        _audio_device = SDL_OpenAudioDevice(nullptr, 0, &spec, nullptr, 0);
        if (!_audio_device) {
            APP_LOGE(_tag, "Open audio: %s", SDL_GetError());
            return;
        }
        SDL_PauseAudioDevice(_audio_device, 0);
    }
    if (!_audio_device || data.empty()) return;

    // SDL copies the samples before returning and plays its own queue asynchronously.
    std::vector<int16_t> adjusted(data.size());
    const float scale = getSpeakerVolume() / 100.f;
    std::transform(data.begin(), data.end(), adjusted.begin(),
                   [scale](int16_t v) { return static_cast<int16_t>(v * scale); });
    if (SDL_QueueAudio(_audio_device, adjusted.data(), adjusted.size() * sizeof(int16_t)) < 0) {
        APP_LOGE(_tag, "Queue audio: %s", SDL_GetError());
    }
}

void HalDesktop::audioRecord(std::vector<int16_t>& data, uint16_t durationMs, float gain)
{
    const uint32_t sampleRate   = 48000;
    const uint32_t channels     = 4;
    const float frequency       = 500.0f;
    const uint32_t totalSamples = (sampleRate * durationMs) / 1000;

    data.clear();
    data.reserve(totalSamples * channels);

    for (uint32_t i = 0; i < totalSamples; ++i) {
        float t             = static_cast<float>(i) / sampleRate;
        float sample        = std::sin(2.0f * M_PI * frequency * t);
        int16_t sampleInt16 = static_cast<int16_t>(sample * 32767);
        for (int ch = 0; ch < channels; ++ch) {
            data.push_back(sampleInt16);
        }
    }
}

void HalDesktop::startDualMicRecordTest()
{
    if (getDualMicRecordTestState() == MIC_TEST_IDLE) _record_started = millis();
}

hal::HalBase::MicTestState_t HalDesktop::getDualMicRecordTestState()
{
    if (!_record_started) return MIC_TEST_IDLE;
    const auto elapsed = millis() - *_record_started;
    if (elapsed < 3000) return MIC_TEST_RECORDING;
    if (elapsed < 6000) return MIC_TEST_PLAYING;
    _record_started.reset();
    return MIC_TEST_IDLE;
}

void HalDesktop::startHeadphoneMicRecordTest()
{
    startDualMicRecordTest();
}

hal::HalBase::MicTestState_t HalDesktop::getHeadphoneMicRecordTestState()
{
    return getDualMicRecordTestState();
}

void HalDesktop::startPlayMusicTest()
{
    if (getMusicPlayTestState() == MUSIC_PLAY_IDLE) _music_started = millis();
}

hal::HalBase::MusicPlayState_t HalDesktop::getMusicPlayTestState()
{
    if (_music_started && millis() - *_music_started >= 5000) _music_started.reset();
    return _music_started ? MUSIC_PLAY_PLAYING : MUSIC_PLAY_IDLE;
}

void HalDesktop::stopPlayMusicTest()
{
    _music_started.reset();
}
