#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#include "minimp3_ex.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t read_file(void *buffer, size_t size, void *file) {
    return fread(buffer, 1, size, file);
}

static int seek_file(uint64_t offset, void *file) {
    return fseek(file, (long)offset, SEEK_SET);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    FILE *file = fopen(argv[1], "rb");
    assert(file);
    mp3dec_ex_t *decoder = calloc(1, sizeof(*decoder));
    assert(decoder);
    mp3dec_io_t io = {.read=read_file, .read_data=file, .seek=seek_file, .seek_data=file};

    assert(!mp3dec_ex_open_cb(decoder, &io, MP3D_SEEK_TO_SAMPLE));
    assert(decoder->samples && decoder->info.hz && decoder->info.channels);
    size_t total = decoder->samples;
    mp3d_sample_t *full = malloc(total * sizeof(*full));
    assert(full);
    assert(mp3dec_ex_read(decoder, full, total) == total);
    mp3dec_ex_close(decoder);

    /* The spoken manifest supplies duration. Start reading directly after opening. */
    assert(!mp3dec_ex_open_cb(decoder, &io, MP3D_SEEK_TO_SAMPLE | MP3D_DO_NOT_SCAN));
    assert(!decoder->indexes_built);
    uint64_t point = (uint64_t)decoder->info.hz * decoder->info.channels * 1500 / 1000;
    assert(point + 4096 < total);
    mp3d_sample_t actual[4096];
    for (size_t offset = 0; offset < total; ) {
        size_t amount = total - offset < 4096 ? total - offset : 4096;
        assert(mp3dec_ex_read(decoder, actual, amount) == amount);
        assert(!memcmp(actual, full + offset, amount * sizeof(*actual)));
        offset += amount;
    }
    assert(!decoder->indexes_built);
    for (unsigned i = 0; i < 3; ++i) {
        assert(!mp3dec_ex_seek(decoder, point));
        assert(decoder->indexes_built);
        assert(mp3dec_ex_read(decoder, actual, 4096) == 4096);
        assert(!memcmp(actual, full + point, sizeof(actual)));
    }
    assert(!mp3dec_ex_seek(decoder, 0));
    assert(mp3dec_ex_read(decoder, actual, 4096) == 4096);
    assert(!memcmp(actual, full, sizeof(actual)));
    mp3dec_ex_close(decoder);
    free(decoder);
    free(full);
    fclose(file);
    puts("MP3 lazy start and repeated precise seeks match silent full decode");
}
