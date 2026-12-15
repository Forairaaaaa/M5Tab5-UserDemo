#include "audio_board.h"
struct Board : AudioBoard {
    bool jack = false;
    int dual = 0, hp = 0;
    MicTestState_t status = MIC_TEST_IDLE;
    bool headPhoneDetect() override
    {
        return jack;
    }
    void startDualMicRecordTest() override
    {
        ++dual;
        status = MIC_TEST_RECORDING;
    }
    void startHeadphoneMicRecordTest() override
    {
        ++hp;
        status = MIC_TEST_RECORDING;
    }
    MicTestState_t getHeadphoneMicRecordTestState() override
    {
        return status;
    }
    MicTestState_t getDualMicRecordTestState() override
    {
        return status;
    }
};

int main(int, char** argv)
{
    Board b;
    Replay r(b, argv);
    r.open(486, 49);
    r.save("microphone");
    b.distinct = true;
    for (int i = 0; i < 3; ++i) r.advance(20);
    if (!b.trace(r, 236, 118) || !b.trace(r, 505, 168)) return 1;
    r.tap(692, 143);
    r.tap(692, 143);
    if (b.dual != 1 || b.hp) return 2;
    auto recording = r.pixels;
    r.dismiss();
    int count = b.captures;
    r.advance(250);
    if (b.captures != count) return 3;
    r.open(486, 49);
    r.tap(692, 143);
    b.status = b.MIC_TEST_PLAYING;
    r.advance(200);
    r.tap(692, 143);
    if (b.dual != 1 || recording == r.pixels) return 4;
    r.dismiss();
    b.status   = b.MIC_TEST_IDLE;
    b.distinct = false;
    r.open(330, 661);
    r.save("headphone");
    b.distinct = true;
    for (int i = 0; i < 3; ++i) r.advance(20);
    if (!b.trace(r, 296, 501)) return 5;
    auto unplugged = r.pixels;
    b.jack         = true;
    r.advance(1);
    if (r.pixels == unplugged) return 6;
    b.jack = false;
    r.tap(485, 464);
    r.tap(485, 464);
    b.status = b.MIC_TEST_PLAYING;
    r.tap(485, 464);
    if (b.hp != 1 || b.dual != 1) return 7;
    r.dismiss();
    count = b.captures;
    r.advance(250);
    if (b.captures != count) return 8;
    r.open(330, 661);
    r.tap(485, 464);
    if (b.hp != 1) return 9;
    b.status = b.MIC_TEST_IDLE;
    r.advance(200);
    r.tap(485, 464);
    if (b.hp != 2) return 10;
}
