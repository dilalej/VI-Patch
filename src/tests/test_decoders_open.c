/* Host test for the radio open diagnostics (issue #222).
 *
 * The player used to log only "cannot open <file>" when vr_open() returned
 * NULL, so an Ogg Opus file or an MP4/AAC file renamed to .mp3 looked like a
 * silent player. This test keeps the supported files opening and requires a
 * readable reason for the two contents the decoder does not support.
 *
 *   sh src/tests/make_decoder_fixtures.sh /tmp/vi-patch-fixtures
 *   cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc/radio/player \
 *      src/tests/test_decoders_open.c src/radio/player/decoders.c -lm \
 *      -o /tmp/test_decoders_open
 *   /tmp/test_decoders_open /tmp/vi-patch-fixtures
 */
#include <stdio.h>
#include <string.h>
#include "decoders.h"

static int failures;
static const char *dir;

static int path_join(char *out, size_t n, const char *name) {
    int k = snprintf(out, n, "%s/%s", dir, name);
    return k > 0 && (size_t)k < n;
}

static void expect_open(const char *name) {
    char path[1024];
    unsigned rate = 0, ch = 0;
    long total = 0;

    if (!path_join(path, sizeof path, name)) {
        printf("FAIL open  %-28s path too long\n", name);
        failures++;
        return;
    }
    vr_dec *d = vr_open(path, &rate, &ch);
    if (!d) {
        printf("FAIL open  %-28s %s\n", name, vr_open_reason());
        failures++;
        return;
    }
    int16_t buf[4096 * 2];
    for (long got; (got = vr_read(d, buf, 4096)) > 0;) total += got;
    vr_close(d);
    if (total <= 0) {
        printf("FAIL open  %-28s decoded no audio\n", name);
        failures++;
        return;
    }
    if (vr_open_reason()[0]) {
        printf("FAIL open  %-28s reason not cleared: %s\n", name, vr_open_reason());
        failures++;
        return;
    }
    printf("PASS open  %-28s %u Hz, %u ch, %ld frames\n", name, rate, ch, total);
}

static void expect_fail(const char *name, const char *needle1, const char *needle2) {
    char path[1024];
    unsigned rate = 0, ch = 0;

    if (!path_join(path, sizeof path, name)) {
        printf("FAIL fail  %-28s path too long\n", name);
        failures++;
        return;
    }
    vr_dec *d = vr_open(path, &rate, &ch);
    if (d) {
        printf("FAIL fail  %-28s opened, expected NULL\n", name);
        vr_close(d);
        failures++;
        return;
    }
    const char *why = vr_open_reason();
    if (!why[0]) {
        printf("FAIL fail  %-28s empty reason (the old silent case)\n", name);
        failures++;
        return;
    }
    if (!strstr(why, needle1) || (needle2 && !strstr(why, needle2))) {
        printf("FAIL fail  %-28s reason lacks \"%s\": %s\n", name, needle1, why);
        failures++;
        return;
    }
    printf("PASS fail  %-28s \"%s\"\n", name, why);
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <fixture-dir>\n", argv[0]);
        return 2;
    }
    dir = argv[1];

    expect_open("tone-44100-stereo.mp3");
    expect_open("tone-22050-mono.mp3");
    expect_open("tone-48000-stereo.ogg");
    expect_fail("tone-opus.ogg", "Opus", NULL);
    expect_fail("tone-aac-renamed.mp3", "MP4/M4A", "AAC");
    expect_fail("tone-adts-renamed.mp3", "ADTS", NULL);
    expect_fail("missing-file.mp3", "cannot be read", NULL);
    expect_open("tone-44100-stereo.mp3");   /* a failure must not stick to the next file */

    if (failures) {
        printf("%d case(s) failed\n", failures);
        return 1;
    }
    printf("all decoder open cases pass\n");
    return 0;
}
