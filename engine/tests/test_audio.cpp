/*
** R-Type
** File description:
** test_audio
*/

#include "AudioSystem.hpp"
#include "TestUtils.hpp"
#include <map>
#include <utility>

// Headless device: records what the AudioSystem asks for, opens no audio device.
class FakeAudio : public IAudio {
public:
    std::map<std::string, uint32_t> ids;
    std::vector<std::pair<uint32_t, float>> sounds;   // (handle, volume) in play order
    std::vector<std::pair<uint32_t, bool>> musics;    // (handle, loop) in play order
    int stops = 0;
    int updates = 0;
    float musicVolume = -1;
    float masterVolume = -1;

    bool isReady() const override { return true; }
    uint32_t load(const std::string& path) {
        if (path == "missing.wav")
            return 0;
        return ids.emplace(path, static_cast<uint32_t>(ids.size() + 1)).first->second;
    }
    uint32_t loadSound(const std::string& path) override { return load(path); }
    uint32_t loadMusic(const std::string& path) override { return load(path); }
    void playSound(uint32_t s, float v) override { sounds.push_back({s, v}); }
    void playMusic(uint32_t m, bool loop) override { musics.push_back({m, loop}); }
    void stopMusic() override { ++stops; }
    void setMusicVolume(float v) override { musicVolume = v; }
    void setMasterVolume(float v) override { masterVolume = v; }
    void update() override { ++updates; }
};

static const Clock::Duration kDt{1.0f / 60.0f};

static void testRegister()
{
    FakeAudio f;
    AudioSystem s(f);

    CHECK(s.registerSound("shoot", "shoot.wav"));
    CHECK(s.registerMusic("theme", "theme.ogg"));
    CHECK(!s.registerSound("nope", "missing.wav"));
    CHECK(!s.registerMusic("nope", "missing.wav"));
}

static void testPlayIsDeferredToUpdate()
{
    Registry r;
    FakeAudio f;
    AudioSystem s(f);

    s.registerSound("shoot", "shoot.wav");
    s.play("shoot", 0.5f);
    s.play("shoot");
    CHECK(f.sounds.empty());   // queued, not played yet
    s.update(r, kDt);
    CHECK(f.sounds.size() == 2);
    CHECK(f.sounds[0].second == 0.5f && f.sounds[1].second == 1.0f);
    s.update(r, kDt);
    CHECK(f.sounds.size() == 2);   // the queue is consumed
    CHECK(f.updates == 2);
}

static void testUnknownNamesAreIgnored()
{
    Registry r;
    FakeAudio f;
    AudioSystem s(f);

    s.play("ghost");
    s.playMusic("ghost");
    s.update(r, kDt);
    CHECK(f.sounds.empty() && f.musics.empty());
}

static void testMusic()
{
    Registry r;
    FakeAudio f;
    AudioSystem s(f);

    s.registerMusic("theme", "theme.ogg");
    s.playMusic("theme", false);
    s.update(r, kDt);
    CHECK(f.musics.size() == 1 && f.musics[0].second == false);

    s.playMusic("theme");
    s.stopMusic();   // cancels the queued music and stops the current one
    s.update(r, kDt);
    CHECK(f.musics.size() == 1 && f.stops == 1);
}

static void testVolumes()
{
    FakeAudio f;
    AudioSystem s(f);

    s.setMusicVolume(0.25f);
    s.setMasterVolume(0.75f);
    CHECK(f.musicVolume == 0.25f && f.masterVolume == 0.75f);
}

int main()
{
    testRegister();
    testPlayIsDeferredToUpdate();
    testUnknownNamesAreIgnored();
    testMusic();
    testVolumes();
    return TEST_MAIN_END();
}
