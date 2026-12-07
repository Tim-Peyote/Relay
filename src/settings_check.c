#include "interface.h"
#include "settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static int wait_check(void) {
    for(int i=0;i<500;i++){if(settings_poll())return 1;SDL_Delay(10);}return 0;
}
int settings_check_run(void) {
    char dir[]="/tmp/relay-settings-XXXXXX";
    if(!mkdtemp(dir)||chdir(dir))return 0;
    unsetenv("RELAY_RUNTIME");
    FILE *f=fopen("relay-update","w");if(!f)return 0;
    fputs("#!/bin/sh\ncase \"$1\" in\ncheck) exit 16;;\ninstall) echo accepted > accepted;exit 10;;\nesac\n",f);fclose(f);
    chmod("relay-update",0700);mkdir(".relay-updates",0700);
    f=fopen(".relay-updates/offer","w");if(!f)return 0;fputs("portable-021-alpha.3 sha256:test banana\n",f);fclose(f);
    int ok=0;
    settings_load();
    if(relay_language || !automatic_updates || !settings_change(PREF_LANGUAGE,1)||!settings_change(PREF_AUTO,0))goto done;
    relay_language=0;automatic_updates=1;settings_load();
    if(!relay_language||automatic_updates||strcmp(tr("Projects"),"Проекты"))goto done;
    const unsigned char *glyph=(const unsigned char *)"Ёя";if(next_glyph(&glyph)!=159 || next_glyph(&glyph)!=158 || *glyph)goto done;
    ui.page=PROJECT;ui.field=16;ui.modal=NONE;
    settings_check(1);
    if(!wait_check() || ui.modal!=NONE || !access("accepted",F_OK))goto done;
    input(A);if(ui.modal!=UPDATE_PROMPT)goto done;
    input(B);if(ui.modal!=NONE || !access("accepted",F_OK))goto done;
    input(A);if(ui.modal!=UPDATE_PROMPT)goto done;
    input(A);if(!wait_check() || ui.modal!=NONE || access("accepted",F_OK) || strcmp(update_status(),"Ready on next start"))goto done;
    ok=1;
done:
    settings_stop();unlink("relay-update");unlink("accepted");unlink("settings.pref");unlink(".relay-updates/offer");rmdir(".relay-updates");chdir("/");rmdir(dir);
    printf("%s language persistence, Cyrillic, background check, Later and explicit install.\n",ok?"PASS":"FAIL");
    return ok;
}
