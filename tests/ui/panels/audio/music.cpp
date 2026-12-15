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
        auto idle = r.pixels;
        r.tap(1011, 476);
        if (b.starts != 1 || idle == r.pixels) return 4;
        auto starting = r.pixels;
        r.tap(1011, 476);
        r.tap(1011, 476);
        if (b.starts != 1 || b.stops != 1 || starting == r.pixels) return 5;
        b.status = b.MUSIC_PLAY_ERROR;
        r.advance(20);
        auto error = r.pixels;
        r.tap(1011, 476);
        if (b.starts != 2 || r.pixels == error) return 6;
        b.status = b.MUSIC_PLAY_PLAYING;
        r.advance(20);
        r.tap(1011, 476);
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
