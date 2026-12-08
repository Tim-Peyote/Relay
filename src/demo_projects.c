#include "relay.h"
#include "settings.h"

/* Factory sets use the same validated project format as user sessions. */
const DemoInfo demos[DEMO_COUNT]={
    {"Redline Ritual","Acid techno",138},
    {"Last Lift","Organ house",125},
    {"Full Beam","Hard trance",150}
};

int make_demo(Project *p,int id) {
    static const char *const paths[DEMO_COUNT]={
        "factory/demos/redline-ritual.rly",
        "factory/demos/last-lift.rly",
        "factory/demos/full-beam.rly"
    };
    char resolved[4096];
    return id>=0 && id<DEMO_COUNT && read_file(relay_asset(paths[id],resolved,sizeof resolved),p);
}
