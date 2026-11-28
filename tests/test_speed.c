#include "playback_speed.h"
#include "sonic.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void check(unsigned rate, unsigned channels, unsigned percent) {
    sonicStream stream = sonicCreateStream(rate, channels);
    assert(stream);
    sonicSetSpeed(stream, percent / 100.0f);
    short samples[1152 * 2];
    const unsigned frames = rate * 3;
    for (unsigned cursor = 0; cursor < frames;) {
        unsigned batch = frames - cursor < 1152 ? frames - cursor : 1152;
        for (unsigned i = 0; i < batch; i++) {
            short wave = (short)(12000 * sin(6.283185307179586 * 220 * (cursor + i) / rate));
            for (unsigned channel = 0; channel < channels; channel++) samples[i * channels + channel] = wave;
        }
        assert(sonicWriteShortToStream(stream, samples, batch));
        cursor += batch;
    }
    assert(sonicFlushStream(stream));
    unsigned output = 0, crossings = 0;
    short previous = 0;
    int batch;
    while ((batch = sonicReadShortFromStream(stream, samples, 1152)) > 0) {
        for (int i = 0; i < batch; i++) {
            short sample = samples[i * channels];
            if (previous < 0 && sample >= 0) crossings++;
            previous = sample;
        }
        output += batch;
    }
    sonicDestroyStream(stream);
    uint64_t position = pearl_speed_source_ms((uint64_t)output * 48000 / rate, percent);
    assert(position > 2960 && position < 3040);
    double pitch = (double)crossings * rate / output;
    assert(pitch > 215 && pitch < 225);
}

int main(void) {
    assert(pearl_speed_step(75, -1) == 75 && pearl_speed_step(75, 1) == 80);
    assert(pearl_speed_step(125, -1) == 120 && pearl_speed_step(125, 1) == 130);
    assert(pearl_speed_step(200, 1) == 200 && !pearl_speed_valid(201));
    for (unsigned channels = 1; channels <= 2; channels++) {
        check(24000, channels, 75);
        check(44100, channels, 150);
        check(48000, channels, 200);
    }
    puts("Spoken speed preserves pitch and source time at 0.75x, 1.50x and 2.00x");
}
