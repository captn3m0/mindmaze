#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game_int.h"

RosterEntry roster[MAX_ROSTER];
int nroster;

void roster_load(void)
{
    size_t len = 0;
    char *blob = plat_save_read("players", &len);
    nroster = 0;
    if (!blob) return;
    char *text = malloc(len + 1);
    if (!text) { plat_free(blob); return; }
    memcpy(text, blob, len);
    text[len] = 0;
    plat_free(blob);
    int line_no = 0, sound = 1, music = 1;
    for (char *line = strtok(text, "\n"); line; line = strtok(NULL, "\n"), line_no++) {
        if (line_no == 0) {
            char edition[8] = "";
            if (sscanf(line, "MMZR 1 %d %d %7s", &sound, &music, edition) >= 2) audio_set(sound, music);
            for (int i = 0; i < qb.nedition; i++)
                if (!strcmp(edition, qb.edition_name[i])) edition_select(i);
            continue;
        }
        unsigned long score;
        int award, used = 0;
        if (sscanf(line, "%lu,%d,%n", &score, &award, &used) < 2 || !used || nroster >= MAX_ROSTER) continue;
        RosterEntry *e = &roster[nroster++];
        snprintf(e->name, sizeof e->name, "%s", line + used);
        e->score = (uint32_t)score;
        e->award = award >= 0 && award < NAWARDS ? award : 0;
    }
    free(text);
}

void roster_save(void)
{
    char *text = malloc(64 + MAX_ROSTER * (NAME_MAX + 32));
    if (!text) return;
    int n = sprintf(text, "MMZR 1 %d %d %s\n", audio_sound_on(), audio_music_on(), game_edition_name(qb.edition));
    for (int i = 0; i < nroster; i++)
        n += sprintf(text + n, "%lu,%d,%s\n", (unsigned long)roster[i].score, roster[i].award, roster[i].name);
    if (plat_save_write("players", text, (size_t)n) != 0) plat_log("could not save players");
    free(text);
}

void roster_store(Player *p)
{
    if (p->roster < 0 || p->roster >= nroster) return;
    roster[p->roster].score = p->score;
    roster[p->roster].award = p->award;
    roster_save();
}

void roster_delete(int index)
{
    if (index < 0 || index >= nroster) return;
    memmove(&roster[index], &roster[index + 1], (nroster - index - 1) * sizeof roster[0]);
    nroster--;
    for (int i = 0; i < nparty; i++) {
        if (party[i].roster == index) party[i].roster = -1;
        else if (party[i].roster > index) party[i].roster--;
    }
    roster_save();
}
