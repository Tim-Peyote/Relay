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
    fputs("#!/bin/sh\ncase \"$1\" in\ncheck) if [ \"$2\" = auto ] && [ -f throttle ]; then exit 14; fi; exit 16;;\ninstall) printf '1 128 256'; echo accepted > accepted;exit 10;;\nesac\n",f);fclose(f);
    chmod("relay-update",0700);mkdir(".relay-updates",0700);
    f=fopen(".relay-updates/offer","w");if(!f)return 0;fputs("portable-021-alpha.3 sha256:test banana\n",f);fclose(f);
    int ok=0;
    settings_load();
    if(relay_language || !automatic_updates || !settings_change(PREF_LANGUAGE,1)||!settings_change(PREF_AUTO,0))goto done;
    relay_language=0;automatic_updates=1;settings_load();
    if(!relay_language||automatic_updates||strcmp(tr("Projects"),"Проекты"))goto done;
    const unsigned char *glyph=(const unsigned char *)"Ёя";if(next_glyph(&glyph)!=159 || next_glyph(&glyph)!=158 || *glyph)goto done;
    for(int language=0;language<LANGUAGE_COUNT;language++) {
        if(!settings_change(PREF_LANGUAGE,language))goto done;
        relay_language=-1;settings_load();if(relay_language!=language)goto done;
        if(language && !strcmp(tr("Projects"),"Projects"))goto done;
        for(int i=0;i<LANGUAGE_COUNT;i++) {
            const unsigned char *name=(const unsigned char*)language_names[i];
            while(*name) if(next_glyph(&name)=='?'-32)goto done;
        }
    }
    if(!settings_change(PREF_LANGUAGE,1))goto done;
    for(int t=0;t<3;t++) {
        ui.modal=HOME;ui.homecat=t%2;ui.library_only=1;
        input(SELECT);if(ui.modal!=APP_SETTINGS || ui.preference!=PREF_THEME)goto done;
        while(ui_skin!=t) input(A);
        ui_skin=-1;settings_load();if(ui_skin!=t)goto done;
        input(B);if(ui.modal!=HOME || ui.homecat!=t%2)goto done;
    }
    ui.modal=HOME;ui.page=SESSION;ui.library_only=1;
    input(SELECT);if(ui.modal!=APP_SETTINGS || ui.preference!=PREF_THEME)goto done;
    input(RIGHT);int skin=ui_skin;ui_skin=0;settings_load();if(skin!=ui_skin || !skin)goto done;
    input(DOWN);input(LEFT);if(relay_language)goto done;
    input(DOWN);input(RIGHT);if(!automatic_updates)goto done;
    input(DOWN);if(ui.preference!=PREF_CHECK)goto done;
    input(B);if(ui.modal!=HOME || !ui.library_only || ui.dirty)goto done;
    f=fopen("throttle","w");if(!f)goto done;fclose(f);
    settings_check(1);settings_check(0);
    if(!wait_check() || !wait_check() || ui.modal!=HOME || !access("accepted",F_OK))goto done;
    ui.library_only=0;ui.dirty=1;ui.homecat=HOME_NEW;ui.homepos=1;
    input(SELECT);input(DOWN);input(DOWN);input(DOWN);
    input(A);if(ui.modal!=UPDATE_PROMPT)goto done;
    input(B);if(ui.modal!=APP_SETTINGS || !access("accepted",F_OK))goto done;
    input(A);if(ui.modal!=UPDATE_PROMPT)goto done;
    input(A);if(ui.modal!=UPDATE_TRANSFER)goto done;
    for(int i=0;i<500 && transfer.phase!=TRANSFER_READY;i++){settings_poll();SDL_Delay(10);}
    if(transfer.phase!=TRANSFER_READY || transfer.total!=256 || access("accepted",F_OK) || strcmp(update_status(),"Ready on next start"))goto done;
    input(B);if(ui.modal!=APP_SETTINGS)goto done;
    input(B);if(ui.modal!=HOME || ui.homecat!=HOME_NEW || ui.homepos!=1 || !ui.dirty || ui.page!=SESSION)goto done;
    ui.page=PROJECT;Field project_fields[FIELD_CAPACITY];int count=fields(project_fields);
    for(int i=0;i<count;i++) for(int pref=0;pref<PREF_COUNT;pref++)
        if(!strcmp(project_fields[i].label,preference_names[pref])) goto done;
    ui.modal=NONE;ui.field=3;input(R);if(ui.modal!=APP_SETTINGS)goto done;
    input(B);if(ui.modal!=NONE || ui.field!=3 || ui.page!=PROJECT)goto done;
    ui.page=INSTRUMENT;ui.modal=ROLL;ui.param=4;ui.track=3;
    input(OPEN_SETTINGS);if(ui.modal!=APP_SETTINGS)goto done;
    input(B);if(ui.modal!=ROLL || ui.page!=INSTRUMENT || ui.param!=4 || ui.track!=3 || !ui.dirty)goto done;
    ok=1;
done:
    settings_stop();unlink("relay-update");unlink("accepted");unlink("throttle");unlink("settings.pref");unlink("theme.pref");unlink(".relay-updates/offer");rmdir(".relay-updates");chdir("/");rmdir(dir);
    printf("%s application Settings, editor return, theme/language persistence, background check, Later and explicit install.\n",ok?"PASS":"FAIL");
    return ok;
}
