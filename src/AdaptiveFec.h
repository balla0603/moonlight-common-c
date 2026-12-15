#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>

// Set once during the RTSP handshake, then read by the video and control
// workers. The connection owner resets the counters before starting workers.
typedef struct _ADAPTIVE_FEC_FEEDBACK {
    bool enabled;
    atomic_uint frames;
    atomic_uint problems;
} ADAPTIVE_FEC_FEEDBACK;

extern ADAPTIVE_FEC_FEEDBACK AdaptiveFec;

static inline void resetAdaptiveFec(ADAPTIVE_FEC_FEEDBACK* fec) {
    fec->enabled = false;
    atomic_store_explicit(&fec->frames, 0, memory_order_relaxed);
    atomic_store_explicit(&fec->problems, 0, memory_order_relaxed);
}

// Require an exact, complete SDP line. Never treat a future version, a
// substring in a different attribute or a partial capability as an opt-in.
static inline bool canUseAdaptiveFec(const char* sdp, bool sunshine, int mode, bool hevc) {
    const char key[] = "a=x-ss-video.adaptiveFecV1:1";
    if (!sunshine || mode != 2 || !hevc || !sdp) {
        return false;
    }

    while (*sdp) {
        const char* p = sdp;
        const char* k = key;
        while (*k && *k == *p) {
            k++;
            p++;
        }
        if (!*k && (*p == '\0' || *p == '\n' || (*p == '\r' && p[1] == '\n'))) {
            return true;
        }
        while (*sdp && *sdp != '\n') {
            sdp++;
        }
        if (*sdp) {
            sdp++;
        }
    }
    return false;
}

// Called once per assembled frame, after the last FEC block. This measures
// transport delivery to the depacketizer, not decode or display completion.
static inline void noteAdaptiveFecFrame(ADAPTIVE_FEC_FEEDBACK* fec) {
    if (fec->enabled) {
        atomic_fetch_add_explicit(&fec->frames, 1, memory_order_release);
    }
}

// Count even if the existing best-effort detailed report queue is full.
static inline void noteAdaptiveFecProblem(ADAPTIVE_FEC_FEEDBACK* fec) {
    if (fec->enabled) {
        atomic_fetch_add_explicit(&fec->problems, 1, memory_order_relaxed);
    }
}

// Keep the legacy length prefix and the reliable 100 ms cadence. Each
// counter wraps independently modulo 65536. Use explicit LE byte stores so
// no aligned access is required, even on big-endian clients.
static inline void writeAdaptiveFecPing(ADAPTIVE_FEC_FEEDBACK* fec, char ping[8]) {
    if (fec->enabled) {
        uint8_t* bytes = (uint8_t*)ping;
        uint16_t frames = (uint16_t)atomic_load_explicit(&fec->frames, memory_order_acquire);
        uint16_t problems = (uint16_t)atomic_load_explicit(&fec->problems, memory_order_relaxed);
        bytes[4] = (uint8_t)frames;
        bytes[5] = (uint8_t)(frames >> 8);
        bytes[6] = (uint8_t)problems;
        bytes[7] = (uint8_t)(problems >> 8);
    }
}
