// cc -std=c11 -O2 tests/adaptive_fec.c -o adaptive_fec && ./adaptive_fec
#include "../src/AdaptiveFec.h"

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)
#define ATTRIBUTE "a=x-ss-video.adaptiveFecV1:1"

static ADAPTIVE_FEC_FEEDBACK state;
static char ping[8] = {4, 0, 0, 0, 0, 0, 0, 0};

static uint16_t count(unsigned offset) {
    return (uint16_t)((uint8_t)ping[offset] | ((uint16_t)(uint8_t)ping[offset + 1] << 8));
}

int main(void) {
    CHECK(canUseAdaptiveFec(ATTRIBUTE, true, 2, true));
    CHECK(canUseAdaptiveFec("v=0\r\n" ATTRIBUTE "\r\na=other:0\r\n", true, 2, true));
    CHECK(canUseAdaptiveFec("v=0\n" ATTRIBUTE "\n", true, 2, true));
    CHECK(!canUseAdaptiveFec(ATTRIBUTE, false, 2, true));
    CHECK(!canUseAdaptiveFec(ATTRIBUTE, true, 0, true));
    CHECK(!canUseAdaptiveFec(ATTRIBUTE, true, 1, true));
    CHECK(!canUseAdaptiveFec(ATTRIBUTE, true, 2, false));
    CHECK(!canUseAdaptiveFec(0, true, 2, true));
    CHECK(!canUseAdaptiveFec("", true, 2, true));
    CHECK(!canUseAdaptiveFec("a=other:" ATTRIBUTE "\n", true, 2, true));
    CHECK(!canUseAdaptiveFec(ATTRIBUTE "0\n", true, 2, true));
    CHECK(!canUseAdaptiveFec(ATTRIBUTE "\rx\n", true, 2, true));
    CHECK(!canUseAdaptiveFec("a=x-ss-video.adaptiveFecV1:0\n", true, 2, true));

    resetAdaptiveFec(&state);
    noteAdaptiveFecFrame(&state);
    noteAdaptiveFecProblem(&state);
    writeAdaptiveFecPing(&state, ping);
    CHECK(count(0) == 4 && count(2) == 0 && !count(4) && !count(6));
    state.enabled = true;
    writeAdaptiveFecPing(&state, ping);
    CHECK(!count(4) && !count(6));

    // Include complete, recovered and incomplete frames. One lost detailed
    // report or ping must not erase the cumulative evidence of trouble.
    noteAdaptiveFecFrame(&state);
    noteAdaptiveFecProblem(&state);
    noteAdaptiveFecFrame(&state);
    noteAdaptiveFecProblem(&state);
    noteAdaptiveFecProblem(&state);
    writeAdaptiveFecPing(&state, ping);
    CHECK(count(4) == 2 && count(6) == 3);
    writeAdaptiveFecPing(&state, ping);
    CHECK(count(4) == 2 && count(6) == 3);

    for (unsigned i = 0; i < 131072; i++) {
        noteAdaptiveFecFrame(&state);
        if (i % 2 == 0) {
            noteAdaptiveFecProblem(&state);
        }
        writeAdaptiveFecPing(&state, ping);
        CHECK(count(0) == 4 && count(2) == 0);
        CHECK(count(4) == (uint16_t)(i + 3));
        CHECK(count(6) == (uint16_t)(i / 2 + 4));
    }

    resetAdaptiveFec(&state);
    CHECK(!state.enabled);
    state.enabled = true;
    writeAdaptiveFecPing(&state, ping);
    CHECK(!count(4) && !count(6));
    return 0;
}
