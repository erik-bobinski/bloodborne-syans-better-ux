// The menu features' marks, at the very start of the blob: a feature's patch writes its own and leaves the others alone.
enum { NEXT_PREVIEW, FIRST_ITEM, DISCARD_SELECTED, RECENT_ITEMS };
#define SWITCHED_ON 0x2b4e4f2b                            // build.py: these four bytes are not there by themselves
extern const volatile unsigned switches[4];
#define ON(feature) (switches[feature] == SWITCHED_ON)
