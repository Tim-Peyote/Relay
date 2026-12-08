#include "relay.h"
#include "settings.h"

/* Factory sets use the same validated project format as user sessions. */
const DemoInfo demos[DEMO_COUNT]={
    {"Redline Ritual","Acid techno",138}, {"Afterimage FM","Night-drive synthwave",102},
    {"Iron Matinee","Darksynth",132}, {"Glass Canopy","Jungle",170},
    {"Latchkey","8-bit / chip",152}, {"Last Lift","Organ house",125}
};

int make_demo(Project *p,int id) {
    static const char *const paths[DEMO_COUNT]={
        "factory/demos/redline-ritual.rly","factory/demos/afterimage-fm.rly",
        "factory/demos/iron-matinee.rly","factory/demos/glass-canopy.rly",
        "factory/demos/latchkey.rly","factory/demos/last-lift.rly"
    };
    char resolved[4096];
    return id>=0 && id<DEMO_COUNT && read_file(relay_asset(paths[id],resolved,sizeof resolved),p);
}
