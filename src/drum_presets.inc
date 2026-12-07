/* Tune is in semitones with 24 at concert tuning. Contour is pitch sweep time
   on kick, skin time on snare, and metal decay on hat. Color sets the attack
   or wire/metal band separately from the instrument's output filter. */
static const struct {const char *name; DrumVoice voice;} drum_designs[]={
    {"Deep thud",       {1,23,29,25}}, {"Short punch",    {2,27,19,69}},
    {"Low sine",        {1,20,11,13}}, {"Wood knock",     {3,31,16,63}},
    {"Warehouse",       {4,22,32,63}}, {"Soft felt",      {3,23,20,14}},
    {"Sub cellar",      {1,17,27,18}}, {"Short knock",    {2,30, 8,83}},
    {"Deep coil",       {4,19,41,36}}, {"Acid punch",     {2,26,34,81}},
    {"Dub floor",       {1,20,46,22}}, {"Rubber drop",    {2,22,72,48}},
    {"Soft heel",       {3,22,10,19}}, {"Dry thump",      {2,24,16,42}},
    {"Long tunnel",     {4,18,53,47}}, {"Hard toe",       {4,30,12,91}},
    {"Low bloom",       {1,21,21,12}}, {"Tin barrel",     {3,28,73,71}},
    {"Miami Sine Tail", {1,24,16,15}}, {"Warehouse 909",  {2,25,32,77}},
    {"Disco Felt",      {3,24,44,21}}, {"Electro Knock",  {2,32,10,92}},

    {"Brush snap",      {4,26,18,53}}, {"Paper snare",    {1,30,17,76}},
    {"Wire rattle",     {1,26,39,89}}, {"Rim skin",       {3,22,31,52}},
    {"Dust brush",      {4,19,55,18}}, {"Room crack",     {5,22,56,60}},
    {"Tape rim",        {3,20,29,28}}, {"Dry brush",      {4,27,25,49}},
    {"Noise gate",      {5,31,15,91}}, {"Room slap",      {2,22,74,55}},
    {"Wire roll",       {1,24,49,72}}, {"Round shell",    {1,19,79,31}},
    {"Tight whip",      {5,33,12,88}}, {"Ghost hand",     {4,24,21,27}},
    {"Metal skin",      {3,28,87,76}}, {"Paper clap",     {2,29,21,70}},
    {"Dust rim",        {3,25,14,24}}, {"Long wash",      {4,23,77,82}},
    {"Drum Machine Rim",{3,27,13,63}}, {"Gated Arena",    {5,21,82,69}},
    {"Dub Rim Shell",   {3,17,71,35}}, {"Break Ghost",    {1,29,21,54}},

    {"Alloy tick",      {1,26,22,55}}, {"Open cymbal",    {1,22,85,62}},
    {"Dry pin",         {2,32, 7,83}}, {"Nickel bell",    {3,30,70,56}},
    {"Loose sand",      {4,19,55,44}}, {"Tin splash",     {1,32,62,70}},
    {"Nickel pin",      {3,33,16,79}}, {"Short foil",     {1,29,11,80}},
    {"Open sand",       {4,24,56,72}}, {"Clock tick",     {2,36, 5,91}},
    {"Steel dust",      {1,25,42,90}}, {"Slow sizzle",    {1,18,91,36}},
    {"Pale brush",      {4,21,39,20}}, {"Rail bell",      {3,24,90,35}},
    {"Thin lid",        {2,30,38,53}}, {"Tight chain",    {1,22,14,73}},
    {"Loose wash",      {4,17,84,38}}, {"Alloy rim",      {3,32,38,62}},
    {"Motorik Pedal",   {2,27,10,57}}, {"Detroit Ride",   {3,21,86,32}},
    {"Bossa Shaker",    {4,24,32,57}}, {"Acid Open Hat",  {1,26,73,67}}
};

static void program_drum(Project *p,int patch,const Preset *preset) {
    for(size_t i=0;i<sizeof drum_designs/sizeof *drum_designs;i++) {
        if(strcmp(drum_designs[i].name,preset->name)) continue;
        p->percussion[patch]=drum_designs[i].voice;
        p->modulation[patch]=(VoiceMod){.rate=28,.velocity=preset->engine==KICK?12:21};
        break;
    }
}
