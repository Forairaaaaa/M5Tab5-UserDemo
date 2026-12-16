#include "audio_board.h"
struct Board : AudioBoard {
    int gains = 0, starts = 0, stops = 0;
    MusicPlayState_t status = MUSIC_PLAY_IDLE;
    void setMicrophoneGain(float gain) override
    {
        if (gain != 20) std::abort();
        ++gains;
    }
    MusicPlayState_t getMusicPlayTestState() override
    {
        return status;
    }
    void startPlayMusicTest() override
    {
        status = MUSIC_PLAY_STARTING;
        ++starts;
    }
    void stopPlayMusicTest() override
    {
        status = MUSIC_PLAY_STOPPING;
        ++stops;
    }
};

int main(int, char** argv)
{
    Board b;
    b.expectedGain = 20;
    {
        Replay r(b, argv);
        r.open(865, 639);
        r.save("music");
        int count = b.captures;
        r.advance(19);
        if (b.captures != count || b.gains != 1) return 1;
        b.distinct = true;
        r.advance(1);
        if (b.captures != count + 1) return 2;
        r.advance(20);
        r.advance(20);
        if (!b.trace(r, 816, 447)) return 3;
        // Exclude the animated arc and live waveform from label comparisons.
        auto face = [&] {
            std::vector<uint16_t> pixels;
            for (int y = 454; y < 498; ++y) {
                const auto row = r.pixels.begin() + y * 1280 + 971;
                pixels.insert(pixels.end(), row, row + 80);
            }
            return pixels;
        };
        const auto fill  = [&] { return r.pixels[440 * 1280 + 1011]; };
        const auto green = fill();
        const auto play  = face();
        auto idle        = r.pixels;
        r.tap(1011, 476);
        if (b.starts != 1 || play == face() || fill() != green) return 4;
        const auto stop = face();
        r.advance(100);
        if (face() != stop) return 12;
        r.advance(160);
        r.save("music_starting");
        if (face() == stop || fill() != green) return 13;
        r.tap(1011, 476);
        if (face() != play) return 14;
        r.advance(100);
        r.tap(1011, 476);
        if (b.starts != 1 || b.stops != 1 || face() != play) return 5;
        r.advance(160);
        r.save("music_stopping");
        if (face() == play || fill() != green) return 15;
        b.status = b.MUSIC_PLAY_ERROR;
        r.advance(20);
        if (fill() == green) return 16;
        r.tap(1011, 476);
        if (b.starts != 2 || face() != stop) return 6;
        b.status = b.MUSIC_PLAY_PLAYING;
        r.advance(20);
        r.save("music_playing");
        if (face() != stop) return 17;
        r.tap(1011, 476);
        if (face() != play) return 18;
        r.dismiss();
        if (b.stops != 2 || progressions != 1) return 7;
        count = b.captures;
        r.advance(500);
        if (b.captures != count) return 8;
        b.status = b.MUSIC_PLAY_IDLE;
        r.open(865, 639);
        if (idle != r.pixels || b.gains != 2) return 9;
        r.tap(1011, 476);
        r.dismiss();
        if (b.stops != 3) return 10;
        b.status = b.MUSIC_PLAY_PLAYING;
        r.open(865, 639);
    }
    if (b.stops != 4) return 11;
}
