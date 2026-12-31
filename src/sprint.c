// Sprint in any direction while locked on.
// Every frame the lock-on code tells the player's controller to face the target instead of the stick. While the player
// sprints, it is told to follow the stick instead, as without a lock-on: the camera and the target stay as they are.
// Transforming or changing a weapon is the arms' business, the legs sprint on: so does this.
// When the sprint ends the body still points where it ran. Until it faces the target again: an attack or a shot turns it
// at once, a step holds it (the game has chosen the step by where the body points), no turning animation plays, and a tap
// of the button is a step, not the sprint's jump, unless the sprint went towards the target (the only way the game itself
// sprints while locked on).
#pragma GCC visibility push(hidden)
typedef unsigned char u8; typedef int i32; typedef unsigned u32; typedef unsigned long u64;
#define AT(p, o, T) (*(T *)((u8 *)(p) + (o)))
extern u8 g_PadVt[], g_GameData[]; extern float g_DashTime[];
enum { NEUTRAL = 1, TURN_ANIMATION = 4, AFTER_MS = 400, FULL_SPRINT = 390, STEP_REQUEST = 17,
       CHANGES_WEAPON = 205, CHANGES_HANDS = 206 };        // special effects of those animations
#define TURN_CALM 720.f                                   // degrees a second; the game's own speed while moving
#define TURN_FAST 1800.f
#define HOLD -1.f
struct { u8 *player; float speed; u32 since, frames; u8 on, aside, arms; } S; // speed: turn at least this fast, or hold; 0: nothing to do
                                                          // arms: frames left to wait after the arms were busy

static float size(float x) { return x < 0 ? -x : x; }
static u32 clock(void) { return AT(*(u8 **)g_GameData, 0x94, u32); } // ms
static u8 *pad(u8 *ctrl) { u8 *m = AT(ctrl, 0x280, u8 *); return m ? m : AT(ctrl, 0x80, u8 *); }
static int aside(u8 *chr, u8 *man) {                      // is the stick more than 50 degrees off the target
    u8 *at = AT(AT(chr, 0x3b0, u8 *), 0x68, u8 *);
    float x = AT(chr, 0x100, float) - AT(at, 0x1e0, float), z = AT(chr, 0x108, float) - AT(at, 0x1e8, float);
    float mx = AT(man, 0x10, float), mz = AT(man, 0x18, float), dot = x * mx + z * mz;
    return dot <= 0 || dot * dot < .413f * (x * x + z * z) * (mx * mx + mz * mz);
}
static int has_effect(u8 *chr, i32 id) {
    u8 *list = AT(chr, 0x1c8, u8 *);
    for (u8 *e = list ? AT(list, 8, u8 *) : 0; e; e = AT(e, 0x58, u8 *)) if (AT(e, 0x40, i32) == id) return 1;
    return 0;
}
static int only_arms(u8 *chr, u8 *state) {                // busy, but not with an attack: state+0x1c is 1 in a transformation
    return AT(chr, 0x1c4, i32) < 0 && (AT(state, 0x1c, i32) == 1 || has_effect(chr, CHANGES_WEAPON) || has_effect(chr, CHANGES_HANDS));
}
int sprinting(u8 *ctrl) {                                 // locked on: may the body follow the stick this frame
    u8 *man = pad(ctrl), *chr = AT(ctrl, 8, u8 *);
    S.speed = 0;
    if (!man || !chr || AT(man, 0, u8 *) != g_PadVt) return S.on = 0; // someone else steers
    u8 *parts = AT(chr, 0x3b0, u8 *), *state = AT(parts, 8, u8 *), *more = AT(ctrl, 0x38, u8 *);
    int busy = AT(state, 0x14, i32) != 0, neutral = state[0x10] & NEUTRAL;
    if (busy) S.arms = only_arms(chr, state) ? 3 : 0;     // when they are done, a frame or two are neither busy nor neutral
    else if (S.arms) S.arms--;
    if (S.arms) neutral = NEUTRAL;
    int jump = !neutral && busy && AT(more, 0x64, i32) == 255 && AT(more, 0x68, i32) == 255;
    int moved = AT(man, 0x10, float) != 0 || AT(man, 0x18, float) != 0;
    if (S.on && jump) return 1;                           // a jump goes on in its direction
    if ((neutral || state[0x10] & TURN_ANIMATION) && AT(man, 0xd0, float) > g_DashTime[0] && moved) { // the button is held for long enough
        S.player = chr; S.aside = aside(chr, man);
        return S.on = 1;
    }
    if (S.on) { S.on = 0; S.since = clock(); S.frames = 0; }
    else if (S.frames > 200) return 0;
    if (clock() - S.since > AFTER_MS || (++S.frames > 3 && size(AT(man, 0x24, float)) < .05f)) S.frames = 1000; // caught up
    else if (AT(AT(parts, 0x80, u8 *), 0x28, u64) >> STEP_REQUEST & 1) S.speed = HOLD;
    else if (neutral) S.speed = TURN_CALM;
    else if (busy) S.speed = AT(chr, 0x1c4, i32) >= 0 ? TURN_FAST : HOLD; // an attack, or a step or an item
                                                          // hit, landing ...: as the game does
    return 0;
}
static int catching_up(u8 *chr) { return S.speed != 0 && chr == S.player; }
float turn_angle(u8 *chr, float a) {                      // how far the body is to turn; beyond 90 an animation does it
    return !catching_up(chr) ? a : a > 80 ? 80 : a < -80 ? -80 : a;
}
int no_jump(u8 *chr, i32 effect) {                        // the script asks for the full sprint: a tap would jump
    return effect == FULL_SPRINT && chr == S.player && !S.on && AT(chr, 0xf8, u8) && clock() - S.since < AFTER_MS
        && (S.aside || aside(chr, pad(AT(chr, 0x58, u8 *))));
}
