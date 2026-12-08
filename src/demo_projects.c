#include "relay.h"
#include "settings.h"

/* Factory sets use the same validated project format as user sessions. */
const DemoInfo demos[DEMO_COUNT]={
    {"Redline Ritual","Acid techno",138},
    {"Last Lift","Organ house",125},
    {"Full Beam","Hard trance",150},
    {"Shed Skin","Psytrance",146}
};

const char *factory_demo_path(int id,char *buf,size_t cap) {
    static const char *const paths[DEMO_COUNT]={
        "factory/demos/redline-ritual.rly",
        "factory/demos/last-lift.rly",
        "factory/demos/full-beam.rly",
        "factory/demos/shed-skin.rly"
    };
    return id>=0 && id<DEMO_COUNT?relay_asset(paths[id],buf,cap):NULL;
}
int make_demo(Project *p,int id) {
    char buf[4096];const char *path=factory_demo_path(id,buf,sizeof buf);
    return path && read_file(path,p);
}
