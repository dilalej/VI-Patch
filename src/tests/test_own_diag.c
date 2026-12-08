/* Host test for the own-block skip diagnostics (#210).
 * Build: cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc src/tests/test_own_diag.c -o test_own_diag
 * It compiles the exact src/own_diag.h that vipatch.c includes. */
#include <stdio.h>
#include <string.h>
#include "own_diag.h"

static int fails;

static void ok(const char *name, int cond) {
    printf("%s %s\n", cond ? "PASS" : "FAIL", name);
    if (!cond) fails++;
}
static int has(const char *s, const char *part) { return strstr(s, part) != NULL; }

int main(void) {
    /* A setting that is off is silent; only an enabled own-block group can log a skip. */
    ok("setting off is silent", own_group_needs_log(0, 1) == 0);
    ok("enabled own-block group logs", own_group_needs_log(1, 1) == 1);
    ok("group outside the block is silent", own_group_needs_log(1, 0) == 0);

    /* The three reasons must stay different in the log. */
    ok("block there", strcmp(own_skip_reason(1, 0), "own memory block there") == 0);
    ok("no cave names the cave", has(own_skip_reason(0, 1), "no cave") && has(own_skip_reason(0, 1), "8f69380"));
    ok("no cave names another tool", has(own_skip_reason(0, 1), "another tool"));
    ok("never made is not 'no cave'", strcmp(own_skip_reason(0, 0), "own memory block not made") == 0);

    /* The action line must say what to disable and that VI-Patch's own 120 Hz is not the problem. */
    ok("hint names Custom radio", has(own_cave_busy_hint(), "Custom radio"));
    ok("hint says disable the other tool", has(own_cave_busy_hint(), "disable that tool"));
    ok("hint keeps VI-Patch 120 Hz", has(own_cave_busy_hint(), "VI-Patch 120 Hz can stay on"));

    /* Cave arithmetic for the user's configuration: 120 Hz (0x8F6BE00, 240 B) and Weather fix
     * (0x8F6A400, 506 B) do not touch the loader cave (0x8F69380, 127 B). The measured external
     * ViceTuner force120hz range 0x8F68000..0x8F6A000 does contain it. */
    const unsigned long ol = OWN_DIAG_CAVE, ol_end = ol + 127;
    const unsigned long hz = 0x8F6BE00ul, hz_end = hz + 240;
    const unsigned long wf = 0x8F6A400ul, wf_end = wf + 506;
    ok("loader cave in the text tail", ol >= 0x8F692DCul && ol_end <= 0x8F6C000ul);
    ok("120 Hz does not overlap loader cave", hz_end <= ol || ol_end <= hz);
    ok("Weather fix does not overlap loader cave", wf_end <= ol || ol_end <= wf);
    ok("120 Hz does not overlap Weather fix", hz_end <= wf || wf_end <= hz);
    ok("force120hz range contains loader cave", ol >= 0x8F68000ul && ol_end <= 0x8F6A000ul);

    printf("%s\n", fails ? "own diag cases FAILED" : "all own diag cases pass");
    return fails ? 1 : 0;
}
