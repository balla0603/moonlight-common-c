// Standalone C11 regression test with a fake clock and a read-only queue head.
// Linux with the ENet submodule initialized:
// cc -std=gnu11 -O2 -ffunction-sections -fdata-sections -Ienet/include tests/game_input.c -Wl,--gc-sections -o game_input && ./game_input
// The linker discards the unrelated stream entry points and their dependencies.
#include "../src/InputStream.c"

static PACKET_HOLDER head;
static uint64_t clockMs;
static unsigned sleeps;
static unsigned flushes;
static unsigned peeks;
static int peekResult;

uint64_t PltGetMillis(void) {
    return clockMs;
}

void PltSleepMs(uint32_t ms) {
    clockMs += ms;
    ++sleeps;
}

void flushInputOnControlStream(void) {
    ++flushes;
}

int LbqPeekQueueElement(PLINKED_BLOCKING_QUEUE queue, void** data) {
    ++peeks;
    if (queue != &packetQueue) {
        return LBQ_INTERRUPTED;
    }
    if (peekResult == LBQ_SUCCESS) {
        *data = &head;
    }
    return peekResult;
}

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

int main(void) {
    static const uint32_t packets[] = {
        MOUSE_BUTTON_DOWN_EVENT_MAGIC, MOUSE_BUTTON_UP_EVENT_MAGIC,
        KEY_DOWN_EVENT_MAGIC, KEY_UP_EVENT_MAGIC,
        MOUSE_MOVE_REL_MAGIC, MOUSE_MOVE_ABS_MAGIC,
        SS_CONTROLLER_MOTION_MAGIC, SS_PEN_MAGIC, SCROLL_MAGIC
    };
    static const int statuses[] = { LBQ_SUCCESS, LBQ_NO_ELEMENT, LBQ_INTERRUPTED };
    for (unsigned game = 0; game < 2; ++game) {
        expediteGameInput = game != 0;
        for (unsigned i = 0; i < sizeof(packets) / sizeof(packets[0]); ++i) {
            for (unsigned j = 0; j < sizeof(statuses) / sizeof(statuses[0]); ++j) {
                head.packet.header.magic = LE32(packets[i]);
                head.enetPacketFlags = ENET_PACKET_FLAG_RELIABLE;
                peekResult = statuses[j];
                clockMs = 100;
                sleeps = flushes = peeks = 0;
                unsigned expectedWait = !(game && i < 4 && peekResult == LBQ_SUCCESS);
                CHECK(waitForMouseBatch(100) == 100 + expectedWait);
                CHECK(peeks == game);
                CHECK(sleeps == expectedWait && flushes == expectedWait);
                CHECK(head.packet.header.magic == LE32(packets[i]));
                CHECK(head.enetPacketFlags == ENET_PACKET_FLAG_RELIABLE);

                // Outside the 1 ms batching interval there is no extra lock or delay.
                CHECK(waitForMouseBatch(99) == 100 + expectedWait);
                CHECK(peeks == game);
                CHECK(sleeps == expectedWait && flushes == expectedWait);
            }
        }
    }
    return 0;
}
