/*
** R-Type
** File description:
** VoiceChat
*/

#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

class RtAudio;
struct OpusEncoder;
struct OpusDecoder;

namespace rtype::client {

    /**
     * @brief Push-to-talk voice chat: captures the microphone, encodes it with Opus and
     * plays the voices of the other players of the room.
     *
     * RtAudio calls audioCallback() from its own audio thread, every 20 ms or so. That thread
     * encodes the microphone (while setTalking(true)) into frames that popEncoded() hands to the
     * game, and mixes the decoded voices that onFrame() queued for each player. The two are
     * shared through two mutexes, each held for a few copies only.
     *
     * Each player has a small buffer: it starts playing once START_FRAMES frames (60 ms) are
     * queued, to absorb the jitter of the network, and waits again when it runs empty. A lost
     * packet is a 20 ms gap.
     */
    class VoiceChat {
        public:
            static constexpr unsigned int SAMPLE_RATE = 48000;   ///< Samples per second.
            static constexpr unsigned int FRAME_SAMPLES = SAMPLE_RATE / 50;   ///< 20 ms, mono.
            static constexpr int BITRATE = 24000;                            ///< bit/s, about 60 bytes a frame.
            static constexpr std::size_t MAX_ENCODED_BYTES = 600;            ///< Same as protocol::MAX_VOICE_BYTES.
            static constexpr std::size_t MAX_SPEAKERS = 4;                   ///< Same as protocol::MAX_PLAYERS.
            static constexpr std::size_t START_FRAMES = 3;                   ///< 60 ms queued before a voice plays.
            static constexpr std::size_t MAX_QUEUED_FRAMES = 10;             ///< 200 ms: older frames are dropped.
            /// A player is shown talking until this long after its last frame (bridges a lost packet).
            static constexpr std::chrono::milliseconds SPEAKING_HOLD{250};

            /// @brief Builds a stopped voice chat.
            VoiceChat();
            /// @brief Stops the audio stream.
            ~VoiceChat();

            VoiceChat(const VoiceChat &) = delete;
            VoiceChat &operator=(const VoiceChat &) = delete;

            /**
             * @brief Opens the default microphone and speakers (or the speakers only, if there is no microphone).
             *
             * @return false if no audio stream could be opened: the voice chat is off. true if already started.
             */
            bool start();
            /// @brief Closes the stream and forgets every queued frame.
            void stop();
            /// @brief Tells whether the audio stream is open.
            /// @return true after a successful start().
            bool running() const;

            /// @brief Push-to-talk: the microphone is encoded only while true.
            /// @param talking true while the talk key is held.
            void setTalking(bool talking);
            /// @brief Tells whether the microphone is being sent.
            /// @return true while the talk key is held and a microphone is open.
            bool talking() const;
            /// @brief Tells whether a microphone was opened by start().
            /// @return false without a microphone: the player can only listen.
            bool hasMicrophone() const;

            /// @brief Volume of the voices of the others.
            /// @param volume 0 (muted) to 1 (as received).
            void setVolume(float volume);

            /// @brief Tells whether a player of the room is talking (a frame of it came in lately).
            /// @param playerId Seat of the player.
            /// @return true for SPEAKING_HOLD after each of its frames.
            bool speaking(uint8_t playerId) const;

            /// @brief Next Opus frame of the microphone to send.
            /// @return The frame, nullopt if none.
            std::optional<std::vector<uint8_t>> popEncoded();

            /// @brief Queues an Opus frame of a player relayed by the server; ignored if invalid or not running.
            /// @param playerId Who is talking.
            /// @param data The Opus frame.
            void onFrame(uint8_t playerId, const std::vector<uint8_t> &data);

            /// @brief The player left: its queued voice is dropped, its decoder starts again.
            /// @param playerId Seat of the player.
            void removePlayer(uint8_t playerId);

        private:
            static int audioCallback(void *output, void *input, unsigned int frames, double time,
                                     unsigned int status, void *self);
            void capture(const int16_t *input, unsigned int frames);
            void play(int16_t *output, unsigned int frames);
            void mixFrame();

            class Speaker {
                public:
                    std::deque<std::vector<int16_t>> frames;   // decoded, FRAME_SAMPLES each
                    bool playing = false;                      // START_FRAMES reached, until it runs empty
            };

            std::unique_ptr<RtAudio> _audio;
            OpusEncoder *_encoder = nullptr;                          // audio thread only (while running)
            std::array<OpusDecoder *, MAX_SPEAKERS> _decoders{};      // game thread only
            std::atomic<bool> _talking{false};
            std::atomic<bool> _hasInput{false};
            std::atomic<float> _volume{1.f};
            // Game thread only: when the last frame of each player came in.
            std::array<std::chrono::steady_clock::time_point, MAX_SPEAKERS> _lastHeard{};

            // Audio thread only.
            std::vector<int16_t> _captured;   // microphone samples not encoded yet
            std::vector<int16_t> _mixed;      // mixed samples not played yet

            std::mutex _outMutex;
            std::deque<std::vector<uint8_t>> _outgoing;   // encoded, waiting for popEncoded()

            std::mutex _playMutex;
            std::array<Speaker, MAX_SPEAKERS> _speakers;
    };
}
