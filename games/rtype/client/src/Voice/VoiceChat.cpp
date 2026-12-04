/*
** R-Type
** File description:
** VoiceChat
*/

#include "VoiceChat.hpp"
#include <RtAudio.h>
#include <opus.h>
#include <algorithm>
#include <iostream>
#include <limits>
#include <string>

namespace rtype::client {

namespace {
    // Outgoing frames kept if the game does not pop them (about 0.5 s): older ones are dropped.
    constexpr std::size_t MAX_OUTGOING_FRAMES = 25;
    // Longest Opus frame (120 ms at 48 kHz): a decoded frame of another size is ignored.
    constexpr int MAX_DECODED_SAMPLES = 5760;
}

VoiceChat::VoiceChat() = default;

VoiceChat::~VoiceChat()
{
    stop();
    if (_encoder)
        opus_encoder_destroy(_encoder);
    for (OpusDecoder *decoder : _decoders) {
        if (decoder)
            opus_decoder_destroy(decoder);
    }
}

bool VoiceChat::start()
{
    if (running())
        return true;

    int error = OPUS_OK;
    if (!_encoder) {
        _encoder = opus_encoder_create(SAMPLE_RATE, 1, OPUS_APPLICATION_VOIP, &error);
        if (error != OPUS_OK) {
            std::cerr << "[voice] opus encoder: " << opus_strerror(error) << std::endl;
            _encoder = nullptr;
            return false;
        }
        opus_encoder_ctl(_encoder, OPUS_SET_BITRATE(BITRATE));
    }
    for (OpusDecoder *&decoder : _decoders) {
        if (decoder)
            continue;
        decoder = opus_decoder_create(SAMPLE_RATE, 1, &error);
        if (error != OPUS_OK) {
            std::cerr << "[voice] opus decoder: " << opus_strerror(error) << std::endl;
            decoder = nullptr;
            return false;
        }
    }

    _audio = std::make_unique<RtAudio>(RtAudio::UNSPECIFIED,
        [](RtAudioErrorType, const std::string &message) { std::cerr << "[voice] " << message << std::endl; });
    const unsigned int inputId = _audio->getDefaultInputDevice();
    const unsigned int outputId = _audio->getDefaultOutputDevice();
    if (outputId == 0) {
        _audio.reset();
        return false;
    }

    RtAudio::StreamParameters output{outputId, 1, 0};
    RtAudio::StreamParameters input{inputId, 1, 0};
    RtAudio::StreamOptions options;
    options.streamName = "R-Type voice chat";
    unsigned int frames = FRAME_SAMPLES;

    // No microphone, or it cannot be opened with the speakers: the others can still be heard.
    bool opened = inputId != 0
        && _audio->openStream(&output, &input, RTAUDIO_SINT16, SAMPLE_RATE, &frames, &audioCallback, this, &options) == RTAUDIO_NO_ERROR;
    _hasInput = opened;
    if (!opened) {
        frames = FRAME_SAMPLES;
        opened = _audio->openStream(&output, nullptr, RTAUDIO_SINT16, SAMPLE_RATE, &frames, &audioCallback, this, &options) == RTAUDIO_NO_ERROR;
        if (opened)
            std::cerr << "[voice] no microphone: listening only" << std::endl;
    }
    if (!opened || _audio->startStream() != RTAUDIO_NO_ERROR) {
        if (_audio->isStreamOpen())
            _audio->closeStream();
        _audio.reset();
        return false;
    }
    return true;
}

void VoiceChat::stop()
{
    if (_audio) {
        if (_audio->isStreamRunning())
            _audio->stopStream();
        if (_audio->isStreamOpen())
            _audio->closeStream();
        _audio.reset();
    }
    // The audio thread is stopped: nothing else touches these.
    _talking = false;
    _hasInput = false;
    _captured.clear();
    _mixed.clear();
    {
        std::lock_guard<std::mutex> lock(_outMutex);
        _outgoing.clear();
    }
    for (uint8_t i = 0; i < MAX_SPEAKERS; ++i)
        removePlayer(i);
}

bool VoiceChat::running() const
{
    return _audio && _audio->isStreamRunning();
}

void VoiceChat::setTalking(bool talking)
{
    _talking = talking && _hasInput;
}

bool VoiceChat::talking() const
{
    return _talking;
}

bool VoiceChat::hasMicrophone() const
{
    return _hasInput;
}

void VoiceChat::setVolume(float volume)
{
    _volume = std::clamp(volume, 0.f, 1.f);
}

bool VoiceChat::speaking(uint8_t playerId) const
{
    return playerId < MAX_SPEAKERS && running()
        && std::chrono::steady_clock::now() - _lastHeard[playerId] < SPEAKING_HOLD;
}

std::optional<std::vector<uint8_t>> VoiceChat::popEncoded()
{
    std::lock_guard<std::mutex> lock(_outMutex);

    if (_outgoing.empty())
        return std::nullopt;
    std::vector<uint8_t> frame = std::move(_outgoing.front());
    _outgoing.pop_front();
    return frame;
}

void VoiceChat::onFrame(uint8_t playerId, const std::vector<uint8_t> &data)
{
    if (playerId >= MAX_SPEAKERS || !_decoders[playerId] || data.empty() || data.size() > MAX_ENCODED_BYTES || !running())
        return;

    // Decoded here, on the game thread: the audio thread only mixes.
    std::vector<int16_t> pcm(MAX_DECODED_SAMPLES);
    const int samples = opus_decode(_decoders[playerId], data.data(), static_cast<opus_int32>(data.size()),
                                    pcm.data(), MAX_DECODED_SAMPLES, 0);
    if (samples != static_cast<int>(FRAME_SAMPLES))
        return;
    pcm.resize(FRAME_SAMPLES);
    _lastHeard[playerId] = std::chrono::steady_clock::now();

    std::lock_guard<std::mutex> lock(_playMutex);
    Speaker &speaker = _speakers[playerId];
    speaker.frames.push_back(std::move(pcm));
    if (speaker.frames.size() > MAX_QUEUED_FRAMES)
        speaker.frames.pop_front();
    if (speaker.frames.size() >= START_FRAMES)
        speaker.playing = true;
}

void VoiceChat::removePlayer(uint8_t playerId)
{
    if (playerId >= MAX_SPEAKERS)
        return;
    {
        std::lock_guard<std::mutex> lock(_playMutex);
        _speakers[playerId].frames.clear();
        _speakers[playerId].playing = false;
    }
    _lastHeard[playerId] = {};
    if (_decoders[playerId])
        opus_decoder_ctl(_decoders[playerId], OPUS_RESET_STATE);
}

int VoiceChat::audioCallback(void *output, void *input, unsigned int frames, double, unsigned int, void *self)
{
    auto *voice = static_cast<VoiceChat *>(self);

    if (input)
        voice->capture(static_cast<const int16_t *>(input), frames);
    if (output)
        voice->play(static_cast<int16_t *>(output), frames);
    return 0;
}

// Audio thread: the microphone, in frames of 20 ms encoded while the push-to-talk key is held.
void VoiceChat::capture(const int16_t *input, unsigned int frames)
{
    if (!_talking) {
        _captured.clear();
        return;
    }
    _captured.insert(_captured.end(), input, input + frames);

    std::size_t offset = 0;
    for (; _captured.size() - offset >= FRAME_SAMPLES; offset += FRAME_SAMPLES) {
        std::vector<uint8_t> packet(MAX_ENCODED_BYTES);
        const opus_int32 size = opus_encode(_encoder, _captured.data() + offset, FRAME_SAMPLES,
                                            packet.data(), static_cast<opus_int32>(packet.size()));
        if (size <= 0)
            continue;
        packet.resize(static_cast<std::size_t>(size));

        std::lock_guard<std::mutex> lock(_outMutex);
        _outgoing.push_back(std::move(packet));
        if (_outgoing.size() > MAX_OUTGOING_FRAMES)
            _outgoing.pop_front();
    }
    _captured.erase(_captured.begin(), _captured.begin() + static_cast<std::ptrdiff_t>(offset));
}

// Audio thread: the voices of the others, mixed 20 ms at a time.
void VoiceChat::play(int16_t *output, unsigned int frames)
{
    while (_mixed.size() < frames)
        mixFrame();
    std::copy(_mixed.begin(), _mixed.begin() + frames, output);
    _mixed.erase(_mixed.begin(), _mixed.begin() + frames);
}

void VoiceChat::mixFrame()
{
    std::array<int32_t, FRAME_SAMPLES> sum{};

    {
        std::lock_guard<std::mutex> lock(_playMutex);
        for (Speaker &speaker : _speakers) {
            if (!speaker.playing)
                continue;
            if (speaker.frames.empty()) {
                speaker.playing = false;   // ran dry: wait for START_FRAMES again
                continue;
            }
            const std::vector<int16_t> &frame = speaker.frames.front();
            for (std::size_t i = 0; i < FRAME_SAMPLES; ++i)
                sum[i] += frame[i];
            speaker.frames.pop_front();
        }
    }
    const float volume = _volume;

    for (int32_t sample : sum) {
        _mixed.push_back(static_cast<int16_t>(std::clamp<int32_t>(static_cast<int32_t>(static_cast<float>(sample) * volume),
            std::numeric_limits<int16_t>::min(), std::numeric_limits<int16_t>::max())));
    }
}

}
