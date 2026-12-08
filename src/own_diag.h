/* Own block diagnostics (issue #210): the payload must say whether an own-block mod is off because
 * the setting is off (no line at all), because the block was never made, or because another tool
 * already holds the one-shot loader cave. The host test compiles this exact header. */
#ifndef OWN_DIAG_H
#define OWN_DIAG_H

/* Keep in sync with OL_CAVE in vipatch.c: the 127-byte loader stub lives here. */
#define OWN_DIAG_CAVE 0x8F69380u

/* Only enabled groups that live in the own block can log an own-block skip. A setting that is off
 * is silent (the loop skips it before any message), which is different from "no cave". */
static int own_group_needs_log(int enabled, int in_own) { return enabled && in_own; }

/* Why the block is missing. The text completes "SKIPPED (<reason>, state N)". */
static const char *own_skip_reason(int own, int cave_busy) {
    if (own) return "own memory block there";
    if (cave_busy) return "no cave: loader cave 8f69380 is taken by another tool (ViceTuner force120hz / 120 Hz or framegen payload?)";
    return "own memory block not made";
}

/* One line for the log when the loader cave is occupied. The user action is to disable that other
 * 120 Hz / framegen payload; VI-Patch's own 120 Hz patch uses a different cave and can stay on. */
static const char *own_cave_busy_hint(void) {
    return "Own block: loader cave 8f69380 is taken by another tool (ViceTuner force120hz / 120 Hz or framegen payload?): "
           "Custom radio and the other own-block mods are off this game; disable that tool (VI-Patch 120 Hz can stay on) and start the game again";
}

#endif
